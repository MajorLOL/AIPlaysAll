/*  AIPlaysAll Pokemon Colosseum: the Celebi of the Japanese bonus disc
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  With the Japanese bonus disc a finished Japanese game of Pokemon Colosseum
 *  gives the Celebi of Agate Village (level 10, ID 31121) to a game of the Game
 *  Boy Advance: one for each game of the Game Boy Advance, 48 in all. It is never
 *  shiny: the game makes a new one then. Its nature and IVs can be chosen.
 *
 *  The numbers come from the generator of the GameCube's games
 *  (AIPlaysAll_PokemonXdEevee.h), which only moves when something happens here:
 *  29283 steps for a Celebi that is given, 42488 for one that is not, and so on.
 *  So one Celebi or Pikachu whose IVs are known tells where the generator is, and
 *  after that it can be calculated how often to refuse, and what else to do, before
 *  the Celebi that is wanted comes.
 *
 *  The steps of each action are those that players found (blisy.net, "Ageto
 *  Celebi", read December 2026).
 *
 *  Two programs in the tile of Pokemon Colosseum:
 *
 *    - Celebi Calculator: where the generator is, and the way to a Celebi. No
 *      controller and no picture.
 *    - Refuse Celebi: does the action that takes the most repeating.
 *
 *  Experimental: the calculation was checked with one known Celebi, the programs
 *  were not tried on a console.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonAgetoCelebi_H
#define PokemonAutomation_AIPlaysAll_PokemonAgetoCelebi_H

#include <stdint.h>
#include <array>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "AIPlaysAll_PokemonXdEevee.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


void add_ageto_celebi_programs(std::vector<PanelEntry>& list);


enum class AgetoGift{ CELEBI, PIKACHU };

struct AgetoPokemon{
    uint32_t before = 0;    //  The generator right before its IVs.
    uint32_t after = 0;     //  And after its PID.
    uint32_t pid = 0;
    int nature = 0;         //  0 to 24, see xd_nature_names().
    XdStats ivs{};          //  HP, Attack, Defense, Sp. Atk, Sp. Def, Speed.

    std::string to_str() const;
};
AgetoPokemon ageto_pokemon(AgetoGift gift, uint32_t before);
//  The stats at a level, without a battle since it came.
XdStats ageto_stats(AgetoGift gift, const AgetoPokemon& pokemon, int level);

//  What the summary says of it, at one level or more: the more Rare Candies, the
//  better its IVs are known.
struct AgetoSeen{
    AgetoGift gift = AgetoGift::CELEBI;
    int nature = 0;
    struct AtLevel{
        int level;
        XdStats stats;
    };
    std::vector<AtLevel> levels;
};
//  The IVs that fit, for each of the six.
std::array<std::vector<int>, 6> ageto_ivs(const AgetoSeen& seen);
//  Every place of the generator that gives this Pokemon, "most" at the most.
std::vector<AgetoPokemon> ageto_places(const AgetoSeen& seen, size_t most);


//  Steps of the generator.
constexpr uint32_t AGETO_GIVE = 29283;          //  A Celebi that is given, all of it.
constexpr uint32_t AGETO_GIVE_FIRST = 29278;    //  And until its IVs.
constexpr uint32_t AGETO_REFUSE = 42488;
constexpr uint32_t AGETO_FULL_PARTY = 32048;
constexpr uint32_t AGETO_PIKACHU = 7;
constexpr uint32_t AGETO_HOVER = 2792;

//  What to do before the Celebi is received, in any order.
struct AgetoWay{
    uint32_t refuse = 0;        //  "No" when it asks if you want to share it.
    uint32_t full_party = 0;    //  "Yes", with six Pokemon in the party.
    uint32_t pikachu = 0;       //  Receive Pikachu, and take the memory card out.

    uint32_t actions() const{ return refuse + full_party + pikachu; }
    uint64_t steps() const{
        return (uint64_t)refuse * AGETO_REFUSE + (uint64_t)full_party * AGETO_FULL_PARTY + (uint64_t)pikachu * AGETO_PIKACHU;
    }
};
//  The way with the fewest actions that is exactly this long.
std::optional<AgetoWay> ageto_way(uint64_t steps, uint32_t most_pikachu);

struct AgetoTarget{
    uint64_t steps = 0;     //  From now until the receiving begins.
    AgetoWay way;
    AgetoPokemon celebi;
};
//  The Celebi with this nature (-1: any) and at least these IVs that can be
//  reached within "most_steps", the fewest actions first.
std::vector<AgetoTarget> ageto_targets(
    uint32_t now, int nature, const XdStats& least_ivs, uint64_t most_steps, uint32_t most_pikachu
);


//  "わけてあげるかな？" is in the text: the question if you want to share Celebi.
bool ageto_asks(const std::string& text);


void add_tests_PokemonAgetoCelebi(UnitTestDatabase& database);



}
}
#endif
