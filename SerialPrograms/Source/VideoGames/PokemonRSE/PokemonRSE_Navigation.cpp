/*  Pokemon RSE Navigation
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Soft reset, menus, etc.
 *
 */

#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoSession.h"
#include "CommonTools/Random.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/StartupChecks/StartProgramChecks.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_BattleDialogs.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_DialogDetector.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_BatteryDryDetector.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_LoadMenuDetector.h"
#include "VideoGames/PokemonRSE/Inference/Sounds/PokemonRSE_ShinySoundDetector.h"
#include "VideoGames/PokemonRSE/PokemonRSE_LeaveBattle.h"
#include "VideoGames/PokemonRSE/PokemonRSE_ResetWait.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "AIPlaysAll/AIPlaysAll_Gen3Wild.h"
#include "PokemonRSE_Navigation.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{



void home_black_border_check(ConsoleHandle& console, ProControllerContext& context){
    if (GameSettings::instance().DEVICE == GameSettings::Device::switch_1_2){
        console.log_info("Switch 1 or 2 selected in Settings.");

        console.log_info("Checking for min 720p and 16:9.");
        assert_16_9_720p_min(console, console);

        console.log_info("Going to home to check for black border.");

        //  Connect the controller.
        require_player(console, context, BUTTON_ZL);

        pbf_press_button(context, BUTTON_HOME, 120ms, 880ms);
        try{
            ensure_at_home(console, context, 2);
        }catch (OperationFailedException&){
            ControllerPlayerNumber current = context->get_player_number(context);
            if (current == ControllerPlayerNumber::UNKNOWN){
                throw UserSetupError(
                    console,
                    "Unable to find Home menu.\n\n"
                    "Either your controller isn't connected or your screen size to not "
                    "set to 100% in the TV Settings on your Nintendo Switch.\n\n"
                    "If your Switch entered the Home screen and re-entered the game, then your "
                    "controller is connected but your screen size is not set to 100%.\n\n"
                    "If nothing happened at all, then your controller is not connected. "
                    "Please disconnect all other controllers and try again.\n\n"
                    "We recommend changing the controller to \"NS1: Wired Pro Controller\" "
                    "as that will be able self-diagnose controller connection issues.\n\n"
                    "If the game runs in the built-in mGBA or another emulator, set the Device in this game's "
                    "Game Settings to GBA Emulator."
                );
            }else{
                throw UserSetupError(
                    console,
                    "Unable to find Home menu.\n\n"
                    "It is likely your screen size to not set to 100% in the TV Settings on your Nintendo Switch.\n\n"
                    "If the game runs in the built-in mGBA or another emulator, set the Device in this game's "
                    "Game Settings to GBA Emulator."
                );
            }
        }

//        context.wait_for_all_requests();
        StartProgramChecks::check_border(console);
        console.log_info("Returning to game.");
        resume_game_from_home(console, context);
        context.wait_for_all_requests();
        console.log_info("Entered game.");
    }else{
        console.log_info("Non-Switch device selected in Settings.");
        console.log_info("Skipping black border check.", COLOR_BLUE);
    }
}

void shiny_sound_check(ConsoleHandle& console){
    //  The check for no sound at all does not stop these hunts: without an
    //  Audio Input of its own, the program takes the sound of the setup page's
    //  capture card. It would run away from the shiny it does not hear.
    const VideoSession* session = dynamic_cast<const VideoSession*>(&console.video());
    if (session == nullptr || session->descriptor()->type != VideoSourceType::MgbaBuiltIn){
        return;
    }
    throw UserSetupError(
        console,
        "This program listens for the shiny sound, and the built-in mGBA gives no sound.\n\n"
        "Please use a console, or a separate mGBA whose sound comes in under Audio Input."
    );
}

void shiny_sound_check(ConsoleHandle& console, ProControllerContext& context){
    if (AIPlaysAll::gen3_memory_is_known(console.logger(), context.controller())){
        console.log_info("On mGBA, a shiny is known by the game's memory.");
        return;
    }
    shiny_sound_check(console);
}




//  AIPlaysAll: Until the first row of the menu is chosen. A is only pressed
//  while the message of a dry battery is on the screen: on CONTINUE it would
//  load the game. "ups": the cursor can be this many rows down (it stops at
//  the first one, and the message does not listen to UP).
static bool wait_for_load_menu(ConsoleHandle& console, ProControllerContext& context, int ups, bool* message = nullptr){
    BatteryDryDetector battery_dry(COLOR_BLUE);
    LoadMenuDetector load_menu(COLOR_RED);
    bool message_seen = false;
    //  The message takes 5 to 10 seconds: two pages, letter by letter.
    const WallClock deadline = current_time() + std::chrono::seconds(30);
    while (current_time() < deadline){
        //  Let the animations finish
        pbf_wait(context, 500ms);
        context.wait_for_all_requests();
        VideoSnapshot screen = console.video().snapshot();
        if (!screen){
            continue;
        }
        if (battery_dry.detect(screen)){
            if (!message_seen){
                console.log_warning(
                    "A message before the menu (the battery of the cartridge is dry): closing it. "
                    "Without a clock, Ruby and Sapphire start with the same random seed after every reset."
                );
                message_seen = true;
                if (message != nullptr){
                    *message = true;
                }
            }
            pbf_press_button(context, BUTTON_A, 160ms, 640ms);
            continue;
        }
        if (load_menu.detect(screen)){
            return true;
        }
        if (ups > 0){
            ups--;
            pbf_press_dpad(context, DPAD_UP, 80ms, 170ms);
            continue;
        }
        //  Still the title screen: it starts white, which LoadMenuDetector
        //  takes for the menu. START does nothing in the menu and in the
        //  message. The wait is for the fade to the menu, which is white too.
        pbf_press_button(context, BUTTON_PLUS, 100ms, 900ms);
    }
    return false;
}

bool enter_load_menu(ConsoleHandle& console, ProControllerContext& context, bool* battery_dry_seen){
    LoadMenuWatcher load_menu(COLOR_RED);
    BatteryDryWatcher battery_dry(COLOR_BLUE);
    int ret = run_until<ProControllerContext>(
        console, context,
        [](ProControllerContext& context){
            pbf_mash_button(context, BUTTON_PLUS, 1000ms);
            //  The title screen may come later. START does nothing in the
            //  menu and in the message.
            for (int c = 0; c < 4; c++){
                pbf_wait(context, 1400ms);
                pbf_press_button(context, BUTTON_PLUS, 100ms, 0ms);
            }
            context.wait_for_all_requests();
        },
        { load_menu, battery_dry }
    );
    context.wait_for_all_requests();
    if (battery_dry_seen != nullptr){
        *battery_dry_seen = ret == 1;
    }
    return ret >= 0 && wait_for_load_menu(console, context, 0, battery_dry_seen);
}

bool return_to_load_menu(ConsoleHandle& console, ProControllerContext& context){
    //  At most five rows (with MYSTERY GIFT and MYSTERY EVENTS), and one look
    //  while the menu still fades in.
    return wait_for_load_menu(console, context, 5);
}


bool try_soft_reset(ConsoleHandle& console, ProControllerContext& context, ResetWaitOption* reset_wait){
    // A + B + Select + Start
    pbf_press_button(context, BUTTON_B | BUTTON_A | BUTTON_MINUS | BUTTON_PLUS, 360ms, 1440ms);

    //Mash select to get to "Push Start Button" with Kyogre/Groudon/Rayquaza background
    pbf_mash_button(context, BUTTON_MINUS, GameSettings::instance().SELECT_BUTTON_MASH0);
    context.wait_for_all_requests();

    //Wait for save file select screen
    bool battery_dry = false;
    if (enter_load_menu(console, context, &battery_dry)){
        console.log_info("Entered load menu. (LoadMenu)");
    }else{
        console.log_warning("soft_reset(): Unable to enter load menu.");
        return false;
    }

    //Load game
    pbf_press_button(context, BUTTON_A, 160ms, 320ms);

    //Wait for game to load in
    BlackScreenOverWatcher detector2(COLOR_RED);
    int ret = wait_until(
        console, context,
        GameSettings::instance().ENTER_GAME_WAIT0,
        {detector2}
    );
    if (ret == 0){
        console.log_info("Entered game!");
    }else{
        console.log_warning("soft_reset(): Timed out waiting to enter game.");
        return false;
    }

    //Random wait
    //  AIPlaysAll: or a growing one, for a game without a working clock.
    Milliseconds rng_wait2(0);
    if (reset_wait != nullptr){
        rng_wait2 = reset_wait->next(console.logger(), battery_dry);
    }else{
        console.log_info("Randomly waiting to avoid duplicate hits.");
        rng_wait2 = std::chrono::milliseconds(random_u32(0, 5000));
    }
    pbf_wait(context, rng_wait2);
    context.wait_for_all_requests();

    return true;
}

uint64_t soft_reset(ConsoleHandle& console, ProControllerContext& context, ResetWaitOption* reset_wait){
    uint64_t errors = 0;
    for (; errors < 5; errors++){
        if (try_soft_reset(console, context, reset_wait)){
            console.log_info("Soft reset completed.");
            return errors;
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "soft_reset(): Failed to reset after 5 attempts.",
        console
    );
}

//  AIPlaysAll: This was one try, and an error when it failed. What to press is
//  in PokemonRSE_LeaveBattle.h.
static void leave_battle(VideoStream& stream, ProControllerContext& context, bool fight_when_refused){
    LeaveBattle battle(fight_when_refused);
    context.wait_for_all_requests();
    while (true){
        VideoSnapshot screen = stream.video().snapshot();
        //  Without a picture: as a text, so only B now and then, until the time limit.
        const BattleScreen seen = screen ? read_battle_screen(screen) : BattleScreen::TEXT;
        switch (battle.next(seen, current_time())){
        case LeaveBattle::Action::NONE:
            context.wait_for(50ms);
            break;
        case LeaveBattle::Action::RUN:
            stream.log_info("Running away, try " + std::to_string(battle.runs()) + ".");
            pbf_press_dpad(context, DPAD_RIGHT, 160ms, 160ms);
            pbf_press_dpad(context, DPAD_DOWN, 160ms, 160ms);
            pbf_press_button(context, BUTTON_A, 160ms, 320ms);
            break;
        case LeaveBattle::Action::FIGHT:
            if (battle.turns() == 1){
                stream.log_warning("This Pokemon does not let the lead run: fighting it with the first move.");
            }
            //  From RUN. Twice, for a lost one: that would open the bag or the party.
            for (int c = 0; c < 2; c++){
                pbf_press_dpad(context, DPAD_UP, 160ms, 160ms);
                pbf_press_dpad(context, DPAD_LEFT, 160ms, 160ms);
            }
            pbf_press_button(context, BUTTON_A, 160ms, 640ms);
            pbf_press_dpad(context, DPAD_UP, 160ms, 160ms);
            pbf_press_dpad(context, DPAD_LEFT, 160ms, 160ms);
            pbf_press_button(context, BUTTON_A, 160ms, 640ms);
            break;
        case LeaveBattle::Action::CLOSE:
            pbf_press_button(context, BUTTON_B, 160ms, 240ms);
            break;
        case LeaveBattle::Action::YES:
            pbf_press_button(context, BUTTON_A, 160ms, 240ms);
            break;
        case LeaveBattle::Action::NEXT_POKEMON:
            stream.log_warning("The lead fainted: sending out the next Pokemon.");
            //  B closes what the one before this answered: "no energy left".
            pbf_press_button(context, BUTTON_B, 160ms, 640ms);
            pbf_press_dpad(context, DPAD_DOWN, 160ms, 320ms);
            pbf_press_button(context, BUTTON_A, 160ms, 640ms);
            pbf_press_button(context, BUTTON_A, 160ms, 1500ms);
            break;
        case LeaveBattle::Action::LEFT:
            stream.log_info("The battle is over.");
            return;
        case LeaveBattle::Action::REFUSED:
        case LeaveBattle::Action::STUCK:
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "flee_battle(): Unable to get out of the battle. The first Pokemon of the party has to hold a "
                "Smoke Ball or have the ability Run Away: those always get away. One that is only faster cannot "
                "run from Shadow Tag or Arena Trap (Wobbuffet, Wynaut, Trapinch).",
                stream
            );
        }
        context.wait_for_all_requests();
    }
}

void flee_battle(VideoStream& stream, ProControllerContext& context){
    leave_battle(stream, context, false);
}
void flee_or_fight_battle(VideoStream& stream, ProControllerContext& context){
    leave_battle(stream, context, true);
}

bool handle_encounter(ConsoleHandle& console, ProControllerContext& context, bool send_out_lead){
    float shiny_coefficient = 1.0;
    ShinySoundDetector shiny_detector(console.logger(), [&](float error_coefficient) -> bool{
        shiny_coefficient = error_coefficient;
        return true;
    });
    AdvanceBattleDialogWatcher legendary_appeared(COLOR_YELLOW);

    int res = run_until<ProControllerContext>(
        console, context,
        [&](ProControllerContext& context){
            int ret = wait_until(
                console, context,
                std::chrono::seconds(30),
                {{legendary_appeared}}
            );
            if (ret == 0){
                console.log_debug("Advance arrow detected.");
            }else{
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "handle_encounter(): Did not detect battle start.",
                    console
                );
            }
            pbf_wait(context, 1000ms);
            context.wait_for_all_requests();
        },
        {{shiny_detector}}
    );
    //  AIPlaysAll: on mGBA the game's memory knows it for certain. The one that
    //  is built in has no sound to listen to.
    const std::optional<AIPlaysAll::FrlgMemory::PartyMon> wild =
        AIPlaysAll::read_gen3_opponent(console.logger(), context.controller());
    if (wild){
        console.log_info(
            "In the game's memory: " + AIPlaysAll::FrlgMemory::species_slug(wild->national) + ", " +
            AIPlaysAll::gen3_details(*wild) + "."
        );
        if (wild->is_shiny()){
            console.log_info("Shiny detected in the game's memory!");
            return true;
        }
    }else{
        shiny_detector.throw_if_no_sound(std::chrono::milliseconds(1000));
    }
    if (res == 0){
        console.log_info("Shiny detected!");
        return true;
    }
    console.log_info("Shiny not found.");

    if (send_out_lead){
        //Send out lead, no shiny detection needed.
        BattleMenuWatcher battle_menu(COLOR_RED);
        console.log_info("Sending out lead Pokemon.");
        pbf_press_button(context, BUTTON_A, 320ms, 320ms);

        int ret = wait_until(
            console, context,
            std::chrono::seconds(15),
            { {battle_menu} }
        );
        if (ret == 0){
            console.log_info("Battle menu detected!");
        }else{
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "handle_encounter(): Did not detect battle menu.",
                console
            );
        }
        pbf_wait(context, 1000ms);
        context.wait_for_all_requests();
    }

    return false;
}


}
}
}
