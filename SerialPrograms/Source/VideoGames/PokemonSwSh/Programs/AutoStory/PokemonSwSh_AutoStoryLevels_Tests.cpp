/*  PokemonSwSh AutoStory: tests: the trainers of the story and the levels they need
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cstdlib>
#include <format>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include "AIPlaysAll/Showdown/Showdown_Dex.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Moves.h"
#include "VideoGames/PokemonSwSh/PkmnLib/PokemonSwSh_PkmnLib_Pokemon.h"
#include "PokemonSwSh_AutoStoryLevels.h"
#include "PokemonSwSh_AutoStoryPlan.h"
#include "PokemonSwSh_AutoStoryTrainers.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace StoryTests;


namespace{


UnitTestResult check_trainers(CancellableScope&){
    using namespace AIPlaysAll::Showdown;
    const std::shared_ptr<const Dex> dex = Dex::get(8);
    std::string wrong;
    const auto check = [&](const std::string& where, const StoryFoe& foe){
        const uint16_t species = dex->find_species(foe.species);
        //  By the same name: not what a shorter one is found as.
        if (species == 0 || dex->species(species).id != to_showdown_id(foe.species)){
            wrong += std::format("{}: there is no {}\n", where, foe.species);
        }
        if (foe.moves.empty() || foe.moves.size() > 4){
            wrong += std::format("{}: {} has {} moves\n", where, foe.species, foe.moves.size());
        }
        for (const std::string& move : foe.moves){
            const M id = dex->find_move(move);
            if (id == M::NONE || to_showdown_id(dex->move(id).name) != to_showdown_id(move)){
                wrong += std::format("{}: there is no move {}\n", where, move);
            }
        }
        if (!foe.ability.empty() && dex->find_ability(foe.ability) == A::NONE){
            wrong += std::format("{}: there is no ability {}\n", where, foe.ability);
        }
        if (foe.level < 2 || foe.level > 65){
            wrong += std::format("{}: level {} of {}\n", where, foe.level, foe.species);
        }
    };

    std::set<std::string> ids;
    size_t versions[3] = {};
    for (const StoryBattle& battle : story_battles()){
        if (!ids.insert(battle.id).second){
            wrong += std::format("{} is there twice\n", battle.id);
        }
        versions[(size_t)battle.version]++;
        const size_t least = battle.kind == StoryBattleKind::SINGLE ? 1 : 2;
        if (battle.foes.size() < least || battle.foes.size() > 6){
            wrong += std::format("{}: {} Pokemon\n", battle.id, battle.foes.size());
        }
        for (const StoryFoe& foe : battle.foes){
            check(battle.id, foe);
            if (story_base_experience(foe.species) == 0){
                wrong += std::format("{}: no experience for {}\n", battle.id, foe.species);
            }
            if (foe.max != StoryMax::NO && !battle.dynamax){
                wrong += std::format("{}: {} cannot Dynamax here\n", battle.id, foe.species);
            }
        }
    }
    for (const StoryFoe& foe : story_partner()){
        check("Hop", foe);
    }
    //  A gym and a match of the finals differ.
    if (versions[1] != 6 || versions[2] != 6 || versions[0] < 40){
        wrong += std::format("{} battles in both, {} in Sword, {} in Shield\n", versions[0], versions[1], versions[2]);
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}

//  The trios have what the Max Lair gives.
UnitTestResult check_trios(CancellableScope&){
    using namespace AIPlaysAll::Showdown;
    const std::shared_ptr<const Dex> dex = Dex::get(8);
    std::string wrong;
    for (const StoryTrio& trio : typical_story_trios()){
        for (const StoryFighter& fighter : trio.team){
            const papkmnlib::Pokemon& rental = papkmnlib::get_pokemon(fighter.slug);
            if (dex->find_species(fighter.species) == 0){
                wrong += std::format("there is no {}\n", fighter.species);
            }
            if (to_showdown_id(fighter.ability) != to_showdown_id(rental.ability())){
                wrong += std::format("{} has {}\n", fighter.slug, rental.ability());
            }
            for (size_t c = 0; c < fighter.moves.size(); c++){
                if (to_showdown_id(fighter.moves[c]) != to_showdown_id(rental.move(c).name())){
                    wrong += std::format("{}: move {} is {}\n", fighter.slug, c + 1, rental.move(c).name());
                }
            }
        }
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}

UnitTestResult check_experience(CancellableScope&){
    struct Case{
        StoryGrowth growth;
        int level;
        int64_t experience;
    };
    //  The last one is what a level 100 has.
    for (const Case& item : {
        Case{StoryGrowth::MEDIUM_FAST, 65, 274625}, Case{StoryGrowth::MEDIUM_FAST, 100, 1000000},
        Case{StoryGrowth::MEDIUM_SLOW, 100, 1059860}, Case{StoryGrowth::SLOW, 100, 1250000},
    }){
        const int64_t experience = story_experience(item.growth, item.level);
        if (experience != item.experience || story_level(item.growth, experience) != item.level || story_level(item.growth, experience - 1) != item.level - 1){
            return std::format("level {} has {} experience", item.level, experience);
        }
    }
    //  The same level: base * level / 5, and one more.
    if (story_foe_experience(100, 65, 65, true) != 1301 || story_foe_experience(100, 65, 65, false) != 651){
        return "the experience for a foe is wrong";
    }
    return UnitTestResult(true);
}

//  The level that the training checkpoints lead to. 0: they are wrong.
int trained_level(std::string& wrong){
    int before = STORY_CATCH_LEVEL;
    size_t rounds = 0;
    for (const auto& [name, text] : swsh_autostory_checkpoint_json()){
        const JsonValue json = parse_json(text);
        const JsonObject& checkpoint = json.to_object_throw().get_object_throw("checkpoint");
        std::string actions;
        std::string last;
        //  The first step with this action has to be the last one of all.
        std::string skip_to;
        size_t ends = 0;
        int level = 0;
        for (const JsonValue& event : checkpoint.get_array_throw("events")){
            const JsonObject& step = event.to_object_throw();
            const std::string& action = step.get_string_throw("action");
            ends += action == skip_to ? 1 : 0;
            last = action;
            if (action == "skip_if_level"){
                skip_to = step.get_object_throw("args").get_string_throw("to");
            }
            if (action != "train_in_grass" && action != "skip_if_level"){
                actions += action == "heal_at_center" ? "heal " : "";
                continue;
            }
            actions += action == "train_in_grass" ? "train " : "skip ";
            const int here = (int)step.get_object_throw("args").get_integer_throw("level");
            if (level != 0 && level != here){
                wrong += std::format("{}: levels {} and {}\n", name, level, here);
            }
            level = here;
        }
        if (level == 0){
            continue;
        }
        rounds++;
        //  A lost round costs little when each one ends healed, with a save.
        if (last != skip_to || ends != 1 || actions != "skip train heal " || level < before || level > before + 5){
            wrong += std::format("{}: {}to level {} after {}\n", name, actions, level, before);
        }
        before = level;
    }
    if (rounds != 10){
        wrong += std::format("{} rounds of training\n", rounds);
    }
    return before;
}

//  The levels of the training are enough for a good lead.
UnitTestResult check_levels(CancellableScope&){
    if (const char* runs = std::getenv("AIPLAYSALL_SWSH_LEVELS")){
        std::cout << story_level_report(std::max(1, std::atoi(runs))) << std::endl;
    }

    std::string wrong;
    const int trained = trained_level(wrong);
    const StoryTrio& trio = typical_story_trios().front();
    const std::vector<StoryBattle>& battles = story_battles();
    const std::vector<StoryLevels> untrained = story_levels_without_training(trio, StoryVersion::SWORD);
    for (size_t c = 0; c < battles.size(); c++){
        if (untrained[c][0] < STORY_CATCH_LEVEL || untrained[c][0] > 75 || (c > 0 && untrained[c][0] < untrained[c - 1][0])){
            wrong += std::format("{}: level {} without training\n", battles[c].id, untrained[c][0]);
        }
    }

    const StoryHelp help{.heal_before_eternatus = true, .eternatus_joins = true};
    const auto play = [&](int lead, const std::string& first, const std::string& last, double least){
        const std::vector<std::optional<double>> won =
            play_story_battles(trio, story_levels_of(trio, lead), StoryVersion::SWORD, help, 20);
        bool on = false;
        for (size_t c = 0; c < battles.size(); c++){
            on |= battles[c].id == first;
            if (on && won[c].value_or(1) < least){
                wrong += std::format("{} at level {}: {:.0f}%\n", battles[c].id, lead, *won[c] * 100);
            }
            if (battles[c].id == last){
                break;
            }
        }
    };
    //  Before the training, and after it. Each one can be tried again.
    play(STORY_CATCH_LEVEL, "route_6_grunt_1", "semifinal_hop", 0.8);
    play(trained, "semifinal_marnie", "champion_leon", 0.6);
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


}   //  namespace


//  With AIPLAYSALL_SWSH_LEVELS=100 the test of the levels prints the whole table
//  (100 runs of the story for each level, some minutes).
void add_tests_AutoStoryLevels(UnitTestDatabase& database){
    database.add<Test>("the trainers", check_trainers);
    database.add<Test>("the Pokemon of the Max Lair", check_trios);
    database.add<Test>("experience", check_experience);
    database.add<Test>("the levels the story needs", check_levels);
}



}
}
}
