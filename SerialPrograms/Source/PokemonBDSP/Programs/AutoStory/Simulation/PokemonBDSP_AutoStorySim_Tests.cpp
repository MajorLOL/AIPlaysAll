/*  BDSP AutoStory Story Sim Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Pokemon/AutoStory/Types/Pokemon_GridPose.h"
#include "Pokemon/Navigation/Simulation/Pokemon_SimSweep.h"
#include "PokemonBDSP/Programs/AutoStory/Actions/PokemonBDSP_AutoStoryEvents.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryCoordEvents.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryMaps.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryWalkRules.h"
#include "PokemonBDSP/Programs/AutoStory/PokemonBDSP_AutoStoryCheckpoint.h"
#include "PokemonBDSP/Programs/AutoStory/PokemonBDSP_AutoStoryPlaces.h"
#include "PokemonBDSP/Programs/AutoStory/PokemonBDSP_AutoStoryStepIO.h"
#include "PokemonBDSP/Programs/AutoStory/PokemonBDSP_AutoStoryTable.h"
#include "PokemonBDSP/Programs/AutoStory/PokemonBDSP_AutoStoryWalkSteps.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryRouteWalk.h"
#include "PokemonBDSP_AutoStoryGridSim.h"
#include "PokemonBDSP_AutoStoryLegTrace_Tests.h"
#include "PokemonBDSP_AutoStoryLegacySteps.h"
#include "PokemonBDSP_AutoStorySim.h"
#include "PokemonBDSP_AutoStorySim_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{
using namespace detail;

namespace{

using namespace std::chrono_literals;
using Pokemon::Direction;
using Pokemon::GridPose;
using Pokemon::TilePos;

UnitTestResult run_exit_test(Logger& logger, const std::string& row_id, const BdspStep& old_step, const SimMisses& misses, const GridPose& overshoot){
    SimExecutor executor(logger, misses);
    const std::vector<StoryCheckpoint> rows = table_with(row_id, old_step);
    run_rows_on(executor, logger, {.from = row_id, .to = row_id}, rows);
    const SimRun& run = executor.result();
    logger.log(std::format("The old {}: {}, ended on {}.", old_step.name, run.error, end_of(run)));
    if (run.failed_step != row_id + " " + old_step.name || !ends_on(run, overshoot)){
        return std::format("the old {} should end on {} and fail there; it ended on {}: {}",
            old_step.name, format_grid_pose(overshoot), end_of(run), run.error.empty() ? "no failure" : run.error);
    }
    SimExecutor clean(logger);
    if (!run_rows_on(clean, logger, {.from = row_id, .to = row_id}).completed){
        return "the table's row fails without misses: " + clean.result().error;
    }
    std::vector<SimMisses> runs;
    for (size_t i = 0; i < clean.misses().fades; i++){
        runs.push_back({.fade = i, .banner = std::nullopt});
    }
    for (size_t i = 0; i < clean.misses().banners; i++){
        runs.push_back({.fade = std::nullopt, .banner = i});
    }
    for (const SimMisses& m : runs){
        SimExecutor sim(logger, m);
        run_rows_on(sim, logger, {.from = row_id, .to = row_id});
        if (ends_on(sim.result(), overshoot)){
            return std::format("the table's {} ended on {} with a miss in {}.", old_step.name, end_of(sim.result()),
                sim.result().missed_step);
        }
    }
    return true;
}

UnitTestResult test_coord_events(Logger&){
    for (const auto& [map, json] : bdsp_map_json()){
        const StoryWorld* world = story_plan_world(map, map);
        for (const CoordEvent& event : world == nullptr ? std::vector<CoordEvent>{} : story_coord_events(map)){
            const auto open = [&](const TilePos& pos){
                const TilePos tile = story_to_world(*world, map, pos);
                return standable(*world, tile) || world->tile(tile) == Pokemon::TileKind::DOOR;
            };
            if (!std::ranges::any_of(event.tiles, open)){
                return std::format("{} {}: no tile is open ground or a door.", map, event.name);
            }
        }
    }
    const size_t armed = story_triggers().size();
    return armed == story_vars().size() ? UnitTestResult(true)
        : UnitTestResult(std::format("Expected {} coord events armed by the story's variables, found {}.", story_vars().size(), armed));
}

std::string miss(Logger& logger, const SimRun& clean, bool fade, size_t index){
    size_t k = 0;
    while (k + 1 < clean.rows.size() && (fade ? clean.rows[k + 1].fades : clean.rows[k + 1].banners) <= index){
        k++;
    }
    const SimRun::RowStart& start = clean.rows[k];
    SimMisses misses;
    (fade ? misses.fade : misses.banner) = index - (fade ? start.fades : start.banners);
    SimExecutor executor(logger, misses);
    const SimRunReport report = run_rows_on(executor, logger,
        {.from = start.row, .to = clean.rows[std::min(k + 1, clean.rows.size() - 1)].row});
    const SimRun& run = executor.result();
    const std::string what = std::format("{} {}", fade ? "fade" : "banner", index);
    logger.log(std::format("Missed {} in {}: {}.", what, run.missed_step,
        report.completed ? "got over it" : "stopped in " + run.failed_step + ": " + run.error));
    if (report.completed || run.failed_step == run.missed_step){
        return "";
    }
    return std::format("{} missed in {}, failed later in {}: {}", what, run.missed_step, run.failed_step, run.error);
}

//  That a row gets over each miss is in the SimFailureCases tests; this one
//  is about what comes after it, on a spread of them (all: PA_FULL_SWEEPS=1).
constexpr size_t FADES_MISSED = 16;
constexpr size_t BANNERS_MISSED = 12;

UnitTestResult test_story_sim_misses(Logger& logger){
    SimRunRange range{.from = "00.00", .to = "01.11"};
    SimExecutor clean(logger);
    if (!run_rows_on(clean, logger, range).completed){
        return "the run fails without misses: " + clean.result().error;
    }
    logger.log(std::format("{} fades and {} banners to miss.", clean.misses().fades, clean.misses().banners));
    std::vector<std::string> unseen;
    const auto miss_some = [&](bool fade, size_t count, size_t most){
        for (size_t i : Pokemon::swept_indexes(count, most)){
            const std::string line = miss(logger, clean.result(), fade, i);
            if (!line.empty()){
                unseen.push_back(line);
            }
        }
    };
    miss_some(true, clean.misses().fades, FADES_MISSED);
    miss_some(false, clean.misses().banners, BANNERS_MISSED);
    std::string out = "Misses that went unseen:";
    for (const std::string& line : unseen){
        out += "\n  " + line;
    }
    return unseen.empty() ? UnitTestResult(true) : UnitTestResult(out);
}

UnitTestResult test_dialog_between_steps(Logger& logger){
    const SimRunRange range{.from = "00.00", .to = "01.11"};
    const auto always = [](const std::string&, const std::string&){
        return true;
    };
    SimExecutor cleared(logger, {}, {.dialog_before = always});
    if (!run_rows_on(cleared, logger, range).completed){
        return "A dialog before every step, cleared: " + cleared.result().error;
    }
    SimExecutor left(logger, {}, {.dialog_before = always, .clear_interrupts = false});
    run_rows_on(left, logger, range);
    if (left.result().error.find(" dialog: ") == std::string::npos){
        return "Expected a dialog left up to stop a walk, got: " + left.result().error;
    }
    return true;
}

UnitTestResult test_story_sim_whole_table(Logger& logger){
    return run_rows(logger, {.from = "00.00", .to = "01.11"});
}

UnitTestResult test_story_sim_each_row(Logger& logger){
    for (const StoryCheckpoint& row : story_checkpoints()){
        const auto res = run_rows(logger, {.from = row.id, .to = row.id});
        if (res.result != UnitTestResult::PASSED){
            return std::format("Row {} failed: {}", row.id, res.message);
        }
    }
    return true;
}

UnitTestResult test_exit_gate(Logger& logger){
    return run_exit_test(logger, "01.05", r75_old_gate_exit(), SimMisses{}, r75_pond_pocket());
}

UnitTestResult test_exit_ravaged_path(Logger& logger){
    return run_exit_test(logger, "01.09", r81_old_cave_exit(), SimMisses{.fade = 0, .banner = std::nullopt}, r81_below_the_mouth());
}

UnitTestResult test_tap_through_already(Logger& logger, bool banner){
    const std::vector<StoryCheckpoint> rows = table_with("01.05", old_tap_into_the_gate());
    SimExecutor clean(logger);
    run_rows_on(clean, logger, {.from = "01.05", .to = "01.05"}, rows);
    SimExecutor through(logger, {.fade = {}, .banner = {}, .through = 1, .through_banner = banner});
    run_rows_on(through, logger, {.from = "01.05", .to = "01.05"}, rows);
    const SimRun& run = through.result();
    const std::optional<TilePos> at = run.world ? story_to_local(*run.world, "OreburghGate", run.end) : std::nullopt;
    const bool passed = banner
        ? run.error.empty() && through.misses().fades + 1 == clean.misses().fades
        : run.failed_step == "01.05 into_oreburgh_gate" && at && at->y == 22 && at->x >= 21;
    return passed ? UnitTestResult(true) : UnitTestResult(std::format("failed in '{}' on {} after {} fades (clean {}): {}",
        run.failed_step, end_of(run), through.misses().fades, clean.misses().fades, run.error.empty() ? "no failure" : run.error));
}

UnitTestResult test_story_sim_step_failure(Logger& logger, const std::string& row, const BdspStep& old_step, const std::string& expected_failed_step, const std::string& expected_error){
    SimExecutor executor(logger);
    const std::vector<StoryCheckpoint> rows = table_with(row, old_step);
    run_rows_on(executor, logger, {.from = row, .to = row}, rows);
    const SimRun& run = executor.result();
    if (run.failed_step != expected_failed_step || run.error.find(expected_error) == std::string::npos){
        return std::format("expected old {} to fail at '{}' with '{}', but got failed_step='{}', error='{}'.",
            old_step.name, expected_failed_step, expected_error, run.failed_step, run.error);
    }
    return true;
}

UnitTestResult test_heal_fade_unseen(Logger& logger){
    SimExecutor clean(logger);
    run_rows_on(clean, logger, {.from = "01.03", .to = "01.03"});
    for (size_t i = 0; i < clean.misses().fades; i++){
        SimExecutor sim(logger, {.fade = i, .banner = {}});
        run_rows_on(sim, logger, {.from = "01.03", .to = "01.03"});
        const SimRun& run = sim.result();
        if (run.missed_step == "01.03 heal_oreburgh"){
            return run.error.empty() ? UnitTestResult(true) : UnitTestResult(std::format("failed in '{}': {}", run.failed_step, run.error));
        }
    }
    return "no fade in 01.03 heal_oreburgh to miss: the heal never ran into its door.";
}

UnitTestResult test_sim_fade_frames(Logger&){
    struct FadeCase{
        std::string_view name;
        bool door;
        double floor;
        double fade;
        bool hold_seen;
        WarpFade seen;
    };
    const std::vector<FadeCase> cases{
        {"a door's black", true, SIM_FLOOR, SIM_DOOR_FADE, true, WarpFade::BLACK},
        {"a door's black, its hold unseen", true, SIM_FLOOR, SIM_DOOR_FADE, false, WarpFade::BLACK},
        {"a tap into a door's black", false, SIM_FLOOR, SIM_DOOR_FADE, true, WarpFade::BLACK},
        {"a tap into a door's black, its hold unseen", false, SIM_FLOOR, SIM_DOOR_FADE, false, WarpFade::BLACK},
        {"a tap into a cave mouth's dim fade", false, SIM_FLOOR, SIM_DIM_FADE, true, WarpFade::BLACK},
        {"a tap into a cave mouth's dim fade, its hold unseen", false, SIM_FLOOR, SIM_DIM_FADE, false, WarpFade::BLACK},
        {"a tap into a cave exit's white", false, SIM_FLOOR, SIM_WHITE_FADE, true, WarpFade::WHITE},
        {"a tap into a cave exit's white, its hold unseen", false, SIM_FLOOR, SIM_WHITE_FADE, false, WarpFade::WHITE},
        {"a door's black from the Gate's dim floor (46), its hold unseen", true, 46, SIM_DOOR_FADE, false, WarpFade::BLACK},
        {"a tap from a street at night (88)", false, 88, SIM_DOOR_FADE, true, WarpFade::BLACK},
        {"a tap from a street at night (88), its hold unseen", false, 88, SIM_DOOR_FADE, false, WarpFade::NONE},
    };
    for (const FadeCase& item : cases){
        const WarpFade seen = sim_watch_fade(item.door ? DOOR_FADE_RULE : TAP_FADE_RULE, item.floor, item.fade, item.hold_seen);
        if (seen != item.seen){
            return std::format("{}: saw {}, expected {}.", item.name, warp_fade_name(seen), warp_fade_name(item.seen));
        }
    }
    return true;
}

class StubDoorRouteIO : public RouteIO{
public:
    virtual WalkResult walk_to_wall(const RouteWallWalk&) override{
        return {};
    }
    virtual WalkResult walk_taps(Direction, size_t, const std::string&) override{
        return {};
    }
    virtual void press(const RouteInput&) override{}
    virtual bool dialog_within(Milliseconds, Color) override{
        return false;
    }
    virtual bool holding_against_wall(Direction, const std::string&) override{
        return false;
    }
    virtual void look(const std::function<void(const ImageViewRGB32&)>&) override{}
    virtual void note(const std::string&, RouteNote) override{}
};

class RecordingDoorStepIO : public StoryStepIO{
public:
    RecordingDoorStepIO(WarpSeen seen, std::optional<SettleKind>& recorded)
        : m_seen(std::move(seen))
        , m_recorded(recorded)
    {}
    virtual RouteIO& route() override{
        return m_route;
    }
    virtual void fight(const std::string&) override{}
    virtual void walk_until_stopped(Direction, size_t, const std::string&) override{}
    virtual bool run_until_map(Direction, Milliseconds, const std::string&, const std::string&) override{
        return false;
    }
    virtual WarpSeen run_into_door(Direction, bool, const Pokemon::DoorApproachPlan& plan, const std::string&) override{
        door = plan;
        return m_seen;
    }
    virtual std::optional<size_t> tap_to_banner(Direction, const std::string&, size_t) override{
        return std::nullopt;
    }
    virtual bool settle(Button, const std::string&, SettleKind kind, const std::string&) override{
        m_recorded = kind;
        return false;
    }

    //  The plan of the last run into a door.
    std::optional<Pokemon::DoorApproachPlan> door;

private:
    StubDoorRouteIO m_route;
    WarpSeen m_seen;
    std::optional<SettleKind>& m_recorded;
};

struct DoorSettleCase{
    std::string row;
    std::string step;
    std::string from_map;
    WarpSeen seen;
    SettleKind expected;
};

std::pair<const StoryCheckpoint*, const BdspStep*> find_checkpoint_step(
    const std::string& row_id, const std::string& step_name
){
    for (const StoryCheckpoint& cp : story_checkpoints()){
        if (cp.id != row_id){
            continue;
        }
        for (const BdspStep& step : cp.steps){
            if (step.name == step_name){
                return {&cp, &step};
            }
        }
    }
    return {nullptr, nullptr};
}

std::string check_door_settle_case(const DoorSettleCase& item){
    const auto [cp, step] = find_checkpoint_step(item.row, item.step);
    if (cp == nullptr || step == nullptr){
        return std::format("missing step {} in {}", item.step, item.row);
    }
    std::optional<SettleKind> got;
    RecordingDoorStepIO io(item.seen, got);
    StoryWalkSteps walks(io);
    walks.begin_attempt(cp->id, cp->steps);
    BdspRunState state;
    state.pose = GridPose{.map = item.from_map, .tiles = {{0, 0}}};
    walks.step(state, *step);
    if (got != item.expected){
        return std::format("{} {}: expected SettleKind {}, got {}.",
            item.row, item.step, (int)item.expected, got ? (int)*got : -1);
    }
    return "";
}

UnitTestResult test_door_step_settle_kind(Logger&){
    const WarpSeen faded{.fade = WarpFade::BLACK};
    const std::vector<DoorSettleCase> cases = {
        {"00.01", "down_the_stairs", "PlayerHouse2F", faded, SettleKind::TALK},
        {"00.01", "out_of_the_house", "PlayerHouse1F", faded, SettleKind::DOOR},
        {"00.01", "into_barrys_house", "TwinleafTown", faded, SettleKind::DOOR},
        {"00.01", "up_barrys_stairs", "RivalHouse1F", faded, SettleKind::TALK},
        {"00.01", "down_barrys_stairs", "RivalHouse2F", faded, SettleKind::DOOR},
        {"00.01", "out_of_barrys_house", "RivalHouse1F", faded, SettleKind::DOOR},
        {"00.03", "out_of_the_house_again", "PlayerHouse1F", faded, SettleKind::DOOR},
        {"00.04", "out_of_the_lab", "RowansLab", faded, SettleKind::TALK},
        {"00.04", "into_the_house", "TwinleafTown", faded, SettleKind::DOOR},
        {"00.05", "into_the_school", "JubilifeCity", faded, SettleKind::DOOR},
        {"00.05", "out_of_the_school", "TrainersSchool", faded, SettleKind::DOOR},
        {"01.03", "into_the_mine", "OreburghCity", faded, SettleKind::DOOR},
        {"01.03", "into_the_coal_room", "OreburghMineB1F", faded, SettleKind::DOOR},
        {"01.03", "into_the_coal_room", "OreburghMineB1F", {}, SettleKind::AFTER_WARP},
        {"01.03", "up_to_the_hall", "OreburghMine", faded, SettleKind::DOOR},
        {"01.03", "out_of_the_mine", "OreburghMineB1F", faded, SettleKind::DOOR},
        {"01.03", "out_of_the_mine", "OreburghMineB1F", {}, SettleKind::AFTER_WARP},
        {"01.05", "into_oreburgh_gate", "OreburghCity", faded, SettleKind::DOOR},
    };
    for (const DoorSettleCase& item : cases){
        const std::string err = check_door_settle_case(item);
        if (!err.empty()){
            return err;
        }
    }
    return true;
}

//  A door step out of a map with no story map (an interior) holds the
//  D-pad for its declared door_tiles, not the 12 s fallback that ran on a
//  tile past the Trainers' School's door onto (40, 42) (lab-B 2026-11-22).
UnitTestResult test_unmapped_exit_bounded(Logger&){
    const auto [cp, step] = find_checkpoint_step("00.05", "out_of_the_school");
    if (cp == nullptr || step == nullptr){
        return "missing step out_of_the_school in 00.05";
    }
    const size_t door_tiles = std::get<StepMoveArgs>(step->args).door_tiles;
    if (door_tiles == 0){
        return "00.05 out_of_the_school declares no door_tiles.";
    }
    std::optional<SettleKind> settled;
    RecordingDoorStepIO io(WarpSeen{.fade = WarpFade::BLACK}, settled);
    StoryWalkSteps walks(io);
    walks.begin_attempt(cp->id, cp->steps);
    BdspRunState state;
    state.pose = GridPose{.map = "TrainersSchool", .tiles = {}};
    walks.step(state, *step);
    const Pokemon::DoorApproachPlan expected = bdsp_door_approach_plan({door_tiles}, Direction::SOUTH, {.can_run = true});
    if (!io.door || *io.door != expected || io.door->drive_hold >= Pokemon::DoorApproachTiming().fallback_timeout){
        return std::format("drive {} ms, expected {} ms for {} tiles.",
            io.door ? io.door->drive_hold.count() : -1, expected.drive_hold.count(), door_tiles);
    }
    return true;
}

//  talk_to_wanderer()'s wall below the row: 2 tiles below mart_clown's
//  row, onto the Center's planter at (55, 37); none close below
//  company_clown's (15, 19), nor from tiles we are unsure of.
UnitTestResult test_wanderer_row_anchor(Logger&){
    const std::optional<size_t> mart = wanderer_row_anchor(GridPose{.map = "JubilifeCity", .tiles = {{55, 34}}});
    if (mart != std::optional<size_t>(2)){
        return std::format("below mart_clown: {} tiles, expected 2.", mart ? (int)*mart : -1);
    }
    if (wanderer_row_anchor(GridPose{.map = "JubilifeCity", .tiles = {{15, 19}}})){
        return "below company_clown: expected no wall close below.";
    }
    if (wanderer_row_anchor(GridPose{.map = "JubilifeCity", .tiles = {{55, 34}, {55, 35}}})){
        return "two possible tiles: expected no anchor.";
    }
    return true;
}

struct AutoStoryStorySimCase{
    struct Input{
        std::function<UnitTestResult(Logger&)> body;
    };
    struct Expectation{
    };
    std::string name;
    Input input;
    Expectation expectation;
};

class Test_AutoStoryStorySim : public UnitTest{
public:
    explicit Test_AutoStoryStorySim(AutoStoryStorySimCase test_case)
        : UnitTest("PokemonBDSP::AutoStory - Story sim: " + test_case.name)
        , m_case(std::move(test_case))
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        try{
            return m_case.input.body(logger);
        }catch (Exception& e){
            return std::string(e.name()) + ": " + e.message();
        }
    }

private:
    AutoStoryStorySimCase m_case;
};

UnitTestResult test_mine_dark_frame_not_mouth(Logger& logger){
    SimExecutor executor(logger, {.fade = {}, .banner = {}, .dark = 1});
    run_rows_on(executor, logger, {.from = "01.03", .to = "01.03"});
    const SimRun& run = executor.result();
    return run.missed_step == "01.03 into_the_coal_room" && run.error.empty() ? UnitTestResult(true)
        : UnitTestResult(std::format("dark in '{}', failed in '{}': {}", run.missed_step, run.failed_step, run.error));
}

UnitTestResult test_mine_hall_19_south(Logger& logger){
    return test_story_sim_step_failure(logger, "01.03", old_mine_hall_19("into_the_coal_room", Direction::SOUTH), "01.03 south_to_the_rock", "warp instead of a stop.");
}

UnitTestResult test_mine_hall_19_north(Logger& logger){
    return test_story_sim_step_failure(logger, "01.03", old_mine_hall_19("out_of_the_mine", Direction::NORTH), "01.03 north_to_the_centers_wall", "map_mismatch");
}

UnitTestResult test_mine_coal_room_crate_cut(Logger& logger){
    return test_story_sim_step_failure(logger, "01.03", old_coal_room_crate_cut(), "01.03 to_roarks_corner", "short_leg: south 2 moved 1");
}

UnitTestResult test_row_01_02b_barry(Logger& logger){
    return run_rows(logger, {.from = "01.02b", .to = "01.02b"});
}

UnitTestResult test_row_00_04b_fade_in(Logger& logger){
    return run_rows(logger, {.from = "00.04b", .to = "00.04b"});
}

UnitTestResult test_tap_through_banner_up(Logger& logger){
    return test_tap_through_already(logger, true);
}

UnitTestResult test_tap_through_banner_gone(Logger& logger){
    return test_tap_through_already(logger, false);
}

UnitTestResult test_door_late_cancel_overshoot(Logger& logger){
    SimExecutor executor(logger, {}, {.door_cancel_delay = Milliseconds(4000)});
    const SimRunReport report = run_rows_on(executor, logger, {.from = "00.00", .to = "01.11"});
    if (!report.completed){
        return std::format("00.00 to 01.11 failed under 4 s fade-cancel lag at {}: {}",
            executor.result().failed_step, executor.result().error);
    }
    return true;
}

} // namespace

const AutoStoryStorySimCase AUTO_STORY_STORY_SIM_CASES[] = {
    {.name = "the maps' coord events are on open ground or doors", .input = {test_coord_events}, .expectation = {}},
    {.name = "detector misses from 00.00 to 01.11", .input = {test_story_sim_misses}, .expectation = {}},
    {.name = "a warp's fade on the sim's frames, through the door's and the taps' watches", .input = {test_sim_fade_frames}, .expectation = {}},
    {.name = "00.00 to 01.11: the whole table, from the new game to Floaroma", .input = {test_story_sim_whole_table}, .expectation = {}},
    {.name = "each row from 00.00 to 01.11 in isolation", .input = {test_story_sim_each_row}, .expectation = {}},
    {.name = "a dialog pops up before every step from 00.00 to 01.11", .input = {test_dialog_between_steps}, .expectation = {}},
    {.name = "01.02b, Barry's lines, then the Center past his doorstep (lab-B, 2026-11-08)", .input = {test_row_01_02b_barry}, .expectation = {}},
    {.name = "r75, out of the Oreburgh Gate", .input = {test_exit_gate}, .expectation = {}},
    {.name = "r81, out of the Ravaged Path", .input = {test_exit_ravaged_path}, .expectation = {}},
    {.name = "01.05, a tap step begun through the Gate's mouth, its banner up (lab-B, 2026-11-08)", .input = {test_tap_through_banner_up}, .expectation = {}},
    {.name = "01.05, a tap step begun through the Gate's mouth, its banner gone (lab-B, 2026-11-08)", .input = {test_tap_through_banner_gone}, .expectation = {}},
    {.name = "01.03, a dark frame 1.8 s down the mine's entrance hall is not its mouth (lab-B, 2026-11-08)", .input = {test_mine_dark_frame_not_mouth}, .expectation = {}},
    {.name = "01.03, the Center's fade unseen, the heal goes on from the counter (lab-B, 2026-11-08)", .input = {test_heal_fade_unseen}, .expectation = {}},
    {.name = "00.04b, the walk to the nurse waits out the Center's fade-in (lab-B, 2026-11-10)", .input = {test_row_00_04b_fade_in}, .expectation = {}},
    {.name = "01.03, counted 19 taps south leaves player in hall", .input = {test_mine_hall_19_south}, .expectation = {}},
    {.name = "01.03, counted 19 taps north leaves player in hall", .input = {test_mine_hall_19_north}, .expectation = {}},
    {.name = "01.03, cut corner through coal room crate at col 29", .input = {test_mine_coal_room_crate_cut}, .expectation = {}},
    {.name = "plain door steps settle with DOOR while arrival-scene doors keep TALK", .input = {test_door_step_settle_kind}, .expectation = {}},
    {.name = "00.00 to 01.11, delayed fade cancel does not overshoot doors or stairs (lab-B, 2026-11-21)", .input = {test_door_late_cancel_overshoot}, .expectation = {}},
    {.name = "00.05, the run out of the unmapped Trainers' School holds for its door_tiles (lab-B, 2026-11-22)", .input = {test_unmapped_exit_bounded}, .expectation = {}},
    {.name = "00.05b, talk_to_wanderer's wall below mart_clown's row (lab-B, 2026-11-22)", .input = {test_wanderer_row_anchor}, .expectation = {}},
};

void add_tests_AutoStory_StorySim(UnitTestDatabase& database){
    for (const auto& item : AUTO_STORY_STORY_SIM_CASES){
        database.add<Test_AutoStoryStorySim>(item);
    }
    add_tests_AutoStory_LegTrace(database);
}

} // namespace PokemonBDSP
} // namespace NintendoSwitch
} // namespace PokemonAutomation
