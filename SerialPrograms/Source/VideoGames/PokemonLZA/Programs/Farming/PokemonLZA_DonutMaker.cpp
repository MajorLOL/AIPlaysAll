/*  Donut Maker
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <format>
#include <optional>
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_IvJudgeReader.h"
#include "VideoGames/PokemonLZA/Inference/Donuts/PokemonLZA_FlavorPowerDetector.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_GameEntry.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_BasicNavigation.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_FastTravelNavigation.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_DonutBerrySession.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_DonutMaking.h"
#include "PokemonLZA_DonutMaker.h"
#include "PokemonLZA_FlavorPowerMatching.h"


namespace PokemonAutomation {
namespace NintendoSwitch {
namespace PokemonLZA {

using namespace Pokemon;


DonutMaker_Descriptor::DonutMaker_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLZA:DonutMaker", STRING_POKEMON + " LZA",
        "Donut Maker",
        "Programs/PokemonLZA/DonutMaker.html",
        "Make donuts and reset until desired flavor powers are found.",
        PanelQualityStanding::OFFICIAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

class DonutMaker_Descriptor::Stats : public StatsTracker{
public:
    Stats()
        : matched(m_stats["Donuts Matched"])
        , kept(m_stats["Donuts Kept"])
        , unwanted(m_stats["Unwanted Powers"])
        , resets(m_stats["Resets"])
        , errors(m_stats["Errors"])
    {
        // TODO: Add more stats here
        m_display_order.emplace_back("Donuts Matched");
        m_display_order.emplace_back("Donuts Kept");
        m_display_order.emplace_back("Unwanted Powers", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Resets");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& matched;
    std::atomic<uint64_t>& kept;
    std::atomic<uint64_t>& unwanted;
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& errors;
};

std::unique_ptr<StatsTracker> DonutMaker_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


DonutMaker::DonutMaker()
    : LANGUAGE(
        "<b>Game Language:</b>",
        PokemonSwSh::IV_READER().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , BERRIES("<b>Berries:</b><br>The berries used to make the donut. Minimum 3 berries, maximum 8 berries.")
    , MAX_KEEPERS(
        "<b>Maximum Number of Donuts to Keep:</b><br>"
        "The program will stop when this many donuts are kept or all limits in the table are reached, whichever happens first."
        "<br>Make sure you have enough berries to make this many donuts. The program will fail when not given enough berries.",
        LockMode::LOCK_WHILE_RUNNING,
        5, 1, 999
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_DONUT_FOUND(
        "Donut Found",
        true, true, ImageAttachmentMode::JPG,
        {"Notifs"}
    )
    , NOTIFICATION_STATUS("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_DONUT_FOUND,
        &NOTIFICATION_STATUS,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(BERRIES);
    PA_ADD_OPTION(MAX_KEEPERS);
    PA_ADD_OPTION(FLAVOR_POWERS);
    PA_ADD_OPTION(UNWANTED_POWERS);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}

// Read flavor power and check if they match user requirement.
// Keep or discard the donut depending on the user defined limit.
// Return true if the user requirement is fulfilled.
bool DonutMaker::match_powers(
    SingleSwitchProgramEnvironment& env,
    ProControllerContext& context,
    std::vector<uint16_t>& kept_counts
){
    DonutMaker_Descriptor::Stats& stats = env.current_stats<DonutMaker_Descriptor::Stats>();

    env.log_info("Reading in table of desired powers.");

    std::vector<std::vector<std::string>> powers_table;
    std::vector<std::unique_ptr<FlavorPowerTableRow>> wanted_powers_table = FLAVOR_POWERS.copy_snapshot();
    for (const std::unique_ptr<FlavorPowerTableRow>& row : wanted_powers_table){
        FlavorPowerTableEntry table_line = row->snapshot();
        powers_table.push_back(table_line.get_entry_flavor_power_strings());
        env.log_debug(table_line.to_str());
    }
    //TODO: Validate powers? The "All Types" type only applies to catching and sparkling powers. Move and resist do not have "All Types"
    //Are people even going to target move and resist power? Big Haul/Item Berry/Alpha/Sparkling seems more likely.

    env.log_info("Checking donut powers against table.");
    VideoSnapshot screen = env.console.video().snapshot();
    std::vector<std::string> donut_results;
    bool all_read = true;
    for (int i = 0; i < 3; i++){
        FlavorPowerDetector read_power(env.logger(), COLOR_GREEN, LANGUAGE, i);
        const std::string power = read_power.detect_power(screen);
        if (power.empty()){
            const bool is_empty = FlavorPowerIconDetector(env.logger(), i).detect(screen) < 0;
            all_read &= is_empty;
            env.log_to_ui(std::format("{}: {}", i+1, is_empty ? "Empty" : "Not read"));
            continue;
        }
        env.log_to_ui(std::format("{}: {}", i+1, power));
        donut_results.push_back(power);
    }

    const std::vector<std::string> unwanted_powers = UNWANTED_POWERS.snapshot();
    if (!unwanted_powers.empty() && !all_read){
        env.log_warning("Discarding donut: one of its powers was not read, and it can be an unwanted one.");
        return false;
    }
    if (const std::string unwanted = find_unwanted_power(donut_results, unwanted_powers); !unwanted.empty()){
        env.log_info("Discarding donut: it has the unwanted power " + unwanted + ".");
        stats.unwanted++;
        env.update_stats();
        return false;
    }

    bool match_found = false;
    bool should_keep = false;
    // Each power table row:
    for (size_t i = 0; i < powers_table.size(); i++){
        if (donut_has_powers(donut_results, powers_table[i])){
            match_found = true;
            if (kept_counts[i] < FLAVOR_POWERS.snapshot()[i].limit){
                kept_counts[i]++;
                env.log_info(
                    "Keeping donut: " + std::to_string(kept_counts[i]) + " / " +
                    std::to_string(FLAVOR_POWERS.snapshot()[i].limit) +
                    " for table entry " + std::to_string(i+1)
                );
                should_keep = true;
            }
        }
    }
    if (match_found){
        env.log_info("Match found!");
        stats.matched++;
        env.update_stats();
        if (should_keep){
            stats.kept++;
            env.update_stats();
            send_program_status_notification(env, NOTIFICATION_DONUT_FOUND, "Match found! Keeping donut.", screen, true);
            return true;
        }else{
            env.log_info("Matched donut exceeds all keep limits.");
        }
    }
    env.log_info("Discarding donut.");
    return false;
}

//  Counts a step at Ansha that did not work, and stops this try with it.
static void throw_if_failed(SingleSwitchProgramEnvironment& env, const std::optional<DonutProblem>& problem){
    if (!problem){
        return;
    }
    DonutMaker_Descriptor::Stats& stats = env.current_stats<DonutMaker_Descriptor::Stats>();
    stats.errors++;
    env.update_stats();
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "donut_maker(): " + problem->message,
        env.console
    );
}

void DonutMaker::add_berries_and_make_donut(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    //DonutMaker_Descriptor::Stats& stats = env.current_stats<DonutMaker_Descriptor::Stats>();

    env.log_info("Checking berry count.");
    std::vector<std::unique_ptr<DonutBerriesTableRow>> berries_table = BERRIES.copy_snapshot();
    env.log_info("Number of berries validated.", COLOR_BLACK);

    //Berries map for selection
    std::map<std::string, uint8_t> processed_berries;
    for (const std::unique_ptr<DonutBerriesTableRow>& row : berries_table){
        const std::string& table_item = row->berry.slug();
        processed_berries[table_item]++;
    }

    add_donut_berries(env.console, context, LANGUAGE, std::move(processed_berries));
    throw_if_failed(env, wait_for_new_donut(env.console, context));
    env.log_to_ui("Read Flavor Powers");
}

// Exit the game and load the backup save
void load_backup_save(
    SingleSwitchProgramEnvironment& env,
    EventNotificationOption& recoverable_error,
    ProControllerContext& context
){
    DonutMaker_Descriptor::Stats& stats = env.current_stats<DonutMaker_Descriptor::Stats>();

    env.log_info("Loading backup save.");

    //  AIPlaysAll: not for ever. Without a backup save, or when its question is
    //  not recognized, every next attempt would fail too.
    for (int attempt = 0; attempt < 5; attempt++){
        go_home(env.console, context);
        if (reset_game_from_home(env, env.console, context, true)){
            return;
        }
        stats.errors++;
        env.update_stats();
        send_program_recoverable_error_notification(
            env,
            recoverable_error,
            "Unable to load the backup save. Trying again.",
            env.console.video().snapshot_latest_blocking()
        );
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "donut_maker(): Unable to load the backup save after 5 tries. Make sure that the game has one: press Up + B + X on the title screen.",
        env.console
    );
}

void exit_menu_to_overworld(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    throw_if_failed(env, leave_to_overworld(env.console, context));
}

void reset_map_filter_state(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    env.log_info("Resetting fast travel map filters.");

    open_map(env.console, context, true, false);
    open_fast_travel_menu(env.console, context);
    set_fast_travel_menu_filter(env.console, context, FAST_TRAVEL_FILTER::ALL_TRAVEL_SPOTS);

    // Close out of map
    exit_menu_to_overworld(env, context);
    context.wait_for_all_requests();

    // The filters should now be set to "Facilities" and hovering over Centrico Plaza
    env.log_info("Fast travel map filters reset.");
}

// Create a new backup save after making a donut to keep
void DonutMaker::save_donut(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    // DonutMaker_Descriptor::Stats& stats = env.current_stats<DonutMaker_Descriptor::Stats>();

    env.log_info("Creating new backup save to keep the last made donut.");

    // Stop talking to Ansha
    exit_menu_to_overworld(env, context);
    context.wait_for_all_requests();
}

// Check if all user defined limits are reached or the global max keepers limit is reached
bool DonutMaker::should_stop(
    SingleSwitchProgramEnvironment& env,
    ProControllerContext& context,
    const std::vector<uint16_t>& kept_counts,
    uint16_t total_kept
){
    bool limit_reached = true;
    for (size_t i = 0; i < kept_counts.size(); i++){
        if (kept_counts[i] < FLAVOR_POWERS.snapshot()[i].limit){
            limit_reached = false;
        }
    }
    if (total_kept >= MAX_KEEPERS){
        return true;
    }
    return limit_reached;
}

// Return true if a donut match is found
bool DonutMaker::donut_iteration(
    SingleSwitchProgramEnvironment& env,
    ProControllerContext& context,
    std::vector<uint16_t>& kept_counts,
    size_t& consecutive_ingredient_fails
){
    DonutMaker_Descriptor::Stats& stats = env.current_stats<DonutMaker_Descriptor::Stats>();

    try{
        throw_if_failed(env, walk_to_ansha(env.console, context, LANGUAGE));

        const ImageFloatBox button_A_box{0.3, 0.2, 0.4, 0.7};
        ButtonWatcher buttonA(COLOR_RED, ButtonType::ButtonA, button_A_box, &env.console.overlay());
        int ret = wait_until(env.console, context, std::chrono::seconds(3), {buttonA});
        if (ret != 0){
            env.log_warning("donut_maker(): Unable to find button A facing Ansha.");
        }

        throw_if_failed(env, open_berry_menu(env.console, context));
        // Add berries from menu and make a donut. Stop at flavor power screen.
        add_berries_and_make_donut(env, context);
        consecutive_ingredient_fails = 0;

        // Read flavor power and check if they match user requirement and should be kept:
        if (match_powers(env, context, kept_counts)){
            return true;
        }
    }catch (BerryNotFoundException& e){
        stats.errors++;
        env.update_stats();
        consecutive_ingredient_fails++;
        if (consecutive_ingredient_fails >= 3){
            throw;
        }
        send_program_recoverable_error_notification(
            env,
            NOTIFICATION_ERROR_RECOVERABLE,
            e.message(),
            env.console.video().snapshot_latest_blocking()
        );

    }catch (OperationFailedException& e){
        stats.errors++;
        env.update_stats();
        send_program_recoverable_error_notification(
            env,
            NOTIFICATION_ERROR_RECOVERABLE,
            e.message(),
            env.console.video().snapshot_latest_blocking()
        );
    }


    load_backup_save(env, NOTIFICATION_ERROR_RECOVERABLE, context);
    return false;
}


void DonutMaker::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    DonutMaker_Descriptor::Stats& stats = env.current_stats<DonutMaker_Descriptor::Stats>();

    assert_16_9_1080p_min(env.logger(), env.console);

    if (LANGUAGE == Language::None){
        throw UserSetupError(env.console, "Must set game language option to read berries and flavor powers.");
    }

    {
        const std::vector<std::unique_ptr<DonutBerriesTableRow>> berries_table = BERRIES.copy_snapshot();
        const size_t num_berries = berries_table.size();
        if (num_berries < 3 || num_berries > 8){
            throw UserSetupError(env.console, "Must have at least 3 berries and no more than 8 berries.");
        }
    }

    //  Connect the controller.
    require_player(env.console, context, BUTTON_B);

    reset_map_filter_state(env, context);

    std::vector<uint16_t> kept_counts(FLAVOR_POWERS.snapshot().size(), 0);
    size_t consecutive_ingredient_fails = 0;
    uint16_t total_kept = 0;
    while (true){
        const bool should_keep = donut_iteration(env, context, kept_counts, consecutive_ingredient_fails);
        stats.resets++;
        env.update_stats();
        send_program_status_notification(env, NOTIFICATION_STATUS);

        if (should_keep){
            total_kept++;
            if (should_stop(env, context, kept_counts, total_kept)){
                break;
            }
            save_donut(env, context);
        }
    }

    GO_HOME_WHEN_DONE.run_end_of_program(context);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}


}  // namespace PokemonLZA
}  // namespace NintendoSwitch
}  // namespace PokemonAutomation
