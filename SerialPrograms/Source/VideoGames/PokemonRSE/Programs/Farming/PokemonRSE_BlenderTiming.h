/*  Blender Timing
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  When to press A at the BERRY BLENDER: where the arrow will be, and how much earlier than that the button has to be
 *  pressed. Nothing here looks at a picture or presses anything, so all of it can be tested by itself.
 *
 *  Times are in milliseconds on any one clock. The place of the arrow is as in PokemonRSE_BlenderDetector.h.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_BlenderTiming_H
#define PokemonAutomation_PokemonRSE_BlenderTiming_H

#include <optional>
#include "VideoGames/PokemonRSE/Inference/PokemonRSE_BlenderDetector.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


//  "Best", "Good" and "Miss": how far from the middle of the marker the arrow may be.
inline constexpr double BLENDER_BEST_REACH = 1024;
inline constexpr double BLENDER_GOOD_REACH = 6144;

enum class BlenderMark{
    BEST,
    GOOD,
    MISS,
};


//  Follows the arrow through the pictures, and counts its place on over the full turns. (A Kalman filter.) Its speed is
//  the same from one marker to the next, and jumps when a player presses A there.
class BlenderArrow{
public:
    //  The arrow of one picture. "time": when the picture came. False: its turns are counted from anew.
    bool add(double time, double position);
    void clear();

    //  Enough pictures to say where it goes.
    bool known() const;
    //  In 1/65536 of a turn per millisecond.
    double speed() const{ return m_speed; }
    //  Turns a minute, as the dial of the machine shows it.
    double turns_per_minute() const{ return m_speed * 60000 / BLENDER_TURN; }

    //  Where it is at that time, counted on.
    double place_at(double time) const{ return m_place + (time - m_time) * m_speed; }
    //  When it is there.
    double time_at(double place) const{ return m_time + (place - m_place) / m_speed; }

private:
    int m_pictures = 0;
    int m_strays = 0;
    double m_start = 0;
    double m_time = 0;
    double m_place = 0;
    double m_speed = 0;
    //  How sure that is: the variance of the place and of the speed, and what they have in common.
    double m_place_variance = 0;
    double m_speed_variance = 0;
    double m_shared_variance = 0;
};


//  From the moment that the program presses A until its answer is in the picture: the controller, the game, the capture
//  card. It is learned from where the arrow was in the first picture with the answer. The arrow is slow at the start, when
//  100 milliseconds more or less still give a "Best", and with each turn it is known better.
class BlenderDelay{
public:
    explicit BlenderDelay(double guess, double uncertainty = 45);

    double milliseconds() const{ return m_delay; }
    //  Standard deviation.
    double uncertainty() const;
    int learned() const{ return m_learned; }

    //  "error": how far the arrow was past the middle of the marker (before it: negative) in the first picture with the
    //  answer. "mark": what the game said about it. "gap": the time between that picture and the one before it.
    void learn(double error, double speed, BlenderMark mark, double gap);

private:
    double m_delay;
    double m_variance;
    int m_learned = 0;
};


//  One press for each time that the arrow comes by. Only as long as the turns of the arrow are counted on.
class BlenderPresses{
public:
    explicit BlenderPresses(BlenderSide side)
        : m_target(blender_target(side))
    {}

    //  When to press next. Never before "now", and not twice for the same turn.
    std::optional<double> next(const BlenderArrow& arrow, const BlenderDelay& delay, double now) const;
    //  A is pressed at that time.
    void pressed(const BlenderArrow& arrow, const BlenderDelay& delay, double time);

private:
    double m_target;
    std::optional<double> m_last;
};


}
}
}
#endif
