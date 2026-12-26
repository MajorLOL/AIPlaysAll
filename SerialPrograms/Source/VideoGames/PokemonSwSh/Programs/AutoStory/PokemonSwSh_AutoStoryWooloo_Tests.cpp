/*  PokemonSwSh AutoStory: tests: herding the Wooloo
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <functional>
#include <limits>
#include <numbers>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonSwSh_AutoStoryWooloo.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using namespace StoryTests;


//  In PokemonSwSh_AutoStoryWooloo.cpp, for these tests only.
StoryResult herd_story_wooloo_within(
    SwShStoryBackend& backend, const StoryHerdEyes& eyes, bool east_side,
    size_t lanes, size_t stall_steps, size_t max_sweeps, size_t max_steps
);


namespace{


constexpr double NOWHERE = std::numeric_limits<double>::infinity();

StoryWool wool_at(double x, double y, double radius = 40){
    return StoryWool{.x = x, .y = y, .area = 3000, .radius = radius};
}
StoryPenLook field(std::vector<StoryWool> wool = {}){
    return StoryPenLook{.on_field = true, .wool = std::move(wool)};
}
size_t lines_with(const MadeUpGame& game, const std::string& text){
    return (size_t)std::count_if(game.lines.begin(), game.lines.end(), [&](const std::string& line){
        return line.find(text) != std::string::npos;
    });
}


//
//  Looks that are written down
//

struct HerdHold{
    //  Less than 0: the screen was cleared.
    double degrees = 0;
    int64_t ms = 0;

    bool operator==(const HerdHold&) const = default;
};
constexpr HerdHold CLEARED{-1, 0};
constexpr HerdHold WEST_STEP{270, 500};
constexpr HerdHold EAST_STEP{90, 500};
constexpr HerdHold NORTH_STEP{0, 500};
constexpr HerdHold SOUTH_STEP{180, 500};

std::string list_of(const std::vector<HerdHold>& holds){
    std::string ret;
    for (const HerdHold& hold : holds){
        ret += hold == CLEARED ? "cleared, " : std::format("{:.0f}/{}, ", hold.degrees, hold.ms);
    }
    return ret;
}

struct HerdLimits{
    size_t lanes = 1;
    size_t stall_steps = 15;
    size_t max_sweeps = 3;
    size_t max_steps = 200;
};

//  The player starts at the west wall, with the far wall 1 s north of them. A
//  hold that ends at a wall stalls.
class WrittenPen : public MadeUpGame{
public:
    using MadeUpGame::MadeUpGame;

    double west_wall = 0;
    double east_wall = NOWHERE;
    double far_wall = 1000;

    std::vector<StoryPenLook> looks;
    //  After those.
    std::function<StoryPenLook()> later = []{ return field(); };
    std::function<std::optional<StoryWoolooCount>()> board = []{ return std::nullopt; };
    //  With the look of this number, a trainer's battle starts.
    size_t battle_look = SIZE_MAX;
    //  Every frame of a hold shows something else than the field.
    bool white = false;
    //  No frame shows the last moment of a hold.
    int64_t unseen_ms = 0;
    //  Where the ground says that the player went.
    std::optional<double> ground_heading;

    std::vector<HerdHold> holds;
    std::vector<int64_t> waits;
    //  Of the last hold, as far as it got.
    int64_t held_ms = 0;
    size_t look_number = 0;
    size_t board_reads = 0;

    StoryResult herd(const HerdLimits& limits = {}, bool east_side = false){
        const StoryHerdEyes eyes{
            .pen = [&]{ return look(); },
            .board = [&]{
                board_reads++;
                return board();
            },
        };
        return herd_story_wooloo_within(
            *this, eyes, east_side,
            limits.lanes, limits.stall_steps, limits.max_sweeps, limits.max_steps
        );
    }

    bool has_line(const std::string& text) const{
        return line_with(text) < lines.size();
    }
    size_t line_with(const std::string& text) const{
        return (size_t)(std::find_if(lines.begin(), lines.end(), [&](const std::string& line){
            return line.find(text) != std::string::npos;
        }) - lines.begin());
    }
    std::vector<HerdHold> first_holds(size_t count) const{
        return {holds.begin(), holds.begin() + (std::ptrdiff_t)std::min(count, holds.size())};
    }

    virtual StoryScreen read_screen() override{
        if (holds.empty() || holds.back() != CLEARED){
            holds.push_back(CLEARED);
        }
        return MadeUpGame::read_screen();
    }
    virtual void wait(Milliseconds duration) override{
        waits.push_back(duration.count());
        MadeUpGame::wait(duration);
    }
    virtual bool hold_stick(
        double degrees, Milliseconds duration,
        const std::function<bool(const StoryWalkFrame& frame)>& stop
    ) override{
        holds.push_back({degrees, duration.count()});
        const double start_ms = (double)time().count();
        held_ms = 0;
        for (int64_t next = 0;; next = std::min(next == 0 ? 150 : next + 50, duration.count())){
            const double moved = go(degrees, (double)(next - held_ms));
            pass(Milliseconds(next - held_ms));
            held_ms = next;
            if (next <= duration.count() - unseen_ms && stop(StoryWalkFrame{
                .at_ms = start_ms + (double)next,
                .motion = GroundMotion{.response = 0.9, .speed = moved > 0 ? 0.2 : 0, .heading = ground_heading},
                .left_overworld = white,
            })){
                return true;
            }
            if (next >= duration.count()){
                return false;
            }
        }
    }

private:
    StoryPenLook look(){
        const size_t number = look_number++;
        if (number == battle_look){
            start_battle(1);
        }
        if (showing != Showing::WORLD){
            return {};
        }
        return number < looks.size() ? looks[number] : later();
    }
    double go(double degrees, double ms){
        const double radians = degrees * std::numbers::pi / 180;
        const double old_x = x;
        const double old_y = y;
        x = std::clamp(x + std::sin(radians) * ms, west_wall, east_wall);
        y = std::min(y + std::cos(radians) * ms, far_wall);
        return std::hypot(x - old_x, y - old_y) > 0.001 ? ms : 0;
    }
};

//  One lane of an empty pen: twice into the wall, two steps north and two more
//  into the far wall, and back.
const std::vector<HerdHold> EMPTY_LANE{
    WEST_STEP, WEST_STEP, NORTH_STEP, NORTH_STEP, NORTH_STEP, NORTH_STEP, SOUTH_STEP, SOUTH_STEP,
};
std::vector<HerdHold> joined(std::vector<HerdHold> holds, const std::vector<HerdHold>& more, size_t from = 0){
    holds.insert(holds.end(), more.begin() + (std::ptrdiff_t)from, more.end());
    return holds;
}
constexpr StoryWoolooCount SEVENTEEN{17, 20};


//
//  The moves after one Wooloo
//

struct HerdMoveSeen{
    std::string name;
    double degrees = 0;
    int64_t hold = 0;
    int64_t settle = 0;

    bool operator==(const HerdMoveSeen&) const = default;
};
std::string name_of(const HerdMoveSeen& move){
    return std::format("{} {:.0f}/{}, settle {}", move.name, move.degrees, move.hold, move.settle);
}

//  What the herd does about it. "east": in a pen of which it keeps to the east
//  side, with the player at the wall there and no room for any lane.
HerdMoveSeen move_after(
    CancellableScope& scope, std::vector<StoryWool> wool,
    std::optional<StoryPoint> player = std::nullopt, bool east = false
){
    WrittenPen pen(scope);
    pen.east_wall = 0;
    pen.later = [&]{
        StoryPenLook look = field(wool);
        look.player = player;
        return look;
    };
    const size_t before = east ? 2 : 0;
    pen.herd({.lanes = east ? 0u : 1u, .max_steps = before + 1}, east);

    HerdMoveSeen ret;
    if (pen.holds.size() == before + 1){
        ret.degrees = pen.holds.back().degrees;
        ret.hold = pen.holds.back().ms;
    }
    ret.settle = pen.waits.empty() ? 0 : pen.waits.back();
    const size_t number = pen.line_with(std::format("Herd {} (", before + 1));
    if (number < pen.lines.size()){
        const std::string& line = pen.lines[number];
        const size_t start = line.find("; ") + 2;
        ret.name = line.substr(start, line.find(" (", start) - start);
    }
    return ret;
}

UnitTestResult check_moves(CancellableScope& scope){
    struct Case{
        const char* what;
        StoryWool wool;
        HerdMoveSeen move;
    };
    for (const Case& test : {
        //  Level with the player and a bit to the right: out of its way.
        Case{"level", wool_at(1000, 560), {"sidestep", 270, 500, 150}},
        Case{"dead ahead", wool_at(960, 520), {"sidestep", 90, 500, 150}},
        //  Its edge and 90 px are at 700, 125 px below the player.
        Case{"beside it", wool_at(1200, 560, 50), {"get behind", 180, 312, 150}},
        Case{"to the left", wool_at(760, 400), {"line up", 270, 500, 150}},
        Case{"to the right", wool_at(1160, 400), {"line up", 90, 500, 150}},
        Case{"in line", wool_at(980, 300), {"push", 0, 1200, 300}},
        //  345 px below the spot behind it.
        Case{"far", wool_at(960, 100), {"approach", 0, 862, 150}},
        Case{"far to the right", wool_at(1300, 300), {"approach", 67, 924, 150}},
        Case{"short", wool_at(1010, 440), {"line up", 90, 250, 150}},
        //  Just 30 px behind its edge is not behind it yet: first further south.
        Case{"at its edge", wool_at(1360, 505), {"get behind", 180, 250, 150}},
        //  The nearest of the flock where the first pen starts.
        Case{"at the start", wool_at(966, 340, 30), {"push", 0, 1200, 300}},
    }){
        const HerdMoveSeen move = move_after(scope, {test.wool});
        if (move != test.move){
            return std::format("{}: {} instead of {}", test.what, name_of(move), name_of(test.move));
        }
    }

    //  To the east, from the far side of it: around it first.
    if (const HerdMoveSeen move = move_after(scope, {wool_at(300, 100)}, std::nullopt, true); move != HerdMoveSeen{"get behind", 270, 1200, 150}){
        return "to the east: " + name_of(move);
    }
    //  From where the player is in the frame, not from where they usually are.
    if (const HerdMoveSeen move = move_after(scope, {wool_at(980, 300)}, StoryPoint{1200, 575}); move != HerdMoveSeen{"approach", 303, 658, 150}){
        return "a player at the side: " + name_of(move);
    }
    return true;
}

//  The same moves, worked out from where things are on the screen.
HerdMoveSeen expected_move(const StoryPoint& player, const StoryWool& wool, bool east){
    auto held = [](double px){ return std::max<int64_t>(250, std::min<int64_t>(1200, (int64_t)(px * 2.5))); };
    const double dx = wool.x - player.x;
    const double dy = wool.y - player.y;
    const double reach = wool.radius + 90;

    const double spot_x = east ? wool.x - reach : wool.x;
    const double spot_y = east ? wool.y : wool.y + reach;
    const bool behind = east ? dx >= wool.radius + 50 : -dy > wool.radius + 30;
    if (behind){
        const double distance = std::hypot(spot_x - player.x, spot_y - player.y);
        if (distance > 250){
            double degrees = std::atan2(spot_x - player.x, player.y - spot_y) * 180 / std::numbers::pi;
            degrees += degrees < 0 ? 360 : 0;
            return {"approach", std::round(degrees), held(distance), 150};
        }
    }
    if (east){
        if (dx < reach - 40){
            return std::abs(dy) < wool.radius + 30
                ? HerdMoveSeen{"sidestep", 180, 500, 150}
                : HerdMoveSeen{"get behind", 270, held(player.x - spot_x), 150};
        }
        return std::abs(dy) > 45
            ? HerdMoveSeen{"line up", dy < 0 ? 0. : 180., held(std::abs(dy)), 150}
            : HerdMoveSeen{"push", 90, 500, 300};
    }
    if (player.y < wool.y + wool.radius + 30 && std::abs(dx) < reach){
        return {"sidestep", dx <= 0 ? 90. : 270., 500, 150};
    }
    if (player.y < spot_y - 40){
        return {"get behind", 180, held(spot_y - player.y), 150};
    }
    return std::abs(dx) > 45
        ? HerdMoveSeen{"line up", dx > 0 ? 90. : 270., held(std::abs(dx)), 150}
        : HerdMoveSeen{"push", 0, 1200, 300};
}

UnitTestResult check_all_moves(CancellableScope& scope){
    const StoryPoint player{960, 575};
    size_t checked = 0;
    for (const double radius : {20., 40., 75., 150.}){
        for (double x = 300; x <= 1620; x += 30){
            for (double y = 0; y <= 1080; y += 30){
                const StoryWool wool = wool_at(x + 0.5, y, radius);
                for (const bool east : {false, true}){
                    //  Wool east of the player at the east wall is on its side.
                    const HerdMoveSeen expected = expected_move(player, wool, east && wool.x < player.x);
                    const HerdMoveSeen move = move_after(scope, {wool}, player, east);
                    if (move != expected){
                        return std::format(
                            "({:.1f}, {:.0f}) r {:.0f}{}: {} instead of {}",
                            wool.x, wool.y, radius, east ? " to the east" : "", name_of(move), name_of(expected)
                        );
                    }
                    checked++;
                }
            }
        }
    }
    return checked > 10000 ? UnitTestResult(true) : UnitTestResult(std::format("only {} moves", checked));
}

//  The pushes to the east that the player does from west of it.
UnitTestResult check_push_east(CancellableScope& scope){
    //  Two lanes reach 800 px from the east wall. Wool beyond that is pushed
    //  east, from its west side; wool within them north.
    struct Case{
        const char* what;
        StoryWool wool;
        HerdHold hold;
    };
    for (const Case& test : {
        Case{"west of its lanes", wool_at(100, 300), {270, 1200}},
        Case{"in its row", wool_at(100, 575), SOUTH_STEP},
        //  To the spot behind it, 660 px west and 345 px north.
        Case{"within its lanes", wool_at(300, 100), {298, 1200}},
    }){
        WrittenPen pen(scope);
        pen.east_wall = 0;
        pen.looks = {field(), field(), field()};
        pen.later = [&]{ return field({test.wool}); };
        pen.herd({.lanes = 2, .max_steps = 3}, true);
        if (pen.holds != std::vector<HerdHold>{EAST_STEP, EAST_STEP, test.hold}){
            return std::format("{}: {}", test.what, list_of(pen.holds));
        }
    }

    //  Behind it and in line, it is pushed.
    WrittenPen pen(scope);
    pen.west_wall = -NOWHERE;
    pen.east_wall = 0;
    pen.looks = {
        field(), field(), field(),
        field({wool_at(300, 720)}),
        field({wool_at(1180, 720)}),
        field({wool_at(1100, 590)}),
        field({wool_at(1050, 300)}),
    };
    pen.herd({.lanes = 0, .max_steps = 6}, true);
    //  The walk behind it took the player 1.2 s from the wall, so wool 100 px
    //  east of them is still beyond the lanes. Just 50 px behind its edge is far
    //  enough to walk straight to the spot behind it.
    if (pen.holds != std::vector<HerdHold>{EAST_STEP, EAST_STEP, {270, 1200}, {180, 362}, EAST_STEP, {352, 694}}){
        return "pushes: " + list_of(pen.holds);
    }
    return true;
}

UnitTestResult check_targets(CancellableScope& scope){
    const StoryWool far = wool_at(400, 200);
    const StoryWool near = wool_at(900, 300);
    StoryWool cut = wool_at(960, 500);
    cut.cut = true;
    StoryWool flock = wool_at(600, 1000, 230);
    flock.cut = flock.cut_below = true;
    StoryWool lone = wool_at(900, 1040, 70);
    lone.cut = lone.cut_below = true;
    StoryWool side = wool_at(100, 600, 230);
    side.cut = true;

    struct Case{
        const char* what;
        std::vector<StoryWool> wool;
        const char* target;
    };
    for (const Case& test : {
        Case{"the nearest that is whole", {far, cut, near}, "(900, 300)"},
        Case{"a flock at the bottom edge", {flock, lone, side}, "(600, 1000)"},
        Case{"the first of two as near", {wool_at(860, 300), wool_at(1060, 300)}, "(860, 300)"},
    }){
        WrittenPen pen(scope);
        pen.later = [&]{ return field(test.wool); };
        pen.herd({.max_steps = 1});
        if (!pen.has_line(test.target)){
            return std::format("{}: {}", test.what, pen.lines.back());
        }
    }
    //  Only cut wool: on with the sweep.
    WrittenPen pen(scope);
    pen.later = [&]{ return field({lone, side}); };
    pen.herd({.max_steps = 1});
    if (pen.holds != std::vector<HerdHold>{WEST_STEP}){
        return "cut wool: " + list_of(pen.holds);
    }
    return true;
}


//
//  Sweeps
//

UnitTestResult check_empty_pen(CancellableScope& scope){
    WrittenPen pen(scope);
    if (const StoryResult result = pen.herd(); result || pen.holds != EMPTY_LANE){
        return std::format("{}: {}", text_of(result), list_of(pen.holds));
    }
    //  The look that finds the sweep done is a ninth step.
    if (!pen.has_line("Herd: the pen is empty after 1 sweeps, 9 steps (0 pushes), 0 times off the field") || pen.has_line("Searching")){
        return pen.lines.back();
    }

    WrittenPen lanes(scope);
    const std::vector<HerdHold> expected = joined(joined(EMPTY_LANE, {EAST_STEP, EAST_STEP}), EMPTY_LANE, 2);
    if (const StoryResult result = lanes.herd({.lanes = 2}); result || lanes.holds != expected){
        return std::format("two lanes: {}: {}", text_of(result), list_of(lanes.holds));
    }
    return true;
}

UnitTestResult check_wool_on_the_way(CancellableScope& scope){
    //  East of the way north: after it, and then on with the walk. The second
    //  sweep finds the pen empty.
    WrittenPen off_lane(scope);
    off_lane.looks = {field(), field(), field(), field(), field({wool_at(1300, 300)})};
    if (const StoryResult result = off_lane.herd(); result ||
        off_lane.first_holds(5) != std::vector<HerdHold>{WEST_STEP, WEST_STEP, NORTH_STEP, {67, 924}, NORTH_STEP} ||
        !off_lane.has_line("Herd: the pen is empty after 2 sweeps")
    ){
        return std::format("off the lane: {}: {}", text_of(result), list_of(off_lane.holds));
    }

    //  In the lane the walk pushes it. It was seen, so there is a second sweep,
    //  half a lane to the east.
    WrittenPen in_lane(scope);
    in_lane.looks = {field(), field(), field(), field({wool_at(970, 400)})};
    if (const StoryResult result = in_lane.herd(); result ||
        in_lane.holds != joined(joined(joined(EMPTY_LANE, {WEST_STEP, WEST_STEP}), {EAST_STEP}), EMPTY_LANE, 2) ||
        lines_with(in_lane, "of the") != 0
    ){
        return std::format("in the lane: {}: {}", text_of(result), list_of(in_lane.holds));
    }

    //  Not wool in the lane that is far ahead, or behind the player.
    for (const auto& [wool, hold] : {
        std::pair{wool_at(970, 200), HerdHold{0, 1200}},
        std::pair{wool_at(970, 700), HerdHold{270, 500}},
    }){
        WrittenPen lane(scope);
        lane.looks = {field(), field(), field(), field({wool})};
        lane.herd();
        if (lane.first_holds(3) != std::vector<HerdHold>{WEST_STEP, WEST_STEP, hold}){
            return std::format("({:.0f}, {:.0f}) in the lane: {}", wool.x, wool.y, list_of(lane.holds));
        }
    }

    //  Behind a flock, the player stays there.
    WrittenPen flock(scope);
    flock.looks = {
        field(), field({wool_at(960, 100)}),
        field({wool_at(960, 420)}), field({wool_at(960, 410)}), field({wool_at(960, 415)}),
    };
    flock.herd();
    if (flock.first_holds(4) != std::vector<HerdHold>{{0, 862}, {0, 1200}, {0, 1200}, {0, 1200}} ||
        !flock.has_line("Herd 1 (sweep 1, west wall, 0.0 s E 0.0 s N): 1 in the pen, 0 on the mat, nearest 475 px; approach")
    ){
        return "behind a flock: " + list_of(flock.holds);
    }
    return true;
}

UnitTestResult check_goals_give_up(CancellableScope& scope){
    //  No walls at all: 60 steps to the corner, 20 up each lane.
    WrittenPen pen(scope);
    pen.west_wall = -NOWHERE;
    pen.far_wall = NOWHERE;
    const StoryResult result = pen.herd();
    std::vector<HerdHold> expected(60, WEST_STEP);
    expected.insert(expected.end(), 20, NORTH_STEP);
    expected.insert(expected.end(), 20, SOUTH_STEP);
    if (result || pen.holds != expected){
        return std::format("{}: {}", text_of(result), list_of(pen.holds));
    }

    //  The mat of the last pen in the south is the start row, however far the
    //  player went north.
    WrittenPen mat(scope);
    mat.looks = std::vector<StoryPenLook>(7, field());
    mat.looks.push_back(field());
    mat.looks.back().mat_behind = true;
    if (const StoryResult failure = mat.herd(); failure || mat.holds.size() != 6){
        return std::format("the last mat: {}: {}", text_of(failure), list_of(mat.holds));
    }
    //  From there on, "north" counts from that mat.
    WrittenPen again(scope);
    again.looks = mat.looks;
    if (const StoryResult failure = again.herd({.lanes = 2}); failure ||
        again.holds != joined(mat.holds, {EAST_STEP, EAST_STEP, NORTH_STEP, NORTH_STEP})
    ){
        return std::format("a lane after the last mat: {}: {}", text_of(failure), list_of(again.holds));
    }

    //  The second lane is behind a wall. The last step to it is too short to
    //  stall, but does not move either.
    WrittenPen narrow(scope);
    narrow.east_wall = 700;
    if (const StoryResult failure = narrow.herd({.lanes = 2}); failure ||
        narrow.holds != joined(joined(EMPTY_LANE, {EAST_STEP, EAST_STEP, {90, 300}}), EMPTY_LANE, 2)
    ){
        return std::format("a narrow pen: {}: {}", text_of(failure), list_of(narrow.holds));
    }
    return true;
}

UnitTestResult check_back_to_the_start_row(CancellableScope& scope){
    //  A trainer stops the first sweep in the north. The second one first goes
    //  back, the last step shorter.
    WrittenPen pen(scope);
    pen.far_wall = 5000;
    pen.looks = {field(), field({wool_at(960, 100)})};
    pen.battle_look = 5;
    const StoryResult result = pen.herd();
    const std::vector<HerdHold> expected{
        {0, 862}, WEST_STEP, WEST_STEP, NORTH_STEP, CLEARED,
        SOUTH_STEP, SOUTH_STEP, {180, 362}, WEST_STEP, WEST_STEP, EAST_STEP, NORTH_STEP,
    };
    if (result || pen.first_holds(expected.size()) != expected){
        return std::format("{}: {}", text_of(result), list_of(pen.holds));
    }
    return true;
}

UnitTestResult check_east_side(CancellableScope& scope){
    WrittenPen pen(scope);
    pen.east_wall = 1000;
    const std::vector<HerdHold> expected = joined({EAST_STEP, EAST_STEP, EAST_STEP, EAST_STEP}, EMPTY_LANE, 2);
    if (const StoryResult result = pen.herd({}, true); result || pen.holds != expected || !pen.has_line("sweep 1 of the east side, lane 1 far wall")){
        return std::format("{}: {}", text_of(result), list_of(pen.holds));
    }

    //  The lanes of the second sweep are half a lane to the west.
    WrittenPen second(scope);
    second.west_wall = -NOWHERE;
    second.east_wall = 0;
    second.looks = {field(), field({wool_at(1300, 300)}), field(), field(), field({wool_at(970, 400)})};
    const StoryResult result = second.herd({}, true);
    //  Before the wall there, it goes after nothing.
    if (result || second.holds != joined(joined({EAST_STEP, EAST_STEP}, EMPTY_LANE, 2), joined({EAST_STEP, EAST_STEP, WEST_STEP}, EMPTY_LANE, 2))){
        return std::format("the second sweep: {}: {}", text_of(result), list_of(second.holds));
    }
    return true;
}


//
//  What goes wrong
//

UnitTestResult check_trainer(CancellableScope& scope){
    WrittenPen pen(scope);
    pen.battle_look = 4;
    const StoryResult result = pen.herd();
    if (result || pen.moves_used.size() != 1 ||
        pen.first_holds(4) != std::vector<HerdHold>{WEST_STEP, WEST_STEP, NORTH_STEP, CLEARED} ||
        !pen.has_line("Herd: the pen is empty after 2 sweeps, 14 steps (0 pushes), 1 times off the field")
    ){
        return std::format("{}: {}: {}", text_of(result), list_of(pen.holds), pen.lines.back());
    }
    return true;
}

UnitTestResult check_no_field(CancellableScope& scope){
    //  20 waits of 250 ms, and then the last look.
    WrittenPen never(scope);
    never.later = []{ return StoryPenLook{}; };
    if (const StoryResult result = never.herd(); code_of(result) != "herd_no_field" || !never.holds.empty() || never.look_number != 21){
        return std::format("at the start: {}, {} looks", text_of(result), never.look_number);
    }

    //  The X menu that fades out is not the field yet.
    WrittenPen late(scope);
    late.looks = std::vector<StoryPenLook>(8, StoryPenLook{});
    if (const StoryResult result = late.herd(); result || late.holds != EMPTY_LANE){
        return std::format("a bit later: {}: {}", text_of(result), list_of(late.holds));
    }

    //  The screen is cleared, but the field does not come back.
    WrittenPen gone(scope);
    gone.looks = {field()};
    gone.later = []{ return StoryPenLook{}; };
    if (const StoryResult result = gone.herd(); code_of(result) != "herd_no_field" || gone.holds != std::vector<HerdHold>{CLEARED}){
        return std::format("after a scene: {}: {}", text_of(result), list_of(gone.holds));
    }

    //  And one that cannot be cleared.
    WrittenPen stuck(scope);
    stuck.looks = {field()};
    stuck.later = [&]{
        stuck.showing = Showing::UNKNOWN;
        return StoryPenLook{};
    };
    if (const StoryResult result = stuck.herd(); code_of(result) != "mash_timeout"){
        return "a scene without end: " + text_of(result);
    }
    return true;
}

UnitTestResult check_no_wool(CancellableScope& scope){
    //  A bucket that looks like wool: left alone after four steps, and the pen
    //  is empty all the same.
    WrittenPen pen(scope);
    pen.later = []{ return field({wool_at(1000, 700, 30)}); };
    const StoryResult result = pen.herd();
    if (result || pen.first_holds(4) != std::vector<HerdHold>(4, WEST_STEP) ||
        !pen.has_line("Herd 5: what is at (1000, 700) has not moved in 4 steps. Leaving it alone for 15 steps.") ||
        !pen.has_line("Herd: the pen is empty after 1 sweeps")
    ){
        return std::format("{}: {}: {}", text_of(result), list_of(pen.holds), pen.lines.back());
    }

    //  15 steps later, it is looked at again.
    WrittenPen later(scope);
    later.later = pen.later;
    later.herd({.lanes = 3, .max_steps = 20});
    for (const auto& [step, what] : {std::pair{"Herd 6 (", "; walk "}, std::pair{"Herd 19 (", "; walk "}, std::pair{"Herd 20 (", "; sidestep "}}){
        const size_t line = later.line_with(step);
        if (line == later.lines.size() || later.lines[line].find(what) == std::string::npos){
            return std::format("{}: {}", step, list_of(later.holds));
        }
    }
    return true;
}

//  Wool that hops between two spots.
std::function<StoryPenLook()> restless(WrittenPen& pen, double x0, double x1, double y){
    return [&pen, x0, x1, y]{ return field({wool_at(pen.look_number % 2 == 0 ? x0 : x1, y)}); };
}

UnitTestResult check_no_progress(CancellableScope& scope){
    WrittenPen pen(scope);
    pen.later = restless(pen, 1200, 1250, 560);
    if (const StoryResult result = pen.herd({.stall_steps = 3, .max_sweeps = 2, .max_steps = 400}); code_of(result) != "herd_stalled" ||
        !pen.has_line("Herd 4: no progress in 3 steps. Walking on (sweep 1, west wall") || lines_with(pen, "Herd sweep") != 2
    ){
        return "no progress: " + text_of(result);
    }

    //  A trainer comes while the herd walks on: the new sweep goes after wool
    //  again.
    WrittenPen trainer(scope);
    trainer.later = restless(trainer, 1200, 1250, 560);
    trainer.battle_look = 5;
    trainer.herd({.stall_steps = 3, .max_steps = 5});
    if (trainer.holds.size() != 6 || trainer.holds[3] != WEST_STEP || trainer.holds[4] != CLEARED || trainer.holds[5].degrees != 180){
        return "after a trainer: " + list_of(trainer.holds);
    }

    //  No wool in view is not less wool than ever: only the push at the one that
    //  was there is progress.
    WrittenPen none(scope);
    none.looks = {field(), field({wool_at(970, 400)})};
    none.looks.back().bales = true;
    if (const StoryResult result = none.herd(); code_of(result) != "herd_stalled" || lines_with(none, "Herd sweep") != 4){
        return "seen once: " + text_of(result);
    }

    WrittenPen short_herd(scope);
    short_herd.later = restless(short_herd, 1200, 1250, 560);
    if (const StoryResult result = short_herd.herd({.max_steps = 3}); code_of(result) != "herd_out_of_steps" || short_herd.holds.size() != 3){
        return "out of steps: " + text_of(result);
    }

    //  Wool that rolls away from every push is progress, for as long as it
    //  takes.
    WrittenPen rolling(scope);
    rolling.far_wall = NOWHERE;
    rolling.later = [&]{ return field({wool_at(960, 400 - 60 * (double)(rolling.look_number % 2))}); };
    if (const StoryResult result = rolling.herd({.stall_steps = 3, .max_sweeps = 1}); code_of(result) != "herd_out_of_steps" ||
        result->detail.find("(200 pushes)") == std::string::npos
    ){
        return "rolling away: " + text_of(result);
    }
    return true;
}

UnitTestResult check_time_limit(CancellableScope& scope){
    WrittenPen pen(scope);
    pen.later = restless(pen, 1200, 1250, 560);
    const StoryResult result = pen.herd({.max_sweeps = 100000, .max_steps = 100000});
    const double seconds = (double)(pen.now() - WallClock::min()).count() / (double)WallClock::duration(1s).count();
    if (code_of(result) != "herd_timeout" || seconds < 600 || seconds > 602){
        return std::format("{} at {:.0f} s", text_of(result), seconds);
    }
    return true;
}

UnitTestResult check_holds(CancellableScope& scope){
    //  Something takes over during a long hold.
    WrittenPen away(scope);
    away.far_wall = NOWHERE;
    away.white = true;
    away.later = []{ return field({wool_at(960, 300)}); };
    away.herd({.max_steps = 1});
    if (away.held_ms != 600 || !away.has_line("moved 600 ms.")){
        return std::format("another screen: held for {} ms: {}", away.held_ms, away.lines.back());
    }
    //  At its start that is the X menu that fades out, so a short one goes on.
    WrittenPen menu(scope);
    menu.white = true;
    menu.far_wall = NOWHERE;
    menu.herd({.max_steps = 3});
    if (menu.held_ms != 500){
        return std::format("the menu: held for {} ms", menu.held_ms);
    }
    //  At a wall the stick is let go.
    WrittenPen wall(scope);
    wall.herd({.max_steps = 1});
    if (wall.held_ms != 450 || !wall.has_line("moved 0 ms, stalled.")){
        return std::format("a wall: held for {} ms: {}", wall.held_ms, wall.lines.back());
    }

    //  A console shows neither the end of the way nor the last of the wall.
    for (const bool far : {true, false}){
        WrittenPen console(scope);
        console.unseen_ms = 130;
        console.west_wall = far ? -NOWHERE : 0;
        console.herd({.max_steps = 1});
        if (console.held_ms != 500 || !console.has_line(far ? "moved 500 ms." : "moved 0 ms, stalled.")){
            return std::format("the end of a hold: held for {} ms: {}", console.held_ms, console.lines.back());
        }
    }

    //  The camera turns a bit in a pen, so the way that the ground goes says
    //  nothing.
    WrittenPen turned(scope);
    turned.west_wall = -NOWHERE;
    turned.ground_heading = 90;
    turned.herd({.max_steps = 1});
    if (turned.held_ms != 500 || !turned.has_line("moved 500 ms.")){
        return std::format("another way: held for {} ms: {}", turned.held_ms, turned.lines.back());
    }

    //  No frame came at all: the player is where they would be without a wall.
    class NoFrames : public WrittenPen{
    public:
        using WrittenPen::WrittenPen;
        virtual bool hold_stick(double degrees, Milliseconds duration, const std::function<bool(const StoryWalkFrame& frame)>&) override{
            return WrittenPen::hold_stick(degrees, duration, [](const StoryWalkFrame&){ return false; });
        }
    };
    NoFrames blind(scope);
    blind.herd({.max_steps = 1});
    if (!blind.has_line("moved 500 ms.")){
        return "no frames: " + blind.lines.back();
    }
    return true;
}


//
//  The end of a pen
//

StoryPenLook bales(StoryPenLook look = field()){
    look.bales = true;
    return look;
}
StoryPenLook near_mat(StoryPenLook look = field()){
    look.mat_near = true;
    return look;
}

UnitTestResult check_bales(CancellableScope& scope){
    //  The scene in which they fall is not the field, and ends it at once.
    WrittenPen scene(scope);
    scene.board = []{ return SEVENTEEN; };
    scene.looks = {field(), field()};
    scene.later = []{ return StoryPenLook{.falling = true}; };
    if (const StoryResult result = scene.herd(); result || scene.holds != std::vector<HerdHold>{WEST_STEP} || !scene.has_line("Herd: the bales fell after 1 sweeps")){
        return std::format("they fall: {}: {}", text_of(result), list_of(scene.holds));
    }

    //  Seen and then gone, twice, whatever wool is still in view.
    WrittenPen gone(scope);
    gone.looks = {field(), bales(near_mat()), near_mat(), bales(near_mat())};
    gone.later = []{ return near_mat(field({wool_at(1300, 300)})); };
    if (const StoryResult result = gone.herd(); result || gone.holds.size() != 4 || !gone.has_line("the bales behind the mat are gone")){
        return std::format("they are gone: {}: {}", text_of(result), list_of(gone.holds));
    }

    //  Not while the board says that some are left.
    WrittenPen left(scope);
    left.board = []{ return SEVENTEEN; };
    left.looks = {field(), bales(), near_mat(), near_mat(), near_mat()};
    if (const StoryResult result = left.herd(); code_of(result) != "herd_stalled" || left.has_line("are gone")){
        return "gone, but 3 are left: " + text_of(result);
    }

    //  A mat without bales is the last pen's, also when they show far away.
    WrittenPen far(scope);
    far.looks = {field(), near_mat(), near_mat(), field(), near_mat(), near_mat()};
    far.looks[3].bales_far = true;
    if (const StoryResult result = far.herd(); result || !far.has_line("Herd: the pen is empty")){
        return std::format("never near: {}", text_of(result));
    }

    //  They stand: not the end, also when no wool shows.
    WrittenPen standing(scope);
    standing.looks = {field(), bales()};
    if (const StoryResult result = standing.herd(); code_of(result) != "herd_stalled" || !standing.has_line("Herd sweep 3:") ||
        result->detail.find("no progress in 3 sweeps; 3 sweeps") == std::string::npos
    ){
        return "they stand: " + text_of(result);
    }
    return true;
}

UnitTestResult check_bales_unseen(CancellableScope& scope){
    //  Seen far away once, and then not in 24 looks after steps north: 20 of
    //  the first lane, and 4 of the second. The steps south and east between
    //  them do not count.
    WrittenPen pen(scope);
    pen.far_wall = NOWHERE;
    pen.looks = {field(), field()};
    pen.looks.back().bales_far = true;
    const StoryResult result = pen.herd({.lanes = 2});
    const size_t north = (size_t)std::count(pen.holds.begin(), pen.holds.end(), NORTH_STEP);
    if (result || north != 24 || pen.holds.back() != NORTH_STEP || !pen.has_line("the bales have not shown in 24 looks north")){
        return std::format("{}, {} steps north: {}", text_of(result), north, pen.lines.back());
    }

    //  Pushes north count like steps north.
    WrittenPen pushes(scope);
    pushes.far_wall = NOWHERE;
    pushes.looks = {field(), field()};
    pushes.looks.back().bales_far = true;
    pushes.later = [&]{ return field({wool_at(960, 400 - 60 * (double)(pushes.look_number % 2))}); };
    if (const StoryResult after = pushes.herd(); after || pushes.holds.size() != 25 || pushes.holds.back() != HerdHold{0, 1200}){
        return std::format("pushes north: {}: {}", text_of(after), list_of(pushes.holds));
    }

    //  Steps north that do not move do not count (half of the 32 here), nor do
    //  looks that show them.
    WrittenPen wall(scope);
    wall.looks = {field(), field()};
    wall.looks.back().bales_far = true;
    if (const StoryResult against = wall.herd({.lanes = 8}); against || !wall.has_line("Herd: the pen is empty")){
        return "a wall in the north: " + text_of(against);
    }
    WrittenPen shown(scope);
    shown.far_wall = NOWHERE;
    shown.later = []{
        StoryPenLook look = field();
        look.bales_far = true;
        return look;
    };
    if (const StoryResult far = shown.herd({.lanes = 2}); far || !shown.has_line("Herd: the pen is empty")){
        return "they show: " + text_of(far);
    }
    return true;
}


//
//  The board
//

UnitTestResult check_board(CancellableScope& scope){
    //  All of them are there.
    WrittenPen full(scope);
    full.board = []{ return StoryWoolooCount{20, 20}; };
    if (const StoryResult result = full.herd(); result || full.holds.size() != 3 || !full.has_line("Herd: the board counts them all after 1 sweeps")){
        return std::format("full: {}: {}", text_of(result), list_of(full.holds));
    }

    //  Every fourth look, and every look with the mat in view.
    WrittenPen reads(scope);
    reads.herd({.max_steps = 8});
    if (reads.board_reads != 2){
        return std::format("{} reads in 8 looks", reads.board_reads);
    }
    WrittenPen near(scope);
    near.later = []{ return near_mat(); };
    near.herd({.max_steps = 8});
    WrittenPen landed(scope);
    landed.later = []{ return StoryPenLook{.on_field = true, .landed = 1}; };
    landed.herd({.max_steps = 8});
    if (near.board_reads != 8 || landed.board_reads != 8){
        return std::format("{} and {} reads in 8 looks at the mat", near.board_reads, landed.board_reads);
    }

    //  A count that goes up holds at once, one that goes down after two reads
    //  in a row. One that is more than all cannot be.
    WrittenPen counts(scope);
    const std::vector<size_t> herded{0, 5, 3, 7, 6, 6, 21, 14, 14};
    counts.later = []{ return near_mat(); };
    counts.board = [&]{ return StoryWoolooCount{herded[std::min(counts.board_reads, herded.size()) - 1], 20}; };
    counts.herd({.max_steps = 9});
    std::string held;
    for (const std::string& line : counts.lines){
        if (line.ends_with(" of 20 are on the mat.")){
            held += line.substr(8, line.find(" of") - 8) + " ";
        }
    }
    if (held != "0 5 7 6 14 14 " || lines_with(counts, "less than before") != 2){
        return "the counts that hold: " + held;
    }

    //  A read that fails does not end the wait for the second one, which is
    //  looked for at once.
    WrittenPen unsure(scope);
    unsure.board = [&]() -> std::optional<StoryWoolooCount>{
        switch (unsure.board_reads){
        case 1:     return StoryWoolooCount{5, 20};
        case 2:     return StoryWoolooCount{3, 20};
        case 3:     return std::nullopt;
        default:    return StoryWoolooCount{3, 20};
        }
    };
    unsure.herd({.lanes = 3, .max_steps = 10});
    if (unsure.board_reads != 4 || !unsure.has_line("3 of 20 are on")){
        return std::format("a read in between: {} reads", unsure.board_reads);
    }
    return true;
}

UnitTestResult check_search(CancellableScope& scope){
    //  Wool in the lane, and then none for a while: the sweep goes on as
    //  without a board.
    const std::vector<StoryPenLook> looks{field(), field(), field(), field({wool_at(970, 400)}), field(), field()};
    WrittenPen with(scope);
    with.looks = looks;
    with.board = []{ return SEVENTEEN; };
    with.herd({.lanes = 2});
    WrittenPen without(scope);
    without.looks = looks;
    without.herd({.lanes = 2});
    if (with.first_holds(7) != without.first_holds(7) || !with.has_line("Wooloo: 17 of 20 are on the mat.") ||
        with.line_with("Searching") < with.line_with("Herd sweep 1:")
    ){
        return "during a sweep: " + list_of(with.holds);
    }

    //  A whole sweep without wool, and 3 are left: again from the south end,
    //  where they are.
    WrittenPen south(scope);
    south.looks = std::vector<StoryPenLook>(12, field());
    south.later = [&]{ return south.y <= 200 ? field({wool_at(960, 300)}) : field(); };
    south.board = []{ return SEVENTEEN; };
    south.herd();
    const size_t search = south.line_with("Wooloo: 3 left, but none seen. Searching again from the south end.");
    if (search != south.line_with("Herd sweep 1:") + 1 || south.line_with("Wooloo: found some again, 3 left.") < search || south.has_line("the pen is empty")){
        return "after an empty sweep: " + south.lines.back();
    }
    return true;
}

UnitTestResult check_stale_board(CancellableScope& scope){
    //  One Wooloo ahead for ever, and 17 on the board: after 60 looks the herd
    //  goes back south without it.
    WrittenPen pen(scope);
    pen.later = restless(pen, 900, 1000, 300);
    pen.board = []{ return SEVENTEEN; };
    pen.herd({.max_sweeps = 20, .max_steps = 80});
    if (!pen.has_line("Wooloo: 3 left, and none more on the mat in 60 steps. Searching again from the south end.") ||
        !pen.has_line("Wooloo: found some again, 3 left.")
    ){
        return "no search";
    }
    size_t south = 0;
    for (const std::string& line : pen.lines){
        if (line.find("(sweep 2, start row") != std::string::npos){
            if (line.find("; walk 180 deg 500 ms") == std::string::npos){
                return "on the way south: " + line;
            }
            south++;
        }
    }
    if (south != 2){
        return std::format("{} steps south", south);
    }

    //  A search of more than 60 looks finds one: the herd has 60 looks again
    //  before it goes back south.
    WrittenPen longer(scope);
    const std::function<StoryPenLook()> wool = restless(longer, 900, 1000, 300);
    longer.later = [&]{ return longer.look_number < 65 || longer.look_number > 140 ? wool() : field(); };
    longer.board = []{ return SEVENTEEN; };
    longer.herd({.lanes = 20, .max_sweeps = 20, .max_steps = 220});
    const std::string found = "Wooloo: found some again, 3 left.";
    const std::string again = "Wooloo: 3 left, and none more on the mat in 60 steps.";
    size_t steps = 0;
    bool after = false;
    for (const std::string& line : longer.lines){
        if (line == found){
            after = true;
        }else if (after && line.starts_with(again)){
            break;
        }else if (after && line.starts_with("Herd ") && line.find("; look ") != std::string::npos){
            steps++;
        }
    }
    if (lines_with(longer, found) != 2 || lines_with(longer, again) != 2 || steps != 60){
        return std::format("a long search: {} steps after it found some", steps);
    }
    return true;
}


//
//  A whole pen
//

struct PenSetup{
    std::string name;
    //  The board can be read.
    bool board = true;
    //  The third pen: the flock and the mat are in its east half, and a hedge
    //  closes off its far west. Not as long as in the game, where 600 steps are
    //  hardly enough.
    bool east_side = false;
    //  The flock is all over the pen.
    bool scattered = false;
    //  A trainer who sees the player in the middle.
    bool trainer = false;
    //  The mat of the last pen shows in the south.
    bool last_mat = false;
    //  A Yamper drives some off the mat now and then.
    bool yamper = false;
    //  The bales fall while nobody looks.
    bool missed_scene = false;
};

//  A pen like the ones of Turffield, in milliseconds of walking: x to the east,
//  y to the north. The Wooloo roll away from a player who comes near. The walls
//  in the north lead to the mat. The camera follows the player and looks down at
//  the pen, so what is further north is smaller, and most of the pen is out of
//  view.
class RollingPen : public MadeUpGame{
public:
    static constexpr size_t WOOLOO = 20;

    struct Sheep{
        double x = 0;
        double y = 0;
        //  The way it rolls, and for how long still.
        double dx = 0;
        double dy = 0;
        double roll_ms = 0;
        //  Until it hops a little by itself.
        double hop_ms = 0;
        bool on_mat = false;
    };

    RollingPen(CancellableScope& scope, const PenSetup& setup, uint32_t seed)
        : MadeUpGame(scope)
        , m_setup(setup)
        , m_width(setup.east_side ? 6500 : 5500)
        , m_mat(setup.east_side ? 4300 : 4900)
        , m_middle(setup.east_side ? m_width - 2300 : m_width / 2)
        , m_random(seed)
    {
        constexpr double FAR = 100000;
        walls = {
            {-FAR, -FAR, 0, FAR}, {m_width, -FAR, FAR, FAR},
            {-FAR, -FAR, FAR, SOUTH_WALL}, {-FAR, m_mat + MAT_DEPTH, FAR, FAR},
        };
        for (double at = m_mat - FUNNEL; at < m_mat; at += 50){
            walls.push_back({-FAR, at, west_wall(at + 50), at + 50});
            walls.push_back({east_wall(at + 50), at, FAR, at + 50});
        }
        walls.push_back({-FAR, m_mat, west_wall(m_mat), FAR});
        walls.push_back({east_wall(m_mat), m_mat, FAR, FAR});
        if (setup.east_side){
            walls.push_back({-FAR, HEDGE, HEDGE_END, HEDGE + 100});
        }
        if (setup.trainer){
            triggers = {{0, 2500, m_width, 2600, Showing::BATTLE, 1, 3}};
        }

        x = setup.east_side ? m_width - 50 : m_middle;
        y = setup.east_side ? SOUTH_WALL + 50 : 0;
        for (size_t c = 0; c < WOOLOO; c++){
            Sheep one;
            if (setup.scattered){
                one.x = m_middle + between(-2200, 2200);
                one.y = between(600, 3600);
            }else{
                //  13 ahead of the entrance, and 7 further north.
                const bool ahead = c < 13;
                one.x = m_middle + (ahead ? between(-900, 900) : between(-1200, 1200));
                one.y = ahead ? between(1000, 1800) : between(3000, 3800);
            }
            sheep.push_back(one);
        }
    }

    std::vector<Sheep> sheep;
    bool fallen = false;
    size_t driven_off = 0;

    size_t on_mat() const{
        return (size_t)std::count_if(sheep.begin(), sheep.end(), [](const Sheep& one){ return one.on_mat; });
    }
    double seconds() const{
        return (double)time().count() / 1000;
    }

    StoryResult herd(){
        const StoryHerdEyes eyes{
            .pen = [&]{
                pass(LOOK);
                return look();
            },
            .board = [&]{
                pass(LOOK);
                return read_board();
            },
        };
        return herd_story_wooloo(*this, eyes, m_setup.east_side);
    }

    virtual bool hold_stick(
        double degrees, Milliseconds duration,
        const std::function<bool(const StoryWalkFrame& frame)>& stop
    ) override{
        const Milliseconds end = time() + duration - UNSEEN_END;
        Milliseconds last = time();
        return MadeUpGame::hold_stick(degrees, duration, [&](const StoryWalkFrame& frame){
            roll(time() - last, showing == Showing::WORLD);
            last = time();
            return time() <= end && stop(frame);
        });
    }

protected:
    virtual void pass(Milliseconds duration) override{
        MadeUpGame::pass(duration);
        for (Milliseconds done = 0ms; done < duration; done += 50ms){
            roll(std::min(duration - done, 50ms), false);
        }
    }

private:
    //  The last frame of a hold comes this long before its end, or longer.
    static constexpr Milliseconds UNSEEN_END = 80ms;

    static constexpr double SOUTH_WALL = -500;
    //  They do not roll right up to it: the player still gets behind them there.
    static constexpr double SOUTH_MOST = -100;
    //  Of the walls that lead to the mat, from south to north.
    static constexpr double FUNNEL = 900;
    static constexpr double MAT_WIDTH = 1800;
    static constexpr double MAT_DEPTH = 700;
    static constexpr double HEDGE = 2700;
    static constexpr double HEDGE_END = 1800;

    static constexpr double WOOLOO_RADIUS = 105;
    //  They roll away from a player who is this near.
    static constexpr double SHY = 220;
    static constexpr double ROLL_MS = 700;
    static constexpr double ROLL_SPEED = 1.3;

    static constexpr Milliseconds LOOK = 50ms;
    //  Of the frame: the row of the player, and the one that the ground goes to
    //  in the far north.
    static constexpr double PLAYER_ROW = 575;
    static constexpr double HORIZON = -1000;
    static constexpr double CAMERA_DISTANCE = 4400;
    static constexpr double PX_PER_MS = 0.4;
    static constexpr double TOP_STRIP = 54;

    double between(double low, double high){
        //  Not std::uniform_real_distribution, which differs per compiler.
        return low + (high - low) * ((double)m_random() / 4294967296.);
    }
    double west_wall(double at_y) const{
        return (m_middle - MAT_WIDTH / 2) * in_funnel(at_y);
    }
    double east_wall(double at_y) const{
        return m_width - (m_width - m_middle - MAT_WIDTH / 2) * in_funnel(at_y);
    }
    //  0 south of it, 1 at the mat.
    double in_funnel(double at_y) const{
        return std::clamp((at_y - (m_mat - FUNNEL)) / FUNNEL, 0., 1.);
    }

    void move(Sheep& one, double dx, double dy) const{
        const double old_y = one.y;
        one.y = std::clamp(one.y + dy, SOUTH_MOST, m_mat + MAT_DEPTH);
        one.x = std::clamp(one.x + dx, west_wall(one.y) + WOOLOO_RADIUS, east_wall(one.y) - WOOLOO_RADIUS);
        if (m_setup.east_side && one.x < HEDGE_END + WOOLOO_RADIUS){
            one.y = old_y < HEDGE ? std::min(one.y, HEDGE - WOOLOO_RADIUS) : std::max(one.y, HEDGE + 100 + WOOLOO_RADIUS);
        }
        one.on_mat = one.y > m_mat;
    }

    //  The clock went on.
    void roll(Milliseconds duration, bool walking){
        const double ms = (double)duration.count();
        for (Sheep& one : sheep){
            if (one.on_mat){
                continue;
            }
            const double dx = one.x - x;
            const double dy = one.y - y;
            const double distance = std::hypot(dx, dy);
            if (walking && distance < SHY && distance > 1){
                one.dx = dx / distance;
                one.dy = dy / distance;
                one.roll_ms = ROLL_MS;
            }
            one.hop_ms -= ms;
            if (one.hop_ms < 0){
                one.hop_ms = between(3000, 9000);
                move(one, between(-60, 60), between(-60, 60));
            }
            const double rolled = std::min(ms, one.roll_ms);
            one.roll_ms -= rolled;
            move(one, one.dx * rolled * ROLL_SPEED, one.dy * rolled * ROLL_SPEED);
        }
        //  Two of them do not fit in one place.
        for (Sheep& one : sheep){
            for (Sheep& other : sheep){
                const double dx = other.x - one.x;
                const double dy = other.y - one.y;
                const double distance = std::hypot(dx, dy);
                if (&one != &other && !one.on_mat && !other.on_mat && distance < 2 * WOOLOO_RADIUS){
                    const double push = (2 * WOOLOO_RADIUS - distance) / 2;
                    move(other, distance > 1 ? dx / distance * push : push, distance > 1 ? dy / distance * push : 0);
                }
            }
        }

        if (m_setup.yamper && !fallen && driven_off < 4 && time() - m_last_bark > 50s){
            const auto one = std::find_if(sheep.begin(), sheep.end(), [](const Sheep& item){ return item.on_mat; });
            if (one != sheep.end()){
                *one = {.x = one->x, .y = m_mat - 1500};
                driven_off++;
                m_last_bark = time();
            }
        }
        if (!fallen && on_mat() == WOOLOO && showing == Showing::WORLD){
            fallen = true;
            m_scene_end = time() + 3s;
            showing = Showing::UNKNOWN;
        }
        if (fallen && showing == Showing::UNKNOWN && time() > m_scene_end){
            showing = Showing::WORLD;
        }
    }

    //  In the frame. Not at its place: the camera stops just before a wall.
    double row_of(double at_y) const{
        const double away = std::max(CAMERA_DISTANCE + at_y - y, 1.);
        return HORIZON + (PLAYER_ROW - HORIZON) * CAMERA_DISTANCE / away;
    }
    static double scale_at(double row){
        return PX_PER_MS * (row - HORIZON) / (PLAYER_ROW - HORIZON);
    }
    double column_of(double at_x, double row) const{
        return 960 + (at_x - std::clamp(x, 200., m_width - 200)) * scale_at(row);
    }

    struct Box{
        double left, top, right, bottom;
    };
    //  Wooloo that touch are one blob.
    std::vector<Box> blobs() const{
        std::vector<Box> ret;
        for (const Sheep& one : sheep){
            const double row = row_of(one.y);
            const double column = column_of(one.x, row);
            const double half = WOOLOO_RADIUS * scale_at(row);
            Box box{column - half, row - half, column + half, row + half};
            if (box.right <= 0 || box.left >= 1920 || row <= TOP_STRIP || box.top >= 1080){
                continue;
            }
            for (size_t c = 0; c < ret.size();){
                const Box& other = ret[c];
                if (box.left < other.right && other.left < box.right && box.top < other.bottom && other.top < box.bottom){
                    box = {
                        std::min(box.left, other.left), std::min(box.top, other.top),
                        std::max(box.right, other.right), std::max(box.bottom, other.bottom),
                    };
                    ret.erase(ret.begin() + (std::ptrdiff_t)c);
                    c = 0;
                }else{
                    c++;
                }
            }
            ret.push_back(box);
        }
        return ret;
    }

    StoryPenLook look() const{
        StoryPenLook ret;
        ret.falling = showing == Showing::UNKNOWN && !m_setup.missed_scene;
        if (showing != Showing::WORLD){
            return ret;
        }
        ret.on_field = true;
        ret.player = StoryPoint{column_of(x, PLAYER_ROW), PLAYER_ROW};

        const double mat_row = row_of(m_mat);
        for (Box box : blobs()){
            box = {std::max(box.left, 0.), std::max(box.top, TOP_STRIP), std::min(box.right, 1920.), std::min(box.bottom, 1080.)};
            StoryWool wool{
                .x = (box.left + box.right) / 2, .y = (box.top + box.bottom) / 2,
                .area = (box.right - box.left) * (box.bottom - box.top),
                .radius = std::max(box.right - box.left, box.bottom - box.top) / 2,
            };
            const bool at_side = box.left <= 0 || box.right >= 1920;
            wool.cut = at_side || box.bottom >= 1080;
            wool.cut_below = wool.cut && !at_side;
            if (mat_row >= TOP_STRIP && wool.y <= mat_row){
                ret.landed++;
            }else{
                ret.wool.push_back(wool);
            }
        }
        std::sort(ret.wool.begin(), ret.wool.end(), [](const StoryWool& a, const StoryWool& b){ return a.y < b.y; });

        const double mat_top = row_of(m_mat + MAT_DEPTH);
        ret.mat_near = 250 <= mat_top && mat_top < PLAYER_ROW;
        ret.mat_behind = m_setup.last_mat && row_of(SOUTH_WALL) <= 1080 && y > SOUTH_WALL + 100;
        if (!fallen){
            ret.bales = mat_top >= TOP_STRIP;
            ret.bales_far = !ret.bales;
        }
        return ret;
    }
    //  Beside the mat, and too small to read from the south end.
    std::optional<StoryWoolooCount> read_board() const{
        return m_setup.board && showing == Showing::WORLD && row_of(m_mat) >= 150
            ? std::optional<StoryWoolooCount>(StoryWoolooCount{on_mat(), WOOLOO})
            : std::nullopt;
    }

    const PenSetup m_setup;
    const double m_width;
    //  Its south edge.
    const double m_mat;
    const double m_middle;
    std::mt19937 m_random;
    Milliseconds m_last_bark = 0ms;
    Milliseconds m_scene_end = 0ms;
};

//  Ten flocks. The herd goes to and fro between two Wooloo that are about as near,
//  so a few of the pens may take more steps than it has. (Which ones differs per
//  compiler: the last digit of a sine is enough.) But a pen is never called done
//  with some of them left.
UnitTestResult check_pen(const PenSetup& setup, CancellableScope& scope){
    constexpr uint32_t PENS = 10;
    constexpr size_t ENOUGH = 7;
    size_t done = 0;
    std::string failures;
    for (uint32_t seed = 1; seed <= PENS; seed++){
        RollingPen pen(scope, setup, seed);
        const StoryResult result = pen.herd();
        const std::string end = std::format(
            "seed {}: {}, {} on the mat after {:.0f} s. ", seed, text_of(result), pen.on_mat(), pen.seconds()
        );
        if (result){
            if (code_of(result) != "herd_out_of_steps" && code_of(result) != "herd_stalled"){
                return end;
            }
            failures += end;
            continue;
        }
        const bool fell = pen.lines.back().starts_with("Herd: the bales fell after ");
        if (pen.on_mat() != RollingPen::WOOLOO || fell == setup.missed_scene || pen.seconds() > 600){
            return end + pen.lines.back();
        }
        if (setup.trainer && lines_with(pen, "Wooloo: a battle or a text.") != 1){
            return end + "The trainer did not see the player.";
        }
        if (setup.yamper && pen.driven_off == 0){
            return end + "The Yamper did nothing.";
        }
        if ((lines_with(pen, " of 20 are on the mat.") > 0) != setup.board){
            return end + "The board.";
        }
        done++;
    }
    return done >= ENOUGH ? UnitTestResult(true) : UnitTestResult(std::format("{} of {} pens. {}", done, PENS, failures));
}
const std::vector<PenSetup>& pens(){
    static const std::vector<PenSetup> ret{
        {.name = "with a board"},
        {.name = "without a board", .board = false},
        {.name = "scattered", .scattered = true},
        {.name = "scattered, with the last pen's mat", .scattered = true, .last_mat = true},
        {.name = "the east side", .east_side = true, .last_mat = true},
        {.name = "the east side without a board", .board = false, .east_side = true, .last_mat = true},
        {.name = "a trainer", .trainer = true},
        {.name = "a trainer on the east side", .board = false, .east_side = true, .trainer = true},
        {.name = "a Yamper", .last_mat = true, .yamper = true},
        {.name = "the scene is missed", .missed_scene = true},
        {.name = "the scene is missed, without a board", .board = false, .missed_scene = true},
    };
    return ret;
}


}   //  namespace


void add_tests_AutoStoryWooloo(UnitTestDatabase& database){
    database.add<Test>("Wooloo: moves", check_moves);
    database.add<Test>("Wooloo: all moves", check_all_moves);
    database.add<Test>("Wooloo: pushes to the east", check_push_east);
    database.add<Test>("Wooloo: which one", check_targets);
    database.add<Test>("Wooloo: an empty pen", check_empty_pen);
    database.add<Test>("Wooloo: wool on the way", check_wool_on_the_way);
    database.add<Test>("Wooloo: walks without an end", check_goals_give_up);
    database.add<Test>("Wooloo: back to the start row", check_back_to_the_start_row);
    database.add<Test>("Wooloo: the lanes of the east side", check_east_side);
    database.add<Test>("Wooloo: a trainer", check_trainer);
    database.add<Test>("Wooloo: no field", check_no_field);
    database.add<Test>("Wooloo: what is no wool", check_no_wool);
    database.add<Test>("Wooloo: no progress", check_no_progress);
    database.add<Test>("Wooloo: the time limit", check_time_limit);
    database.add<Test>("Wooloo: holds", check_holds);
    database.add<Test>("Wooloo: the bales", check_bales);
    database.add<Test>("Wooloo: the bales do not show", check_bales_unseen);
    database.add<Test>("Wooloo: the board", check_board);
    database.add<Test>("Wooloo: a search", check_search);
    database.add<Test>("Wooloo: a board that stays the same", check_stale_board);
    for (const PenSetup& setup : pens()){
        database.add<Test>("Wooloo: a pen: " + setup.name, [&setup](CancellableScope& scope){ return check_pen(setup, scope); });
    }
}



}
}
}
