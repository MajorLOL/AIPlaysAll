/*  RSE RNG Timing
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: pressing a button at a chosen moment after a reset.
 *
 *  The clock starts when the program presses A + B + START + SELECT, and never from what the picture shows: a
 *  capture card or a converter shows it late, and not always by the same amount. All presses from the reset to the one
 *  that counts go into one queue, so the board keeps the time and not the PC.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_RngTiming_H
#define PokemonAutomation_PokemonRSE_RngTiming_H

#include <stdint.h>
#include <functional>
#include <optional>
#include <vector>
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "PokemonRSE_RngCore.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
    class ProController;
    using ProControllerContext = ControllerContext<ProController>;
namespace PokemonRSE{


//  A row of presses, each at a moment in milliseconds after the start of the row.
class TimedPresses{
public:
    struct Press{
        int64_t start;
        int64_t hold;
        Button button;
        DpadPosition dpad;
    };

    //  Presses may not overlap, and come in order of time: an error of the program otherwise. "hold": 100 ms is six
    //  pictures of the game, so that it is never missed.
    TimedPresses& press(double start_ms, Button button, int64_t hold_ms = 100);
    TimedPresses& press(double start_ms, DpadPosition direction, int64_t hold_ms = 100);
    //  Presses "button" every "period_ms" from "start_ms" on, as long as the press ends by "end_ms".
    TimedPresses& repeat(double start_ms, double end_ms, Button button, int64_t period_ms = 200, int64_t hold_ms = 100);

    //  When the last press ends.
    int64_t end() const;
    const std::vector<Press>& presses() const{ return m_presses; }

    //  Queues all of them, and a wait after the last one until "until_ms" after the start. The queue of the controller
    //  may be shorter than the row: then this returns when the rest fits.
    void run(ProControllerContext& context, double until_ms = 0) const;

private:
    void add(const Press& press);
    std::vector<Press> m_presses;
};


//  How long the reset is held down. The game starts over for as long as all four are down, so this is always the same.
inline constexpr int64_t RESET_HOLD_MS = 200;

//  The start of every row: the reset at 0. After this the time in the row is the time since the reset.
TimedPresses soft_reset_presses();



////////////////////////////////////////////////////////////////////////////////////////////
//  Learning the offset.

//  Between the picture in which the program presses and the advance that the game then uses there is a fixed number
//  of steps that nobody knows beforehand: how long the game needs to start, the capture setup, the texts in between.
//  This learns it from what came out.
//
//  Every possible offset has a chance. A try makes the offsets that explain what was seen more likely, and allows for
//  a press that comes a picture early or late, now and then a few. So one strange try does not move the offset, a
//  few misses to the same side do, and what fits more than one advance only counts as much as it says. The offset that
//  is used changes only when one place holds nearly all of the chance, and a place that is far from the one in use
//  has to come out twice in a row: a single wrong reading can fit there.
class OffsetEstimator{
public:
    struct Settings{
        //  Where to start, and how sure that is (standard deviation), in advances.
        double guess = 0;
        double uncertainty = 20;
        //  How far from the guess the offset can be at all.
        int range = 300;
        //  1 in the field and in menus, 2 in a battle.
        int per_picture = 1;
        //  How well a press lands (standard deviation), in pictures.
        double jitter = 0.45;
        //  How much an older try still counts after each new one: less than 1, for a setup that changes slowly.
        double memory = 0.92;
    };

    //  How well an advance explains what was seen: 0 = not at all, 1 = completely.
    using Fit = std::function<double(int64_t advance)>;

    explicit OffsetEstimator(const Settings& settings);

    //  A press at "picture" (pictures since the start of the clock, with a fraction) gave something that fits "fit".
    //  False: nothing within reach fits, and nothing was learned (a wrong reading, or a press that the game missed).
    bool add(double picture, const Fit& fit);

    //  Whether the offset is known: nearly all the chance is in one place.
    bool settled() const{ return m_settled; }
    //  Tries since it was last settled.
    int unsettled_tries() const{ return m_unsettled; }
    //  The chance of the most likely place.
    double confidence() const{ return m_confidence; }
    //  The offset in use: the guess, or the last settled one.
    double offset() const{ return m_offset; }

    //  The advance that a press at "picture" most likely gave, knowing what was seen, and its share of the chance.
    //  -1: nothing fits.
    struct Likely{
        int64_t advance = -1;
        double share = 0;
    };
    Likely likely_advance(double picture, const Fit& fit) const;
    //  Knowing what was seen, the chance that the advance is one of those that "good" says 1 for. Not the same as the one
    //  above: a wild Pokemon often comes at more than one advance.
    double likely_share(double picture, const Fit& fit, const Fit& good) const;

    //  When to press for this advance. As long as what was seen fits more than one offset the press moves a few pictures
    //  each time: the same moment would give the same Pokemon and the same doubt.
    double press_for(int64_t advance) const;

    //  The chance that a press at "picture" gives this advance, with the offset in use.
    double chance(double picture, int64_t advance) const;

    //  The best moment between two pictures when more than one advance will do. "value": how good each advance is, 0 to 1.
    //  This goes by all offsets that are still possible, also when it is not settled.
    struct Best{
        double picture;
        double chance;
    };
    Best best_press(double first_picture, double last_picture, const Fit& value) const;

private:
    //  An offset is a whole number of advances and a part of a picture: a press at "picture" gives
    //  advance = steps + per_picture * floor(picture + part / PARTS).
    static constexpr int PARTS = 4;

    //  The chance for each advance minus "per_picture * whole", for a press at "whole + part / PARTS" pictures.
    std::vector<double> spread(const std::vector<double>& grid, double part_of_picture) const;
    std::vector<double> posterior() const;
    void settle();

private:
    Settings m_settings;
    int m_first;                    //  The first number of steps in the grid.
    int m_count;
    std::vector<double> m_prior;    //  Logarithms.
    std::vector<double> m_evidence;
    std::vector<double> m_now;      //  Chances.
    std::vector<double> m_used;
    bool m_settled = false;
    int m_unsettled = 0;
    double m_confidence = 0;
    double m_offset;
    bool m_known = false;               //  It was settled before.
    std::optional<double> m_far_place;  //  Where the last try pointed, when that is far from the offset in use.
};



//  A wild Pokemon gets its item some steps after it was made, when the battle starts. That number of steps does not depend
//  on when the button was pressed, but nobody measured it. This learns it from what the caught ones hold.
class ItemDelay{
public:
    ItemDelay();

    //  "end_state": the state after the Pokemon was made.
    void add(uint32_t end_state, const SpeciesFacts& species, HeldItem seen);

    bool known() const{ return m_confidence >= 0.9; }
    double confidence() const{ return m_confidence; }
    //  The most likely number, for held_item().
    uint32_t delay() const{ return m_delay; }

    //  How much this Pokemon would tell, in bits. The program goes for the ones that tell most.
    double information(uint32_t end_state, const SpeciesFacts& species) const;

private:
    std::vector<double> m_chances;
    double m_confidence = 0;
    uint32_t m_delay = 0;
};


}
}
}
#endif
