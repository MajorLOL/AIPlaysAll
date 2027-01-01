/*  BDSP AutoStory - Learning
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <format>
#include <iterator>
#include <vector>
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP/Inference/PokemonBDSP_SelectionArrow.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryTeamTables.h"
#include "PokemonBDSP/Programs/AutoStory/Detect/PokemonBDSP_AutoStoryOverworldDetector.h"
#include "PokemonBDSP/Programs/AutoStory/Utils/PokemonBDSP_AutoStoryLanguage.h"
#include "PokemonBDSP_AutoStoryBattle.h"
#include "PokemonBDSP_AutoStoryBattleMoves.h"
#include "PokemonBDSP_AutoStoryLearning.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace std::chrono_literals;


namespace{

//  The question's text, and where its two answers have their arrow.
const ImageFloatBox TEXT_BOX{0.080, 0.825, 0.850, 0.145};
const ImageFloatBox ANSWERS_BOX{0.50, 0.62, 0.40, 0.18};

//  The moves that `line` would learn.
std::vector<std::string> wanted_moves(std::string_view line){
    std::vector<std::string> ret;
    for (const AutoStoryTables::Keep& keep : AutoStoryTables::KEEP){
        if (keep.line == line){
            ret.emplace_back(keep.move);
        }
    }
    return ret;
}

std::set<std::string> read_who(VideoStream& stream, const ImageViewRGB32& text){
    std::set<std::string> ret;
    const OCR::StringMatchResult read = Pokemon::PokemonNameReader::instance().read_substring(
        stream.logger(), story_language(), text, OCR::BLACK_TEXT_FILTERS()
    );
    for (const auto& item : read.results){
        ret.insert(item.second.token);
    }
    return ret;
}

}


std::optional<size_t> learning_choice(const StoryBattler& battler, const std::set<std::string>& who, const std::string& next){
    const std::string_view line = battler.learner(who);
    const std::vector<std::string>& moves = battler.moves_of(line);
    if (line.empty() || next.empty() || moves.size() != 4 || battler.learned.contains(next)){
        return std::nullopt;
    }
    if (std::find(moves.begin(), moves.end(), next) != moves.end()){
        return std::nullopt;
    }
    return move_to_forget(line, moves, next);
}

void answer_learning(VideoStream& stream, ProControllerContext& context, const std::string& label){
    context.wait_for_all_requests();
    StoryBattler& battler = story_battler();
    std::optional<size_t> forget;
    std::string_view line;
    std::string next;
    const VideoSnapshot screen = stream.video().snapshot();
    if (screen){
        const ImageViewRGB32 text = extract_box_reference(*screen.frame, TEXT_BOX);
        const std::set<std::string> who = read_who(stream, text);
        line = battler.learner(who);
        if (!line.empty()){
            next = read_move_in_text(stream.logger(), text, wanted_moves(line));
            forget = learning_choice(battler, who, next);
        }
    }
    if (!forget){
        stream.log(std::format("[{}] A new move{}: keeping the old ones.", label, next.empty() ? "" : " (" + next + ")"));
        pbf_move_right_joystick(context, {0, -1}, 160ms, 840ms);
        pbf_press_button(context, BUTTON_ZL, 160ms, 840ms);
        return;
    }
    std::string& old = battler.moves_of(line)[*forget];
    stream.log(std::format("[{}] Learning {} over {}.", label, next, old), COLOR_BLUE);
    battler.learned.insert(next);
    //  "Forget a move" is the first answer; then the list of the four.
    pbf_press_button(context, BUTTON_A, 80ms, 2500ms);
    for (size_t i = 0; i < *forget; i++){
        pbf_press_dpad(context, DPAD_DOWN, 80ms, 300ms);
    }
    pbf_press_button(context, BUTTON_A, 80ms, 1500ms);
    pbf_press_button(context, BUTTON_A, 80ms, 1000ms);
    context.wait_for_all_requests();
    old = next;
    clear_remembered_moves();
}

void leave_battle(VideoStream& stream, ProControllerContext& context, const std::string& label){
    const WallClock deadline = current_time() + 5min;
    while (current_time() < deadline){
        context.wait_for_all_requests();
        OverworldWatcher overworld;
        SelectionArrowFinder question(stream.overlay(), ANSWERS_BOX, COLOR_YELLOW);
        BattleDialogWatcher battle_text;
        ShortDialogWatcher text;
        const int seen = wait_until(stream, context, 15s, {{question}, {overworld}, {battle_text}, {text}});
        switch (seen){
        case 0:
            answer_learning(stream, context, label);
            break;
        case 1:
            return;
        default:
            //  Without any of them too: the levels that a Pokemon gained wait for a button.
            pbf_press_button(context, BUTTON_A, 80ms, 400ms);
        }
    }
    OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT,
        label + ": Post-battle cleanup timed out.", stream);
}



}
}
}
