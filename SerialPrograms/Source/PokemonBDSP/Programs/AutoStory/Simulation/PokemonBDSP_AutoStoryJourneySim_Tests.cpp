/*  BDSP AutoStory - Journey simulation tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The checkpoints from 02.01 to 09.04 on the simulated game
 *  (PokemonBDSP_AutoStorySimJourney.cpp): each without a fault, and each with a
 *  few faults put in. Up to 01.11 the fault sweeps do this, far more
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
    std::function<void(SimWorldKnobs& knobs)> put;
    //  In the middle of the row, by how many fades it has without it.
    bool misses_fade = false;
};
const std::vector<JourneyFault>& journey_faults(){
    static const std::vector<JourneyFault> FAULTS{
        {"no fault", nullptr},
        {"a wild battle every 9 tiles of grass", [](SimWorldKnobs& knobs){
            knobs.grass.every = 9;
        }},
        {"trainers see a tile further", [](SimWorldKnobs& knobs){
            knobs.trainers_see_further = 1;
        }},
        {"one fade missed", nullptr, true},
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
        SimMisses misses;
        SimWorldKnobs knobs;
        if (m_fault.put){
            m_fault.put(knobs);
        }
        if (m_fault.misses_fade){
            SimExecutor clean(logger);
            if (!run_rows_on(clean, logger, {.from = m_row, .to = m_row}).completed){
                return "fails without the fault as well.";
            }
            misses.fade = clean.misses().fades / 2;
        }
        SimExecutor executor(logger, misses, knobs);
        const SimRunReport report = run_rows_on(executor, logger, {.from = m_row, .to = m_row});
        const SimRun& run = executor.result();
        //  A door without a banner behind it may stop the row there and then, never later.
        const bool at_once = !run.missed_step.empty() && run.failed_step == run.missed_step;
        return report.completed || at_once ? UnitTestResult(true)
            : UnitTestResult(std::format("stopped in {}: {}", report.failed_event, executor.result().error));
    }

private:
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
            if (row.id >= FIRST_ROW){
                database.add<Test_AutoStoryJourneySim>(row, fault);
            }
        }
    }
}



}
}
}
