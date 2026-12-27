/*  Blender Timing
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include "PokemonRSE_BlenderTiming.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


//  After this long without a picture the turns cannot be counted on.
static constexpr double LOST_MS = 250;
static constexpr int MIN_PICTURES = 6;
static constexpr double MIN_SPAN_MS = 80;
//  How exact the place is in a picture, and the time of a picture.
static constexpr double PLACE_NOISE = 170;
static constexpr double TIME_NOISE_MS = 1.5;
//  The speed changes when a player presses A, by 4 to 12 per millisecond. Tried out against a made-up blender: to follow
//  that slowly costs less than to follow the noise.
static constexpr double SPEED_NOISE = 1;
//  Something was over the arrow.
static constexpr double STRAY = 700;
static constexpr int MAX_STRAYS = 3;


void BlenderArrow::clear(){
    m_pictures = 0;
    m_strays = 0;
}

bool BlenderArrow::known() const{
    //  The slowest it turns is 7.6 a millisecond.
    return m_pictures >= MIN_PICTURES && m_time - m_start >= MIN_SPAN_MS && m_speed > 3;
}

bool BlenderArrow::add(double time, double position){
    const double passed = time - m_time;
    if (m_pictures > 0 && passed <= 0){
        return true;
    }
    if (m_pictures > 0 && (passed > LOST_MS || m_strays > MAX_STRAYS)){
        clear();
    }
    if (m_pictures == 0){
        m_pictures = 1;
        m_start = time;
        m_time = time;
        m_place = position;
        m_speed = 0;
        m_place_variance = PLACE_NOISE * PLACE_NOISE;
        m_speed_variance = 100 * 100;
        m_shared_variance = 0;
        return false;
    }

    //  Until now.
    const double expected = place_at(time);
    const double jump = SPEED_NOISE * std::sqrt(passed * 60 / 1000);
    const double place_variance = m_place_variance + 2 * passed * m_shared_variance + passed * passed * m_speed_variance;
    const double shared_variance = m_shared_variance + passed * m_speed_variance;
    const double speed_variance = m_speed_variance + jump * jump;

    //  What the picture says.
    const double off = blender_distance(position, expected);
    const double noise = PLACE_NOISE * PLACE_NOISE + std::pow(TIME_NOISE_MS * m_speed, 2);
    const double all = place_variance + noise;
    if (std::abs(off) > STRAY && off * off > 25 * all){
        m_strays++;
        return true;
    }
    m_strays = 0;
    m_time = time;
    m_place = expected + off * place_variance / all;
    m_speed += off * shared_variance / all;
    m_place_variance = place_variance * (1 - place_variance / all);
    m_speed_variance = speed_variance - shared_variance * shared_variance / all;
    m_shared_variance = shared_variance * (1 - place_variance / all);
    m_pictures = std::min(m_pictures + 1, 1000);
    return true;
}



BlenderDelay::BlenderDelay(double guess, double uncertainty)
    : m_delay(guess)
    , m_variance(uncertainty * uncertainty)
{}
double BlenderDelay::uncertainty() const{
    return std::sqrt(m_variance);
}
void BlenderDelay::learn(double error, double speed, BlenderMark mark, double gap){
    if (speed <= 0){
        return;
    }
    //  When pictures are missing the answer was there before this one: half of what is missing, on average.
    const double missing = std::max(gap - 1000. / 60, 0.);
    const double off = error - speed * missing / 2;

    //  The game knows better than the picture.
    double clear = std::abs(off);
    switch (mark){
    case BlenderMark::BEST: clear = std::min(clear, BLENDER_BEST_REACH); break;
    case BlenderMark::GOOD: clear = std::clamp(clear, BLENDER_BEST_REACH, BLENDER_GOOD_REACH); break;
    case BlenderMark::MISS: clear = std::max(clear, BLENDER_GOOD_REACH); break;
    }
    const double late = std::copysign(clear, off) / speed;

    //  The arrow is read to about 150, and the game looks at its buttons once per picture.
    const double reading = 150 / speed;
    const double noise = reading * reading + 6. * 6. + missing * missing / 12;
    //  It is not exactly the same all the time.
    m_variance += 1;
    const double gain = m_variance / (m_variance + noise);
    m_delay = std::clamp(m_delay + gain * late, 0., 600.);
    m_variance *= 1 - gain;
    m_learned++;
}



//  The button can only be pressed again after it was let go. This is far less than the fastest turn.
static constexpr double LATE_MS = 4;

std::optional<double> BlenderPresses::next(const BlenderArrow& arrow, const BlenderDelay& delay, double now) const{
    if (!arrow.known()){
        return std::nullopt;
    }
    //  Where the arrow of the picture is when the answer to a press of now is in it.
    double from = arrow.place_at(now - LATE_MS + delay.milliseconds());
    if (m_last){
        from = std::max(from, *m_last + BLENDER_TURN / 2);
    }
    const double turns = std::ceil((from - m_target) / BLENDER_TURN);
    const double place = m_target + turns * BLENDER_TURN;
    return std::max(arrow.time_at(place) - delay.milliseconds(), now);
}
void BlenderPresses::pressed(const BlenderArrow& arrow, const BlenderDelay& delay, double time){
    m_last = arrow.place_at(time + delay.milliseconds());
}



}
}
}
