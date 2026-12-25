/*  Nugget Bridge Farmer
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_BattleDialogs.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "VideoGames/PokemonFRLG/Programs/PokemonFRLG_StartMenuNavigation.h"
#include "PokemonFRLG_NuggetBridgeFarmer.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

NuggetBridgeFarmer_Descriptor::NuggetBridgeFarmer_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonFRLG:NuggetBridgeFarmer",
        Pokemon::STRING_POKEMON + " FRLG", "Nugget Bridge Farmer",
        "Programs/PokemonFRLG/NuggetBridgeFarmer.html",
        "Farm the Nugget Bridge for money.",
        PanelQualityStanding::OFFICIAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct NuggetBridgeFarmer_Descriptor::Stats : public StatsTracker {
    public:
    Stats()
        : nuggets(m_stats["Nuggets"])
        , resets(m_stats["Resets"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Nuggets");
        m_display_order.emplace_back("Resets", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& nuggets;
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& errors;
};

std::unique_ptr<StatsTracker> NuggetBridgeFarmer_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}

NuggetBridgeFarmer::NuggetBridgeFarmer()
    : STOP_AFTER_CURRENT("Nugget")
    , NUM_NUGGETS(
        "<b>Number of Nuggets:</b><br>"
        "Zero will run until 'Stop after Current Nugget' is pressed or the program is manually stopped.",
        LockMode::UNLOCK_WHILE_RUNNING, 
        100, // About 2 hours of farming. 
        0
    )
    , GO_HOME_WHEN_DONE(false)
    , PERIODIC_SAVE(
        "<b>Periodically Save:</b><br>"
        "Save the game at the start and every this many nuggets (sooner after a failed round). When a round fails, "
        "the game is reset and goes on from the last save, without the nuggets since then. Set to zero to never "
        "save: a failed round then stops the program.",
        LockMode::UNLOCK_WHILE_RUNNING,
        50,
        0
    )
    , WALK_ALONG_WALLS(
        "<b>Walk along the walls (experimental):</b><br>"
        "The walk to the Rocket goes by timings alone, and one of its legs has to come out at exactly "
        "15 tiles: a little too long or too short and the player stops at a trainer of the bridge. "
        "With this option the walk goes into the bay below the bridge, to its left wall, and one step "
        "to the right from there, so that no leg depends on its exact time. "
        "It takes about 1.4 seconds more per Nugget. Not run on a console yet.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(STOP_AFTER_CURRENT);

    PA_ADD_OPTION(NUM_NUGGETS);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(PERIODIC_SAVE);
    PA_ADD_OPTION(WALK_ALONG_WALLS);

    PA_ADD_OPTION(NOTIFICATIONS);
}

void NuggetBridgeFarmer::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){

    home_black_border_check(env.console, context);

    NuggetBridgeFarmer_Descriptor::Stats& stats = env.current_stats<NuggetBridgeFarmer_Descriptor::Stats>();
    DeferredStopButtonOption::ResetOnExit reset_on_exit(STOP_AFTER_CURRENT);

    //  AIPlaysAll: every wait below was a loop without an end. The walk to
    //  the Rocket goes by timings alone. Its first leg may come out a tile
    //  short or long, and four others end at a wall or at the Rocket's own
    //  trigger: there some time more or less does not matter. The fifth
    //  (right, along the street in the north of the city) has to come out
    //  at exactly 15 tiles, on the middle one of the bridge's three
    //  columns. One tile less or more and the way up stops at a trainer of
    //  the bridge (they stand in the two outer columns), no battle starts,
    //  and the program mashed B until someone looked. The same with a bag
    //  that has no room for the Nugget. Now a wait that takes far longer
    //  than it can is an error, which the loop at the end of this function
    //  counts in "Errors" and gets past.
    auto give_up_after = [&](WallClock started, std::chrono::seconds limit, const std::string& message){
        if (current_time() - started <= limit){
            return;
        }
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "NuggetBridgeFarmer: " + message,
            env.console
        );
    };

    auto leave_center = [&](){
        env.console.log("Exiting Pokemon Center...");
        WallClock wait_start = current_time();
        while (true){
            BlackScreenWatcher pokemon_ceter_exit(COLOR_RED);

            int ret = run_until<ProControllerContext>(
                env.console, context,
                [](ProControllerContext& context){
                    pbf_press_dpad(context, DPAD_DOWN, 2000ms, 0ms);
                },
                { pokemon_ceter_exit }
            );

            if (ret == 0){
                break;
            }
            give_up_after(
                wait_start, std::chrono::seconds(30),
                "Did not leave the Pokemon Center within 30 seconds of walking down. Start in front of the "
                "nurse of Cerulean City's Pokemon Center. (After a battle that was won instead of lost the "
                "player is still on the bridge: the Rocket gives a Nugget each time only until he is beaten.)"
            );
        }

        env.console.log("Detecting overworld...");
        wait_start = current_time();
        while (true){
            BlackScreenOverWatcher overworld_entered(COLOR_RED);

            int ret = wait_until(
                env.console, context,
                std::chrono::milliseconds(2000),
                {overworld_entered}
            );

            if (ret == 0){
                break;
            }
            give_up_after(
                wait_start, std::chrono::seconds(30),
                "The city did not show within 30 seconds of leaving the Pokemon Center."
            );
        }

        // There is a small delay from seeing the overworld to being able to a actually move.
        pbf_wait(context, 1000ms);
        context.wait_for_all_requests();
    };

    //  AIPlaysAll: a party that happened to win the last battle still stands
    //  on the bridge, and nothing above tells that from a loss. A save there
    //  would keep the Rocket beaten, and he would never give a Nugget again.
    //  Walking down only leads through a door for someone in the Pokemon
    //  Center, so go out and back in first. That is also where the reset
    //  after a failure puts the player: on the doormat, from where a round
    //  starts the same way as from the nurse. (Which way they look does not
    //  matter: the way out holds down for two seconds, which turns them.)
    auto save_in_center = [&](){
        leave_center();
        enter_pokecenter(env.console, context);
        env.console.log("Saving game...");
        save_game_to_overworld(env.console, context);
    };

    //  One Nugget: from the Pokemon Center to the Rocket and, by losing to
    //  him, back to the nurse.
    auto farm_nugget = [&](){
        leave_center();

        env.console.log("Navigating to Team Rocket member...");

        if (WALK_ALONG_WALLS){
            //  AIPlaysAll (experimental): the same walk up to the street in
            //  the north of the city. Then right to anywhere below the bay
            //  under the bridge (6 tiles wide), a little up into it, left to
            //  its wall (the bridge's left column), one step right (its
            //  middle column), and up to the Rocket. Walked frame by frame
            //  on the game's map with its own rules for steps, turns and
            //  bumps: the one step stands 70 ms less and 40 ms more of a
            //  hold of 90 ms, every other leg 180 ms or more either way. In
            //  the walk below the fifth leg stands 60 ms less and 55 ms more
            //  of 1950 ms, and a pause of the game anywhere in those two
            //  seconds counts; here only one that falls on the one step.
            ssf_press_button(context, BUTTON_B, 0ms, 13000ms);
            pbf_press_dpad(context, DPAD_LEFT, 590ms, 0ms);
            pbf_press_dpad(context, DPAD_UP, 510ms, 0ms);
            pbf_press_dpad(context, DPAD_LEFT, 1550ms, 0ms);
            pbf_press_dpad(context, DPAD_UP, 1175ms, 0ms);
            pbf_press_dpad(context, DPAD_RIGHT, 2140ms, 0ms);
            pbf_press_dpad(context, DPAD_UP, 200ms, 0ms);
            pbf_press_dpad(context, DPAD_LEFT, 900ms, 0ms);
            pbf_press_dpad(context, DPAD_RIGHT, 90ms, 0ms);
            pbf_press_dpad(context, DPAD_UP, 5300ms, 0ms);
        }else{
            ssf_press_button(context, BUTTON_B, 0ms, 12000ms);
            pbf_press_dpad(context, DPAD_LEFT, 590ms, 0ms);
            pbf_press_dpad(context, DPAD_UP, 510ms, 0ms);
            pbf_press_dpad(context, DPAD_LEFT, 1550ms, 0ms);
            pbf_press_dpad(context, DPAD_UP, 1175ms, 0ms);
            pbf_press_dpad(context, DPAD_RIGHT, 1950ms, 0ms);
            pbf_press_dpad(context, DPAD_UP, 5300ms, 0ms);
        }

        context.wait_for_all_requests();

        env.console.log("Starting battle...");
        bool rocket_spoke = false;
        WallClock wait_start = current_time();
        while (true){
            BattleMenuWatcher battle_menu(COLOR_RED);
            WhiteDialogWatcher rocket_dialog(COLOR_RED);
            std::vector<PeriodicInferenceCallback> callbacks{ battle_menu };
            if (!rocket_spoke){
                callbacks.emplace_back(rocket_dialog);
            }

            int ret = run_until<ProControllerContext>(
                env.console, context,
                [](ProControllerContext& context){
                    pbf_mash_button(context, BUTTON_B, 2000ms);
                },
                callbacks
            );

            if (ret == 0){
                break;
            }
            if (ret == 1){
                env.console.log("The Rocket speaks.");
                rocket_spoke = true;
                continue;
            }
            //  He speaks when the player steps in front of him (B starts no
            //  talk by itself), and then battles unless the bag has no room
            //  for the Nugget. No reset for that: it only takes away the
            //  Nuggets since the last save, and the bag is full again after
            //  as many.
            if (rocket_spoke && current_time() - wait_start > std::chrono::seconds(90)){
                stats.errors++;
                env.update_stats();
                throw UserSetupError(
                    env.console,
                    "The Rocket spoke, but no battle started within 90 seconds of the walk to him. That happens "
                    "when the bag has no room for another Nugget: sell or store some items and start again. The "
                    "Nuggets since the last save are in the bag, but not saved yet."
                );
            }
            //  His talk, the Nugget's jingle and the start of the battle
            //  take about 20 seconds.
            give_up_after(
                wait_start, std::chrono::seconds(90),
                "The battle with the Rocket did not start within 90 seconds of the walk to him. The walk "
                "goes by timings alone and did not end in front of him, or he has no Nugget to give: the "
                "bag has no room for it, or he was beaten before."
            );
        }

        env.console.log("Losing battle...");
        wait_start = current_time();
        while (true){
            BlackScreenWatcher battle_lost(COLOR_RED);

            int ret = run_until<ProControllerContext>(
                env.console, context,
                [](ProControllerContext& context){
                    pbf_mash_button(context, BUTTON_A, 2000ms);
                },
                { battle_lost }
            );

            if (ret == 0){
                break;
            }
            give_up_after(
                wait_start, std::chrono::seconds(600),
                "The battle was not over within 10 minutes. The party has to lose to the Rocket, and "
                "quickly: this program is meant for a single weak Pokemon."
            );
        }

        env.console.log("Talking to nurse joy...");
        wait_start = current_time();
        while (true){
            WhiteDialogWatcher nurse_joy_dialog(COLOR_RED);
            int ret = run_until<ProControllerContext>(
                env.console, context,
                [](ProControllerContext& context){
                    pbf_mash_button(context, BUTTON_B, 2000ms);
                },
                { nurse_joy_dialog }
            );

            if (ret == 0){
                break;
            }
            give_up_after(
                wait_start, std::chrono::seconds(60),
                "The nurse did not speak within 60 seconds of the battle's end."
            );
        }

        // Spam B till nurse joy stops talking
        wait_start = current_time();
        while (true){
            WhiteDialogWatcher nurse_joy_dialog(COLOR_RED);
            int ret = run_until<ProControllerContext>(
                env.console, context,
                [](ProControllerContext& context){
                    pbf_mash_button(context, BUTTON_B, 2000ms);
                },
                { nurse_joy_dialog }
            );

            if (ret != 0){
                break;
            }
            give_up_after(
                wait_start, std::chrono::seconds(60),
                "The nurse's talk did not end within 60 seconds."
            );
        }

        stats.nuggets++;
        env.update_stats();
    };

    //  AIPlaysAll: one walk that missed the Rocket ended the program. Every
    //  save is made where a round can start, so after a failure a reset puts
    //  the player back there, whatever went wrong.
    //
    //  The failures count from the last save on, not from the last Nugget:
    //  a Nugget that the next reset takes away again gets nowhere. A party
    //  that beats the Rocket has a Nugget each time and never comes back to
    //  the nurse; that would go on forever. Each failure halves the number
    //  of Nuggets to the next save, so that a walk that misses now and then
    //  still gets there.
    const uint32_t MAX_FAILURES = 5;
    bool saved = false;
    uint32_t nuggets_since_last_save = 0;
    uint32_t failures_since_last_save = 0;
    while (true){
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
        if (NUM_NUGGETS != 0 && stats.nuggets >= NUM_NUGGETS){
            break;
        }

        const uint32_t save_every = PERIODIC_SAVE;
        try{
            const uint32_t next_save = std::max<uint32_t>(save_every >> failures_since_last_save, 1);
            if (save_every != 0 && (!saved || nuggets_since_last_save >= next_save)){
                save_in_center();
                saved = true;
                nuggets_since_last_save = 0;
                failures_since_last_save = 0;
            }

            farm_nugget();
            nuggets_since_last_save++;
        }catch (OperationFailedException& e){
            stats.errors++;
            env.update_stats();
            failures_since_last_save++;
            if (!saved || save_every == 0 || failures_since_last_save >= MAX_FAILURES){
                throw;
            }
            e.send_recoverable_error_notif_and_telemetry_report(env, NOTIFICATION_ERROR_RECOVERABLE);

            env.console.log(
                "Failure " + std::to_string(failures_since_last_save) + " of " + std::to_string(MAX_FAILURES) +
                " since the last save. Going back to that save, without the " +
                std::to_string(nuggets_since_last_save) + " Nuggets since then.",
                COLOR_RED
            );
            soft_reset(env.console, context);
            stats.resets++;
            //  The count is of the Nuggets the player has.
            stats.nuggets -= nuggets_since_last_save;
            nuggets_since_last_save = 0;
            env.update_stats();
        }

        if (STOP_AFTER_CURRENT.should_stop()){
            break;
        }
    }

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


}
}
}
