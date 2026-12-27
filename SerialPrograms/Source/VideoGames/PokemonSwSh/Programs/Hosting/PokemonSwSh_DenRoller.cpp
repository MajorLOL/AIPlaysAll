/*  Den Roller
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Tools/ErrorDumper.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "VideoGames/PokemonSwSh/PokemonSwSh_CheckUnitTest.h"
#include "VideoGames/PokemonSwSh/Commands/PokemonSwSh_Commands_GameEntry.h"
#include "VideoGames/PokemonSwSh/Inference/Dens/PokemonSwSh_DenMonReader.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_GameEntry.h"
#include "PokemonSwSh_DenTools.h"
#include "PokemonSwSh_DenRoller.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
    using namespace Pokemon;


DenRoller_Descriptor::DenRoller_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSwSh:DenRoller",
        STRING_POKEMON + " SwSh", "Den Roller",
        "Programs/PokemonSwSh/DenRoller.html",
        "Roll den to the N'th day, SR and repeat.",
        PanelQualityStanding::OFFICIAL,
        ProgramControllerClass::StandardController_PerformanceClassSensitive,
        FeedbackType::OPTIONAL_,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
struct DenRoller_Descriptor::Stats : public StatsTracker{
    Stats()
        : rolls(m_stats["Rolls"])
        , skips(m_stats["Day Skips"])
        , errors(m_stats["Errors"])
        , matches(m_stats["Matches"])
    {
        m_display_order.emplace_back(Stat("Rolls"));
        m_display_order.emplace_back(Stat("Day Skips"));
        m_display_order.emplace_back(Stat("Errors"));
        m_display_order.emplace_back(Stat("Matches"));
    }
    std::atomic<uint64_t>& rolls;
    std::atomic<uint64_t>& skips;
    std::atomic<uint64_t>& errors;
    std::atomic<uint64_t>& matches;
};
std::unique_ptr<StatsTracker> DenRoller_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



DenRoller::DenRoller()
    : SKIPS(
        "<b>Number of Skips:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        3, 0, 60
    )
    , FILTER(
        "<b>Desired " + STRING_POKEMON + ":</b><br>"
        "Automatically stop when this " + STRING_POKEMON + " is rolled. Video output is required."
    )
    , VIEW_TIME0(
        "<b>View Time:</b><br>Wait this long before resetting. This wait is skipped if the desired " +
        STRING_POKEMON + " is set since the program will be watching it for you.",
        LockMode::LOCK_WHILE_RUNNING,
        "5 s"
    )
    , NOTIFICATION_PROGRAM_FINISH("Program Finished", true, true, ImageAttachmentMode::JPG)
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
    , m_advanced_options(
        "<font size=4><b>Advanced Options:</b> You should not need to touch anything below here.</font>"
    )
    , READ_DELAY0(
        "<b>Read Delay:</b><br>Wait this long before attempting to " +
        STRING_POKEMON + ". This needs to be long enough for the silhouette to load.",
        LockMode::LOCK_WHILE_RUNNING,
        "1000 ms"
    )
{
    PA_ADD_OPTION(START_LOCATION);
    PA_ADD_OPTION(SKIPS);
    PA_ADD_OPTION(FILTER);
    PA_ADD_OPTION(STARS);
    PA_ADD_OPTION(CATCHABILITY);
    PA_ADD_OPTION(VIEW_TIME0);
    PA_ADD_OPTION(NOTIFICATIONS);

    PA_ADD_STATIC(m_advanced_options);
    PA_ADD_OPTION(READ_DELAY0);
}




DenRollResult check_den_roll(
    const ImageMatch::ImageMatchResult& slugs, int stars,
    const std::string& desired_slug, DenStarsFilter desired_stars
){
    const bool stars_unknown = desired_stars != DenStarsFilter::ANY && stars == 0;
    if (!stars_unknown && !den_stars_match(desired_stars, stars)){
        return DenRollResult::NOT_WANTED;
    }
    if (desired_slug.empty()){
        return stars_unknown ? DenRollResult::CANT_READ : DenRollResult::FOUND;
    }
    if (slugs.results.empty()){
        return DenRollResult::CANT_READ;
    }
    for (const auto& item : slugs.results){
        if (item.second == desired_slug){
            return DenRollResult::FOUND;
        }
    }
    return DenRollResult::NOT_WANTED;
}

void DenRoller::ring_bell(ProControllerContext& context, int count) const{
    for (int c = 0; c < count; c++){
        pbf_press_button(context, BUTTON_LCLICK, 40ms, 80ms);
    }
    pbf_wait(context, 1600ms);
}

void DenRoller::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    DenRoller_Descriptor::Stats& stats = env.current_stats<DenRoller_Descriptor::Stats>();

    if (START_LOCATION.start_in_grip_menu()){
        grip_menu_connect_go_home(context);
    }else{
        //  Connect the controller.
        require_player(env.console, context, BUTTON_B);
        ssf_press_button(context, BUTTON_HOME, GameSettings::instance().GAME_TO_HOME_DELAY_FAST0, 160ms);
    }

    rollback_date_from_home(env.console, context, SKIPS);
    if (env.console.video().snapshot()){
        NintendoSwitch::resume_game_from_home(env.console, context);
    }else{
        resume_game_front_of_den_nowatts(context, ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_SLOW);
    }


    int unread_stars = 0;
    VideoSnapshot screen;
    while (true){
        roll_den(env.console, context, 0ms, 0ms, SKIPS, CATCHABILITY);

        size_t desired_index = FILTER.index();
        std::string desired_slug = FILTER.slug();
        const DenStarsFilter desired_stars = STARS;
        const bool filter_enabled = desired_index != 0 || desired_stars != DenStarsFilter::ANY;

        if (!filter_enabled){
            ring_bell(context, 20);
        }else{
            context.wait_for_all_requests();
        }
        stats.rolls++;
        stats.skips += SKIPS;

        {
            DenMonReader reader(env.console, env.console);

            enter_den(context, 0ms, SKIPS != 0, false);

            if (filter_enabled){
                pbf_wait(context, READ_DELAY0);
            }
            context.wait_for_all_requests();

            screen = env.console.video().snapshot();
            DenMonReadResults results = reader.read(screen);

            //  Give user time to look at the mon.
            if (!filter_enabled){
                //  No filter enabled. Keep going.
                pbf_wait(context, VIEW_TIME0);
            }else{
                //  Check if we got what we wanted.
                switch (check_den_roll(
                    results.slugs, results.stars,
                    desired_index == 0 ? "" : desired_slug, desired_stars
                )){
                case DenRollResult::FOUND:
                    stats.matches++;
                    goto StopProgram;
                case DenRollResult::NOT_WANTED:
                    break;
                case DenRollResult::CANT_READ:
                    //  No detection. Keep going.
                    stats.errors++;
                    dump_image(env.console, env.program_info(), "ReadDenMon", screen);
                    pbf_wait(context, VIEW_TIME0);
                    break;
                }
            }

            //  AIPlaysAll: don't roll on for hours past raids that it can't read.
            unread_stars = desired_stars == DenStarsFilter::ANY || results.stars != 0
                ? 0
                : unread_stars + 1;
            if (unread_stars >= 10){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "Can't read the stars of the den, 10 times in a row.",
                    env.console
                );
            }
        }
        env.update_stats();

        //  Add a little extra wait time since correctness matters here.
        ssf_press_button(context, BUTTON_HOME, GameSettings::instance().GAME_TO_HOME_DELAY_SAFE0, 160ms);

        rollback_date_from_home(env.console, context, SKIPS);
//        reset_game_from_home(TOLERATE_SYSTEM_UPDATE_MENU_SLOW);
        reset_game_from_home_with_inference(
            env.console, context,
            ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_FAST
        );
    }

StopProgram:
    env.update_stats();
    send_program_finished_notification(
        env, NOTIFICATION_PROGRAM_FINISH,
        "Found a match!",
        screen, false
    );
}



//  AIPlaysAll
static UnitTestResult test_check_den_roll(Logger&, CancellableScope&){
    ImageMatch::ImageMatchResult none;
    ImageMatch::ImageMatchResult seen;
    seen.add(40, "gengar");
    seen.add(50, "haunter");

    using Result = DenRollResult;
    using Stars = DenStarsFilter;
    struct Case{
        const ImageMatch::ImageMatchResult& slugs; int stars;
        const char* slug; Stars filter;
        Result expected;
    };
    const Case CASES[] = {
        //  Only a Pokemon, as before.
        {seen, 0, "gengar",  Stars::ANY, Result::FOUND},
        {seen, 3, "haunter", Stars::ANY, Result::FOUND},
        {seen, 0, "ditto",   Stars::ANY, Result::NOT_WANTED},
        {none, 5, "gengar",  Stars::ANY, Result::CANT_READ},
        //  Only stars.
        {none, 5, "", Stars::EXACTLY_5,  Result::FOUND},
        {seen, 4, "", Stars::EXACTLY_5,  Result::NOT_WANTED},
        {seen, 4, "", Stars::AT_LEAST_3, Result::FOUND},
        {seen, 0, "", Stars::AT_LEAST_3, Result::CANT_READ},
        //  Both.
        {seen, 5, "gengar", Stars::EXACTLY_5, Result::FOUND},
        {seen, 4, "gengar", Stars::EXACTLY_5, Result::NOT_WANTED},
        {seen, 5, "ditto",  Stars::EXACTLY_5, Result::NOT_WANTED},
        {none, 4, "gengar", Stars::EXACTLY_5, Result::NOT_WANTED},
        {none, 5, "gengar", Stars::EXACTLY_5, Result::CANT_READ},
        {seen, 0, "gengar", Stars::EXACTLY_5, Result::FOUND},
        {seen, 0, "ditto",  Stars::EXACTLY_5, Result::NOT_WANTED},
    };
    int index = 0;
    for (const Case& test : CASES){
        if (check_den_roll(test.slugs, test.stars, test.slug, test.filter) != test.expected){
            return "Wrong result in case " + std::to_string(index);
        }
        index++;
    }
    return true;
}

void add_tests_DenRoller(UnitTestDatabase& database){
    database.add<CheckUnitTest>("PokemonSwSh::DenRoller - What to stop at", test_check_den_roll);
}



}
}
}
