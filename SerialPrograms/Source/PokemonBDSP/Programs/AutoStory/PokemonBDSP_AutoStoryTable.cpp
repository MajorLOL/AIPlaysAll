/*  BDSP AutoStory - Story table
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The story from a new game to Floaroma, 00.00 to 01.11, loaded from the
 *  embedded authored plans.
 *
 */

#include <vector>
#include "Data/PokemonBDSP_AutoStorySinnoh.h"
#include "PokemonBDSP_AutoStoryFiles.h"
#include "PokemonBDSP_AutoStoryTable.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


const std::vector<StoryCheckpoint>& story_checkpoints(){
    static const std::vector<StoryCheckpoint> checkpoints = load_bdsp_story({}).checkpoints;
    return checkpoints;
}

const std::vector<StoryCheckpoint>& hand_written_checkpoints(){
    static const std::vector<StoryCheckpoint> ROWS = []{
        std::vector<StoryCheckpoint> rows = story_checkpoints();
        std::erase_if(rows, [](const StoryCheckpoint& row){ return sinnoh_row(row.id); });
        return rows;
    }();
    return ROWS;
}

StoryRunPlan plan_story_run(
    const std::vector<StoryCheckpoint>& checkpoints, size_t first, size_t last, bool stop_for_starter_rng
){
    StoryRunPlan plan;
    for (size_t c = first; c <= last && c < checkpoints.size(); c++){
        const StoryCheckpoint& row = checkpoints[c];
        if (row.id == STARTER_RNG_HANDOFF_ROW && stop_for_starter_rng){
            plan.rows.push_back(row);
            plan.handoff_saves_in = c + 1 < checkpoints.size() ? checkpoints[c + 1].saves_in : std::string();
            plan.stop = StoryHandoff::STARTER_RNG;
            return plan;
        }
        plan.rows.push_back(row);
    }
    return plan;
}


} // namespace PokemonBDSP
} // namespace NintendoSwitch
} // namespace PokemonAutomation
