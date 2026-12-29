/*  AutoStory
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <cmath>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_TutorialDetector.h"
#include "VideoGames/PokemonSV/Inference/Map/PokemonSV_OutbreakReader.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_GameEntry.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_SaveGame.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.h"
#include "PokemonSV_AutoStoryTools.h"
#include "PokemonSV_AutoStory_Segment_10.h"

//#include <iostream>
//using std::cout;
//using std::endl;
//#include <unordered_map>
//#include <algorithm>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{




std::string AutoStory_Segment_10::name() const{
    return "10: Cortondo Gym (Bug): Go to Cortondo city";
}

std::string AutoStory_Segment_10::start_text() const{
    return "Start: After the break, with your team for the main story. At Mesagoza West pokecenter.";
}

std::string AutoStory_Segment_10::end_text() const{
    return "End: At Cortondo East Pokecenter.";
}

void AutoStory_Segment_10::run_segment(
    SingleSwitchProgramEnvironment& env,
    ProControllerContext& context,
    AutoStoryOptions options,
    AutoStoryStats& stats
) const{
    

    stats.m_segment++;
    env.update_stats();
    context.wait_for_all_requests();
    env.console.log("Start Segment " + name(), COLOR_ORANGE);

    AutoStory_Checkpoint_21().run_checkpoint(env, context, options, stats);
    AutoStory_Checkpoint_22().run_checkpoint(env, context, options, stats);
    AutoStory_Checkpoint_23().run_checkpoint(env, context, options, stats);

    context.wait_for_all_requests();
    env.console.log("End Segment " + name(), COLOR_GREEN);

}

std::string AutoStory_Checkpoint_21::name() const{ return "021 - " + AutoStory_Segment_10().name(); }
std::string AutoStory_Checkpoint_21::start_text() const{ return "After the break, with your team for the main story. At Mesagoza West pokecenter.";}
std::string AutoStory_Checkpoint_21::end_text() const{ return "At Mesagoza West gate flypoint.";}
void AutoStory_Checkpoint_21::run_checkpoint(SingleSwitchProgramEnvironment& env, ProControllerContext& context, AutoStoryOptions options, AutoStoryStats& stats) const{
    checkpoint_21(env, context, options.notif_status_update, options.notif_error_recoverable, stats, checkpoint_text());
}

std::string AutoStory_Checkpoint_22::name() const{ return "022 - " + AutoStory_Segment_10().name(); }
std::string AutoStory_Checkpoint_22::start_text() const{ return AutoStory_Checkpoint_21().end_text();}
std::string AutoStory_Checkpoint_22::end_text() const{ return "At South Province Area Two Pokecenter.";}
void AutoStory_Checkpoint_22::run_checkpoint(SingleSwitchProgramEnvironment& env, ProControllerContext& context, AutoStoryOptions options, AutoStoryStats& stats) const{
    checkpoint_22(env, context, options.notif_status_update, options.notif_error_recoverable, stats, checkpoint_text());
}

std::string AutoStory_Checkpoint_23::name() const{ return "023 - " + AutoStory_Segment_10().name(); }
std::string AutoStory_Checkpoint_23::start_text() const{ return AutoStory_Checkpoint_22().end_text();}
std::string AutoStory_Checkpoint_23::end_text() const{ return "At Cortondo East Pokecenter";}
void AutoStory_Checkpoint_23::run_checkpoint(SingleSwitchProgramEnvironment& env, ProControllerContext& context, AutoStoryOptions options, AutoStoryStats& stats) const{
    checkpoint_23(env, context, options.notif_status_update, options.notif_error_recoverable, stats, checkpoint_text());
}



MesagozaPokecenter mesagoza_pokecenter_from_map(
    int zoom_level, const std::vector<std::pair<double, double>>& pokecenters
){
    //  How large the map is at each zoom level, next to level 2. Not at level 0, where the two are
    //  one icon.
    double scale;
    switch (zoom_level){
    case 1: scale = 1 / 2.32; break;
    case 2: scale = 1; break;
    case 3: scale = 1 / 0.543; break;
    default: return MesagozaPokecenter::UNKNOWN;
    }
    //  From the west one to the east one, measured at level 2.
    const double EAST_X = 411;
    const double EAST_Y = 45;
    //  The player is a few steps away from the icon.
    const double tolerance = 40 * scale;

    for (const std::pair<double, double>& icon : pokecenters){
        if (std::hypot(icon.first - EAST_X * scale, icon.second - EAST_Y * scale) < tolerance){
            return MesagozaPokecenter::WEST;
        }
        if (std::hypot(icon.first + EAST_X * scale, icon.second + EAST_Y * scale) < tolerance){
            return MesagozaPokecenter::EAST;
        }
    }
    return MesagozaPokecenter::UNKNOWN;
}

namespace{

//  The map tells at which Pokemon Center of Mesagoza the player is: at the west one the east one is
//  on its right, and the other way around.
MesagozaPokecenter find_mesagoza_pokecenter(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    MesagozaPokecenter ret = MesagozaPokecenter::UNKNOWN;
    handle_unexpected_battles(env.program_info(), env.console, context,
    [&](const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
        open_map_from_overworld(info, stream, context, false);
        const int zoom_level = read_map_zoom_level(stream.video().snapshot());
        std::vector<std::pair<double, double>> pokecenters;
        for (const ImageFloatBox& icon : get_flypoint_locations(info, stream, context, FlyPoint::POKECENTER)){
            pokecenters.emplace_back(
                (icon.x + icon.width / 2 - 0.5) * 1920,
                (icon.y + icon.height / 2 - 0.5) * 1080
            );
        }
        ret = mesagoza_pokecenter_from_map(zoom_level, pokecenters);
        leave_phone_to_overworld(info, stream, context);
    });
    return ret;
}

//  The jump over the wall starts at the Pokemon Center in the west. Builds 0.3.24.18 to 0.3.25.1
//  could fly to the one in the east after healing, and save there.
void go_to_mesagoza_west(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    const size_t MAX_FLIGHTS = 3;
    for (size_t flights = 0;; flights++){
        switch (find_mesagoza_pokecenter(env, context)){
        case MesagozaPokecenter::WEST:
            env.console.log("This is the Pokemon Center in the west of Mesagoza.");
            return;
        case MesagozaPokecenter::UNKNOWN:
            //  Such as with a save that was never at the east one, which is not on the map then.
            env.console.log("The map does not tell which Pokemon Center this is. It should be the one in the west of Mesagoza.");
            return;
        case MesagozaPokecenter::EAST:
            break;
        }
        if (flights >= MAX_FLIGHTS){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "checkpoint_21(): Still at the Pokemon Center in the east of Mesagoza after " + std::to_string(flights) + " flights to the west.",
                env.console
            );
        }
        env.console.log("This is the Pokemon Center in the east of Mesagoza. Flying to the one in the west.", COLOR_ORANGE);
        move_cursor_towards_flypoint_and_go_there(
            env.program_info(), env.console, context,
            {ZoomChange::KEEP_ZOOM, -0.5, +0.055, 944ms}
        );
    }
}

}


void checkpoint_21(
    SingleSwitchProgramEnvironment& env,
    ProControllerContext& context,
    EventNotificationOption& notif_status_update,
    EventNotificationOption& notif_error_recoverable,
    AutoStoryStats& stats,
    const std::string& checkpoint_text
){
    
    checkpoint_reattempt_loop(env, context, notif_status_update, notif_error_recoverable, stats, checkpoint_text,
    [&](size_t attempt_number){         
        go_to_mesagoza_west(env, context);
        fly_to_overlapping_flypoint(env.program_info(), env.console, context);

        context.wait_for_all_requests();
        pbf_press_button(context, BUTTON_L, 160ms, 160ms);
        // move forward
        pbf_move_left_joystick(context, {0, +1}, 240ms, 800ms);
        // get on ride
        get_on_ride(env.program_info(), env.console, context);
        // turn left
        realign_player(env.program_info(), env.console, context, PlayerRealignMode::REALIGN_NO_MARKER, -1, 0, 400ms);
        // move forward
        pbf_move_left_joystick(context, {0, +1}, 800ms, 800ms);

        realign_player(env.program_info(), env.console, context, PlayerRealignMode::REALIGN_NEW_MARKER, -1, -0.567, 560ms);
        pbf_move_left_joystick(context, {0, +1}, 3200ms, 800ms);

        realign_player(env.program_info(), env.console, context, PlayerRealignMode::REALIGN_NEW_MARKER, -1, 0, 560ms);
        pbf_move_left_joystick(context, {0, +1}, 5600ms, 800ms);

        // turn towards wall
        realign_player(env.program_info(), env.console, context, PlayerRealignMode::REALIGN_NEW_MARKER, 0, +1, 400ms);
        pbf_move_left_joystick(context, {0, +1}, 1600ms, 800ms);
        // run and jump over wall
        pbf_controller_state(context, BUTTON_B, DPAD_NONE, {0, +1}, {0, 0}, 800ms);

        BlackScreenOverWatcher black_screen(COLOR_RED, { 0.2, 0.2, 0.6, 0.6 });
        int ret = wait_until(
            env.console, context,
            std::chrono::seconds(30),
            { black_screen }
        );
        if (ret < 0){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "checkpoint_21(): Failed to jump the West Mesagoza wall.",
                env.console
            );
        }
        context.wait_for_all_requests();
        fly_to_overlapping_flypoint(env.program_info(), env.console, context);
       
    });

}

void checkpoint_22(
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

        // the landmark Pokecenter is far enough away from current location, that the map Pokemon don't cover it.
        // Mesagoza West Gate flypoint vs South Province (Area Two) Pokecenter
        // minimap Pokemon are refreshed after first marker

        // section 1
        realign_player_from_landmark(
            env.program_info(), env.console, context,
            {ZoomChange::ZOOM_IN, -1, 0, 640ms},
            {ZoomChange::KEEP_ZOOM, +1, +0.375, 296ms}
        );
        overworld_navigation(env.program_info(), env.console, context, 
            NavigationStopCondition::STOP_MARKER, NavigationMovementMode::DIRECTIONAL_ONLY, 
            0, +1, 40, 20);

        // section 2
        realign_player_from_landmark(
            env.program_info(), env.console, context,
            {ZoomChange::ZOOM_IN, -1, 0, 320ms},
            {ZoomChange::KEEP_ZOOM, +1, -1, 216ms}
        );        
        overworld_navigation(env.program_info(), env.console, context, 
            NavigationStopCondition::STOP_MARKER, NavigationMovementMode::DIRECTIONAL_ONLY, 
            0, +1, 30, 15);
        
        // section 3. set marker to pokecenter
        realign_player_from_landmark(
            env.program_info(), env.console, context,
            {ZoomChange::ZOOM_IN, 0, 0, 0ms},
            {ZoomChange::KEEP_ZOOM, 0, 0, 0ms}
        );         
        overworld_navigation(env.program_info(), env.console, context, 
            NavigationStopCondition::STOP_MARKER, NavigationMovementMode::DIRECTIONAL_ONLY, 
            0, +1, 30, 15);

        // section 3. set marker past pokecenter
        handle_unexpected_battles(env.program_info(), env.console, context,
        [&](const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
            realign_player(env.program_info(), env.console, context, PlayerRealignMode::REALIGN_NEW_MARKER, -1, +0.453, 240ms);
        });            
        overworld_navigation(env.program_info(), env.console, context, 
            NavigationStopCondition::STOP_TIME, NavigationMovementMode::DIRECTIONAL_ONLY, 
            0, +0.844, 12, 12);        

        fly_to_overlapping_flypoint(env.program_info(), env.console, context);
       
    });

}



void checkpoint_23(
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

        // the landmark Pokecenter is far enough away from startpoint, that the map Pokemon don't cover it.

        // section 1
        realign_player(env.program_info(), env.console, context, PlayerRealignMode::REALIGN_NEW_MARKER, -0.141, +1, 240ms);

        overworld_navigation(env.program_info(), env.console, context, 
            NavigationStopCondition::STOP_MARKER, NavigationMovementMode::DIRECTIONAL_ONLY,
            0, +1, 20, 10);

        // section 2
        realign_player_from_landmark(
            env.program_info(), env.console, context,
            {ZoomChange::ZOOM_IN, -1, 0, 640ms},
            {ZoomChange::KEEP_ZOOM, +1, +0.258, 800ms}
        );         
        handle_when_stationary_in_overworld(env.program_info(), env.console, context, 
            [&](const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
                overworld_navigation(env.program_info(), env.console, context, 
                    NavigationStopCondition::STOP_MARKER, NavigationMovementMode::DIRECTIONAL_ONLY, 
                    0, +1, 20, 10);
            }, 
            [&](const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
                pbf_move_left_joystick(context, {+1, 0}, 320ms, 400ms);
                realign_player(env.program_info(), env.console, context, PlayerRealignMode::REALIGN_OLD_MARKER);
            }
        );                

        // section 3
        realign_player_from_landmark(
            env.program_info(), env.console, context,
            {ZoomChange::ZOOM_IN, -1, 0, 640ms},
            {ZoomChange::KEEP_ZOOM, +1, +0.414, 520ms}
        );              
        handle_when_stationary_in_overworld(env.program_info(), env.console, context, 
            [&](const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
                overworld_navigation(env.program_info(), env.console, context, 
                    NavigationStopCondition::STOP_MARKER, NavigationMovementMode::DIRECTIONAL_ONLY, 
                    0, +1, 20, 10);
            }, 
            [&](const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
                pbf_move_left_joystick(context, {+1, 0}, 320ms, 400ms);
                realign_player(env.program_info(), env.console, context, PlayerRealignMode::REALIGN_OLD_MARKER);
            }
        );                     

        // section 4
        realign_player_from_landmark(
            env.program_info(), env.console, context,
            {ZoomChange::ZOOM_IN, -1, 0, 400ms},
            {ZoomChange::KEEP_ZOOM, +1, -0.409, 136ms}
        );              
        handle_when_stationary_in_overworld(env.program_info(), env.console, context, 
            [&](const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
                overworld_navigation(env.program_info(), env.console, context, 
                    NavigationStopCondition::STOP_MARKER, NavigationMovementMode::DIRECTIONAL_ONLY, 
                    0, +1, 40, 10);
            }, 
            [&](const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
                pbf_move_left_joystick(context, {+1, 0}, 320ms, 400ms);
                realign_player(env.program_info(), env.console, context, PlayerRealignMode::REALIGN_OLD_MARKER);
            }
        );                

        // section 5. set marker to pokecenter
        realign_player_from_landmark(
            env.program_info(), env.console, context,
            {ZoomChange::ZOOM_IN, 0, 0, 0ms},
            {ZoomChange::KEEP_ZOOM, 0, 0, 0ms}
        );              
        handle_when_stationary_in_overworld(env.program_info(), env.console, context, 
            [&](const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
                overworld_navigation(env.program_info(), env.console, context, 
                    NavigationStopCondition::STOP_MARKER, NavigationMovementMode::DIRECTIONAL_ONLY, 
                    0, +1, 20, 10);
            }, 
            [&](const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
                pbf_move_left_joystick(context, {+1, 0}, 320ms, 400ms);
                realign_player(env.program_info(), env.console, context, PlayerRealignMode::REALIGN_OLD_MARKER);
            }
        );                

        // section 6. set marker past pokecenter
        handle_unexpected_battles(env.program_info(), env.console, context,
        [&](const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
            realign_player(env.program_info(), env.console, context, PlayerRealignMode::REALIGN_NEW_MARKER, -1, +0.141, 400ms);
        });   
        overworld_navigation(env.program_info(), env.console, context, 
            NavigationStopCondition::STOP_TIME, NavigationMovementMode::DIRECTIONAL_ONLY, 
            0, +0.883, 12, 12);   

        fly_to_overlapping_flypoint(env.program_info(), env.console, context);             
       
    });

}


//
//  Tests
//

namespace{

class Test_MesagozaPokecenter : public UnitTest{
public:
    Test_MesagozaPokecenter() : UnitTest("PokemonSV::AutoStory - which Pokemon Center of Mesagoza this is") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        using Icons = std::vector<std::pair<double, double>>;
        struct Case{ int zoom_level; Icons icons; MesagozaPokecenter expected; };
        const std::vector<Case> cases{
            //  From the log of a Switch: at the west one, back from the desk.
            {2, {{405, 51}}, MesagozaPokecenter::WEST},
            //  With its own icon next to the player.
            {2, {{12, -20}, {423, 25}}, MesagozaPokecenter::WEST},
            {2, {{-411, -45}}, MesagozaPokecenter::EAST},
            {2, {{-9, 14}, {-420, -31}}, MesagozaPokecenter::EAST},
            {1, {{-177, -19}, {-122, 178}}, MesagozaPokecenter::EAST},
            {1, {{55, 196}, {177, 19}}, MesagozaPokecenter::WEST},
            {3, {{-756, -83}}, MesagozaPokecenter::EAST},
            //  At another zoom level this is another place.
            {3, {{-411, -45}}, MesagozaPokecenter::UNKNOWN},
            {0, {{-411, -45}}, MesagozaPokecenter::UNKNOWN},
            {-1, {{-411, -45}}, MesagozaPokecenter::UNKNOWN},
            {2, {}, MesagozaPokecenter::UNKNOWN},
            {2, {{3, 2}}, MesagozaPokecenter::UNKNOWN},
            //  In front of the Academy, between the two.
            {2, {{12, -122}, {423, -77}}, MesagozaPokecenter::UNKNOWN},
        };
        for (size_t c = 0; c < cases.size(); c++){
            if (mesagoza_pokecenter_from_map(cases[c].zoom_level, cases[c].icons) != cases[c].expected){
                return "Case " + std::to_string(c);
            }
        }
        return true;
    }
};

}

void add_tests_AutoStory_Segment_10(UnitTestDatabase& database){
    database.add<Test_MesagozaPokecenter>();
}


}
}
}
