/*  Auto Story Run
 *
 *  AIPlaysAll's own.
 *
 */

#include <algorithm>
#include <utility>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Exceptions/UnexpectedBattleException.h"
#include "CommonFramework/Notifications/ProgramInfo.h"
#include "CommonFramework/Tools/ErrorDumper.h"
#include "VideoGames/PokemonSV/Programs/Battles/PokemonSV_Battles.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "PokemonSV_AutoStoryTools.h"
#include "PokemonSV_AutoStoryRun.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

namespace PartCounts = AIPlaysAll::PartCounts;


const std::vector<StoryBadge>& story_badges(){
    static const std::vector<StoryBadge> badges{
        {28, "Bug"},
        {30, "Open Sky Titan"},
        {33, "Team Star Dark"},
        {38, "Water"},
        {39, "Quaking Earth Titan"},
        {41, "Stony Cliff Titan"},
        {45, "Grass"},
        {48, "Team Star Fire"},
        {53, "Electric"},
        {55, "Lurking Steel Titan"},
        {59, "Team Star Poison"},
        {62, "Normal"},
        {66, "False Dragon Titan"},
        {69, "Team Star Fairy"},
        {73, "Ghost"},
        {76, "Ice"},
        {80, "Team Star Fighting"},
        {84, "Psychic"},
    };
    return badges;
}

std::vector<std::string> story_badge_names(){
    std::vector<std::string> names;
    for (const StoryBadge& badge : story_badges()){
        names.emplace_back(badge.name);
    }
    return names;
}

size_t badges_before_checkpoint(size_t checkpoint){
    const std::vector<StoryBadge>& badges = story_badges();
    return (size_t)std::count_if(badges.begin(), badges.end(), [&](const StoryBadge& badge){
        return badge.checkpoint < checkpoint;
    });
}


std::string checkpoint_name_in(const std::string& checkpoint_text){
    const std::string BEFORE = "Checkpoint:: ";
    const size_t start = checkpoint_text.rfind(BEFORE, 0) == 0 ? BEFORE.size() : 0;
    return checkpoint_text.substr(start, checkpoint_text.find(". Start point: ") - start);
}


size_t SameFailures::failed(const std::string& message){
    const std::string key = PartCounts::reason_key(message);
    m_in_a_row = m_in_a_row > 0 && key == m_last ? m_in_a_row + 1 : 1;
    m_last = key;
    m_total++;
    m_kinds.insert(key);
    return m_in_a_row;
}

std::string SameFailures::stop_reason(size_t limit) const{
    if (limit == 0){
        return "";
    }
    if (m_in_a_row >= limit){
        return "failed " + std::to_string(m_in_a_row) + " times in a row with the same error";
    }
    if (m_total >= 2 * limit){
        return "failed " + std::to_string(m_total) + " times in a row, with " + std::to_string(kinds()) + " different errors";
    }
    return "";
}


CheckpointTries::CheckpointTries(const AutoStoryStats& stats, std::string checkpoint_text)
    : m_stats(stats)
    , m_checkpoint_text(std::move(checkpoint_text))
{
    if (m_stats.m_on_checkpoint){
        m_stats.m_on_checkpoint(m_checkpoint_text);
    }
}

void CheckpointTries::start(){
    m_tries++;
    m_go.reset();
    m_go.emplace(checkpoint_name_in(m_checkpoint_text));
}

void CheckpointTries::passed(){
    if (m_go){
        m_go->worked();
        m_go.reset();
    }
    if (m_stats.m_on_checkpoint_passed){
        m_stats.m_on_checkpoint_passed(m_checkpoint_text);
    }
}

void CheckpointTries::failed(VideoStream& stream, const std::string& message){
    if (m_go){
        m_go->failed(message);
        m_go.reset();
    }
    const size_t kinds = m_same_failures.kinds();
    m_same_failures.failed(message);
    if (m_same_failures.kinds() > kinds){
        //  Else there is no picture of what went wrong: the next one is after the reset.
        dump_image(stream.logger(), ProgramInfo("AutoStory"), stream.video(), "CheckpointFailed");
    }
    const std::string reason = m_same_failures.stop_reason(m_stats.m_same_failure_limit);
    if (reason.empty()){
        return;
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "Auto Story checkpoint " + reason + ".\n" +
        m_checkpoint_text + "\n"
        "Make sure you selected the correct Start Point, and your character is in the exactly correct starting position. "
        "Also, make sure you have set the correct Language.\n" + message,
        stream
    );
}

void CheckpointTries::went_back(const std::string& to){
    AIPlaysAll::run_resets_count();
    AIPlaysAll::story_progress_note(
        "Something went wrong: back to " + to + " (try " + std::to_string(m_tries + 1) + ")"
    );
}


void save_with_retries(
    VideoStream& stream, const std::string& checkpoint_text,
    const std::function<void()>& save,
    const std::function<bool()>& back_to_overworld
){
    const size_t MAX_TRIES = 3;
    PartCounts::Go go("Save the game");
    std::string error;
    for (size_t attempt = 1; attempt <= MAX_TRIES; attempt++){
        try{
            if (attempt > 1 && !back_to_overworld()){
                error += "\nA wild battle was in the way, and it was not won.";
                break;
            }
            save();
            go.worked();
            return;
        }catch (OperationFailedException& e){
            error = e.message();
        }
        stream.log(
            "The save at the start of the checkpoint failed (try " + std::to_string(attempt) + " of " +
            std::to_string(MAX_TRIES) + "). " + error,
            COLOR_RED
        );
    }
    go.failed(error);
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "The game could not be saved at the start of this checkpoint, so the program stops: "
        "a retry of the checkpoint would start from the wrong place.\n" +
        checkpoint_text + "\n"
        "The game was not reset, and the start point is still the last save that worked.\n" + error,
        stream
    );
}

bool back_to_overworld_to_save(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
    try{
        press_Bs_to_back_to_overworld(info, stream, context);
        return true;
    }catch (UnexpectedBattleException&){
        stream.log("A wild battle is in the way of the save.", COLOR_ORANGE);
    }
    try{
        run_wild_battle_press_A(stream, context, BattleStopCondition::STOP_OVERWORLD, {}, true);
        return true;
    }catch (OperationFailedException& e){
        //  A lost battle ends at a Pokemon Center. A save there is a save at the wrong place.
        stream.log("The wild battle was not won. " + e.message(), COLOR_RED);
        return false;
    }
}

bool is_lost_battle(const std::string& message){
    //  "Lead pokemon fainted.", "All pokemon fainted.", "Failed to beat the Steel trainer."
    return message.find("pokemon fainted") != std::string::npos ||
        message.find("Failed to beat") != std::string::npos;
}

bool heal_lead_with_items(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
    stream.log("A battle of this checkpoint was lost. Healing the lead with items first.", COLOR_ORANGE);
    try{
        auto_heal_from_menu_or_overworld(info, stream, context, 0, true);
        return true;
    }catch (OperationFailedException& e){
        stream.log("The lead could not be healed. " + e.message(), COLOR_RED);
    }
    back_to_overworld_to_save(info, stream, context);
    return false;
}


namespace{

class Test_LostBattle : public UnitTest{
public:
    Test_LostBattle() : UnitTest("PokemonSV::AutoStory - a lost battle") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const std::vector<std::pair<std::string, bool>> MESSAGES{
            {"run_battle_press_A(): Lead pokemon fainted.", true},
            {"run_battle_press_A(): Detected wipeout. All pokemon fainted.", true},
            {"Failed to beat the Steel trainer. Reset.", true},
            {"run_battle_press_A(): Timed out. Did not detect expected stop condition.", false},
            {"clear_dialog(): Failed to clear dialog after 5 minutes.", false},
        };
        for (const auto& [message, lost] : MESSAGES){
            if (is_lost_battle(message) != lost){
                return message + (lost ? " is not seen as a lost battle." : " is seen as a lost battle.");
            }
        }
        return true;
    }
};

class Test_SameFailures : public UnitTest{
public:
    Test_SameFailures() : UnitTest("PokemonSV::AutoStory - the same failure in a row") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        SameFailures failures;
        const std::vector<std::pair<std::string, size_t>> STEPS{
            {"Timed out after 60 seconds.", 1},
            {"Timed out after 61 seconds.", 2},
            {"Lead pokemon fainted.", 1},
            {"Timed out after 60 seconds.", 1},
            {"Timed out after 60 seconds.", 2},
        };
        for (const auto& [message, in_a_row] : STEPS){
            const size_t counted = failures.failed(message);
            if (counted != in_a_row){
                return message + " Counted: " + std::to_string(counted);
            }
        }
        if (failures.total() != STEPS.size() || failures.kinds() != 2){
            return "In all: " + std::to_string(failures.total()) + ", kinds: " + std::to_string(failures.kinds());
        }

        //  On a Switch checkpoint 033 failed 23 times in a row with four errors in turns.
        SameFailures in_turns;
        for (size_t c = 1; c <= 20; c++){
            in_turns.failed(c % 2 == 0 ? "Stuck in overworld." : "Timed out after 60 seconds.");
            if (in_turns.stop_reason(10).empty() != (c < 20) || !in_turns.stop_reason(0).empty()){
                return "In turns, " + std::to_string(c) + " times: " + in_turns.stop_reason(10);
            }
        }
        SameFailures same;
        for (size_t c = 1; c <= 10; c++){
            same.failed("Stuck in overworld.");
            if (same.stop_reason(10).empty() != (c < 10)){
                return "The same, " + std::to_string(c) + " times: " + same.stop_reason(10);
            }
        }

        if (checkpoint_name_in("Checkpoint:: 002 - 01: Pick Starter. Start point: In the room.") != "002 - 01: Pick Starter"){
            return "The name of the checkpoint is wrong.";
        }
        return true;
    }
};

}

void add_tests_AutoStoryRun(UnitTestDatabase& database){
    database.add<Test_SameFailures>();
    database.add<Test_LostBattle>();
}


}
}
}
