/*  Shiny Hunt - Wild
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
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_BattleDialogs.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_DialogDetector.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Navigation.h"
#include "PokemonRSE_ShinyHunt-Wild.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


ShinyHuntWild_Descriptor::ShinyHuntWild_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonRSE:ShinyHuntWild",
        Pokemon::STRING_POKEMON + " RSE", "Shiny Hunt - Wild",
        "",
        "Shiny hunt wild Pokémon where the player stands: turning in place in the grass, or fishing.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct ShinyHuntWild_Descriptor::Stats : public StatsTracker{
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
std::unique_ptr<StatsTracker> ShinyHuntWild_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


ShinyHuntWild::ShinyHuntWild()
    : HOW_TO(
        "<b>Before you start:</b> text speed Fast and the game's sound on (a shiny is heard), with a lead that "
        "can always run (a Smoke Ball, or faster than the wild ones). To turn in place, stand in the grass or a "
        "cave facing another way than the first turn: it takes no steps, so it works in the Safari Zone too, and "
        "it meets the roaming Latios or Latias when it is on the route. To fish, register a rod (it is used with "
        "the - button) and face the water; for Feebas, stand at a tile of Route 119 where it bites.<br><br>"
        "Experimental: not tried on a console yet."
    )
    , METHOD(
        "<b>How to start a battle:</b>",
        {
            {Method::SPIN_LEFT_RIGHT,   "spin-lr",  "Turn in place, left and right"},
            {Method::SPIN_UP_DOWN,      "spin-ud",  "Turn in place, up and down"},
            {Method::FISHING,           "fishing",  "Fish with the registered rod"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Method::SPIN_LEFT_RIGHT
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
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


int ShinyHuntWild::spin(SingleSwitchProgramEnvironment& env, ProControllerContext& context, bool leftright) const{
    BlackScreenWatcher battle_triggered(COLOR_RED);
    AdvanceBattleDialogWatcher battle_entered(COLOR_RED);
    context.wait_for_all_requests();

    //  A minute of turning, then a look whether anything went wrong.
    int ret = run_until<ProControllerContext>(
        env.console, context,
        [leftright](ProControllerContext& context){
            for (size_t c = 0; c < 160; c++){
                if (leftright){
                    pbf_move_left_joystick(context, {+1, 0}, 33ms, 150ms);
                    pbf_move_left_joystick(context, {-1, 0}, 33ms, 150ms);
                }else{
                    pbf_move_left_joystick(context, {0, +1}, 33ms, 150ms);
                    pbf_move_left_joystick(context, {0, -1}, 33ms, 150ms);
                }
            }
        },
        {battle_triggered, battle_entered}
    );
    if (ret < 0){
        return -1;
    }
    return handle_encounter(env.console, context, true) ? 1 : 0;
}

int ShinyHuntWild::fish(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const{
    for (int cast = 0; cast < 60; cast++){
        BlackScreenWatcher battle_entered(COLOR_RED);
        AdvanceBattleDialogWatcher battle_dialog(COLOR_RED);
        BattleMenuWatcher battle_menu(COLOR_RED);
        DialogWatcher dialog(COLOR_YELLOW);

        //  The registered rod.
        pbf_press_button(context, BUTTON_MINUS, 200ms, 200ms);
        context.wait_for_all_requests();
        int ret = wait_until(
            env.console, context, 8000ms,
            {battle_entered, battle_dialog, battle_menu, dialog}
        );
        if (ret >= 0 && ret <= 2){
            return handle_encounter(env.console, context, true) ? 1 : 0;
        }
        if (ret == 3){
            //  "Not even a nibble..." or "It got away...": closed by B, the
            //  way Pokemon Automation's fishing in FireRed and LeafGreen
            //  does it (fish_encounter()); a bite goes to the battle by
            //  itself.
            pbf_press_button(context, BUTTON_B, 200ms, 200ms);
            context.wait_for_all_requests();
        }
    }
    return -1;
}


void ShinyHuntWild::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    ShinyHuntWild_Descriptor::Stats& stats = env.current_stats<ShinyHuntWild_Descriptor::Stats>();

    home_black_border_check(env.console, context);

    const Method method = METHOD;
    uint16_t misses = 0;
    while (true){
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        int result = -1;
        try{
            switch (method){
            case Method::SPIN_LEFT_RIGHT:   result = spin(env, context, true); break;
            case Method::SPIN_UP_DOWN:      result = spin(env, context, false); break;
            case Method::FISHING:           result = fish(env, context); break;
            }
        }catch (OperationFailedException&){
            //  A black screen that was no battle: try again a few times.
            env.log("No battle after all.", COLOR_RED);
            pbf_mash_button(context, BUTTON_B, 2000ms);
            context.wait_for_all_requests();
            result = -1;
        }

        if (result < 0){
            stats.errors++;
            env.update_stats();
            if (++misses >= 5){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "No battle started 5 times in a row: is the player in the grass, or facing water with a rod registered?",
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
            AIPlaysAll::send_shiny_clip(env, env.console, NOTIFICATION_SHINY, "ShinyHunt-Wild");
            break;
        }

        stats.encounters++;
        env.update_stats();
        flee_battle(env.console, context);
        context.wait_for_all_requests();
    }

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



}
}
}
