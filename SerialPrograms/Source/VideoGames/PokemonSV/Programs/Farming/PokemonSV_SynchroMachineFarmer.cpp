/*  Synchro Machine Farmer
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/StartupChecks/StartProgramChecks.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_BlueberryPointsReader.h"
#include "VideoGames/PokemonSV/Inference/Battles/PokemonSV_NormalBattleMenus.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_DialogDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_LetsGoHpReader.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_LetsGoKillDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_OverworldDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_SynchroMachineDetector.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_GameEntry.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_SaveGame.h"
#include "VideoGames/PokemonSV/Programs/Battles/PokemonSV_Battles.h"
#include "PokemonSV_SynchroMachineFarmer.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


SynchroMachineFarmer_Descriptor::SynchroMachineFarmer_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSV:SynchroMachineFarmer",
        STRING_POKEMON + " SV", "Synchro Machine Farmer",
        "",
        "Farm BP or materials with the Synchro Machine of The Indigo Disk.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
struct SynchroMachineFarmer_Descriptor::Stats : public StatsTracker{
    Stats()
        : m_syncs(m_stats["Synchronizations"])
        , m_talks(m_stats["Talks"])
        , m_BP(m_stats["BP"])
        , m_knockouts(m_stats["Knockouts"])
        , m_heals(m_stats["Auto Heals"])
        , m_resets(m_stats["Save & Reset"])
        , m_errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Synchronizations");
        m_display_order.emplace_back("Talks", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("BP", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Knockouts", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Auto Heals", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Save & Reset", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& m_syncs;
    std::atomic<uint64_t>& m_talks;
    std::atomic<uint64_t>& m_BP;
    std::atomic<uint64_t>& m_knockouts;
    std::atomic<uint64_t>& m_heals;
    std::atomic<uint64_t>& m_resets;
    std::atomic<uint64_t>& m_errors;
};
std::unique_ptr<StatsTracker> SynchroMachineFarmer_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



SynchroMachineFarmer::~SynchroMachineFarmer(){
    GOAL.remove_listener(*this);
}
SynchroMachineFarmer::SynchroMachineFarmer()
    : INSTRUCTIONS_BP(
        "Stand right in front of Synclaire in the Central Plaza of the Terarium, facing her and not riding, and save the game. "
        "She has to have given you the Synchro Machine.<br>"
        "Put a small " + STRING_POKEMON + " that does not float first in your party, for example Foongus."
    )
    , INSTRUCTIONS_MATERIALS(
        "Stand in the Terarium among the wild " + STRING_POKEMON + " whose materials you want, not riding, on flat ground without water nearby, and save the game. "
        "The deepest part of Chargestone Cavern works well.<br>"
        "Put a strong " + STRING_POKEMON + " that walks first in your party, for example Garchomp, and take medicine along for the healing.<br>"
        "<b>Wild shiny " + STRING_POKEMON + " are knocked out too.</b>"
    )
    , GO_HOME_WHEN_DONE(true)
    , GOAL(
        "<b>What to farm:</b>",
        {
            {Goal::BP,          "bp",           "BP from Synclaire"},
            {Goal::MATERIALS,   "materials",    "Materials and experience"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Goal::BP
    )
    , TIME_LIMIT_MINUTES(
        "<b>Time Limit (minutes):</b><br>Stop after this many minutes. 0 runs until you stop it.",
        LockMode::UNLOCK_WHILE_RUNNING,
        480
    )
    , BP_LIMIT(
        "<b>BP Limit:</b><br>Stop once this much BP was collected. 0 disables this option.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0
    )
    , SYNCS_PER_TALK(
        "<b>Synchronizations per Talk:</b><br>Talk to Synclaire after this many. She gives 10 to 50 BP after 10.",
        LockMode::UNLOCK_WHILE_RUNNING,
        10, 1, 100
    )
    , MOVEMENT(
        "<b>Movement:</b><br>How your " + STRING_POKEMON + " walks around the place where you stand.",
        {
            {Movement::SMALL_CIRCLES,   "small-circles",    "Small circles"},
            {Movement::LARGE_CIRCLES,   "large-circles",    "Large circles"},
            {Movement::BACK_AND_FORTH,  "back-and-forth",   "Back and forth"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        Movement::SMALL_CIRCLES
    )
    , MINUTES_PER_SYNC(
        "<b>Minutes per Synchronization:</b><br>Then your " + STRING_POKEMON + " comes back and starts again from where you stand.",
        LockMode::UNLOCK_WHILE_RUNNING,
        10, 1, 60
    )
    , AUTO_HEAL_PERCENT(
        "<b>Auto-Heal %</b><br>Auto-heal if your HP drops below this percentage.",
        LockMode::UNLOCK_WHILE_RUNNING,
        60, 0, 100
    )
    , SAVE_RESET_MINUTES(
        "<b>Save and reset the game every this many minutes:</b><br>"
        "Players report that the Synchro Machine stops working after some hours of this. 0 disables this option.<br>"
        "After an error the program saves and restarts the game too, whatever you set here.",
        LockMode::UNLOCK_WHILE_RUNNING,
        90
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
    , m_start(WallClock::min())
    , m_last_reset(WallClock::min())
    , m_synced_before(false)
    , m_last_BP(-1)
    , m_lost_progress(false)
    , m_talks_without_BP(0)
    , m_short_syncs(0)
{
    PA_ADD_OPTION(GOAL);
    PA_ADD_OPTION(INSTRUCTIONS_BP);
    PA_ADD_OPTION(INSTRUCTIONS_MATERIALS);
    PA_ADD_OPTION(TIME_LIMIT_MINUTES);
    PA_ADD_OPTION(BP_LIMIT);
    PA_ADD_OPTION(SYNCS_PER_TALK);
    PA_ADD_OPTION(MOVEMENT);
    PA_ADD_OPTION(MINUTES_PER_SYNC);
    PA_ADD_OPTION(AUTO_HEAL_PERCENT);
    PA_ADD_OPTION(SAVE_RESET_MINUTES);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);

    SynchroMachineFarmer::on_config_value_changed(this);
    GOAL.add_listener(*this);
}
void SynchroMachineFarmer::on_config_value_changed(void* object){
    const bool BP = GOAL == Goal::BP;
    const ConfigOptionState for_BP          = BP ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN;
    const ConfigOptionState for_materials   = BP ? ConfigOptionState::HIDDEN : ConfigOptionState::ENABLED;

    INSTRUCTIONS_BP.set_visibility(for_BP);
    BP_LIMIT.set_visibility(for_BP);
    SYNCS_PER_TALK.set_visibility(for_BP);

    INSTRUCTIONS_MATERIALS.set_visibility(for_materials);
    MOVEMENT.set_visibility(for_materials);
    MINUTES_PER_SYNC.set_visibility(for_materials);
    AUTO_HEAL_PERCENT.set_visibility(for_materials);
}



namespace{

//  Hold L and press R: this starts the Synchro Machine, and asks to quit it.
//  L goes first. R by itself would send the Pokemon out to battle, and for a
//  while after that the Synchro Machine refuses to start.
void press_synchro_buttons(ProControllerContext& context){
    pbf_controller_state(context, BUTTON_L, DPAD_NONE, {0, 0}, {0, 0}, 160ms);
    pbf_controller_state(context, BUTTON_L | BUTTON_R, DPAD_NONE, {0, 0}, {0, 0}, 200ms);
    pbf_controller_state(context, BUTTON_L, DPAD_NONE, {0, 0}, {0, 0}, 80ms);
    pbf_wait(context, 200ms);
}

}


bool SynchroMachineFarmer::is_done(const SynchroMachineFarmer_Descriptor::Stats& stats) const{
    const uint32_t minutes = TIME_LIMIT_MINUTES;
    if (minutes != 0 && current_time() - m_start >= std::chrono::minutes(minutes)){
        return true;
    }
    const uint32_t limit = BP_LIMIT;
    return GOAL == Goal::BP && limit != 0 && stats.m_BP >= limit;
}


void SynchroMachineFarmer::go_to_overworld(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    //  Answer yes to the question whether to quit. Yes is already selected.
    //  Returns true if the trainer is back.
    auto quit = [&]{
        env.log("Quitting the synchronization...");
        pbf_press_button(context, BUTTON_A, 160ms, 340ms);
        context.wait_for_all_requests();
        //  The guide does not disappear right away. Wait for something else,
        //  because L and R would start the next synchronization now.
        OverworldWatcher overworld(env.console, COLOR_CYAN);
        PromptDialogWatcher still_there(COLOR_YELLOW, std::chrono::milliseconds(1500));
        return wait_until(
            env.console, context,
            std::chrono::seconds(15),
            {overworld, still_there}
        ) == 0;
    };

    const WallClock deadline = current_time() + std::chrono::seconds(90);
    size_t nothing_seen = 0;
    while (current_time() < deadline){
        OverworldWatcher overworld(env.console, COLOR_CYAN);
        PromptDialogWatcher prompt(COLOR_YELLOW);
        AdvanceDialogWatcher dialog(COLOR_RED);
        NormalBattleMenuWatcher battle(COLOR_PURPLE);
        SynchroGuideWatcher guide(COLOR_GREEN);
        context.wait_for_all_requests();
        int ret = wait_until(
            env.console, context,
            std::chrono::seconds(8),
            {overworld, prompt, dialog, battle, guide}
        );

        VideoSnapshot screen = env.console.video().snapshot();
        switch (ret){
        case 0:
            return;
        case 1:
            //  The guide stays visible under the question whether to quit, and
            //  it is not there under any other question.
            if (screen && SynchroGuideDetector().detect(screen)){
                if (quit()){
                    return;
                }
                continue;
            }
            env.log("Detected a question. Answering no.");
            pbf_press_button(context, BUTTON_B, 160ms, 840ms);
            continue;
        case 2:
            env.log("Detected a dialog.");
            pbf_press_button(context, BUTTON_B, 160ms, 340ms);
            continue;
        case 3:
            env.log("Detected a battle. Running away.", COLOR_ORANGE);
            //  This returns when the trainer is back.
            run_from_battle(env.console, context);
            return;
        case 4:
            if (screen && OverworldDetector().detect(screen)){
                return;
            }
            if (!screen || !PromptDialogDetector(COLOR_YELLOW).detect(screen)){
                press_synchro_buttons(context);
                context.wait_for_all_requests();
                OverworldWatcher back(env.console, COLOR_CYAN);
                PromptDialogWatcher question(COLOR_YELLOW);
                ret = wait_until(
                    env.console, context,
                    std::chrono::seconds(3),
                    {back, question}
                );
                if (ret == 0){
                    return;
                }
                if (ret < 0){
                    continue;
                }
            }
            if (quit()){
                return;
            }
            continue;
        default:
            nothing_seen++;
            env.log("Unknown screen.", COLOR_ORANGE);
            //  B closes most screens. The guide of the Synchro Machine can be
            //  hidden: Minus shows it again.
            pbf_press_button(context, nothing_seen % 2 != 0 ? BUTTON_MINUS : BUTTON_B, 160ms, 840ms);
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "Unable to get back to the overworld after 90 seconds.",
        env.console
    );
}


void SynchroMachineFarmer::start_synchro(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    SynchroMachineFarmer_Descriptor::Stats& stats = env.current_stats<SynchroMachineFarmer_Descriptor::Stats>();

    bool pressed_minus = false;
    for (size_t attempt = 0; attempt < 8; attempt++){
        env.log("Starting the Synchro Machine...");
        press_synchro_buttons(context);

        while (true){
            SynchroGuideWatcher guide(COLOR_GREEN);
            NormalBattleMenuWatcher battle(COLOR_PURPLE);
            AdvanceDialogWatcher dialog(COLOR_RED);
            context.wait_for_all_requests();
            int ret = wait_until(
                env.console, context,
                std::chrono::seconds(5),
                {guide, battle, dialog}
            );
            if (ret == 0){
                env.log("The Synchro Machine is on.");
                m_synced_before = true;
                stats.m_syncs++;
                env.update_stats();
                return;
            }
            if (ret > 0){
                //  A wild Pokemon came too close, or somebody is talking.
                break;
            }

            //  Nothing. If the trainer is no longer there either, then the
            //  Synchro Machine is on and the player had hidden the guide.
            VideoSnapshot screen = env.console.video().snapshot();
            if (pressed_minus || !screen || OverworldDetector().detect(screen)){
                break;
            }
            env.log("Neither the overworld nor the guide of the Synchro Machine is visible. Pressing Minus to show the guide.", COLOR_ORANGE);
            pbf_press_button(context, BUTTON_MINUS, 160ms, 340ms);
            pressed_minus = true;
        }

        //  It refuses to start for a while after your Pokemon was out by itself.
        env.log("The Synchro Machine did not start.", COLOR_ORANGE);
        go_to_overworld(env, context);
        pbf_wait(context, 1000ms * attempt);
    }

    if (!m_synced_before){
        throw UserSetupError(
            env.logger(),
            "The Synchro Machine does not start. Stand in the Terarium, not riding, after Synclaire gave you the Synchro Machine. "
            "The first " + STRING_POKEMON + " of your party must not have fainted and must have room to stand next to you."
        );
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "The Synchro Machine did not start after 8 attempts.",
        env.console
    );
}


bool SynchroMachineFarmer::collect_BP(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    SynchroMachineFarmer_Descriptor::Stats& stats = env.current_stats<SynchroMachineFarmer_Descriptor::Stats>();

    env.log("Talking to Synclaire...");
    SynchroRewardWatcher reward(COLOR_GREEN);

    bool talked = false;
    bool rewarded = false;
    size_t presses = 0;
    const WallClock deadline = current_time() + std::chrono::minutes(2);
    while (current_time() < deadline){
        OverworldWatcher overworld(env.console, COLOR_CYAN);
        AdvanceDialogWatcher dialog_white(COLOR_RED, DialogType::DIALOG_WHITE);
        AdvanceDialogWatcher dialog_black(COLOR_BLUE, DialogType::DIALOG_BLACK);
        PromptDialogWatcher prompt(COLOR_YELLOW);
        //  In case the small arrow at the end of a dialog is not recognized.
        DialogBoxWatcher box_white(COLOR_RED, true, std::chrono::milliseconds(2500), DialogType::DIALOG_WHITE);
        DialogBoxWatcher box_black(COLOR_BLUE, true, std::chrono::milliseconds(2500), DialogType::DIALOG_BLACK);
        context.wait_for_all_requests();
        int ret = wait_until(
            env.console, context,
            std::chrono::seconds(15),
            {overworld, dialog_white, dialog_black, prompt, box_white, box_black, reward}
        );
        switch (ret){
        case 0:
            if (talked){
                return rewarded;
            }
            if (presses >= 5){
                if (stats.m_talks == 0){
                    throw UserSetupError(
                        env.logger(),
                        "Synclaire does not answer. Stand right in front of her and face her."
                    );
                }
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "Synclaire does not answer.",
                    env.console
                );
            }
            if (presses >= 2){
                //  A small step toward her.
                pbf_move_left_joystick(context, {0, +1}, 160ms, 640ms);
            }
            pbf_press_button(context, BUTTON_A, 160ms, 340ms);
            presses++;
            continue;
        case 1:
        case 3:
        case 4:
            talked = true;
            pbf_press_button(context, BUTTON_B, 160ms, 340ms);
            continue;
        case 2:
        case 5:
            //  "You received 40 BP from Synclaire!"
            talked = true;
            if (!rewarded){
                rewarded = true;

                //  The counter already has the new number. Subtract the one of
                //  just before, or else the one of the previous talk.
                VideoSnapshot screen = env.console.video().snapshot();
                int after = screen ? read_BP_from_image(env.logger(), screen) : -1;
                int before = -1;
                if (VideoSnapshot frame = reward.last_frame()){
                    before = read_BP_from_image(env.logger(), frame);
                }
                auto plausible = [](int BP){ return 1 <= BP && BP <= 200; };
                int gained = after - before;
                if (m_lost_progress && before >= 0 && plausible(gained)){
                    //  The game went on from an older save. Take off what was lost.
                    if (m_last_BP > before){
                        stats.m_BP -= std::min<uint64_t>(stats.m_BP, (uint64_t)(m_last_BP - before));
                    }
                    m_lost_progress = false;
                }
                if (after < 0 || before < 0 || !plausible(gained)){
                    gained = after - m_last_BP;
                    if (after < 0 || m_last_BP < 0 || !plausible(gained)){
                        gained = 0;
                    }
                }
                m_last_BP = after;

                stats.m_talks++;
                stats.m_BP += (uint64_t)gained;
                env.update_stats();
                if (gained > 0){
                    env.log("Synclaire gave " + std::to_string(gained) + " BP. You have " + std::to_string(after) + " BP now.", COLOR_BLUE);
                }else{
                    env.log("Synclaire gave BP, but the number was not readable.", COLOR_ORANGE);
                }
            }
            pbf_press_button(context, BUTTON_B, 160ms, 340ms);
            continue;
        default:
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "Talking to Synclaire: no known screen after 15 seconds.",
                env.console
            );
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "The talk with Synclaire did not end after 2 minutes.",
        env.console
    );
}


void SynchroMachineFarmer::run_BP_round(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    const uint16_t syncs = SYNCS_PER_TALK;
    for (uint16_t c = 0; c < syncs; c++){
        env.console.overlay().add_log("Synchronization " + std::to_string(c + 1) + "/" + std::to_string(syncs));
        start_synchro(env, context);
        //  The guide is there 1.5 seconds before the buttons work.
        pbf_wait(context, 1500ms);
        go_to_overworld(env, context);
    }

    if (collect_BP(env, context)){
        m_talks_without_BP = 0;
        return;
    }
    m_talks_without_BP++;
    env.log("Synclaire gave no BP.", COLOR_ORANGE);
    if (m_talks_without_BP >= 3){
        //  She did before, so first see whether restarting the game helps.
        const SynchroMachineFarmer_Descriptor::Stats& stats = env.current_stats<SynchroMachineFarmer_Descriptor::Stats>();
        if (m_talks_without_BP == 3 && stats.m_talks != 0){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "Synclaire gave no BP three times in a row.",
                env.console
            );
        }
        throw UserSetupError(
            env.logger(),
            "Synclaire gave no BP three times in a row. Check that you are talking to Synclaire, and set Synchronizations per Talk to 10 or more."
        );
    }
}


void SynchroMachineFarmer::run_materials_round(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    SynchroMachineFarmer_Descriptor::Stats& stats = env.current_stats<SynchroMachineFarmer_Descriptor::Stats>();

    start_synchro(env, context);

    const WallClock start = current_time();
    const WallDuration duration = std::chrono::minutes((uint16_t)MINUTES_PER_SYNC);
    LetsGoHpWatcher hp(COLOR_CYAN);
    LetsGoKillWatcher kills(
        env.logger(), COLOR_RED, false, {0.71, 0.15, 0.04, 0.08},
        [&]{
            //  Only count here. Showing the stats waits for a lock that Stop
            //  holds while it waits for the thread that this runs on.
            stats.m_knockouts++;
        }
    );

    //  Its HP before the first fight. The bar appears a little after the guide.
    context.wait_for_all_requests();
    wait_until(env.console, context, std::chrono::milliseconds(3000), {hp});
    const double start_hp = hp.last_known_value();

    bool heal = false;
    bool came_back = false;
    bool too_soon = false;
    size_t legs_without_guide = 0;
    bool turn_around = false;
    uint64_t shown_knockouts = stats.m_knockouts;
    while (true){
        if (is_done(stats) || current_time() - start >= duration){
            break;
        }

        const Movement movement = MOVEMENT;
        const JoystickPosition walk = {0, movement == Movement::BACK_AND_FORTH && turn_around ? -1. : +1.};
        const JoystickPosition turn = {
            movement == Movement::SMALL_CIRCLES ? +0.6 :
            movement == Movement::LARGE_CIRCLES ? +0.2 : 0.,
            0
        };
        turn_around = !turn_around;

        OverworldWatcher overworld(env.console, COLOR_CYAN);
        AdvanceDialogWatcher dialog(COLOR_YELLOW);
        NormalBattleMenuWatcher battle(COLOR_PURPLE);
        context.wait_for_all_requests();
        int ret = run_until<ProControllerContext>(
            env.console, context,
            [&](ProControllerContext& context){
                //  Pressing the left stick makes your Pokemon run. A wild
                //  Pokemon that comes near is attacked by itself.
                pbf_controller_state(context, BUTTON_LCLICK, DPAD_NONE, walk, turn, 160ms);
                pbf_controller_state(context, BUTTON_NONE, DPAD_NONE, walk, turn, 5840ms);
            },
            {overworld, dialog, battle, hp, kills}
        );

        if (shown_knockouts != stats.m_knockouts){
            shown_knockouts = stats.m_knockouts;
            env.update_stats();
        }

        VideoSnapshot screen = env.console.video().snapshot();
        const bool synced = screen && SynchroGuideDetector().detect(screen) && !OverworldDetector().detect(screen);
        if (ret >= 0 && !synced){
            //  With too little HP, or in water, your Pokemon comes back by itself.
            came_back = true;
            too_soon = current_time() - start < std::chrono::seconds(30);
            break;
        }
        legs_without_guide = synced ? 0 : legs_without_guide + 1;
        if (legs_without_guide >= 5){
            env.log("The guide of the Synchro Machine is gone.", COLOR_ORANGE);
            came_back = true;
            break;
        }

        const double current_hp = hp.last_known_value();
        if (synced && current_hp >= 0 && current_hp * 100 < AUTO_HEAL_PERCENT){
            env.log("HP: " + std::to_string((int)(current_hp * 100)) + "%. Going back to heal.");
            heal = true;
            too_soon = start_hp >= 0 && start_hp * 100 < AUTO_HEAL_PERCENT;
            break;
        }
    }

    if (came_back){
        env.log("Your " + STRING_POKEMON + " came back by itself.", COLOR_ORANGE);
        heal = true;
    }
    go_to_overworld(env, context);

    //  Its HP was already low when it started, so healing does not help. Or
    //  there is water right here.
    if (too_soon){
        m_short_syncs++;
        if (m_short_syncs >= 3){
            throw UserSetupError(
                env.logger(),
                "Your " + STRING_POKEMON + " had to come back right away three times in a row. "
                "Check that you still have medicine, and stand further away from water."
            );
        }
    }else{
        m_short_syncs = 0;
    }

    if (heal && AUTO_HEAL_PERCENT != 0){
        auto_heal_from_menu_or_overworld(env.program_info(), env.console, context, 0, true);
        stats.m_heals++;
        env.update_stats();
    }
}


void SynchroMachineFarmer::save_and_reset(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    SynchroMachineFarmer_Descriptor::Stats& stats = env.current_stats<SynchroMachineFarmer_Descriptor::Stats>();
    save_game_from_overworld(env.program_info(), env.console, context);
    reset_game(env.program_info(), env.console, context);
    m_last_reset = current_time();
    stats.m_resets++;
    env.update_stats();
}


void SynchroMachineFarmer::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    StartProgramChecks::check_performance_class_wired_or_wireless(context);
    assert_16_9_720p_min(env.logger(), env.console);

    SynchroMachineFarmer_Descriptor::Stats& stats = env.current_stats<SynchroMachineFarmer_Descriptor::Stats>();

    m_start = current_time();
    m_last_reset = m_start;
    m_synced_before = false;
    m_last_BP = -1;
    m_lost_progress = false;
    m_talks_without_BP = 0;
    m_short_syncs = 0;

    //  Connect the controller.
    require_player(env.console, context, BUTTON_L);

    size_t failures = 0;    //  In a row.
    while (!is_done(stats)){
        env.update_stats();
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        try{
            go_to_overworld(env, context);

            const uint16_t reset_minutes = SAVE_RESET_MINUTES;
            if (reset_minutes != 0 && current_time() - m_last_reset >= std::chrono::minutes(reset_minutes)){
                save_and_reset(env, context);
            }

            if (GOAL == Goal::BP){
                run_BP_round(env, context);
            }else{
                run_materials_round(env, context);
            }
            failures = 0;
        }catch (OperationFailedException& e){
            stats.m_errors++;
            env.update_stats();
            failures++;
            //  Without one synchronization that worked, leave the game as it is.
            if (failures >= 3 || !m_synced_before){
                throw;
            }
            e.send_recoverable_error_notif_and_telemetry_report(env, NOTIFICATION_ERROR_RECOVERABLE);

            //  Restarting the game also helps when the Synchro Machine itself
            //  stopped working. Save first, if that is still possible.
            env.log("Restarting the game...", COLOR_ORANGE);
            context.wait_for_all_requests();
            try{
                go_to_overworld(env, context);
                save_game_from_overworld(env.program_info(), env.console, context);
            }catch (OperationFailedException&){
                env.log("Unable to save the game. Continuing from the last save.", COLOR_RED);
                m_lost_progress = true;
            }
            reset_game(env.program_info(), env.console, context);
            m_last_reset = current_time();
        }
    }

    env.update_stats();
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



}
}
}
