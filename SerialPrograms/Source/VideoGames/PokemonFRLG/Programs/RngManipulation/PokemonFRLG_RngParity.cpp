/*  RNG Parity
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include "PokemonFRLG_RngParity.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


bool RngParityCheck::out_of_reach(const RngCalibrationHistory& history, uint64_t target_advances){
    const size_t added = history.total_results - m_results_seen;
    m_results_seen = history.total_results;
    if (added > 0){
        //  Results that waited for a later one come in together. They had the same wait on the Continue screen, so
        //  together they are one miss. A result that is no longer kept may have been an even one.
        bool all_odd = added <= history.results.size();
        for (size_t c = history.results.size() - std::min(added, history.results.size()); c < history.results.size(); c++){
            all_odd = all_odd && ((history.results[c].advance ^ target_advances) & 1);
        }
        m_odd_misses = all_odd ? m_odd_misses + 1 : 0;
    }
    return m_japanese && m_odd_misses >= MAX_ODD_MISSES;
}

std::string out_of_reach_message(uint64_t target_advances){
    const std::string wanted = target_advances % 2 == 0 ? "even" : "odd";
    const std::string reached = target_advances % 2 == 0 ? "odd" : "even";
    return "The last " + std::to_string(RngParityCheck::MAX_ODD_MISSES) + " resets all ended on an " + reached
        + " number of advances, and the target, " + std::to_string(target_advances) + ", is " + wanted + ". "
        "In the Japanese games this happens once Mystery Gift is unlocked: then this target cannot be hit, "
        "whatever the timing is. Pick a target with an " + reached + " number of advances.";
}


}
}
}
