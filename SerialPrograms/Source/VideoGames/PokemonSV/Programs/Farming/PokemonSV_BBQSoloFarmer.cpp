/*  BBQ Solo Farmer
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonTools/StartupChecks/StartProgramChecks.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "NintendoSwitch/Programs/DateSpam/NintendoSwitch_HomeToDateTime.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_GameEntry.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_SaveGame.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.h"
//#include "VideoGames/PokemonSV/PokemonSV_Settings.h"
#include "VideoGames/PokemonSV/Programs/Farming/PokemonSV_BlueberryQuests.h"
#include "PokemonSV_BBQSoloFarmer.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;
 
BBQSoloFarmer_Descriptor::BBQSoloFarmer_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSV:BBQSoloFarmer",
        STRING_POKEMON + " SV", "BBQ Farmer",
        "Programs/PokemonSV/BBQSoloFarmer.html",
        "Farm Blueberry Quests in the Terarium for BP.",
        PanelQualityStanding::OFFICIAL_BETA,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS,
        {
            "PaddleOCRDetection",
        }
    )
{}
struct BBQSoloFarmer_Descriptor::Stats : public StatsTracker{
    Stats()
        : questsCompleted(m_stats["Quests Completed"])
        , questsSkipped(m_stats["Quests Skipped"])
        , questsRerolled(m_stats["Quests Rerolled"])
        , saves(m_stats["Saves"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Quests Completed");
        m_display_order.emplace_back("Quests Skipped", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Quests Rerolled", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Saves");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& questsCompleted;
    std::atomic<uint64_t>& questsSkipped;
    std::atomic<uint64_t>& questsRerolled;
    std::atomic<uint64_t>& saves;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> BBQSoloFarmer_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
BBQSoloFarmer::BBQSoloFarmer()
    : FAILED_QUESTS(
        "<b>Quests that Fail:</b><br>What to do with a quest that still fails after the number of retries above. "
        "Rerolling costs 10 BP, or 50 BP for a bonus quest. If there is not enough BP, the quest is skipped.",
        {
            {FailedQuestAction::TRY_AGAIN,  "try-again",    "Try again when the list is read again"},
            {FailedQuestAction::SKIP,       "skip",         "Skip it for the next 10 quests"},
            {FailedQuestAction::REROLL,     "reroll",       "Reroll it (costs BP)"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        FailedQuestAction::TRY_AGAIN
    )
    , QUEST_ORDER(
        "<b>Quest Order (experimental):</b><br>With the most BP per minute, the program does bonus quests first and then "
        "the best quest of the list, again and again. The minutes per quest are estimates from the program's own routes. "
        "Nobody measured them yet.",
        {
            {BlueberryQuestOrder::LISTED,           "listed",           "As they are listed"},
            {BlueberryQuestOrder::BP_PER_MINUTE,    "bp-per-minute",    "Most BP per minute first"},
        },
        LockMode::UNLOCK_WHILE_RUNNING,
        BlueberryQuestOrder::LISTED
    )
    , RESTART_ON_ERROR(
        "<b>Go on after an Error (experimental):</b><br>Save at the start. After an error, restart the game from the last save "
        "and skip the quest that failed. The program still stops after 3 errors in a row. "
        "You lose what happened since the last save, so save more often with the option above.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , GO_HOME_WHEN_DONE(true)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        & NOTIFICATION_PROGRAM_FINISH,
        & NOTIFICATION_ERROR_RECOVERABLE,
        & NOTIFICATION_ERROR_FATAL,
        })
{
    PA_ADD_OPTION(BBQ_OPTIONS);
    PA_ADD_OPTION(FAILED_QUESTS);
    PA_ADD_OPTION(QUEST_ORDER);
    PA_ADD_OPTION(RESTART_ON_ERROR);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void BBQSoloFarmer::save(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    BBQSoloFarmer_Descriptor::Stats& stats = env.current_stats<BBQSoloFarmer_Descriptor::Stats>();
    save_game_from_overworld(env.program_info(), env.console, context);
    stats.saves++;
    env.update_stats();
    m_saved_progress = m_progress;
}
void BBQSoloFarmer::on_quest_failed(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    BBQuests quest, BlueberryQuestOrder order
){
    BBQSoloFarmer_Descriptor::Stats& stats = env.current_stats<BBQSoloFarmer_Descriptor::Stats>();

    const FailedQuestAction choice = FAILED_QUESTS;
    int BP = -1;
    if (choice == FailedQuestAction::REROLL){
        BP = read_BP(env.program_info(), env.console, context);
    }
    const FailedQuestAction action = failed_quest_action(choice, order, quest, BP);
    if (choice == FailedQuestAction::REROLL && action != choice){
        env.log("Not enough BP to reroll, or unable to read it: " + std::to_string(BP), COLOR_RED);
    }

    switch (action){
    case FailedQuestAction::TRY_AGAIN:
        return;
    case FailedQuestAction::SKIP:
        env.log("Skipping this quest for a while.", COLOR_ORANGE);
        m_skipped_quests.skip(quest, m_total_completed);
        stats.questsSkipped++;
        env.update_stats();
        return;
    case FailedQuestAction::REROLL:{
        //  Look where the quest is now. The list has moved if another quest was
        //  completed on the way.
        std::vector<BBQuests> quest_list = read_quests(env.program_info(), env.console, context, BBQ_OPTIONS);
        auto iter = std::find(quest_list.begin(), quest_list.end(), quest);
        if (iter == quest_list.end()){
            env.log("The failed quest is gone from the list.");
            return;
        }
        reroll_quest(env.program_info(), env.console, context, (size_t)(iter - quest_list.begin()));
        //  If the same quest comes back, or was not replaced, it has to wait too.
        m_skipped_quests.skip(quest, m_total_completed);
        stats.questsRerolled++;
        env.update_stats();
        return;
    }
    }
}
void BBQSoloFarmer::run_quests(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    BBQSoloFarmer_Descriptor::Stats& stats = env.current_stats<BBQSoloFarmer_Descriptor::Stats>();

    std::vector<BBQuests> quest_list; //all quests
    std::vector<BBQuests> quests_to_do; //do-able quests
    BlueberryQuestOrder order = QUEST_ORDER;

    //Get and reroll quests until we can at least one
    size_t attempts = 0;
    while (quests_to_do.size() < 1){
        //  AIPlaysAll: this rerolls every time. Without BP, or with the wrong
        //  language, it would go on forever.
        if (attempts++ >= 25){
            throw UserSetupError(
                env.console,
                "Read the quests 25 times without a quest that can be done. "
                "Check the game language, the excluded quests and your BP."
            );
        }
        quest_list = read_quests(env.program_info(), env.console, context, BBQ_OPTIONS);
        quests_to_do = process_quest_list(env.program_info(), env.console, context, BBQ_OPTIONS, quest_list, m_progress.eggs_hatched);

        //Clear out the regular quest list.
        quest_list.clear();
    }
    quests_to_do = m_skipped_quests.filter(quests_to_do, m_total_completed);
    quests_to_do = order_blueberry_quests(std::move(quests_to_do), order);

    for (auto current_quest : quests_to_do){
        m_current_quest = current_quest;

        //Check if quest was already completed (ex. 500 meters completed while navigating to take a photo)
        quest_list = read_quests(env.program_info(), env.console, context, BBQ_OPTIONS);
        if (std::find(quest_list.begin(), quest_list.end(), current_quest) != quest_list.end()){
            env.log("Current quest exists on list. Doing quest.");
            bool questSuccess = process_and_do_quest(env, env.console, context, BBQ_OPTIONS, current_quest, m_progress.eggs_hatched);
            if (questSuccess){
                env.log("Quest completed successfully.");
                stats.questsCompleted++;
                env.update_stats();
                m_progress.completed_quests++;
                m_total_completed++;
            }else{
                env.log("Quest did not complete successfully.");
                on_quest_failed(env, context, current_quest, order);
            }
        }else{
            //Note: This doesn't account for case such as "sneak up" being added and then completed alongside the next quest
            env.log("Current quest does not exist on list. Quest completed at some point.");
            stats.questsCompleted++;
            env.update_stats();
            m_progress.completed_quests++;
            m_total_completed++;
        }
        quest_list.clear();
        m_quests_since_time_fix++;
    }
    m_current_quest = BBQuests::UnableToDetect;

    //Fix the time to prevent running out of years
    //  AIPlaysAll: this used to be after each list of 3 or 4 quests. With one quest
    //  at a time that is still often enough.
    if (order == BlueberryQuestOrder::LISTED || m_quests_since_time_fix >= 4){
        m_quests_since_time_fix = 0;
        pbf_wait(context, 2000ms);
        context.wait_for_all_requests();
        go_home(env.console, context);
        home_to_date_time(env.console, context, false);
        pbf_press_button(context, BUTTON_A, 160ms, 840ms);
        pbf_press_button(context, BUTTON_A, 160ms, 840ms);
        pbf_press_button(context, BUTTON_HOME, 160ms, ConsoleSettings::instance().SETTINGS_TO_HOME_DELAY0);
        resume_game_from_home(env.console, context);
    }

    //  AIPlaysAll: count from the last save. "completed % option == 0" missed most
    //  saves because several quests are completed between two checks.
    uint64_t save_interval = BBQ_OPTIONS.SAVE_NUM_QUESTS;
    if (save_interval != 0 && m_progress.completed_quests - m_saved_progress.completed_quests >= save_interval){
        env.log("Saving and resetting.");
        save(env, context);
        reset_game(env.program_info(), env.console, context);
    }
}

void BBQSoloFarmer::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    StartProgramChecks::check_performance_class_wired_or_wireless(context);
    assert_16_9_720p_min(env.logger(), env.console);

    BBQSoloFarmer_Descriptor::Stats& stats = env.current_stats<BBQSoloFarmer_Descriptor::Stats>();

    //Make sure console type is set
    if (env.console.state().console_type() == ConsoleType::Unknown){
        throw UserSetupError(env.console, "Console Type (Switch 1 or 2) must be specified.");
    }

    m_progress = Progress();
    m_saved_progress = Progress();
    m_total_completed = 0;
    m_quests_since_time_fix = 0;
    m_current_quest = BBQuests::UnableToDetect;
    m_skipped_quests = SkippedBlueberryQuests();

    //  Connect the controller.
    require_player(env.console, context, BUTTON_LCLICK);
    
    //Fly to plaza
    open_map_from_overworld(env.program_info(), env.console, context);
    fly_to_overworld_from_map(env.program_info(), env.console, context);

    if (RESTART_ON_ERROR){
        save(env, context);
    }

    //Test a specific quest
    /*
    BBQuests test_quest = BBQuests::catch_water;
    bool questTest = process_and_do_quest(env, env.console, context, BBQ_OPTIONS, test_quest, m_progress.eggs_hatched);
    if (questTest){
        env.log("Finished quest.");
    }
    */

    size_t errors_in_a_row = 0;
    uint64_t completed_at_last_error = 0;
    while (m_progress.completed_quests < BBQ_OPTIONS.NUM_QUESTS){
        if (BBQ_OPTIONS.OUT_OF_EGGS == BBQOption::OOEggs::Stop && m_progress.eggs_hatched >= BBQ_OPTIONS.NUM_EGGS){
            env.log("Stop when out of eggs selected. Stopping program.");
            break;
        }

        try{
            run_quests(env, context);
        }catch (OperationFailedException& e){
            stats.errors++;
            env.update_stats();
            if (m_total_completed != completed_at_last_error){
                errors_in_a_row = 0;
                completed_at_last_error = m_total_completed;
            }
            errors_in_a_row++;
            if (!RESTART_ON_ERROR || errors_in_a_row >= 3){
                throw;
            }
            e.send_recoverable_error_notif_and_telemetry_report(env, NOTIFICATION_ERROR_RECOVERABLE);

            env.log("Going back to the last save.", COLOR_RED);
            if (m_current_quest != BBQuests::UnableToDetect){
                m_skipped_quests.skip(m_current_quest, m_total_completed);
                m_current_quest = BBQuests::UnableToDetect;
                stats.questsSkipped++;
            }
            reset_game(env.program_info(), env.console, context);
            stats.questsCompleted -= m_progress.completed_quests - m_saved_progress.completed_quests;
            m_progress = m_saved_progress;
        }

        env.update_stats();
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
    }
    env.update_stats();

    if (BBQ_OPTIONS.FIX_TIME_WHEN_DONE){
        go_home(env.console, context);
        home_to_date_time(env.console, context, false);
        pbf_press_button(context, BUTTON_A, 160ms, 840ms);
        pbf_press_button(context, BUTTON_A, 160ms, 840ms);
        pbf_press_button(context, BUTTON_HOME, 160ms, ConsoleSettings::instance().SETTINGS_TO_HOME_DELAY0);
        resume_game_from_home(env.console, context);

        open_map_from_overworld(env.program_info(), env.console, context);
        fly_to_overworld_from_map(env.program_info(), env.console, context);
    }

    GO_HOME_WHEN_DONE.run_end_of_program(context);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}
    
}
}
}
