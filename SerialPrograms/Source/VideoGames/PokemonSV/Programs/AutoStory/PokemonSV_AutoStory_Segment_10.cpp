/*  AutoStory
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Exceptions/UnexpectedBattleException.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/Tools/ErrorDumper.h"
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



namespace{

//  How large the map is at each zoom level, next to level 2. 0 at level 0, where the Pokemon Centers
//  of Mesagoza are one icon.
double map_scale(int zoom_level){
    switch (zoom_level){
    case 1: return 1 / 2.32;
    case 2: return 1;
    case 3: return 1 / 0.543;
    default: return 0;
    }
}

}

MesagozaPokecenter mesagoza_pokecenter_from_map(
    int zoom_level, const std::vector<std::pair<double, double>>& pokecenters
){
    const double scale = map_scale(zoom_level);
    if (scale == 0){
        return MesagozaPokecenter::UNKNOWN;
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

std::optional<MesagozaSpot> mesagoza_spot_from_map(
    int zoom_level, const std::vector<std::pair<double, double>>& pokecenters
){
    if (map_scale(zoom_level) == 0){
        return std::nullopt;
    }
    const double to_level_3 = map_scale(3) / map_scale(zoom_level);
    std::optional<MesagozaSpot> ret;
    for (const std::pair<double, double>& icon : pokecenters){
        const MesagozaSpot spot{-icon.first * to_level_3, -icon.second * to_level_3};
        //  Between the west one and the other side of its bridge. The east one is 757 pixels
        //  further, the south one 838 lower, and that of Area Two is on the left.
        if (spot.x > 40 || spot.x < -720 || spot.y < -130 || spot.y > 230){
            continue;
        }
        if (!ret || spot.x > ret->x){
            ret = spot;
        }
    }
    return ret;
}

namespace{

struct PokecentersOnMap{
    int zoom_level = -1;
    std::vector<std::pair<double, double>> icons;   //  From the player, in pixels of 1920x1080.
};

PokecentersOnMap read_pokecenters_on_map(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    PokecentersOnMap ret;
    handle_unexpected_battles(env.program_info(), env.console, context,
    [&](const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
        open_map_from_overworld(info, stream, context, false);
        //  At level 0 the Pokemon Centers of Mesagoza are one icon. At level 3 one can be outside
        //  the picture.
        ret.zoom_level = read_map_zoom_level(stream.video().snapshot());
        if (ret.zoom_level == 0 || ret.zoom_level == 3){
            press_map_zoom(stream, context, ret.zoom_level == 0 ? BUTTON_ZR : BUTTON_ZL, 320ms, 800ms);
            ret.zoom_level = read_map_zoom_level(stream.video().snapshot());
        }
        ret.icons.clear();
        for (const ImageFloatBox& icon : get_flypoint_locations(info, stream, context, FlyPoint::POKECENTER)){
            ret.icons.emplace_back(
                (icon.x + icon.width / 2 - 0.5) * 1920,
                (icon.y + icon.height / 2 - 0.5) * 1080
            );
        }
        leave_phone_to_overworld(info, stream, context);
    });
    return ret;
}

//  The map tells at which Pokemon Center of Mesagoza the player is: at the west one the east one is
//  on its right, and the other way around.
MesagozaPokecenter find_mesagoza_pokecenter(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    const PokecentersOnMap map = read_pokecenters_on_map(env, context);
    return mesagoza_pokecenter_from_map(map.zoom_level, map.icons);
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

//  How far past the target the marker goes. Not on an icon: A opens a menu there, or flies. And not
//  on the last marker: A takes it away.
double marker_past_target(
    const MesagozaSpot& target, double direction_x, double direction_y,
    const std::optional<MesagozaSpot>& last_marker
){
    std::vector<MesagozaSpot> avoid{
        {0, 0}, {-685, +128}, {-958, +166},     //  Fly points.
        {-318, +30}, {-175, +24}, {-159, +75}, {-291, +111}, {-127, +122}, {-282, +214}, {-267, +263},  //  Shops.
    };
    if (last_marker){
        avoid.emplace_back(*last_marker);
    }
    double ret = 0;
    double best = 0;
    for (double past = 130; past <= 400; past += 30){
        double closest = 70;
        for (const MesagozaSpot& icon : avoid){
            closest = std::min(closest, std::hypot(
                target.x + direction_x * past - icon.x,
                target.y + direction_y * past - icon.y
            ));
        }
        if (best < closest){
            best = closest;
            ret = past;
        }
    }
    return ret;
}

//  Ride to a spot in the west of Mesagoza. The map tells after each part where the player is: how
//  far a ride goes is never the same, with people, stairs and a slow console on the way.
//  Returns false if the player does not get there.
bool ride_to_mesagoza_spot(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const MesagozaSpot& target, double tolerance, size_t max_parts,
    std::optional<MesagozaSpot>& last_marker
){
    const double RIDE_PIXELS_PER_SECOND = 27;
    const double CURSOR_PIXELS_PER_SECOND = 862;
    std::optional<MesagozaSpot> last;
    double last_distance = 0;
    size_t blocked = 0;
    for (size_t part = 0;; part++){
        const PokecentersOnMap map = read_pokecenters_on_map(env, context);
        const std::optional<MesagozaSpot> spot = mesagoza_spot_from_map(map.zoom_level, map.icons);
        if (!spot){
            env.console.log("The Pokemon Center in the west of Mesagoza is not on the map.", COLOR_RED);
            return false;
        }
        const double x = target.x - spot->x;
        const double y = target.y - spot->y;
        const double distance = std::hypot(x, y);
        env.console.log(
            "On the map: " + std::to_string((int)-spot->x) + " west and " + std::to_string((int)spot->y) +
            " south of the Pokemon Center in the west of Mesagoza. To go: " + std::to_string((int)distance) + "."
        );
        if (distance <= tolerance){
            return true;
        }
        if (part >= max_parts){
            env.console.log("The player does not get there.", COLOR_RED);
            return false;
        }
        const bool stuck = last && std::hypot(spot->x - last->x, spot->y - last->y) < std::min(last_distance / 3, 8.);
        last = spot;
        last_distance = distance;

        const double past = marker_past_target(target, x / distance, y / distance, last_marker);
        last_marker = MesagozaSpot{target.x + x / distance * past, target.y + y / distance * past};
        const double largest = std::max(std::abs(x), std::abs(y));
        const Milliseconds hold((int64_t)((distance + past) * largest / distance / CURSOR_PIXELS_PER_SECOND * 1000));
        handle_unexpected_battles(env.program_info(), env.console, context,
        [&](const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
            realign_player(
                info, stream, context, PlayerRealignMode::REALIGN_NEW_MARKER,
                x / largest, -y / largest, hold
            );
        });
        try{
            do_action_and_monitor_for_battles_early(env.program_info(), env.console, context,
            [&](const ProgramInfo&, VideoStream& stream, ProControllerContext& context){
                if (stuck){
                    stream.log("The player did not get further. Going around what is in the way.", COLOR_ORANGE);
                    pbf_move_left_joystick(
                        context, {blocked % 2 == 0 ? +1. : -1., 0},
                        Milliseconds(480 + 160 * (blocked / 2)), 240ms
                    );
                    blocked++;
                }
                const double seconds = std::min(distance / RIDE_PIXELS_PER_SECOND + 0.2, 6.);
                pbf_move_left_joystick(context, {0, +1}, Milliseconds((int64_t)(seconds * 1000)), 640ms);
                context.wait_for_all_requests();
            });
        }catch (UnexpectedBattleException&){
            run_wild_battle_press_A(env.console, context, BattleStopCondition::STOP_OVERWORLD);
            get_on_ride(env.program_info(), env.console, context);
        }
    }
}

//  Jump over the low wall, with the player in front of it and the camera to the north. The fall
//  into the water ends at the gate, after a black screen.
//  On a Switch 1 with a game older than 2.0.1 the player got above the wall, but came down again
//  on the same side: the stick went back to the middle 800 ms after the start of the jump, and by
//  then the player was only just above it (29 December 2026). So hold it until after the landing.
//  Where the player jumps differs from one time to the next, and is a little more to the left each
//  time: the pillars in the wall are higher.
bool jump_over_mesagoza_wall(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    struct Jump{ Milliseconds left, back, run; };
    const std::vector<Jump> JUMPS{
        {0ms, 0ms, 400ms},      //  While riding.
        {0ms, 0ms, 1200ms},     //  Against the wall.
        {200ms, 960ms, 320ms},
        {200ms, 1120ms, 320ms},
        {200ms, 480ms, 1200ms},
        {200ms, 800ms, 320ms},
        {200ms, 1280ms, 320ms},
        {200ms, 480ms, 1200ms},
    };
    BlackScreenOverWatcher black_screen(COLOR_RED, { 0.2, 0.2, 0.6, 0.6 });
    context.wait_for_all_requests();
    int ret = run_until<ProControllerContext>(
        env.console, context,
        [&](ProControllerContext& context){
            for (const Jump& jump : JUMPS){
                if (jump.left > 0ms){
                    pbf_move_left_joystick(context, {-1, 0}, jump.left, 400ms);
                }
                if (jump.back > 0ms){
                    pbf_move_left_joystick(context, {0, -1}, jump.back, 240ms);
                }
                pbf_controller_state(context, BUTTON_NONE, DPAD_NONE, {0, +1}, {0, 0}, jump.run);
                pbf_controller_state(context, BUTTON_B, DPAD_NONE, {0, +1}, {0, 0}, 800ms);
                pbf_controller_state(context, BUTTON_NONE, DPAD_NONE, {0, +1}, {0, 0}, 1600ms);
                pbf_wait(context, 3000ms);
                context.wait_for_all_requests();
            }
            context.wait_for(5000ms);
        },
        { black_screen }
    );
    return ret == 0;
}

//  Out of the city on the road: past the house, to the gate and over the bridge, to the fly point
//  on the other side.
void ride_through_mesagoza_west_gate(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    std::optional<MesagozaSpot>& last_marker
){
    struct Part{ MesagozaSpot spot; double tolerance; };
    const std::vector<Part> ROAD{
        {{-278, 0}, 14},        //  In front of the low wall.
        {{-272, +36}, 10},      //  Between the house and the block of houses.
        {{-300, +88}, 14},
        {{-304, +132}, 8},      //  Where the road to the gate begins.
        {{-412, +134}, 30},     //  The gate.
        {{-680, +131}, 14},     //  The fly point.
    };
    //  The jump can have worked after all.
    const PokecentersOnMap map = read_pokecenters_on_map(env, context);
    const std::optional<MesagozaSpot> start = mesagoza_spot_from_map(map.zoom_level, map.icons);
    for (const Part& part : ROAD){
        if (start && start->x < -430 && part.spot.x > start->x){
            continue;
        }
        if (!ride_to_mesagoza_spot(env, context, part.spot, part.tolerance, 12, last_marker)){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "checkpoint_21(): Failed to jump the West Mesagoza wall, and to ride through the gate.",
                env.console
            );
        }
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

        //  Further to the east the wall in the north is that of the city, and too high.
        std::optional<MesagozaSpot> last_marker;
        ride_to_mesagoza_spot(env, context, {-278, 0}, 12, 5, last_marker);

        // turn towards wall
        realign_player(env.program_info(), env.console, context, PlayerRealignMode::REALIGN_NEW_MARKER, 0, +1, 400ms);
        // run and jump over wall
        if (!jump_over_mesagoza_wall(env, context)){
            env.console.log("Failed to jump the West Mesagoza wall. Riding through the gate instead.", COLOR_RED);
            dump_image(env.logger(), env.program_info(), env.console.video(), "MesagozaWestWall");
            ride_through_mesagoza_west_gate(env, context, last_marker);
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

class Test_MesagozaSpot : public UnitTest{
public:
    Test_MesagozaSpot() : UnitTest("PokemonSV::AutoStory - where the player is in the west of Mesagoza") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        using Icons = std::vector<std::pair<double, double>>;
        struct Case{ int zoom_level; Icons icons; std::optional<MesagozaSpot> expected; };
        const std::vector<Case> cases{
            //  On a Switch: in front of the wall of the city, and then of the low wall.
            {3, {{216, -14}}, MesagozaSpot{-216, 14}},
            {2, {{139, -8}, {550, 37}}, MesagozaSpot{-256, 15}},
            {1, {{60, -3}, {237, 16}, {115, 193}}, MesagozaSpot{-256, 13}},
            //  On the other side of the bridge, with the one of Area Two on the left.
            {2, {{363, -73}, {774, -28}, {-305, 128}}, MesagozaSpot{-669, 134}},
            {1, {{157, -31}, {334, -12}, {-131, 56}}, MesagozaSpot{-671, 132}},
            //  At the Pokemon Center, with its icon behind the player.
            {2, {{411, 45}, {127, 455}}, std::nullopt},
            {3, {{757, 83}}, std::nullopt},
            {0, {{60, -3}}, std::nullopt},
            {-1, {{60, -3}}, std::nullopt},
            {2, {}, std::nullopt},
        };
        for (size_t c = 0; c < cases.size(); c++){
            const std::optional<MesagozaSpot> spot = mesagoza_spot_from_map(cases[c].zoom_level, cases[c].icons);
            if (spot.has_value() != cases[c].expected.has_value()){
                return "Case " + std::to_string(c);
            }
            if (spot && std::hypot(spot->x - cases[c].expected->x, spot->y - cases[c].expected->y) > 5){
                return "Case " + std::to_string(c) + ": " + std::to_string(spot->x) + ", " + std::to_string(spot->y);
            }
        }
        return true;
    }
};

class Test_MesagozaMarker : public UnitTest{
public:
    Test_MesagozaMarker() : UnitTest("PokemonSV::AutoStory - markers in the west of Mesagoza") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        //  To the wall, down to the road and over the bridge.
        const std::vector<MesagozaSpot> spots{
            {-216, 14}, {-278, 0}, {-272, 36}, {-300, 88}, {-304, 132}, {-412, 134}, {-680, 131}
        };
        const std::vector<MesagozaSpot> icons{{0, 0}, {-685, 128}, {-958, 166}, {-318, 30}, {-291, 111}, {-282, 214}};
        std::optional<MesagozaSpot> last;
        for (size_t c = 1; c < spots.size(); c++){
            const double distance = std::hypot(spots[c].x - spots[c - 1].x, spots[c].y - spots[c - 1].y);
            const double x = (spots[c].x - spots[c - 1].x) / distance;
            const double y = (spots[c].y - spots[c - 1].y) / distance;
            for (size_t part = 0; part < 3; part++){
                const double past = marker_past_target(spots[c], x, y, last);
                const MesagozaSpot marker{spots[c].x + x * past, spots[c].y + y * past};
                if (past < 130){
                    return "No marker for spot " + std::to_string(c);
                }
                for (const MesagozaSpot& icon : icons){
                    if (std::hypot(marker.x - icon.x, marker.y - icon.y) < 60){
                        return "On an icon at spot " + std::to_string(c);
                    }
                }
                if (last && std::hypot(marker.x - last->x, marker.y - last->y) < 60){
                    return "On the last marker at spot " + std::to_string(c);
                }
                last = marker;
            }
        }
        return true;
    }
};

}

void add_tests_AutoStory_Segment_10(UnitTestDatabase& database){
    database.add<Test_MesagozaPokecenter>();
    database.add<Test_MesagozaSpot>();
    database.add<Test_MesagozaMarker>();
}


}
}
}
