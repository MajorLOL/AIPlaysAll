/*  BDSP Static Spot Navigation
 *
 *  From: AIPlaysAll
 *
 *  The way into the Mystery Space is ported from dayfine/GamePilot (MIT), with its timings.
 *
 */

#include <algorithm>
#include <chrono>
#include "Common/Cpp/PrettyPrint.h"
#include "CommonTools/VisualDetector.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonBDSP/PokemonBDSP_Navigation.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP_StaticSpotNavigation.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;
using namespace std::chrono_literals;


//  Walk until the screen fades to black or white, and wait until the next area shows.
static bool walk_through_entrance(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    const JoystickPosition& direction, Milliseconds timeout, std::string& failure
){
    BlackScreenWatcher black(
        COLOR_RED, {0.1, 0.1, 0.8, 0.8}, 100, 10,
        BlackScreenWatcher::FinderType::PRESENT, 0ms
    );
    DetectorToFinder<WhiteScreenDetector> white(
        "WhiteScreenWatcher", DetectorToFinder<WhiteScreenDetector>::FinderType::PRESENT, 0ms
    );
    int ret = run_until<ProControllerContext>(
        env.console, context,
        [direction, timeout](ProControllerContext& scope){
            pbf_move_left_joystick(scope, direction, timeout, 0ms);
        },
        {{black, 15ms}, {white, 15ms}}
    );
    if (ret < 0){
        failure = "the screen never faded at the entrance";
        return false;
    }
    double faded_seconds = wait_until_shown(
        env.console, context, current_time(), ret == 1 ? ScreenFade::White : ScreenFade::Black
    );
    if (faded_seconds < 0){
        failure = "the screen stayed faded at the entrance";
        return false;
    }
    env.log("The next area showed " + tostr_default(faded_seconds) + "s after the screen faded.");
    return true;
}

//  At the pedestal, turn to it and put the slate in.
//  The presses and the wait are fixed, as GamePilot has them: they brought the player
//  into the Mystery Space on a real Switch.
static void insert_slate(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    env.log("Putting the slate in the pedestal.", COLOR_BLUE);
    //  The pedestal is in the way, so this only turns.
    pbf_press_dpad(context, DPAD_UP, 200ms, 250ms);
    for (size_t c = 0; c < 4; c++){
        pbf_press_button(context, BUTTON_A, 120ms, 1500ms);
    }
    for (size_t c = 0; c < 5; c++){
        pbf_press_button(context, BUTTON_B, 120ms, 1500ms);
    }
    pbf_wait(context, 8000ms);
    context.wait_for_all_requests();
}

//  In the Spear Pillar, walk up until the game asks about the Azure Flute, and play it.
static bool play_azure_flute(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, std::string& failure
){
    ShortDialogWatcher asked;
    int ret = run_until<ProControllerContext>(
        env.console, context,
        [](ProControllerContext& scope){
            pbf_move_left_joystick(scope, {0, +1}, 15000ms, 0ms);
        },
        {asked}
    );
    if (ret < 0){
        failure = "the game never asked to play the Azure Flute";
        return false;
    }
    env.log("Playing the Azure Flute.", COLOR_BLUE);
    pbf_mash_button(context, BUTTON_A, 4s);
    //  The stairs take about 30 s to appear.
    pbf_wait(context, 32s);
    context.wait_for_all_requests();
    return true;
}


bool walk_to_static_spot(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    StaticEntrance entrance, const StaticEncounter& encounter, std::string& failure
){
    if (!close_overworld_dialog(env.console, context)){
        failure = "the dialogue box would not close";
        return false;
    }

    switch (entrance){
    case StaticEntrance::Slate:
        insert_slate(env, context);
        break;
    case StaticEntrance::WalkUp:
        if (!walk_through_entrance(env, context, {0, +1}, 10000ms, failure)){
            return false;
        }
        break;
    case StaticEntrance::WalkDown:
        if (!walk_through_entrance(env, context, {0, -1}, 10000ms, failure)){
            return false;
        }
        break;
    case StaticEntrance::AzureFlute:
        if (!walk_through_entrance(env, context, {0, +1}, 10000ms, failure)
            || !play_azure_flute(env, context, failure)
            || !walk_through_entrance(env, context, {0, +1}, 30000ms, failure)
        ){
            return false;
        }
        break;
    case StaticEntrance::SameArea:
        break;
    }

    for (const StaticEncounterStep& step : encounter.walk_to_pokemon){
        pbf_press_dpad(context, step.direction, step.hold, step.release);
    }
    context.wait_for_all_requests();
    return true;
}


bool turn_and_talk_to_static_pokemon(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    DpadPosition toward_pokemon, uint8_t presses,
    WallClock deadline, std::string& failure
){
    context.wait_for_all_requests();
    WallClock began = current_time();
    //  The same presses as TargetAdvancer::static_interact():
    //  hold toward the Pokemon over the B press, so no idle animation starts in between.
    //  This only walks into the Pokemon.
    //  An A press while the box is still up would only close it, so A comes 800ms after B.
    ssf_press_dpad(context, toward_pokemon, 200ms, 1500ms, 0ms);
    ssf_press_button(context, BUTTON_B, 800ms, 80ms, 0ms);
    if (presses > 0){
        ssf_press_button(context, BUTTON_A, 0ms, 80ms, 0ms);
    }
    pbf_wait(context, 500ms);

    DetectorToFinder<ShortDialogDetector> closed(
        "ShortDialogClosed", DetectorToFinder<ShortDialogDetector>::FinderType::GONE, 100ms
    );
    if (wait_until(env.console, context, std::min(began + 1500ms, deadline), {{closed}}) < 0){
        failure = "the menu's dialogue box did not close";
        return false;
    }
    context.wait_for_all_requests();
    if (presses == 0){
        env.log("Turned to the " + STRING_POKEMON + ".", COLOR_BLUE);
        return true;
    }

    ShortDialogWatcher dialog;
    if (wait_until(env.console, context, deadline, {{dialog}}) < 0){
        failure = "the " + STRING_POKEMON + "'s dialogue box did not come up in time";
        return false;
    }
    for (uint8_t c = 1; c < presses; c++){
        //  Leave time for the text, so no press is lost.
        pbf_wait(context, 1200ms);
        pbf_press_button(context, BUTTON_A, 80ms, 220ms);
    }
    context.wait_for_all_requests();
    if (current_time() > deadline){
        failure = "the talk took too long";
        return false;
    }
    env.log("Talked to the " + STRING_POKEMON + ".", COLOR_BLUE);
    return true;
}


}
}
}
