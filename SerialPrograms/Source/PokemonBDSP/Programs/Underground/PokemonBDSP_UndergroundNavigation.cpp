/*  Underground Navigation
 *
 *  From: AIPlaysAll
 *
 *  Ported from dayfine/GamePilot (MIT).
 *
 */

#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonBDSP/PokemonBDSP_Navigation.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP/Inference/PokemonBDSP_MenuDetector.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_BattleMenuDetector.h"
#include "PokemonBDSP/Inference/Underground/PokemonBDSP_MiningGrid.h"
#include "PokemonBDSP/Inference/Underground/PokemonBDSP_UndergroundReader.h"
#include "PokemonBDSP/Programs/PokemonBDSP_GameNavigation.h"
#include "PokemonBDSP/Programs/PokemonBDSP_RunFromBattle.h"
#include "PokemonBDSP_UndergroundNavigation.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{


const ImageFloatBox FADE_BOX(0.1, 0.1, 0.8, 0.8);

BlackScreenWatcher black_watcher(){
    return BlackScreenWatcher(
        COLOR_RED, FADE_BOX, 100, 10,
        BlackScreenWatcher::FinderType::PRESENT, 80ms
    );
}
BlackScreenWatcher black_gone_watcher(){
    return BlackScreenWatcher(
        COLOR_RED, FADE_BOX, 100, 10,
        BlackScreenWatcher::FinderType::GONE, 200ms
    );
}

DpadPosition dpad_of(MapDirection direction){
    switch (direction){
    case MapDirection::North:   return DPAD_UP;
    case MapDirection::East:    return DPAD_RIGHT;
    case MapDirection::South:   return DPAD_DOWN;
    case MapDirection::West:    return DPAD_LEFT;
    }
    return DPAD_NONE;
}

void tap_dpad(ProControllerContext& context, DpadPosition position, int times){
    for (int c = 0; c < times; c++){
        pbf_press_dpad(context, position, 112ms, 184ms);
    }
}


bool wait_until_not_black(VideoStream& stream, ProControllerContext& context){
    BlackScreenWatcher shown = black_gone_watcher();
    if (wait_until(stream, context, 8000ms, {{shown, 15ms}}) < 0){
        stream.log("The screen stayed black after a doorway.", COLOR_RED);
        return false;
    }
    return true;
}

//  Walk through a doorway. False if the screen did not fade.
bool cross_doorway(
    VideoStream& stream, ProControllerContext& context,
    MapDirection direction, Milliseconds hold
){
    context.wait_for_all_requests();
    BlackScreenWatcher black = black_watcher();
    int ret = run_until<ProControllerContext>(
        stream, context,
        [direction, hold](ProControllerContext& subcontext){
            pbf_press_dpad(subcontext, dpad_of(direction), hold, 0ms);
        },
        {{black, 15ms}}
    );
    return ret >= 0 && wait_until_not_black(stream, context);
}

//  Both doorways are on the left side of the tunnel.
bool enter_hideaway(VideoStream& stream, ProControllerContext& context){
    if (cross_doorway(stream, context, MapDirection::West, 2800ms)){
        return true;
    }
    stream.log("Not in front of the doorway. Trying one square further each time.");
    for (MapDirection direction : {MapDirection::South, MapDirection::North, MapDirection::North}){
        pbf_press_dpad(context, dpad_of(direction), 350ms, 250ms);
        if (cross_doorway(stream, context, MapDirection::West, 1050ms)){
            return true;
        }
    }
    return false;
}

//  Take off and dive. Oreburgh City is above the tunnel.
void fly_to_oreburgh(VideoStream& stream, ProControllerContext& context){
    stream.log("Flying to Oreburgh City...");
    overworld_to_menu(stream, context);
    pbf_press_button(context, BUTTON_PLUS, 120ms, 3000ms);
    //  To the upper left corner of the map, and from there to the city.
    pbf_press_dpad(context, DPAD_UP, 3500ms, 250ms);
    pbf_press_dpad(context, DPAD_LEFT, 3500ms, 250ms);
    tap_dpad(context, DPAD_RIGHT, 10);
    tap_dpad(context, DPAD_DOWN, 14);
    pbf_press_button(context, BUTTON_A, 120ms, 1000ms);
    pbf_press_button(context, BUTTON_A, 120ms, 0ms);
    context.wait_for_all_requests();

    BlackScreenWatcher black = black_watcher();
    BlackScreenWatcher shown = black_gone_watcher();
    if (wait_until(stream, context, 15000ms, {{black, 15ms}}) < 0 ||
        wait_until(stream, context, 15000ms, {{shown, 15ms}}) < 0
    ){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "Flying to Oreburgh City did not work. Start the program in the Grand Underground instead.",
            stream
        );
    }
    pbf_wait(context, 1200ms);
}
void use_explorer_kit(
    VideoStream& stream, ProControllerContext& context, ShortcutDirectionOption& explorer_kit
){
    stream.log("Using the Explorer Kit...");
    explorer_kit.run(context, 1500ms);
    pbf_press_button(context, BUTTON_A, 120ms, 1000ms);
    //  The third choice: alone.
    tap_dpad(context, DPAD_DOWN, 2);
    pbf_press_button(context, BUTTON_A, 120ms, 1500ms);
    pbf_press_button(context, BUTTON_A, 120ms, 1500ms);
    context.wait_for_all_requests();

    UndergroundWatcher underground;
    if (wait_until(stream, context, 25000ms, {underground}) < 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "The Explorer Kit did not lead to the Grand Underground. Is its shortcut set right?",
            stream
        );
    }
    pbf_wait(context, 1200ms);
}


}  //  namespace



VideoSnapshot underground_snapshot(VideoStream& stream, ProControllerContext& context){
    context.wait_for_all_requests();
    for (size_t c = 0; c < 10; c++){
        VideoSnapshot screen = stream.video().snapshot();
        if (screen){
            return screen;
        }
        context.wait_for(200ms);
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::NO_ERROR_REPORT,
        "There is no picture from the console.",
        stream
    );
}


void underground_run(ProControllerContext& context, MapDirection direction, Milliseconds hold){
    if (hold <= 0ms){
        return;
    }
    pbf_controller_state(context, BUTTON_B, dpad_of(direction), {0, 0}, {0, 0}, hold);
    pbf_wait(context, 250ms);
}
void underground_run(ProControllerContext& context, const std::vector<TimedRun>& runs){
    for (const TimedRun& run : runs){
        underground_run(context, run.direction, run.hold);
    }
}

bool underground_run_until_faded(
    VideoStream& stream, ProControllerContext& context, MapDirection direction, Milliseconds hold
){
    context.wait_for_all_requests();
    BlackScreenWatcher black = black_watcher();
    return run_until<ProControllerContext>(
        stream, context,
        [direction, hold](ProControllerContext& subcontext){
            underground_run(subcontext, direction, hold);
        },
        {{black, 15ms}}
    ) >= 0;
}

bool leave_hideaway(VideoStream& stream, ProControllerContext& context, size_t& battles){
    if (!wait_until_not_black(stream, context)){
        return false;
    }
    const bool faded = cross_doorway(stream, context, MapDirection::East, 2800ms);

    //  A battle fades to black as well, so look for the counter of the Underground.
    UndergroundWatcher underground;
    if (faded && wait_until(stream, context, 5000ms, {underground}) >= 0){
        return true;
    }
    BattleMenuWatcher battle(BattleType::STANDARD);
    if (wait_until(stream, context, 20000ms, {battle}) < 0){
        return false;
    }
    flee_underground_battle(stream, context);
    battles++;
    return cross_doorway(stream, context, MapDirection::East, 2800ms);
}

void underground_run_to_door(
    VideoStream& stream, ProControllerContext& context, const std::vector<TimedRun>& runs, size_t& battles
){
    for (size_t c = 0; c < runs.size(); c++){
        const TimedRun& run = runs[c];
        if (c + 1 < runs.size() || run.direction != MapDirection::West){
            underground_run(context, run.direction, run.hold);
        }else if (underground_run_until_faded(stream, context, run.direction, run.hold)){
            stream.log("Ran through the doorway. Going back.");
            if (!leave_hideaway(stream, context, battles)){
                stream.log("Could not leave the Pokemon Hideaway.", COLOR_RED);
            }
        }
    }
    context.wait_for_all_requests();
}

void home_to_south_door(VideoStream& stream, ProControllerContext& context, const RunTiming& timing){
    stream.log("Going to the south doorway: north, east, south, west.");
    const auto scaled = [&](int hold){ return Milliseconds(hold * timing.percent / 100); };
    size_t battles = 0;
    underground_run_to_door(
        stream, context, {
            {MapDirection::North, scaled(2600)},
            {MapDirection::East, scaled(6000)},
            {MapDirection::South, scaled(11500)},
            {MapDirection::West, scaled(6500)},
        }, battles
    );
}


bool clear_dialog(VideoStream& stream, ProControllerContext& context, Button button, size_t presses){
    ShortDialogDetector dialog;
    for (size_t c = 0; c <= presses; c++){
        if (!dialog.detect(underground_snapshot(stream, context))){
            return true;
        }
        if (c < presses){
            pbf_press_button(context, button, 160ms, 500ms);
        }
    }
    stream.log("A dialog does not go away.", COLOR_RED);
    return false;
}


bool is_at_dig(const ImageViewRGB32& screen){
    return MiningWallDetector().detect(screen) && !MenuDetector().detect(screen);
}

bool is_battle_menu(const ImageViewRGB32& screen){
    return BattleMenuDetector(BattleType::STANDARD).detect(screen);
}
void flee_underground_battle(VideoStream& stream, ProControllerContext& context){
    stream.log("In a battle with a wild Pokemon. Running away...", COLOR_ORANGE);
    const size_t ATTEMPTS = 5;
    for (size_t c = 0; c < ATTEMPTS; c++){
        context.wait_for_all_requests();
        BattleMenuWatcher battle(BattleType::STANDARD);
        UndergroundWatcher underground(1000ms);
        const int ret = wait_until(stream, context, 20000ms, {battle, underground});
        if (ret == 1){
            return;
        }
        if (ret < 0){
            break;
        }
        //  Up from the first choice is the last one: Run.
        pbf_press_dpad(context, DPAD_UP, 160ms, 220ms);
        if (run_from_battle(stream, context, 8000ms)){
            return;
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "Running from a battle did not work.",
        stream
    );
}


void enter_underground(
    VideoStream& stream, ProControllerContext& context,
    ShortcutDirectionOption& explorer_kit, const RunTiming& timing
){
    if (!UndergroundDetector().detect(underground_snapshot(stream, context))){
        if (explorer_kit.get() == ShortcutDirection::NONE){
            throw UserSetupError(
                stream.logger(),
                "Start this program in the Grand Underground, or choose the shortcut of the Explorer Kit in the options. "
                "If you are in the Grand Underground: the Diglett counter (such as 12/40) below the small map was not seen."
            );
        }
        fly_to_oreburgh(stream, context);
        use_explorer_kit(stream, context, explorer_kit);
    }
    home_to_south_door(stream, context, timing);
}


DoorwayBounce bounce_doorway(
    VideoStream& stream, ProControllerContext& context,
    const RingTile& door, const RunTiming& timing
){
    DoorwayBounce ret;
    ret.door = door;
    stream.log("Through the doorway and back, for new dig spots.");
    const auto in_and_out = [&]{
        return enter_hideaway(stream, context) && leave_hideaway(stream, context, ret.battles);
    };
    if (!in_and_out()){
        stream.log("That did not work. Going to the south doorway to try again.", COLOR_ORANGE);
        clear_dialog(stream, context, BUTTON_B);
        home_to_south_door(stream, context, timing);
        ret.door = RING_SOUTH_DOOR;
        if (!in_and_out()){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "The doorway of the Pokemon Hideaway was not found.",
                stream
            );
        }
    }
    context.wait_for(1000ms);
    return ret;
}


std::vector<RingTarget> open_underground_map(VideoStream& stream, ProControllerContext& context){
    pbf_press_button(context, BUTTON_Y, 120ms, 800ms);
    pbf_press_button(context, BUTTON_A, 120ms, 1500ms);
    std::vector<RingTarget> ret;
    {
        const VideoSnapshot screen = underground_snapshot(stream, context);
        ret = read_underground_map(screen);
    }
    pbf_press_button(context, BUTTON_B, 120ms, 800ms);
    pbf_press_button(context, BUTTON_B, 120ms, 800ms);
    context.wait_for_all_requests();
    stream.log("Dig spots on the map: " + to_string(ret));
    return ret;
}


bool save_in_underground(VideoStream& stream, ProControllerContext& context){
    stream.log("Saving the game...");
    try{
        save_game(stream, context);
        context.wait_for_all_requests();
        return clear_dialog(stream, context, BUTTON_B);
    }catch (OperationFailedException& e){
        stream.log("Saving did not work: " + e.message(), COLOR_RED);
        pbf_mash_button(context, BUTTON_B, 5000ms);
        context.wait_for_all_requests();
        return false;
    }
}


void recover_in_underground(VideoStream& stream, ProControllerContext& context, const RunTiming& timing){
    if (is_battle_menu(underground_snapshot(stream, context))){
        flee_underground_battle(stream, context);
    }
    if (is_at_dig(underground_snapshot(stream, context))){
        //  Bring the wall down: there is no way out of it.
        stream.log("Still at a wall. Hitting it until it comes down.");
        for (size_t c = 0; c < 60 && is_at_dig(underground_snapshot(stream, context)); c++){
            pbf_press_button(context, BUTTON_A, 80ms, 1200ms);
        }
        pbf_mash_button(context, BUTTON_A, 10000ms);
    }
    pbf_mash_button(context, BUTTON_B, 5000ms);
    context.wait_for_all_requests();
    home_to_south_door(stream, context, timing);
}


}
}
}
