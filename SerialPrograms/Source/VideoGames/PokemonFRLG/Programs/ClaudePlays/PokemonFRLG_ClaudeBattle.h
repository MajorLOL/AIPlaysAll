/*  Pokemon FRLG AI Plays: the best move, from the game's memory
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll's own file.
 *
 *  In the emulator mGBA the program can read what the game keeps of a battle:
 *  both that fight, with their moves, stats and raised stats. This turns it into
 *  a situation for the calculator of every generation
 *  (AIPlaysAll/ClaudePlays/ClaudePlays_BattleBrain.h), and its answer into a few
 *  lines for the AI. On a Switch there is no memory to read, and nothing of this
 *  is used.
 *
 *  Where it is: at the same distance before the player's party in FireRed and
 *  LeafGreen, 1.0 and 1.1 (from the symbol files of the pret/pokefirered
 *  disassembly). In another version it may be elsewhere: so it is only used when
 *  both that fight are the same Pokemon as in the two parties. Tested on made-up
 *  memory only, not yet on a real mGBA.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_ClaudeBattle_H
#define PokemonAutomation_PokemonFRLG_ClaudeBattle_H

#include <functional>
#include <optional>
#include <string>
#include "AIPlaysAll/AIPlaysAll_FrlgMemory.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_BattleBrain.h"

namespace PokemonAutomation{
class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonFRLG{


struct MemoryBattle{
    AIPlaysAll::ClaudePlays::BattleBrain::Situation situation;
    //  A wild Pokemon: it can be caught.
    bool wild = false;
    //  A ghost of the Pokemon Tower that nobody can hit without the SILPH SCOPE.
    bool ghost = false;
};

//  What the advice leaves out: the rules of a challenge
//  (PokemonFRLG_ClaudeChallenge.h). Nothing in it: no limits.
struct BattleLimits{
    //  Why one of the party may not come in, or empty.
    std::function<std::string(const AIPlaysAll::FrlgMemory::PartyMon&)> may_not_fight;
    //  Not empty: why no ball may be thrown at the wild Pokemon.
    std::string may_not_catch;
};

//  The battle that goes on, between two. Nothing for a double battle, one by
//  link, the Safari Zone and the lesson in catching, or when this is not (or no
//  longer) a battle. Throws what "read" throws.
std::optional<MemoryBattle> read_battle(
    const AIPlaysAll::FrlgMemory::ReadMemory& read,
    const AIPlaysAll::FrlgMemory::Snapshot& snapshot,
    const BattleLimits& limits = BattleLimits()
);

//  For the AI, while the battle's menu is open: the best choices of this turn,
//  and for a wild one how to catch it. Empty: nothing is known.
std::string battle_advice(
    const AIPlaysAll::FrlgMemory::ReadMemory& read,
    const AIPlaysAll::FrlgMemory::Snapshot& snapshot,
    const BattleLimits& limits = BattleLimits()
);


void add_tests_ClaudeBattle(UnitTestDatabase& database);


}
}
}
#endif
