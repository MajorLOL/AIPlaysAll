/*  Wild PID
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll. How long the game searches for the PID of a wild Pokemon.
 *
 *  For a wild Pokemon the game first rolls the nature, and then makes PIDs until one has that nature. Each
 *  vertical blank uses random numbers too. One that falls behind the PID gives Method2 or Method4: other IVs.
 *  One that falls into the search gives another PID, so another Pokemon altogether. How long the search takes
 *  is fixed for a target, so for some targets the wanted Pokemon hardly ever appears, or never.
 *
 *  The limits come from players (PokemonRNG on Discord), who measured them on a GBA with Sweet Scent: in Ruby and
 *  Sapphire, and probably in FireRed and LeafGreen, it starts at about 220 PIDs. (In Emerald at about 100: it does
 *  more for each PID.) From about 300 on the search takes longer than a whole frame. Nobody measured it on a
 *  Switch, so the program only warns.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_WildPid_H
#define PokemonAutomation_PokemonFRLG_WildPid_H

#include <cstddef>
#include <string>
#include "Pokemon/Pokemon_AdvRng.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  How many PIDs the game throws away before one has the right nature. "state" is that of an AdvRngWildSearcher.
//  Not for Unown: the game searches those by their letter.
size_t count_rejected_pids(const Pokemon::AdvRngState& state);

//  What to know about a target before the hunt starts. Empty if there is nothing to say.
std::string wild_pid_warning(size_t rejected_pids, Pokemon::AdvRngMethod method, bool rod);


}
}
}
#endif
