/*  PokemonSwSh AutoStory: tests: wild Pokemon
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <format>
#include <numbers>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryWild.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using namespace StoryTests;


namespace{


//
//  A game with balls
//

//  A battle starts with a white flash, a while in which the readers know
//  nothing, and a text that goes away by itself. Then X opens the balls. When a
//  Pokemon breaks out of one, a text says so before the battle menu comes back.
class WildGame : public MadeUpGame{
public:
    using MadeUpGame::MadeUpGame;

    //  Of the start of a battle.
    Milliseconds flash = 300ms;
    Milliseconds quiet = 2500ms;
    Milliseconds message = 2000ms;
    //  From the ball to what comes of it.
    Milliseconds shaking = 6000ms;
    //  Balls that each Pokemon breaks out of.
    size_t breaks_free = 0;
    size_t balls = 50;
    //  Turns that it can take, for a player who fights.
    size_t health = 2;
    //  The text of who is in front of the player ends in a battle.
    bool talk_starts_battle = false;
    //  The X menu fades out as white after it closed.
    Milliseconds menu_fade_out = 0ms;
    bool menu_stuck = false;

    //  The legs that meet a Pokemon or a text, counted from 1, and how far into
    //  the leg.
    std::vector<size_t> battle_legs;
    std::vector<size_t> text_legs;
    Milliseconds into_leg = 700ms;

    size_t thrown = 0;
    size_t caught = 0;
    //  The balls thrown before the first time that Fight was picked.
    std::optional<size_t> fought_after;
    std::vector<double> legs;
    std::string pressed;

    void meet(){
        start_battle(health);
        m_in_battle = true;
        show_until(Page::FLASH, Showing::WHITE_FADE, flash);
    }
    //  The X menu was closed just before, and shows for so long.
    void close_menu_now(Milliseconds left){
        show_until(Page::MENU_FADE, Showing::WHITE_FADE, left);
    }

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        pressed += name_of(button);
        //  Until the game sees it, something else can have come on the screen.
        constexpr Milliseconds LAG = 60ms;
        pass(LAG);
        update();
        if (m_page != Page::NONE){
            on_page(button);
        }else if (showing == Showing::BATTLE && button == BUTTON_X){
            if (balls > 0){
                show(Page::BALLS, Showing::UNKNOWN);
            }
        }else if (showing == Showing::X_MENU && button == BUTTON_B && menu_stuck){
            //  It does not close.
        }else{
            const bool in_menu = showing == Showing::X_MENU;
            if (showing == Showing::BATTLE && button == BUTTON_A && !fought_after){
                fought_after = thrown;
            }
            MadeUpGame::press(button, hold, release - LAG);
            if (in_menu && showing == Showing::WORLD && menu_fade_out > hold + release){
                show_until(Page::MENU_FADE, Showing::WHITE_FADE, menu_fade_out - hold - release);
            }
            return;
        }
        pass(hold + release - LAG);
    }
    virtual StoryScreen read_screen() override{
        update();
        return MadeUpGame::read_screen();
    }
    virtual bool hold_stick(
        double degrees, Milliseconds duration,
        const std::function<bool(const StoryWalkFrame& frame)>& stop
    ) override{
        legs.push_back(degrees);
        const bool battle = std::find(battle_legs.begin(), battle_legs.end(), legs.size()) != battle_legs.end();
        const bool text = std::find(text_legs.begin(), text_legs.end(), legs.size()) != text_legs.end();
        if (!battle && !text){
            return MadeUpGame::hold_stick(degrees, duration, stop);
        }
        if (MadeUpGame::hold_stick(degrees, into_leg, stop)){
            return true;
        }
        if (battle){
            meet();
        }else{
            start_text(2);
        }
        return MadeUpGame::hold_stick(degrees, duration - into_leg, stop);
    }

private:
    enum class Page{ NONE, FLASH, QUIET, MESSAGE, BALLS, SHAKING, POKEDEX, MENU_FADE };

    static const char* name_of(Button button){
        return button == BUTTON_A ? "A" : button == BUTTON_B ? "B" : button == BUTTON_X ? "X" : "?";
    }

    void show(Page page, Showing what){
        m_page = page;
        showing = what;
    }
    void show_until(Page page, Showing what, Milliseconds duration){
        show(page, what);
        m_until = time() + duration;
    }

    void on_page(Button button){
        if (m_page == Page::BALLS && button == BUTTON_A){
            balls--;
            thrown++;
            m_balls_at_it++;
            show_until(Page::SHAKING, Showing::UNKNOWN, shaking);
        }else if (m_page == Page::BALLS && button == BUTTON_B){
            show(Page::NONE, Showing::BATTLE);
        }else if (m_page == Page::POKEDEX && button == BUTTON_B){
            m_page = Page::NONE;
            start_text(2);
        }
    }

    //  What happens by itself.
    void update(){
        if (m_page == Page::NONE){
            if (showing == Showing::WORLD && m_in_battle){
                m_in_battle = false;
                m_balls_at_it = 0;
            }
            if (showing == Showing::WORLD && talk_starts_battle && m_talked){
                talk_starts_battle = false;
                meet();
            }
            //  One that the player walked into.
            if (showing == Showing::BATTLE && !m_in_battle){
                meet();
            }
            m_talked = showing == Showing::TEXT;
            return;
        }
        if (m_page == Page::BALLS || m_page == Page::POKEDEX){
            return;
        }
        while (time() >= m_until){
            const Page page = m_page;
            if (page == Page::FLASH){
                show(Page::QUIET, Showing::UNKNOWN);
                m_until += quiet;
            }else if (page == Page::QUIET){
                show(Page::MESSAGE, Showing::TEXT);
                m_until += message;
            }else if (page == Page::MENU_FADE){
                show(Page::NONE, Showing::WORLD);
                return;
            }else if (page == Page::SHAKING && m_balls_at_it > breaks_free){
                caught++;
                show(Page::POKEDEX, Showing::UNKNOWN);
                return;
            }else if (page == Page::SHAKING){
                show(Page::MESSAGE, Showing::TEXT);
                m_until += message;
            }else{
                show(Page::NONE, Showing::BATTLE);
                return;
            }
        }
    }

    Page m_page = Page::NONE;
    Milliseconds m_until = 0ms;
    bool m_in_battle = false;
    bool m_talked = false;
    //  Of the balls at this one.
    size_t m_balls_at_it = 0;
};

std::string state_of(const WildGame& game, const StoryResult& result){
    return std::format(
        "{}; {} thrown, {} caught, {} moves, pressed {}",
        text_of(result), game.thrown, game.caught, game.moves_used.size(), game.pressed
    );
}


//
//  Balls
//

//  The Slowpoke in the station, that a text starts the battle with.
UnitTestResult check_catch(CancellableScope& scope){
    //  Whenever the battle menu opens, no press may pick a move. Its first
    //  menu can come under an A that was meant for the text before it.
    for (Milliseconds extra = 0ms; extra < 600ms; extra += 40ms){
        for (const size_t breaks_free : {(size_t)0, (size_t)3}){
            WildGame game(scope);
            size_t talked = 0;
            game.talk = [&]{ talked++; game.start_text(1); };
            game.talk_starts_battle = true;
            game.quiet += extra;
            game.shaking += extra * 3;
            game.breaks_free = breaks_free;
            const StoryResult result = catch_story_pokemon(game);
            if (result || game.caught != 1 || game.thrown != breaks_free + 1 || game.showing != Showing::WORLD){
                return state_of(game, result);
            }
            if (talked != 1 || game.fought_after.value_or(0) != 0 || !game.moves_used.empty()){
                return std::format("talked {} times; {}", talked, state_of(game, result));
            }
        }
    }
    return true;
}

UnitTestResult check_catch_in_battle(CancellableScope& scope){
    WildGame game(scope);
    game.talk = [&]{ game.start_text(100); };
    game.start_battle(5);
    game.breaks_free = 1;
    const StoryResult result = catch_story_pokemon(game);
    if (result || game.caught != 1 || game.thrown != 2){
        return state_of(game, result);
    }
    return true;
}

//  A battle that takes much longer to start than the wait for one.
UnitTestResult check_slow_start(CancellableScope& scope){
    WildGame game(scope);
    game.talk = [&]{ game.start_text(1); };
    game.talk_starts_battle = true;
    game.quiet = 15s;
    const StoryResult result = catch_story_pokemon(game);
    if (result || game.caught != 1 || !game.moves_used.empty()){
        return state_of(game, result);
    }
    return true;
}

UnitTestResult check_out_of_balls(CancellableScope& scope){
    WildGame game(scope);
    game.start_battle(5);
    game.breaks_free = 1000;
    const StoryResult result = catch_story_pokemon(game);
    if (code_of(result) != "out_of_balls" || game.thrown != 20 || game.fought_after || game.showing != Showing::BATTLE){
        return state_of(game, result);
    }
    return true;
}

UnitTestResult check_no_balls_left(CancellableScope& scope){
    WildGame game(scope);
    game.start_battle(5);
    game.breaks_free = 1000;
    game.balls = 3;
    const StoryResult result = catch_story_pokemon(game);
    if (code_of(result) != "ball_menu_not_open" || game.thrown != 3 || game.fought_after){
        return state_of(game, result);
    }
    return true;
}

UnitTestResult check_no_encounter(CancellableScope& scope){
    WildGame game(scope);
    const StoryResult result = catch_story_pokemon(game);
    if (code_of(result) != "no_encounter" || game.pressed != "AXB" || game.showing != Showing::WORLD){
        return state_of(game, result);
    }
    return true;
}

UnitTestResult check_catch_timeout(CancellableScope& scope){
    WildGame game(scope);
    game.start_battle(5);
    game.shaking = 1h;
    const WallClock start = game.now();
    const StoryResult result = catch_story_pokemon(game);
    const auto taken = std::chrono::duration_cast<std::chrono::seconds>(game.now() - start);
    if (code_of(result) != "catch_timeout" || taken < 600s || taken > 605s || game.thrown != 1){
        return std::format("after {} s: {}", taken.count(), state_of(game, result));
    }
    return true;
}

UnitTestResult check_menu_stuck(CancellableScope& scope){
    WildGame game(scope);
    game.start_battle(5);
    game.menu_stuck = true;
    const StoryResult result = catch_story_pokemon(game);
    if (code_of(result) != "menu_not_closed" || game.caught != 1){
        return state_of(game, result);
    }
    return true;
}


//  Shows one screen after the other, one for each look, whatever is pressed.
class ScreenList : public MadeUpGame{
public:
    using MadeUpGame::MadeUpGame;

    std::string screens;
    char last = '.';
    std::string pressed;

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        pressed += button == BUTTON_A ? 'A' : button == BUTTON_B ? 'B' : button == BUTTON_X ? 'X' : '?';
        pass(hold + release);
    }
    virtual StoryScreen read_screen() override{
        const char screen = m_next < screens.size() ? screens[m_next++] : last;
        StoryScreen ret;
        ret.main_menu = screen == 'm';
        ret.dialog = screen == 't' ? StoryDialog::WHITE : StoryDialog::NONE;
        ret.fade = screen == 'f' ? StoryFade::BLACK : StoryFade::NONE;
        if (screen == 'b'){
            ret.battle_slot = BATTLE_SLOT_FIGHT;
        }
        return ret;
    }

private:
    size_t m_next = 0;
};

//  dayfine's cases. ".": nothing known, "t": a text, "f": a fade, "b": the
//  battle menu, "m": the X menu, which is looked at twice before it is closed.
UnitTestResult check_catch_presses(CancellableScope& scope){
    struct Case{
        const char* name;
        const char* screens;
        char last;
        const char* result;
        const char* pressed;
    };
    for (const Case& test : {
        Case{"starts it with A",        "....tb.t....mm",      '.', "done",               "AAXAABXB"},
        Case{"starts it from a fade",   "....fb.t....mm",      '.', "done",               "AAXAABXB"},
        Case{"two balls",               "b.t......b.mm",       '.', "done",               "XAABXBXAAB"},
        Case{"a menu before the balls", "mb.mm",               '.', "done",               "XAAB"},
        Case{"a menu that opens late",  "b.....mm",            '.', "done",               "XAAXB"},
        Case{"no balls",                "b",                   'b', "ball_menu_not_open", "X"},
        Case{"a menu that stays",       "b.",                  'm', "menu_not_closed",    "XAAB"},
        Case{"nobody there",            ".............mm",     '.', "no_encounter",       "AXB"},
    }){
        ScreenList game(scope);
        game.screens = test.screens;
        game.last = test.last;
        const StoryResult result = catch_story_pokemon(game);
        if (code_of(result) != test.result || game.pressed != test.pressed){
            return std::format("{}: {}, pressed {}", test.name, text_of(result), game.pressed);
        }
    }
    //  A text without an end.
    ScreenList game(scope);
    game.last = 't';
    const StoryResult result = catch_story_pokemon(game);
    if (code_of(result) != "catch_timeout" || game.pressed.find_first_not_of('A') != std::string::npos){
        return "a text without an end: " + text_of(result);
    }
    return true;
}


//
//  Tall grass
//

struct GrassCase{
    const char* name;
    StoryGrass grass;
    std::vector<size_t> battle_legs;
    std::vector<size_t> text_legs = {};
    size_t breaks_free = 0;
    const char* result = "done";
    std::vector<double> legs;
    size_t thrown = 0;
    size_t caught = 0;
    size_t moves = 0;
    //  Before the first move.
    std::optional<size_t> fought_after = std::nullopt;
};

const std::vector<GrassCase>& grass_cases(){
    static const std::vector<GrassCase> cases{
        {
            .name = "up and down until a battle", .grass = {.max_legs = 8}, .battle_legs = {3},
            .legs = {0, 180, 0}, .moves = 2, .fought_after = 0
        },
        {
            .name = "the legs start again after a battle", .grass = {.battles = 2, .max_legs = 8}, .battle_legs = {2, 3},
            .legs = {0, 180, 0}, .moves = 4, .fought_after = 0
        },
        {
            .name = "no second battle", .grass = {.battles = 2, .max_legs = 3}, .battle_legs = {1},
            .result = "no_battle", .legs = {0, 0, 180, 0}, .moves = 2, .fought_after = 0
        },
        {
            .name = "a battle on the way in", .grass = {.enter = {90, 2200ms}, .battles = 2, .max_legs = 8}, .battle_legs = {1, 3},
            .legs = {90, 0, 180}, .moves = 4, .fought_after = 0
        },
        {
            .name = "balls", .grass = {.enter = {90, 2200ms}, .battles = 2, .max_legs = 8, .catch_them = true},
            .battle_legs = {1, 2}, .breaks_free = 1, .legs = {90, 0}, .thrown = 4, .caught = 2
        },
        {
            .name = "the last ball", .grass = {.enter = {90, 2200ms}, .max_legs = 4, .catch_them = true},
            .battle_legs = {1}, .breaks_free = 7, .legs = {90}, .thrown = 8, .caught = 1
        },
        {
            .name = "out of balls", .grass = {.enter = {90, 2200ms}, .max_legs = 4, .catch_them = true},
            .battle_legs = {1}, .breaks_free = 8, .legs = {90}, .thrown = 8, .moves = 2, .fought_after = 8
        },
        {
            .name = "its own directions", .grass = {.sweep = {270, 270, 90, 90}, .max_legs = 10}, .battle_legs = {6},
            .legs = {270, 270, 90, 90, 270, 270}, .moves = 2, .fought_after = 0
        },
        {
            .name = "no directions", .grass = {.sweep = {}, .max_legs = 8}, .battle_legs = {3},
            .legs = {0, 180, 0}, .moves = 2, .fought_after = 0
        },
        {
            .name = "a text on the way", .grass = {.max_legs = 5}, .battle_legs = {4}, .text_legs = {1, 2},
            .legs = {0, 180, 0, 180}, .moves = 2, .fought_after = 0
        },
        {
            .name = "nothing there", .grass = {.enter = {90, 800ms}, .max_legs = 2}, .battle_legs = {},
            .result = "no_battle", .legs = {90, 0, 180}
        },
    };
    return cases;
}

UnitTestResult check_grass(const GrassCase& test, CancellableScope& scope){
    WildGame game(scope);
    game.battle_legs = test.battle_legs;
    game.text_legs = test.text_legs;
    game.breaks_free = test.breaks_free;
    const StoryResult result = battle_in_grass(game, test.grass);
    if (code_of(result) != test.result || game.legs != test.legs || game.showing != Showing::WORLD){
        return std::format("{} legs; {}", game.legs.size(), state_of(game, result));
    }
    if (game.thrown != test.thrown || game.caught != test.caught ||
        game.moves_used.size() != test.moves || game.fought_after != test.fought_after
    ){
        return state_of(game, result);
    }
    return true;
}

//  Whenever the battle menu opens, the balls come before a move.
UnitTestResult check_grass_no_fight(CancellableScope& scope){
    for (Milliseconds extra = 0ms; extra < 600ms; extra += 40ms){
        WildGame game(scope);
        game.battle_legs = {1};
        game.message += extra;
        const StoryResult result = battle_in_grass(game, {.enter = {90, 1500ms}, .max_legs = 4, .catch_them = true});
        if (result || game.caught != 1 || game.fought_after){
            return std::format("with {} ms more: {}", extra.count(), state_of(game, result));
        }
    }
    return true;
}

//  The start of the last leg meets it: its flash is over before a leg looks for
//  one, and its menu comes long after the leg.
UnitTestResult check_grass_missed_flash(CancellableScope& scope){
    WildGame game(scope);
    game.battle_legs = {3};
    game.into_leg = 100ms;
    game.quiet = 6000ms;
    const StoryResult result = battle_in_grass(game, {.enter = {90, 800ms}, .max_legs = 2, .catch_them = true});
    if (result || game.legs.size() != 3 || game.caught != 1){
        return std::format("{} legs; {}", game.legs.size(), state_of(game, result));
    }
    return true;
}

//  The X menu that was closed before a leg is not a battle.
UnitTestResult check_grass_menu_fade(CancellableScope& scope){
    WildGame game(scope);
    game.menu_fade_out = 1000ms;
    game.close_menu_now(500ms);
    game.battle_legs = {2};
    const StoryResult result = battle_in_grass(game, {.enter = {90, 2200ms}, .max_legs = 1, .catch_them = true});
    if (result || game.legs != std::vector<double>{90, 0} || std::abs(game.x - 1700) > 70 || game.caught != 1){
        return std::format("{} legs, {:.0f} ms to the right; {}", game.legs.size(), game.x, state_of(game, result));
    }
    return true;
}

UnitTestResult check_grass_failures(CancellableScope& scope){
    WildGame no_balls(scope);
    no_balls.battle_legs = {1};
    no_balls.balls = 0;
    const StoryResult first = battle_in_grass(no_balls, {.max_legs = 4, .catch_them = true});
    if (code_of(first) != "ball_menu_not_open"){
        return "no balls: " + state_of(no_balls, first);
    }
    //  A text without an end instead of a battle.
    WildGame text(scope);
    text.battle_legs = {1};
    text.message = 1h;
    const StoryResult second = battle_in_grass(text, {.max_legs = 4});
    if (code_of(second) != "mash_timeout" || text.legs.size() != 1){
        return "no end: " + state_of(text, second);
    }
    return true;
}


//
//  The Onix
//

constexpr double VIEW = 70;

//  How far a direction is to the right of another one, -180 to 180.
double to_the_right(double degrees, double from){
    return std::fmod(degrees - from + 180 + 720, 360) - 180;
}

//  A field with an Onix that walks around.
class OnixGame : public WildGame{
public:
    using WildGame::WildGame;

    double onix_x = 0;
    double onix_y = 0;
    //  East for each turn of the camera.
    double wanders = 0;

    std::optional<double> onix_offset() const{
        const double bearing = std::atan2(onix_x - x, onix_y - y) * 180 / std::numbers::pi;
        const double offset = to_the_right(bearing, camera) / VIEW;
        return std::abs(offset) <= 0.5 ? std::optional<double>(offset) : std::nullopt;
    }
    void place_onix(){
        triggers = {{onix_x - 300, onix_y - 300, onix_x + 300, onix_y + 300, Showing::BATTLE}};
    }

    virtual void turn_camera(double stick_x, Milliseconds hold, Milliseconds release) override{
        //  A short turn is slower than a long one: the width of the picture in
        //  1.5 seconds.
        camera = std::fmod(camera + stick_x * (double)hold.count() / 1500 * VIEW + 720, 360);
        turns_made++;
        onix_x += wanders;
        place_onix();
        pass(hold + release);
    }

    size_t turns_made = 0;
};

UnitTestResult check_walk_at_onix(CancellableScope& scope){
    struct Case{ double degrees; double distance; double wanders; };
    for (const Case& test : {
        Case{0, 3000, 0}, Case{20, 5000, 0}, Case{-30, 5000, 0}, Case{100, 6000, 0},
        Case{10, 6000, 150}, Case{30, 8000, -200},
    }){
        OnixGame game(scope);
        game.onix_x = std::sin(test.degrees * std::numbers::pi / 180) * test.distance;
        game.onix_y = std::cos(test.degrees * std::numbers::pi / 180) * test.distance;
        game.wanders = test.wanders;
        game.place_onix();
        const StoryResult result = walk_at_onix(game, [&]{ return game.onix_offset(); });
        //  At its menu: the battle itself is for the next step.
        if (result || game.showing != Showing::BATTLE || game.pressed.contains('A')){
            return std::format(
                "{} degrees: {} turns, at ({:.0f}, {:.0f}); {}",
                test.degrees, game.turns_made, game.x, game.y, state_of(game, result)
            );
        }
        //  And the next step, which loses to it here after two moves.
        if (const StoryResult battle = mash_story(game, StoryMash{}); battle || game.moves_used.size() != 2){
            return state_of(game, battle);
        }
    }
    return true;
}


//  Writes down what is done.
class OnixSteps : public MadeUpGame{
public:
    using MadeUpGame::MadeUpGame;

    std::string done;
    //  The walk that leaves the overworld, counted from 1, and an earlier one
    //  that meets a text instead of a battle.
    size_t battle_walk = 0;
    size_t text_walk = 0;

    virtual void turn_camera(double stick_x, Milliseconds hold, Milliseconds release) override{
        done += std::format("{}{} ", stick_x > 0 ? "right " : "left ", hold.count());
        pass(hold + release);
    }
    virtual bool hold_stick(
        double degrees, Milliseconds duration,
        const std::function<bool(const StoryWalkFrame& frame)>& stop
    ) override{
        done += std::format("walk {:.0f} {} ", degrees, duration.count());
        m_walks++;
        if (m_walks == battle_walk){
            start_battle(1);
        }
        if (m_walks == text_walk){
            start_text(2);
        }
        //  From its first frame on: there was no menu before it.
        return stop(StoryWalkFrame{.at_ms = 0, .left_overworld = m_walks == battle_walk || m_walks == text_walk});
    }

private:
    size_t m_walks = 0;
};

//  dayfine's cases, with places from the middle of the picture.
UnitTestResult check_onix_steps(CancellableScope& scope){
    using Seen = std::vector<std::optional<double>>;
    struct Case{
        const char* name;
        Seen seen;
        size_t battle_walk;
        const char* result;
        std::string done;
    };
    std::string looks;
    for (size_t c = 0; c < 12; c++){
        looks += "right 300 ";
    }
    std::string walks;
    for (size_t c = 0; c < 40; c++){
        walks += "walk 0 700 ";
    }
    //  It is out of view every other time: the looks of the whole walk count.
    Seen lost;
    std::string lost_walks;
    for (size_t c = 0; c < 12; c++){
        lost.insert(lost.end(), {0.0, std::nullopt});
        lost_walks += "walk 0 700 right 300 ";
    }
    for (const Case& test : {
        Case{"turns, then walks",   {0.30, 0.02},               1, "done",               "right 400 walk 0 700 "},
        Case{"not in view",         {std::nullopt, -0.05},      1, "done",               "right 300 walk 0 700 "},
        Case{"to the left",         {-0.2, 0.0},                1, "done",               "left 300 walk 0 700 "},
        Case{"far to the left",     {-0.45, -0.1, 0.09, 0.08},  1, "done",               "left 400 left 150 right 135 walk 0 700 "},
        Case{"walks on",            {0.0, 0.01, 0.1, 0.0},      3, "done",               "walk 0 700 walk 0 700 right 150 walk 0 700 "},
        Case{"never in view",       {},                         1, "target_not_seen",    looks},
        Case{"lost again and again", lost,                      0, "target_not_seen",    lost_walks},
        Case{"never reached",       Seen(50, 0.0),              0, "target_not_reached", walks},
    }){
        OnixSteps game(scope);
        game.battle_walk = test.battle_walk;
        size_t looked = 0;
        const StoryResult result = walk_at_onix(game, [&]() -> std::optional<double>{
            return looked < test.seen.size() ? test.seen[looked++] : std::nullopt;
        });
        if (code_of(result) != test.result || game.done != test.done){
            return std::format("{}: {}; {}", test.name, text_of(result), game.done);
        }
    }
    //  Someone else on the way there.
    OnixSteps game(scope);
    game.text_walk = 1;
    game.battle_walk = 2;
    const StoryResult result = walk_at_onix(game, []() -> std::optional<double>{ return 0; });
    if (result || game.done != "walk 0 700 walk 0 700 " || game.showing != Showing::BATTLE){
        return std::format("a text on the way: {}; {}", text_of(result), game.done);
    }
    return true;
}

UnitTestResult check_onix_battle_on_screen(CancellableScope& scope){
    for (const Showing showing : {Showing::BATTLE, Showing::WHITE_FADE, Showing::FADE, Showing::WORLD}){
        WildGame flash(scope);
        OnixSteps other(scope);
        if (showing == Showing::WHITE_FADE){
            flash.meet();
            const StoryResult result = walk_at_onix(flash, []() -> std::optional<double>{ return std::nullopt; });
            if (result || flash.showing != Showing::BATTLE || !flash.legs.empty()){
                return "the flash: " + state_of(flash, result);
            }
            continue;
        }
        OnixSteps& game = other;
        game.showing = showing;
        size_t looked = 0;
        const StoryResult result = walk_at_onix(game, [&]() -> std::optional<double>{ looked++; return std::nullopt; });
        const bool battle = showing == Showing::BATTLE;
        if (code_of(result) != (battle ? "done" : "target_not_seen") || (looked == 0) != battle || game.done.empty() != battle){
            return std::format("screen {}: {}; {}", (int)showing, text_of(result), game.done);
        }
    }
    return true;
}


//
//  Where the Onix is
//

struct Patch{
    size_t x, y, w, h;
    uint32_t color = 0xff888888;
};
//  Grass, and trees in the back.
ImageRGB32 draw(const std::vector<Patch>& patches, size_t scale = 1){
    ImageRGB32 image(1920 / scale, 1080 / scale);
    image.fill(0xff5aa03c);
    auto paint = [&](const Patch& patch){
        for (size_t y = patch.y / scale; y < (patch.y + patch.h) / scale; y++){
            for (size_t x = patch.x / scale; x < (patch.x + patch.w) / scale; x++){
                image.pixel(x, y) = patch.color;
            }
        }
    };
    paint({0, 200, 1920, 250, 0xff1e3214});
    for (const Patch& patch : patches){
        paint(patch);
    }
    return image;
}

UnitTestResult check_find_onix(CancellableScope&){
    struct Case{
        const char* name;
        std::vector<Patch> patches;
        //  The middle of what is found, in pixels of 1920.
        std::optional<double> x;
    };
    const Patch player{900, 560, 120, 200};
    for (const Case& test : std::vector<Case>{
        {"nothing",                     {}, std::nullopt},
        {"to the right",                {{1400, 350, 120, 200}}, 1460},
        {"to the left",                 {{100, 400, 60, 90}}, 130},
        {"in the middle, far away",     {{920, 380, 80, 100}}, 960},
        {"the player",                  {player}, std::nullopt},
        {"smaller than the player",     {player, {1200, 420, 60, 60}}, 1230},
        {"as low as the player",        {player, {1130, 560, 80, 200}}, 1170},
        {"the largest one",             {{200, 400, 100, 100}, {1500, 400, 110, 100}, {1700, 700, 90, 100}}, 1555},
        //  The first is larger as a box, but has a hole.
        {"the most pixels",             {{200, 400, 200, 200}, {210, 410, 180, 180, 0xff1e3214}, {1500, 400, 100, 100}}, 1550},
        {"rocks that touch",            {{1000, 330, 60, 60}, {1060, 380, 60, 60}, {1120, 430, 60, 60}, {300, 400, 90, 90}}, 1090},
        {"rocks that touch in a corner", {{1000, 330, 60, 60}, {1060, 390, 60, 60}, {1120, 450, 60, 60}, {300, 400, 90, 90}}, 345},
        {"too small",                   {{1400, 400, 30, 49}}, std::nullopt},
        {"just large enough",           {{1400, 400, 30, 50}}, 1415},
        {"the darkest grey",            {{1400, 400, 60, 60, 0xff6e6e6e}}, 1430},
        {"the lightest grey",           {{1400, 400, 60, 60, 0xffa0a0a0}}, 1430},
        {"too dark",                    {{1400, 400, 60, 60, 0xff6d6e6e}}, std::nullopt},
        {"too light",                   {{1400, 400, 60, 60, 0xffa0a0a1}}, std::nullopt},
        {"a red cliff",                 {{1200, 300, 600, 300, 0xffa06450}}, std::nullopt},
        {"in the hills",                {{1400, 150, 100, 120}}, std::nullopt},
        {"below the ground",            {{1400, 972, 100, 100}}, std::nullopt},
    }){
        for (const size_t scale : {(size_t)1, (size_t)2}){
            const std::optional<double> found = find_story_onix(draw(test.patches, scale));
            const std::optional<double> expected = test.x ? std::optional<double>(*test.x / 1920 - 0.5) : std::nullopt;
            if (found.has_value() != expected.has_value() || (found && std::abs(*found - *expected) > 0.002)){
                return std::format(
                    "{}, 1/{} of the size: found at {:.3f}, expected {:.3f} (9: not found)",
                    test.name, scale, found.value_or(9), expected.value_or(9)
                );
            }
        }
    }
    return find_story_onix(ImageViewRGB32()) == std::nullopt;
}


}   //  namespace


void add_tests_AutoStoryWild(UnitTestDatabase& database){
    database.add<Test>("wild: catch it", check_catch);
    database.add<Test>("wild: catch it in a battle", check_catch_in_battle);
    database.add<Test>("wild: a battle that starts slowly", check_slow_start);
    database.add<Test>("wild: out of balls", check_out_of_balls);
    database.add<Test>("wild: no balls left", check_no_balls_left);
    database.add<Test>("wild: no encounter", check_no_encounter);
    database.add<Test>("wild: catch timeout", check_catch_timeout);
    database.add<Test>("wild: a menu that does not close", check_menu_stuck);
    database.add<Test>("wild: presses of a catch", check_catch_presses);
    for (const GrassCase& test : grass_cases()){
        database.add<Test>(std::string("grass: ") + test.name, [&test](CancellableScope& scope){ return check_grass(test, scope); });
    }
    database.add<Test>("grass: balls before a move", check_grass_no_fight);
    database.add<Test>("grass: a flash that was missed", check_grass_missed_flash);
    database.add<Test>("grass: the menu fades out", check_grass_menu_fade);
    database.add<Test>("grass: failures", check_grass_failures);
    database.add<Test>("Onix: walk at it", check_walk_at_onix);
    database.add<Test>("Onix: steps", check_onix_steps);
    database.add<Test>("Onix: a battle on the screen", check_onix_battle_on_screen);
    database.add<Test>("Onix: find it", check_find_onix);
}



}
}
}
