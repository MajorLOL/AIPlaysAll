/*  RNG Parity
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll. On a Switch, FireRed and LeafGreen use 2 random numbers per frame in the game, and 1 per frame
 *  on the Continue screen. The calibration uses that screen to get from an even to an odd advance and back.
 *
 *  A player measured 2 per frame on the Continue screen too in the Japanese game once Mystery Gift is unlocked
 *  (PokemonRNG on Discord, 2026; not measured by us). Then every reset ends on the same side of odd and even,
 *  whatever the timing is, and a target on the other side is never hit.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_RngParity_H
#define PokemonAutomation_PokemonFRLG_RngParity_H

#include <cstdint>
#include <string>
#include "CommonFramework/Language.h"
#include "PokemonFRLG_RngCalibration.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  Sees that a target cannot be reached. One per target.
class RngParityCheck{
public:
    //  Misses of an odd number of advances, all in a row, before a target counts as out of reach. Where the
    //  Continue screen does go 1 by 1, about half of all misses are odd: in a simulation 8 in a row came by
    //  chance in 1 run of 80, or of 40 with the 2 results that the Teachy TV keeps. Each miss more halves that.
    static constexpr size_t MAX_ODD_MISSES = 10;

    explicit RngParityCheck(Language language)
        : m_japanese(language == Language::Japanese)
    {}

    //  Looks at the results that are new in "history". Returns true if the target is out of reach.
    bool out_of_reach(const RngCalibrationHistory& history, uint64_t target_advances);

private:
    bool m_japanese;
    size_t m_results_seen = 0;
    size_t m_odd_misses = 0;
};

std::string out_of_reach_message(uint64_t target_advances);


}
}
}
#endif
