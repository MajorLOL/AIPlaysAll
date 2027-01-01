/*  Pokemon FRLG Navigation
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Soft reset, menus, etc.
 *
 */

#include <array>
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Random.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/StartupChecks/StartProgramChecks.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_BattleDialogs.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_PartyDialogs.h"
#include "VideoGames/PokemonFRLG/Inference/Sounds/PokemonFRLG_CatchFanfareDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Sounds/PokemonFRLG_ShinySoundDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_BagDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_StartMenuDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_LoadMenuDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_PartyEmptySlotDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_PartyMenuDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Map/PokemonFRLG_MapDetector.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattlePokemonDetector.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_PokedexRegisteredDetector.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_ShinyColorReader.h"
#include "VideoGames/PokemonFRLG/Programs/PokemonFRLG_BattleFaintCheck.h"
#include "VideoGames/PokemonFRLG/Programs/PokemonFRLG_BattleMenuNavigation.h"
#include "VideoGames/PokemonFRLG/Programs/PokemonFRLG_SafariOptimalAction.h"
#include "VideoGames/PokemonFRLG/Programs/PokemonFRLG_StartMenuNavigation.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryQuestion.h"
#include "AIPlaysAll/AIPlaysAll_Gen3Wild.h"
#include "AIPlaysAll/AIPlaysAll_TurnInPlace.h"
#include "PokemonFRLG_Navigation.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


void home_black_border_check(ConsoleHandle& console, ProControllerContext& context){
    if (GameSettings::instance().DEVICE == GameSettings::Device::switch_1_2){
        console.log("Switch 1 or 2 selected in Settings.");

        console.log("Checking for min 720p and 16:9.");
        assert_16_9_720p_min(console, console);

        console.log("Going to home to check for black border.");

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
        console.log("Returning to game.");
        resume_game_from_home(console, context);
        context.wait_for_all_requests();
        console.log("Entered game.");
    }else{
        console.log("Non-Switch device selected in Settings.");
        console.log("Skipping black border check.", COLOR_BLUE);
    }
}




bool try_soft_reset(
    ConsoleHandle& console, ProControllerContext& context,
    const std::function<void(ConsoleHandle& console, ProControllerContext& context)>& on_load_menu
){
    // A + B + Select + Start
    pbf_press_button(context, BUTTON_B | BUTTON_A | BUTTON_MINUS | BUTTON_PLUS, 360ms, 1440ms);

    pbf_mash_button(context, BUTTON_MINUS, GameSettings::instance().SELECT_BUTTON_MASH0);
    context.wait_for_all_requests();

    //Random wait before pressing start/A
    console.log("Randomly waiting...");
    Milliseconds rng_wait = std::chrono::milliseconds(random_u32(0, 5000));
    pbf_wait(context, rng_wait);
    context.wait_for_all_requests();

    //Mash A until white screen to game load menu
    WhiteScreenOverWatcher whitescreen(COLOR_RED);
    LoadMenuWatcher load_menu(COLOR_BLUE);

    int ls = run_until<ProControllerContext>(
        console, context,
        [](ProControllerContext& context){
            pbf_mash_button(context, BUTTON_A, 1000ms);
            pbf_wait(context, 5000ms);
            context.wait_for_all_requests();
        },
        { whitescreen, load_menu }
    );
    context.wait_for_all_requests();
    if (ls == 0){
        console.log("Entered load menu. (WhiteScreenOver)");
    }else if (ls == 1){
        console.log("Entered load menu. (LoadMenu)");
    }else{
        console.log("soft_reset(): Unable to enter load menu.", COLOR_RED);
        return false;
    }
    //Let the animation finish
    pbf_wait(context, 500ms);
    context.wait_for_all_requests();

    if (on_load_menu){
        on_load_menu(console, context);
    }

    //Load game
    pbf_press_button(context, BUTTON_A, 160ms, 320ms);

    //Wait for game to load in
    BlackScreenOverWatcher detector(COLOR_RED);
    int ret = wait_until(
        console, context,
        GameSettings::instance().ENTER_GAME_WAIT0,
        {detector}
    );
    if (ret == 0){
        console.log("Entered game!");
    }else{
        console.log("soft_reset(): Timed out waiting to enter game.", COLOR_RED);
        return false;
    }

    //Mash past "previously on..."
    pbf_mash_button(context, BUTTON_B, GameSettings::instance().ENTER_GAME_MASH0);
    context.wait_for_all_requests();

    //Random wait no.2
    console.log("Randomly waiting...");
    Milliseconds rng_wait2 = std::chrono::milliseconds(random_u32(0, 5000));
    pbf_wait(context, rng_wait2);
    context.wait_for_all_requests();

    return true;
}

uint64_t soft_reset(
    ConsoleHandle& console, ProControllerContext& context,
    const std::function<void(ConsoleHandle& console, ProControllerContext& context)>& on_load_menu
){
    uint64_t errors = 0;
    for (; errors < 5; errors++){
        if (try_soft_reset(console, context, on_load_menu)){
            console.log("Soft reset completed.");
            return errors;
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "soft_reset(): Failed to reset after 5 attempts.",
        console
    );
}

bool try_open_slot_six(ConsoleHandle& console, ProControllerContext& context){
    //  Attempt to exit any dialog and open the start menu
    StartMenuWatcher start_menu(COLOR_RED);

    int ret = run_until<ProControllerContext>(
        console, context,
        [](ProControllerContext& context){
            for (int i = 0; i < 10; i++){
                pbf_press_button(context, BUTTON_B, 320ms, 640ms);
                pbf_wait(context, 100ms);
                context.wait_for_all_requests();
                pbf_press_button(context, BUTTON_PLUS, 320ms, 640ms);
                pbf_wait(context, 100ms);
                context.wait_for_all_requests();
            }
        },
        { start_menu }
    );
    context.wait_for_all_requests();
    if (ret < 0){
        console.log("open_slot_six(): Unable to open Start menu.", COLOR_RED);
        return false;
    }

    if (!move_cursor_to_position(console, context, SelectionArrowPositionStartMenu::POKEMON)){
        console.log("open_slot_six(): Unable to move menu cursor to: " + Pokemon::STRING_POKEMON, COLOR_RED);
        return false;
    }

    console.log("Navigating to party menu.");
    PartyMenuWatcher blk1(COLOR_RED);

    int pm = run_until<ProControllerContext>(
        console, context,
        [](ProControllerContext& context){
            pbf_press_button(context, BUTTON_A, 320ms, 5640ms);
            context.wait_for_all_requests();
        },
        { blk1 }
    );
    if (pm == 0){
        console.log("Entered party menu.");
    }else{
        console.log("open_slot_six(): Unable to enter Party menu.", COLOR_RED);
        return false;
    }
    context.wait_for_all_requests();

    //Press up twice to get to the last slot
    PartySlotWatcher last_slot(COLOR_RED, PartySlot::SIX);
    int ps = run_until<ProControllerContext>(
        console, context,
        [](ProControllerContext& context){
            for (int i = 0; i < 15; i++){ //Enough to cycle through 6pty+cxl twice
                pbf_wait(context, 320ms);
                context.wait_for_all_requests();
                pbf_press_dpad(context, DPAD_UP, 320ms, 320ms);
            }
        },
        { last_slot }
        );
    context.wait_for_all_requests();
    if (ps == 0){
        console.log("Moved selection to slot six.");
    }else{
        console.log("open_slot_six(): Unable to move selection to slot six.", COLOR_RED);
        return false;
    }

    //Two presses to open summary
    BlackScreenOverWatcher blk2(COLOR_RED);
    int sm = run_until<ProControllerContext>(
        console, context,
        [](ProControllerContext& context){
            pbf_press_button(context, BUTTON_A, 320ms, 640ms);
            pbf_press_button(context, BUTTON_A, 320ms, 640ms);
            pbf_wait(context, 5000ms);
            context.wait_for_all_requests();
        },
        { blk2 }
    );
    if (sm == 0){
        console.log("Entered summary.");
    }else{
        console.log("open_slot_six(): Unable to enter summary.", COLOR_RED);
        return false;
    }

    //Double check that we are on summary
    SummaryWatcher sum1(COLOR_RED);
    int sm1 = wait_until(
        console, context,
        std::chrono::seconds(5),
        {{ sum1 }}
    );
    if (sm1 == 0){
        console.log("Summary page dots detected.");
    }else{
        console.log("open_slot_six(): Unable to detect summary screen.", COLOR_RED);
        return false;
    }

    pbf_wait(context, 1000ms);
    context.wait_for_all_requests();
    return true;
}

uint64_t open_slot_six(ConsoleHandle& console, ProControllerContext& context){
    uint64_t errors = 0;
    for (; errors < 5; errors++){
        if (try_open_slot_six(console, context)){
            return errors;
        }else{
            console.log("Mashing B to return to overworld and retry...");
            pbf_mash_button(context, BUTTON_B, 10000ms);
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "open_slot_six(): Failed to open party summary after 5 attempts.",
        console
    );
}

bool handle_encounter(ConsoleHandle& console, ProControllerContext& context, bool send_out_lead){
    float shiny_coefficient = 1.0;
    ShinySoundDetector shiny_detector(console.logger(), [&](float error_coefficient) -> bool{
        shiny_coefficient = error_coefficient;
        return true;
    });
    AdvanceBattleDialogWatcher battle_dialog(COLOR_YELLOW);
    //  AIPlaysAll: the second sign of a shiny, for when its sound is missed.
    ShinyColors colors;
    
    int res = run_until<ProControllerContext>(
        console, context,
        [&](ProControllerContext& context){
            int ret = wait_until(
                console, context,
                std::chrono::seconds(30), //More than enough time for shiny sound
                {{battle_dialog}}
            );
            if (ret == 0){
                console.log("Battle Advance arrow detected.");
            }else{
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "handle_encounter(): Did not detect battle advance arrow.",
                    console
                );
            }
            pbf_wait(context, 1000ms);
            //  AIPlaysAll: during this wait, so it takes no time of its own.
            colors = look_at_shiny_colors(console, context);
            context.wait_for_all_requests();

            /* 
            //Send out shiny lead to test detection
            BattleMenuWatcher battle_menu(COLOR_RED);
            console.log("Sending out lead Pokemon.");
            pbf_press_button(context, BUTTON_A, 320ms, 320ms);

            int ret2 = wait_until(
                console, context,
                std::chrono::seconds(15),
                { {battle_menu} }
            );
            if (ret2 == 0){
                console.log("Battle menu detected!");
            }else{
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "handle_encounter(): Did not detect battle menu.",
                    console
                );
            }
            pbf_wait(context, 100000ms); //extreme audio delay on my cheap test device
            context.wait_for_all_requests();
            */

        },
        {{shiny_detector}}
    );
    if (res != 0 && colors.answer == ShinyColors::Answer::SHINY){
        console.log("Shiny detected by its colors! Its sound was not heard.", COLOR_BLUE);
        return true;
    }
    //  AIPlaysAll: on mGBA the game's memory knows it for certain. The one that
    //  is built in has no sound to listen to.
    const std::optional<AIPlaysAll::FrlgMemory::PartyMon> wild =
        AIPlaysAll::read_gen3_opponent(console.logger(), context.controller());
    if (wild){
        console.log(
            "In the game's memory: " + AIPlaysAll::FrlgMemory::species_slug(wild->national) + ", " +
            AIPlaysAll::gen3_details(*wild) + "."
        );
        if (wild->is_shiny()){
            console.log("Shiny detected in the game's memory!", COLOR_BLUE);
            return true;
        }
    }else{
        shiny_detector.throw_if_no_sound(std::chrono::milliseconds(1000));
    }
    if (res == 0){
        console.log("Shiny detected!");
        return true;
    }
    console.log("No shiny detected.");

    if (send_out_lead){
        //Send out lead, no shiny detection needed. (Or wanted.)
        BattleMenuWatcher battle_menu(COLOR_RED);
        console.log("Sending out lead Pokemon.");
        WallClock start = current_time();
        
        while (true){
            if (current_time() - start > 60s){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "handle_encounter(): No battle menu detected after sixty seconds.",
                    console
                );
            }
            pbf_press_button(context, BUTTON_B, 320ms, 320ms);

            int ret = wait_until(
                console, context,
                std::chrono::seconds(15),
                { {battle_menu, battle_dialog} }
            );

            switch (ret){
            case 0:
                console.log("Battle menu detected!");
                break;
            case 1:
                console.log("Battle Advance arrow detected. This is likely due to an ability triggering at the start of battle.");
                pbf_press_button(context, BUTTON_B, 320ms, 320ms);
                context.wait_for_all_requests();
                continue;
            default:
                console.log("Did not detect battle menu or battle dialog.");
                continue;
            }

            pbf_wait(context, 1000ms);
            context.wait_for_all_requests();
            break;
        }
    }

    return false;
}

//  AIPlaysAll: spam_first_move() without the running at the end: with
//  "outofpp" the battle is still on. flee_battle() uses this one, so that the
//  two never call each other round and round.
static BattleResult fight_with_first_move(ConsoleHandle& console, ProControllerContext& context){
    uint16_t errors = 0;
    uint16_t times_moved = 0;
    while (true){
        if (errors > 5){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "spam_first_move(): Failed to use move 5 times.",
                console
            );  
        }else if (times_moved > 50){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "spam_first_move(): More than 50 move uses detected.",
                console
            );  
        }

        BattleMenuWatcher battle_menu(COLOR_RED);
        BattleFaintWatcher pokemon_fainted(COLOR_RED);
        BattleOpponentFaintWatcher opponent_fainted(COLOR_RED);
        BlackScreenWatcher battle_ended(COLOR_RED);
        BattleOutOfPpWatcher out_of_pp(COLOR_RED);
        AdvanceBattleDialogWatcher out_of_pp_dialog(COLOR_RED);

        int ret = run_until<ProControllerContext>(
            console, context,
            [](ProControllerContext& context){
                pbf_wait(context, 20000ms);
                context.wait_for_all_requests();
            },
            { battle_menu, pokemon_fainted, opponent_fainted, battle_ended }
        );

        int ret2;
        switch (ret){
        case 0:
            console.log("Using first move.");
            context.wait_for_all_requests();
            ret2 = run_until<ProControllerContext>(
                console, context,
                [](ProControllerContext& context){
                    pbf_press_button(context, BUTTON_A, 200ms, 300ms); // leave enough time for PP color to be detected
                    pbf_press_button(context, BUTTON_A, 200ms, 300ms);
                    pbf_mash_button(context, BUTTON_A, 500ms);
                    context.wait_for_all_requests();
                },
                { out_of_pp, out_of_pp_dialog }
            );
            if (ret2 < 0){
                times_moved++;
            }else{
                console.log("Out of PP.");
                pbf_mash_button(context, BUTTON_B, 2000ms);
                context.wait_for_all_requests();
                return BattleResult::outofpp;
            }
            continue;
        case 1:
        case 2:{
            //  AIPlaysAll: a box out of sight is not always a faint (Fly,
            //  Dig, a box not recognised for a moment): check it first.
            const BattleFaintCheck check = confirm_battle_faint(
                console, context,
                ret == 1 ? BattleFaintSide::PLAYER : BattleFaintSide::OPPONENT
            );
            if (check == BattleFaintCheck::PLAYER_FAINTED){
                console.log("Player Pokemon fainted.");
                return BattleResult::playerfainted;
            }
            if (check == BattleFaintCheck::OPPONENT_FAINTED){
                console.log("Opponent fainted.");
                return BattleResult::opponentfainted;
            }
            continue;   //  Still in the battle: the menu comes back.
        }
        case 3: 
            console.log("Battle ended"); // the opponent probably fled
            pbf_wait(context, 2000ms);
            context.wait_for_all_requests();
            return BattleResult::unknown;
        default:
            console.log("Failed to detect move use.");
            //  Counted, so that the check at the top of the loop can stop a
            //  battle in which nothing is ever detected.
            errors++;
            pbf_mash_button(context, BUTTON_B, 2000ms); // get back to the top-level battle menu
            context.wait_for_all_requests();
            continue;
        }
    }
}

BattleResult spam_first_move(ConsoleHandle& console, ProControllerContext& context){
    const BattleResult result = fight_with_first_move(console, context);
    if (result == BattleResult::outofpp){
        console.log("Fleeing battle.");
        flee_battle(console, context);
        context.wait_for_all_requests();
    }
    return result;
}

//  Until the battle menu (0) or the list of the party (1) shows. B closes "X
//  has no energy left to battle!" and an EGG's summary, and goes through the
//  texts of the battle.
static int wait_for_battle_or_party_menu(ConsoleHandle& console, ProControllerContext& context){
    BattleMenuWatcher battle_menu(COLOR_RED);
    PartyMenuWatcher party_menu(COLOR_RED);
    context.wait_for_all_requests();
    return run_until<ProControllerContext>(
        console, context,
        [](ProControllerContext& context){
            for (int i = 0; i < 15; i++){
                pbf_press_button(context, BUTTON_B, 160ms, 1340ms);
            }
        },
        { battle_menu, party_menu }
    );
}

bool send_in_next_pokemon(ConsoleHandle& console, ProControllerContext& context){
    //  B closes the menu when a lost press opened it. After a faint it does
    //  nothing: the game wants a Pokemon.
    pbf_press_button(context, BUTTON_B, 160ms, 1840ms);
    int ret = wait_for_battle_or_party_menu(console, context);
    if (ret == 0){
        console.log("The party menu is closed.");
        return true;
    }

    //  The one that fainted is on top. The others from top to bottom, and
    //  that twice: a press can get lost.
    for (int tries = 0; ret == 1 && tries < 10; tries++){
        const int slot = 1 + tries % 5;
        console.log("Sending in party slot " + std::to_string(slot + 1) + ".");
        //  To the top from anywhere, also from CANCEL.
        pbf_press_dpad(context, DPAD_LEFT, 160ms, 340ms);
        pbf_press_dpad(context, DPAD_DOWN, 160ms, 340ms);
        pbf_press_dpad(context, DPAD_LEFT, 160ms, 340ms);
        for (int i = 0; i < slot; i++){
            pbf_press_dpad(context, DPAD_DOWN, 160ms, 340ms);
        }
        //  The Pokemon, then SEND OUT.
        pbf_press_button(context, BUTTON_A, 160ms, 840ms);
        pbf_press_button(context, BUTTON_A, 160ms, 1840ms);
        ret = wait_for_battle_or_party_menu(console, context);
        if (ret == 0){
            console.log("The next Pokemon is in.");
            return true;
        }
    }
    console.log("send_in_next_pokemon(): No Pokemon could be sent in.", COLOR_RED);
    return false;
}


namespace{

enum class BattleWait{
    MENU,           //  At the battle menu, maybe with the next Pokemon.
    OVER,           //  The battle is over.
    ALL_FAINTED,    //  The battle is lost: the player is at a Pokemon Center.
    NOTHING,        //  Nothing that is known.
};

//  Our box is gone and the opponent's is there: "X fainted!".
bool our_pokemon_is_gone(ConsoleHandle& console){
    VideoSnapshot screen = console.video().snapshot();
    if (!screen){
        return false;
    }
    BattlePokemonDetector ours(COLOR_RED);
    BattleOpponentDetector opponent(COLOR_RED);
    return opponent.detect(screen) && !ours.detect(screen);
}

//  In a wild battle that is to be left: waits for the battle menu and goes
//  through what comes before it.
//  Our Pokemon fainted: B at "Use next POKeMON?" is NO, which is one more try
//  to run (also from Arena Trap and Shadow Tag). If it fails, the party menu
//  opens and cannot be closed. The game only asks it when someone is left.
BattleWait wait_for_battle_menu(ConsoleHandle& console, ProControllerContext& context){
    bool fainted = false;
    bool someone_left = false;
    BlackScreenOverWatcher battle_over(COLOR_RED);
    const WallClock deadline = current_time() + 60s;
    while (current_time() < deadline){
        BattleMenuWatcher battle_menu(COLOR_RED);
        PartyMenuWatcher party_menu(COLOR_RED);
        AdvanceBattleDialogWatcher battle_text(COLOR_YELLOW);
        StoryQuestionWatcher use_next(COLOR_YELLOW);
        context.wait_for_all_requests();
        int ret = run_until<ProControllerContext>(
            console, context,
            [](ProControllerContext& context){
                for (int i = 0; i < 5; i++){
                    pbf_wait(context, 2000ms);
                    pbf_press_button(context, BUTTON_B, 160ms, 340ms);
                }
            },
            { battle_menu, party_menu, battle_text, battle_over, use_next }
        );
        if (ret == 3){
            //  The bag and the party menu come and go in black as well.
            context.wait_for_all_requests();
            BattleMenuWatcher menu_after_black(COLOR_RED);
            PartyMenuWatcher party_after_black(COLOR_RED);
            ret = wait_until(console, context, 3000ms, { menu_after_black, party_after_black });
            if (ret < 0){
                if (!fainted || someone_left){
                    return BattleWait::OVER;
                }
                //  Nobody left: the nurse (or MOM) speaks by herself. A
                //  program that goes on from there would walk around
                //  indoors all night. (Not looked for after the question:
                //  "The HO-OH flew away!" is a white box as well.)
                WhiteDialogWatcher nurse(COLOR_RED);
                ret = run_until<ProControllerContext>(
                    console, context,
                    [](ProControllerContext& context){
                        for (int i = 0; i < 12; i++){
                            pbf_press_button(context, BUTTON_B, 160ms, 840ms);
                        }
                    },
                    { nurse }
                );
                return ret == 0 ? BattleWait::ALL_FAINTED : BattleWait::OVER;
            }
        }
        switch (ret){
        case 0:
            return BattleWait::MENU;
        case 1:
            console.log("The party menu is open in the battle.");
            return send_in_next_pokemon(console, context) ? BattleWait::MENU : BattleWait::NOTHING;
        case 2:
            fainted = our_pokemon_is_gone(console) || fainted;
            pbf_press_button(context, BUTTON_B, 160ms, 340ms);
            continue;
        case 4:
            console.log("Our Pokemon fainted. NO to the next one: running.");
            someone_left = true;
            pbf_press_button(context, BUTTON_B, 160ms, 340ms);
            continue;
        default:
            return BattleWait::NOTHING;
        }
    }
    return BattleWait::NOTHING;
}

}


void flee_battle(ConsoleHandle& console, ProControllerContext& context){
    //  AIPlaysAll: running fails in three ways.
    //  - A press got lost, and another menu opened.
    //  - "Can't escape!", and the opponent has its turn: only for a Pokemon
    //    that is slower. Every try makes the next one easier, up to about
    //    the ninth: the game keeps the sum in one byte, and it starts over.
    //    13 tries in a row fail once in some 3000 battles at the worst.
    //  - The game refuses: "X prevents escape with ARENA TRAP!" (or SHADOW
    //    TAG, or while wrapped). That takes no turn and trying again never
    //    helps: the battle has to be fought.
    uint16_t errors = 0;
    uint16_t failed_tries = 0;
    uint16_t refused = 0;
    uint16_t fights = 0;
    bool first_try = true;

    while (true)
    {
        if (errors > 5 || failed_tries > 12 || fights > 6){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "flee_battle(): Failed to flee battle.",
                console
            );
        }

        const BattleWait state = wait_for_battle_menu(console, context);
        if (state == BattleWait::OVER){
            console.log("The battle is over.");
            return;
        }
        if (state == BattleWait::ALL_FAINTED){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "flee_battle(): Every Pokemon of the party fainted.",
                console
            );
        }
        if (state == BattleWait::NOTHING){
            errors++;
            console.log("flee_battle(): Failed to detect battle menu. Attempt " + std::to_string(errors) + "/5", COLOR_RED);
            if (in_overworld(console, context)){
                console.log("In the overworld: the battle is over.");
                return;
            }
            continue;
        }

        if (refused >= 2){
            refused = 0;
            fights++;
            console.log("The game does not let us run: fighting with the first move.", COLOR_ORANGE);
            //  A refusal leaves the cursor on RUN, and fight_with_first_move()
            //  presses A where it is. The second look puts right what a lost
            //  press left: from BAG those presses would use an item.
            for (int i = 0; i < 2; i++){
                if (!move_cursor_to_option(console, context, BattleMenuOption::FIGHT)){
                    pbf_press_dpad(context, DPAD_LEFT, 160ms, 160ms);
                    pbf_press_dpad(context, DPAD_UP, 160ms, 160ms);
                    context.wait_for_all_requests();
                }
            }
            switch (fight_with_first_move(console, context)){
            case BattleResult::opponentfainted:
                //  The user did not ask for a battle: no new move, no evolution.
                exit_wild_battle(console, context, false, true);
                return;
            case BattleResult::playerfainted:
                continue;
            case BattleResult::unknown:
                return; //  The battle ended by itself.
            case BattleResult::outofpp:
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "flee_battle(): Running is not possible here, and the first move is out of PP.",
                    console
                );
            }
        }

        console.log("Navigate to Run.");
        //  The cursor does not wrap around: from anywhere to RUN. After a
        //  try that went wrong, the program looks where the cursor is.
        if (first_try || !move_cursor_to_option(console, context, BattleMenuOption::RUN)){
            pbf_press_dpad(context, DPAD_RIGHT, 160ms, 160ms);
            pbf_press_dpad(context, DPAD_DOWN, 160ms, 160ms);
        }
        first_try = false;
        pbf_press_button(context, BUTTON_A, 160ms, 320ms);

        AdvanceBattleDialogWatcher ran_away(COLOR_YELLOW);
        int ret2 = wait_until(
            console, context,
            std::chrono::seconds(5),
            { {ran_away} }
        );
        if (ret2 < 0){
            //  A press was lost and another menu is open, or the text was
            //  not seen. The top of the loop finds out.
            errors++;
            console.log("flee_battle(): Failed to detect flee dialog. Attempt " + std::to_string(errors) + "/5", COLOR_RED);
            continue;
        }

        BattleMenuWatcher battle_menu(COLOR_RED);
        BlackScreenOverWatcher battle_over(COLOR_RED);
        const WallClock pressed = current_time();
        int ret3 = run_until<ProControllerContext>(
            console, context,
            [](ProControllerContext& context){
                pbf_press_button(context, BUTTON_A, 320ms, 640ms);
                pbf_wait(context, 5000ms);
                context.wait_for_all_requests();
            },
            { battle_over, battle_menu }
        );
        if (ret3 == 0){
            console.log("Successfully fled the battle.");
            return;
        }
        //  Refused: the menu is back at once. After a try that failed the
        //  game waits a second, and then the opponent has its turn.
        if (ret3 == 1 && current_time() - pressed < 1800ms){
            refused++;
            console.log("flee_battle(): The menu came straight back: running is refused.", COLOR_ORANGE);
        }else{
            refused = 0;
            failed_tries++;
            console.log("flee_battle(): Could not escape. Try " + std::to_string(failed_tries) + ".", COLOR_ORANGE);
        }
    }
}

bool exit_wild_battle(ConsoleHandle& console, ProControllerContext& context, bool stop_on_move_learn, bool prevent_evolution){
    // For move learning, there are two dialog selection boxes in a row
    // we need to decline the first one and accept the second one, so mashing B won't work
    // The first one will occur after an Advance Battle Dialog
    uint16_t errors = 0;
    uint16_t loops = 0;
    bool first_attempt = true;
    bool rejected_first_box = false;
    bool move_learned = false;
    bool evolved = false;
    while (true){
        if (errors > 5 || loops > 5){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "exit_wild_battle(): Failed to exit battle.",
                console
            );
        }

        BlackScreenWatcher battle_exited(COLOR_RED);    
        AdvanceBattleDialogWatcher advance_dialog(COLOR_RED);
        BattleLearnDialogWatcher move_learn_select(COLOR_RED);

        context.wait_for_all_requests();
        WallClock deadline = current_time() + 30s;
        int ret;
        if (first_attempt){
            ret = run_until<ProControllerContext>(
                console, context,
                [](ProControllerContext& context){
                    pbf_mash_button(context, BUTTON_B, 20000ms);
                },
                { battle_exited }
            );
        }else{
            ret = run_until<ProControllerContext>(
                console, context,
                [deadline, rejected_first_box](ProControllerContext& context){
                    pbf_wait(context, 1000ms); // give the watchers a chance to detect something
                    while (current_time() < deadline){
                        pbf_press_button(context, rejected_first_box ? BUTTON_A : BUTTON_B, 200ms, 1800ms);
                        // Presses are queued, so without this the loop queues a minute of them
                        // before the deadline and keeps pressing long after it.
                        context.wait_for_all_requests();
                    }
                },
                { battle_exited, advance_dialog, move_learn_select }
            );
        }

        BattleDialogWatcher evolution_started(COLOR_RED);
        int ret2;

        switch (ret){
        case 0:
            // check for the evolution screen
            context.wait_for_all_requests(); 
            ret2 = run_until<ProControllerContext>(
                console, context,
                [](ProControllerContext& context){
                    pbf_wait(context, 2000ms);
                },
                { evolution_started }
            );

            if (ret2 == 0){
                console.log("Evolution detected.");
                evolved = true;
                if (!prevent_evolution){
                    // make sure B isn't pressed too soon, which would cancel the evolution
                    pbf_wait(context, 20000ms);
                }
                rejected_first_box = false;
                continue; // press B as in other cases, and handle any move learning loops that might come up
            }
            console.log("Battle exited.");
            return move_learned;
        case 1:
            console.log("Battle Advance arrow detected.");
            pbf_press_button(context, BUTTON_B, 200ms, 800ms);
            rejected_first_box = false;
            continue;
        case 2:
            if (stop_on_move_learn){
                console.log("Move learn detected.");
                return true;
            }else if (rejected_first_box){
                loops++;
                console.log("Declined to learn new move.");
                pbf_press_button(context, BUTTON_A, 200ms, 0ms);
            }else{
                pbf_press_button(context, BUTTON_B, 200ms, 0ms);
                rejected_first_box = true;
                move_learned = true;
            }
            continue;
        default:
            // An evolution ends on the overworld without another black screen, so nothing above
            // can see that it is over. Check for the overworld now, instead of pressing B for
            // another 30 seconds first.
            if (evolved){
                evolved = false;
                first_attempt = false;
                if (in_overworld(console, context)){
                    console.log("Battle exited.");
                    return move_learned;
                }
                continue;
            }
            if (first_attempt){
                console.log("Loop detected.");
                first_attempt = false;
                continue;
            }
            console.log("Failed to detect expected battle dialogs.");
            errors++;
            if (in_overworld(console, context)){
                console.log("Battle exited.");
                return move_learned;
            }
            rejected_first_box = false;
            continue;
        }
    }
}

void open_party_menu_from_overworld(ConsoleHandle& console, ProControllerContext& context, StartMenuContext menu_context){
    uint16_t errors = 0;
    bool start_menu_is_open = false;
    while (true){
        if (errors > 5){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "open_party_menu_from_overworld(): Failed to open party menu 5 times in a row.",
                console
            );
        }

        context.wait_for_all_requests();
        if (!start_menu_is_open){
            open_start_menu(console, context); // This is unavoidable since we cannot detect the overworld.
            start_menu_is_open = true;
        }

        StartMenuWatcher start_menu(COLOR_RED);
        PartyMenuWatcher party_menu(COLOR_RED);

        int ret = wait_until(
            console, context, 10000ms,
            { start_menu, party_menu }
        );

        switch (ret){
        case 0:
            if (menu_context == StartMenuContext::SAFARI_ZONE){
                ret = move_cursor_to_position(console, context, SelectionArrowPositionSafariMenu::POKEMON);
            }else if (menu_context == StartMenuContext::NO_DEX){
                ret = move_cursor_to_position(console, context, SelectionArrowPositionNoDexMenu::POKEMON);
            }else{
                ret = move_cursor_to_position(console, context, SelectionArrowPositionStartMenu::POKEMON);
            }

            if (ret < 0){
                console.log("Failed to navigate to POKEMON on the start menu.");
                errors++;
                context.wait_for_all_requests();
                pbf_mash_button(context, BUTTON_B, 2000ms);
                start_menu_is_open = false;
            }else{
                console.log("Navigated to POKEMON on the start menu");
                context.wait_for_all_requests();
                pbf_press_button(context, BUTTON_A, 200ms, 1300ms);
            }
            continue;
        case 1:
            console.log("Party menu opened.");
            return;
        default:
            console.log("Failed to open party menu.");
            errors++;
            pbf_mash_button(context, BUTTON_B, 2000ms);
            start_menu_is_open = false;
            continue;
        }
    }
}

PartySlot detect_last_occupied_party_slot(ConsoleHandle& console){
    const auto snapshot = console.video().snapshot();
    constexpr std::array slots{
        PartySlot::SIX,
        PartySlot::FIVE,
        PartySlot::FOUR,
        PartySlot::THREE,
        PartySlot::TWO,
    };

    for (PartySlot slot : slots){
        PartyEmptySlotDetector empty_slot_detector(COLOR_RED, slot);
        if (!empty_slot_detector.detect(snapshot)){
            return slot;
        }
    }

    return PartySlot::ONE;
}

// What to tell the user. Empty: the party is right.
static std::string party_size_problem(size_t party_size, size_t needed){
    if (party_size == needed){
        return "";
    }
    const std::string have = "Your party has " + std::to_string(party_size) + " Pokemon, and this program needs exactly " +
        std::to_string(needed) + ". ";
    if (party_size > needed){
        return have + "With more, a new Pokemon goes to the PC, and the program looks at the sixth place in the party. "
            "Put " + std::to_string(party_size - needed) + " in the PC, save where the program starts, and start again.";
    }
    return have + "The program looks at the sixth place in the party, so the new Pokemon has to come there. "
        "Take " + std::to_string(needed - party_size) + " more with you, save where the program starts, and start again.";
}

void require_party_size(ConsoleHandle& console, ProControllerContext& context, size_t needed){
    console.log("Checking the size of the party...");
    try{
        open_party_menu_from_overworld(console, context);
    }catch (OperationFailedException&){
        console.log("Unable to open the party menu. Skipping the check of the party.", COLOR_RED);
        pbf_mash_button(context, BUTTON_B, 2000ms);
        context.wait_for_all_requests();
        return;
    }
    // One picture decides, and a wrong count stops a good run: let the menu come up completely first.
    pbf_wait(context, 800ms);
    context.wait_for_all_requests();
    const size_t party_size = static_cast<size_t>(detect_last_occupied_party_slot(console)) + 1;
    console.log("Pokemon in the party: " + std::to_string(party_size));
    const std::string problem = party_size_problem(party_size, needed);
    // Exit the party menu and the start menu, also before an error.
    pbf_mash_button(context, BUTTON_B, 2000ms);
    context.wait_for_all_requests();
    if (!problem.empty()){
        throw UserSetupError(console.logger(), problem);
    }
}

void open_bag_from_overworld(ConsoleHandle& console, ProControllerContext& context, StartMenuContext menu_context){
    uint16_t errors = 0;
    bool start_menu_is_open = false;
    while (true){
        if (errors > 5){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "open_party_menu_from_overworld(): Failed to open party menu 5 times in a row.",
                console
            );
        }

        context.wait_for_all_requests();
        if (!start_menu_is_open){
            open_start_menu(console, context); // This is unavoidable since we cannot detect the overworld.
            start_menu_is_open = true;
        }

        StartMenuWatcher start_menu(COLOR_RED);
        BagWatcher bag(COLOR_RED);

        int ret = wait_until(
            console, context, 10000ms,
            { start_menu, bag }
        );

        switch (ret){
        case 0:
            if (menu_context == StartMenuContext::SAFARI_ZONE){
                ret = move_cursor_to_position(console, context, SelectionArrowPositionSafariMenu::BAG);
            }else if (menu_context == StartMenuContext::NO_DEX){
                ret = move_cursor_to_position(console, context, SelectionArrowPositionNoDexMenu::BAG);
            }else{
                ret = move_cursor_to_position(console, context, SelectionArrowPositionStartMenu::BAG);
            }

            if (ret < 0){
                console.log("Failed to navigate to BAG on the start menu.");
                errors++;
                context.wait_for_all_requests();
                pbf_mash_button(context, BUTTON_B, 2000ms);
                start_menu_is_open = false;
            }else{
                console.log("Navigated to BAG on the start menu");
                context.wait_for_all_requests();
                pbf_press_button(context, BUTTON_A, 200ms, 1300ms);
            }
            continue;
        case 1:
            console.log("Bag opened.");
            return;
        default:
            console.log("Failed to open bag.");
            errors++;
            pbf_mash_button(context, BUTTON_B, 2000ms);
            start_menu_is_open = false;
            continue;
        }
    }
}

void use_sweet_scent_from_overworld(ConsoleHandle& console, ProControllerContext& context, int from_last){
    uint16_t errors = 0;
    
    while (true){
        if (errors > 5){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "use_teleport_from_overworld(): Failed to use Teleport 5 times in a row.",
                console
            );
        }

        open_party_menu_from_overworld(console, context);
        // navigate to last party slot
        for (int i=0; i<(2+from_last); i++){
            pbf_move_left_joystick(context, {0, +1}, 200ms, 300ms);
        }

        PartySelectionWatcher sweetscent_selected(COLOR_RED);

        context.wait_for_all_requests();
        int ret = run_until<ProControllerContext>(
            console, context,
            [](ProControllerContext& context){
                pbf_press_button(context, BUTTON_A, 200ms, 1800ms);
            },
            { sweetscent_selected }
        );

        if (ret < 0){
            console.log("Failed to select Sweet Scent user.");
            errors++;
            pbf_mash_button(context, BUTTON_B, 3000ms);
            continue;
        }
        
        // select Sweet Scent (2nd option, but maybe HMs could change this)
        pbf_move_left_joystick(context, {0, -1}, 200ms, 300ms);
        pbf_press_button(context, BUTTON_A, 200ms, 1800ms);
        pbf_press_button(context, BUTTON_A, 200ms, 800ms);

        context.wait_for_all_requests();
        console.log("Used Sweet Scent.");
        return;
    }
}

void use_teleport_from_overworld(ConsoleHandle& console, ProControllerContext& context){
    uint16_t errors = 0;
    
    while (true){
        if (errors > 5){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "use_teleport_from_overworld(): Failed to use Teleport 5 times in a row.",
                console
            );
        }

        open_party_menu_from_overworld(console, context);
        // navigate to last party slot
        pbf_move_left_joystick(context, {0, +1}, 200ms, 300ms);
        pbf_move_left_joystick(context, {0, +1}, 200ms, 300ms);

        PartySelectionWatcher teleporter_selected(COLOR_RED);

        context.wait_for_all_requests();
        int ret = run_until<ProControllerContext>(
            console, context,
            [](ProControllerContext& context){
                pbf_press_button(context, BUTTON_A, 200ms, 1800ms);
            },
            { teleporter_selected }
        );

        if (ret < 0){
            console.log("Failed to select Teleport user.");
            errors++;
            pbf_mash_button(context, BUTTON_B, 3000ms);
            continue;
        }
        
        // select Teleport (2nd option, but maybe HMs could change this)
        pbf_move_left_joystick(context, {0, -1}, 200ms, 300ms);
        pbf_press_button(context, BUTTON_A, 200ms, 1800ms);
        pbf_press_button(context, BUTTON_A, 200ms, 2800ms);

        BlackScreenWatcher teleport_transition(COLOR_RED);

        context.wait_for_all_requests();
        ret = wait_until(
            console, context, 20000ms,
            {teleport_transition}
        );

        if (ret < 0){
            console.log("Failed to use Teleport");
            errors++;
            pbf_mash_button(context, BUTTON_B, 4000ms);
            continue;
        }

        pbf_wait(context, 3000ms);
        context.wait_for_all_requests();
        console.log("Used Teleport.");
        return;
    }
}

void open_fly_map_from_overworld(ConsoleHandle& console, ProControllerContext& context){
    uint16_t errors = 0;
    while (true){
        if (errors > 5){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "open_fly_map_from_overworld(): Failed to open Fly map 5 times in a row.",
                console
            );
        }

        open_party_menu_from_overworld(console, context);
        // navigate to last party slot
        pbf_move_left_joystick(context, {0, +1}, 200ms, 300ms);
        pbf_move_left_joystick(context, {0, +1}, 200ms, 300ms);

        PartySelectionWatcher fly_user_selected(COLOR_RED);

        context.wait_for_all_requests();
        int ret = run_until<ProControllerContext>(
            console, context,
            [](ProControllerContext& context){
                pbf_press_button(context, BUTTON_A, 200ms, 1800ms);
            },
            { fly_user_selected }
        );

        if (ret < 0){
            console.log("Failed to select Fly user.");
            errors++;
            pbf_mash_button(context, BUTTON_B, 3000ms);
            continue;
        }
        
        // select Fly (2nd option, but maybe other HMs could change this)
        KantoMapWatcher map_opened(COLOR_RED);
        context.wait_for_all_requests();
        pbf_move_left_joystick(context, {0, -1}, 200ms, 300ms);
        pbf_press_button(context, BUTTON_A, 200ms, 0ms);
        ret = wait_until(
            console, context, 20000ms,
            {map_opened}
        );

        if (ret < 0){
            console.log("Failed to detect Kanto map");
            errors++;
            pbf_mash_button(context, BUTTON_B, 4000ms);
            continue;
        }

        pbf_wait(context, 1000ms);
        context.wait_for_all_requests();
        console.log("Kanto map detected.");
        return;
    }
}

//  How many places right of and below the top left corner of the map a town
//  is (pokefirered, region_map_layout_kanto.h).
static std::pair<int, int> kanto_map_cell(KantoFlyLocation destination){
    switch (destination){
    case KantoFlyLocation::pallettown:      return {4, 11};
    case KantoFlyLocation::viridiancity:    return {4, 8};
    case KantoFlyLocation::pewtercity:      return {4, 4};
    case KantoFlyLocation::route4:          return {8, 3};
    case KantoFlyLocation::ceruleancity:    return {14, 3};
    case KantoFlyLocation::vermilioncity:   return {14, 9};
    case KantoFlyLocation::route10:         return {18, 3};
    case KantoFlyLocation::lavendertown:    return {18, 6};
    case KantoFlyLocation::celadoncity:     return {11, 6};
    case KantoFlyLocation::saffroncity:     return {14, 6};
    case KantoFlyLocation::fuschiacity:     return {12, 12};
    case KantoFlyLocation::cinnabarisland:  return {4, 14};
    case KantoFlyLocation::indigoplateau:   return {2, 3};
    default:                                return {0, 0};
    }
}

void fly_from_kanto_map(ConsoleHandle& console, ProControllerContext& context, KantoFlyLocation destination, uint64_t max_errors){
    uint64_t errors = 0;
    
    while (true){
        if (errors > max_errors){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "fly_from_kanto_map(): Failed to initiate Fly " + std::to_string(errors) + " times in a row.",
                console
            ); 
        }

        pbf_move_left_joystick(context, {-1, +1}, 4000ms, 500ms);
        context.wait_for_all_requests();

        const std::pair<int, int> cell = kanto_map_cell(destination);
        if (errors > 0 && cell.first > 0){
            //  Holding the direction ended next to the town: the cursor moves
            //  one place about every 5 frames, so the time for the 18 places
            //  to Route 10 has some 4 frames to spare. (FireRed on the
            //  built-in mGBA: one place short 18 times out of 18.) One press
            //  for each place counts them, however slow the game is.
            console.log("Moving the cursor one place at a time.");
            for (int c = 0; c < cell.second; c++){
                pbf_press_dpad(context, DPAD_DOWN, 56ms, 104ms);
            }
            for (int c = 0; c < cell.first; c++){
                pbf_press_dpad(context, DPAD_RIGHT, 56ms, 104ms);
            }
        // blindly move the cursor to the specified fly spot
        }else switch (destination){
        case KantoFlyLocation::pallettown:
            pbf_move_left_joystick(context, {0, -1}, 900ms, 100ms);
            pbf_move_left_joystick(context, {+1, 0}, 317ms, 100ms);
            break;
        case KantoFlyLocation::viridiancity:
            pbf_move_left_joystick(context, {0, -1}, 633ms, 100ms);
            pbf_move_left_joystick(context, {+1, 0}, 317ms, 100ms);
            break;
        case KantoFlyLocation::pewtercity:
            pbf_move_left_joystick(context, {0, -1}, 317ms, 100ms);
            pbf_move_left_joystick(context, {+1, 0}, 317ms, 100ms);
            break;
        case KantoFlyLocation::route4:
            pbf_move_left_joystick(context, {0, -1}, 233ms, 100ms);
            pbf_move_left_joystick(context, {+1, 0}, 633ms, 100ms);
            break;
        case KantoFlyLocation::ceruleancity:
            pbf_move_left_joystick(context, {0, -1}, 233ms, 100ms);
            pbf_move_left_joystick(context, {+1, 0}, 1150ms, 100ms);
            break;
        case KantoFlyLocation::vermilioncity:
            pbf_move_left_joystick(context, {0, -1}, 700ms, 100ms);
            pbf_move_left_joystick(context, {+1, 0}, 1150ms, 100ms);
            break;
        case KantoFlyLocation::route10:
            pbf_move_left_joystick(context, {0, -1}, 233ms, 100ms);
            pbf_move_left_joystick(context, {+1, 0}, 1500ms, 100ms);
            break;
        case KantoFlyLocation::lavendertown:
            pbf_move_left_joystick(context, {0, -1}, 467ms, 100ms);
            pbf_move_left_joystick(context, {+1, 0}, 1500ms, 100ms);
            break;
        case KantoFlyLocation::celadoncity:
            pbf_move_left_joystick(context, {0, -1}, 467ms, 100ms);
            pbf_move_left_joystick(context, {+1, 0}, 900ms, 100ms);
            break;
        case KantoFlyLocation::saffroncity:
            pbf_move_left_joystick(context, {0, -1}, 467ms, 100ms);
            pbf_move_left_joystick(context, {+1, 0}, 1150ms, 100ms);
            break;
        case KantoFlyLocation::fuschiacity:
            pbf_move_left_joystick(context, {0, -1}, 967ms, 100ms);
            pbf_move_left_joystick(context, {+1, 0}, 967ms, 100ms);
            break;
        case KantoFlyLocation::cinnabarisland:
            pbf_move_left_joystick(context, {0, -1}, 1100ms, 100ms);
            pbf_move_left_joystick(context, {+1, 0}, 317ms, 100ms);
            break;
        case KantoFlyLocation::indigoplateau:
            pbf_move_left_joystick(context, {0, -1}, 200ms, 100ms);
            pbf_move_left_joystick(context, {+1, 0}, 150ms, 100ms);
            break;
        default:
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "fly_from_kanto_map(): Unimplemented Kanto fly target.",
                console
            );
        }

        BlackScreenWatcher fly_initiated(COLOR_RED);
        context.wait_for_all_requests();
        int ret = run_until<ProControllerContext>(
            console, context,
            [](ProControllerContext& context){
                // walk up to counter and initiate dialog
                pbf_mash_button(context, BUTTON_A, 5000ms);
            },
            { fly_initiated }
        );
        
        pbf_wait(context, 8000ms);
        context.wait_for_all_requests();

        if (ret == 0){
            console.log("Fly initiated.");
            return;
        }else{
            errors++;
            console.log("Failed to detect black screen within 5 seconds of attempting to fly.");
            continue;
        }

    }
    
}

void enter_leave_pokecenter(ConsoleHandle& console, ProControllerContext& context, bool leave){
    uint16_t errors = 0;

    while (true){
        if (errors > 5){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                leave ? "leave_pokecenter(): Failed to exit PokeCenter." : "enter_pokecenter(): Failed to enter PokeCenter.",
                console
            );
        }

        BlackScreenWatcher pokecenter_transition(COLOR_RED);

        int ret = run_until<ProControllerContext>(
            console, context,
            [leave](ProControllerContext& context){
                pbf_move_left_joystick(context, {0, (leave ? -1.0 : +1.0)}, 10000ms, 0ms);
            },
            { pokecenter_transition }
        );

        if (ret < 0){
            console.log(leave ? "Failed to exit PokeCenter." : "Failed to enter PokeCenter.");
            errors++;
            pbf_mash_button(context, BUTTON_B, 1000ms);
            continue;
        }

        pbf_wait(context, 2500ms);
        context.wait_for_all_requests();
        console.log(leave ? "Exited PokeCenter." : "Entered PokeCenter");
        return;
    }
}

void enter_pokecenter(ConsoleHandle& console, ProControllerContext& context){
    enter_leave_pokecenter(console, context, false);
}

void leave_pokecenter(ConsoleHandle& console, ProControllerContext& context){
    enter_leave_pokecenter(console, context, true);
}

void heal_at_pokecenter(ConsoleHandle& console, ProControllerContext& context){
    uint16_t errors = 0;

    while (true){
        if (errors > 5){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "heal_at_pokecenter(): Failed to initiate PokeCenter dialog.",
                console
            );
        }

        WhiteDialogWatcher dialog(COLOR_RED);

        context.wait_for_all_requests();
        int ret = run_until<ProControllerContext>(
            console, context,
            [](ProControllerContext& context){
                // walk up to counter and initiate dialog
                ssf_press_left_joystick(context, {0, +1}, 0ms, 10000ms);
                ssf_mash1_button(context, BUTTON_A, 10000ms);
            },
            { dialog }
        );

        if (ret < 0){
            console.log("Failed to detect PokeCenter dialog within 10 seconds");
            errors++;
            pbf_mash_button(context, BUTTON_B, 2000ms);
            continue;
        }

        console.log("Detected PokeCenter dialog.");
        pbf_mash_button(context, BUTTON_A, 8000ms);
        pbf_mash_button(context, BUTTON_B, 5000ms);
        context.wait_for_all_requests();
        return;
    }
}

// tries to pull up the start menu to check if currently in the overworld
bool in_overworld(
    ConsoleHandle& console,
    ProControllerContext& context
){
    StartMenuWatcher start_menu;
    context.wait_for_all_requests();
    int ret = run_until<ProControllerContext>(
        console, context,
        [](ProControllerContext& context){
            for (int i = 0; i < 3; i++){
                pbf_press_button(context, BUTTON_PLUS, 200ms, 1800ms);
                pbf_mash_button(context, BUTTON_B, 500ms);
            }
        },
        { start_menu }
    );
    bool overworld = (ret == 0);
    if (overworld){
        pbf_mash_button(context, BUTTON_B, 500ms);
    }
    context.wait_for_all_requests();
    return overworld;
}


void exit_battle_after_catch(
    ConsoleHandle& console,
    ProControllerContext& context
){
    AdvanceBattleDialogWatcher advance_battle_dialog(COLOR_RED);
    WhiteDialogWatcher white_dialog(COLOR_RED);
    PokedexRegisteredWatcher dex_registration(COLOR_RED, &console.overlay());
    BattleSelectionArrowWatcher nickname_question_arrow(
        COLOR_RED,
        &console.overlay(),
        BattleConfirmationOption::YES
    );

    bool exiting_menus = true;
    int attempts = 0;
    while (exiting_menus){
        int ret = wait_until(
            console, context,
            std::chrono::milliseconds(5000),
            { nickname_question_arrow, white_dialog, advance_battle_dialog, dex_registration }
        );

        switch (ret){
        case 0:
        case 1:
            pbf_mash_button(context, BUTTON_B, 2000ms);
            context.wait_for_all_requests();
            exiting_menus = false;
            break;
        case 2:
        case 3:
            pbf_press_button(context, BUTTON_B, 200ms, 0ms);
            context.wait_for_all_requests();
            break;
        default:
            pbf_press_button(context, BUTTON_B, 200ms, 0ms);
            context.wait_for_all_requests();
            attempts++;
            if (attempts > 3){
                if (in_overworld(console, context)){
                    return;
                }
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "exit_battle_after_catch(): Failed to exit the battle.",
                    console
                );
            }
            break;
        }
    }
    pbf_mash_button(context, BUTTON_B, 1500ms);
    context.wait_for_all_requests();
    return;
}

namespace{

//  AIPlaysAll: 30 seconds of a battle in which a Pokemon is being caught: B
//  at each text that waits for a press, and once every 2 seconds (as
//  auto_catch() pressed it every half second). Only "Use next POKeMON?" gets
//  A (YES): B is NO there, which runs from the Pokemon that has to be caught.
//  B at every half second hit that question before it could be seen.
//  The question about the nickname has the same box: it gets the B, after two
//  seconds, in which the catch jingle can still be heard.
//  The pictures are looked at here and not by a watcher of run_until(): that
//  would end the session, and the listener for the catch jingle with it.
void go_through_catch_texts(ConsoleHandle& console, ProControllerContext& context, WallClock& last_activity){
    AdvanceBattleDialogDetector text_waits(COLOR_RED);
    StoryQuestionDetector question(COLOR_RED);
    const WallClock deadline = current_time() + 30s;
    WallClock last_press = current_time();
    int question_seen = 0;
    while (current_time() < deadline){
        context.wait_for(100ms);
        VideoSnapshot screen = console.video().snapshot();
        if (screen && question.detect(screen) && asks_for_next_pokemon(screen)){
            if (++question_seen < 3){
                continue;   //  Not on the first picture of the box.
            }
            question_seen = 0;
            console.log("Our Pokemon fainted. YES to the next one.");
            pbf_press_button(context, BUTTON_A, 200ms, 800ms);
            context.wait_for_all_requests();
            last_press = current_time();
            last_activity = last_press;
            continue;
        }
        question_seen = 0;

        const bool waits = screen && text_waits.detect(screen);
        if (waits){
            last_activity = current_time();
        }
        if (waits || current_time() - last_press >= 2s){
            pbf_press_button(context, BUTTON_B, 200ms, 300ms);
            context.wait_for_all_requests();
            last_press = current_time();
        }
    }
}

}

int auto_catch(
    ConsoleHandle& console,
    ProControllerContext& context,
    const uint64_t& max_ball_throws
){
    float catch_coefficient = 1.0;

    for (uint64_t i = 0; i <= max_ball_throws; i++){
        WallClock last_detected_time = current_time();
        while (true){
            if (current_time() - last_detected_time > std::chrono::seconds(20)){
                console.log("auto_catch(): no battle activity detected for 20 seconds");
                return -1;
            }

            BattleMenuWatcher battle_menu(COLOR_RED);
            PartyMenuWatcher party_menu(COLOR_RED);
            PokedexRegisteredWatcher dex_registration(COLOR_RED, &console.overlay());
            BlackScreenWatcher black_screen(COLOR_RED);
            CatchFanfareDetector catch_detector(console.logger(), [&](float error_coefficient) -> bool{
                catch_coefficient = error_coefficient;
                return true;
            });

            context.wait_for_all_requests();
            int ret = run_until<ProControllerContext>(
                console, context,
                [&](ProControllerContext& context){
                    go_through_catch_texts(console, context, last_detected_time);
                },
                { battle_menu, party_menu, black_screen, dex_registration, catch_detector },
                10ms
            );

            switch (ret){
            case 0:
                console.log("Battle menu detected");
                break;
            case 1:
                console.log("Party menu detected. Attempting to send out next Pokemon");
                if (!send_in_next_pokemon(console, context)){
                    return -1;
                }
                last_detected_time = current_time();
                continue;
            case 2: // either failed catch or fainting -> party menu
                pbf_wait(context, 200ms);
                continue;
            case 3:
            case 4:
                console.log("Pokemon Caught!", COLOR_BLUE);
                exit_battle_after_catch(console, context);
                return static_cast<int>(i);
            default:
                console.log("No recognized state. Try checking if in the overworld...");
                if (in_overworld(console, context)){
                    console.log("Overworld detected.");
                    return 0; // no catch detected
                }
            }
            break;
        }

        if (i == max_ball_throws){ 
            break; 
        }

        // select BAG (selection arrow does not wrap around)
        pbf_move_left_joystick(context, { +1, 0 }, 100ms, 150ms);
        pbf_move_left_joystick(context, { 0, +1 }, 100ms, 150ms);
        pbf_move_left_joystick(context, { +1, 0 }, 100ms, 150ms);
        pbf_move_left_joystick(context, { 0, +1 }, 100ms, 150ms);

        BagWatcher bag_open(COLOR_RED);
        int ret2 = run_until<ProControllerContext>(
            console, context,
            [](ProControllerContext& context){
                for (int i = 0; i < 5; i++){
                    pbf_press_button(context, BUTTON_A, 200ms, 1800ms);
                }
            },
            { bag_open }
        );
        if (ret2 < 0){
            console.log("auto_catch(): failed to open bag.");
            return -1;
        }

        if (i == 0){
            // go to balls pocket (pockets do not wrap around, topmost item will already be selected)
            pbf_move_left_joystick(context, { +1, 0 }, 200ms, 800ms);
            pbf_move_left_joystick(context, { +1, 0 }, 200ms, 800ms);
            pbf_move_left_joystick(context, { +1, 0 }, 200ms, 800ms);
        }

        // use ball
        pbf_mash_button(context, BUTTON_A, 5s);
    }

    console.log("auto_catch(): ran out of balls.");
    return 0;
}

int auto_catch_safari(
    ConsoleHandle& console,
    ProControllerContext& context,
    Language game_language,
    int& safari_balls_remaining, 
    std::string encounter_name
){
    float catch_coefficient = 1.0;
    bool battle_detected = false;

    SafariOptimalAction safari_optimal_action(game_language);
    auto actions = safari_optimal_action.get_optimal_actions(
        console,
        encounter_name,
        safari_balls_remaining
    );
    size_t action_count = 0;

    std::vector<SafariBattleMenuOption> action_list;
    if (actions.has_value())
        action_list = actions->get();

    AdvanceBattleDialogWatcher advance_battle_dialog(COLOR_RED);
    WhiteDialogWatcher white_dialog(COLOR_RED);
    BattleMenuWatcher battle_menu(COLOR_RED);
    PokedexRegisteredWatcher dex_registration(COLOR_RED, &console.overlay());
    BlackScreenWatcher battle_end(COLOR_RED);
    CatchFanfareDetector catch_detector(console.logger(), [&](float error_coefficient) -> bool{
        catch_coefficient = error_coefficient;
        return true;
    });
    BattleSelectionArrowWatcher nickname_question_arrow(
        COLOR_RED,
        &console.overlay(),
        BattleConfirmationOption::YES
    );

    WallClock last_detected_time = current_time();
    while (true){
        if (current_time() - last_detected_time > std::chrono::seconds(20)){
            console.log("auto_catch_safari(): No battle activity detected for 20 seconds.");

            if (!battle_detected){
                console.log("Unable to detect battle activity.");
                return -1;
            }

            if (!in_overworld(console, context)){
                console.log("auto_catch_safari(): no recognized state after 30 seconds.");
                return -1;
            }
            console.log("Overworld detected.");
            pbf_mash_button(context, BUTTON_B, 500ms);
            context.wait_for_all_requests();
            return 0;
        }

        catch_detector.clear();
        int ret = wait_until(
            console, context,
            std::chrono::milliseconds(2000),
            {  battle_menu, battle_end, advance_battle_dialog, nickname_question_arrow, catch_detector }
        );

        switch (ret){
        case 0: { // Battle Menu
            battle_detected = true;
            last_detected_time = current_time();
            SafariBattleMenuOption action = SafariBattleMenuOption::BALL;

            if (action_count < action_list.size()){
                action = action_list[action_count];
                action_count++;
            }

            if (!move_cursor_to_option(console, context, action)){
                console.log("Failed to move cursor to option.", COLOR_RED);
                if (action_count > 0){
                    action_count--;
                }
                break;
            }

            pbf_press_button(context, BUTTON_A, 200ms, 200ms);
            context.wait_for_all_requests();

            if (action == SafariBattleMenuOption::BALL){
                safari_balls_remaining--;
            }

            break;
        }
        case 1: { // Battle End
            console.log("Failed to catch pokemon.");
            return 0;
        }
        case 2: // Various catch indicators
        case 3:
        case 4: 
            console.log("Pokemon Caught!");
            exit_battle_after_catch(console, context);
            return 1;
        }
    }

    return 0;
}

int grass_spin(ConsoleHandle& console, ProControllerContext& context, bool leftright, Seconds timeout){
    BlackScreenWatcher battle_triggered(COLOR_RED);
    AdvanceBattleDialogWatcher battle_entered(COLOR_RED);

    context.wait_for_all_requests();
    console.log("Starting grass spin.");

    int ret = run_until<ProControllerContext>(
        console, context,
        [leftright, timeout](ProControllerContext& context){
            // AIPlaysAll: Three directions in turn. With two, the player walks away after one missed press.
            // It also waits for the black screen of a battle that the last turns started.
            AIPlaysAll::turn_in_place(context, leftright, timeout);
        },
        { battle_triggered, battle_entered }
    );

    if (ret < 0){
        return -1;
    }

    bool encounter_shiny;
    try{
        encounter_shiny = handle_encounter(console, context, true);
    }catch (OperationFailedException&){
        // check to see if it was a false positive
        if (!in_overworld(console, context)){
            throw;
        }
        console.log("grass_spin(): No battle started. Still in the overworld.", COLOR_RED);
        return -1;
    }
    return encounter_shiny ? 1 : 0;
}

int fish_encounter(ConsoleHandle& console, ProControllerContext& context, Seconds timeout){
    WhiteDialogWatcher fishing_dialog(COLOR_RED);
    BlackScreenWatcher battle_entered(COLOR_RED);
    AdvanceBattleDialogWatcher battle_dialog(COLOR_RED);
    BattleMenuWatcher battle_menu(COLOR_RED);

    context.wait_for_all_requests();
    console.log("Starting fish encounter.");
    WallClock start = current_time();

    while (true){
        if (current_time() - start > timeout){
            console.log("No pokemon hooked after timeout.");
            return -1;
        }

        pbf_press_button(context, BUTTON_MINUS, 200ms, 200ms);
        context.wait_for_all_requests();

        int ret = wait_until(
            console, context,
            std::chrono::milliseconds(2000),
            { fishing_dialog, battle_entered, battle_dialog, battle_menu }
        );

        if (ret == 0){
            console.log("Fishing dialog detected.");
            pbf_press_button(context, BUTTON_B, 200ms, 200ms);
            context.wait_for_all_requests();
        }else if (ret == 1 || ret == 2 || ret == 3){
            console.log("Battle entered.");
            break;
        }
    }

    bool encounter_shiny = handle_encounter(console, context, true);
    return encounter_shiny ? 1 : 0;
}

}
}
}
