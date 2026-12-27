/*  Distortion Farmer
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cmath>
#include <map>
#include <string>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "VideoGames/PokemonLA/PokemonLA_Settings.h"
#include "VideoGames/PokemonLA/Inference/PokemonLA_BlackOutDetector.h"
#include "VideoGames/PokemonLA/Inference/PokemonLA_NotificationReader.h"
#include "VideoGames/PokemonLA/Inference/PokemonLA_UnderAttackDetector.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_EscapeFromAttack.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_FlagNavigationAir.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_RegionNavigation.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_ShinyByPicture.h"
#include "PokemonLA_DistortionFarmer.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{
    using namespace Pokemon;



//  ---------------------------------------------------------------------
//  The rounds
//  ---------------------------------------------------------------------

FarmResult farm_distortion(DistortionGame& game, const FarmRules& rules){
    FarmResult result;
    bool travel = true;
    size_t direction = 0;
    size_t since_visit = 0;
    while (true){
        if (game.seconds() >= rules.max_seconds){
            result.end = FarmResult::End::TIME_UP;
            return result;
        }

        FarmStep step;
        if (travel){
            step = game.go_to_spot();
            if (step == FarmStep::DONE){
                travel = false;
                since_visit = 0;
            }
        }else{
            const double degrees = 360. * (double)direction / (double)rules.directions;
            direction = (direction + 1) % rules.directions;
            step = game.walk(degrees);
            if (step == FarmStep::DONE){
                step = game.walk(degrees + 180);
            }
            if (step == FarmStep::DONE){
                result.directions++;
                since_visit++;
                travel = since_visit >= rules.directions_per_visit;
            }
        }

        if (step == FarmStep::ATTACKED){
            result.attacks++;
            travel = true;
            step = game.escape();
        }
        if (step == FarmStep::BLACKED_OUT){
            result.blackouts++;
            travel = true;
            game.after_blackout();
            if (result.blackouts > rules.max_blackouts){
                result.end = FarmResult::End::BLACKOUTS;
                return result;
            }
        }
        if (step == FarmStep::FADED){
            result.end = FarmResult::End::FADED;
            return result;
        }
    }
}



//  ---------------------------------------------------------------------
//  The program
//  ---------------------------------------------------------------------

DistortionFarmer_Descriptor::DistortionFarmer_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLA:DistortionFarmer",
        STRING_POKEMON + " LA", "Distortion Farmer",
        "",
        "Wait for a space-time distortion, go to your flag in it and pick up the items around it.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::ENABLE_COMMANDS
    )
{}
class DistortionFarmer_Descriptor::Stats : public StatsTracker{
public:
    Stats()
        : minutes_waited(m_stats["Minutes Waited"])
        , distortions(m_stats["Distortions"])
        , rounds(m_stats["Directions Walked"])
        , attacks(m_stats["Attacks"])
        , blackouts(m_stats["Blackouts"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Minutes Waited");
        m_display_order.emplace_back("Distortions");
        m_display_order.emplace_back("Directions Walked");
        m_display_order.emplace_back("Attacks", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Blackouts", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& minutes_waited;
    std::atomic<uint64_t>& distortions;
    std::atomic<uint64_t>& rounds;
    std::atomic<uint64_t>& attacks;
    std::atomic<uint64_t>& blackouts;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> DistortionFarmer_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


DistortionFarmer::DistortionFarmer()
    : HOW_TO(
        "<b>Experimental:</b> not tried on a console yet.<br>"
        "<b>Before you start:</b> stand at a camp in the region, with room for items in your satchel. Braviary is needed. "
        "In intense sunlight, a snowstorm or a thunderstorm there are no distortions, and going back to Jubilife Village "
        "takes away one that is there.<br>"
        "<b>Where it is:</b> the program reads that a distortion is forming, but it can't find its place by itself. It "
        "tells you, and gives you time to put your flag in the middle of it: open the map with -, move to the icon of the "
        "distortion and press A. Your own controller or the keyboard in this program both work.<br>"
        "<b>Then:</b> it flies to the flag, gets off, walks out and back in all directions and presses A for the items. "
        "When something attacks, it flees and comes back. It does not catch or fight anything: the wild Pokémon there can "
        "knock you out, and then you lose some items."
    )
    , LANGUAGE(
        "<b>Game Language:</b>",
        Pokemon::PokemonNameReader::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , DISTORTIONS(
        "<b>Number of Distortions:</b><br>After each one the program goes back to camp and waits for the next one.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 1000
    )
    , FLAG_MODE(
        "<b>The Flag:</b>",
        {
            {FlagMode::WHEN_FORMING,    "when-forming", "I put it there when the program tells me"},
            {FlagMode::BEFORE,          "before",       "It is already where I expect one: go right away"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        FlagMode::WHEN_FORMING
    )
    , TIME_FOR_FLAG(
        "<b>Seconds to Put the Flag:</b><br>The program waits this long. A distortion opens a minute or more after it "
        "starts to form.",
        LockMode::LOCK_WHILE_RUNNING,
        90, 10, 600
    )
    , MAX_WAIT(
        "<b>Longest Wait in Minutes:</b><br>Stop when there was no distortion in this time.",
        LockMode::LOCK_WHILE_RUNNING,
        120, 10, 1440
    )
    , FARM_MINUTES(
        "<b>Longest Time in a Distortion in Minutes:</b><br>For when the program misses that it faded.",
        LockMode::LOCK_WHILE_RUNNING,
        12, 1, 30
    )
    , WALK_SECONDS(
        "<b>Seconds to Walk in Each Direction:</b><br>And as long back. Too long and you leave the distortion.",
        LockMode::LOCK_WHILE_RUNNING,
        3.0, 0.5, 15
    )
    , DIRECTIONS(
        "<b>Directions to Walk in:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        8, 2, 24
    )
    , STOP_DISTANCE(
        "<b>Stop Distance:</b><br>Get off when this close to the flag.",
        LockMode::LOCK_WHILE_RUNNING,
        15, 5, 100
    )
    , NAVIGATION_TIMEOUT(
        "<b>Navigation Timeout:</b><br>Give up if the flag is not reached after this many seconds.",
        LockMode::LOCK_WHILE_RUNNING,
        180, 30
    )
    , MAX_BLACKOUTS(
        "<b>Knocked Out:</b><br>Go back into the same distortion this many times after you were knocked out.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 0, 20
    )
    , NOTIFICATION_DISTORTION(
        "Distortion Appeared",
        true, true, ImageAttachmentMode::JPG,
        {"Notifs"}
    )
    , NOTIFICATIONS({
        &NOTIFICATION_DISTORTION,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(DISTORTIONS);
    PA_ADD_OPTION(FLAG_MODE);
    PA_ADD_OPTION(TIME_FOR_FLAG);
    PA_ADD_OPTION(MAX_WAIT);
    PA_ADD_OPTION(FARM_MINUTES);
    PA_ADD_OPTION(WALK_SECONDS);
    PA_ADD_OPTION(DIRECTIONS);
    PA_ADD_OPTION(STOP_DISTANCE);
    PA_ADD_OPTION(NAVIGATION_TIMEOUT);
    PA_ADD_OPTION(MAX_BLACKOUTS);
    PA_ADD_OPTION(NOTIFICATIONS);
}



class DistortionFarmer::OnConsole : public DistortionGame{
public:
    OnConsole(DistortionFarmer& program, SingleSwitchProgramEnvironment& env, ProControllerContext& context)
        : m_program(program)
        , m_env(env)
        , m_stream(env.console)
        , m_context(context)
        , m_start(current_time())
    {}

    virtual FarmStep go_to_spot() override{
        m_stream.log("Going to the flag...");
        return watched([&](ProControllerContext& context){
            FlagNavigationAir session(
                m_env, m_stream, context,
                m_program.STOP_DISTANCE, 0.5,
                std::chrono::seconds(m_program.NAVIGATION_TIMEOUT)
            );
            session.run_session();
            get_on_foot(m_stream, context);
        }, false);
    }

    virtual FarmStep walk(double degrees) override{
        const double angle = degrees * 3.14159265358979323846 / 180.;
        const Milliseconds time((int64_t)(m_program.WALK_SECONDS * 1000));
        return watched([&](ProControllerContext& context){
            ssf_press_left_joystick(context, {std::sin(angle), std::cos(angle)}, 0ms, time);
            pbf_mash_button(context, BUTTON_A, time);
            pbf_wait(context, 200ms);
            context.wait_for_all_requests();
        }, true);
    }

    virtual FarmStep escape() override{
        m_stream.log("Something attacks. Fleeing...", COLOR_ORANGE);
        return watched([&](ProControllerContext& context){
            EscapeFromAttack session(
                m_env, m_stream, context,
                std::chrono::seconds(5), std::chrono::seconds(30)
            );
            session.run_session();
        }, false);
    }

    virtual void after_blackout() override{
        m_stream.log("Knocked out. Waiting for the camp...", COLOR_RED);
        BlackScreenOverWatcher black_screen(COLOR_RED, {0.1, 0.1, 0.8, 0.6});
        const int ret = run_until<ProControllerContext>(
            m_stream, m_context,
            [](ProControllerContext& context){
                pbf_mash_button(context, BUTTON_A, 30000ms);
            },
            {{black_screen}}
        );
        if (ret < 0){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "Did not get back to the camp after being knocked out.",
                m_stream
            );
        }
        m_context.wait_for(GameSettings::instance().POST_WARP_DELAY0);
    }

    virtual double seconds() override{
        return std::chrono::duration<double>(current_time() - m_start).count();
    }

private:
    //  Runs it until it is done, the player is knocked out, the distortion is
    //  gone, or (when asked) something attacks.
    template <typename Commands>
    FarmStep watched(Commands&& commands, bool stop_when_attacked){
        NotificationDetector notification(m_stream.logger(), m_program.LANGUAGE);
        BlackOutDetector blackout(m_stream.logger(), m_stream.overlay());
        AttackStop attack(m_stream.logger(), stop_when_attacked);
        const WallClock deadline = m_start + std::chrono::minutes(m_program.FARM_MINUTES);
        bool done = false;
        while (!done){
            const int ret = run_until<ProControllerContext>(
                m_stream, m_context,
                [&](ProControllerContext& context){
                    commands(context);
                    context.wait_for_all_requests();
                },
                {{notification}, {blackout}, {attack}}
            );
            switch (ret){
            case 0:
                if (notification.result() == Notification::DISTORTION_FADED){
                    m_stream.log("The distortion has faded.", COLOR_BLUE);
                    return FarmStep::FADED;
                }
                //  Another message: go on with what was going on. The time limit
                //  is checked here too, for a message that does not go away.
                if (current_time() >= deadline){
                    return FarmStep::DONE;
                }
                m_context.wait_for(std::chrono::seconds(3));
                break;
            case 1:
                return FarmStep::BLACKED_OUT;
            case 2:
                return FarmStep::ATTACKED;
            default:
                done = true;
            }
        }
        return FarmStep::DONE;
    }

    //  An UnderAttackWatcher that can stop what is running.
    class AttackStop : public UnderAttackWatcher{
    public:
        AttackStop(Logger& logger, bool stop)
            : UnderAttackWatcher(logger)
            , m_stop(stop)
        {}
        virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override{
            UnderAttackWatcher::process_frame(frame, timestamp);
            return m_stop && state() == UnderAttackState::UNDER_ATTACK;
        }

    private:
        const bool m_stop;
    };

private:
    DistortionFarmer& m_program;
    SingleSwitchProgramEnvironment& m_env;
    VideoStream& m_stream;
    ProControllerContext& m_context;
    const WallClock m_start;
};



void DistortionFarmer::wait_for_distortion(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    DistortionFarmer_Descriptor::Stats& stats = env.current_stats<DistortionFarmer_Descriptor::Stats>();

    env.log("Waiting for a distortion...");
    const WallClock deadline = current_time() + std::chrono::minutes(MAX_WAIT);
    NotificationDetector detector(env.console, LANGUAGE);
    while (current_time() < deadline){
        const int ret = run_until<ProControllerContext>(
            env.console, context,
            [&](ProControllerContext& scoped){
                while (current_time() < deadline){
                    //  So that the console does not go to sleep.
                    pbf_press_button(scoped, BUTTON_LCLICK, 160ms, 60000ms - 160ms);
                    scoped.wait_for_all_requests();
                    stats.minutes_waited++;
                    env.update_stats();
                }
            },
            {{detector}}
        );
        if (ret < 0){
            break;
        }
        const Notification seen = detector.result();
        if (seen == Notification::DISTORTION_FORMING || seen == Notification::DISTORTION_APPEARED){
            return;
        }
        context.wait_for(std::chrono::seconds(10));
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::NO_ERROR_REPORT,
        "No distortion in " + std::to_string(MAX_WAIT) + " minutes. Is the weather right?",
        env.console
    );
}


void DistortionFarmer::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    DistortionFarmer_Descriptor::Stats& stats = env.current_stats<DistortionFarmer_Descriptor::Stats>();

    //  Connect the controller.
    require_player(env.console, context, BUTTON_LCLICK);

    for (uint16_t c = 0; c < DISTORTIONS; c++){
        if (c != 0){
            goto_camp_from_overworld(env, env.console, context);
        }
        env.update_stats();
        wait_for_distortion(env, context);
        stats.distortions++;
        env.update_stats();

        const bool wait_for_flag = FLAG_MODE == FlagMode::WHEN_FORMING;
        send_program_notification(
            env, NOTIFICATION_DISTORTION,
            COLOR_GREEN,
            "Found Distortion",
            {}, wait_for_flag ? "Put your flag in it now: " + std::to_string(TIME_FOR_FLAG) + " seconds." : "",
            env.console.video().snapshot()
        );
        if (wait_for_flag){
            env.log("Put your flag in the distortion now. Going on in " + std::to_string(TIME_FOR_FLAG) + " seconds.", COLOR_BLUE);
            context.wait_for(std::chrono::seconds(TIME_FOR_FLAG));
            //  In case the map is still open.
            pbf_mash_button(context, BUTTON_B, 2000ms);
            context.wait_for_all_requests();
        }

        FarmRules rules;
        rules.directions = DIRECTIONS;
        rules.max_seconds = 60. * FARM_MINUTES;
        rules.max_blackouts = MAX_BLACKOUTS;
        OnConsole game(*this, env, context);
        FarmResult result;
        try{
            result = farm_distortion(game, rules);
        }catch (OperationFailedExceptionWithScreenshot& e){
            //  The flag is not there or can't be reached. There may be another
            //  distortion, but not another one after the last.
            stats.errors++;
            env.update_stats();
            if (c + 1 >= DISTORTIONS){
                throw;
            }
            e.send_recoverable_error_notif_and_telemetry_report(env, NOTIFICATION_ERROR_RECOVERABLE);
            continue;
        }
        stats.rounds += result.directions;
        stats.attacks += result.attacks;
        stats.blackouts += result.blackouts;
        env.update_stats();
        switch (result.end){
        case FarmResult::End::FADED:
            env.log("Done with this distortion: it is gone.", COLOR_BLUE);
            break;
        case FarmResult::End::TIME_UP:
            env.log("Done with this distortion: the time is up.", COLOR_BLUE);
            break;
        case FarmResult::End::BLACKOUTS:
            env.log("Done with this distortion: knocked out too often.", COLOR_ORANGE);
            break;
        }
    }

    goto_camp_from_overworld(env, env.console, context);
    pbf_press_button(context, BUTTON_HOME, 160ms, GameSettings::instance().GAME_TO_HOME_DELAY0);
    context.wait_for_all_requests();
    env.update_stats();
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

//  A distortion where step number N ends as the script says.
class MadeUpDistortion : public DistortionGame{
public:
    std::map<size_t, FarmStep> script;
    std::string log;
    size_t steps = 0;
    double clock = 0;

    FarmStep next(double time){
        clock += time;
        auto iter = script.find(steps++);
        return iter == script.end() ? FarmStep::DONE : iter->second;
    }
    virtual FarmStep go_to_spot() override{
        log += "S";
        return next(20);
    }
    virtual FarmStep walk(double degrees) override{
        log += std::to_string((int)(degrees + 0.5) % 360) + " ";
        return next(3);
    }
    virtual FarmStep escape() override{
        log += "E";
        return next(10);
    }
    virtual void after_blackout() override{
        log += "B";
        clock += 30;
    }
    virtual double seconds() override{
        return clock;
    }
};

class Test_DistortionFarmer : public UnitTest{
public:
    Test_DistortionFarmer() : UnitTest("PokemonLA::DistortionFarmer - rounds in a made-up distortion"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        FarmRules rules;
        rules.directions = 4;
        rules.directions_per_visit = 2;
        rules.max_seconds = 100;
        rules.max_blackouts = 1;
        std::string failures;
        auto check = [&](const std::string& name, const MadeUpDistortion& game, const std::string& log, bool ok){
            if (game.log != log){
                failures += name + ": " + game.log + "\n";
            }
            if (!ok){
                failures += name + ": wrong result\n";
            }
        };

        {   //  Until the time is up: out and back, and to the flag now and then.
            MadeUpDistortion game;
            const FarmResult result = farm_distortion(game, rules);
            check(
                "time", game, "S0 180 90 270 S180 0 270 90 S0 180 90 270 S",
                result.end == FarmResult::End::TIME_UP && result.directions == 6 && result.attacks == 0 && result.blackouts == 0
            );
        }
        {   //  It fades on the way back.
            MadeUpDistortion game;
            game.script[4] = FarmStep::FADED;
            const FarmResult result = farm_distortion(game, rules);
            check("faded", game, "S0 180 90 270 ", result.end == FarmResult::End::FADED && result.directions == 1);
        }
        {   //  An attack: flee, go back, and on with the next direction.
            MadeUpDistortion game;
            game.script[1] = FarmStep::ATTACKED;
            game.script[5] = FarmStep::FADED;
            const FarmResult result = farm_distortion(game, rules);
            check(
                "attack", game, "S0 ES90 270 ",
                result.end == FarmResult::End::FADED && result.attacks == 1 && result.directions == 0
            );
        }
        {   //  Knocked out while fleeing, and once more: that is enough.
            MadeUpDistortion game;
            game.script[1] = FarmStep::ATTACKED;
            game.script[2] = FarmStep::BLACKED_OUT;
            game.script[4] = FarmStep::BLACKED_OUT;
            const FarmResult result = farm_distortion(game, rules);
            check(
                "blackouts", game, "S0 EBS90 B",
                result.end == FarmResult::End::BLACKOUTS && result.attacks == 1 && result.blackouts == 2
            );
        }
        {   //  Attacked all the time: ends at the time limit.
            MadeUpDistortion game;
            for (size_t c = 0; c < 1000; c++){
                game.script[c] = c % 2 == 0 ? FarmStep::ATTACKED : FarmStep::DONE;
            }
            const FarmResult result = farm_distortion(game, rules);
            check("always attacked", game, "SESESESE", result.end == FarmResult::End::TIME_UP && result.attacks == 4);
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_DistortionFarmer(UnitTestDatabase& database){
    database.add<Test_DistortionFarmer>();
}



}
}
}
