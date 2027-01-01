/*  Open Closed Game
 *
 *  AIPlaysAll's own.
 *
 */

#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/Notifications/ProgramInfo.h"
#include "CommonFramework/Tools/ErrorDumper.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Inference/NintendoSwitch_CheckOnlineDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_FailedToConnectDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_HomeMenuDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_StartGameUserSelectDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_UpdateNeededDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_UpdatePopupDetector.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "VideoGames/PokemonSV/PokemonSV_Settings.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_NewGameScreens.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_OverworldDetector.h"
#include "PokemonSV_GameEntry.h"
#include "PokemonSV_OpenClosedGame.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


namespace{

//  A board that let go of the console at the last Stop, and is its controller again,
//  needed about 25 seconds before the console took its buttons.
constexpr Milliseconds OPEN_GAME_LIMIT = 90000ms;

//  So many times A on a message with only "OK" that stays. After that B too: it closes
//  such a message as well, and a screen of the game that looks like one.
constexpr size_t OK_PRESSES_BEFORE_B = 5;

//  The screens between the Home menu and the save.
enum class StartScreen{
    NONE,
    BLACK,
    WHITE,          //  With the name of the maker in the middle.
    TITLE,          //  "PRESS (A) BUTTON".
};

StartScreen detect_start_screen(const ImageViewRGB32& screen){
    //  (Not the corners: the console has its own name there.)
    if (is_black(extract_box_reference(screen, ImageFloatBox(0.10, 0.15, 0.80, 0.70)))){
        return StartScreen::BLACK;
    }
    bool white = true;
    for (const ImageFloatBox& box : {
        ImageFloatBox(0.20, 0.20, 0.60, 0.10), ImageFloatBox(0.20, 0.70, 0.60, 0.10),
        ImageFloatBox(0.02, 0.10, 0.06, 0.80), ImageFloatBox(0.92, 0.10, 0.06, 0.80),
    }){
        white &= is_white(extract_box_reference(screen, box));
    }
    if (white){
        return StartScreen::WHITE;
    }
    return detect_new_game_screen(screen) == NewGameScreen::TITLE ? StartScreen::TITLE : StartScreen::NONE;
}

class StartScreenWatcher final : public VisualInferenceCallback{
public:
    StartScreenWatcher(bool black)
        : VisualInferenceCallback("StartScreenWatcher")
        , m_black(black)
    {}

    //  What it saw, once the inference has ended.
    StartScreen screen() const{ return m_screen; }

    virtual void make_overlays(VideoOverlaySet& items) const override{
        items.add(COLOR_BLUE, ImageFloatBox(0.10, 0.15, 0.80, 0.70));
    }
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override{
        StartScreen screen = detect_start_screen(frame);
        if (screen == StartScreen::BLACK && !m_black){
            screen = StartScreen::NONE;
        }
        if (screen != m_screen){
            m_screen = screen;
            m_since = timestamp;
        }
        return screen != StartScreen::NONE && timestamp - m_since >= 150ms;
    }

private:
    const bool m_black;
    StartScreen m_screen = StartScreen::NONE;
    WallClock m_since = WallClock::min();
};


enum class ConsoleView{
    NONE,           //  None of the ones below, so a game.
    GAME_STARTS,
    HOME,
    OK_WINDOW,      //  Only an "OK", which can be the only way on.
    OTHER_WINDOW,   //  One that B closes.
};

ConsoleView look_at_console(
    ConsoleHandle& console, ProControllerContext& context,
    Milliseconds timeout
){
    HomeMenuWatcher home(console, false, COLOR_RED, 1000ms);
    OneButtonNoticeWatcher one_button(COLOR_RED);
    FailedToConnectWatcher failed_to_connect(COLOR_YELLOW);
    StartGameUserSelectWatcher user_select(console, COLOR_GREEN);
    UpdateMenuWatcher update_menu(console, COLOR_PURPLE);
    CheckOnlineWatcher check_online(COLOR_CYAN);
    UpdateNeededWatcher update_needed(COLOR_RED);
    DownloadingDataWatcher downloading(COLOR_RED);
    StartScreenWatcher start_screen(true);

    context.wait_for_all_requests();
    const int ret = wait_until(
        console, context, timeout,
        {
            home,
            one_button,
            failed_to_connect,
            user_select,
            update_menu,
            check_online,
            update_needed,
            downloading,
            start_screen,
        }
    );
    switch (ret){
    case 0:
        return ConsoleView::HOME;
    case 1:
        return ConsoleView::OK_WINDOW;
    case 2:{
        //  A dark Home menu of a Switch 2 looks like this window too.
        const VideoSnapshot screen = console.video().snapshot();
        return screen && HomeMenuDetector(console, COLOR_RED).detect(screen)
            ? ConsoleView::HOME
            : ConsoleView::OK_WINDOW;
    }
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
        return ConsoleView::OTHER_WINDOW;
    case 8:
        return ConsoleView::GAME_STARTS;
    default:
        return ConsoleView::NONE;
    }
}

//  Presses HOME on the Home menu. That brings back a game that is open, and otherwise
//  only puts the cursor on the last played one. Returns true if the Home menu went away.
bool bring_back_open_game(ConsoleHandle& console, ProControllerContext& context){
    pbf_press_button(context, BUTTON_HOME, 160ms, 340ms);
    context.wait_for_all_requests();

    UpdateMenuWatcher update_menu(console, COLOR_PURPLE);
    HomeMenuWatcher no_home(console, true, COLOR_RED, 1000ms);
    const int ret = wait_until(console, context, 3000ms, {update_menu, no_home});
    if (ret < 0){
        return false;
    }
    if (ret == 0){
        //  "Start Software" is above the button of the update.
        console.log("A game is open, and the console asks about its update. Going on without it.");
        pbf_press_dpad(context, DPAD_UP, 160ms, 340ms);
        pbf_press_dpad(context, DPAD_UP, 160ms, 340ms);
        pbf_press_button(context, BUTTON_A, 160ms, 3840ms);
        context.wait_for_all_requests();
    }
    return true;
}

enum class GameState{
    OPEN,       //  It was open already.
    STARTS,     //  It starts, or loads something. Not by this program, or that is not sure.
    STARTED,    //  This program started it.
};

GameState go_to_game(ConsoleHandle& console, ProControllerContext& context){
    ConsoleView view = look_at_console(console, context, 3000ms);
    if (view == ConsoleView::NONE){
        return GameState::OPEN;
    }
    if (view == ConsoleView::GAME_STARTS){
        console.log("The game starts, or it loads something.", COLOR_BLUE);
        return GameState::STARTS;
    }
    console.log("The console shows its Home menu, or a window in front of it. Going to the game...", COLOR_BLUE);
    console.overlay().add_log("Go to the game", COLOR_WHITE);

    //  Such a window only shows when a game starts, so none is open.
    bool closed = false;
    bool pressed_a = false;
    size_t ok_presses = 0;      //  In a row, on a message that stays.
    bool only_ok_windows = true;
    const WallClock deadline = current_time() + OPEN_GAME_LIMIT;
    while (true){
        if (view == ConsoleView::GAME_STARTS){
            console.log("The game was closed. It starts now.", COLOR_BLUE);
            return GameState::STARTED;
        }
        if (view == ConsoleView::NONE){
            if (only_ok_windows && ok_presses > OK_PRESSES_BEFORE_B){
                //  Behind a real one is the Home menu, or a game that starts.
                console.log("That was not a message of the console but a screen of the game, which is open.", COLOR_BLUE);
                return GameState::OPEN;
            }
            if (closed){
                console.log("The game starts.", COLOR_BLUE);
                return GameState::STARTED;
            }
            console.log(pressed_a ? "The Home menu is gone." : "The game was open already.", COLOR_BLUE);
            return pressed_a ? GameState::STARTS : GameState::OPEN;
        }
        if (current_time() >= deadline){
            //  For the test log: which screen it is.
            dump_image(console.logger(), ProgramInfo(), console.video(), "CannotOpenGame");
            throw UserSetupError(
                console.logger(),
                "The console stays on its Home menu, or on a window in front of it, so the program cannot open the game.\n\n"
                "Is another controller on? Turn that one off. "
                "Or open Scarlet or Violet by hand, and start the program again when the game runs."
            );
        }

        if (view != ConsoleView::OK_WINDOW){
            only_ok_windows = false;
            ok_presses = 0;
        }
        switch (view){
        case ConsoleView::OK_WINDOW:
            closed = true;
            if (ok_presses >= OK_PRESSES_BEFORE_B && (ok_presses - OK_PRESSES_BEFORE_B) % 2 == 0){
                console.log("The message with only the button OK stays. Pressing B.");
                pbf_press_button(context, BUTTON_B, 160ms, 840ms);
            }else{
                console.log("The console shows a message with only the button OK. Pressing A.");
                pbf_press_button(context, BUTTON_A, 160ms, 840ms);
            }
            ok_presses++;
            break;
        case ConsoleView::OTHER_WINDOW:
            closed = true;
            console.log("The console shows a window about the start of a game. Closing it with B.");
            pbf_press_button(context, BUTTON_B, 160ms, 840ms);
            break;
        default:
            if (closed){
                console.log("The game is closed. Starting it.", COLOR_BLUE);
                start_game_from_home(console, context, true, 0, 0);
                return GameState::STARTED;
            }
            if (bring_back_open_game(console, context)){
                break;
            }
            //  Closed, or the console does not take the buttons of the board yet. Then
            //  the Home menu stays after this too.
            pbf_press_button(context, BUTTON_A, 160ms, 340ms);
            pressed_a = true;
            break;
        }
        view = look_at_console(console, context, 5000ms);
    }
}

//  From any screen between the Home menu and the save. False if it does not get there.
bool finish_start_of_game(const ProgramInfo& info, ConsoleHandle& console, ProControllerContext& context){
    StartScreenWatcher start_screen(false);
    OverworldWatcher overworld(console, COLOR_CYAN);
    context.wait_for_all_requests();
    const int ret = wait_until(
        console, context,
        GameSettings::instance().START_GAME_WAIT0,
        {start_screen, overworld}
    );
    if (ret == 1){
        console.log("The game is open.", COLOR_BLUE);
        return true;
    }
    if (ret != 0){
        return false;
    }
    if (start_screen.screen() == StartScreen::WHITE){
        return enter_started_game(info, console, context, 5000ms);
    }
    console.log("The title of the game shows.", COLOR_BLUE);
    if (!gamemenu_to_ingame(console, context)){
        return false;
    }
    pbf_wait(context, 5000ms);
    context.wait_for_all_requests();
    return true;
}

}



bool start_game_if_closed(ConsoleHandle& console, ProControllerContext& context){
    return go_to_game(console, context) == GameState::STARTED;
}


bool enter_game_if_closed(const ProgramInfo& info, ConsoleHandle& console, ProControllerContext& context){
    const GameState state = go_to_game(console, context);
    if (state == GameState::OPEN){
        return false;
    }
    if (!finish_start_of_game(info, console, context)){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "The game was not open yet at the start of the program, and it did not get to the save of Scarlet or Violet. "
            "Open the game by hand, load your save, and start the program again.",
            console
        );
    }
    console.log("The game is open, at its last save.", COLOR_BLUE);
    return state == GameState::STARTED;
}


}
}
}
