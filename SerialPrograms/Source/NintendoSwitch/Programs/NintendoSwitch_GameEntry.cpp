/*  Game Entry
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <atomic>
#include <optional>
#include "Common/Cpp/Exceptions.h"
#include "AIPlaysAll/AIPlaysAll_ButtonWatch.h"
#include "AIPlaysAll/AIPlaysAll_SwitchSaves.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramInfo.h"
#include "CommonFramework/Tools/ErrorDumper.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Controllers/PABotBase2/NintendoSwitch_PABotBase2_OemController.h"
#include "NintendoSwitch/Controllers/PABotBase2/NintendoSwitch2_PABotBase2_OemController.h"
#include "NintendoSwitch/Inference/NintendoSwitch_CheckOnlineDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_FailedToConnectDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_HomeMenuDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_CloseGameDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_StartGameUserSelectDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_UpdateNeededDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_UpdatePopupDetector.h"
#include "NintendoSwitch_GameEntry.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace NintendoSwitch{



//  AIPlaysAll: true for a controller that reads its player lights from the
//  console (the PABotBase2 wired and wireless controllers). For the others the
//  player number is always UNKNOWN.
static bool controller_reports_player_number(ProController& controller){
    return dynamic_cast<PABotBase2_OemController*>(&controller) != nullptr
        || dynamic_cast<NintendoSwitch2::PABotBase2_OemController*>(&controller) != nullptr;
}

//  AIPlaysAll: the console greeted the controller and gives it no player, also
//  not after the presses of require_player(): "Pro Controller Wired
//  Communication" is off, or the pairing is gone. (That the console refuses it
//  comes once, when it is plugged in, and not to a page that opens later.)
//  Empty for a controller that does not read its player lights.
template <typename OemControllerType>
static std::string not_taken_error(ProController& controller){
    auto* oem = dynamic_cast<OemControllerType*>(&controller);
    return oem == nullptr ? "" : AIPlaysAll::not_taken_error(oem->controller_type(), oem->error_string());
}
static std::string not_taken_error(ProController& controller){
    const std::string error = not_taken_error<PABotBase2_OemController>(controller);
    return error.empty() ? not_taken_error<NintendoSwitch2::PABotBase2_OemController>(controller) : error;
}

void require_player(
    Logger& logger,
    ProControllerContext& context,
    Button connect_button,
    ControllerPlayerNumber required
){
    logger.log("Connecting controller...");

    const std::string& required_str = player_number_to_string(required);

    ControllerPlayerNumber current = context->get_player_number(context);
    const std::string* current_str = &player_number_to_string(current);
    logger.log("Current Player Number: " + *current_str);

    //  AIPlaysAll: opening the serial port resets most ESP32 boards, so right
    //  after a program page opens the controller is plugged into the console
    //  anew and the console has not greeted it yet (UNKNOWN for ~1.5 s). A
    //  button pressed then is lost, and the first press after the greeting only
    //  makes the console take the controller as a player. Wait for the greeting,
    //  so the loop below presses the connect button until the player is right.
    if (current == ControllerPlayerNumber::UNKNOWN && controller_reports_player_number(context.controller())){
        logger.log("The console has not greeted the controller yet (the board was just started). Waiting up to 5 seconds...", COLOR_ORANGE);
        WallClock deadline = current_time() + std::chrono::seconds(5);
        while (current == ControllerPlayerNumber::UNKNOWN && current_time() < deadline){
            pbf_wait(context, 250ms);
            context.wait_for_all_requests();
            current = context->get_player_number(context);
        }
        current_str = &player_number_to_string(current);
        logger.log("Current Player Number: " + *current_str);
    }

    if (current == ControllerPlayerNumber::UNKNOWN){
        if (connect_button != Button::BUTTON_NONE){
            pbf_press_button(context, connect_button, 40ms, 24ms);
            context.wait_for_all_requests();
        }
        return;
    }

    for (int retries = 0;; retries++){
        if (current == required){
            logger.log("Controller player matches required (" + *current_str + "). Continuing...", COLOR_BLUE);
            return;
        }

        if (connect_button == Button::BUTTON_NONE){
            throw UserSetupError(
                logger,
                "Please connect your controller to the console."
            );
        }

        if (current != ControllerPlayerNumber::DISCONNECTED){
            if (required == ControllerPlayerNumber::PLAYER1){
                throw UserSetupError(
                    logger,
                    "Controller is connected as the wrong player. Please disconnect all other controllers."
                );
            }else{
                throw UserSetupError(
                    logger,
                    "Controller is connected as the wrong player. Please reconnect to: " + required_str
                );
            }
        }

        if (retries >= 5){
            const std::string not_taken = not_taken_error(context.controller());
            if (!not_taken.empty()){
                throw UserSetupError(logger, not_taken);
            }
            if (required == ControllerPlayerNumber::PLAYER1){
                throw UserSetupError(
                    logger,
                    "Failed to connect controller after 5 tries. Please disconnect all other controllers."
                );
            }else{
                throw UserSetupError(
                    logger,
                    "Failed to connect controller after 5 tries."
                );
            }
        }

        logger.log("Attempt to connect controller...", COLOR_ORANGE);
        pbf_press_button(context, connect_button, 40ms, 360ms);
        context.wait_for_all_requests();

        current = context->get_player_number(context);
        current_str = &player_number_to_string(current);

        logger.log("Current Player Number: " + *current_str);
    }

}




//
//  ensure_at_home()
//

void go_home(ConsoleHandle& console, ProControllerContext& context){
    console.log("Going Home...");
    pbf_press_button(context, BUTTON_HOME, 160ms, 0ms);
    if (!console.video().snapshot()){
        pbf_wait(context, 640ms);
        return;
    }
    ensure_at_home(console, context);
}
void go_home(ConsoleHandle& console, JoyconContext& context){
    console.log("Going Home...");
    pbf_press_button(context, BUTTON_HOME, 160ms, 0ms);
    if (!console.video().snapshot()){
        pbf_wait(context, 640ms);
        return;
    }
    ensure_at_home(console, context);
}

template <typename ControllerContext>
void ensure_at_home(ConsoleHandle& console, ControllerContext& context, size_t retries){
    //  Feedback not available. Just assume we're already on Home.
    if (!console.video().snapshot()){
        pbf_wait(context, 640ms);
        return;
    }

    for (size_t attempts = 0; attempts < retries; attempts++){
        HomeMenuWatcher home_menu(console, false, COLOR_RED);
        context.wait_for_all_requests();
        int ret = wait_until(
            console, context, 5000ms,
            {home_menu}
        );
        if (ret == 0){
            console.log("Home detected.");
            //  While we're on the Home screen, we might as well read the
            //  console type as well.
            if (console.state().console_type_confirmed()){
                return;
            }
            ConsoleTypeDetector_Home detector(console);
            detector.detect_only(console.video().snapshot());
            detector.commit_to_cache();
            return;
        }
        console.log("Unable to detect Home. Pressing Home button...", COLOR_RED);
        pbf_press_button(context, BUTTON_HOME, 160ms, 160ms);
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "Unable to find Switch Home",
        console
    );
}

void ensure_at_home(ConsoleHandle& console, ProControllerContext& context, size_t retries){
    ensure_at_home<ProControllerContext>(console, context, retries);
}
void ensure_at_home(ConsoleHandle& console, JoyconContext& context, size_t retries){
    ensure_at_home<JoyconContext>(console, context, retries);
}


//
//  close_game_from_home()
//

void close_game_from_home_blind(ConsoleHandle& console, ProControllerContext& context){
    console.log("close_game_from_home_blind");
    ensure_at_home(console, context);

    //  Use mashing to ensure that the X press succeeds. If it fails, the SR
    //  will fail and can kill a den for the autohosts.

    // this sequence will close the game from the home screen,
    // regardless of whether the game is initially open or closed.

                                                    // if game initially open.  |  if game initially closed
    pbf_mash_button(context, BUTTON_X, 800ms);      // - Close game.            |  - does nothing
    ssf_press_dpad_ptv(context, DPAD_DOWN);         // - Does nothing.          |  - moves selector away from the closed game to avoid opening it.
    ssf_press_dpad_ptv(context, DPAD_DOWN);         // - Does nothing.          |  - Press Down a second time in case we drop one.
    pbf_mash_button(context, BUTTON_A, 400ms);      // - Confirm close game.    |  - opens an app on the home screen (e.g. Online)
    go_home(console, context);                      // - Does nothing.          |  - goes back to home screen.

    // fail-safe against button drops and unexpected error messages.
    pbf_mash_button(context, BUTTON_X, 400ms);
    pbf_mash_button(context, BUTTON_B, 2800ms);
}

void close_game_from_home_blind(ConsoleHandle& console, JoyconContext& context){
    console.log("close_game_from_home_blind");
    ensure_at_home(console, context);
    //  Use mashing to ensure that the X press succeeds. If it fails, the SR
    //  will fail and can kill a den for the autohosts.

    // this sequence will close the game from the home screen,
    // regardless of whether the game is initially open or closed.

                                                        // if game initially open.  |  if game initially closed
    pbf_mash_button(context, BUTTON_X, 800ms);          // - Close game.            |  - does nothing
    pbf_move_joystick(context, {0, -1}, 100ms, 10ms);   // - Does nothing.          |  - moves selector away from the closed game to avoid opening it.
    pbf_move_joystick(context, {0, -1}, 100ms, 10ms);   // - Does nothing.          |  - Press Down a second time in case we drop one.
    pbf_mash_button(context, BUTTON_A, 400ms);          // - Confirm close game.    |  - opens an app on the home screen (e.g. Online)
    go_home(console, context);                          // - Does nothing.          |  - goes back to home screen.

    // fail-safe against button drops and unexpected error messages.
    pbf_mash_button(context, BUTTON_X, 400ms);
    pbf_mash_button(context, BUTTON_B, 2000ms);
}

template <typename ControllerContext>
void close_game_from_home(ConsoleHandle& console, ControllerContext& context){
    if (!console.video().snapshot()){  // no visual feedback available
        close_game_from_home_blind(console, context);
        return;
    }

    console.log("close_game_from_home");
    ensure_at_home(console, context);

    // this sequence will close the game from the home screen,
    // regardless of whether the game is initially open or closed.
    bool seen_close_game = false;
    size_t times_seen_home_before = 0;
    while (true){
        context.wait_for_all_requests();

        CloseGameWatcher close_game(console);
        HomeMenuWatcher home(console);
        StartGameUserSelectWatcher user_select(console, COLOR_GREEN);
        int ret = wait_until(
            console, context,
            Seconds(10), 
            {
                close_game,
                home,
                user_select,
            }
        );

        switch(ret){
        case 0: // close_game
            console.log("Detected close game menu.");
            //  Don't mash here since it might mash you back into the game.
//            pbf_mash_button(context, BUTTON_A, ConsoleSettings::instance().CLOSE_GAME_DELAY);
            pbf_press_button(context, BUTTON_A, 160ms, ConsoleSettings::instance().CLOSE_GAME_DELAY);
            seen_close_game = true;
            continue;
        case 1: // home
            if (seen_close_game){ // successfully closed the game
                return;
            }

            if (times_seen_home_before == 0){  // Try closing the game
                pbf_mash_button(context, BUTTON_X, 800ms);
                times_seen_home_before++;
                continue;
            }

            if (times_seen_home_before == 1){  // The game not being selected can happen in Switch 2, when you touch the touchscreen on empty space on the Home screen.
                console.log("Failed to close game once. Either game is already closed, or the game is not selected.");
                ssf_issue_scroll(context, DPAD_DOWN, 24ms);     // moving the DPAD/joystick will allow the selection to come back.
                ssf_issue_scroll(context, DPAD_DOWN, 24ms);
                ssf_issue_scroll(context, DPAD_DOWN, 24ms);
                console.log("Click the Home button to ensure that current game is selected.");
                pbf_press_button(context, BUTTON_HOME, 160ms, 500ms);  // clicking home ensures that the cursor is selected on the current game.
                go_home(console, context);
                console.log("Try again to close the game.");
                pbf_mash_button(context, BUTTON_X, 800ms);   // try again to close the game.
                times_seen_home_before++;
                continue;
            }

            if (times_seen_home_before == 2){
                console.log("Game was already closed.");
                return;
            }

            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "close_game_from_home: Unexpected state.");  

        case 2:
            console.log("Detected user select. (unexpected)", COLOR_RED);
            pbf_mash_button(context, BUTTON_B, 500ms);
            seen_close_game = true;
            continue;

        default:
            pbf_press_button(context, BUTTON_HOME, 160ms, 500ms);
            console.log(
                "close_game_from_home(): Failed to detect either the Home screen or the Close game menu after 10 seconds.",
                COLOR_RED
            );
        }
    }

}

void close_game_from_home(ConsoleHandle& console, ProControllerContext& context){
    close_game_from_home<ProControllerContext>(console, context);
    //  AIPlaysAll: the save of a modded Switch is copied while the game is closed.
    AIPlaysAll::SwitchSaves::game_was_closed(console, context);
}

void close_game_from_home(ConsoleHandle& console, JoyconContext& context){
    close_game_from_home<JoyconContext>(console, context);
    AIPlaysAll::SwitchSaves::game_was_closed(console, context);
}


//
//  resume_game_from_home()
//

void resume_game_from_home(
    ConsoleHandle& console, ProControllerContext& context,
    bool skip_home_press
){
    if (!skip_home_press){
        pbf_press_button(context, BUTTON_HOME, 80ms, 80ms);
    }
    context.wait_for_all_requests();

    while (true){
        UpdateMenuWatcher update_detector(console);
        HomeMenuWatcher home_menu(console, false, COLOR_RED, std::chrono::milliseconds(5000));
        HomeMenuWatcher no_home_menu(console, true, COLOR_RED, std::chrono::milliseconds(1000));
        int ret = wait_until(
            console, context,
            std::chrono::milliseconds(30000),
            {
                update_detector,
                home_menu,
                no_home_menu,
            }
        );
        switch (ret){
        case 0:
            console.log("Detected update window.", COLOR_RED);
            pbf_press_dpad(context, DPAD_UP, 40ms, 40ms);
            pbf_press_dpad(context, DPAD_UP, 40ms, 40ms);
            pbf_press_button(context, BUTTON_A, 80ms, 4000ms);
            context.wait_for_all_requests();
            continue;
        case 1:
            console.log("Detected HOME menu. (unexpected)", COLOR_RED);
            pbf_press_button(context, BUTTON_HOME, 160ms, 5000ms);
            context.wait_for_all_requests();
            continue;
        case 2:
            console.log("No HOME detected. Assume entered game.", COLOR_BLUE);
            return;
        default:
            console.log("resume_game_from_home(): No recognized state after 30 seconds. Assume entered game.", COLOR_RED);
            return;
        }
    }
}
void resume_game_from_home(
    ConsoleHandle& console, JoyconContext& context,
    bool skip_home_press
){
    if (!skip_home_press){
        pbf_press_button(context, BUTTON_HOME, 20ms, 10ms);
    }
    context.wait_for_all_requests();

    while (true){
        {
            UpdateMenuWatcher update_detector(console);
            int ret = wait_until(
                console, context,
                std::chrono::milliseconds(1000),
                { update_detector }
            );
            if (ret == 0){
                console.log("Detected update window.", COLOR_RED);

                pbf_move_joystick(context, {0, +1}, 40ms, 40ms);
                pbf_move_joystick(context, {0, +1}, 40ms, 40ms);
                pbf_press_button(context, BUTTON_A, 10ms, 500ms);
                context.wait_for_all_requests();
                continue;
            }
        }

        //  In case we failed to enter the game.
        HomeMenuWatcher home_detector(console);
        if (home_detector.detect(console.video().snapshot())){
            console.log("Failed to re-enter game. Trying again...", COLOR_RED);
            pbf_press_button(context, BUTTON_HOME, 20ms, 10ms);
            continue;
        }else{
            break;
        }
    }
}



//
//  move_to_user()
//

uint8_t user_slot_to_use(ConsoleHandle& console, uint8_t user_slot){
    if (user_slot != 0){
        return user_slot;
    }
    user_slot = ConsoleSettings::instance().USER_PROFILE_POSITION;
    if (user_slot != 0){
        console.log(
            "Starting the game with user " + std::to_string(user_slot) +
            " (\"User Profile Position\" in Nintendo Switch > Nintendo Switch Settings)."
        );
    }else if (is_switch2(console.state().console_type())){
        console.log(
            "A Switch 2 starts a game with the first user. If another user plays, "
            "set \"User Profile Position\" in Nintendo Switch > Nintendo Switch Settings.",
            COLOR_BLUE
        );
    }
    return user_slot;
}

void move_to_user(ProControllerContext& context, uint8_t user_slot){
    if (user_slot != 0){
        //  Move to correct user.
        for (uint8_t c = 0; c < 9; c++){    //  Extra iteration in case one gets dropped.
            ssf_issue_scroll_ptv(context, DPAD_LEFT, 160ms, 160ms);
        }
        for (uint8_t c = 1; c < user_slot; c++){
            ssf_issue_scroll_ptv(context, DPAD_RIGHT, 160ms, 160ms);
        }
    }
}
void move_to_user(JoyconContext& context, uint8_t user_slot){
    if (user_slot != 0){
        //  Move to correct user.
        for (uint8_t c = 0; c < 9; c++){    //  Extra iteration in case one gets dropped.
            pbf_move_joystick(context, {-1, 0}, 160ms, 160ms);
        }
        for (uint8_t c = 1; c < user_slot; c++){
            pbf_move_joystick(context, {+1, 0}, 160ms, 160ms);
        }
    }
}



//
//  start_game_from_home_blind()
//

void start_game_from_home_blind(
    Logger& logger, ProControllerContext& context,
    bool tolerate_update_menu,
    uint8_t game_slot,
    uint8_t user_slot
){
    if (game_slot != 0){
        ssf_press_button(context, BUTTON_HOME, ConsoleSettings::instance().SETTINGS_TO_HOME_DELAY0, 160ms);
        for (uint8_t c = 1; c < game_slot; c++){
            ssf_press_dpad_ptv(context, DPAD_RIGHT, 80ms);
        }
    }

    if (tolerate_update_menu){
        if (ConsoleSettings::instance().START_GAME_REQUIRES_INTERNET){
            throw UserSetupError(
                logger,
                "Cannot have both \"Tolerate Update Menu\" and \"Start Game Requires Internet\" enabled at the same time without video feedback."
            );
        }

        //  If the update menu isn't there, these will get swallowed by the opening
        //  animation for the select user menu.
        pbf_press_button(context, BUTTON_A, 80ms, 1400ms);   //  Choose game
        pbf_press_dpad(context, DPAD_UP, 80ms, 0ms);    //  Skip the update window.
        move_to_user(context, user_slot);
    }

    Milliseconds start_game_mash = ConsoleSettings::instance().BLIND_START_GAME_MASH;

//    cout << "START_GAME_REQUIRES_INTERNET = " << ConsoleSettings::instance().START_GAME_REQUIRES_INTERNET << endl;
    if (!ConsoleSettings::instance().START_GAME_REQUIRES_INTERNET && user_slot == 0){
        //  Mash your way into the game.
        pbf_mash_button(context, BUTTON_A, start_game_mash);
    }else{
        pbf_press_button(context, BUTTON_A, 80ms, 1400ms);   //  Enter select user menu.
        move_to_user(context, user_slot);
        ssf_press_button_ptv(context, BUTTON_A, 160ms); //  Enter game

        //  Switch to mashing ZL instead of A to get into the game.
        //  Mash your way into the game.
        Milliseconds duration = start_game_mash;
        if (ConsoleSettings::instance().START_GAME_REQUIRES_INTERNET){
            //  Need to wait a bit longer for the internet check.
            duration += ConsoleSettings::instance().START_GAME_INTERNET_CHECK_DELAY0;
        }
//        pbf_mash_button(context, BUTTON_ZL, duration);
        pbf_wait(context, duration);
    }
    context.wait_for_all_requests();
}



//
//  answer_game_update()
//

static void choose_last_button(ProControllerContext& context){
    pbf_press_dpad(context, DPAD_DOWN, 160ms, 340ms);
    pbf_press_dpad(context, DPAD_RIGHT, 160ms, 340ms);
}
static void choose_last_button(JoyconContext& context){
    pbf_move_joystick(context, {0, -1}, 160ms, 340ms);
    pbf_move_joystick(context, {+1, 0}, 160ms, 340ms);
}

template <typename ControllerContext>
void answer_game_update(ConsoleHandle& console, ControllerContext& context, GameUpdateWindow window, size_t& times){
    const size_t LIMIT = 8;
    times++;
    //  A console without internet can show the window with only OK at each start of the game: a
    //  shiny hunt or a story would fill the disk with the same picture.
    static std::atomic<bool> has_picture_of_ok(false);
    if (times == 1 && (window != GameUpdateWindow::ONE_BUTTON || !has_picture_of_ok.exchange(true))){
        dump_image(console.logger(), ProgramInfo(), console.video(), "GameUpdateWindow");
    }
    if (times >= LIMIT){
        throw UserSetupError(
            console.logger(),
            "The console does not start the game: it keeps showing a window about the game or its update.\n\n"
            "The program never updates a game by itself, so it stopped. "
            "Start the game by hand, and start the program again when the game runs."
        );
    }

    const std::string count = " (window " + std::to_string(times) + " of at most " + std::to_string(LIMIT - 1) + ")";
    switch (window){
    case GameUpdateWindow::UPDATE_NEEDED:
        console.log("The console wants to update the game before it starts it. Closing that window with B" + count + ".", COLOR_RED);
        pbf_press_button(context, BUTTON_B, 160ms, 1840ms);
        break;
    case GameUpdateWindow::ONE_BUTTON:
        console.log("The console shows a message with only the button OK, such as \"There is no internet connection\". Pressing A" + count + ".", COLOR_RED);
        pbf_press_button(context, BUTTON_A, 160ms, 1840ms);
        break;
    case GameUpdateWindow::DOWNLOADING:{
        const VideoSnapshot screen = console.video().snapshot();
        if (!screen || !DownloadingDataDetector().detect(screen)){
            console.log("The window of the download of the game is gone.");
            return;
        }
        if (DownloadingDataDetector::start_software_is_chosen(screen)){
            console.log("An update of the game waits in the downloads. Starting the game without it" + count + ".", COLOR_RED);
            pbf_press_button(context, BUTTON_A, 160ms, 1840ms);
        }else if (DownloadingDataDetector::can_start_software(screen)){
            console.log("An update of the game waits in the downloads. Going to the button that starts the game without it" + count + ".", COLOR_RED);
            choose_last_button(context);
        }else{
            console.log("The console downloads data of the game and does not offer to start it. Closing that window with B" + count + ".", COLOR_RED);
            pbf_press_button(context, BUTTON_B, 160ms, 1840ms);
        }
        break;
    }
    }
    context.wait_for_all_requests();
}
void answer_game_update(ConsoleHandle& console, ProControllerContext& context, GameUpdateWindow window, size_t& times){
    answer_game_update<ProControllerContext>(console, context, window, times);
}
void answer_game_update(ConsoleHandle& console, JoyconContext& context, GameUpdateWindow window, size_t& times){
    answer_game_update<JoyconContext>(console, context, window, times);
}



//
//  start_game_from_home_with_inference()
//

template <
    typename ControllerContext,
    typename ScrollUp,
    typename ScrollRight
>
void start_game_from_home_with_inference(
    ConsoleHandle& console, ControllerContext& context,
    ScrollUp&& scroll_up,
    ScrollRight&& scroll_right,
    uint8_t game_slot,
    uint8_t user_slot
){
    context.wait_for_all_requests();
    {
        HomeMenuWatcher detector(console);
        int ret = run_until<ControllerContext>(
            console, context,
            [](ControllerContext& context){
                if (context.controller().performance_class() == ControllerPerformanceClass::SerialPABotBase_Wired){
                    pbf_mash_button(context, BUTTON_B, 10000ms);
                }else{
                    for (int c = 0; c < 10; c++){
                        pbf_press_button(context, BUTTON_B, 200ms, 800ms);
                    }
                }
            },
            { detector }
        );
        if (ret == 0){
            console.log("Detected Home screen.");
        }else{
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "start_game_from_home_with_inference(): Failed to detect Home screen after 10 seconds.",
                console
            );
        }
        context.wait_for(std::chrono::milliseconds(100));
    }

//    cout << "Game Slot = " << (int)game_slot << endl;
    if (game_slot != 0){
        ssf_press_button(context, BUTTON_HOME, ConsoleSettings::instance().SETTINGS_TO_HOME_DELAY0, 160ms);
        for (uint8_t c = 1; c < game_slot; c++){
            scroll_right(context, 160ms, 160ms);
        }
        context.wait_for_all_requests();
    }

    BlackScreenWatcher black_screen(COLOR_BLUE, {0.1, 0.15, 0.8, 0.7});
    int ret = run_until<ControllerContext>(
        console, context,
        [&](ControllerContext& context){
            pbf_press_button(context, BUTTON_A, 160ms, 840ms);

            WallClock last_online_check = current_time();
            WallClock master_deadline = current_time() + std::chrono::minutes(60 * 5);
            //  AIPlaysAll: a check that does not end is cancelled, and tried again twice.
            std::optional<WallClock> checking_since;
            size_t endless_checks = 0;
            size_t update_windows = 0;
            while (true){
                WallClock online_check_deadline = last_online_check + std::chrono::minutes(2);
                WallClock deadline = std::min(master_deadline, online_check_deadline);
                if (current_time() > deadline){
                    break;
                }

                HomeMenuWatcher home(console, false, COLOR_RED, std::chrono::milliseconds(2000));
                StartGameUserSelectWatcher user_select(console, COLOR_GREEN);
                UpdateMenuWatcher update_menu(console, COLOR_PURPLE);
                CheckOnlineWatcher check_online(COLOR_CYAN);
                FailedToConnectWatcher failed_to_connect(COLOR_YELLOW);
                UpdateNeededWatcher update_needed(COLOR_RED);
                OneButtonNoticeWatcher one_button(COLOR_RED);
                DownloadingDataWatcher downloading(COLOR_RED);
                context.wait_for_all_requests();
                int ret = wait_until(
                    console, context,
                    std::chrono::seconds(30),
                    {
                        home,
                        user_select,
                        update_menu,
                        check_online,
                        failed_to_connect,
                        update_needed,
                        one_button,
                        downloading,
                    }
                );

                //  Wait for screen to stabilize.
                context.wait_for(std::chrono::milliseconds(100));

                if (ret != 3){
                    checking_since.reset();
                }

                switch (ret){
                case 0:
                    console.log("Detected home screen (again).", COLOR_BLUE);
                    pbf_press_button(context, BUTTON_A, 160ms, 40ms);
                    break;
                case 1:
                    console.log("Detected user-select screen.");
                    move_to_user(context, user_slot_to_use(console, user_slot));
                    pbf_press_button(context, BUTTON_A, 160ms, 40ms);
                    break;
                case 2:
                    console.log("Detected update menu.", COLOR_BLUE);
                    scroll_up(context, 40ms, 40ms);
                    scroll_up(context, 40ms, 40ms);
                    pbf_press_button(context, BUTTON_A, 160ms, 40ms);
                    break;
                case 3:
                    console.log("Detected check online.", COLOR_BLUE);
                    if (!checking_since){
                        checking_since = current_time();
                    }else if (current_time() - *checking_since >= std::chrono::minutes(2)){
                        checking_since.reset();
                        endless_checks++;
                        console.log(
                            "The console checks for more than 2 minutes whether the game can be played (" +
                            std::to_string(endless_checks) + " of 3).",
                            COLOR_RED
                        );
                        if (endless_checks >= 3){
                            return;
                        }
                        dump_image(console.logger(), ProgramInfo(), console.video(), "EndlessOnlineCheck");
                        //  A is "Cancel" too. If this is not the check but a message that is
                        //  not known, it only goes on after its one button.
                        const VideoSnapshot screen = console.video().snapshot();
                        const bool two_buttons = !screen || notice_has_two_buttons(screen);
                        pbf_press_button(context, two_buttons ? BUTTON_B : BUTTON_A, 160ms, 840ms);
                        context.wait_for_all_requests();
                    }
                    context.wait_for(std::chrono::seconds(1));
                    last_online_check = current_time();
                    break;
                case 4:
                    console.log("Detected failed to connect.", COLOR_BLUE);
                    pbf_press_button(context, BUTTON_A, 160ms, 40ms);
                    break;
                case 5:
                case 6:
                case 7:
                    answer_game_update(
                        console, context,
                        ret == 5 ? GameUpdateWindow::UPDATE_NEEDED :
                        ret == 6 ? GameUpdateWindow::ONE_BUTTON : GameUpdateWindow::DOWNLOADING,
                        update_windows
                    );
                    //  The loop ends 2 minutes after this.
                    last_online_check = current_time();
                    break;
                default:
                    console.log("start_game_from_home_with_inference(): No recognizable state after 30 seconds.", COLOR_RED);
                    go_home(console, context);
                    break;
                }
            }
        },
        {black_screen}
    );
    switch (ret){
    case 0:
        console.log("Detected black screen. Game started...");
        return;
    }

    if (ret < 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "start_game_from_home_with_inference(): Failed to start game after multiple attempts.",
            console
        );
    }
}


void start_game_from_home_with_inference(
    ConsoleHandle& console, ProControllerContext& context,
    uint8_t game_slot,
    uint8_t user_slot
){
    start_game_from_home_with_inference<ProControllerContext>(
        console, context,
        [](ProControllerContext& context, Milliseconds hold, Milliseconds release){
            pbf_press_dpad(context, DPAD_UP, hold, release);
        },
        [](ProControllerContext& context, Milliseconds hold, Milliseconds release){
            pbf_press_dpad(context, DPAD_RIGHT, hold, release);
        },
        game_slot,
        user_slot
    );
}
void start_game_from_home_with_inference(
    ConsoleHandle& console, JoyconContext& context,
    uint8_t game_slot,
    uint8_t user_slot
){
    start_game_from_home_with_inference<JoyconContext>(
        console, context,
        [](JoyconContext& context, Milliseconds hold, Milliseconds release){
            pbf_move_joystick(context, {0, +1}, hold, release);
        },
        [](JoyconContext& context, Milliseconds hold, Milliseconds release){
            pbf_move_joystick(context, {+1, 0}, hold, release);
        },
        game_slot,
        user_slot
    );
}



//
//  start_game_from_home()
//

void start_game_from_home(
    ConsoleHandle& console, ProControllerContext& context,
    bool tolerate_update_menu,
    uint8_t game_slot,
    uint8_t user_slot
){
    context.wait_for_all_requests();
    if (console.video().snapshot()){
        console.log("start_game_from_home(): Video capture available. Using inference...");
        start_game_from_home_with_inference(
            console, context,
            game_slot, user_slot
        );
    }else{
        console.log("start_game_from_home(): Video capture not available.", COLOR_RED);
        start_game_from_home_blind(
            console, context,
            tolerate_update_menu,
            game_slot, user_slot_to_use(console, user_slot)
        );
    }
}
void start_game_from_home(
    ConsoleHandle& console, JoyconContext& context,
    uint8_t game_slot,
    uint8_t user_slot
){
    //  Inference is required.
    start_game_from_home_with_inference(
        console, context,
        game_slot, user_slot
    );
}



//
//  from_home_close_and_reopen_game()
//

void from_home_close_and_reopen_game(
    ConsoleHandle& console, ProControllerContext& context,
    bool tolerate_update_menu
){
#if 1
    bool video_available = (bool)console.video().snapshot();
    //  AIPlaysAll: the fastest way below mashes A, so it cannot choose a user.
    if (video_available ||
        ConsoleSettings::instance().START_GAME_REQUIRES_INTERNET ||
        tolerate_update_menu ||
        ConsoleSettings::instance().USER_PROFILE_POSITION != 0
    ){
        close_game_from_home(console, context);
        start_game_from_home(
            console,
            context,
            tolerate_update_menu,
            0, 0
        );
        return;
    }
#endif

    //  Fastest setting. No internet needed and no update menu.
    //  AIPlaysAll: nobody chose a user here; this only logs what a Switch 2 does.
    user_slot_to_use(console, 0);
    ssf_mash1_button(context, BUTTON_X, 400ms);

    Milliseconds start_game_mash = ConsoleSettings::instance().BLIND_START_GAME_MASH;

    //  Use mashing to ensure that the X press succeeds. If it fails, the SR
    //  will fail and can kill a den for the autohosts.
    ssf_mash2_button(context, BUTTON_X, BUTTON_A, 3000ms + start_game_mash);
    ssf_mash1_button(context, BUTTON_X, start_game_mash);
}





class GameLoadingDetector : public VisualInferenceCallback{
public:
    GameLoadingDetector(bool invert)
        : VisualInferenceCallback("LoadingDetector")
        , m_box0(0.2, 0.2, 0.6, 0.1)
        , m_box1(0.2, 0.7, 0.6, 0.1)
        , m_invert(invert)
    {}

    virtual void make_overlays(VideoOverlaySet& items) const override{
        items.add(COLOR_RED, m_box0);
        items.add(COLOR_RED, m_box1);
    }

    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override{
        if (!is_black(extract_box_reference(frame, m_box0))){
            return m_invert;
        }
        if (!is_black(extract_box_reference(frame, m_box1))){
            return m_invert;
        }
        return !m_invert;
   }

private:
    ImageFloatBox m_box0;
    ImageFloatBox m_box1;
    bool m_invert;
};



//
//  openedgame_to_gamemenu()
//

bool openedgame_to_gamemenu(
    VideoStream& stream, ProControllerContext& context,
    Milliseconds timeout
){
    {
        stream.log("Waiting to load game...");
        GameLoadingDetector detector(false);
        int ret = wait_until(
            stream, context,
            timeout,
            {{detector}}
        );
        if (ret < 0){
            stream.log("Timed out waiting to enter game.", COLOR_RED);
            return false;
        }
    }
    {
        stream.log("Waiting for game menu...");
        GameLoadingDetector detector(true);
        int ret = wait_until(
            stream, context,
            timeout,
            {{detector}}
        );
        if (ret < 0){
            stream.log("Timed out waiting for game menu.", COLOR_RED);
            return false;
        }
    }
    return true;
}
bool openedgame_to_gamemenu(
    VideoStream& stream, JoyconContext& context,
    Milliseconds timeout
){
    {
        stream.log("Waiting to load game...");
        GameLoadingDetector detector(false);
        int ret = wait_until(
            stream, context,
            timeout,
            {{detector}}
        );
        if (ret < 0){
            stream.log("Timed out waiting to enter game.", COLOR_RED);
            return false;
        }
    }
    {
        stream.log("Waiting for game menu...");
        GameLoadingDetector detector(true);
        int ret = wait_until(
            stream, context,
            timeout,
            {{detector}}
        );
        if (ret < 0){
            stream.log("Timed out waiting for game menu.", COLOR_RED);
            return false;
        }
    }
    return true;
}








}
}
