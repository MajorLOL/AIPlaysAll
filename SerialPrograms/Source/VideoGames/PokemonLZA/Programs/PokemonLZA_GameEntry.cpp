/*  Game Entry
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "CommonFramework/Tools/ErrorDumper.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "VideoGames/PokemonLZA/PokemonLZA_Settings.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_SelectionArrowDetector.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_DialogDetector.h"
#include "PokemonLZA_GameEntry.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

//  AIPlaysAll: where the arrow of the backup save question is.
static const ImageFloatBox BACKUP_SAVE_ARROW_BOX{0.2, 0.5, 0.6, 0.3};

bool reset_game_to_gamemenu(
    ConsoleHandle& console, ProControllerContext& context
){
    from_home_close_and_reopen_game(console, context, true);

    // Now the game has opened:
    return openedgame_to_gamemenu(console, context, GameSettings::instance().START_GAME_WAIT);
}

//  From the game menu screen (where "Press A" is displayed to enter the game),
//  mash A to enter the game and wait until the black screen is gone.
bool gamemenu_to_ingame(
    VideoStream& stream, ProControllerContext& context,
    Milliseconds enter_game_timeout,
    Button dialog_button
){
    stream.log_info("Mashing A to enter game...");
    while (true){
        BlackScreenWatcher black_screen(COLOR_RED, {0.1, 0.04, 0.8, 0.3});
        BlueDialogWatcher dialog(COLOR_YELLOW);
        SelectionArrowWatcher arrow(
            COLOR_BLUE,
            &stream.overlay(),
            SelectionArrowType::RIGHT,
            BACKUP_SAVE_ARROW_BOX
        );
        context.wait_for_all_requests();
//        stream.log("Waiting to enter game...");
        int ret = run_until<ProControllerContext>(
            stream, context,
            [=](ProControllerContext& context){
                pbf_mash_button(context, BUTTON_A, 2s);
                pbf_wait(context, enter_game_timeout);
            },
            {
                black_screen,
                dialog,
                arrow,
            }
        );
        switch (ret){
        case 0:
            stream.log_debug("Detected black screen.", COLOR_BLUE);
            break;
        case 1:
            stream.log_debug("Detected dialog.", COLOR_BLUE);
            pbf_press_button(context, dialog_button, 160ms, 240ms);
            continue;
        case 2:
            stream.log_debug("Detected backup save arrow.", COLOR_BLUE);
            pbf_press_button(context, BUTTON_A, 160ms, 240ms);
            continue;
        default:
            stream.log_warning("Timed out waiting for black screen.");
            return false;
        }
        break;
    }

    stream.log_info("Black screen detected");

    {
        BlackScreenWatcher detector(
            COLOR_RED,
            {0.1, 0.04, 0.8, 0.3},
            100, 10,
            BlackScreenWatcher::FinderType::GONE
        );
        int ret = wait_until(
            stream, context,
            std::chrono::milliseconds(enter_game_timeout),
            {{detector}}
        );
        if (ret == 0){
            stream.log_info("Entered game!");
            return true;
        }else{
            stream.log_warning("Timed out waiting to enter game.");
            return false;
        }
    }
}

//  AIPlaysAll: on the title screen, press Up + B + X until the game offers the
//  backup save. Returns true with that question on the screen. Only its arrow
//  proves that the buttons worked: when they are missed, the next A on the title
//  screen loads the normal save without a word.
static bool open_backup_save_question(
    ProgramEnvironment& env,
    ConsoleHandle& console, ProControllerContext& context
){
    pbf_wait(context, 1000ms);

    //  Look long enough for a slow question before pressing again: the B of a
    //  second press would close a question that is open or just opening.
    for (int attempt = 0; attempt < 3; attempt++){
        SelectionArrowWatcher arrow(
            COLOR_BLUE,
            &console.overlay(),
            SelectionArrowType::RIGHT,
            BACKUP_SAVE_ARROW_BOX
        );
        ssf_press_dpad(context, DPAD_UP, 0ms, 200ms);
        ssf_press_button(context, BUTTON_B | BUTTON_X, 1000ms, 200ms);
        context.wait_for_all_requests();
        if (wait_until(console, context, 5s, {arrow}) == 0){
            console.log_info("The game offers the backup save.", COLOR_BLUE);
            return true;
        }
        console.log_warning("The game does not offer the backup save after Up + B + X.");
    }

    //  Before the A press: after it the screen can be black.
    dump_image(console.logger(), env.program_info(), console.video(), "BackupSave");

    //  In case something without an arrow comes before the question: one A brings
    //  the question then. On the title screen this A loads the normal save, which
    //  the black screen tells. Nothing is played in it: the caller has to close
    //  the game and start again.
    BlackScreenWatcher black_screen(COLOR_RED, {0.1, 0.04, 0.8, 0.3});
    SelectionArrowWatcher arrow(
        COLOR_BLUE,
        &console.overlay(),
        SelectionArrowType::RIGHT,
        BACKUP_SAVE_ARROW_BOX
    );
    pbf_press_button(context, BUTTON_A, 160ms, 0ms);
    context.wait_for_all_requests();
    if (wait_until(console, context, 5s, {black_screen, arrow}) == 1){
        console.log_info("The game offers the backup save after an A press.", COLOR_BLUE);
        return true;
    }
    return false;
}

bool reset_game_from_home(
    ProgramEnvironment& env,
    ConsoleHandle& console, ProControllerContext& context,
    bool backup_save,
    Milliseconds enter_game_timeout,
    Milliseconds post_wait_time
){
    console.log_info("Resetting game from Home...");
    console.overlay().add_log("Resetting game...");
    bool ok = true;
    ok &= reset_game_to_gamemenu(console, context);

    if (backup_save){
        console.log_info("Loading backup save!");
        console.overlay().add_log("Use Backup Save");

        //  AIPlaysAll: never go on without the question about the backup save.
        if (!open_backup_save_question(env, console, context)){
            console.log_error("The game did not offer the backup save.");
            return false;
        }
    }

    //  AIPlaysAll: for the backup save, A and not B on a dialog: a late B could
    //  answer No to the question that comes after it.
    ok &= gamemenu_to_ingame(
        console, context,
        enter_game_timeout,
        backup_save ? BUTTON_A : BUTTON_B
    );
    if (!ok){
        dump_image(console.logger(), env.program_info(), console.video(), "StartGame");
    }
    console.log_info("Entered game! Waiting out grace period.");
    pbf_wait(context, post_wait_time);
    context.wait_for_all_requests();
    return ok;
}
bool reset_game_from_home(
    ProgramEnvironment& env,
    ConsoleHandle& console, ProControllerContext& context,
    bool backup_save,
    Milliseconds post_wait_time
){
    return reset_game_from_home(
        env, console, context,
        backup_save,
        GameSettings::instance().ENTER_GAME_WAIT0,
        post_wait_time
    );
}


}
}
}
