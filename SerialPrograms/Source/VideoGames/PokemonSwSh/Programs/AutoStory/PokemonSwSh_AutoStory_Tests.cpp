/*  PokemonSwSh AutoStory: tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The steps play a made-up game here: a flat world with walls, texts, doors
 *  and battles. The screen readers are held to dayfine's frames of a Switch
 *  (GamePilot, MIT), which the CI puts in CommandLineTests.
 *
 */

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "Tests/ImageUnitTest.h"
#include "PokemonSwSh_AutoStory.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryMotion.h"
#include "PokemonSwSh_AutoStoryNewGame.h"
#include "PokemonSwSh_AutoStoryPlan.h"
#include "PokemonSwSh_AutoStoryScreens.h"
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
//  Walks
//

struct WalkCase{
    const char* name;
    StoryWalk walk;
    std::vector<Wall> walls;
    std::vector<Trigger> triggers;
    const char* result;
    //  Where the player is after it, and how far off that may be.
    double x;
    double y;
    double tolerance = 80;
    size_t fled = 0;
    std::vector<Area> areas = {};
};

const std::vector<WalkCase>& walk_cases(){
    static const std::vector<WalkCase> cases{
        {
            .name = "all legs", .walk = {.legs = {{180, 700ms}, {90, 3000ms}}},
            .walls = {}, .triggers = {}, .result = "done", .x = 3000, .y = -700
        },
        {
            .name = "into a door", .walk = {.legs = {{90, 1000ms}, {0, 8000ms}}, .end = StoryWalkEnd::FADE_BLACK},
            .walls = {}, .triggers = {{500, 2000, 1500, 2100, Showing::FADE}}, .result = "done", .x = 1000, .y = 2050
        },
        {
            .name = "into a scene", .walk = {.legs = {{0, 8000ms}}, .end = StoryWalkEnd::DIALOG},
            .walls = {}, .triggers = {{-100, 5000, 100, 5100, Showing::TEXT}}, .result = "done", .x = 0, .y = 5050
        },
        {
            .name = "the end does not show", .walk = {.legs = {{0, 2000ms}}, .end = StoryWalkEnd::DIALOG},
            .walls = {}, .triggers = {}, .result = "walk_no_end", .x = 0, .y = 2000
        },
        {
            .name = "to a wall", .walk = {.legs = {{90, 8000ms}}, .end = StoryWalkEnd::WALL},
            .walls = {{3000, -9000, 9000, 9000}}, .triggers = {}, .result = "done", .x = 3000, .y = 0
        },
        {
            .name = "no wall", .walk = {.legs = {{90, 2000ms}}, .end = StoryWalkEnd::WALL},
            .walls = {}, .triggers = {}, .result = "walk_no_wall", .x = 3000, .y = 0
        },
        {
            .name = "a short way to a wall", .walk = {.legs = {{180, 300ms}, {270, 300ms}}, .end = StoryWalkEnd::WALL},
            .walls = {{-9000, -9000, -250, 9000}}, .triggers = {}, .result = "done", .x = -250, .y = -300
        },
        {
            .name = "at the wall already", .walk = {.legs = {{0, 300ms}}, .end = StoryWalkEnd::WALL},
            .walls = {{-9000, 1, 9000, 9000}}, .triggers = {}, .result = "done", .x = 0, .y = 0
        },
        {
            .name = "around something", .walk = {.legs = {{0, 5000ms}}},
            .walls = {{-300, 2000, 300, 2200}}, .triggers = {}, .result = "done", .x = 520, .y = 5300, .tolerance = 400
        },
        {
            //  A console shows no frame of the last 130 ms.
            .name = "something near the end", .walk = {.legs = {{0, 1000ms}}},
            .walls = {{-300, 600, 300, 9000}}, .triggers = {}, .result = "done", .x = 520, .y = 1240, .tolerance = 100
        },
        {
            .name = "stuck", .walk = {.legs = {{0, 5000ms}}},
            .walls = {{-3000, 2000, 3000, 9000}}, .triggers = {}, .result = "walk_stalled", .x = 0, .y = 2000, .tolerance = 700
        },
        {
            //  01.03 past the door of Hop's house, into the corner of the flowers
            //  and the bushes, and from there back to the door.
            .name = "into a corner, and back from it to the door",
            .walk = {.legs = {{90, 6000ms}, {65, 10000ms}, {270, 950ms}, {0, 5000ms}}, .end = StoryWalkEnd::FADE_BLACK},
            .walls = {{8000, 3600, 12400, 9000}, {12980, 3600, 14000, 9000}, {13500, -9000, 20000, 9000}},
            .triggers = {{12400, 3700, 12980, 3900, Showing::FADE}}, .result = "done", .x = 12550, .y = 3750, .tolerance = 100
        },
        {
            .name = "into a corner, and back from it to beside the door",
            .walk = {.legs = {{90, 6000ms}, {65, 10000ms}, {270, 950ms}, {0, 5000ms}}, .end = StoryWalkEnd::FADE_BLACK},
            .walls = {{8000, 3600, 12650, 9000}, {13230, 3600, 14000, 9000}, {13500, -9000, 20000, 9000}},
            .triggers = {{12650, 3700, 13230, 3900, Showing::FADE}}, .result = "done", .x = 12850, .y = 3750, .tolerance = 200
        },
        {
            .name = "stuck early in a leg", .walk = {.legs = {{0, 9000ms}, {90, 5000ms}}, .end = StoryWalkEnd::FADE_BLACK},
            .walls = {{-3000, 2000, 3000, 9000}}, .triggers = {}, .result = "walk_stalled", .x = 0, .y = 2000, .tolerance = 700
        },
        {
            .name = "a wall at the end of its time", .walk = {.legs = {{0, 9000ms}}, .by_clock = true},
            .walls = {{-3000, 7500, 3000, 9000}}, .triggers = {}, .result = "done", .x = 0, .y = 7500, .tolerance = 700
        },
        {
            .name = "a wall at the end of its time, without the clock", .walk = {.legs = {{0, 9000ms}}},
            .walls = {{-3000, 7500, 3000, 9000}}, .triggers = {}, .result = "walk_stalled", .x = 0, .y = 7500, .tolerance = 700
        },
        {
            .name = "a wall long before the end of its time", .walk = {.legs = {{0, 9000ms}}, .by_clock = true},
            .walls = {{-3000, 2000, 3000, 9000}}, .triggers = {}, .result = "walk_stalled", .x = 0, .y = 2000, .tolerance = 700
        },
        {
            .name = "a wild battle on the way", .walk = {.legs = {{90, 6000ms}}, .clear_battles = true},
            .walls = {}, .triggers = {{2000, -100, 2100, 100, Showing::BATTLE}}, .result = "done",
            .x = 6000, .y = 0, .tolerance = 400, .fled = 1
        },
        {
            .name = "a battle on a plain walk", .walk = {.legs = {{90, 6000ms}, {0, 1000ms}}},
            .walls = {}, .triggers = {{2000, -100, 2100, 100, Showing::BATTLE}}, .result = "walk_stalled", .x = 2000, .y = 0, .tolerance = 100
        },
        {
            .name = "battles, then the wall", .walk = {.legs = {{90, 9000ms}}, .end = StoryWalkEnd::WALL, .clear_battles = true},
            .walls = {{4000, -9000, 9000, 9000}},
            .triggers = {{1000, -100, 1100, 100, Showing::BATTLE}, {2500, -100, 2600, 100, Showing::BATTLE}},
            .result = "done", .x = 4000, .y = 0, .tolerance = 80, .fled = 2
        },
        {
            .name = "into an area", .walk = {.legs = {{0, 9000ms}}, .end = StoryWalkEnd::AREA, .area = "Bridge Field"},
            .walls = {}, .triggers = {}, .result = "done", .x = 0, .y = 3550, .tolerance = 150, .fled = 0,
            .areas = {{-9000, 0, 9000, 2999, "Motostoke Riverbank"}, {-9000, 3000, 9000, 20000, "Bridge Field"}}
        },
        {
            .name = "into the wrong area", .walk = {.legs = {{0, 6000ms}}, .end = StoryWalkEnd::AREA, .area = "Bridge Field"},
            .walls = {}, .triggers = {}, .result = "wrong_area", .x = 0, .y = 6000, .tolerance = 80, .fled = 0,
            .areas = {{-9000, 3000, 9000, 20000, "Stony Wilderness"}}
        },
        {
            .name = "into no area", .walk = {.legs = {{0, 6000ms}}, .end = StoryWalkEnd::AREA, .area = "Bridge Field"},
            .walls = {}, .triggers = {}, .result = "no_area_banner", .x = 0, .y = 6000
        },
        {
            .name = "the name shows after the walk", .walk = {.legs = {{0, 3200ms}}, .area = "Bridge Field"},
            .walls = {}, .triggers = {}, .result = "done", .x = 0, .y = 3200, .tolerance = 80, .fled = 0,
            .areas = {{-9000, 3000, 9000, 20000, "Bridge Field"}}
        },
        {
            .name = "the name shows on the way to a wall",
            .walk = {.legs = {{0, 9000ms}}, .end = StoryWalkEnd::WALL, .earliest_end = 3000ms, .area = "Bridge Field"},
            .walls = {{-9000, 5000, 9000, 9000}}, .triggers = {}, .result = "done", .x = 0, .y = 5000, .tolerance = 80, .fled = 0,
            .areas = {{-9000, 2000, 9000, 20000, "Bridge Field"}}
        },
        {
            .name = "a wall right behind the border",
            .walk = {.legs = {{0, 9000ms}}, .end = StoryWalkEnd::WALL, .area = "Bridge Field"},
            .walls = {{-9000, 5000, 9000, 9000}}, .triggers = {}, .result = "done", .x = 0, .y = 5000, .tolerance = 80, .fled = 0,
            .areas = {{-9000, 0, 9000, 4899, "Motostoke Riverbank"}, {-9000, 4900, 9000, 20000, "Bridge Field"}}
        },
        {
            .name = "a wall in the wrong area",
            .walk = {.legs = {{0, 9000ms}}, .end = StoryWalkEnd::WALL, .area = "Bridge Field"},
            .walls = {{-9000, 5000, 9000, 9000}}, .triggers = {}, .result = "wrong_area", .x = 0, .y = 5000, .tolerance = 80, .fled = 0,
            .areas = {{-9000, 0, 9000, 20000, "Motostoke Riverbank"}}
        },
        {
            .name = "around something before the earliest wall",
            .walk = {.legs = {{0, 9000ms}}, .end = StoryWalkEnd::WALL, .earliest_end = 3000ms},
            .walls = {{-300, 1500, 300, 1700}, {-9000, 5000, 9000, 9000}}, .triggers = {},
            .result = "done", .x = 520, .y = 5000, .tolerance = 400
        },
        {
            .name = "a battle in the Wild Area", .walk = {.legs = {{90, 6000ms}}, .clear_battles = true, .free_camera = true},
            .walls = {}, .triggers = {{2000, -100, 2100, 100, Showing::BATTLE}}, .result = "done",
            .x = 6000, .y = 0, .tolerance = 400, .fled = 1
        },
    };
    return cases;
}

UnitTestResult check_walk(const WalkCase& test, bool console, CancellableScope& scope){
    MadeUpGame game(scope);
    if (console){
        game.like_a_console();
    }
    game.walls = test.walls;
    game.triggers = test.triggers;
    game.areas = test.areas;
    game.free_camera = test.walk.free_camera;
    const StoryResult result = walk_story(game, test.walk);
    if (code_of(result) != test.result){
        return std::format("expected {}, got {} at ({:.0f}, {:.0f})", test.result, text_of(result), game.x, game.y);
    }
    //  It sees what stops the player later.
    if (std::hypot(game.x - test.x, game.y - test.y) > test.tolerance + (console ? 150 : 0)){
        return std::format("expected to be at ({:.0f}, {:.0f}), is at ({:.0f}, {:.0f})", test.x, test.y, game.x, game.y);
    }
    if (game.fled != test.fled){
        return std::format("expected {} battles, got {}", test.fled, game.fled);
    }
    if (std::abs(std::remainder(game.camera, 360)) > 2){
        return std::format("the camera was left at {:.0f} degrees", game.camera);
    }
    return true;
}

//  Between two tries at a walk, right after the player walked into something on
//  their left.
UnitTestResult check_battle_after_stall(CancellableScope& scope){
    class LateBattle : public MadeUpGame{
    public:
        using MadeUpGame::MadeUpGame;
        virtual void log(std::string_view line) override{
            MadeUpGame::log(line);
            if (line.starts_with("Walk: something is in the way.")){
                start_battle(0);
            }
        }
    };
    LateBattle game(scope);
    game.free_camera = true;
    game.walls = {{-9000, -300, -1000, 500}};
    const StoryResult result = walk_story(game, {.legs = {{270, 1500ms}, {0, 6000ms}}, .clear_battles = true, .free_camera = true});
    if (result || game.fled != 1 || std::abs(std::remainder(game.camera, 360)) > 2 || game.y < 6000){
        return std::format("{}, {} battles, the camera at {:.0f}, y {:.0f}", text_of(result), game.fled, game.camera, game.y);
    }
    return true;
}

UnitTestResult check_camera(CancellableScope& scope){
    MadeUpGame game(scope);
    if (const StoryResult result = turn_story_camera(game, -90); result || std::abs(game.camera - 270) > 1){
        return std::format("to the left: {}, the camera is at {:.0f}", text_of(result), game.camera);
    }
    //  The battle puts it behind the player.
    game.free_camera = true;
    game.facing = 180;
    game.start_battle(0);
    if (const StoryResult result = turn_story_camera(game, 45); result || std::abs(game.camera - 225) > 1 || game.fled != 1){
        return std::format("after a battle: {}, the camera is at {:.0f}", text_of(result), game.camera);
    }
    if (const StoryResult result = toggle_story_bike(game); result || !game.on_bike){
        return "not on the bike: " + text_of(result);
    }
    return true;
}

UnitTestResult check_unknown_names(CancellableScope& scope){
    //  Not in English: every banner counts, but the one of the start.
    class OtherLanguage : public MadeUpGame{
    public:
        using MadeUpGame::MadeUpGame;
        virtual bool is_english() const override{
            return false;
        }
    };
    {
        OtherLanguage game(scope);
        game.areas = {{-9000, 3000, 9000, 20000, "Dusty Bowl"}};
        const StoryResult result = walk_story(game, {.legs = {{0, 9000ms}}, .end = StoryWalkEnd::AREA, .area = "Bridge Field"});
        if (result || std::abs(game.y - 3550) > 150){
            return std::format("{} at {:.0f}", text_of(result), game.y);
        }
    }
    //  07.06, right after its save was loaded, or some time later. The banner
    //  can also come when the player is on the way already.
    for (const Milliseconds waited : {0ms, 3000ms, 10000ms}){
        OtherLanguage game(scope);
        game.free_camera = true;
        game.areas = {{-9000, -9000, 9000, 6999, "Stony Wilderness"}, {-9000, 7000, 9000, 20000, "Dusty Bowl"}};
        game.load();
        game.wait(waited);
        const StoryResult result = walk_story(game, {
            .legs = {{270, 1500ms}, {0, 14000ms}}, .end = StoryWalkEnd::AREA, .clear_battles = true,
            .free_camera = true, .area = "Dusty Bowl"
        });
        if (result || std::abs(game.y - 7550) > 150){
            return std::format("07.06, {} ms after its load: {} at {:.0f}", waited.count(), text_of(result), game.y);
        }
    }
    return true;
}


//  A door that holds the player still for a while before it fades. After it, the player
//  can walk right away.
UnitTestResult check_slow_door(CancellableScope& scope){
    class SlowDoor : public MadeUpGame{
    public:
        using MadeUpGame::MadeUpGame;
        Milliseconds opens_after = 0ms;
        bool opened = false;
    protected:
        virtual void pass(Milliseconds duration) override{
            MadeUpGame::pass(duration);
            if (showing != Showing::UNKNOWN){
                return;
            }
            m_waited += duration;
            if (m_waited >= opens_after){
                opened = true;
                triggers.clear();
                start({.x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .what = Showing::FADE});
            }
        }
    private:
        Milliseconds m_waited = 0ms;
    };
    for (Milliseconds after = 0ms; after <= 6000ms; after += 500ms){
        SlowDoor game(scope);
        game.like_a_console();
        game.opens_after = after;
        game.triggers = {{-500, 2000, 500, 2100, Showing::UNKNOWN}};
        const StoryResult result = walk_story(game, {.legs = {{0, 8000ms}}, .end = StoryWalkEnd::FADE_BLACK});
        if (result || game.y > 2300){
            return std::format("a door that opens after {} ms: {}, at {:.0f}", after.count(), text_of(result), game.y);
        }
    }
    return true;
}

//  An X that comes too soon after a scene is lost.
UnitTestResult check_lost_x(CancellableScope& scope){
    class DeafGame : public MadeUpGame{
    public:
        using MadeUpGame::MadeUpGame;
        virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
            if (button == BUTTON_X){
                x_presses++;
                if (x_presses <= lost){
                    wait(hold + release);
                    return;
                }
            }
            MadeUpGame::press(button, hold, release);
        }
        size_t lost = 0;
        size_t x_presses = 0;
    };
    for (const size_t lost : {0, 1, 2, 3}){
        DeafGame game(scope);
        game.lost = lost;
        const StoryResult result = open_story_menu(game);
        if (code_of(result) != (lost < 3 ? "done" : "menu_not_open") || game.x_presses != std::min<size_t>(lost + 1, 3)){
            return std::format("{} lost: {} after {} presses", lost, text_of(result), game.x_presses);
        }
    }
    //  Not into a text or a battle again and again.
    for (const bool battle : {false, true}){
        DeafGame game(scope);
        battle ? game.start_battle(0) : game.start_text(2);
        const StoryResult result = open_story_menu(game);
        if (code_of(result) != "menu_not_open" || game.x_presses != 1){
            return std::format("in a {}: {} after {} presses", battle ? "battle" : "text", text_of(result), game.x_presses);
        }
    }
    return true;
}


//
//  Text and battles
//

UnitTestResult check_text(CancellableScope& scope){
    for (const bool with_b : {false, true}){
        MadeUpGame game(scope);
        game.start_text(12);
        //  A would talk to them again.
        size_t talked = 0;
        game.talk = [&]{ talked++; };
        const StoryResult result = mash_story(game, StoryMash{.with_b = with_b});
        if (result || game.showing != Showing::WORLD || talked != 0){
            return std::format("{}, talked again {} times", text_of(result), talked);
        }
    }
    return true;
}

UnitTestResult check_battle(CancellableScope& scope){
    MadeUpGame game(scope);
    game.start_battle(4);
    const StoryResult result = mash_story(game, StoryMash{});
    if (result || game.moves_used != std::vector<size_t>{2, 2, 2, 2}){
        return std::format("{}, {} moves used", text_of(result), game.moves_used.size());
    }
    return true;
}

UnitTestResult check_no_escape(CancellableScope& scope){
    //  A trainer: running does not work, so it fights.
    MadeUpGame game(scope);
    game.start_battle(2);
    const StoryResult result = mash_story(game, StoryMash{.flee = true});
    if (result || game.fled != 0 || game.moves_used.size() != 2){
        return std::format("{}, {} moves used", text_of(result), game.moves_used.size());
    }
    return true;
}

//  A wild battle whose menu comes up after a while. An X in it opens the list of balls.
class WildBattle : public MadeUpGame{
public:
    WildBattle(CancellableScope& scope, Milliseconds starts)
        : MadeUpGame(scope)
        , m_starts(starts)
    {
        showing = Showing::UNKNOWN;
    }
    size_t thrown = 0;

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        if (m_balls && button == BUTTON_A){
            thrown++;
        }
        if (m_balls ? button == BUTTON_B : (button == BUTTON_X && showing == Showing::BATTLE)){
            m_balls = !m_balls;
            showing = m_balls ? Showing::UNKNOWN : Showing::BATTLE;
        }
        MadeUpGame::press(button, hold, release);
    }
protected:
    virtual void pass(Milliseconds duration) override{
        MadeUpGame::pass(duration);
        if (time() >= m_starts && !std::exchange(m_started, true)){
            start_battle(0);
        }
    }
private:
    const Milliseconds m_starts;
    bool m_started = false;
    bool m_balls = false;
};
UnitTestResult check_no_ball(CancellableScope& scope){
    for (Milliseconds starts = 0ms; starts < 6000ms; starts += 20ms){
        WildBattle game(scope, starts);
        const StoryResult result = mash_story(game, StoryMash{.flee = true});
        if (result || game.thrown > 0 || game.fled != 1){
            return std::format("a battle after {} ms: {}, {} balls thrown", starts.count(), text_of(result), game.thrown);
        }
    }
    return true;
}

UnitTestResult check_no_pp(CancellableScope& scope){
    MadeUpGame game(scope);
    game.start_battle(2);
    game.empty_move = 2;
    const StoryResult result = mash_story(game, StoryMash{});
    if (result || game.moves_used.empty() || game.moves_used.front() != 3){
        return std::format("{}, {} moves used", text_of(result), game.moves_used.size());
    }
    return true;
}

UnitTestResult check_endless(CancellableScope& scope){
    MadeUpGame game(scope);
    game.start_text(100000);
    const StoryResult result = mash_story(game, StoryMash{});
    return code_of(result) == "mash_timeout" ? UnitTestResult(true) : UnitTestResult(text_of(result));
}

UnitTestResult check_talk(CancellableScope& scope){
    MadeUpGame game(scope);
    if (const StoryResult nobody = talk_story(game, StoryTalk{}); code_of(nobody) != "talk_no_text"){
        return "nobody there: " + text_of(nobody);
    }
    game.talk = [&]{ game.start_text(3); };
    if (const StoryResult text = talk_story(game, StoryTalk{})){
        return "a text: " + text_of(text);
    }
    if (const StoryResult no_battle = talk_story(game, StoryTalk{.mash = {.until_battle = true}}); code_of(no_battle) != "battle_not_started"){
        return "no battle: " + text_of(no_battle);
    }
    return true;
}

//  A battle can follow a text.
class TalkGame : public MadeUpGame{
public:
    using MadeUpGame::MadeUpGame;
    bool fights = false;
protected:
    virtual void pass(Milliseconds duration) override{
        MadeUpGame::pass(duration);
        if (showing == Showing::WORLD && std::exchange(fights, false)){
            start_battle(2);
        }
    }
};
UnitTestResult check_talk_around(CancellableScope& scope){
    //  Someone to the south.
    TalkGame game(scope);
    game.talk = [&]{
        if (game.facing == 180){
            game.start_text(2);
        }
    };
    if (const StoryResult found = talk_story(game, StoryTalk{.faces = {0, 90, 180}}); found || game.facing != 180){
        return "to the south: " + text_of(found);
    }
    game.facing = 0;
    if (const StoryResult nobody = talk_story(game, StoryTalk{.faces = {0, 90}}); code_of(nobody) != "talk_no_text"){
        return "nobody there: " + text_of(nobody);
    }
    //  Someone who was beaten before stands beside the one who fights.
    game.talk = [&]{
        if (game.facing != 180){
            game.start_text(2);
            game.fights = game.facing == 90;
        }
    };
    game.facing = 180;
    const StoryMash to_battle{.until_battle = true};
    if (const StoryResult battle = talk_story(game, StoryTalk{.faces = {0, 180, 90}, .mash = to_battle}); battle || game.showing != Showing::BATTLE){
        return "a battle beside a text: " + text_of(battle);
    }
    game.showing = Showing::WORLD;
    if (const StoryResult no_battle = talk_story(game, StoryTalk{.faces = {0, 180}, .mash = to_battle}); code_of(no_battle) != "battle_not_started"){
        return "only a text: " + text_of(no_battle);
    }
    //  Nothing is pressed for one who starts it.
    size_t talked = 0;
    game.talk = [&]{ talked++; };
    if (const StoryResult never = talk_story(game, StoryTalk{.wait_for_them = true}); code_of(never) != "scene_no_text" || talked != 0){
        return std::format("a scene that does not start: {}, talked {} times", text_of(never), talked);
    }
    game.start_text(3);
    if (const StoryResult scene = talk_story(game, StoryTalk{.wait_for_them = true}); scene || talked != 0){
        return std::format("a scene: {}, talked {} times", text_of(scene), talked);
    }
    return true;
}

UnitTestResult check_battle_plan(CancellableScope& scope){
    struct Case{
        const char* name;
        StoryBattlePlan plan;
        bool reads_moves;
        size_t cursor;
        size_t turns;
        std::vector<size_t> moves;
    };
    for (const Case& test : {
        Case{"the first move", {.move = 0}, true, 0, 3, {0, 0, 0}},
        Case{"from another move", {.move = 1}, true, 3, 2, {1, 1}},
        Case{"without reading the list", {.move = 1}, false, 0, 2, {1, 1}},
        Case{"other moves", {.move = 0, .change_move = true}, true, 0, 10, {0, 0, 0, 0, 1, 1, 1, 1, 2, 2}},
    }){
        MadeUpGame game(scope);
        game.battle_plan = test.plan;
        game.reads_moves = test.reads_moves;
        game.move = test.cursor;
        game.start_battle(test.turns);
        const StoryResult result = mash_story(game, StoryMash{});
        if (result || game.moves_used != test.moves){
            std::string used;
            for (size_t move : game.moves_used){
                used += std::to_string(move);
            }
            return std::format("{}: {}, moves {}", test.name, text_of(result), used);
        }
    }
    return true;
}

//  The reader of battles knows nothing of this game. That is found out twice, and not
//  in each battle again.
UnitTestResult check_unread_battles(CancellableScope& scope){
    class NoMoveList : public MadeUpGame{
    public:
        using MadeUpGame::MadeUpGame;
        virtual BattleView read_battle() override{
            return showing == Showing::MOVES ? BattleView() : MadeUpGame::read_battle();
        }
    };
    NoMoveList game(scope);
    game.battle_plan = {.style = StoryBattleStyle::CHOOSE, .move = 0};
    game.reads_moves = false;
    std::vector<int64_t> seconds;
    std::string times;
    for (size_t battle = 0; battle < 4; battle++){
        const WallClock start = game.now();
        game.start_battle(2);
        const StoryResult result = mash_story(game, StoryMash{.timeout = 30min});
        if (result){
            return std::format("battle {}: {}", battle + 1, text_of(result));
        }
        seconds.emplace_back(std::chrono::duration_cast<std::chrono::seconds>(game.now() - start).count());
        times += std::format("{} s, ", seconds.back());
    }
    if (seconds[1] < 40 || seconds[2] > 20 || seconds[3] > 20){
        return "four battles took " + times;
    }
    return true;
}


//
//  Menus
//

UnitTestResult check_save(CancellableScope& scope){
    MadeUpGame game(scope);
    size_t noted = 0;
    const StoryResult result = save_story(game, [&]{ noted++; });
    if (result || game.saves != 1 || noted != 1 || game.showing != Showing::WORLD){
        return std::format("{}, {} saves, {} noted", text_of(result), game.saves, noted);
    }
    //  The game takes the next button.
    game.press(BUTTON_X, 80ms, 500ms);
    if (game.showing != Showing::X_MENU){
        return "the first button after the save is lost";
    }
    return true;
}

//  The user presses Stop, or a press is lost, while it saves.
class TroubledSave : public MadeUpGame{
public:
    TroubledSave(CancellableScope& program)
        : MadeUpGame(program)
        , m_program(program)
    {}

    //  Stop comes at this look at this screen.
    std::optional<Showing> stop_at;
    size_t stop_look = 0;
    //  Presses of A on "Yes, save" that do nothing.
    size_t lost_presses = 0;
    //  The save screen does not close.
    bool stays = false;

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        if (button == BUTTON_A && showing == Showing::SAVE_PROMPT && lost_presses > 0){
            lost_presses--;
            wait(hold + release);
            return;
        }
        if (button == BUTTON_B && showing == Showing::SAVE_PROMPT){
            showing = Showing::X_MENU;
        }
        MadeUpGame::press(button, hold, release);
    }
    virtual StoryScreen read_screen() override{
        StoryScreen ret = MadeUpGame::read_screen();
        if (stays && saves > 0){
            ret = StoryScreen{.save = StorySaveScreen::SAVING_OR_DONE};
        }
        if (stop_at == showing && stop_look-- == 0){
            m_program.cancel(std::make_exception_ptr(ProgramCancelledException()));
        }
        return ret;
    }

private:
    CancellableScope& m_program;
};
UnitTestResult check_troubled_saves(CancellableScope& scope){
    struct Case{
        const char* name;
        std::optional<Showing> stop_at;
        size_t stop_look = 0;
        size_t lost_presses = 0;
        bool stays = false;
        bool note_fails = false;
        const char* expected;
    };
    const Case cases[]{
        {.name = "Stop at the question", .stop_at = Showing::SAVE_PROMPT, .expected = "ProgramCancelledException, 0 noted"},
        {.name = "Stop as it starts to save", .stop_at = Showing::SAVING, .expected = "ProgramCancelledException, 1 noted"},
        {.name = "Stop while it saves", .stop_at = Showing::SAVING, .stop_look = 3, .expected = "ProgramCancelledException, 1 noted"},
        {
            .name = "Stop, and the note fails", .stop_at = Showing::SAVING, .note_fails = true,
            .expected = "ProgramCancelledException, 1 noted"
        },
        {.name = "a lost press", .lost_presses = 1, .expected = "passed, 1 noted"},
        {.name = "two lost presses", .lost_presses = 2, .expected = "save_not_started, 0 noted"},
        {.name = "a screen that stays", .stays = true, .expected = "passed, 1 noted"},
    };
    std::string wrong;
    for (const Case& test : cases){
        CancellableHolder<CancellableScope> program(scope);
        TroubledSave game(program);
        game.stop_at = test.stop_at;
        game.stop_look = test.stop_look;
        game.lost_presses = test.lost_presses;
        game.stays = test.stays;
        size_t noted = 0;
        std::string got;
        try{
            const StoryResult result = save_story(game, [&]{
                noted++;
                if (test.note_fails){
                    throw ParseException("the settings");
                }
            });
            got = result ? code_of(result) : "passed";
        }catch (const Exception& e){
            got = e.name();
        }
        got += std::format(", {} noted", noted);
        if (got != test.expected){
            wrong += std::format("{}: {} instead of {}\n", test.name, got, test.expected);
        }
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}

UnitTestResult check_enter_save(CancellableScope& scope){
    MadeUpGame game(scope);
    game.showing = Showing::TITLE;
    size_t talked = 0;
    game.talk = [&]{ talked++; };
    if (const StoryResult result = enter_story_save(game); result || game.showing != Showing::WORLD || talked != 0){
        return std::format("{}, talked {} times", text_of(result), talked);
    }
    MadeUpGame stuck(scope);
    stuck.showing = Showing::SAVING;
    stuck.start_text(1000);
    const StoryResult result = enter_story_save(stuck);
    return code_of(result) == "enter_save_timeout" ? UnitTestResult(true) : UnitTestResult(text_of(result));
}

UnitTestResult check_options(CancellableScope& scope){
    MadeUpGame game(scope);
    //  Leaving Options asks whether to keep the changes: B, and A on yes.
    const StoryResult result = set_story_options(game);
    if (result){
        return text_of(result);
    }
    const std::map<size_t, StoryOptionsColumn> expected{
        {0, StoryOptionsColumn::RIGHT}, {1, StoryOptionsColumn::RIGHT}, {2, StoryOptionsColumn::RIGHT},
        {3, StoryOptionsColumn::RIGHT}, {4, StoryOptionsColumn::RIGHT}, {8, StoryOptionsColumn::RIGHT},
        {11, StoryOptionsColumn::LEFT},
    };
    if (game.options != expected){
        return std::format("{} options were set, not the {} expected", game.options.size(), expected.size());
    }
    return game.showing == Showing::WORLD;
}

//  Its cursor lags behind, does not take every press, or is not seen.
class SlowMenu : public MadeUpGame{
public:
    using MadeUpGame::MadeUpGame;

    Milliseconds lag = 0ms;
    size_t lost_presses = 0;
    bool seen = true;
    size_t presses = 0;

    virtual void dpad(DpadPosition direction, Milliseconds hold, Milliseconds release) override{
        presses++;
        if (lost_presses > 0){
            lost_presses--;
            wait(hold + release);
            return;
        }
        m_before = tile;
        m_moved_at = time();
        MadeUpGame::dpad(direction, hold, release);
    }
    virtual StoryScreen read_screen() override{
        StoryScreen ret = MadeUpGame::read_screen();
        if (!seen){
            ret.menu_tile.reset();
        }else if (ret.menu_tile && m_before && time() - m_moved_at < lag){
            ret.menu_tile = m_before;
        }
        return ret;
    }

private:
    std::optional<size_t> m_before;
    Milliseconds m_moved_at = 0ms;
};

UnitTestResult check_menu_tiles(CancellableScope& scope){
    for (size_t from = 0; from < X_MENU_TILES; from++){
        for (size_t to = 0; to < X_MENU_TILES; to++){
            const size_t rows = from / X_MENU_COLUMNS == to / X_MENU_COLUMNS ? 0 : 1;
            const size_t columns = (size_t)std::abs((int)(from % X_MENU_COLUMNS) - (int)(to % X_MENU_COLUMNS));
            for (const Milliseconds lag : {0ms, 900ms}){
                SlowMenu game(scope);
                game.tile = from;
                game.lag = lag;
                const StoryResult result = go_to_story_menu_tile(game, to);
                if (result || game.tile != to || game.presses != rows + columns || game.showing != Showing::X_MENU){
                    return std::format(
                        "from {} to {}: on {} after {} presses; {}", from, to, game.tile, game.presses, text_of(result)
                    );
                }
            }
        }
    }
    SlowMenu misses(scope);
    misses.lost_presses = 2;
    if (const StoryResult result = go_to_story_menu_tile(misses, X_MENU_BAG); result || misses.tile != X_MENU_BAG){
        return "lost presses: " + text_of(result);
    }
    SlowMenu stuck(scope);
    stuck.lost_presses = 1000;
    if (const StoryResult result = go_to_story_menu_tile(stuck, X_MENU_BAG); code_of(result) != "menu_tile_not_reached"){
        return "a cursor that does not move: " + text_of(result);
    }
    SlowMenu unseen(scope);
    unseen.seen = false;
    const StoryResult result = go_to_story_menu_tile(unseen, X_MENU_BAG);
    return code_of(result) == "menu_cursor_not_seen" && unseen.presses == 0
        ? UnitTestResult(true)
        : UnitTestResult("a cursor that is not seen: " + text_of(result));
}

//  The bag opens, whichever tile the step before it left the cursor on.
UnitTestResult check_potion(CancellableScope& scope){
    MadeUpGame game(scope);
    if (const StoryResult result = set_story_options(game)){
        return text_of(result);
    }
    if (game.tile != game.options_tile){
        return "the options do not leave the cursor on their own tile";
    }
    const StoryResult result = use_story_potion(game);
    if (result || game.tile != X_MENU_BAG || game.showing != Showing::WORLD){
        return std::format("tile {}; {}", game.tile, text_of(result));
    }
    return true;
}


//
//  A new game
//

class MadeUpNewGame : public MadeUpGame{
public:
    using MadeUpGame::MadeUpGame;

    enum class Page{ CLOSED, LANGUAGE, LOOK, KEYBOARD, CONFIRM, STARTED };
    Page page = Page::CLOSED;
    size_t language = 0;
    size_t look = 3;
    std::string name;

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        if (button == BUTTON_A && page == Page::LANGUAGE){
            page = Page::LOOK;
        }else if (button == BUTTON_A && page == Page::LOOK){
            page = Page::KEYBOARD;
        }else if (button == BUTTON_PLUS && page == Page::KEYBOARD){
            page = Page::CONFIRM;
        }else if (button == BUTTON_A && page == Page::CONFIRM){
            page = Page::STARTED;
        }
        wait(hold + release);
    }
    virtual void dpad(DpadPosition direction, Milliseconds hold, Milliseconds release) override{
        if (page == Page::LANGUAGE){
            language += direction == DPAD_DOWN ? 1 : direction == DPAD_RIGHT ? 5 : 0;
            language -= direction == DPAD_UP ? 1 : direction == DPAD_LEFT ? 5 : 0;
        }
        wait(hold + release);
    }
    virtual void stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace) override{
        if (page == Page::LOOK){
            look += degrees == 90 ? 1 : degrees == 180 ? 4 : 0;
            look -= degrees == 270 ? 1 : degrees == 0 ? 4 : 0;
        }
        wait(duration + release);
    }
    virtual StoryNewGameScreen read_new_game_screen() override{
        StoryNewGameScreen ret;
        if (page == Page::LANGUAGE){
            ret.language = language;
        }
        if (page == Page::LOOK){
            ret.look = look;
        }
        ret.keyboard = page == Page::KEYBOARD;
        ret.confirm_yes = page == Page::CONFIRM;
        return ret;
    }
};

UnitTestResult check_new_game(CancellableScope& scope){
    MadeUpNewGame game(scope);
    const StoryResult result = make_story_new_game(
        game, {.language = StoryLanguage::GERMAN, .look = 6, .name = "Mina"},
        [&]() -> StoryResult{ game.page = MadeUpNewGame::Page::LANGUAGE; return std::nullopt; },
        [&](const std::string& name) -> StoryResult{ game.name = name; return std::nullopt; }
    );
    if (result){
        return text_of(result);
    }
    if (game.language != 3 || game.look != 6 || game.name != "Mina" || game.page != MadeUpNewGame::Page::STARTED){
        return std::format("language {}, look {}, name {}", game.language, game.look, game.name);
    }
    //  A save: the title screen shows instead of the list of languages.
    MadeUpNewGame with_save(scope);
    const StoryResult refused = make_story_new_game(
        with_save, {}, []() -> StoryResult{ return std::nullopt; },
        [](const std::string&) -> StoryResult{ return std::nullopt; }
    );
    if (code_of(refused) != "new_game_failed" || with_save.page != MadeUpNewGame::Page::CLOSED){
        return "with a save: " + text_of(refused);
    }
    for (const char* name : {"", "Longer than 12", "Zo\xc3\xab"}){
        if (!new_game_problem({.name = name})){
            return std::format("the name \"{}\" was taken", name);
        }
    }
    //  The right column of the list, and its shorter names.
    for (const StoryLanguage language : {
        StoryLanguage::JAPANESE_KANA, StoryLanguage::JAPANESE_KANJI,
        StoryLanguage::CHINESE_SIMPLIFIED, StoryLanguage::CHINESE_TRADITIONAL,
    }){
        MadeUpNewGame asian(scope);
        const StoryResult played = make_story_new_game(
            asian, {.language = language, .look = 1, .name = "Shield"},
            [&]() -> StoryResult{ asian.page = MadeUpNewGame::Page::LANGUAGE; return std::nullopt; },
            [&](const std::string& name) -> StoryResult{ asian.name = name; return std::nullopt; }
        );
        if (played){
            return text_of(played);
        }
        if (asian.language != (size_t)language || asian.name != "Shield" || asian.page != MadeUpNewGame::Page::STARTED){
            return std::format("language {} instead of {}, name {}", asian.language, (size_t)language, asian.name);
        }
        if (!new_game_problem({.language = language, .name = "Shields"})){
            return std::format("7 letters were taken in language {}", (size_t)language);
        }
    }
    return true;
}


//
//  The checkpoints
//

UnitTestResult check_plans(CancellableScope&){
    const SwShStoryHooks hooks;
    const std::vector<Pokemon::StoryCheckpoint> checkpoints = load_swsh_story(hooks);
    std::string ids;
    for (const Pokemon::StoryCheckpoint& checkpoint : checkpoints){
        ids += checkpoint.id + " ";
        if (starts_new_game(checkpoint) != (checkpoint.id == "00.00")){
            return checkpoint.id + ": starts_new_game() is wrong";
        }
        for (const Pokemon::StoryStep& step : checkpoint.steps){
            if (step.why.empty()){
                return std::format("{} {} does not say why", checkpoint.id, step.name);
            }
        }
        //  The AI gets each step of it.
        const std::string goal = story_rescue_goal(checkpoint, "it broke", 15);
        if (goal.find(checkpoint.steps.back().why) == std::string::npos || goal.find("it broke") == std::string::npos){
            return checkpoint.id + ": the goal of a rescue misses something";
        }
    }
    struct Chapter{
        size_t number;
        size_t first;
        size_t checkpoints;
    };
    std::string expected;
    for (const Chapter& chapter : {
        Chapter{0, 0, 1},
        Chapter{1, 1, 29},
        Chapter{2, 1, 2},
        Chapter{3, 1, 10},
        Chapter{4, 1, 11},
        Chapter{5, 1, 16},
        Chapter{6, 1, 15},
        Chapter{7, 1, 9},
        Chapter{7, 10, 10},
        Chapter{8, 1, 4},
        Chapter{9, 1, 6},
        Chapter{9, 11, 2},
        Chapter{10, 1, 9},
        Chapter{11, 1, 2},
        Chapter{11, 4, 9},
        Chapter{12, 1, 10},
        Chapter{13, 1, 8},
        //  The training.
        Chapter{13, 50, 10},
        Chapter{14, 1, 9},
        Chapter{15, 1, 7},
        Chapter{16, 1, 5},
    }){
        for (size_t c = 0; c < chapter.checkpoints; c++){
            expected += std::format("{:02}.{:02} ", chapter.number, chapter.first + c);
        }
        //  Hammerlocke and Route 6.
        for (const char part : std::string_view(chapter.number == 7 && chapter.first == 1 ? "abcdfghiklm" : "")){
            expected += std::format("07.09{} ", part);
        }
    }
    return ids == expected ? UnitTestResult(true) : UnitTestResult("got " + ids);
}

UnitTestResult check_own_parts(CancellableScope&){
    const SwShStoryHooks hooks;
    const std::vector<Pokemon::StoryCheckpoint> checkpoints = load_swsh_story(hooks);
    std::string own_parts;
    std::string badges;
    for (const Pokemon::StoryCheckpoint& checkpoint : checkpoints){
        if (!own_part_after(checkpoint.id).empty()){
            own_parts += checkpoint.id + " ";
        }
        const std::string& last = checkpoint.steps.back().action;
        const bool badge = !badge_of(checkpoint.id).empty();
        //  Piers has no pitch in the north: the way to him ends in his battle.
        if (badge != (last == "gym_leader_battle") && !(badge && last == "expect_new_goal")){
            return checkpoint.id + ": its badge is wrong";
        }
        if (badge){
            badges += std::format("{} {} {}, ", checkpoint.id, badges_before(checkpoint.id), badge_of(checkpoint.id));
        }
    }
    if (own_parts != "" || !own_part_after(checkpoints.back().id).empty()){
        return "the parts of the player: " + own_parts;
    }
    if (badges != "04.11 0 Grass, 05.14 1 Water, 06.14 2 Fire, 07.17 3 Fighting or Ghost, 08.04 4 Fairy, "
        "10.06 5 Rock or Ice, 11.12 6 Dark, 12.08 7 Dragon, " ||
        badges_before("00.00") != 0 || badges_before("07.09a") != 3 || badges_before("99.99") != 8
    ){
        return "the badges: " + badges;
    }
    return true;
}

//  A save of an older version, from before a part that the player played then.
UnitTestResult check_start_by_place(CancellableScope&){
    struct Case{
        const char* chosen;
        const char* place;
        const char* start;
        size_t looks = 1;
    };
    const SwShStoryHooks hooks;
    const std::vector<Pokemon::StoryCheckpoint> checkpoints = load_swsh_story(hooks);
    for (const Case& test : {
        Case{"07.10", "Stow-on-Side", "07.10"},
        Case{"07.10", "Hammerlocke Hills", "07.09a"},
        Case{"07.10", "Wild Area", "07.09a"},
        Case{"07.10", "Route 6", ""},
        Case{"07.10", "", "07.10"},
        Case{"07.10", "Somewhere else entirely", "07.10"},
        Case{"02.01", "Slippery Slope", "02.01"},
        Case{"02.01", "Max Lair", "01.26"},
        Case{"02.01", "", "02.01"},
        Case{"07.11", "Wild Area", "07.11", 0},
        Case{"00.00", "", "00.00", 0},
    }){
        size_t looks = 0;
        const std::string start = story_start_by_place(test.chosen, [&]{
            looks++;
            return std::string(test.place);
        });
        if (start != test.start || looks != test.looks){
            return std::format("{} in \"{}\": start {}, {} looks", test.chosen, test.place, start, looks);
        }
        if (!start.empty() && std::none_of(checkpoints.begin(), checkpoints.end(), [&](const Pokemon::StoryCheckpoint& checkpoint){
            return checkpoint.id == start;
        })){
            return "there is no checkpoint " + start;
        }
    }
    return true;
}

UnitTestResult check_walk_args(CancellableScope&){
    auto read = [](const char* json){
        return read_story_walk(parse_json(json).to_object_throw(), true);
    };
    const StoryWalk walk = read(R"({"legs": [[255, 2400], [180, 1500]], "end": "fade_black"})");
    if (walk.legs != std::vector<StoryWalkLeg>{{255, 2400ms}, {180, 1500ms}} ||
        walk.end != StoryWalkEnd::FADE_BLACK || !walk.clear_battles || !walk.stall_check ||
        walk.free_camera || walk.wait_first != 0ms || walk.earliest_end != 0ms || !walk.area.empty()
    ){
        return "a good walk is read wrong";
    }
    const StoryWalk ride = read(R"({
        "legs": [[0, 9000]], "end": "area", "area": "Dusty Bowl", "free_camera": true,
        "wait_first_ms": 500, "earliest_end_ms": 8000
    })");
    if (ride.end != StoryWalkEnd::AREA || ride.area != "Dusty Bowl" || !ride.free_camera ||
        ride.wait_first != 500ms || ride.earliest_end != 8000ms
    ){
        return "a walk in the Wild Area is read wrong";
    }
    for (const char* bad : {
        R"({"legs": [], "end": "done"})",
        R"({"legs": [[0, 100, 5]], "end": "done"})",
        R"({"legs": [[360, 100]], "end": "done"})",
        R"({"legs": [[0, 0]], "end": "done"})",
        R"({"legs": [[0, 100]], "end": "somewhere"})",
        R"({"legs": [[0, 100]]})",
        R"({"legs": [[0, 100]], "end": "wall", "stall_check": false})",
        R"({"legs": [[0, 100]], "end": "done", "style": "steer"})",
        R"({"legs": [[0, 100]], "end": "area"})",
        R"({"legs": [[0, 100]], "end": "done", "area": "Pallet Town"})",
        R"({"legs": [[0, 5000], [0, 100]], "end": "wall", "earliest_end_ms": 100})",
        R"({"legs": [[0, 100]], "end": "done", "wait_first_ms": -1})",
    }){
        try{
            read(bad);
        }catch (const ParseException&){
            continue;
        }
        return std::format("this was taken: {}", bad);
    }
    return true;
}

UnitTestResult check_step_args(CancellableScope&){
    const SwShStoryHooks hooks;
    Pokemon::StoryActions actions = swsh_story_actions(hooks);
    struct Case{ const char* action; const char* args; };
    auto taken = [&](const Case& test){
        try{
            actions.at(test.action)(parse_json(test.args).to_object_throw());
            return true;
        }catch (const ParseException&){
            return false;
        }
    };
    for (const Case& good : {
        Case{"turn_camera", R"({"degrees": -90})"},
        Case{"get_on_bike", R"({"toward": 0})"},
        Case{"talk_until_battle", R"({"faces": [0, 90]})"},
        Case{"await_battle", R"({"start_timeout_ms": 60000})"},
        Case{"choose_move", R"({"move": 4})"},
        Case{"grass_battles", R"({"enter": [0, 1000], "battles": 3, "max_legs": 40})"},
        Case{"deposit_party", R"({"party_rows": [0, 2, 4]})"},
        Case{"withdraw_party", R"({"box_slots": [[0, 0], [1, 0]], "party_size": 2})"},
        Case{"train_in_grass", R"({"level": 78, "enter": [90, 2500], "sweep": [90, 270], "max_battles": 25})"},
        Case{"skip_if_level", R"({"level": 78, "to": "expect_place"})"},
        Case{"fly_taxi", R"({"from": "motostoke_outskirts", "to": "motostoke"})"},
        Case{"press_switch", R"({"heading": 90, "step_ms": 200, "tries": 5})"},
        Case{"spin_cup", R"({"direction": "clockwise", "rounds": 12})"},
        Case{"ride_cup", R"({"pattern": [["clockwise", 9], ["anticlockwise", 5]]})"},
        Case{"skip_if_battled", R"({"to": "talk"})"},
    }){
        if (!taken(good)){
            return std::format("{} did not take {}", good.action, good.args);
        }
    }
    for (const Case& bad : {
        Case{"toggle_bike", R"({"on": true})"},
        Case{"get_on_bike", R"({})"},
        Case{"get_on_bike", R"({"toward": 360})"},
        Case{"turn_camera", R"({"degrees": 0})"},
        Case{"turn_camera", R"({"degrees": 200})"},
        Case{"talk_until_battle", R"({"faces": []})"},
        Case{"choose_move", R"({"move": 0})"},
        Case{"choose_move", R"({"move": 5})"},
        Case{"grass_battles", R"({"enter": [0, 1000], "battles": 0, "max_legs": 40})"},
        Case{"grass_battles", R"({"enter": [0, 1000], "battles": 1})"},
        Case{"deposit_party", R"({"party_rows": [2, 0]})"},
        Case{"deposit_party", R"({"party_rows": [0, 1, 2], "first_column": 4})"},
        Case{"withdraw_party", R"({"box_slots": [[6, 0]], "party_size": 2})"},
        Case{"withdraw_party", R"({"box_slots": [[0, 0], [1, 0]], "party_size": 5})"},
        Case{"train_in_grass", R"({"level": 101, "enter": [90, 2500], "max_battles": 25})"},
        Case{"train_in_grass", R"({"level": 78, "enter": [90, 2500]})"},
        Case{"skip_if_level", R"({"level": 78})"},
        Case{"fly_taxi", R"({"from": "motostoke_outskirts", "to": "the_moon"})"},
        Case{"press_switch", R"({"heading": 90, "step_ms": 0, "tries": 5})"},
        Case{"spin_cup", R"({"direction": "up", "rounds": 12})"},
        Case{"ride_cup", R"({"pattern": []})"},
        Case{"gym_leader_battle", R"({"timeout": 1})"},
        Case{"skip_if_battled", R"({})"},
    }){
        if (taken(bad)){
            return std::format("{} took {}", bad.action, bad.args);
        }
    }
    return true;
}

//  07.02 in a made-up Wild Area, with a battle on the way that turns the camera.
UnitTestResult check_wild_area_checkpoint(CancellableScope& scope){
    MadeUpGame game(scope);
    game.free_camera = true;
    game.triggers = {{-500, 4000, 500, 4100, Showing::BATTLE}};
    game.areas = {{-9000, -9000, 9000, 9999, "Motostoke Riverbank"}, {-9000, 10000, 9000, 99999, "Bridge Field"}};
    game.walls = {{-9000, 20000, 9000, 21000}};
    const SwShStoryHooks hooks{.backend = &game};
    for (Pokemon::StoryCheckpoint& checkpoint : load_swsh_story(hooks)){
        if (checkpoint.id != "07.02"){
            continue;
        }
        Pokemon::RunState state;
        for (Pokemon::StoryStep& step : checkpoint.steps){
            if (const StoryResult failure = step.run(game, state)){
                return std::format("{}: {}", step.name, *failure);
            }
        }
        //  The player's own Pokemon leads, with moves that nobody knows.
        if (game.battle_plan.move != 0 || !game.battle_plan.change_move){
            return "the battle plan is wrong";
        }
        return game.fled == 1 && std::abs(game.y - 20000) < 100
            ? UnitTestResult(true)
            : UnitTestResult(std::format("{} battles, at {:.0f}", game.fled, game.y));
    }
    return "there is no 07.02";
}

//  A checkpoint of the plan in a made-up Postwick.
UnitTestResult check_checkpoint(CancellableScope& scope){
    MadeUpGame game(scope);
    game.talk = [&]{ game.start_text(4); };
    //  The front door.
    game.triggers = {{-500, -2300, 4000, -2100, Showing::FADE}};
    const SwShStoryHooks hooks{.backend = &game};
    std::vector<Pokemon::StoryCheckpoint> checkpoints = load_swsh_story(hooks);
    Pokemon::RunState state;
    for (Pokemon::StoryStep& step : checkpoints[2].steps){
        if (const StoryResult failure = step.run(game, state)){
            return std::format("{}: {}", step.name, *failure);
        }
    }
    return game.triggers[0].used && game.showing == Showing::WORLD;
}


//
//  The motion of the ground
//

//  A ground with a pattern that does not repeat, moved by (dx, dy) pixels.
ImageRGB32 ground(int dx, int dy){
    ImageRGB32 image(1920, 1080);
    for (size_t y = 0; y < image.height(); y++){
        for (size_t x = 0; x < image.width(); x++){
            const uint32_t cell_x = (uint32_t)((int)x - dx + 4000) / 24;
            const uint32_t cell_y = (uint32_t)((int)y - dy + 4000) / 24;
            uint32_t hash = cell_x * 73856093u ^ cell_y * 19349663u;
            hash = (hash ^ (hash >> 13)) * 1274126177u;
            const uint32_t grey = 60 + (hash >> 16) % 140;
            image.pixel(x, y) = 0xff000000 | (grey << 16) | (grey << 8) | grey;
        }
    }
    return image;
}

UnitTestResult check_motion(CancellableScope&){
    struct Case{ int dx; int dy; double heading; };
    //  The player goes the other way than the ground.
    for (const Case& test : {Case{0, 24, 0}, Case{-24, 0, 90}, Case{0, -24, 180}, Case{24, 0, 270}}){
        GroundMotionReader reader;
        if (reader.read(ground(0, 0), 0)){
            return "a motion in the first frame";
        }
        if (!reader.too_soon(20) || reader.too_soon(100)){
            return "too_soon() is wrong";
        }
        const std::optional<GroundMotion> motion = reader.read(ground(test.dx, test.dy), 100);
        if (!motion || !motion->heading){
            return std::format("no motion to {} degrees", test.heading);
        }
        const double speed = std::hypot(test.dx / 1920., test.dy / 1080.) * 10;
        if (angle_between(*motion->heading, test.heading) > 10 || motion->response < 0.25 || std::abs(motion->speed - speed) > speed / 4){
            return std::format(
                "to {} degrees: got {:.1f}, response {:.2f}, speed {:.3f} instead of {:.3f}",
                test.heading, *motion->heading, motion->response, motion->speed, speed
            );
        }
    }
    GroundMotionReader reader;
    reader.read(ground(0, 0), 0);
    const std::optional<GroundMotion> still = reader.read(ground(0, 0), 100);
    if (!still || still->response < 0.25 || still->speed >= 0.02){
        return "a still ground moves";
    }
    return true;
}

UnitTestResult check_monitor(CancellableScope&){
    const GroundMotion ahead{.response = 0.8, .speed = 0.2, .heading = 5};
    const GroundMotion still{.response = 0.8, .speed = 0.001, .heading = std::nullopt};
    const GroundMotion aside{.response = 0.8, .speed = 0.1, .heading = 80};
    const GroundMotion unclear{.response = 0.05, .speed = 0.5, .heading = 200};

    WalkMonitor monitor(0, true);
    double at = 5000;
    auto add = [&](const GroundMotion& motion, size_t frames){
        for (size_t c = 0; c < frames; c++){
            if (monitor.add(at, motion)){
                return true;
            }
            at += 50;
        }
        return false;
    };
    if (add(ahead, 21) || add(unclear, 10)){
        return "stopped while walking";
    }
    if (std::abs(monitor.progress_ms() - 1000) > 1){
        return std::format("walked {:.0f} ms instead of 1000", monitor.progress_ms());
    }
    if (add(aside, 12) || !monitor.slide_heading() || *monitor.slide_heading() != 80){
        return "did not see the slide";
    }
    if (add(still, 5)){
        return "stopped too soon";
    }
    if (!add(still, 5)){
        return "did not see that the player stands still";
    }
    WalkMonitor unchecked(0, false);
    for (size_t c = 0; c < 50; c++){
        if (unchecked.add((double)c * 50, still)){
            return "stopped without the check";
        }
    }
    if (unchecked.progress_ms() != 2450){
        return "the time of an unchecked walk is wrong";
    }

    //  The last frame of a hold of 500 ms comes 100 ms before its end.
    struct End{ GroundMotion motion; bool stands; double progress_ms; };
    for (const End& test : {End{ahead, false, 500}, End{aside, false, 500}, End{still, true, 80}, End{unclear, false, 180}}){
        WalkMonitor hold(0, true);
        for (double ms = 0; ms <= 400; ms += 80){
            hold.add(ms, test.motion);
        }
        const bool stands = hold.finish(500);
        if (stands != test.stands || std::abs(hold.progress_ms() - test.progress_ms) > 1){
            return std::format("the end of a hold: {}, {:.0f} ms instead of {:.0f}", stands, hold.progress_ms(), test.progress_ms);
        }
    }
    return true;
}


//
//  dayfine's frames
//

UnitTestResult check_frames(CancellableScope&){
    std::map<std::string, StoryScreen> expected;
    expected["main-menu"] = {.main_menu = true, .menu_tile = 0};
    expected["menu-on-options"] = {.main_menu = true, .menu_tile = 2};
    expected["battle-menu"].battle_slot = BATTLE_SLOT_FIGHT;
    expected["white-dialog"].dialog = StoryDialog::WHITE;
    expected["door-iris-wipe"].fade = StoryFade::BLACK;
    expected["save-prompt"].save = StorySaveScreen::PROMPT;
    expected["saving"].save = StorySaveScreen::SAVING_OR_DONE;
    expected["saved"].save = StorySaveScreen::SAVING_OR_DONE;
    expected["options-top"] = {.options = true, .options_row = 0, .options_column = StoryOptionsColumn::MIDDLE};
    expected["options-mid"] = {.options = true, .options_row = 3, .options_column = StoryOptionsColumn::LEFT};
    expected["motostoke-dome"];
    expected["motostoke-dome-above-200"];
    expected["living-room"];

    const std::optional<std::string> folder = frames_folder("menus");
    if (!folder){
        return UnitTestResult(UnitTestResult::SKIPPED, "dayfine's frames are not in CommandLineTests");
    }
    std::string wrong;
    for (auto& [name, screen] : expected){
        const ImageRGB32 frame = load_test_image(*folder + name + ".jpg");
        if (!frame){
            return name + ".jpg cannot be read";
        }
        StoryScreen read = read_story_screen(frame);
        //  Tested below.
        read.y_comm = false;
        if (read != screen){
            wrong += std::format(
                "{}: menu {}, slot {}, dialog {}, fade {}, save {}, options {} row {} column {}\n",
                name, read.main_menu, read.battle_slot ? (int)*read.battle_slot : -1, (int)read.dialog, (int)read.fade,
                (int)read.save, read.options, read.options_row ? (int)*read.options_row : -1,
                read.options_column ? (int)*read.options_column : -1
            );
        }
        if (story_left_overworld(frame) != (screen.battle_slot || screen.dialog_or_fade())){
            wrong += name + ": story_left_overworld() is wrong\n";
        }
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}

//  Pokemon Automation's pictures of the X menu with all its tiles.
UnitTestResult check_menu_tile_frames(CancellableScope&){
    const std::string folder = "PokemonSwSh/RotomPhoneMenuArrowFinder/";
    if (!std::filesystem::exists(UNIT_TEST_RESOURCE_PATH() + folder)){
        return UnitTestResult(UnitTestResult::SKIPPED, "Pokemon Automation's pictures are not in CommandLineTests");
    }
    std::string wrong;
    for (const auto& [name, tile] : {
        std::pair<const char*, size_t>{"Pokemon_1", X_MENU_POKEMON}, {"Map_5", X_MENU_TOWN_MAP},
        {"macOS_bright/Pokedex_0", X_MENU_POKEDEX}, {"macOS_bright/Pokemon_1", X_MENU_POKEMON},
        {"macOS_bright/Town_Map_5", X_MENU_TOWN_MAP},
    }){
        const StoryScreen read = read_story_screen(load_test_image(folder + name + ".png"));
        if (!read.main_menu || read.menu_tile != tile){
            wrong += std::format("{}: menu {}, tile {}\n", name, read.main_menu, read.menu_tile ? (int)*read.menu_tile : -1);
        }
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}

UnitTestResult check_new_game_frames(CancellableScope&){
    const std::optional<std::string> folder = frames_folder("menus");
    if (!folder){
        return UnitTestResult(UnitTestResult::SKIPPED, "dayfine's frames are not in CommandLineTests");
    }
    const StoryNewGameScreen language = read_new_game_screen(load_test_image(*folder + "new_game_language.jpg"));
    const StoryNewGameScreen look = read_new_game_screen(load_test_image(*folder + "new_game_look.jpg"));
    const StoryNewGameScreen confirm = read_new_game_screen(load_test_image(*folder + "new_game_confirm.jpg"));
    if (language.language != 0 || language.look || language.confirm_yes){
        return "the list of languages is read wrong";
    }
    if (look.language || look.look != 1 || look.confirm_yes){
        return "the looks are read wrong";
    }
    if (confirm.language || confirm.look || !confirm.confirm_yes){
        return "the question whether all is right is read wrong";
    }
    return true;
}

UnitTestResult check_y_comm_frames(CancellableScope&){
    const std::optional<std::string> folder = frames_folder("y_comm");
    if (!folder){
        return UnitTestResult(UnitTestResult::SKIPPED, "dayfine's frames are not in CommandLineTests");
    }
    std::string wrong;
    size_t frames = 0;
    for (const std::string& file : files_in(*folder)){
        const std::string name = file.substr(0, file.rfind('.'));
        const ImageRGB32 frame = load_test_image(*folder + file);
        if (!frame){
            continue;
        }
        frames++;
        if (read_story_screen(frame).y_comm != name.starts_with("free-")){
            wrong += name + " ";
        }
    }
    if (frames < 15){
        return std::format("only {} frames", frames);
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult("wrong: " + wrong);
}

UnitTestResult check_area_frames(CancellableScope&){
    const std::optional<std::string> folder = frames_folder("area_banner");
    if (!folder){
        return UnitTestResult(UnitTestResult::SKIPPED, "dayfine's frames are not in CommandLineTests");
    }
    const std::map<std::string, std::string> areas{
        {"bridge-field", "Bridge Field"}, {"dusty-bowl", "Dusty Bowl"},
        {"motostoke-riverbank", "Motostoke Riverbank"}, {"north-lake-miloch", "North Lake Miloch"},
        {"stony-wilderness", "Stony Wilderness"}, {"wedgehurst", "Wedgehurst"},
    };
    std::string wrong;
    size_t frames = 0;
    for (const std::string& file : files_in(*folder)){
        const std::string name = file.substr(0, file.rfind('.'));
        const ImageRGB32 frame = load_test_image(*folder + file);
        if (!frame){
            continue;
        }
        frames++;
        const std::optional<StoryAreaBanner> banner = read_story_area_banner(frame);
        const std::string read = banner ? area_on_banner(*banner).value_or("an unknown name") : "";
        //  "bridge-field-1": the first of its frames.
        const auto expected = areas.find(name.substr(0, name.rfind('-')));
        const std::string area = name.starts_with("not-") || expected == areas.end() ? "" : expected->second;
        if (read != area){
            wrong += std::format("{} ({}) ", name, read);
        }
    }
    if (frames < 20){
        return std::format("only {} frames", frames);
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult("wrong: " + wrong);
}


}   //  namespace


void add_tests_AutoStory(UnitTestDatabase& database){
    for (const WalkCase& test : walk_cases()){
        for (const bool console : {false, true}){
            database.add<Test>(
                std::format("walk{}: {}", console ? " on a console" : "", test.name),
                [&test, console](CancellableScope& scope){ return check_walk(test, console, scope); }
            );
        }
    }
    database.add<Test>("walk: a battle after a stop", check_battle_after_stall);
    database.add<Test>("through a text", check_text);
    database.add<Test>("a battle", check_battle);
    database.add<Test>("a battle without escape", check_no_escape);
    database.add<Test>("no ball in a battle to run from", check_no_ball);
    database.add<Test>("a move without PP", check_no_pp);
    database.add<Test>("a text without end", check_endless);
    database.add<Test>("talk", check_talk);
    database.add<Test>("talk to one of the sides", check_talk_around);
    database.add<Test>("the moves of a battle", check_battle_plan);
    database.add<Test>("battles that cannot be read", check_unread_battles);
    database.add<Test>("camera and bike", check_camera);
    database.add<Test>("names of areas in another language", check_unknown_names);
    database.add<Test>("save", check_save);
    database.add<Test>("a door that opens slowly", check_slow_door);
    database.add<Test>("an X that comes too soon", check_lost_x);
    database.add<Test>("a save with trouble", check_troubled_saves);
    database.add<Test>("into the save", check_enter_save);
    database.add<Test>("options", check_options);
    database.add<Test>("tiles of the X menu", check_menu_tiles);
    database.add<Test>("a potion", check_potion);
    database.add<Test>("new game", check_new_game);
    database.add<Test>("plans", check_plans);
    database.add<Test>("own parts and badges", check_own_parts);
    database.add<Test>("the start of an older version", check_start_by_place);
    database.add<Test>("args of a walk", check_walk_args);
    database.add<Test>("args of the steps", check_step_args);
    database.add<Test>("a checkpoint", check_checkpoint);
    database.add<Test>("a checkpoint in the Wild Area", check_wild_area_checkpoint);
    database.add<Test>("motion of the ground", check_motion);
    database.add<Test>("walk monitor", check_monitor);
    database.add<Test>("frames", check_frames);
    database.add<Test>("frames: tiles of the X menu", check_menu_tile_frames);
    database.add<Test>("new game frames", check_new_game_frames);
    database.add<Test>("Y-Comm frames", check_y_comm_frames);
    database.add<Test>("frames with the name of an area", check_area_frames);

    add_tests_AutoStoryBattle(database);
    add_tests_AutoStoryBike(database);
    add_tests_AutoStoryToSpikemuth(database);
    add_tests_AutoStoryToWyndon(database);
    add_tests_AutoStoryTravel(database);
    add_tests_AutoStoryBoxes(database);
    add_tests_AutoStoryWild(database);
    add_tests_AutoStoryGoal(database);
    add_tests_AutoStoryLevels(database);
    add_tests_AutoStoryTraining(database);
    add_tests_AutoStoryGyms(database);
    add_tests_AutoStoryPlaces(database);
    add_tests_AutoStoryJourney(database);
    add_tests_AutoStoryWoolooScreens(database);
    add_tests_AutoStoryWoolooBoard(database);
    add_tests_AutoStoryWooloo(database);
    add_tests_AutoStoryTerrain(database);
    add_tests_AutoStoryExplore(database);
    add_tests_AutoStoryLair(database);
    add_tests_AutoStoryPlanFiles(database);
}



}
}
}
