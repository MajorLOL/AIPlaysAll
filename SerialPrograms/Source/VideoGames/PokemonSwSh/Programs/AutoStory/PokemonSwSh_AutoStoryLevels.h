/*  PokemonSwSh AutoStory: which level the story needs
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Works out the battles of the story (PokemonSwSh_AutoStoryTrainers) one after
 *  the other, with three Pokemon as the Max Lair gives them: how often is each one
 *  won at a level? The levels in the training checkpoints come from it.
 *
 *  Single battles use the battles of Pokemon Showdown. Those of two against two
 *  only count the damage: nothing of status, stat changes and abilities that work
 *  on their own.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStoryLevels_H
#define PokemonAutomation_PokemonSwSh_AutoStoryLevels_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <optional>
#include <string>
#include <vector>
#include "PokemonSwSh_AutoStoryTrainers.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


enum class StoryGrowth{
    MEDIUM_FAST,
    MEDIUM_SLOW,
    SLOW,
};

//  One of the player's, as the scientist of the Max Lair hands it over.
struct StoryFighter{
    //  In MaxLair/rental_pokemon.json.
    std::string slug;
    //  Names as Pokemon Showdown writes them.
    std::string species;
    std::string ability;
    std::vector<std::string> moves;
    StoryGrowth growth = StoryGrowth::MEDIUM_FAST;
};

struct StoryTrio{
    std::string name;
    std::array<StoryFighter, 3> team;
};
const std::vector<StoryTrio>& typical_story_trios();
//  What the Max Lair gives.
constexpr int STORY_CATCH_LEVEL = 65;


//  The experience of a level in all.
int64_t story_experience(StoryGrowth growth, int level);
int story_level(StoryGrowth growth, int64_t experience);
//  For one foe. "fought": was out against it; the others of the party get half.
int story_foe_experience(int base, int foe_level, int level, bool fought);

using StoryLevels = std::array<int, 3>;
//  The first is at "lead", and the others got half of its experience.
StoryLevels story_levels_of(const StoryTrio& trio, int lead);
//  The levels before each of story_battles() when nothing is trained and the
//  first fights every battle.
std::vector<StoryLevels> story_levels_without_training(const StoryTrio& trio, StoryVersion version);


//  What helps the party besides its levels.
struct StoryHelp{
    //  With the medicine of the bag, between Chairman Rose and Eternatus.
    bool heal_before_eternatus = false;
    //  The caught Eternatus is the fourth of the party against Leon.
    bool eternatus_joins = false;
};

//  How often each of story_battles() is won at the first try, 0 to 1. Nothing: it
//  is not in this version. After a lost one the save is loaded and it is tried
//  again, as the program does.
std::vector<std::optional<double>> play_story_battles(
    const StoryTrio& trio, const StoryLevels& levels, StoryVersion version, const StoryHelp& help, int runs, uint64_t seed = 1
);

//  A table of all of it, for people.
std::string story_level_report(int runs);


}
}
}
#endif
