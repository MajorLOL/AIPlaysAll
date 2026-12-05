/*  Shiny Hunt - Sweet Scent
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "PokemonFRLG_ShinyHunt-SweetScent.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


ShinyHuntSweetScent_Descriptor::ShinyHuntSweetScent_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonFRLG:ShinyHuntSweetScent",
        Pokemon::STRING_POKEMON + " FRLG", "Shiny Hunt - Sweet Scent",
        "",
        "Shiny hunt without walking: Sweet Scent from the party, or turning in place in the grass (also in the Safari Zone).",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct ShinyHuntSweetScent_Descriptor::Stats : public StatsTracker{
    Stats()
        : encounters(m_stats["Encounters"])
        , shinies(m_stats["Shinies"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Encounters");
        m_display_order.emplace_back("Shinies");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& encounters;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> ShinyHuntSweetScent_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


ShinyHuntSweetScent::ShinyHuntSweetScent()
    : HOW_TO(
        "<b>Before you start:</b> text speed Fast and the game's sound on (a shiny is heard). Stand in the grass "
        "(or in a cave) where the Pokémon you want appears, with a lead that can always run (a Smoke Ball, or "
        "faster than the wild ones). For Sweet Scent, a Pokémon in the party knows it: say how many places it is "
        "from the last. For turning in place, stand in the grass facing another way than the first turn. Turning "
        "takes no steps, so it works in the Safari Zone too.<br><br>"
        "Experimental: not tried on a Switch yet."
    )
    , METHOD(
        "<b>How to start a battle:</b>",
        {
            {Method::SWEET_SCENT,       "sweet-scent",  "Sweet Scent from the party"},
            {Method::SPIN_LEFT_RIGHT,   "spin-lr",      "Turn in place, left and right"},
            {Method::SPIN_UP_DOWN,      "spin-ud",      "Turn in place, up and down"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Method::SWEET_SCENT
    )
    , FROM_LAST(
        "<b>Sweet Scent user:</b><br>How many places from the last of the party (0 = the last).",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 5
    )
    , GO_HOME_WHEN_DONE(true)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATION_SHINY("Shiny found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_SHINY,
        &NOTIFICATION_PROGRAM_FINISH,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(METHOD);
    PA_ADD_OPTION(FROM_LAST);
    PA_ADD_OPTION(SPECIES_TALLY);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


void ShinyHuntSweetScent::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    ShinyHuntSweetScent_Descriptor::Stats& stats = env.current_stats<ShinyHuntSweetScent_Descriptor::Stats>();

    home_black_border_check(env.console, context);
    SPECIES_TALLY.reset();

    const Method method = METHOD;
    uint16_t misses = 0;
    while (true){
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        //  -1: no battle, 0: a battle that is not shiny, 1: a shiny.
        int result = -1;
        if (method == Method::SWEET_SCENT){
            use_sweet_scent_from_overworld(env.console, context, FROM_LAST);
            BlackScreenWatcher battle_entered(COLOR_RED);
            context.wait_for_all_requests();
            if (wait_until(env.console, context, 10000ms, {battle_entered}) == 0){
                result = handle_encounter(env.console, context, true) ? 1 : 0;
            }else{
                //  "Looks like there's nothing here": close it.
                pbf_mash_button(context, BUTTON_B, 2000ms);
            }
        }else{
            result = grass_spin(env.console, context, method == Method::SPIN_LEFT_RIGHT);
        }

        if (result < 0){
            stats.errors++;
            env.update_stats();
            if (++misses >= 5){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "No battle started 5 times in a row: is the player in the grass, and does the Pokémon know Sweet Scent?",
                    env.console
                );
            }
            continue;
        }
        misses = 0;

        if (result == 1){
            stats.shinies++;
            env.update_stats();
            send_program_notification(
                env,
                NOTIFICATION_SHINY,
                COLOR_YELLOW,
                "Shiny found!",
                {}, "",
                env.console.video().snapshot(),
                true
            );
            //  AIPlaysAll: a clip of the last seconds, in Screenshots/ShinyClips and in a message.
            AIPlaysAll::send_shiny_clip(env, env.console, NOTIFICATION_SHINY, "ShinyHunt-SweetScent");
            SPECIES_TALLY.count(env.console, true);
            break;
        }

        stats.encounters++;
        env.update_stats();
        SPECIES_TALLY.count(env.console, false);
        flee_battle(env.console, context);
        context.wait_for_all_requests();
    }

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



}
}
}
