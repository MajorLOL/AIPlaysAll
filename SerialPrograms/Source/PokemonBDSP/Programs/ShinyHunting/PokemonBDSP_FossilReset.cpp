/*  Fossil Reset
 *
 *  From: AIPlaysAll
 *
 *  The presses at the counter are those of Fossil RNG.
 *
 */

#include <atomic>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Notification.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonBDSP/PokemonBDSP_Navigation.h"
#include "PokemonBDSP/PokemonBDSP_SummaryNavigation.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP/Inference/PokemonBDSP_SummaryReader.h"
#include "PokemonBDSP/Programs/PokemonBDSP_GameEntry.h"
#include "PokemonBDSP_FossilReset.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;


//  A sparkle makes 10% of its place red, and without one it is 0%.
const double SPARKLE_SHARE = 0.05;
const double DOUBT_SHARE = 0.005;

const size_t MAX_FAILURES = 3;


SummarySparkle judge_sparkle(double share){
    if (share < 0){
        return SummarySparkle::Unreadable;
    }
    if (share > SPARKLE_SHARE){
        return SummarySparkle::Shiny;
    }
    return share > DOUBT_SHARE ? SummarySparkle::Doubt : SummarySparkle::NotShiny;
}


FossilReset_Descriptor::FossilReset_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonBDSP:FossilReset",
        STRING_POKEMON + " BDSP", "Fossil Reset",
        "",
        "Shiny hunt a fossil at the Oreburgh Mining Museum by resetting the game. "
        "Experimental: not tried on a Switch yet.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct FossilReset_Descriptor::Stats : public StatsTracker{
    Stats()
        : resets(m_stats["Resets"])
        , shinies(m_stats["Shinies"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Resets");
        m_display_order.emplace_back("Shinies", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> FossilReset_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


FossilReset::FossilReset()
    : HOW_TO(
        "<b>Before you start:</b>"
        "<br>1. Keep one place free in your party. The program looks at the last Pok\u00e9mon of your party."
        "<br>2. Bring one kind of fossil. With more than one kind, the first in the list is taken."
        "<br>3. In the Oreburgh Mining Museum, stand at the counter of the woman who restores fossils, "
        "so that A talks to her."
        "<br>4. Save the game there, and start this program with the game on screen."
        "<br>When it finds a shiny it stops, with the game not saved. Save it yourself."
    )
    , MAX_RESETS(
        "<b>Maximum resets:</b><br>Set this to zero for no limit.",
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_SHINY(
        "Shiny Fossil",
        true, true, ImageAttachmentMode::JPG,
        {"Notifs", "Showcase"}
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_SHINY,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(MAX_RESETS);
    PA_ADD_OPTION(TAKE_VIDEO);
    PA_ADD_OPTION(RESET_PICTURES);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


bool FossilReset::receive_fossil(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    //  Face the counter, which is above the player.
    pbf_press_button(context, BUTTON_B, 80ms, 150ms);
    pbf_press_dpad(context, DPAD_UP, 40ms, 300ms);

    bool talking = false;
    for (size_t c = 0; c < 3 && !talking; c++){
        pbf_press_button(context, BUTTON_A, 80ms, 0ms);
        context.wait_for_all_requests();
        ShortDialogWatcher dialog;
        talking = wait_until(env.console, context, 3000ms, {{dialog}}) == 0;
    }
    if (!talking){
        env.log("No talk began at the counter.", COLOR_RED);
        return false;
    }
    context.wait_for(1500ms);

    //  Yes to her questions, and the first fossil if there is a choice.
    for (size_t c = 0; c < 4; c++){
        pbf_press_button(context, BUTTON_A, 80ms, 1500ms);
    }
    //  The rest of the talk, and no nickname.
    pbf_mash_button(context, BUTTON_B, 10000ms);
    context.wait_for_all_requests();
    if (!close_overworld_dialog(env.console, context)){
        env.log("The talk at the counter did not end.", COLOR_ORANGE);
    }
    return true;
}


SummarySparkle FossilReset::look_for_sparkle(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, VideoSnapshot& page
){
    if (!navigate_to_party_summary(env, context, 0)){
        env.log("Could not open the summary. Trying once more.", COLOR_ORANGE);
        pbf_mash_button(context, BUTTON_B, 5000ms);
        context.wait_for_all_requests();
        if (!navigate_to_party_summary(env, context, 0)){
            return SummarySparkle::Unreadable;
        }
    }

    SummaryReader reader;
    SummarySparkle result = SummarySparkle::Unreadable;
    for (size_t c = 0; c < 3; c++){
        bool shiny = false;
        read_summary_shiny(env, context, shiny, &page);
        if (!page){
            continue;
        }
        const SummarySparkle look = judge_sparkle(reader.read_shiny_share(env.logger(), page));
        if (look == SummarySparkle::Shiny || look == SummarySparkle::NotShiny){
            return look;
        }
        //  A doubt stays one, until a clear look at the page.
        if (look == SummarySparkle::Doubt){
            result = look;
        }
    }
    return result;
}


bool FossilReset::check_level(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, const VideoSnapshot& page
){
    SummaryReader reader;
    int16_t level = reader.read_level(env.logger(), page);
    if (level > 1){
        //  Look again before saying so.
        bool shiny = false;
        VideoSnapshot again;
        read_summary_shiny(env, context, shiny, &again);
        level = again ? reader.read_level(env.logger(), again) : (int16_t)-1;
    }
    if (level > 1){
        throw UserSetupError(
            env.logger(),
            "The last Pokemon of your party is level " + std::to_string(level) + ", but a fossil is level 1. "
            "Keep one place free in your party, bring a fossil, and save the game at the counter."
        );
    }
    return level == 1;
}


void FossilReset::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    FossilReset_Descriptor::Stats& stats = env.current_stats<FossilReset_Descriptor::Stats>();

    require_player(env.console, context, BUTTON_B);

    //  A picture of every look for a shiny, in Screenshots/ResetPictures.
    AIPlaysAll::ResetPictures pictures(env.console, "BDSP-FossilReset", RESET_PICTURES);

    uint64_t resets = 0;
    size_t failures = 0;
    std::string failure;
    bool reset = false;
    //  The party is the same after every reset, so this needs to be seen only once.
    bool level_seen = false;
    bool found = false;

    while (true){
        env.update_stats();
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        if (failures >= MAX_FAILURES){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "Failed " + std::to_string(MAX_FAILURES) + " times in a row. The last time: " + failure,
                env.console
            );
        }

        if (reset){
            const uint32_t max_resets = MAX_RESETS;
            if (max_resets != 0 && resets >= max_resets){
                env.log("Reached the maximum number of resets.");
                break;
            }
            go_home(env.console, context);
            if (!reset_game_from_home(
                env, env.console, context,
                ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_FAST
            )){
                stats.errors++;
                failures++;
                failure = "The game did not start again.";
                continue;
            }
            resets++;
            stats.resets++;
            env.update_stats();
        }
        reset = true;

        if (!receive_fossil(env, context)){
            stats.errors++;
            failures++;
            failure = "No talk began. Stand at the counter of the woman who restores fossils, facing her, "
                "and save the game there.";
            continue;
        }

        VideoSnapshot page;
        const SummarySparkle sparkle = look_for_sparkle(env, context, page);
        if (page){
            pictures.add(page);
        }

        if (sparkle == SummarySparkle::Shiny){
            env.log("Found a shiny!", COLOR_BLUE);
            stats.shinies++;
            env.update_stats();
            found = true;
            send_program_notification(
                env, NOTIFICATION_SHINY,
                COLOR_STAR_SHINY,
                "Shiny Fossil",
                {{"Resets in this run:", std::to_string(resets)}},
                "",
                page, true
            );
            if (TAKE_VIDEO){
                //  Back to the page with the sparkle.
                pbf_press_dpad(context, DPAD_LEFT, 100ms, 1500ms);
                pbf_press_button(context, BUTTON_CAPTURE, 2000ms, 5000ms);
                context.wait_for_all_requests();
            }
            break;
        }

        if (sparkle == SummarySparkle::Doubt){
            //  Rather stop for nothing than reset a shiny away.
            stats.errors++;
            env.update_stats();
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "It is not clear whether this fossil is shiny, so the game was not reset. "
                "Look at it yourself, and save the game if it is.",
                env.console
            );
        }

        if (sparkle == SummarySparkle::Unreadable){
            stats.errors++;
            failures++;
            failure = "The summary of the last party member could not be read.";
            env.log(failure, COLOR_RED);
            continue;
        }

        if (!level_seen){
            level_seen = check_level(env, context, page);
        }
        failures = 0;
        env.log("Not shiny.");
    }

    env.update_stats();
    send_program_finished_notification(
        env, NOTIFICATION_PROGRAM_FINISH,
        found ? "Found a shiny. The game is not saved yet." : "Reached the maximum number of resets."
    );
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


}
}
}
