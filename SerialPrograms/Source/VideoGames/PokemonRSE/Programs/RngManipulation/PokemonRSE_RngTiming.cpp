/*  RSE RNG Timing
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cmath>
#include "Common/Cpp/Exceptions.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonRSE_RngTiming.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{



void TimedPresses::add(const Press& press){
    if (press.start < end() || press.hold <= 0){
        throw InternalProgramError(
            nullptr, PA_CURRENT_FUNCTION,
            "A press at " + std::to_string(press.start) + " ms does not fit after the one that ends at " +
            std::to_string(end()) + " ms."
        );
    }
    m_presses.emplace_back(press);
}
TimedPresses& TimedPresses::press(double start_ms, Button button, int64_t hold_ms){
    add({static_cast<int64_t>(std::llround(start_ms)), hold_ms, button, DPAD_NONE});
    return *this;
}
TimedPresses& TimedPresses::press(double start_ms, DpadPosition direction, int64_t hold_ms){
    add({static_cast<int64_t>(std::llround(start_ms)), hold_ms, BUTTON_NONE, direction});
    return *this;
}
TimedPresses& TimedPresses::repeat(double start_ms, double end_ms, Button button, int64_t period_ms, int64_t hold_ms){
    for (double start = start_ms; start + static_cast<double>(hold_ms) <= end_ms; start += static_cast<double>(period_ms)){
        press(start, button, hold_ms);
    }
    return *this;
}
int64_t TimedPresses::end() const{
    return m_presses.empty() ? 0 : m_presses.back().start + m_presses.back().hold;
}

void TimedPresses::run(ProControllerContext& context, double until_ms) const{
    //  Every wait is counted from the start of the row, so that rounding never adds up.
    int64_t now = 0;
    for (const Press& press : m_presses){
        if (press.start > now){
            pbf_wait(context, Milliseconds(press.start - now));
        }
        if (press.dpad == DPAD_NONE){
            pbf_press_button(context, press.button, Milliseconds(press.hold), 0ms);
        }else{
            pbf_press_dpad(context, press.dpad, Milliseconds(press.hold), 0ms);
        }
        now = press.start + press.hold;
    }
    const int64_t until = static_cast<int64_t>(std::llround(until_ms));
    if (until > now){
        pbf_wait(context, Milliseconds(until - now));
    }
}


TimedPresses soft_reset_presses(){
    TimedPresses ret;
    ret.press(0, BUTTON_A | BUTTON_B | BUTTON_PLUS | BUTTON_MINUS, RESET_HOLD_MS);
    return ret;
}




////////////////////////////////////////////////////////////////////////////////////////////
//  OffsetEstimator

//  How many pictures a press can be off at most, to each side.
static constexpr int REACH = 12;
//  A few presses land much worse than the others, and a few readings are wrong.
static constexpr double STRAY_PRESSES = 0.08;
static constexpr double STRAY_JITTER = 3.0;
static constexpr double WRONG_READING = 0.02;
//  Settled: this much of the chance within this many pictures.
static constexpr double SETTLED = 0.75;
static constexpr double PLACE = 1.0;
//  Farther than this from the offset in use, one try is not enough: in uncertainties before it was ever settled, and
//  in pictures after that.
static constexpr double FAR_AT_FIRST = 2.5;
static constexpr double FAR_LATER = 4;

static double below(double x, double deviation){
    return 0.5 * std::erfc(-x / (deviation * std::sqrt(2.0)));
}
//  The chance that a press meant for "moment" lands in the picture that starts at "picture".
static double lands_in(double moment, double picture, double jitter){
    const double from = picture - moment;
    const double to = from + 1;
    return (1 - STRAY_PRESSES) * (below(to, jitter) - below(from, jitter))
        + STRAY_PRESSES * (below(to, STRAY_JITTER) - below(from, STRAY_JITTER));
}

OffsetEstimator::OffsetEstimator(const Settings& settings)
    : m_settings(settings)
    , m_first(static_cast<int>(std::floor(settings.guess)) - settings.range)
    , m_count(2 * settings.range + 1)
    , m_offset(settings.guess)
{
    m_prior.resize(size_t(m_count) * PARTS);
    m_evidence.resize(m_prior.size(), 0);
    for (int c = 0; c < m_count; c++){
        for (int part = 0; part < PARTS; part++){
            const double offset = m_first + c + m_settings.per_picture * double(part) / PARTS;
            const double distance = (offset - m_settings.guess) / m_settings.uncertainty;
            //  Flat at a distance: a guess that is far off is still learned.
            m_prior[size_t(c) * PARTS + part] = std::log(std::exp(-0.5 * distance * distance) + 0.01);
        }
    }
    m_now = posterior();
    m_used = m_now;
}

std::vector<double> OffsetEstimator::posterior() const{
    std::vector<double> ret(m_prior.size());
    double top = -1e300;
    for (size_t c = 0; c < ret.size(); c++){
        ret[c] = m_prior[c] + m_evidence[c];
        top = std::max(top, ret[c]);
    }
    double sum = 0;
    for (double& x : ret){
        x = std::exp(x - top);
        sum += x;
    }
    for (double& x : ret){
        x /= sum;
    }
    return ret;
}

bool OffsetEstimator::add(double picture, const Fit& fit){
    const int per_picture = m_settings.per_picture;
    const int64_t whole = static_cast<int64_t>(std::floor(picture));
    const double rest = picture - static_cast<double>(whole);

    //  What was seen, for every advance within reach.
    const int64_t first = m_first + per_picture * (whole - REACH);
    const size_t size = size_t(m_count + 2 * per_picture * (REACH + 1));
    std::vector<double> fits(size);
    double sum = 0;
    for (size_t c = 0; c < size; c++){
        const int64_t advance = first + static_cast<int64_t>(c);
        fits[c] = advance < 0 ? 0 : fit(advance);
        sum += fits[c];
    }
    if (sum <= 0){
        return false;
    }
    const double floor_value = std::max(WRONG_READING * sum / static_cast<double>(size), 1e-6);

    std::vector<double> weights(2 * REACH + 1);
    for (int part = 0; part < PARTS; part++){
        const double moment = rest + double(part) / PARTS;
        for (int j = -REACH; j <= REACH; j++){
            weights[size_t(j + REACH)] = lands_in(moment, j, m_settings.jitter);
        }
        for (int c = 0; c < m_count; c++){
            double likelihood = 0;
            for (int j = 0; j <= 2 * REACH; j++){
                likelihood += weights[size_t(j)] * fits[size_t(c + per_picture * j)];
            }
            double& evidence = m_evidence[size_t(c) * PARTS + part];
            evidence = evidence * m_settings.memory + std::log(likelihood + floor_value);
        }
    }
    m_now = posterior();
    settle();
    return true;
}

void OffsetEstimator::settle(){
    //  The place with most of the chance, a little wider than one picture.
    const int width = static_cast<int>(2 * PLACE * PARTS) + 1;
    //  Per quarter of a picture.
    const int per_picture = m_settings.per_picture;
    const int bins = (m_count / per_picture + 2) * PARTS;
    std::vector<double> places(size_t(bins), 0);
    for (int c = 0; c < m_count; c++){
        for (int part = 0; part < PARTS; part++){
            places[size_t(c * PARTS / per_picture + part)] += m_now[size_t(c) * PARTS + part];
        }
    }
    double best = 0;
    int best_start = 0;
    double sum = 0;
    for (int c = 0; c < bins; c++){
        sum += places[size_t(c)];
        if (c >= width){
            sum -= places[size_t(c - width)];
        }
        if (sum > best){
            best = sum;
            best_start = c - width + 1;
        }
    }
    m_confidence = std::min(best, 1.0);
    m_settled = m_confidence >= SETTLED;
    if (!m_settled){
        m_unsettled++;
        m_far_place.reset();
        return;
    }
    double mean = 0;
    for (int c = std::max(best_start, 0); c < std::min(best_start + width, bins); c++){
        mean += places[size_t(c)] * c;
    }
    const double offset = m_first + per_picture * (mean / best) / PARTS;
    const double far_away = m_known ? FAR_LATER * per_picture : std::max(FAR_AT_FIRST * m_settings.uncertainty, FAR_LATER * per_picture);
    if (std::abs(offset - m_offset) > far_away){
        const bool again = m_far_place && std::abs(offset - *m_far_place) <= 2 * per_picture;
        m_far_place = offset;
        if (!again){
            m_settled = false;
            m_unsettled++;
            return;
        }
    }
    m_far_place.reset();
    m_known = true;
    m_unsettled = 0;
    m_offset = offset;
    m_used = m_now;
}

std::vector<double> OffsetEstimator::spread(const std::vector<double>& grid, double part_of_picture) const{
    const int per_picture = m_settings.per_picture;
    //  Index 0 is m_first - per_picture * REACH.
    std::vector<double> ret(size_t(m_count + 2 * per_picture * (REACH + 1)), 0);
    for (int part = 0; part < PARTS; part++){
        const double moment = part_of_picture + double(part) / PARTS;
        for (int j = -REACH; j <= REACH; j++){
            const double weight = lands_in(moment, j, m_settings.jitter);
            for (int c = 0; c < m_count; c++){
                ret[size_t(c + per_picture * (j + REACH))] += weight * grid[size_t(c) * PARTS + part];
            }
        }
    }
    return ret;
}

OffsetEstimator::Likely OffsetEstimator::likely_advance(double picture, const Fit& fit) const{
    const int64_t whole = static_cast<int64_t>(std::floor(picture));
    const std::vector<double> chances = spread(m_now, picture - static_cast<double>(whole));
    const int64_t first = m_first + m_settings.per_picture * (whole - REACH);
    Likely ret;
    double sum = 0;
    for (size_t c = 0; c < chances.size(); c++){
        const int64_t advance = first + static_cast<int64_t>(c);
        const double chance = advance < 0 ? 0 : chances[c] * fit(advance);
        sum += chance;
        if (chance > ret.share){
            ret = {advance, chance};
        }
    }
    if (sum > 0){
        ret.share /= sum;
    }
    return ret;
}

double OffsetEstimator::likely_share(double picture, const Fit& fit, const Fit& good) const{
    const int64_t whole = static_cast<int64_t>(std::floor(picture));
    const std::vector<double> chances = spread(m_now, picture - static_cast<double>(whole));
    const int64_t first = m_first + m_settings.per_picture * (whole - REACH);
    double sum = 0;
    double sum_good = 0;
    for (size_t c = 0; c < chances.size(); c++){
        const int64_t advance = first + static_cast<int64_t>(c);
        if (advance < 0 || chances[c] <= 0){
            continue;
        }
        const double chance = chances[c] * fit(advance);
        if (chance > 0){
            sum += chance;
            sum_good += chance * good(advance);
        }
    }
    return sum > 0 ? sum_good / sum : 0;
}

double OffsetEstimator::chance(double picture, int64_t advance) const{
    const int64_t whole = static_cast<int64_t>(std::floor(picture));
    const std::vector<double> chances = spread(m_used, picture - static_cast<double>(whole));
    const int64_t index = advance - (m_first + m_settings.per_picture * (whole - REACH));
    return index < 0 || index >= static_cast<int64_t>(chances.size()) ? 0 : chances[size_t(index)];
}

double OffsetEstimator::press_for(int64_t advance) const{
    const int per_picture = m_settings.per_picture;
    const double middle = (static_cast<double>(advance) + 0.5 * per_picture - m_offset) / per_picture;
    const int64_t whole = static_cast<int64_t>(std::floor(middle));

    double best = -1;
    double ret = middle;
    if (m_settled || m_unsettled > 0){
        for (int part = 0; part < PARTS; part++){
            const std::vector<double> chances = spread(m_used, double(part) / PARTS);
            for (int64_t c = whole - 2; c <= whole + 2; c++){
                const int64_t index = advance - (m_first + per_picture * (c - REACH));
                if (index < 0 || index >= static_cast<int64_t>(chances.size())){
                    continue;
                }
                if (chances[size_t(index)] > best + 1e-9){
                    best = chances[size_t(index)];
                    ret = static_cast<double>(c) + double(part) / PARTS;
                }
            }
        }
    }

    if (m_unsettled > 0){
        //  0, 5, -8, 13, -16, ...: never the same neighbours twice.
        const int step = m_unsettled % 9;
        ret += step % 2 == 1 ? 4 * step + 1 : -4 * step;
    }
    return ret;
}

OffsetEstimator::Best OffsetEstimator::best_press(double first_picture, double last_picture, const Fit& value) const{
    const int per_picture = m_settings.per_picture;
    const int64_t first = static_cast<int64_t>(std::floor(first_picture));
    const int64_t last = static_cast<int64_t>(std::ceil(last_picture));

    const int64_t base = m_first + per_picture * (first - REACH);
    const size_t width = size_t(m_count + 2 * per_picture * (REACH + 1));
    std::vector<double> values(width + size_t(per_picture * (last - first + 1)));
    for (size_t c = 0; c < values.size(); c++){
        const int64_t advance = base + static_cast<int64_t>(c);
        values[c] = advance < 0 ? 0 : value(advance);
    }

    Best ret{first_picture, -1};
    for (int part = 0; part < PARTS; part++){
        const std::vector<double> chances = spread(m_now, double(part) / PARTS);
        for (int64_t whole = first; whole <= last; whole++){
            const double picture = static_cast<double>(whole) + double(part) / PARTS;
            if (picture < first_picture || picture > last_picture){
                continue;
            }
            const size_t shift = size_t(per_picture * (whole - first));
            double sum = 0;
            for (size_t c = 0; c < width; c++){
                sum += chances[c] * values[c + shift];
            }
            if (sum > ret.chance + 1e-9){
                ret = {picture, sum};
            }
        }
    }
    return ret;
}



////////////////////////////////////////////////////////////////////////////////////////////

//  About 90 in FireRed and LeafGreen, whose battles start in nearly the same way.
static constexpr double ITEM_DELAY_GUESS = 90;
static constexpr double ITEM_DELAY_UNCERTAINTY = 60;
static constexpr size_t ITEM_DELAY_END = 600;
//  The item is read wrong, or the Pokemon was another one than the program thinks.
static constexpr double WRONG_ITEM = 0.03;

ItemDelay::ItemDelay()
    : m_chances(ITEM_DELAY_END)
{
    double sum = 0;
    for (size_t c = 0; c < m_chances.size(); c++){
        const double distance = (static_cast<double>(c) - ITEM_DELAY_GUESS) / ITEM_DELAY_UNCERTAINTY;
        m_chances[c] = std::exp(-0.5 * distance * distance) + 0.02;
        sum += m_chances[c];
    }
    for (double& x : m_chances){
        x /= sum;
    }
}
void ItemDelay::add(uint32_t end_state, const SpeciesFacts& species, HeldItem seen){
    double sum = 0;
    for (size_t c = 0; c < m_chances.size(); c++){
        m_chances[c] *= held_item(end_state, static_cast<uint32_t>(c), species) == seen ? 1 : WRONG_ITEM;
        sum += m_chances[c];
    }
    m_confidence = 0;
    for (size_t c = 0; c < m_chances.size(); c++){
        m_chances[c] /= sum;
        if (m_chances[c] > m_confidence){
            m_confidence = m_chances[c];
            m_delay = static_cast<uint32_t>(c);
        }
    }
}
double ItemDelay::information(uint32_t end_state, const SpeciesFacts& species) const{
    double chances[3] = {};
    for (size_t c = 0; c < m_chances.size(); c++){
        chances[static_cast<size_t>(held_item(end_state, static_cast<uint32_t>(c), species))] += m_chances[c];
    }
    double ret = 0;
    for (double x : chances){
        if (x > 0){
            ret -= x * std::log2(x);
        }
    }
    return ret;
}


}
}
}
