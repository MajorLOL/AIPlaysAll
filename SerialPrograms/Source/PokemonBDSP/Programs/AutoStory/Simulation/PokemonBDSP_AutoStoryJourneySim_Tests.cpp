/*  BDSP AutoStory - Journey simulation tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The checkpoints from 02.01 to 09.04 on the simulated game
 *  (PokemonBDSP_AutoStorySimJourney.cpp): each without a fault, and each with a
 *  few faults put in; one fault at a time, and every fade, with PA_FULL_SWEEPS=1
 *  in the environment. Up to 01.11 the fault sweeps do this, far more
 *  thoroughly.
 *
 */

#include <algorithm>
#include <format>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Time.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Pokemon/Navigation/Simulation/Pokemon_SimSweep.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryMaps.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStorySinnoh.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryWalkRules.h"
#include "PokemonBDSP/Programs/AutoStory/PokemonBDSP_AutoStoryPlaces.h"
#include "PokemonBDSP/Programs/AutoStory/PokemonBDSP_AutoStoryTable.h"
#include "PokemonBDSP_AutoStoryJourneySim_Tests.h"
#include "PokemonBDSP_AutoStorySim.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using Pokemon::GridPose;
using Pokemon::TilePos;


namespace{

const char FIRST_ROW[] = "02.01";
const char LAST_ROW[] = "09.04";


//  Every ground can be built, and the player can stand where its step begins and ends.
UnitTestResult test_grounds(Logger& logger){
    size_t grounds = 0;
    size_t rows = 0;
    std::string last;
    for (const StoryCheckpoint& row : story_checkpoints()){
        if (sinnoh_row(row.id) != (row.id >= FIRST_ROW)){
            return row.id + ": the index should have the rows from " + FIRST_ROW + " on, and no other.";
        }
        last = row.id;
        rows += sinnoh_row(row.id) ? 1 : 0;
        GridPose at = row.start ? *row.start : GridPose{};
        for (size_t c = 0; c < row.steps.size(); c++){
            const BdspStep& step = row.steps[c];
            const GridPose* target = step.action == "route" ? &std::get<RouteStepArgs>(step.args).target : nullptr;
            if (const SinnohGround* ground = sinnoh_ground(row.id, c)){
                grounds++;
                for (const GridPose* pose : {const_cast<const GridPose*>(&at), target}){
                    for (size_t i = 0; pose != nullptr && i < pose->tiles.size(); i++){
                        if (!standable(ground->world(), ground->to_world(pose->map, pose->tiles[i]))){
                            return std::format("{} {}: nobody can stand on {}.", row.id, step.name, format_grid_pose(*pose));
                        }
                    }
                }
            }else if (target != nullptr && sinnoh_row(row.id)){
                return std::format("{} {}: a walk without a ground.", row.id, step.name);
            }
            if (target != nullptr || step.pose_after){
                at = target != nullptr ? *target : *step.pose_after;
            }
        }
    }
    logger.log(std::format("{} checkpoints, {} steps with a ground.", rows, grounds));
    return last == LAST_ROW ? UnitTestResult(true) : UnitTestResult(std::format("The story ends with {}.", last));
}

//  Two edges and a hole on a map of 3 by 3, cut out of a larger one.
UnitTestResult test_edges(Logger&){
    using Pokemon::Direction;
    Pokemon::MapData map;
    map.tiles = Pokemon::Grid<Pokemon::TileKind>{3, 3, std::vector<Pokemon::TileKind>(9, Pokemon::TileKind::OPEN)};
    Pokemon::cell_at({2, 0}, map.tiles) = Pokemon::TileKind::OUTSIDE;
    StoryWorld world;
    world.add("Cut", map, {40, 30}, {8, 6});
    world.set_edge({0, 0}, Direction::SOUTH, StoryWorld::Edge::WALL);
    world.set_edge({1, 1}, Direction::EAST, StoryWorld::Edge::KEEP_OFF);
    //  Another map to the north west moves all tiles by (3, 2).
    world.add("Other", map, {37, 28});
    const auto expect = [&](const TilePos& pos, Direction direction, bool steps, bool wall){
        return step(world, pos, direction).has_value() == steps && at_wall(world, pos, direction) == wall;
    };
    if (world.to_world("Cut", {8, 6}) != TilePos{3, 2} || world.to_local({4, 3})->pos != TilePos{9, 7}){
        return "a cut map does not keep its tiles.";
    }
    if (world.tile({5, 2}) || world.to_local({5, 2})){
        return "OUTSIDE is on the map.";
    }
    if (!expect({3, 2}, Direction::SOUTH, false, true) || !expect({3, 3}, Direction::NORTH, true, false)){
        return "an edge that is a wall should stop the player there, and only that way.";
    }
    if (!expect({4, 3}, Direction::EAST, false, false)){
        return "an edge to keep off should be neither a step nor a wall.";
    }
    return true;
}


struct JourneyFault{
    std::string name;
    std::function<void(SimWorldKnobs& knobs)> put = nullptr;
    //  One fade is not seen: the middle one, all of them in turn in a full sweep.
    bool misses_fade = false;
    //  Only in a full sweep (PA_FULL_SWEEPS=1).
    bool full_sweep = false;
};
const std::vector<JourneyFault>& journey_faults(){
    static const std::vector<JourneyFault> FAULTS{
        {.name = "one fade missed", .misses_fade = true},
        {.name = "wild battles, trainers who see a tile further and people walking about", .put = [](SimWorldKnobs& knobs){
            knobs.grass.every = 9;
            knobs.trainers_see_further = 1;
            knobs.wander_seed = 1;
        }},
        {.name = "a wild battle every 9 tiles of grass", .put = [](SimWorldKnobs& knobs){
            knobs.grass.every = 9;
        }, .full_sweep = true},
        {.name = "trainers see a tile further", .put = [](SimWorldKnobs& knobs){
            knobs.trainers_see_further = 1;
        }, .full_sweep = true},
        {.name = "people walking about", .put = [](SimWorldKnobs& knobs){
            knobs.wander_seed = 2;
        }, .full_sweep = true},
        {.name = "people walking about otherwise", .put = [](SimWorldKnobs& knobs){
            knobs.wander_seed = 3;
        }, .full_sweep = true},
    };
    return FAULTS;
}

class Test_AutoStoryJourneySim : public UnitTest{
public:
    Test_AutoStoryJourneySim(const StoryCheckpoint& row, const JourneyFault& fault)
        : UnitTest(std::format("PokemonBDSP::AutoStory - Journey: {}, {}", row.id, fault.name))
        , m_row(row.id)
        , m_fault(fault)
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        if (!m_fault.misses_fade){
            return run_with(logger, {});
        }
        SimExecutor clean(logger);
        const SimRunReport report = run_rows_on(clean, logger, {.from = m_row, .to = m_row});
        if (!report.completed){
            return std::format("without a fault, stopped in {}: {}", report.failed_event, clean.result().error);
        }
        const size_t fades = clean.misses().fades;
        const bool all = Pokemon::full_sweeps();
        for (size_t fade = all ? 0 : fades / 2; fade < fades; fade += all ? 1 : fades){
            const UnitTestResult result = run_with(logger, {.fade = fade});
            if (result.result == UnitTestResult::FAILED){
                return std::format("fade {}: {}", fade + 1, result.message);
            }
        }
        return true;
    }

private:
    UnitTestResult run_with(Logger& logger, const SimMisses& misses) const{
        SimWorldKnobs knobs;
        if (m_fault.put){
            m_fault.put(knobs);
        }
        SimExecutor executor(logger, misses, knobs);
        const SimRunReport report = run_rows_on(executor, logger, {.from = m_row, .to = m_row});
        const SimRun& run = executor.result();
        //  A scene whose way out was not seen may stop the row there and then, never later.
        const bool at_once = !run.missed_step.empty() && run.failed_step == run.missed_step;
        if (!report.completed && at_once){
            logger.log("Stops at once: " + run.error);
        }
        return report.completed || at_once ? UnitTestResult(true)
            : UnitTestResult(std::format("stopped in {}: {}", report.failed_event, run.error));
    }

    std::string m_row;
    const JourneyFault& m_fault;
};

//  All of it in one go: each checkpoint starts where the one before it ended.
UnitTestResult test_whole_journey(Logger& logger){
    SimExecutor executor(logger);
    const SimRunReport report = run_rows_on(executor, logger, {.from = std::nullopt, .to = LAST_ROW});
    return report.completed ? UnitTestResult(true)
        : UnitTestResult(std::format("stopped in {} {}: {}", report.failed_checkpoint, report.failed_event, executor.result().error));
}

struct JourneyCase{
    std::string name;
    UnitTestResult (*run)(Logger& logger);
};
const JourneyCase JOURNEY_CASES[] = {
    {"edges between tiles", test_edges},
    {"the grounds of the walks", test_grounds},
    {"from a new game to the Hall of Fame", test_whole_journey},
};

class Test_AutoStoryJourneyCase : public UnitTest{
public:
    explicit Test_AutoStoryJourneyCase(const JourneyCase& item)
        : UnitTest("PokemonBDSP::AutoStory - Journey: " + item.name)
        , m_run(item.run)
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        return m_run(logger);
    }

private:
    UnitTestResult (*m_run)(Logger& logger);
};

}


void add_tests_AutoStory_JourneySim(UnitTestDatabase& database){
    for (const JourneyCase& item : JOURNEY_CASES){
        database.add<Test_AutoStoryJourneyCase>(item);
    }
    for (const StoryCheckpoint& row : story_checkpoints()){
        for (const JourneyFault& fault : journey_faults()){
            if (row.id >= FIRST_ROW && (!fault.full_sweep || Pokemon::full_sweeps())){
                database.add<Test_AutoStoryJourneySim>(row, fault);
            }
        }
    }
}



}
}
}
