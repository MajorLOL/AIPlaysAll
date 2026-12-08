/*  FRLG AutoStory: X items instead of training levels
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The option "X items instead of training" (experimental): which X items
 *  the lead uses in which big fight, and against which of the trainer's
 *  Pokemon. From x_items_sim.py (SerialPrograms/Scripts/PokemonFRLG/
 *  AutoStory/, --runs 200 --want 0.7): the battle simulation's best plan for
 *  each fight at the lower level the training then stops at (story_spec.py
 *  LEVELS_X, bits 16-23 of the GRIND step's p4). story_spec.py X_ITEM_PLANS
 *  is the same list: the story buys its items at the Celadon Department
 *  Store (SKIP_UNLESS_X_ITEMS). Change both together.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AutoStoryXItems_H
#define PokemonAutomation_PokemonFRLG_AutoStoryXItems_H

#include <cstddef>
#include <string>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  "items": one letter an item, in the order they are used (S X SPECIAL,
//  A X ATTACK, P X SPEED, D X DEFEND, Y X ACCURACY). "fight": the label of
//  the BATTLE step. "species": the slug of the trainer's Pokemon to use
//  them against (the one that hurts the lead least).
struct StoryXItemPlan{
    const char* starter;
    const char* fight;
    const char* species;
    const char* items;
};

inline const StoryXItemPlan STORY_X_ITEM_PLANS[] = {
    {"BULBASAUR", "Erika", "victreebel", "AA"},
    {"BULBASAUR", "Rival (Pokemon Tower)", "pidgeotto", "AA"},
    {"BULBASAUR", "Koga", "koffing", "AA"},
    {"BULBASAUR", "Giovanni (Silph Co.)", "nidorino", "SSP"},
    {"BULBASAUR", "Sabrina", "mr-mime", "SSP"},
    {"BULBASAUR", "Blaine", "ponyta", "AA"},
    {"BULBASAUR", "Giovanni (Gym)", "dugtrio", "SS"},
    {"SQUIRTLE", "Erika", "victreebel", "SSSS"},
    {"SQUIRTLE", "Koga", "koffing", "SS"},
    {"SQUIRTLE", "Rival (Silph Co.)", "pidgeot", "SS"},
    {"SQUIRTLE", "Giovanni (Silph Co.)", "kangaskhan", "SS"},
    {"SQUIRTLE", "Sabrina", "kadabra", "SSP"},
    {"SQUIRTLE", "Blaine", "growlithe", "SSP"},
    {"SQUIRTLE", "Giovanni (Gym)", "rhyhorn", "SS"},
    {"SQUIRTLE", "Rival (Route 22)", "pidgeot", "SSP"},
    {"CHARMANDER", "Rival (Silph Co.)", "growlithe", "AA"},
    {"CHARMANDER", "Giovanni (Silph Co.)", "kangaskhan", "SSD"},
    {"CHARMANDER", "Sabrina", "mr-mime", "SSP"},
    {"CHARMANDER", "Blaine", "growlithe", "AA"},
    {"CHARMANDER", "Rival (Route 22)", "growlithe", "AA"},
};

//  The plan for this fight and starter (BULBASAUR, SQUIRTLE, CHARMANDER),
//  or null: no X items in it.
inline const StoryXItemPlan* story_x_item_plan(const std::string& starter, const std::string& fight){
    for (const StoryXItemPlan& plan : STORY_X_ITEM_PLANS){
        if (starter == plan.starter && fight == plan.fight){
            return &plan;
        }
    }
    return nullptr;
}

//  "2 X SPECIAL, 1 X SPEED" for the log.
inline std::string story_x_item_list(const std::string& items){
    std::string out;
    const char letters[] = {'S', 'A', 'P', 'D', 'Y'};
    const char* names[] = {"X SPECIAL", "X ATTACK", "X SPEED", "X DEFEND", "X ACCURACY"};
    for (size_t i = 0; i < 5; i++){
        size_t count = 0;
        for (char c : items){
            count += c == letters[i] ? 1 : 0;
        }
        if (count > 0){
            out += (out.empty() ? "" : ", ") + std::to_string(count) + " " + names[i];
        }
    }
    return out;
}


}
}
}
#endif
