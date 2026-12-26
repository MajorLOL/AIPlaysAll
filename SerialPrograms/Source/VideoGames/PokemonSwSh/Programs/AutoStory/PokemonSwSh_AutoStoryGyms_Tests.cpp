/*  PokemonSwSh AutoStory: tests: Gyms
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <format>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "PokemonSwSh_AutoStoryGyms.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using namespace StoryTests;


namespace{


//  Things happen a while after what made them happen.
class LaterGame : public MadeUpGame{
public:
    using MadeUpGame::MadeUpGame;

    //  B does not close the X menu.
    bool menu_stays = false;
    size_t a_presses = 0;
    size_t x_presses = 0;

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        a_presses += button == BUTTON_A;
        x_presses += button == BUTTON_X;
        if (menu_stays && showing == Showing::X_MENU && button == BUTTON_B){
            wait(hold + release);
            return;
        }
        MadeUpGame::press(button, hold, release);
    }

protected:
    void later(Milliseconds delay, std::function<void()> what){
        m_events.emplace_back(time() + delay, std::move(what));
    }
    virtual void pass(Milliseconds duration) override{
        MadeUpGame::pass(duration);
        for (size_t c = 0; c < m_events.size();){
            if (m_events[c].first > time()){
                c++;
                continue;
            }
            const std::function<void()> what = std::move(m_events[c].second);
            m_events.erase(m_events.begin() + (std::ptrdiff_t)c);
            what();
        }
    }

private:
    std::vector<std::pair<Milliseconds, std::function<void()>>> m_events;
};


//
//  Hulbury
//

//  A switch in the edge to the north of the player.
class SwitchGame : public LaterGame{
public:
    SwitchGame(CancellableScope& scope)
        : LaterGame(scope)
    {
        walls = {{-90000, 200, 90000, 90000}};
        talk = [this]{ on_a(); };
    }

    //  Where its plate is, to the east of where the player starts.
    double plate = 0;
    Milliseconds camera_away = 4000ms;
    Milliseconds menu_delay = 0ms;

    size_t pressed = 0;
    //  Steps to the side that the edge or the pillar held back.
    size_t blocked = 0;
    bool x_too_soon = false;

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        if (button == BUTTON_X && showing == Showing::WORLD){
            x_too_soon |= m_camera_starts;
            if (menu_delay > 0ms){
                x_presses++;
                showing = Showing::UNKNOWN;
                later(menu_delay, [this]{ showing = Showing::X_MENU; });
                wait(hold + release);
                return;
            }
        }
        LaterGame::press(button, hold, release);
    }
    virtual void stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace) override{
        const bool to_the_side = std::abs(std::fmod(degrees, 180) - 90) < 45;
        if (to_the_side && at_edge()){
            blocked++;
        }else{
            //  Also the shortest steps walk.
            hold_stick(degrees, duration, [](const StoryWalkFrame&){ return false; });
        }
        wait(release);
    }

private:
    bool at_edge() const{
        return y > 140;
    }
    void on_a(){
        if (!at_edge() || std::abs(x - plate) > 20 || std::abs(facing) > 1){
            return;
        }
        pressed++;
        m_camera_starts = true;
        later(1000ms, [this]{
            m_camera_starts = false;
            showing = Showing::UNKNOWN;
        });
        later(1000ms + camera_away, [this]{ showing = Showing::WORLD; });
    }

    bool m_camera_starts = false;
};

struct SwitchCase{
    StorySwitch target;
    double plate;
    //  0: none of them presses it.
    size_t tries;
};

UnitTestResult check_switch(CancellableScope& scope){
    //  05.08 and 05.10 of the story.
    const StorySwitch short_steps{.heading = 90, .step = 60ms, .tries = 5};
    const StorySwitch to_the_west{.heading = 270, .step = 100ms, .tries = 5};
    const StorySwitch one_retry{.heading = 90, .step = 275ms, .tries = 2};
    for (const SwitchCase& test : {
        SwitchCase{short_steps, 0, 1},
        SwitchCase{short_steps, 60, 2},
        SwitchCase{short_steps, -60, 3},
        SwitchCase{short_steps, 120, 4},
        SwitchCase{short_steps, -120, 5},
        SwitchCase{short_steps, 180, 0},
        SwitchCase{short_steps, -180, 0},
        SwitchCase{to_the_west, -100, 2},
        SwitchCase{to_the_west, 100, 3},
        SwitchCase{one_retry, 275, 2},
        SwitchCase{one_retry, -275, 0},
        SwitchCase{StorySwitch{}, 0, 1},
        SwitchCase{StorySwitch{}, 60, 0},
    }){
        for (const Milliseconds camera_away : {1500ms, 4000ms, 9000ms}){
            SwitchGame game(scope);
            game.plate = test.plate;
            game.camera_away = camera_away;
            const StoryResult result = press_story_switch(game, test.target);
            const size_t tries = test.tries == 0 ? test.target.tries : test.tries;
            if (code_of(result) != (test.tries == 0 ? "switch_not_pressed" : "done") ||
                game.a_presses != tries || game.pressed != (test.tries == 0 ? 0u : 1u) || game.lines.size() != tries - 1 ||
                game.blocked != 0 || game.x_too_soon || game.showing != Showing::WORLD
            ){
                return std::format(
                    "plate at {}: {}, pressed {} times in {} tries, {} steps blocked",
                    test.plate, text_of(result), game.pressed, game.a_presses, game.blocked
                );
            }
        }
    }
    return true;
}

UnitTestResult check_switch_failures(CancellableScope& scope){
    {
        //  The menu that a miss opens takes its time: still a miss.
        SwitchGame game(scope);
        game.plate = 1000;
        game.menu_delay = 800ms;
        const StoryResult result = press_story_switch(game, StorySwitch{.heading = 90, .step = 60ms, .tries = 3});
        if (code_of(result) != "switch_not_pressed" || game.a_presses != 3 || game.showing != Showing::WORLD){
            return std::format("a slow menu: {} after {} tries", text_of(result), game.a_presses);
        }
    }
    {
        SwitchGame game(scope);
        game.plate = 1000;
        game.menu_stays = true;
        const StoryResult result = press_story_switch(game, StorySwitch{.heading = 90, .step = 60ms, .tries = 3});
        if (code_of(result) != "menu_not_closed" || game.a_presses != 1){
            return std::format("the menu stays: {} after {} tries", text_of(result), game.a_presses);
        }
    }
    {
        SwitchGame game(scope);
        game.camera_away = 1h;
        const StoryResult result = press_story_switch(game, StorySwitch{});
        if (code_of(result) != "mash_timeout"){
            return "the camera stays away: " + text_of(result);
        }
    }
    return true;
}


class DoorGame : public LaterGame{
public:
    DoorGame(CancellableScope& scope, Milliseconds opens, size_t text_boxes)
        : LaterGame(scope)
    {
        talk = [=, this]{
            if (!m_opening){
                m_opening = true;
                later(opens, [=, this]{ start_text(text_boxes); });
            }
        };
    }

private:
    bool m_opening = false;
};

UnitTestResult check_door(CancellableScope& scope){
    DoorGame slow(scope, 8s, 6);
    if (const StoryResult result = open_story_door(slow); result || slow.boxes != 0 || slow.showing != Showing::WORLD){
        return "a slow door: " + text_of(result);
    }
    MadeUpGame nowhere(scope);
    if (const StoryResult result = open_story_door(nowhere); code_of(result) != "talk_no_text"){
        return "no door: " + text_of(result);
    }
    DoorGame endless(scope, 1s, 100000);
    const WallClock start = endless.now();
    const StoryResult result = open_story_door(endless);
    const auto took = std::chrono::duration_cast<std::chrono::seconds>(endless.now() - start).count();
    if (code_of(result) != "mash_timeout" || took < 300 || took > 310){
        return std::format("a scene without end: {} after {} s", text_of(result), took);
    }
    return true;
}


//
//  Stow-on-Side
//

//  The player sits in a cup, which only rolls while the stick goes around
//  without a stop.
class CupGame : public LaterGame{
public:
    CupGame(CancellableScope& scope)
        : LaterGame(scope)
    {
        showing = Showing::UNKNOWN;
    }

    struct Position{
        double degrees;
        Milliseconds duration;
        Milliseconds release;
    };
    std::vector<Position> positions;
    //  "R" or "L" and the full turns, for each time that the stick went around.
    std::string spins() const{
        std::string ret;
        for (const Turning& turning : m_turnings){
            ret += std::format("{}{}{}", ret.empty() ? "" : " ", turning.clockwise ? "R" : "L", turning.positions / 12);
            if (turning.positions % 12 != 0){
                ret += " and a part";
            }
        }
        return ret;
    }
    //  Since the last time.
    Milliseconds waited() const{
        return time() - m_stick_end;
    }

    //  The cup is let go when X was pressed so many times. 0: never.
    size_t free_after = 0;

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        if (showing == Showing::UNKNOWN && button == BUTTON_X && free_after != 0 && x_presses + 1 >= free_after){
            showing = Showing::WORLD;
        }
        LaterGame::press(button, hold, release);
    }
    virtual void stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace) override{
        const bool goes_on = !positions.empty() && time() == m_stick_end;
        if (!goes_on){
            m_turnings.emplace_back(Turning{});
        }else{
            const double turned = std::fmod(degrees - positions.back().degrees + 720, 360);
            const bool clockwise = std::abs(turned - 30) < 0.1;
            Turning& turning = m_turnings.back();
            if (turning.positions == 1){
                turning.clockwise = clockwise;
            }
            if (turning.clockwise != clockwise || (!clockwise && std::abs(turned - 330) > 0.1)){
                //  A jump, or back again.
                m_turnings.emplace_back(Turning{});
            }
        }
        positions.emplace_back(Position{degrees, duration, release});
        Turning& turning = m_turnings.back();
        turning.positions++;
        wait(duration + release);
        m_stick_end = release > 0ms ? Milliseconds(-1) : time();
        if (turning.positions % 12 == 0){
            on_full_turn(turning.clockwise, turning.positions / 12);
        }
    }

protected:
    //  Which way, and how many of them without a stop.
    virtual void on_full_turn(bool, size_t){}

private:
    struct Turning{
        bool clockwise = true;
        size_t positions = 0;
    };
    std::vector<Turning> m_turnings;
    Milliseconds m_stick_end = 0ms;
};

UnitTestResult check_spin(CancellableScope& scope){
    const std::vector<double> clockwise{0, 30, 60, 90, 120, 150, 180, 210, 240, 270, 300, 330};
    const std::vector<double> the_other_way{0, 330, 300, 270, 240, 210, 180, 150, 120, 90, 60, 30};
    for (const bool to_the_right : {true, false}){
        CupGame game(scope);
        const StoryResult result = spin_story_cup(game, StorySpin{.clockwise = to_the_right, .rounds = 2}, 2500ms);
        if (result || game.spins() != (to_the_right ? "R2" : "L2") || game.waited() != 2500ms || game.x_presses != 0){
            return std::format("{}, {}, {} ms after it", text_of(result), game.spins(), game.waited().count());
        }
        const std::vector<double>& expected = to_the_right ? clockwise : the_other_way;
        for (size_t c = 0; c < game.positions.size(); c++){
            const CupGame::Position& position = game.positions[c];
            if (position.degrees != expected[c % 12] || position.duration != 60ms || position.release != 0ms){
                return std::format("position {}: {} degrees, {} ms", c, position.degrees, position.duration.count());
            }
        }
    }
    CupGame game(scope);
    const StoryResult nothing = spin_story_cup(game, StorySpin{.rounds = 0}, 0ms);
    return code_of(nothing) == "bad_args" && nothing->repeats && game.positions.empty();
}

UnitTestResult check_ride(CancellableScope& scope){
    const StoryCupRide ride{.pattern = {{true, 6}, {false, 6}}, .settle = 2500ms};
    StoryCupRide with_lane = ride;
    with_lane.right_lane = StorySpin{.clockwise = false, .rounds = 2};
    StoryCupRide short_ride = ride;
    //  A spin and the look after it take 7.85 seconds.
    short_ride.timeout = 20s;
    StoryCupRide empty = ride;
    empty.pattern.clear();

    struct Case{
        const char* name;
        StoryCupRide ride;
        std::vector<bool> lanes;
        size_t free_after;
        bool menu_stays;
        const char* result;
        const char* spins;
    };
    for (const Case& test : {
        Case{"out after the first", ride, {}, 1, false, "done", "R6"},
        Case{"out after three", ride, {}, 3, false, "done", "R6 L6 R6"},
        //  The pattern goes on where it was.
        Case{"through the right lane", with_lane, {false, true, true, false}, 4, false, "done", "R6 L2 L2 L6"},
        Case{"once in the right lane", with_lane, {false, true, false}, 3, false, "done", "R6 L2 L6"},
        Case{"nothing to do in the right lane", ride, {true, true}, 2, false, "done", "R6 L6"},
        Case{"never out", short_ride, {}, 0, false, "cup_ride_timeout", "R6 L6 R6"},
        Case{"the menu stays", ride, {}, 1, true, "menu_not_closed", "R6"},
        Case{"no pattern", empty, {}, 1, false, "bad_args", ""},
    }){
        CupGame game(scope);
        game.free_after = test.free_after;
        game.menu_stays = test.menu_stays;
        size_t looks = 0;
        const StoryResult result = ride_story_cup(game, test.ride, [&]{
            return looks < test.lanes.size() && test.lanes[looks++];
        });
        if (code_of(result) != test.result || game.spins() != test.spins || game.a_presses != 0){
            return std::format("{}: {}, {}", test.name, text_of(result), game.spins());
        }
    }
    return true;
}

//  07.14 of the story: to the right along the top into the right lane, and down
//  that in one go.
class CourseGame : public CupGame{
public:
    using CupGame::CupGame;

    bool in_right_lane() const{
        return m_right >= 7;
    }

protected:
    virtual void on_full_turn(bool clockwise, size_t rounds) override{
        if (!in_right_lane()){
            m_right += clockwise ? 1 : -1;
        }else if (!clockwise && rounds >= 20){
            showing = Showing::WORLD;
        }
    }

private:
    int m_right = 0;
};

UnitTestResult check_course(CancellableScope& scope){
    StoryCupRide ride{
        .pattern = {{true, 4}},
        .right_lane = StorySpin{.clockwise = false, .rounds = 20},
        .settle = 300ms,
        .timeout = 4min,
    };
    for (const bool sees_lane : {true, false}){
        CourseGame game(scope);
        const StoryResult result = ride_story_cup(game, ride, [&]{ return sees_lane && game.in_right_lane(); });
        const bool good = sees_lane
            ? !result && game.spins() == "R4 R4 L20" && game.showing == Showing::WORLD
            : code_of(result) == "cup_ride_timeout" && game.showing == Showing::UNKNOWN;
        if (!good){
            return std::format("{}: {}, {}", sees_lane ? "with eyes" : "without eyes", text_of(result), game.spins());
        }
    }
    return true;
}

ImageRGB32 cup_picture(size_t width, size_t height, Color side, Color rest){
    ImageRGB32 image(width, height);
    for (size_t y = 0; y < height; y++){
        for (size_t x = 0; x < width; x++){
            const double at_x = (double)x / (double)width;
            const double at_y = (double)y / (double)height;
            const bool inside = 0.71 <= at_x && at_x <= 0.91 && 0.29 <= at_y && at_y <= 0.66;
            image.pixel(x, y) = (uint32_t)(inside ? side : rest);
        }
    }
    return image;
}

UnitTestResult check_lane_colors(CancellableScope&){
    const Color wall(70, 5, 95);
    const Color floor(52, 72, 128);
    //  As purple as the wall, but darker.
    const Color dark(28, 4, 40);
    //  Bright, and not purple enough.
    const Color pink(100, 60, 110);
    for (const auto& [width, height] : {std::pair<size_t, size_t>(1920, 1080), std::pair<size_t, size_t>(640, 360)}){
        if (!cup_in_right_lane(cup_picture(width, height, wall, floor))){
            return std::format("{} x {}: the wall is not seen", width, height);
        }
        for (const Color& side : {floor, dark, pink, COLOR_BLACK, COLOR_WHITE}){
            if (cup_in_right_lane(cup_picture(width, height, side, wall))){
                return std::format("{} x {}: {} is taken for the wall", width, height, side.to_string());
            }
        }
    }
    return !cup_in_right_lane(ImageRGB32());
}


//
//  dayfine's frames of the cup
//

//  The colors of another capture card.
struct Shift{
    const char* name;
    std::function<double(double value, size_t channel)> color;
};
const std::vector<Shift>& shifts(){
    static const std::vector<Shift> ret = []{
        std::vector<Shift> list{
            {"darker", [](double value, size_t){ return value * 0.9; }},
            {"brighter", [](double value, size_t){ return value * 1.1; }},
            {"greyer", [](double value, size_t){ return value + 0.1 * (128 - value); }},
        };
        const char* const more[]{"more red", "more green", "more blue"};
        const char* const less[]{"less red", "less green", "less blue"};
        for (size_t one = 0; one < 3; one++){
            list.emplace_back(Shift{more[one], [=](double value, size_t channel){ return value + (channel == one ? 12 : 0); }});
            list.emplace_back(Shift{less[one], [=](double value, size_t channel){ return value - (channel == one ? 12 : 0); }});
        }
        return list;
    }();
    return ret;
}
ImageRGB32 shifted(const ImageRGB32& frame, const Shift& shift){
    uint8_t table[3][256];
    for (size_t channel = 0; channel < 3; channel++){
        for (size_t value = 0; value < 256; value++){
            table[channel][value] = (uint8_t)std::clamp<double>(std::round(shift.color((double)value, channel)), 0, 255);
        }
    }
    ImageRGB32 ret(frame.width(), frame.height());
    for (size_t y = 0; y < frame.height(); y++){
        for (size_t x = 0; x < frame.width(); x++){
            const Color pixel(frame.pixel(x, y));
            ret.pixel(x, y) = combine_rgb(table[0][pixel.red()], table[1][pixel.green()], table[2][pixel.blue()]);
        }
    }
    return ret;
}

UnitTestResult check_lane_frames(CancellableScope&){
    const std::optional<std::string> folder = frames_folder("cup_lane");
    if (!folder){
        return UnitTestResult(UnitTestResult::SKIPPED, "dayfine's frames are not in CommandLineTests");
    }
    std::string wrong;
    size_t in_lane = 0;
    size_t elsewhere = 0;
    for (const std::string& file : files_in(*folder)){
        const ImageRGB32 frame = load_test_image(*folder + file);
        if (!frame){
            continue;
        }
        const bool expected = file.starts_with("lane-");
        (expected ? in_lane : elsewhere)++;
        if (cup_in_right_lane(frame) != expected){
            wrong += file + " ";
        }
    }
    if (in_lane < 14 || elsewhere < 17){
        return std::format("only {} frames in the lane and {} elsewhere", in_lane, elsewhere);
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult("wrong: " + wrong);
}

UnitTestResult check_shifted_lane_frames(CancellableScope& scope){
    const std::optional<std::string> folder = frames_folder("cup_lane");
    if (!folder){
        return UnitTestResult(UnitTestResult::SKIPPED, "dayfine's frames are not in CommandLineTests");
    }
    std::string wrong;
    for (const std::string& file : files_in(*folder)){
        const ImageRGB32 frame(UNIT_TEST_RESOURCE_PATH() + *folder + file);
        for (const Shift& shift : shifts()){
            scope.throw_if_cancelled();
            if (frame && cup_in_right_lane(shifted(frame, shift)) != file.starts_with("lane-")){
                wrong += std::format("{} ({}) ", file, shift.name);
            }
        }
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult("wrong: " + wrong);
}


//
//  Leaders
//

//  The pitch is north of the player. There the leader comes, talks, battles,
//  and hands over the badge in the lobby.
class LeaderGame : public LaterGame{
public:
    LeaderGame(CancellableScope& scope, Showing scene)
        : LaterGame(scope)
    {
        triggers = {{-100, 3000, 100, 3100, scene, 3}};
        talk = [this]{ talks++; };
    }

    size_t stage = 0;
    size_t talks = 0;

protected:
    virtual void pass(Milliseconds duration) override{
        LaterGame::pass(duration);
        if (stage == 0 && triggers[0].used){
            stage = 1;
            if (showing == Showing::UNKNOWN){
                later(3s, [this]{ start_text(3); });
            }
        }
        if (stage == 0 || showing != Showing::WORLD){
            return;
        }
        //  What was before it is over.
        switch (stage){
        case 1:
            start_battle(5);
            break;
        case 2:
            showing = Showing::UNKNOWN;
            later(2s, [this]{ start_text(4); });
            break;
        case 3:
            start({.x0 = 0, .y0 = 0, .x1 = 0, .y1 = 0, .what = Showing::FADE});
            break;
        case 4:
            start_text(6);
            break;
        default:
            return;
        }
        stage++;
    }
};

UnitTestResult check_leader(CancellableScope& scope){
    //  What shows when the walk is over: nothing known, a text or a fade.
    for (const Showing scene : {Showing::UNKNOWN, Showing::TEXT, Showing::FADE, Showing::WHITE_FADE}){
        LeaderGame game(scope, scene);
        const StoryResult result = beat_gym_leader(game, 15min);
        if (result || game.stage != 5 || game.showing != Showing::WORLD || game.moves_used.size() != 5 || game.talks != 0){
            return std::format(
                "scene {}: {} in stage {}, {} moves, talked {} times",
                (int)scene, text_of(result), game.stage, game.moves_used.size(), game.talks
            );
        }
    }
    {
        LeaderGame game(scope, Showing::TEXT);
        game.triggers[0].boxes = 100000;
        const WallClock start = game.now();
        const StoryResult result = beat_gym_leader(game, 60s);
        const auto took = std::chrono::duration_cast<std::chrono::seconds>(game.now() - start).count();
        if (code_of(result) != "mash_timeout" || took < 66 || took > 70){
            return std::format("a scene without end: {} after {} s", text_of(result), took);
        }
    }
    {
        LeaderGame game(scope, Showing::TEXT);
        game.showing = Showing::UNKNOWN;
        const StoryResult result = beat_gym_leader(game, 60s);
        if (code_of(result) != "menu_not_open" || game.a_presses != 0 || game.y != 0){
            return "the player cannot walk: " + text_of(result);
        }
    }
    {
        //  A wall on the way: the player can walk, but the leader did not come.
        LeaderGame game(scope, Showing::TEXT);
        game.walls = {{-1000, 500, 1000, 600}};
        const StoryResult result = beat_gym_leader(game, 15min);
        if (code_of(result) != "battle_not_started" || game.stage != 0){
            return "no leader: " + text_of(result);
        }
    }
    return true;
}


}   //  namespace


void add_tests_AutoStoryGyms(UnitTestDatabase& database){
    database.add<Test>("gyms: a switch", check_switch);
    database.add<Test>("gyms: switch failures", check_switch_failures);
    database.add<Test>("gyms: a door", check_door);
    database.add<Test>("gyms: turning a cup", check_spin);
    database.add<Test>("gyms: riding a cup", check_ride);
    database.add<Test>("gyms: a course for a cup", check_course);
    database.add<Test>("gyms: colors of the right lane", check_lane_colors);
    database.add<Test>("gyms: frames of the right lane", check_lane_frames);
    database.add<Test>("gyms: frames of the right lane in other colors", check_shifted_lane_frames);
    database.add<Test>("gyms: a leader", check_leader);
}



}
}
}
