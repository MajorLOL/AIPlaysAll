/*  Wild PID
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "PokemonFRLG_RngTargetSearch.h"
#include "PokemonFRLG_WildPid.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace Pokemon;


size_t count_rejected_pids(const AdvRngState& state){
    const uint32_t nature = (state.s2 >> 16) % 25;
    uint32_t low = state.s3;
    size_t rejected = 0;
    while (true){
        const uint32_t high = lcrng_next(low);
        const uint32_t pid = (high & 0xFFFF0000) | (low >> 16);
        if (pid % 25 == nature){
            return rejected;
        }
        rejected++;
        low = lcrng_next(high);
    }
}

std::string wild_pid_warning(size_t rejected_pids, AdvRngMethod method, bool rod){
    const std::string count = std::to_string(rejected_pids);
    if (rejected_pids >= 300){
        return "This target most likely cannot be caught. The game throws away " + count + " Pokemon before it finds "
            "one with the right nature. That takes longer than a frame, and then it ends up with another one. "
            "Pick another target.";
    }
    if (rejected_pids >= 220){
        return "This target may be hard to catch. The game throws away " + count + " Pokemon before it finds one with "
            "the right nature. That takes most of a frame, and it can end up with another one. "
            "If the right frame is hit and the Pokemon is another one, pick another target.";
    }
    if (rod && method == AdvRngMethod::Method2 && rejected_pids <= 11){
        return "This target may never be caught with these IVs. For a Pokemon that the game finds this fast (it throws "
            "away " + count + "), players only saw Method1 and Method4 with a rod, never Method2. "
            "Its nature is the same with every method.";
    }
    return "";
}


}
}
}
