/*  PokemonLZA - Claim the free Vivillon for several users
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <atomic>
#include <format>
#include <memory>
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Inference/NintendoSwitch_CheckOnlineDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_FailedToConnectDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_HomeMenuDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_StartGameUserSelectDetector.h"
#include "NintendoSwitch/Inference/NintendoSwitch_UpdatePopupDetector.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_IntroScreens.h"
#include "VideoGames/PokemonLZA/PokemonLZA_Settings.h"
#include "VideoGames/PokemonLZA/Programs/PokemonLZA_GameEntry.h"
#include "PokemonLZA_ClaimVivillonProfiles.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;
using namespace Pokemon;


GiftProfileRow::GiftProfileRow(EditableTableOption& parent_table)
    : EditableTableRow(parent_table)
    , user(LockMode::LOCK_WHILE_RUNNING, 1, MOST_SWITCH_USERS, 1)
    , language(PokemonNameReader::instance().languages(), LockMode::LOCK_WHILE_RUNNING, /*required=*/true)
{
    PA_ADD_OPTION(user);
    PA_ADD_OPTION(language);
}
std::unique_ptr<EditableTableRow> GiftProfileRow::clone() const{
    std::unique_ptr<GiftProfileRow> ret = std::make_unique<GiftProfileRow>(parent());
    ret->user.set(user);
    ret->language.set(language);
    return ret;
}
GiftProfile GiftProfileRow::snapshot() const{
    return GiftProfile{.user = user, .language = language};
}

GiftProfileTable::GiftProfileTable()
    : EditableTableOption_t<GiftProfileRow>(
        "<b>Users:</b><br>The users of the Switch that get the Vivillon, one after another. "
        "User: the place on \"Who is using this software?\", counted from the left. "
        "Game Language: the language of that user's save.",
        LockMode::LOCK_WHILE_RUNNING,
        make_defaults()
    )
{}
std::vector<std::string> GiftProfileTable::make_header() const{
    return {"User", "Game Language"};
}
std::vector<std::unique_ptr<EditableTableRow>> GiftProfileTable::make_defaults(){
    std::vector<std::unique_ptr<EditableTableRow>> ret;
    for (uint8_t user = 1; user <= 2; user++){
        std::unique_ptr<GiftProfileRow> row = std::make_unique<GiftProfileRow>(*this);
        row->user.set(user);
        ret.emplace_back(std::move(row));
    }
    return ret;
}
std::vector<GiftProfile> GiftProfileTable::profiles() const{
    return snapshot<GiftProfile>();
}


ClaimVivillonProfiles_Descriptor::ClaimVivillonProfiles_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLZA:ClaimVivillonProfiles",
        std::format("{} LZA", STRING_POKEMON), "Claim the Free Vivillon for Several Users",
        "Programs/PokemonLZA/ClaimVivillonProfiles.html",
        "Get the free Vivillon (until 26 February 2027, 01:59 UTC) in the save of each user of the Switch. "
        "<b>Save your game first: the program closes it.</b> "
        "Each user needs a save after Mable's Rewards in Main Mission 3 and a linked Nintendo Account. "
        "The Vivillon has the language of the save and always the Poke Ball pattern, and each save gets it once. "
        "To bring them together, open Pok\u00e9mon HOME as each user and move the Vivillon yourself.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct ClaimVivillonProfiles_Descriptor::Stats : public StatsTracker{
    Stats()
        : users(m_stats["Users"])
        , gifts(m_stats["Gifts"])
        , before(m_stats["Received Before"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Users");
        m_display_order.emplace_back("Gifts");
        m_display_order.emplace_back("Received Before", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& users;
    std::atomic<uint64_t>& gifts;
    std::atomic<uint64_t>& before;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> ClaimVivillonProfiles_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


ClaimVivillonProfiles::ClaimVivillonProfiles()
    : GO_HOME_WHEN_DONE(true)
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(PROFILES);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


namespace{

bool cursor_is_on_plza(ConsoleHandle& console, ProControllerContext& context){
    context.wait_for_all_requests();
    const VideoSnapshot frame = console.video().snapshot();
    return frame && is_home_tile_plza(frame);
}

ProfileStart stop(std::string problem){
    return {.outcome = ProfileStart::STOP, .problem = std::move(problem)};
}

//  From the HOME menu, the cursor on the closed game, until the game's own
//  black screen. Unlike start_game_from_home(), which goes on for hours, it
//  stops at the first window that it does not know: that one may ask for an
//  account.
std::optional<std::string> open_game_as_user(
    ConsoleHandle& console, ProControllerContext& context,
    uint8_t user, bool only_user
){
    std::string problem;
    bool user_chosen = false;
    BlackScreenWatcher black_screen(COLOR_BLUE, {0.1, 0.15, 0.8, 0.7});
    context.wait_for_all_requests();
    const int started = run_until<ProControllerContext>(
        console, context,
        [&](ProControllerContext& scope){
            constexpr size_t MOST_WINDOWS = 12;
            size_t presses_at_home = 0;
            pbf_press_button(scope, BUTTON_A, 160ms, 840ms);
            for (size_t window = 0; window < MOST_WINDOWS; window++){
                HomeMenuWatcher home(console, false, COLOR_RED, 2000ms);
                StartGameUserSelectWatcher user_select(console, COLOR_GREEN);
                UpdateMenuWatcher update_menu(console, COLOR_PURPLE);
                CheckOnlineWatcher check_online(COLOR_CYAN);
                FailedToConnectWatcher failed_to_connect(COLOR_YELLOW);
                scope.wait_for_all_requests();
                const int shows = wait_until(
                    console, scope, 30s,
                    {home, user_select, update_menu, check_online, failed_to_connect}
                );
                scope.wait_for(100ms);
                switch (shows){
                case 0:
                    if (user_chosen || ++presses_at_home > 3){
                        problem = "the game does not start";
                        return;
                    }
                    pbf_press_button(scope, BUTTON_A, 160ms, 40ms);
                    break;
                case 1:
                    if (user_chosen){
                        problem = "the Switch asks for the user again";
                        return;
                    }
                    console.log(std::format("The Switch asks who plays: user {}.", user));
                    move_to_user(scope, user);
                    pbf_press_button(scope, BUTTON_A, 160ms, 40ms);
                    user_chosen = true;
                    break;
                case 2:
                    console.log("There is an update: starting the game without it.");
                    pbf_press_dpad(scope, DPAD_UP, 40ms, 40ms);
                    pbf_press_dpad(scope, DPAD_UP, 40ms, 40ms);
                    pbf_press_button(scope, BUTTON_A, 160ms, 40ms);
                    break;
                case 3:
                    scope.wait_for(1000ms);
                    break;
                case 4:
                    problem = "the Switch has no Internet to check whether the game may start";
                    return;
                default:
                    problem = "the Switch shows a window that the program does not know. Look what it asks, and do that part yourself";
                    return;
                }
            }
            problem = "the game does not start";
        },
        {black_screen}
    );
    context.wait_for_all_requests();
    if (started != 0){
        return problem;
    }
    if (!user_chosen && !only_user){
        return
            "the Switch did not ask who plays, so the wrong user would get the gift. "
            "Turn off \"Skip Selection Screen\" in the System Settings of the Switch, under Users";
    }
    return std::nullopt;
}

ProfileStart start_as_user(
    ConsoleHandle& console, ProControllerContext& context,
    uint8_t user, bool only_user
){
    go_home(console, context);
    if (!cursor_is_on_plza(console, context)){
        return stop(
            "the cursor of the HOME menu is not on Pokemon Legends: Z-A. "
            "Save and close the game that is open, put the cursor on it and start the program again"
        );
    }
    console.log(std::format("Closing the game to start it as user {}.", user), COLOR_BLUE);
    close_game_from_home(console, context);
    context.wait_for(1000ms);
    if (!cursor_is_on_plza(console, context)){
        //  To the first tile: the game that was played last.
        pbf_press_button(context, BUTTON_HOME, 160ms, 2000ms);
        if (!cursor_is_on_plza(console, context)){
            return stop("the HOME menu does not have Pokemon Legends: Z-A first after the game was closed");
        }
    }
    if (std::optional<std::string> problem = open_game_as_user(console, context, user, only_user)){
        return stop(std::move(*problem));
    }
    const bool loaded =
        openedgame_to_gamemenu(console, context, GameSettings::instance().START_GAME_WAIT) &&
        gamemenu_to_ingame(console, context, GameSettings::instance().ENTER_GAME_WAIT0);
    if (!loaded){
        return {.outcome = ProfileStart::NO_SAVE};
    }
    context.wait_for(3000ms);
    return {.outcome = ProfileStart::ON_OVERWORLD};
}

} // namespace


void ClaimVivillonProfiles::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    ClaimVivillonProfiles_Descriptor::Stats& stats = env.current_stats<ClaimVivillonProfiles_Descriptor::Stats>();
    assert_16_9_720p_min(env.logger(), env.console);
    const std::vector<GiftProfile> profiles = PROFILES.profiles();
    if (const std::optional<std::string> problem = check_gift_profiles(profiles)){
        throw UserSetupError(env.console, *problem);
    }
    require_player(env.console, context, BUTTON_L);

    const ProfileRun run = claim_for_profiles(profiles, ProfileHooks{
        .start = [&](const GiftProfile& profile){
            try{
                return start_as_user(env.console, context, profile.user, profiles.size() == 1);
            }catch (OperationFailedException& e){
                return stop(e.message());
            }
        },
        .claim = [&](const GiftProfile& profile) -> std::optional<FreeVivillon>{
            try{
                return claim_free_vivillon(env.console, context, profile.language);
            }catch (OperationFailedException& e){
                env.log(std::format("User {}: {}", profile.user, e.message()), COLOR_RED);
                return std::nullopt;
            }
        },
        .is_over = free_vivillon_is_over,
        .on_result = [&](const ProfileResult& result){
            stats.users++;
            const GiftOutcome outcome = result.gift ? result.gift->claim.outcome : GiftOutcome::FAILED;
            stats.gifts += outcome == GiftOutcome::RECEIVED;
            stats.before += outcome == GiftOutcome::RECEIVED_BEFORE;
            stats.errors += outcome != GiftOutcome::RECEIVED && outcome != GiftOutcome::RECEIVED_BEFORE;
            env.update_stats();
            env.log(std::format("User {}: {}", result.profile.user, result.told), COLOR_BLUE);
        },
    });

    const std::string told = tell_profile_run(run);
    env.log(told, run.stopped ? COLOR_RED : COLOR_BLUE);
    if (run.stopped){
        stats.errors++;
        env.update_stats();
        //  Nothing is pressed any more: the window stays for the player to see.
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::NO_ERROR_REPORT, told, env.console);
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, told);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
