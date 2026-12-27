/*  Shiny Hunt - Wild
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <utility>
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "AIPlaysAll/AIPlaysAll_TurnInPlace.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_BattleDialogs.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_DialogDetector.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_FishingDetector.h"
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
        "can always run: it holds a Smoke Ball or has the ability Run Away. A lead that is only faster cannot run "
        "from Trapinch, Wobbuffet, Wynaut and the like (Arena Trap, Shadow Tag); it then fights them with its "
        "first move. To turn in place, stand in the grass or a cave facing another way than the first turn: it "
        "takes no steps, so it works in the Safari Zone too, and it meets the roaming Latios or Latias when it is "
        "on the route. To fish, register a rod (it is used with the - button) and face the water; for Feebas, "
        "stand at a tile of Route 119 where it bites.<br><br>"
        "Experimental: not tried on a console yet."
    )
    , METHOD(
        "<b>How to start a battle:</b>",
        {
            {Method::SPIN_LEFT_RIGHT,   "spin-lr",  "Turn in place (stand facing up or down)"},
            {Method::SPIN_UP_DOWN,      "spin-ud",  "Turn in place (stand facing left or right)"},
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
    PA_ADD_OPTION(PACE);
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
            AIPlaysAll::turn_in_place(context, leftright, 60000ms);
        },
        {battle_triggered, battle_entered}
    );
    if (ret < 0){
        return -1;
    }
    return handle_encounter(env.console, context, true) ? 1 : 0;
}

int ShinyHuntWild::fish(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const{
    int not_fishing = 0;
    for (int cast = 0; cast < 60; cast++){
        FishingWatcher fishing(COLOR_YELLOW);

        //  The registered rod.
        pbf_press_button(context, BUTTON_MINUS, 200ms, 0ms);
        context.wait_for_all_requests();

        //  One cast: A at each "Oh! A bite!", B at the messages, until the
        //  battle or the text box is gone. What the game does is in
        //  PokemonRSE_FishingDetector.h. The longest cast (six rounds with
        //  the Super Rod) takes half a minute.
        const WallClock deadline = current_time() + std::chrono::seconds(60);
        bool closed = false;
        while (current_time() < deadline){
            BlackScreenWatcher battle_entered(COLOR_RED);
            AdvanceBattleDialogWatcher battle_dialog(COLOR_RED);
            BattleMenuWatcher battle_menu(COLOR_RED);

            //  At most 4 seconds of dots go by without something to press.
            //  After a message that was closed: the battle, if there was a
            //  bite ("A POKeMON's on the hook!"), or nothing.
            const Milliseconds timeout = !closed ? 8000ms : fishing.reactions().bites() > 0 ? 6000ms : 500ms;
            int ret = wait_until(
                env.console, context, timeout,
                {battle_entered, battle_dialog, battle_menu, {fishing, 16ms}}
            );
            if (ret >= 0 && ret <= 2){
                return handle_encounter(env.console, context, true) ? 1 : 0;
            }
            const FishingReactions::Action action = fishing.take_action();
            if (action == FishingReactions::Action::NONE){
                break;
            }
            if (action == FishingReactions::Action::PULL){
                env.log("A bite: A.");
                pbf_press_button(context, BUTTON_A, 100ms, 0ms);
                closed = false;
            }else{
                pbf_press_button(context, BUTTON_B, 100ms, 100ms);
                closed = true;
            }
            context.wait_for_all_requests();
        }

        if (closed && fishing.reactions().bites() > 0){
            env.log("No battle after the bite: the A came too late, or the fish got away.", COLOR_ORANGE);
        }

        //  The rod never was in the water: no rod registered, or no water.
        if (fishing.reactions().fishing()){
            not_fishing = 0;
        }else if (++not_fishing >= 5){
            env.log("No fishing after 5 presses of the - button.", COLOR_RED);
            return -1;
        }
    }
    return -1;
}


void ShinyHuntWild::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    ShinyHuntWild_Descriptor::Stats& stats = env.current_stats<ShinyHuntWild_Descriptor::Stats>();
    //  AIPlaysAll: enough pictures a second for the clip of a shiny.
    AIPlaysAll::ShinyClipScope shiny_clip(env.console);

    shiny_sound_check(env.console, context);
    home_black_border_check(env.console, context);
    //  AIPlaysAll: the pace and the odds, on the page and in the messages.
    AIPlaysAll::HuntPace pace(env, PACE, NOTIFICATION_STATUS_UPDATE);

    const Method method = METHOD;
    //  Swapped after every battle: the first turn must not be where the player faces.
    bool leftright = method == Method::SPIN_LEFT_RIGHT;
    uint16_t misses = 0;
    while (true){
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        int result = -1;
        try{
            switch (method){
            case Method::SPIN_LEFT_RIGHT:
            case Method::SPIN_UP_DOWN:
                result = spin(env, context, std::exchange(leftright, !leftright));
                break;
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

        pace.looked(result == 1);
        if (result == 1){
            stats.shinies++;
            env.update_stats();
            send_program_notification(
                env,
                NOTIFICATION_SHINY,
                COLOR_YELLOW,
                "Shiny found!",
                {{"Hunt:", pace.result()}}, "",
                env.console.video().snapshot(),
                true
            );
            //  AIPlaysAll: a clip of the last seconds, in Screenshots/ShinyClips and in a message.
            AIPlaysAll::send_shiny_clip(env, env.console, NOTIFICATION_SHINY, "ShinyHunt-Wild");
            break;
        }

        stats.encounters++;
        env.update_stats();
        //  Two more tries from the start before the hunt ends: it can be days old.
        for (int tries = 1;; tries++){
            try{
                flee_or_fight_battle(env.console, context);
                break;
            }catch (OperationFailedException&){
                stats.errors++;
                env.update_stats();
                if (tries >= 3){
                    throw;
                }
                env.log("Still in the battle. Trying again.", COLOR_RED);
            }
        }
        context.wait_for_all_requests();
    }

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



}
}
}
