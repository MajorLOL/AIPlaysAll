/*  AutoStory
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_WhiteButtonDetector.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_OpenClosedGame.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_SaveGame.h"
#include "PokemonSV_AutoStoryNewGame.h"
#include "PokemonSV_AutoStoryRun.h"
#include "PokemonSV_AutoStoryTools.h"
#include "PokemonSV_AutoStory_Segment_00.h"
#include "PokemonSV_AutoStory_Segment_01.h"

//#include <iostream>
//using std::cout;
//using std::endl;
//#include <unordered_map>
//#include <algorithm>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


std::string AutoStory_Segment_00::name() const{
    return "00: Intro Cutscene";
}


std::string AutoStory_Segment_00::start_text() const{
    return "Start: New game, at the choice of the language, the look or the name, or later up to the intro cutscene.";
}

std::string AutoStory_Segment_00::end_text() const{
    return "End: Finished cutscene.";
}

void AutoStory_Segment_00::run_segment(
    SingleSwitchProgramEnvironment& env,
    ProControllerContext& context,
    AutoStoryOptions options,
    AutoStoryStats& stats
) const{

    context.wait_for_all_requests();
    env.console.log("Start Segment " + name(), COLOR_ORANGE);

    AutoStory_Checkpoint_00().run_checkpoint(env, context, options, stats);

    context.wait_for_all_requests();
    env.console.log("End Segment " + name(), COLOR_GREEN);
}

std::string AutoStory_Checkpoint_00::name() const{ return "000 - " + AutoStory_Segment_00().name(); }
std::string AutoStory_Checkpoint_00::start_text() const{ return "New game, at the choice of the language, the look or the name, or later up to the intro cutscene.";}
std::string AutoStory_Checkpoint_00::end_text() const{ return "Done cutscene. Stood up from chair. Walked to left side of room.";}
void AutoStory_Checkpoint_00::run_checkpoint(SingleSwitchProgramEnvironment& env, ProControllerContext& context, AutoStoryOptions options, AutoStoryStats& stats) const{
    if (options.new_game){
        checkpoint_00_new_game(env, context, options, stats);
    }else{
        checkpoint_00(env, context);
    }
}

void checkpoint_00(SingleSwitchProgramEnvironment& env, ProControllerContext& context){


    // Mash A through intro cutscene, until the L stick button is detected
    WhiteButtonWatcher leftstick(COLOR_GREEN, WhiteButton::ButtonLStick, {0.435, 0.912, 0.046, 0.047});
    context.wait_for_all_requests();
    //  AIPlaysAll: 300 seconds instead of 240, since it can start at the enrollment form.
    //  It takes about 200 on a Switch 1.
    int ret = run_until<ProControllerContext>(
        env.console, context,
        [](ProControllerContext& context){
            pbf_mash_button(context, BUTTON_A, 300000ms);
        },
        {leftstick}
    );
    if (ret != 0){
        env.console.log("The left stick button of the end of the cutscene was not seen. Going on.", COLOR_ORANGE);
    }
    
    // Stand up from chair and walk to left side of room
    pbf_move_left_joystick(context, {0, -1}, 3000ms, 5000ms);
    pbf_move_left_joystick(context, {-1, 0}, 6000ms, 1000ms);

}

void checkpoint_00_new_game(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const AutoStoryOptions& options, AutoStoryStats& stats
){
    const NewGameChoices choices{options.language, options.new_game->look, options.new_game->name};
    const size_t MAX_ATTEMPTS = 3;
    NewGameProgress progress;
    if (start_game_if_closed(env.console, context)){
        progress.restarted = true;
    }
    CheckpointTries tries(stats, AutoStory_Checkpoint_00().checkpoint_text());
    for (size_t attempt = 1;; attempt++){
        try{
            tries.start();
            play_new_game_screens(env.console, context, choices, progress);
            checkpoint_00(env, context);
            save_game_tutorial(env.program_info(), env.console, context);
            stats.saved_at_start_of(AutoStory_Checkpoint_01().checkpoint_text());
            tries.passed();
            return;
        }catch (OperationFailedException& e){
            env.console.log(
                "New game: attempt " + std::to_string(attempt) + " of " + std::to_string(MAX_ATTEMPTS) + " failed. " + e.message(),
                COLOR_RED
            );
            tries.failed(env.console, e.message());
            if (attempt >= MAX_ATTEMPTS || progress.started_by_hand){
                throw;
            }
            e.send_recoverable_error_notif_and_telemetry_report(env, options.notif_error_recoverable);
        }
        stats.m_reset++;
        env.update_stats();
        tries.went_back("the start of the new game");
        restart_new_game(env.console, context);
        progress.restarted = true;
    }
}




}
}
}
