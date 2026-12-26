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
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;


namespace{


//
//  The made-up game
//

enum class Showing{
    TITLE,
    WORLD,
    X_MENU,
    OPTIONS,
    //  Another tile of the X menu.
    PAGE,
    SAVE_PROMPT,
    SAVING,
    TEXT,
    FADE,
    BATTLE,
    MOVES,
};

//  Something happens where the player walks into it.
struct Trigger{
    double x0, y0, x1, y1;
    Showing what;
    //  Of a text.
    size_t boxes = 1;
    //  Turns of a battle that is fought, or 0: it lets the player run.
    size_t turns = 0;
    bool used = false;
};
struct Wall{
    double x0, y0, x1, y1;
};

class MadeUpGame : public SwShStoryBackend{
public:
    MadeUpGame(CancellableScope& scope)
        : m_scope(scope)
    {}

    //  The world, in milliseconds of walking.
    double x = 0;
    double y = 0;
    std::vector<Wall> walls;
    std::vector<Trigger> triggers;

    Showing showing = Showing::WORLD;
    size_t boxes = 0;
    size_t turns = 0;
    size_t slot = 0;
    size_t move = 0;
    //  A move without PP.
    std::optional<size_t> empty_move;
    //  What A does in front of the player.
    std::function<void()> talk;

    size_t tile = 0;
    size_t options_tile = 7;
    size_t option_row = 0;
    std::map<size_t, StoryOptionsColumn> options;

    size_t saves = 0;
    size_t fled = 0;
    std::vector<size_t> moves_used;
    std::vector<std::string> lines;

    void start(const Trigger& trigger){
        showing = trigger.what;
        boxes = trigger.boxes;
        turns = trigger.turns;
        slot = BATTLE_SLOT_FIGHT;
        m_shown_at = m_now;
    }

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        m_scope.throw_if_cancelled();
        on_button(button);
        pass(hold + release);
    }
    virtual void dpad(DpadPosition direction, Milliseconds hold, Milliseconds release) override{
        const int down = direction == DPAD_DOWN ? 1 : direction == DPAD_UP ? -1 : 0;
        const int right = direction == DPAD_RIGHT ? 1 : direction == DPAD_LEFT ? -1 : 0;
        switch (showing){
        case Showing::BATTLE:
            slot = (slot + 4 + (size_t)down) % 4;
            break;
        case Showing::MOVES:
            move = (move + 4 + (size_t)down) % 4;
            break;
        case Showing::X_MENU:
            tile = (tile + 10 + (size_t)right) % 10;
            break;
        case Showing::OPTIONS:
            option_row += (size_t)down;
            if (right != 0){
                options[option_row] = right > 0 ? StoryOptionsColumn::RIGHT : StoryOptionsColumn::LEFT;
            }
            break;
        default:
            break;
        }
        pass(hold + release);
    }
    virtual void stick(double, Milliseconds duration, Milliseconds release, Pokemon::StoryPace) override{
        pass(duration + release);
    }
    virtual void wait(Milliseconds duration) override{
        pass(duration);
    }
    virtual ScreenObservation observe() override{
        return {};
    }
    virtual StoryScreen read_screen() override{
        StoryScreen ret;
        switch (showing){
        case Showing::TITLE:
            break;
        case Showing::WORLD:
            ret.y_comm = true;
            break;
        case Showing::X_MENU:
            ret.main_menu = true;
            break;
        case Showing::OPTIONS:
            ret.options = true;
            ret.options_row = std::min<size_t>(option_row, 6);
            ret.options_column = options.contains(option_row) ? options[option_row] : StoryOptionsColumn::MIDDLE;
            break;
        case Showing::SAVE_PROMPT:
            ret.save = StorySaveScreen::PROMPT;
            break;
        case Showing::SAVING:
            ret.save = StorySaveScreen::SAVING_OR_DONE;
            break;
        case Showing::TEXT:
            ret.dialog = StoryDialog::WHITE;
            break;
        case Showing::FADE:
            ret.fade = StoryFade::BLACK;
            break;
        case Showing::BATTLE:
            ret.battle_slot = slot;
            break;
        case Showing::PAGE:
        case Showing::MOVES:
            break;
        }
        return ret;
    }
    virtual StoryNewGameScreen read_new_game_screen() override{
        return {};
    }
    virtual bool hold_stick(
        double degrees, Milliseconds duration,
        const std::function<bool(const StoryWalkFrame& frame)>& stop
    ) override{
        constexpr int64_t FRAME_MS = 60;
        const double radians = degrees * std::numbers::pi / 180;
        for (int64_t ms = 0; ms < duration.count(); ms += FRAME_MS){
            const double step = (double)std::min(FRAME_MS, duration.count() - ms);
            const double old_x = x;
            const double old_y = y;
            if (showing == Showing::WORLD){
                walk(std::sin(radians) * step, std::cos(radians) * step);
            }
            m_now += Milliseconds(FRAME_MS);
            GroundMotion motion{.response = 0.9, .speed = std::hypot(x - old_x, y - old_y) / step * 0.2};
            if (motion.speed > 0){
                motion.heading = std::fmod(std::atan2(x - old_x, y - old_y) * 180 / std::numbers::pi + 360, 360);
            }
            const StoryScreen screen = read_screen();
            if (stop(StoryWalkFrame{
                .at_ms = (double)m_now.count(),
                .motion = motion,
                .left_overworld = screen.dialog_or_fade() || screen.battle_slot,
            })){
                return true;
            }
        }
        return false;
    }
    virtual WallClock now() override{
        return WallClock::min() + m_now;
    }
    virtual void log(std::string_view line) override{
        lines.emplace_back(line);
    }
    virtual CancellableScope& scope() override{
        return m_scope;
    }

private:
    bool blocked(double at_x, double at_y) const{
        return std::any_of(walls.begin(), walls.end(), [&](const Wall& wall){
            return wall.x0 <= at_x && at_x <= wall.x1 && wall.y0 <= at_y && at_y <= wall.y1;
        });
    }
    void walk(double dx, double dy){
        if (!blocked(x + dx, y + dy)){
            x += dx;
            y += dy;
        }else if (std::abs(dx) > 1e-6 && !blocked(x + dx, y)){
            x += dx;
        }else if (std::abs(dy) > 1e-6 && !blocked(x, y + dy)){
            y += dy;
        }
        for (Trigger& trigger : triggers){
            if (!trigger.used && trigger.x0 <= x && x <= trigger.x1 && trigger.y0 <= y && y <= trigger.y1){
                trigger.used = true;
                start(trigger);
                return;
            }
        }
    }
    void pass(Milliseconds duration){
        m_now += duration;
        if (showing == Showing::FADE && m_now - m_shown_at > 1500ms){
            showing = Showing::WORLD;
        }
        if (showing == Showing::SAVING && m_now - m_shown_at > 3000ms){
            showing = Showing::WORLD;
            saves++;
        }
    }
    void on_button(Button button){
        switch (showing){
        case Showing::TITLE:
            //  It takes a button from its fourth press on.
            if (button == BUTTON_A && m_now >= 12000ms){
                start({.x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .what = Showing::FADE});
            }
            break;
        case Showing::WORLD:
            if (button == BUTTON_X){
                showing = Showing::X_MENU;
            }else if (button == BUTTON_A && talk){
                talk();
            }
            break;
        case Showing::X_MENU:
            if (button == BUTTON_B){
                showing = Showing::WORLD;
            }else if (button == BUTTON_R){
                showing = Showing::SAVE_PROMPT;
            }else if (button == BUTTON_A){
                showing = tile == options_tile ? Showing::OPTIONS : Showing::PAGE;
                option_row = 0;
            }
            break;
        case Showing::OPTIONS:
        case Showing::PAGE:
            if (button == BUTTON_B){
                showing = Showing::X_MENU;
            }
            break;
        case Showing::SAVE_PROMPT:
            if (button == BUTTON_A){
                showing = Showing::SAVING;
                m_shown_at = m_now;
            }
            break;
        case Showing::TEXT:
            if (button == BUTTON_A || button == BUTTON_B){
                if (--boxes == 0){
                    showing = m_back_to_moves ? Showing::MOVES : Showing::WORLD;
                    m_back_to_moves = false;
                }
            }
            break;
        case Showing::BATTLE:
            if (button == BUTTON_A && slot == BATTLE_SLOT_FIGHT){
                showing = Showing::MOVES;
            }else if (button == BUTTON_A && slot == BATTLE_SLOT_RUN && turns == 0){
                fled++;
                showing = Showing::TEXT;
                boxes = 1;
            }
            break;
        case Showing::MOVES:
            if (button == BUTTON_B){
                showing = Showing::BATTLE;
            }else if (button == BUTTON_A){
                if (move == empty_move){
                    showing = Showing::TEXT;
                    boxes = 1;
                    m_back_to_moves = true;
                    break;
                }
                moves_used.push_back(move);
                showing = Showing::BATTLE;
                if (turns <= 1){
                    showing = Showing::TEXT;
                    boxes = 2;
                }
                turns -= turns > 0;
            }
            break;
        case Showing::SAVING:
        case Showing::FADE:
            break;
        }
    }

    CancellableScope& m_scope;
    Milliseconds m_now = 0ms;
    Milliseconds m_shown_at = 0ms;
    bool m_back_to_moves = false;
};


std::string text_of(const StoryResult& result){
    return result ? std::format("{}", *result) : "done";
}
std::string code_of(const StoryResult& result){
    return result ? result->code : "done";
}


class Test : public UnitTest{
public:
    using Check = std::function<UnitTestResult(CancellableScope& scope)>;
    Test(const std::string& name, Check check)
        : UnitTest("PokemonSwSh::AutoStory - " + name)
        , m_check(std::move(check))
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        return run_with_test_image_distortions(logger, scope, name(), [&]{ return m_check(scope); });
    }
private:
    Check m_check;
};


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
            .walls = {}, .triggers = {}, .result = "walk_no_wall", .x = 2000, .y = 0
        },
        {
            .name = "around something", .walk = {.legs = {{0, 5000ms}}},
            .walls = {{-300, 2000, 300, 2200}}, .triggers = {}, .result = "done", .x = 520, .y = 5300, .tolerance = 400
        },
        {
            .name = "stuck", .walk = {.legs = {{0, 5000ms}}},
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
    };
    return cases;
}

UnitTestResult check_walk(const WalkCase& test, CancellableScope& scope){
    MadeUpGame game(scope);
    game.walls = test.walls;
    game.triggers = test.triggers;
    const StoryResult result = walk_story(game, test.walk);
    if (code_of(result) != test.result){
        return std::format("expected {}, got {} at ({:.0f}, {:.0f})", test.result, text_of(result), game.x, game.y);
    }
    if (std::hypot(game.x - test.x, game.y - test.y) > test.tolerance){
        return std::format("expected to be at ({:.0f}, {:.0f}), is at ({:.0f}, {:.0f})", test.x, test.y, game.x, game.y);
    }
    if (game.fled != test.fled){
        return std::format("expected {} battles, got {}", test.fled, game.fled);
    }
    return true;
}


//
//  Text and battles
//

UnitTestResult check_text(CancellableScope& scope){
    for (const bool with_b : {false, true}){
        MadeUpGame game(scope);
        game.start({.x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .what = Showing::TEXT, .boxes = 12});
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
    game.start({.x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .what = Showing::BATTLE, .turns = 4});
    const StoryResult result = mash_story(game, StoryMash{});
    if (result || game.moves_used != std::vector<size_t>{2, 2, 2, 2}){
        return std::format("{}, {} moves used", text_of(result), game.moves_used.size());
    }
    return true;
}

UnitTestResult check_no_escape(CancellableScope& scope){
    //  A trainer: running does not work, so it fights.
    MadeUpGame game(scope);
    game.start({.x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .what = Showing::BATTLE, .turns = 2});
    const StoryResult result = mash_story(game, StoryMash{.flee = true});
    if (result || game.fled != 0 || game.moves_used.size() != 2){
        return std::format("{}, {} moves used", text_of(result), game.moves_used.size());
    }
    return true;
}

UnitTestResult check_no_pp(CancellableScope& scope){
    MadeUpGame game(scope);
    game.start({.x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .what = Showing::BATTLE, .turns = 2});
    game.empty_move = 2;
    const StoryResult result = mash_story(game, StoryMash{});
    if (result || game.moves_used.empty() || game.moves_used.front() != 3){
        return std::format("{}, {} moves used", text_of(result), game.moves_used.size());
    }
    return true;
}

UnitTestResult check_endless(CancellableScope& scope){
    MadeUpGame game(scope);
    game.start({.x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .what = Showing::TEXT, .boxes = 100000});
    const StoryResult result = mash_story(game, StoryMash{});
    return code_of(result) == "mash_timeout" ? UnitTestResult(true) : UnitTestResult(text_of(result));
}

UnitTestResult check_talk(CancellableScope& scope){
    MadeUpGame game(scope);
    if (const StoryResult nobody = talk_story(game, false); code_of(nobody) != "talk_no_text"){
        return "nobody there: " + text_of(nobody);
    }
    game.talk = [&]{ game.start({.x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .what = Showing::TEXT, .boxes = 3}); };
    if (const StoryResult text = talk_story(game, false)){
        return "a text: " + text_of(text);
    }
    if (const StoryResult no_battle = talk_story(game, true); code_of(no_battle) != "battle_not_started"){
        return "no battle: " + text_of(no_battle);
    }
    return true;
}


//
//  Menus
//

UnitTestResult check_save(CancellableScope& scope){
    MadeUpGame game(scope);
    const StoryResult result = save_story(game);
    if (result || game.saves != 1 || game.showing != Showing::WORLD){
        return std::format("{}, {} saves", text_of(result), game.saves);
    }
    return true;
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
    stuck.start({.x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .what = Showing::TEXT, .boxes = 1000});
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
    const std::string expected =
        "00.00 01.01 01.02 01.03 01.04 01.05 01.06 01.07 01.08 01.09 01.10 01.11 01.12 01.13 01.14 01.15 01.16 ";
    return ids == expected ? UnitTestResult(true) : UnitTestResult("got " + ids);
}

UnitTestResult check_walk_args(CancellableScope&){
    auto read = [](const char* json){
        return read_story_walk(parse_json(json).to_object_throw(), true);
    };
    const StoryWalk walk = read(R"({"legs": [[255, 2400], [180, 1500]], "end": "fade_black"})");
    if (walk.legs != std::vector<StoryWalkLeg>{{255, 2400ms}, {180, 1500ms}} ||
        walk.end != StoryWalkEnd::FADE_BLACK || !walk.clear_battles || !walk.stall_check
    ){
        return "a good walk is read wrong";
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

//  A checkpoint of the plan in a made-up Postwick.
UnitTestResult check_checkpoint(CancellableScope& scope){
    MadeUpGame game(scope);
    game.talk = [&]{ game.start({.x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .what = Showing::TEXT, .boxes = 4}); };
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
    return unchecked.progress_ms() == 2450;
}


//
//  dayfine's frames
//

const char* const FRAMES = "PokemonSwSh/AutoStoryScreens/";

UnitTestResult check_frames(CancellableScope&){
    std::map<std::string, StoryScreen> expected;
    expected["main-menu"].main_menu = true;
    expected["menu-on-options"].main_menu = true;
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

    const std::string folder = std::string(FRAMES) + "menus/";
    if (!std::filesystem::exists(UNIT_TEST_RESOURCE_PATH() + folder)){
        return UnitTestResult(UnitTestResult::SKIPPED, "dayfine's frames are not in CommandLineTests");
    }
    std::string wrong;
    for (auto& [name, screen] : expected){
        const ImageRGB32 frame = load_test_image(folder + name + ".jpg");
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

UnitTestResult check_new_game_frames(CancellableScope&){
    const std::string folder = std::string(FRAMES) + "menus/";
    if (!std::filesystem::exists(UNIT_TEST_RESOURCE_PATH() + folder)){
        return UnitTestResult(UnitTestResult::SKIPPED, "dayfine's frames are not in CommandLineTests");
    }
    const StoryNewGameScreen language = read_new_game_screen(load_test_image(folder + "new_game_language.jpg"));
    const StoryNewGameScreen look = read_new_game_screen(load_test_image(folder + "new_game_look.jpg"));
    const StoryNewGameScreen confirm = read_new_game_screen(load_test_image(folder + "new_game_confirm.jpg"));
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
    const std::string folder = std::string(FRAMES) + "y_comm/";
    if (!std::filesystem::exists(UNIT_TEST_RESOURCE_PATH() + folder)){
        return UnitTestResult(UnitTestResult::SKIPPED, "dayfine's frames are not in CommandLineTests");
    }
    std::string wrong;
    size_t frames = 0;
    for (const auto& entry : std::filesystem::directory_iterator(UNIT_TEST_RESOURCE_PATH() + folder)){
        const std::string name = entry.path().stem().string();
        const ImageRGB32 frame = load_test_image(folder + entry.path().filename().string());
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


}   //  namespace


void add_tests_AutoStory(UnitTestDatabase& database){
    for (const WalkCase& test : walk_cases()){
        database.add<Test>(std::string("walk: ") + test.name, [&test](CancellableScope& scope){ return check_walk(test, scope); });
    }
    database.add<Test>("through a text", check_text);
    database.add<Test>("a battle", check_battle);
    database.add<Test>("a battle without escape", check_no_escape);
    database.add<Test>("a move without PP", check_no_pp);
    database.add<Test>("a text without end", check_endless);
    database.add<Test>("talk", check_talk);
    database.add<Test>("save", check_save);
    database.add<Test>("into the save", check_enter_save);
    database.add<Test>("options", check_options);
    database.add<Test>("new game", check_new_game);
    database.add<Test>("plans", check_plans);
    database.add<Test>("args of a walk", check_walk_args);
    database.add<Test>("a checkpoint", check_checkpoint);
    database.add<Test>("motion of the ground", check_motion);
    database.add<Test>("walk monitor", check_monitor);
    database.add<Test>("frames", check_frames);
    database.add<Test>("new game frames", check_new_game_frames);
    database.add<Test>("Y-Comm frames", check_y_comm_frames);
}



}
}
}
