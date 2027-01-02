/*  AutoStory
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */


#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_DirectionDetector.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_GameEntry.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_SaveGame.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.h"
#include "PokemonSV_AutoStoryTools.h"
#include "PokemonSV_StoryRide.h"
#include "PokemonSV_AutoStory_Segment_16.h"

//#include <iostream>
//using std::cout;
//using std::endl;
//#include <unordered_map>
//#include <algorithm>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{




std::string AutoStory_Segment_16::name() const{
    return "16: Cascarrafa Gym (Water): Get Kofu's wallet";
}

std::string AutoStory_Segment_16::start_text() const{
    return "Start: Defeated Team Star (Dark). At Cascarrafa (West) Pokecenter.";
}

std::string AutoStory_Segment_16::end_text() const{
    return "End: Received Kofu's wallet. At Porto Marinada Pokecenter.";
}

void AutoStory_Segment_16::run_segment(
    SingleSwitchProgramEnvironment& env,
    ProControllerContext& context,
    AutoStoryOptions options,
    AutoStoryStats& stats
) const{
    

    stats.m_segment++;
    env.update_stats();
    context.wait_for_all_requests();
    env.console.log("Start Segment " + name(), COLOR_ORANGE);

    AutoStory_Checkpoint_35().run_checkpoint(env, context, options, stats);
    AutoStory_Checkpoint_36().run_checkpoint(env, context, options, stats);

    context.wait_for_all_requests();
    env.console.log("End Segment " + name(), COLOR_GREEN);

}

std::string AutoStory_Checkpoint_35::name() const{ return "035 - " + AutoStory_Segment_16().name(); }
std::string AutoStory_Checkpoint_35::start_text() const{ return "At Cascarrafa (West) Pokecenter.";}
std::string AutoStory_Checkpoint_35::end_text() const{ return "Outside Cascarrafa Gym. Received Kofu's wallet.";}
void AutoStory_Checkpoint_35::run_checkpoint(SingleSwitchProgramEnvironment& env, ProControllerContext& context, AutoStoryOptions options, AutoStoryStats& stats) const{
    checkpoint_35(env, context, options.notif_status_update, options.notif_error_recoverable, stats, checkpoint_text());
}

std::string AutoStory_Checkpoint_36::name() const{ return "036 - " + AutoStory_Segment_16().name(); }
std::string AutoStory_Checkpoint_36::start_text() const{ return AutoStory_Checkpoint_35().end_text();}
std::string AutoStory_Checkpoint_36::end_text() const{ return "At Porto Marinada Pokecenter.";}
void AutoStory_Checkpoint_36::run_checkpoint(SingleSwitchProgramEnvironment& env, ProControllerContext& context, AutoStoryOptions options, AutoStoryStats& stats) const{
    checkpoint_36(env, context, options.notif_status_update, options.notif_error_recoverable, stats, checkpoint_text());
}

void checkpoint_35(
    SingleSwitchProgramEnvironment& env,
    ProControllerContext& context,
    EventNotificationOption& notif_status_update,
    EventNotificationOption& notif_error_recoverable,
    AutoStoryStats& stats,
    const std::string& checkpoint_text
){
    
    checkpoint_reattempt_loop(env, context, notif_status_update, notif_error_recoverable, stats, checkpoint_text,
    [&](size_t attempt_number){         
        context.wait_for_all_requests();
        DirectionDetector direction;
        
        if (attempt_number > 0 || ENABLE_TEST){
            env.console.log("Fly to neighbouring Pokecenter, then fly back, to clear any pokemon covering the minimap.");
            move_cursor_towards_flypoint_and_go_there(env.program_info(), env.console, context, {ZoomChange::KEEP_ZOOM, -1, +1, 0ms});
            move_cursor_towards_flypoint_and_go_there(env.program_info(), env.console, context, {ZoomChange::KEEP_ZOOM, -1, +1, 0ms});
        }

        do_action_and_monitor_for_battles(env.program_info(), env.console, context,
            [&](const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
                direction.change_direction(env.program_info(), env.console, context, 0.3491);
                pbf_move_left_joystick(context, {0, +1}, 3200ms, 800ms);
                direction.change_direction(env.program_info(), env.console, context, 5.075911);
                pbf_move_left_joystick(context, {0, +1}, 4200ms, 800ms);
        });

        direction.change_direction(env.program_info(), env.console, context, 3.771252);
        get_on_ride(env.program_info(), env.console, context);
        // walk towards elevator
        pbf_move_left_joystick(context, {0, +1}, 5600ms, 800ms);
        // jump to ensure you get on elevator
        pbf_controller_state(context, BUTTON_B, DPAD_NONE, {0, +1}, {0, 0}, 1600ms);
        pbf_wait(context, 3000ms);
        // wait for overworld to reappear after stepping off elevator
        wait_for_overworld(env.program_info(), env.console, context, 30);

        pbf_move_left_joystick(context, {0, +1}, 960ms, 800ms);
        direction.change_direction(env.program_info(), env.console, context, 5.11);  
        walk_forward_until_dialog(env.program_info(), env.console, context, NavigationMovementMode::DIRECTIONAL_ONLY, 20000ms);
        mash_button_till_overworld(env.console, context, BUTTON_A);
       
    });

}

void checkpoint_36(
    SingleSwitchProgramEnvironment& env,
    ProControllerContext& context,
    EventNotificationOption& notif_status_update,
    EventNotificationOption& notif_error_recoverable,
    AutoStoryStats& stats,
    const std::string& checkpoint_text
){
    
    checkpoint_reattempt_loop(env, context, notif_status_update, notif_error_recoverable, stats, checkpoint_text,
    [&](size_t attempt_number){         
        context.wait_for_all_requests();

        // At this startpoint, no Pokemon show up on minimap/map

        // fly from Cascarrafa Gym to Cascarrafa North Pokecenter
        move_cursor_towards_flypoint_and_go_there(env.program_info(), env.console, context, {ZoomChange::ZOOM_IN, -0.219, +1, 640ms});

        //  AIPlaysAll: along the map. The straight way to a marker leads against a large rock: on a
        //  Switch it failed 24 of 24 times. Once it got past the rock, missed Kofu and ended in the sea.
        ride_to_porto_marinada(env.program_info(), env.console, context);

    });

}




}
}
}
