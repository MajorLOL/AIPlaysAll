/*  PokemonSwSh AutoStory: tests: the goal of the story and lost battles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <filesystem>
#include <format>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "PokemonSwSh_AutoStoryGoal.h"
#include "PokemonSwSh_AutoStoryGyms.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryWalks.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using namespace StoryTests;


namespace{


//
//  Who won a battle
//

UnitTestResult check_battle_end(CancellableScope& scope){
    struct Case{
        const char* name;
        bool loses;
        bool bars;
        bool texts;
        bool may_lose;
        const char* result;
        StoryBattleEnd end;
    };
    for (const Case& test : {
        Case{"won, by the bars", false, true, false, false, "done", StoryBattleEnd::WON},
        Case{"won, by the prize", false, false, true, false, "done", StoryBattleEnd::WON},
        Case{"won or not", false, false, false, false, "done", StoryBattleEnd::UNCLEAR},
        Case{"lost, by the bars", true, true, false, false, "battle_lost", StoryBattleEnd::LOST},
        Case{"lost, by the texts", true, false, true, false, "battle_lost", StoryBattleEnd::LOST},
        Case{"lost, by both", true, true, true, false, "battle_lost", StoryBattleEnd::LOST},
        Case{"lost as it may be", true, true, true, true, "done", StoryBattleEnd::LOST},
        Case{"lost or not", true, false, false, false, "done", StoryBattleEnd::UNCLEAR},
    }){
        MadeUpGame game(scope);
        game.loses = test.loses;
        game.shows_bars = test.bars;
        game.shows_texts = test.texts;
        game.end_boxes = 8;
        game.start_battle(4);
        const StoryResult result = mash_story(game, StoryMash{.may_lose = test.may_lose});
        if (code_of(result) != test.result || game.battle_end != test.end || game.showing != Showing::WORLD){
            return std::format("{}: {}, end {}, screen {}", test.name, text_of(result), (int)game.battle_end, (int)game.showing);
        }
        //  The next one says nothing of the last battle.
        game.start_text(3);
        if (mash_story(game, StoryMash{}) || game.battle_end != StoryBattleEnd::NO_BATTLE){
            return std::format("{}: a text after it, end {}", test.name, (int)game.battle_end);
        }
    }
    return true;
}

//  A walk through a battle that cannot be fled.
UnitTestResult check_lost_on_the_way(CancellableScope& scope){
    for (const bool loses : {false, true}){
        MadeUpGame game(scope);
        game.loses = loses;
        game.triggers = {{-1000, 2000, 1000, 2100, Showing::BATTLE, 1, 5}};
        const StoryResult result = walk_story(game, {.legs = {{0, 5000ms}}, .clear_battles = true});
        if (code_of(result) != (loses ? "battle_lost" : "done")){
            return std::format("loses {}: {}", loses, text_of(result));
        }
    }
    return true;
}


//  A text on the pitch, and the battle after it.
class LeaderSays : public MadeUpGame{
public:
    LeaderSays(CancellableScope& scope)
        : MadeUpGame(scope)
    {
        triggers = {{-1000, 3000, 1000, 3100, Showing::TEXT, 3}};
    }
protected:
    virtual void pass(Milliseconds duration) override{
        MadeUpGame::pass(duration);
        if (!m_started && triggers[0].used && showing == Showing::WORLD){
            m_started = true;
            start_battle(5);
        }
    }
private:
    bool m_started = false;
};

UnitTestResult check_leader_end(CancellableScope& scope){
    struct Case{
        const char* name;
        bool loses;
        bool bars;
        std::string before;
        std::string after;
        const char* result;
    };
    for (const Case& test : {
        Case{"won", false, true, "Beat Milo", "Go to Hulbury", "done"},
        Case{"won, and only the goal says so", false, false, "Beat Milo", "Go to Hulbury", "done"},
        Case{"won, and only the bars say so", false, true, "Beat Milo", "Beat Milo", "done"},
        Case{"won, and the goal says so against the bars", true, true, "Beat Milo", "Go to Hulbury", "done"},
        Case{"lost", true, true, "Beat Milo", "Beat Milo", "battle_lost"},
        Case{"lost, and only the goal says so", true, false, "Beat Milo", "Beat Milo", "battle_not_won"},
        Case{"lost without a goal", true, true, "", "", "battle_lost"},
        Case{"no goal and no bars", false, false, "", "", "done"},
        Case{"no goal before it", false, false, "", "Go to Hulbury", "done"},
    }){
        LeaderSays game(scope);
        game.goal = test.before;
        game.loses = test.loses;
        game.shows_bars = test.bars;
        game.battle_over = [&](bool){ game.goal = test.after; };
        const StoryResult result = beat_gym_leader(game, 15min);
        if (code_of(result) != test.result || game.showing != Showing::WORLD){
            return std::format("{}: {}, screen {}", test.name, text_of(result), (int)game.showing);
        }
    }
    return true;
}


//
//  Frames
//

UnitTestResult check_goal_frames(CancellableScope&){
    const std::optional<std::string> folder = frames_folder("menus");
    const std::string tiles = "PokemonSwSh/RotomPhoneMenuArrowFinder/";
    if (!folder || !std::filesystem::exists(UNIT_TEST_RESOURCE_PATH() + tiles)){
        return UnitTestResult(UnitTestResult::SKIPPED, "the frames are not in CommandLineTests");
    }
    //  A goal of their own each, but the first two.
    std::vector<std::pair<std::string, StoryGoal>> goals;
    std::string wrong;
    for (const std::string& file : {
        *folder + "main-menu.jpg", *folder + "menu-on-options.jpg", tiles + "Pokemon_1.png", tiles + "macOS_bright/Pokemon_1.png",
    }){
        StoryGoal goal = read_story_goal(load_test_image(file));
        if (!goal.shows()){
            wrong += file + " has no goal\n";
        }else if (!same_story_goal(goal, goal)){
            wrong += file + " is not like itself\n";
        }
        goals.emplace_back(file, std::move(goal));
    }
    for (size_t a = 0; a < goals.size(); a++){
        for (size_t b = a + 1; b < goals.size(); b++){
            //  Both of the player's own room.
            const bool same = b == 1;
            if (same_story_goal(goals[a].second, goals[b].second) != same){
                wrong += std::format("{} and {}: the same goal is {}\n", goals[a].first, goals[b].first, !same);
            }
        }
    }
    for (const std::string& name : files_in(*folder)){
        if (name != "main-menu.jpg" && name != "menu-on-options.jpg" && read_story_goal(load_test_image(*folder + name)).shows()){
            wrong += name + " has a goal\n";
        }
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


}   //  namespace


void add_tests_AutoStoryGoal(UnitTestDatabase& database){
    database.add<Test>("who won a battle", check_battle_end);
    database.add<Test>("a battle lost on the way", check_lost_on_the_way);
    database.add<Test>("a Gym Leader who wins", check_leader_end);
    database.add<Test>("frames with the goal of the story", check_goal_frames);
}



}
}
}
