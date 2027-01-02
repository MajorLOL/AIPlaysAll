/*  PokemonSwSh AutoStory: tests: trains, taxis and people to ask
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "PokemonSwSh_AutoStoryImage.h"
#include "PokemonSwSh_AutoStoryTravel.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using namespace StoryTests;
using StoryImage::Box;


namespace{


//  Writes down what the steps do.
class WatchedGame : public MadeUpGame{
public:
    using MadeUpGame::MadeUpGame;

    std::string inputs;

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        note(
            button == BUTTON_A ? "A" : button == BUTTON_B ? "B" : button == BUTTON_X ? "X" :
            button == BUTTON_PLUS ? "+" : "?"
        );
        if (takes_button(button)){
            wait(hold + release);
        }else{
            MadeUpGame::press(button, hold, release);
        }
    }
    virtual void dpad(DpadPosition direction, Milliseconds hold, Milliseconds release) override{
        note(
            direction == DPAD_DOWN ? "Down" : direction == DPAD_UP ? "Up" :
            direction == DPAD_LEFT ? "Left" : direction == DPAD_RIGHT ? "Right" : "?"
        );
        if (takes_dpad(direction)){
            wait(hold + release);
        }else{
            MadeUpGame::dpad(direction, hold, release);
        }
    }
    virtual void stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace pace) override{
        note(std::format("{:.0f}/{}", degrees, duration.count()));
        if (takes_stick(degrees, duration)){
            wait(duration + release);
        }else{
            MadeUpGame::stick(degrees, duration, release, pace);
        }
    }

    int64_t seconds() const{
        return time().count() / 1000;
    }

protected:
    //  Whether something of this game takes the input, and not the made-up game
    //  that they all are.
    virtual bool takes_button(Button){
        return false;
    }
    virtual bool takes_dpad(DpadPosition){
        return false;
    }
    virtual bool takes_stick(double, Milliseconds){
        return false;
    }

    void note(const std::string& input){
        if (!inputs.empty()){
            inputs += " ";
        }
        inputs += input;
    }
};

UnitTestResult result_of(const std::string& wrong){
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


//
//  Trains
//

//  An attendant, whose last text brings up a list of places. The text stays
//  behind it.
class Station : public WatchedGame{
public:
    Station(CancellableScope& scope)
        : WatchedGame(scope)
    {
        talk = [this]{ start_text(texts); };
    }

    size_t texts = 2;
    bool has_list = true;
    size_t row = 0;
    //  Presses of the D-pad that do nothing.
    size_t lost_presses = 0;
    //  Whether the list can be read once the cursor has moved.
    bool reads_moved_cursor = true;
    std::optional<size_t> boarded;

    void open_list(){
        start_text(1);
        m_list_at = time();
    }
    std::optional<size_t> station_row(){
        return list_shows() && (reads_moved_cursor || !m_moved) ? std::optional<size_t>(row) : std::nullopt;
    }

protected:
    virtual bool takes_button(Button button) override{
        if (list_shows()){
            if (button == BUTTON_A){
                boarded = row;
            }
            if (button == BUTTON_A || button == BUTTON_B){
                m_list_at.reset();
                showing = Showing::WORLD;
            }
            return true;
        }
        if (has_list && showing == Showing::TEXT && boxes == 1 && !m_list_at){
            m_list_at = time() + 400ms;
        }
        return m_list_at.has_value();
    }
    virtual bool takes_dpad(DpadPosition direction) override{
        if (!list_shows()){
            return false;
        }
        if (lost_presses > 0){
            lost_presses--;
            return true;
        }
        m_moved = true;
        row = (row + (direction == DPAD_DOWN ? 1 : 2)) % 3;
        return true;
    }

private:
    bool list_shows() const{
        return m_list_at && *m_list_at <= time();
    }

    std::optional<Milliseconds> m_list_at;
    bool m_moved = false;
};

StoryResult to_crown_tundra(Station& game){
    return board_crown_tundra_train(game, [&]{ return game.station_row(); });
}
StoryResult to_wild_area(Station& game){
    return board_wild_area_train(game, [&]{ return game.station_row(); });
}

UnitTestResult check_train(CancellableScope& scope){
    std::string wrong;
    auto check = [&](const std::string& name, Station& game, const StoryResult& result, const std::string& inputs){
        if (result || game.boarded != (size_t)1 || game.inputs != inputs){
            wrong += std::format(
                "{}: {}, place {}, {}\n",
                name, text_of(result), game.boarded ? std::to_string(*game.boarded) : "none", game.inputs
            );
        }
    };
    {
        Station game(scope);
        check("the Crown Tundra", game, to_crown_tundra(game), "A A A Down A");
    }
    {
        Station game(scope);
        check("the Wild Area", game, to_wild_area(game), "A A A Down A");
    }
    {
        Station game(scope);
        game.texts = 6;
        check("a long talk", game, to_crown_tundra(game), "A A A A A A A Down A");
    }
    {
        Station game(scope);
        game.open_list();
        check("the list is there already", game, to_crown_tundra(game), "Down A");
    }
    {
        Station game(scope);
        game.lost_presses = 1;
        check("a lost press", game, to_crown_tundra(game), "A A A Down Down A");
    }
    {
        Station game(scope);
        game.row = 1;
        check("the cursor is there already", game, to_crown_tundra(game), "A A A A");
    }
    {
        Station game(scope);
        game.row = 2;
        check("the cursor is below", game, to_crown_tundra(game), "A A A Up A");
    }
    {
        Station game(scope);
        game.reads_moved_cursor = false;
        check("the cursor cannot be read", game, to_crown_tundra(game), "A A A Down A");
    }
    return result_of(wrong);
}

UnitTestResult check_train_failures(CancellableScope& scope){
    std::string wrong;
    auto check = [&](
        const std::string& name, const Station& game, const StoryResult& result,
        const std::string& code, bool names_expansion
    ){
        const bool named = result && result->detail.find("Expansion Pass") != std::string::npos;
        if (code_of(result) != code || named != names_expansion || game.boarded){
            wrong += std::format("{}: {} after {} s, {}\n", name, text_of(result), game.seconds(), game.inputs);
        }
    };
    {
        Station game(scope);
        game.talk = nullptr;
        const StoryResult result = to_crown_tundra(game);
        check("nobody there", game, result, "attendant_no_dialog", true);
        if (game.inputs != "A" || game.seconds() != 4){
            wrong += std::format("nobody there: {} s, {}\n", game.seconds(), game.inputs);
        }
    }
    {
        Station game(scope);
        game.has_list = false;
        check("an attendant without trains", game, to_crown_tundra(game), "attendant_no_dialog", true);
    }
    {
        Station game(scope);
        game.texts = 1000;
        const StoryResult result = to_crown_tundra(game);
        check("a talk without end", game, result, "station_menu_not_shown", true);
        if (game.seconds() < 20 || game.seconds() > 21){
            wrong += std::format("a talk without end: {} s\n", game.seconds());
        }
    }
    {
        Station game(scope);
        game.talk = nullptr;
        check("nobody at the other station", game, to_wild_area(game), "attendant_no_dialog", false);
    }
    {
        Station game(scope);
        game.texts = 1000;
        check("a talk without end at the other station", game, to_wild_area(game), "station_menu_not_shown", false);
    }
    {
        Station game(scope);
        game.lost_presses = 1000;
        check("the cursor does not move", game, to_crown_tundra(game), "station_menu_stuck", false);
        if (game.inputs != "A A A Down Down Down Down"){
            wrong += std::format("the cursor does not move: {}\n", game.inputs);
        }
    }
    return result_of(wrong);
}


//
//  The Max Lair
//

struct ScenePart{
    enum Kind{
        TEXT,
        //  A picture that a button closes.
        CARD,
        //  Nothing to press, for a while.
        PAUSE,
    };
    Kind kind;
    size_t boxes = 1;
    Milliseconds lasts = 0ms;
};

//  Her last text is a question. Yes starts the scene.
class Scientist : public WatchedGame{
public:
    Scientist(CancellableScope& scope)
        : WatchedGame(scope)
    {
        talk = [this]{
            if (!stands_at || std::abs(*stands_at - facing) < 1){
                m_text_at = time() + 1000ms;
            }
        };
    }

    //  The way that the player has to look.
    std::optional<double> stands_at;
    size_t texts = 2;
    bool asks = true;
    //  From the button up to the answers.
    Milliseconds question_takes = 340ms;
    size_t lost_answers = 0;
    std::vector<ScenePart> scene{
        {.kind = ScenePart::TEXT, .boxes = 3},
        {.kind = ScenePart::CARD},
        {.kind = ScenePart::TEXT, .boxes = 2},
        {.kind = ScenePart::PAUSE, .lasts = 5s},
        {.kind = ScenePart::TEXT},
    };

    size_t parts_heard = 0;
    bool said_no = false;
    //  A accepts things in the scene.
    size_t a_in_scene = 0;

    bool yes_highlighted() const{
        return m_question_at && *m_question_at <= time();
    }

protected:
    virtual bool takes_button(Button button) override{
        const bool goes_on = button == BUTTON_A || button == BUTTON_B;
        if (yes_highlighted()){
            if (button == BUTTON_B){
                said_no = true;
                m_question_at.reset();
                showing = Showing::WORLD;
            }else if (button == BUTTON_A && lost_answers > 0){
                lost_answers--;
            }else if (button == BUTTON_A){
                m_question_at.reset();
                m_in_scene = true;
                start_part();
            }
            return true;
        }
        if (m_in_scene){
            a_in_scene += button == BUTTON_A;
            const ScenePart::Kind kind = scene[parts_heard].kind;
            if (goes_on && (kind == ScenePart::CARD || (kind == ScenePart::TEXT && --boxes == 0))){
                end_part();
            }
            return true;
        }
        if (asks && goes_on && showing == Showing::TEXT && boxes == 1 && !m_question_at){
            m_question_at = time() + question_takes;
        }
        return m_question_at.has_value();
    }
    virtual void pass(Milliseconds duration) override{
        WatchedGame::pass(duration);
        if (m_text_at && *m_text_at <= time()){
            m_text_at.reset();
            start_text(texts);
        }
        if (m_in_scene && scene[parts_heard].kind == ScenePart::PAUSE && time() >= m_pause_ends){
            end_part();
        }
    }

private:
    void start_part(){
        const ScenePart& part = scene[parts_heard];
        showing = Showing::UNKNOWN;
        if (part.kind == ScenePart::TEXT){
            start_text(part.boxes);
        }
        m_pause_ends = time() + part.lasts;
    }
    void end_part(){
        parts_heard++;
        if (parts_heard < scene.size()){
            start_part();
        }else{
            m_in_scene = false;
            showing = Showing::WORLD;
        }
    }

    std::optional<Milliseconds> m_text_at;
    std::optional<Milliseconds> m_question_at;
    bool m_in_scene = false;
    Milliseconds m_pause_ends = 0ms;
};

StoryResult hear(Scientist& game){
    return hear_max_lair_explanation(game, [&]{ return game.yes_highlighted(); });
}
std::string text_of_scientist(const Scientist& game, const StoryResult& result){
    return std::format(
        "{} after {} s, {} parts, no {}, {} times A in the scene, {}",
        text_of(result), game.seconds(), game.parts_heard, game.said_no, game.a_in_scene, game.inputs
    );
}

UnitTestResult check_max_lair(CancellableScope& scope){
    std::string wrong;
    auto check = [&](const std::string& name, Scientist& game, const std::string& start){
        const StoryResult result = hear(game);
        if (result || game.parts_heard != game.scene.size() || game.said_no || game.a_in_scene != 0 ||
            game.showing != Showing::WORLD || !(game.inputs + " ").starts_with(start + " B ") ||
            //  It ends once the X menu has opened and is closed again.
            !game.inputs.ends_with(" X B")
        ){
            wrong += std::format("{}: {}\n", name, text_of_scientist(game, result));
        }
    };
    {
        Scientist game(scope);
        check("the explanation", game, "A A A A");
    }
    {
        Scientist game(scope);
        game.stands_at = 330;
        check("the player looks past her", game, "A 330/150 A A A A");
    }
    {
        Scientist game(scope);
        game.texts = 1;
        check("a short talk", game, "A A A");
    }
    {
        Scientist game(scope);
        game.question_takes = 1300ms;
        check("the answers come late", game, "A A A A");
    }
    {
        Scientist game(scope);
        game.lost_answers = 1;
        check("a lost press", game, "A A A A A");
    }
    {
        Scientist game(scope);
        game.scene = {{.kind = ScenePart::TEXT}};
        check("a short explanation", game, "A A A A");
    }
    {
        Scientist game(scope);
        game.scene.insert(game.scene.begin(), {.kind = ScenePart::PAUSE, .lasts = 8s});
        check("the explanation starts late", game, "A A A A");
    }
    return result_of(wrong);
}

UnitTestResult check_max_lair_failures(CancellableScope& scope){
    std::string wrong;
    auto check = [&](const std::string& name, Scientist& game, const std::string& code, int64_t seconds){
        const StoryResult result = hear(game);
        if (code_of(result) != code || game.said_no || game.a_in_scene != 0 ||
            game.seconds() < seconds || game.seconds() > seconds + 3
        ){
            wrong += std::format("{}: {}\n", name, text_of_scientist(game, result));
        }
    };
    {
        Scientist game(scope);
        game.talk = nullptr;
        check("nobody there", game, "expected_question_missing", 9);
        if (game.inputs != "A 330/150 A"){
            wrong += "nobody there: " + game.inputs + "\n";
        }
    }
    {
        Scientist game(scope);
        game.asks = false;
        check("no question", game, "expected_yes_missing", 9);
    }
    {
        Scientist game(scope);
        game.texts = 1000;
        check("a talk without end", game, "expected_yes_missing", 9);
    }
    {
        Scientist game(scope);
        game.lost_answers = 1000;
        check("the question stays", game, "yes_not_taken", 10);
        if (game.inputs != "A A A A A A A"){
            wrong += "the question stays: " + game.inputs + "\n";
        }
    }
    {
        Scientist game(scope);
        game.scene[0].boxes = 1000;
        check("an explanation without end", game, "scene_timeout", 87);
    }
    return result_of(wrong);
}


//
//  The camera
//

//  A camera that turns as the console's does: 60 pixels in 30 ms and 122 in 50.
class Camera : public WatchedGame{
public:
    using WatchedGame::WatchedGame;

    double clock_at = 0;
    bool stuck = false;
    //  -1: the stick turns the other way.
    double right = 1;
    //  Someone stands in front of it until then.
    Milliseconds seen_from = 0ms;

    std::optional<double> clock_x() const{
        return clock_at >= 400 && time() >= seen_from ? std::optional<double>(clock_at) : std::nullopt;
    }
    virtual void turn_camera(double stick_x, Milliseconds hold, Milliseconds release) override{
        note(std::format("{}/{}/{}", stick_x, hold.count(), release.count()));
        if (!stuck){
            clock_at -= stick_x * right * (60 + ((double)hold.count() - 30) * 3.1);
        }
        wait(hold + release);
    }
};

StoryResult aim(Camera& game){
    return aim_camera_at_station(game, [&]{ return game.clock_x(); });
}

UnitTestResult check_camera(CancellableScope& scope){
    std::string wrong;
    struct Start{
        double clock_at;
        const char* inputs;
    };
    const Start starts[] = {
        {882, ""},
        {852, ""},
        {912, ""},
        {913, "1/30/300"},
        {851, "-1/30/300"},
        {967, "1/30/300"},
        {982, "1/35/300"},
        {782, "-1/35/300"},
        {1282, "1/140/300"},
        {482, "-1/140/300"},
        //  The longest turn there is.
        {1632, "1/250/300"},
    };
    for (const Start& start : starts){
        Camera game(scope);
        game.clock_at = start.clock_at;
        const StoryResult result = aim(game);
        if (result || game.inputs != start.inputs){
            wrong += std::format("{}: {}, at {}, {}\n", start.clock_at, text_of(result), game.clock_at, game.inputs);
        }
    }
    //  From everywhere that it can be seen, in a few turns.
    for (int left = 400; left <= 1444; left++){
        Camera game(scope);
        game.clock_at = left;
        const StoryResult result = aim(game);
        const auto turns = std::count(game.inputs.begin(), game.inputs.end(), ' ') + 1;
        if (result || std::abs(game.clock_at - 882) > 30 || turns > 3){
            wrong += std::format("{}: {}, at {}, {}\n", left, text_of(result), game.clock_at, game.inputs);
        }
    }
    {
        Camera game(scope);
        game.clock_at = 882;
        game.seen_from = 400ms;
        const StoryResult result = aim(game);
        if (result || !game.inputs.empty()){
            wrong += std::format("someone walks by: {}, {}\n", text_of(result), game.inputs);
        }
    }
    return result_of(wrong);
}

UnitTestResult check_camera_failures(CancellableScope& scope){
    std::string wrong;
    auto check = [&](const std::string& name, Camera& game, const std::string& code, const std::string& inputs){
        const StoryResult result = aim(game);
        if (code_of(result) != code || game.inputs != inputs){
            wrong += std::format("{}: {}, {}\n", name, text_of(result), game.inputs);
        }
    };
    {
        Camera game(scope);
        check("no clock", game, "landmark_not_seen", "");
    }
    {
        //  The first turn hides it.
        Camera game(scope);
        game.clock_at = 420;
        game.right = -1;
        check("turned the wrong way", game, "landmark_not_seen", "-1/161/300");
    }
    {
        Camera game(scope);
        game.clock_at = 1082;
        game.stuck = true;
        check(
            "a camera that does not turn", game, "camera_not_aimed",
            "1/70/300 1/70/300 1/70/300 1/70/300 1/70/300 1/70/300 1/70/300 1/70/300 1/70/300 1/70/300"
        );
    }
    return result_of(wrong);
}


//
//  The Gym Challenge
//

//  A talk, and then a keypad on which A types a 1.
class Keypad : public WatchedGame{
public:
    using WatchedGame::WatchedGame;

    size_t texts = 3;
    std::string number;
    std::string confirmed;

    bool can_be_confirmed() const{
        return texts == 0 && !number.empty() && confirmed.empty();
    }

protected:
    virtual bool takes_button(Button button) override{
        if (button == BUTTON_A && texts > 0){
            texts--;
        }else if (button == BUTTON_A){
            number += "1";
        }else if (button == BUTTON_PLUS){
            confirmed = number;
        }
        return true;
    }
};

UnitTestResult check_uniform_number(CancellableScope& scope){
    std::string wrong;
    {
        Keypad game(scope);
        const StoryResult result = enter_uniform_number(game, [&]{ return game.can_be_confirmed(); });
        if (result || game.confirmed != "1" || game.inputs != "A A A A +"){
            wrong += std::format("a number: {}, \"{}\", {}\n", text_of(result), game.confirmed, game.inputs);
        }
    }
    {
        Keypad game(scope);
        game.texts = 1000;
        const StoryResult result = enter_uniform_number(game, [&]{ return game.can_be_confirmed(); });
        if (code_of(result) != "keypad_not_seen" || game.seconds() != 120 || game.inputs.find('+') != std::string::npos){
            wrong += std::format("no keypad: {} after {} s, {}\n", text_of(result), game.seconds(), game.inputs);
        }
    }
    return result_of(wrong);
}


//
//  The Flying Taxi
//

struct Town{
    const char* name;
    double x;
    double y;
};
const Town TOWNS[] = {
    {"turffield",                       435,    540},
    {"motostoke",                       936,    846},
    {"motostoke_west_pokemon_center",   680,    846},
    {"hulbury",                         1359,   540},
};

//  The Town Map behind the sixth tile of the X menu.
class TaxiGame : public WatchedGame{
public:
    TaxiGame(CancellableScope& scope, double player_x, double player_y)
        : WatchedGame(scope)
        , m_player_x(player_x)
        , m_player_y(player_y)
    {}

    //  Whether the taxi arrives.
    bool arrives = true;
    std::string landed;

protected:
    virtual bool takes_stick(double degrees, Milliseconds duration) override{
        if (!map_shows()){
            return false;
        }
        const double radians = degrees * std::numbers::pi / 180;
        m_cursor_x += std::sin(radians) * (double)duration.count() * 1.6;
        m_cursor_y -= std::cos(radians) * (double)duration.count() * 1.6;
        return true;
    }
    virtual bool takes_button(Button button) override{
        if (showing == Showing::X_MENU && button == BUTTON_A && tile == 5){
            showing = Showing::PAGE;
            m_map_at = time() + 2000ms;
            m_asked = nullptr;
            //  Where it was left, for all that the steps know.
            m_cursor_x = 100;
            m_cursor_y = 100;
            return true;
        }
        if (!m_map_at){
            return false;
        }
        if (!map_shows()){
            return true;
        }
        if (button == BUTTON_X){
            m_cursor_x = m_player_x;
            m_cursor_y = m_player_y;
        }else if (button == BUTTON_B){
            m_map_at.reset();
            showing = Showing::X_MENU;
        }else if (button == BUTTON_A && m_asked){
            m_map_at.reset();
            showing = Showing::UNKNOWN;
            if (arrives){
                landed = m_asked->name;
                start({.x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .what = Showing::FADE});
            }
        }else if (button == BUTTON_A){
            for (const Town& town : TOWNS){
                if (std::hypot(town.x - m_cursor_x, town.y - m_cursor_y) < 10){
                    m_asked = &town;
                }
            }
        }
        return true;
    }

private:
    bool map_shows() const{
        return m_map_at && *m_map_at <= time();
    }

    const double m_player_x;
    const double m_player_y;
    double m_cursor_x = 0;
    double m_cursor_y = 0;
    std::optional<Milliseconds> m_map_at;
    //  The town that it asks about.
    const Town* m_asked = nullptr;
};

UnitTestResult check_taxi(CancellableScope& scope){
    std::string wrong;
    struct Flight{
        StoryTaxiStop from;
        double x;
        double y;
        StoryTaxiStop to;
        const char* landed;
        const char* nudge;
    };
    using enum StoryTaxiStop;
    const Flight flights[] = {
        {MOTOSTOKE,             936,    846,    MOTOSTOKE_WEST_CENTER,  "motostoke_west_pokemon_center",    " 270/160"},
        {MOTOSTOKE_OUTSKIRTS,   1236,   846,    MOTOSTOKE,              "motostoke",                        " 270/188"},
        {MOTOSTOKE_WEST_CENTER, 680,    846,    MOTOSTOKE,              "motostoke",                        " 90/160"},
        {HULBURY,               1359,   540,    HULBURY,                "hulbury",                          ""},
        {HULBURY,               1359,   540,    TURFFIELD,              "turffield",                        " 270/578"},
        {TURFFIELD,             435,    540,    MOTOSTOKE,              "motostoke",                        " 121/367"},
        {MOTOSTOKE,             936,    846,    HULBURY,                "hulbury",                          " 54/326"},
        {HULBURY,               1359,   540,    MOTOSTOKE_WEST_CENTER,  "motostoke_west_pokemon_center",    " 246/465"},
    };
    for (const Flight& flight : flights){
        TaxiGame game(scope, flight.x, flight.y);
        const StoryResult result = fly_story_taxi(game, flight.from, flight.to);
        const std::string start = std::format("X Down A X{} A A ", flight.nudge);
        if (result || game.landed != flight.landed || !game.inputs.starts_with(start) || game.showing != Showing::WORLD){
            wrong += std::format(
                "{}{}: {}, landed at \"{}\", {}\n",
                flight.landed, flight.nudge, text_of(result), game.landed, game.inputs
            );
        }
    }
    {
        TaxiGame game(scope, 936, 846);
        game.showing = Showing::X_MENU;
        const StoryResult result = fly_story_taxi(game, MOTOSTOKE, MOTOSTOKE_WEST_CENTER);
        if (result || game.landed != "motostoke_west_pokemon_center" || !game.inputs.starts_with("Down A X 270/160 A A ")){
            wrong += std::format("the menu is open already: {}, {}\n", text_of(result), game.inputs);
        }
    }
    //  From where the options and the boxes leave the cursor of the menu, and
    //  from the map itself.
    for (const auto& [tile, moves] : {
        std::pair<size_t, const char*>{9, "Left Left Left Left "}, {1, "Down Left "}, {5, ""},
    }){
        TaxiGame game(scope, 936, 846);
        game.tile = tile;
        const StoryResult result = fly_story_taxi(game, MOTOSTOKE, MOTOSTOKE_WEST_CENTER);
        if (result || !game.inputs.starts_with(std::format("X {}A X 270/160 A A ", moves))){
            wrong += std::format("from tile {}: {}, {}\n", tile, text_of(result), game.inputs);
        }
    }
    {
        TaxiGame game(scope, 936, 846);
        game.showing = Showing::UNKNOWN;
        const StoryResult result = fly_story_taxi(game, MOTOSTOKE, HULBURY);
        if (code_of(result) != "menu_not_open" || game.inputs != "X X X"){
            wrong += std::format("no menu: {}, {}\n", text_of(result), game.inputs);
        }
    }
    {
        TaxiGame game(scope, 936, 846);
        game.arrives = false;
        const StoryResult result = fly_story_taxi(game, MOTOSTOKE, HULBURY);
        if (code_of(result) != "mash_timeout" || game.seconds() < 60 || game.seconds() > 80){
            wrong += std::format("a taxi that does not arrive: {} after {} s\n", text_of(result), game.seconds());
        }
    }
    return result_of(wrong);
}

UnitTestResult check_taxi_names(CancellableScope&){
    using enum StoryTaxiStop;
    const std::pair<const char*, std::optional<StoryTaxiStop>> names[] = {
        {"turffield",                       TURFFIELD},
        {"motostoke",                       MOTOSTOKE},
        {"motostoke_west_pokemon_center",   MOTOSTOKE_WEST_CENTER},
        {"hulbury",                         HULBURY},
        {"motostoke_outskirts",             MOTOSTOKE_OUTSKIRTS},
        {"nowhere",                         std::nullopt},
        {"Hulbury",                         std::nullopt},
        {"",                                std::nullopt},
    };
    std::string wrong;
    for (const auto& [name, stop] : names){
        if (story_taxi_stop(name) != stop){
            wrong += std::format("\"{}\"\n", name);
        }
    }
    return result_of(wrong);
}


//
//  Drawn pictures
//

struct Drawn{
    Box box;
    uint32_t color;
};
constexpr uint32_t SCENE = 0xff5a6b78;
constexpr uint32_t WHITE = 0xfffdfdfd;
constexpr uint32_t DARK = 0xff141414;

ImageRGB32 draw(uint32_t background, const std::vector<Drawn>& shapes, size_t height = 1080){
    ImageRGB32 ret(height * 16 / 9, height);
    ret.fill(background);
    const double scale = (double)height / 1080;
    auto edge = [&](int place){
        return (size_t)std::lround(place * scale);
    };
    for (const Drawn& shape : shapes){
        for (size_t y = edge(shape.box.y); y < edge(shape.box.y + shape.box.h); y++){
            for (size_t x = edge(shape.box.x); x < edge(shape.box.x + shape.box.w); x++){
                ret.pixel(x, y) = shape.color;
            }
        }
    }
    return ret;
}

struct DrawnAnswers{
    const char* name;
    int rows;
    std::vector<int> highlighted;
    std::optional<size_t> station;
    bool yes;
    int left = 1298;
    uint32_t pill = DARK;
    bool letters = true;
    bool dialog = true;
};

std::vector<Drawn> answers_shapes(const DrawnAnswers& answers){
    std::vector<Drawn> ret;
    if (answers.dialog){
        ret.push_back({{340, 880, 1240, 180}, WHITE});
    }
    const int top = 844 - 50 - 60 * answers.rows;
    ret.push_back({{answers.left, top, 1590 - answers.left, 844 - top}, WHITE});
    for (int row = 0; row < answers.rows; row++){
        const int middle = 790 - 60 * (answers.rows - 1 - row);
        const auto& pills = answers.highlighted;
        const bool pill = std::find(pills.begin(), pills.end(), row) != pills.end();
        if (pill){
            ret.push_back({{answers.left + 15, middle - 27, 1565 - 15 - answers.left, 52}, answers.pill});
        }
        for (int letter = 0; answers.letters && letter < 4; letter++){
            ret.push_back({{answers.left + 40 + 20 * letter, middle - 12, 6, 24}, pill ? WHITE : DARK});
        }
    }
    return ret;
}

UnitTestResult check_drawn_answers(CancellableScope&){
    const std::vector<DrawnAnswers> pictures{
        {"three answers, the first",    3, {0}, 0, false},
        {"three answers, the second",   3, {1}, 1, false},
        {"three answers, the third",    3, {2}, 2, false},
        {"three long answers",          3, {0}, 0, false, 1137},
        {"three very long answers",     3, {0}, 0, false, 860},
        {"three without a highlight",   3, {}, std::nullopt, false},
        {"three with two highlights",   3, {0, 1}, std::nullopt, false},
        {"yes",                         2, {0}, std::nullopt, true},
        {"a long yes",                  2, {0}, std::nullopt, true, 1130},
        {"yes, the pill at its darkest",    2, {0}, std::nullopt, true, 1298, 0xff0b0b0b},
        {"yes, the pill at its brightest",  2, {0}, std::nullopt, true, 1298, 0xff565656},
        {"no",                          2, {1}, std::nullopt, false},
        {"neither yes nor no",          2, {}, std::nullopt, false},
        {"a card without letters",      2, {0}, std::nullopt, false, 1298, DARK, false},
        {"yes without a text",          2, {0}, std::nullopt, false, 1298, DARK, true, false},
        {"one answer",                  1, {0}, std::nullopt, false},
        {"four answers, the first",     4, {0}, std::nullopt, false},
        {"four answers, the second",    4, {1}, std::nullopt, false},
        {"four answers, the third",     4, {2}, std::nullopt, false},
        {"four answers, the fourth",    4, {3}, std::nullopt, false},
    };
    std::string wrong;
    for (const DrawnAnswers& picture : pictures){
        for (const size_t height : {(size_t)720, (size_t)1080, (size_t)2160}){
            const ImageRGB32 frame = draw(SCENE, answers_shapes(picture), height);
            const std::optional<size_t> station = read_station_menu(frame);
            const bool yes = story_yes_highlighted(frame);
            if (station != picture.station || yes != picture.yes){
                wrong += std::format(
                    "{}, {}: list {}, yes {}\n",
                    picture.name, height, station ? std::to_string(*station) : "none", yes
                );
            }
        }
    }
    if (read_station_menu(ImageRGB32()) || story_yes_highlighted(ImageRGB32())){
        wrong += "no frame\n";
    }
    return result_of(wrong);
}


struct DrawnClock{
    double x;
    double y;
    double size = 1;
    uint32_t wall = 0xff766fa8;
    uint32_t ring = 0xffe778b2;
    uint32_t face = 0xfffad2f7;
};

//  A face with two hands in a ring, on a piece of wall.
ImageRGB32 draw_clock(const DrawnClock& drawn, size_t height = 1080){
    ImageRGB32 ret = draw(0xffc8d2dc, {}, height);
    const double scale = (double)ret.height() / 1080;
    for (size_t y = 0; y < ret.height(); y++){
        for (size_t x = 0; x < ret.width(); x++){
            const double dx = (((double)x + 0.5) / scale - drawn.x) / drawn.size;
            const double dy = (((double)y + 0.5) / scale - drawn.y) / drawn.size;
            const double radius = std::hypot(dx, dy);
            const bool hand = (std::abs(dx) < 1 && dy < 0) || (std::abs(dy) < 1 && dx > 0);
            if (radius < 11 && !hand){
                ret.pixel(x, y) = drawn.face;
            }else if (radius < 18){
                ret.pixel(x, y) = drawn.ring;
            }else if (std::max(std::abs(dx), std::abs(dy)) < 32){
                ret.pixel(x, y) = drawn.wall;
            }
        }
    }
    return ret;
}

UnitTestResult check_drawn_clock(CancellableScope&){
    std::string wrong;
    auto check = [&](const std::string& name, const ImageRGB32& frame, std::optional<double> left){
        const std::optional<double> found = find_station_clock(frame);
        if (found.has_value() != left.has_value() || (found && std::abs(*found - *left) > 5)){
            wrong += std::format("{}: {}\n", name, found ? std::format("{:.0f}", *found) : "none");
        }
    };
    const std::pair<double, double> places[] = {{910, 200}, {433, 75}, {1465, 365}, {1071.4, 133.7}};
    for (const auto& [x, y] : places){
        for (const double size : {0.8, 0.9, 1.0, 1.1, 1.25}){
            for (const size_t height : {(size_t)720, (size_t)1080}){
                check(
                    std::format("at {} {}, size {}, height {}", x, y, size, height),
                    draw_clock({.x = x, .y = y, .size = size}, height), x - 28
                );
            }
        }
    }
    check("darker", draw_clock({.x = 700, .y = 200, .wall = 0xff5a547f, .ring = 0xffaf5b87, .face = 0xffbea0bc}), 672);
    check("brighter", draw_clock({.x = 700, .y = 200, .wall = 0xff8d85ca, .ring = 0xffff90d5, .face = 0xfffffbff}), 672);

    check("no clock", draw(0xffc8d2dc, {}), std::nullopt);
    check("no frame", ImageRGB32(), std::nullopt);
    check("a pink disc", draw_clock({.x = 700, .y = 200, .face = 0xffe778b2}), std::nullopt);
    check("a dark face", draw_clock({.x = 700, .y = 200, .face = 0xff766fa8}), std::nullopt);
    check("a ring of another color", draw_clock({.x = 700, .y = 200, .ring = 0xff78b2e7}), std::nullopt);
    check("on grass", draw_clock({.x = 700, .y = 200, .wall = 0xff5aa03c}), std::nullopt);
    check("on snow", draw_clock({.x = 700, .y = 200, .wall = 0xfff0f0f4}), std::nullopt);
    check("a small one", draw_clock({.x = 700, .y = 200, .size = 0.5}), std::nullopt);
    check("a large one", draw_clock({.x = 700, .y = 200, .size = 2}), std::nullopt);
    check("too far left", draw_clock({.x = 400, .y = 200}), std::nullopt);
    check("too low", draw_clock({.x = 700, .y = 420}), std::nullopt);
    return result_of(wrong);
}


UnitTestResult check_drawn_keypad(CancellableScope&){
    constexpr uint32_t TEAL = 0xff00ffc8;
    constexpr uint32_t BLUE = 0xff285afa;
    struct DrawnKeypad{
        const char* name;
        uint32_t background;
        uint32_t keys;
        uint32_t ok;
        bool confirms;
    };
    const DrawnKeypad pictures[] = {
        {"dark, with a number",         0xff2d2d2d, 0xff505050, TEAL,       true},
        {"dark, without a number",      0xff2d2d2d, 0xff505050, 0xff505050, false},
        {"dark, with a blue key",       0xff2d2d2d, 0xff505050, BLUE,       false},
        {"light, with a number",        0xffebebeb, 0xffd7d7d7, BLUE,       true},
        {"light, with a teal key",      0xffebebeb, 0xffd7d7d7, TEAL,       true},
        {"light, without a number",     0xffebebeb, 0xffd7d7d7, 0xffc8c8c8, false},
        //  The darkest and the brightest of the capture cards that were measured.
        {"dark, on a dark card",        0xff182116, 0xff333a31, 0xff00e8c1, true},
        {"light, on a dark card",       0xffd5d4d3, 0xffc2c2c1, 0xff2843e3, true},
        {"light, on a bright card",     0xffffffff, 0xfff8f9f6, 0xff1255ff, true},
        {"white",                       0xffffffff, 0xffffffff, 0xffffffff, false},
        {"not a keypad",                0xff5aa03c, 0xff3c8020, TEAL,       false},
        {"a fade",                      0xff000000, 0xff000000, TEAL,       false},
    };
    std::string wrong;
    for (const DrawnKeypad& picture : pictures){
        std::vector<Drawn> shapes;
        for (int key = 0; key < 12; key++){
            shapes.push_back({{530 + 285 * (key % 3), 570 + 105 * (key / 3), 270, 95}, picture.keys});
        }
        shapes.push_back({{1385, 780, 270, 200}, picture.ok});
        for (const size_t height : {(size_t)720, (size_t)1080}){
            if (uniform_number_can_be_confirmed(draw(picture.background, shapes, height)) != picture.confirms){
                wrong += std::format("{}, {}\n", picture.name, height);
            }
        }
    }
    if (uniform_number_can_be_confirmed(ImageRGB32())){
        wrong += "no frame\n";
    }
    return result_of(wrong);
}


//
//  Pictures of a Switch
//

//  Everything that dayfine's frames show, and only what they show.
UnitTestResult check_frames(CancellableScope&){
    std::string wrong;
    size_t frames = 0;
    size_t lists = 0;
    for (const char* name : {"menus", "cup_lane", "wooloo", "pens", "area_banner", "y_comm", "board"}){
        const std::optional<std::string> folder = frames_folder(name);
        if (!folder){
            continue;
        }
        for (const std::string& file : files_in(*folder)){
            const std::string scene = file.substr(0, file.rfind('.'));
            const ImageRGB32 frame = load_test_image(*folder + file);
            if (!frame){
                wrong += std::format("{}/{} cannot be read\n", name, scene);
                continue;
            }
            frames++;
            const bool list = scene == "station-crown-tundra" || scene == "station-crown-tundra-gate";
            lists += list;
            const std::optional<size_t> station = read_station_menu(frame);
            if (station != (list ? std::optional<size_t>(0) : std::nullopt)){
                wrong += std::format("{}/{}: list {}\n", name, scene, station ? std::to_string(*station) : "none");
            }
            if (story_yes_highlighted(frame)){
                wrong += std::format("{}/{}: yes\n", name, scene);
            }
            if (const std::optional<double> clock_x = find_station_clock(frame)){
                wrong += std::format("{}/{}: clock at {:.0f}\n", name, scene, *clock_x);
            }
            if (uniform_number_can_be_confirmed(frame)){
                wrong += std::format("{}/{}: a number\n", name, scene);
            }
        }
    }
    if (frames == 0){
        return UnitTestResult(UnitTestResult::SKIPPED, "dayfine's frames are not in CommandLineTests");
    }
    if (frames_folder("menus") && lists != 2){
        wrong += "the frames of the two stations are not there\n";
    }
    return result_of(wrong);
}

//  Yes and other first answers in Japanese and German: "Will you take the egg?",
//  and what to do with a full party.
UnitTestResult check_other_languages(CancellableScope&){
    struct Picture{
        const char* file;
        std::optional<size_t> station;
        bool yes;
    };
    const Picture pictures[] = {
        {"RetrieveEggArrowFinder/JPN_True.png",                     std::nullopt, true},
        {"RetrieveEggArrowFinder/JPN_False.png",                    0, false},
        {"RetrieveEggArrowFinder/German_False.png",                 0, false},
        {"RetrieveEggArrowFinder/macOS_bright/Take_Egg_True.png",   std::nullopt, true},
        {"RetrieveEggArrowFinder/macOS_bright/Take_Back_False.png", 0, false},
        {"RetrieveEggArrowFinder/macOS_bright/No_Dialog_False.png", std::nullopt, false},
    };
    std::string wrong;
    size_t seen = 0;
    for (const Picture& picture : pictures){
        const std::string file = std::string("PokemonSwSh/") + picture.file;
        if (!std::filesystem::exists(UNIT_TEST_RESOURCE_PATH() + file)){
            continue;
        }
        seen++;
        const ImageRGB32 frame = load_test_image(file);
        const std::optional<size_t> station = read_station_menu(frame);
        const bool yes = story_yes_highlighted(frame);
        if (station != picture.station || yes != picture.yes){
            wrong += std::format("{}: list {}, yes {}\n", picture.file, station ? std::to_string(*station) : "none", yes);
        }
    }
    if (seen == 0){
        return UnitTestResult(UnitTestResult::SKIPPED, "the pictures of an egg are not in CommandLineTests");
    }
    return result_of(wrong);
}


}   //  namespace


void add_tests_AutoStoryTravel(UnitTestDatabase& database){
    database.add<Test>("travel: a train", check_train);
    database.add<Test>("travel: train failures", check_train_failures);
    database.add<Test>("travel: the Max Lair", check_max_lair);
    database.add<Test>("travel: Max Lair failures", check_max_lair_failures);
    database.add<Test>("travel: the camera", check_camera);
    database.add<Test>("travel: camera failures", check_camera_failures);
    database.add<Test>("travel: the uniform's number", check_uniform_number);
    database.add<Test>("travel: a taxi", check_taxi);
    database.add<Test>("travel: names of taxi stops", check_taxi_names);
    database.add<Test>("travel: drawn answers", check_drawn_answers);
    database.add<Test>("travel: a drawn clock", check_drawn_clock);
    database.add<Test>("travel: a drawn keypad", check_drawn_keypad);
    database.add<Test>("travel: frames of a Switch", check_frames);
    database.add<Test>("travel: answers in other languages", check_other_languages);
}



}
}
}
