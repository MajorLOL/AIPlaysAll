/*  Alpha Sneasel Hunter
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonLA/PokemonLA_Settings.h"
#include "VideoGames/PokemonLA/PokemonLA_TravelLocations.h"
#include "VideoGames/PokemonLA/Inference/Sounds/PokemonLA_ShinySoundDetector.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_GameEntry.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_RegionNavigation.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_FlagNavigationAir.h"
#include "PokemonLA_AlphaSneaselHunter.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{
    using namespace Pokemon;



AlphaSneaselHunter_Descriptor::AlphaSneaselHunter_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLA:AlphaSneaselHunter",
        STRING_POKEMON + " LA", "Alpha Sneasel Hunter",
        "",
        "Shiny hunt the alpha Hisuian Sneasel, which evolves into Sneasler.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::VIDEO_AUDIO,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
class AlphaSneaselHunter_Descriptor::Stats : public StatsTracker, public ShinyStatIncrementer{
public:
    Stats()
        : attempts(m_stats["Attempts"])
        , errors(m_stats["Errors"])
        , alphas(m_stats["Alphas Seen"])
        , shinies(m_stats["Shinies"])
    {
        m_display_order.emplace_back("Attempts");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Alphas Seen", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Shinies", HIDDEN_IF_ZERO);
    }
    virtual void add_shiny() override{
        shinies++;
    }

    std::atomic<uint64_t>& attempts;
    std::atomic<uint64_t>& errors;
    std::atomic<uint64_t>& alphas;
    std::atomic<uint64_t>& shinies;
};
std::unique_ptr<StatsTracker> AlphaSneaselHunter_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


AlphaSneaselHunter::AlphaSneaselHunter()
    : HOW_TO(
        "<b>Experimental:</b> not tried on a console yet.<br>"
        "<b>Why Sneasel:</b> an alpha Sneasler has no spot of its own, it only comes in massive mass outbreaks. The alpha "
        "Hisuian Sneasel does have one, in the Alabaster Icelands: in the tall grass north of Avalugg's Legacy, level 61. "
        "With a Razor Claw it evolves into Sneasler during the day, and it stays shiny and alpha.<br>"
        "<b>Before you start:</b> turn Autosave off in the settings of the game, go there once, put your flag on the map "
        "where it stands, and save in front of the gate in Jubilife Village with your back to the gate. Sources differ on when it is there: one says only in the morning "
        "with clear weather, another always. If it is not there, save at another time of the day."
    )
    , CAMP(
        "<b>Start from:</b><br>Icepeak Camp is the nearest one.",
        {
            {Camp::ICEPEAK,     "icepeak",      "Icepeak Camp"},
            {Camp::SNOWFIELDS,  "snowfields",   "Snowfields Camp"},
            {Camp::ARENA,       "arena",        "Icepeak Arena"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Camp::ICEPEAK
    )
    , SHINY_DETECTED_ENROUTE(
        "Enroute Shiny Action",
        "This applies if a shiny is detected on the way to the flag.",
        "0 ms"
    )
    , SHINY_DETECTED_DESTINATION(
        "Destination Shiny Action",
        "This applies if a shiny is detected at or near the flag.",
        "0 ms"
    )
    , STOP_DISTANCE(
        "<b>Stop Distance:</b><br>"
        "The hunt has arrived when it is this close to the flag. An alpha attacks when you come too close.",
        LockMode::LOCK_WHILE_RUNNING,
        20, 5, 100
    )
    , NAVIGATION_TIMEOUT(
        "<b>Navigation Timeout:</b><br>Give up and reset if flag is not reached after this many seconds.",
        LockMode::LOCK_WHILE_RUNNING,
        180, 30
    )
    , NOTIFICATION_STATUS("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS,
        &SHINY_DETECTED_ENROUTE.NOTIFICATIONS,
        &SHINY_DETECTED_DESTINATION.NOTIFICATIONS,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
    , m_visits_without_alpha(0)
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(SHINY_SIGN);
    PA_ADD_OPTION(CAMP);
    PA_ADD_OPTION(RESET_METHOD);
    PA_ADD_OPTION(SHINY_DETECTED_ENROUTE);
    PA_ADD_OPTION(SHINY_DETECTED_DESTINATION);
    PA_ADD_OPTION(STOP_DISTANCE);
    PA_ADD_OPTION(NAVIGATION_TIMEOUT);
    PA_ADD_OPTION(NOTIFICATIONS);
}


void AlphaSneaselHunter::run_iteration(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    bool& fresh_from_reset
){
    //  "Near the flag" for the shiny sound, which is heard within 30.
    const double DESTINATION_DISTANCE = 60;

    AlphaSneaselHunter_Descriptor::Stats& stats = env.current_stats<AlphaSneaselHunter_Descriptor::Stats>();
    stats.attempts++;

    const TravelLocations& locations = TravelLocations::instance();
    const TravelLocation* camp = &locations.Icelands_Icepeak;
    switch (CAMP){
    case Camp::ICEPEAK:     camp = &locations.Icelands_Icepeak; break;
    case Camp::SNOWFIELDS:  camp = &locations.Icelands_Snowfields; break;
    case Camp::ARENA:       camp = &locations.Icelands_Arena; break;
    }

    std::atomic<double> flag_distance(10000);
    float shiny_coefficient = 1.0;
    OverworldShinyDetectedActionOption* shiny_action = nullptr;
    ShinySoundDetector shiny_detector(env.console, [&](float error_coefficient) -> bool{
        //  Warning: This callback will be run from a different thread than this function.
        if (!SHINY_SIGN.by_sound()){
            return false;
        }
        stats.shinies++;
        shiny_coefficient = error_coefficient;
        shiny_action = flag_distance.load(std::memory_order_acquire) <= DESTINATION_DISTANCE
            ? &SHINY_DETECTED_DESTINATION
            : &SHINY_DETECTED_ENROUTE;
        return on_shiny_callback(env, env.console, *shiny_action, error_coefficient);
    });

    const int ret = run_until<ProControllerContext>(
        env.console, context,
        [&](ProControllerContext& scoped){
            goto_camp_from_jubilife(env, env.console, scoped, *camp, fresh_from_reset);
            FlagNavigationAir session(
                env, env.console, scoped,
                STOP_DISTANCE, 1.0,
                std::chrono::seconds(NAVIGATION_TIMEOUT)
            );
            session.set_distance_callback([&](double distance){
                flag_distance.store(distance, std::memory_order_release);
            });
            session.run_session();
        },
        {{shiny_detector}}
    );
    if (SHINY_SIGN.by_sound()){
        shiny_detector.throw_if_no_sound();
        if (ret == 0){
            on_shiny_sound(env, env.console, context, *shiny_action, shiny_coefficient);
        }
    }

    if (SHINY_SIGN.by_picture()){
        get_on_foot(env.console, context);
        bool alpha = false;
        const LookAroundResult result = look_around_on_foot(
            env.console, context, SHINY_SIGN.DIRECTIONS, SHINY_SIGN.PER_DIRECTION,
            [&](const FocusReading& reading){
                alpha |= reading.alpha;
                return reading.shiny;
            }
        );
        if (alpha){
            env.console.log("The alpha is there.");
            stats.alphas++;
        }
        if (result.found){
            stats.shinies++;
            on_shiny_picture(env, env.console, context, SHINY_DETECTED_DESTINATION, result.reading);
        }
        if (too_many_empty_visits(m_visits_without_alpha, alpha ? 1 : 0, ShinySignOption::MAX_EMPTY_VISITS)){
            throw UserSetupError(
                env.logger(),
                "No alpha was seen in the last " + std::to_string(ShinySignOption::MAX_EMPTY_VISITS) + " visits. Check that "
                "your flag is where the alpha Sneasel stands, and that it is there at the time of day of your save."
            );
        }
    }

    if (RESET_METHOD == ResetMethod::SoftReset){
        env.console.log("Resetting by closing the game.");
        pbf_press_button(context, BUTTON_HOME, 160ms, GameSettings::instance().GAME_TO_HOME_DELAY0);
        fresh_from_reset = reset_game_from_home(env, env.console, context);
    }else{
        env.console.log("Resetting by going to village.");
        goto_camp_from_overworld(env, env.console, context);
        goto_professor(env.console.logger(), context, *camp);
        from_professor_return_to_jubilife(env, env.console, context);
        fresh_from_reset = false;
    }
}


void AlphaSneaselHunter::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    AlphaSneaselHunter_Descriptor::Stats& stats = env.current_stats<AlphaSneaselHunter_Descriptor::Stats>();

    //  Connect the controller.
    require_player(env.console, context, BUTTON_LCLICK);

    m_visits_without_alpha = 0;
    bool fresh_from_reset = false;
    while (true){
        env.update_stats();
        send_program_status_notification(env, NOTIFICATION_STATUS);
        try{
            run_iteration(env, context, fresh_from_reset);
        }catch (OperationFailedExceptionWithScreenshot& e){
            stats.errors++;
            e.send_recoverable_error_notif_and_telemetry_report(env, NOTIFICATION_ERROR_RECOVERABLE);

            pbf_press_button(context, BUTTON_HOME, 160ms, GameSettings::instance().GAME_TO_HOME_DELAY0);
            fresh_from_reset = reset_game_from_home(env, env.console, context);
        }
    }
}



}
}
}
