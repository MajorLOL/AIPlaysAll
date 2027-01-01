/*  BDSP AutoStory - Story table
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The story from a new game to the Hall of Fame, 00.00 to 09.04, loaded from
 *  the embedded authored plans (StoryData/README.md). Under E9, each checkpoint saves at its
 *  end for the next checkpoint's start (checked against the next row's
 *  saves_in map).
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryTable_H
#define PokemonAutomation_PokemonBDSP_AutoStoryTable_H

#include <string>
#include <string_view>
#include <vector>
#include "PokemonBDSP_AutoStoryCheckpoint.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  Checkpoints 00.00 to 09.04, in order: segment 00 (the intro to the
//  Poketch), segment 01 (Jubilife to Floaroma), and 02 (Floaroma) to 09 (the
//  Pokemon League), which end with a Gym or a place of the story.
const std::vector<StoryCheckpoint>& story_checkpoints();

//  The checkpoints up to 01.11, which are written by hand: their walks are
//  planned on the joined maps. Those after them come from a generator
//  (Tools/SinnohStoryGen), each walk with its own ground, and have their own
//  tests (Simulation/PokemonBDSP_AutoStoryJourneySim_Tests.cpp).
const std::vector<StoryCheckpoint>& hand_written_checkpoints();

//  Mom gives the Running Shoes in this row's step: from then on, B held
//  with the D-pad runs (r24, r27).
inline constexpr std::string_view RUNNING_SHOES_ROW = "00.03";
//  Story step name in which Mom gives the Running Shoes.
inline constexpr std::string_view RUNNING_SHOES_STEP = "rowan_and_dawn";

//  00.01 ends at the Verity Lakefront (17, 14) facing north, where 00.02 and
//  Starter RNG (Start point: Verity Lakefront) start.
inline constexpr std::string_view STARTER_RNG_HANDOFF_ROW = "00.01";

//  An RNG program the user may run part-way through the story.
enum class StoryHandoff{
    NONE,
    //  The run stops after 00.01 saves at the Verity Lakefront (17, 14),
    //  facing Lake Verity's entrance, where Starter RNG starts.
    STARTER_RNG,
};

//  What a run from table row `first` to `last` does.
struct StoryRunPlan{
    std::vector<StoryCheckpoint> rows = {};
    StoryHandoff stop = StoryHandoff::NONE;
    //  When stopping for STARTER_RNG, the save-card map name checked at the
    //  end of 00.01 (00.02's saves_in = "Verity Lakefront").
    std::string handoff_saves_in = {};
};

//  The rows of `table` from `first` to `last`, both inclusive. With
//  `stop_for_starter_rng`, a run that reaches 00.01 saves at the Verity
//  Lakefront at its end and stops there for the program Starter RNG.
StoryRunPlan plan_story_run(const std::vector<StoryCheckpoint>& table, size_t first, size_t last, bool stop_for_starter_rng = false);


} // namespace PokemonBDSP
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
