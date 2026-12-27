/*  Arceus Fight
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <map>
#include <string>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Exceptions/ProgramFinishedException.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonLA/Inference/PokemonLA_BlackOutDetector.h"
#include "VideoGames/PokemonLA/Inference/PokemonLA_DialogDetector.h"
#include "VideoGames/PokemonLA/Inference/Battles/PokemonLA_BattleMenuDetector.h"
#include "VideoGames/PokemonLA/Inference/Battles/PokemonLA_BattlePokemonSwitchDetector.h"
#include "VideoGames/PokemonLA/Programs/PokemonLA_BattleRoutines.h"
#include "PokemonLA_ArceusFight.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLA{
    using namespace Pokemon;



//  ---------------------------------------------------------------------
//  The course of the fight
//  ---------------------------------------------------------------------

FightResult fight(FightGame& game, const FightRules& rules){
    FightResult result;
    size_t dialogs = 0;
    bool open = false;
    while (true){
        if (game.seconds() >= rules.max_seconds){
            result.end = FightResult::End::TIME_UP;
            return result;
        }

        FightEvent event;
        if (open){
            event = game.throw_all();
            open = false;
        }else{
            event = game.attack(result.rounds % 2 == 0);
            result.rounds++;
        }

        if (event != FightEvent::DIALOG){
            dialogs = 0;
        }
        switch (event){
        case FightEvent::NONE:
            break;
        case FightEvent::BATTLE:
            result.battles++;
            game.pokemon_battle();
            open = true;
            break;
        case FightEvent::LOST:
            result.losses++;
            if (result.losses > rules.max_losses){
                result.end = FightResult::End::LOSSES;
                return result;
            }
            game.continue_from_checkpoint();
            break;
        case FightEvent::DIALOG:
            dialogs++;
            if (dialogs >= rules.dialogs_at_end){
                result.end = FightResult::End::OVER;
                return result;
            }
            game.next_dialog();
            break;
        }
    }
}



//  ---------------------------------------------------------------------
//  The program
//  ---------------------------------------------------------------------

ArceusFight_Descriptor::ArceusFight_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonLA:ArceusFight",
        STRING_POKEMON + " LA", "Arceus Fight",
        "",
        "Try the last battle against Arceus, again and again from its checkpoints.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::ENABLE_COMMANDS
    )
{}
class ArceusFight_Descriptor::Stats : public StatsTracker{
public:
    Stats()
        : rounds(m_stats["Rounds"])
        , battles(m_stats["Battles"])
        , losses(m_stats["Losses"])
    {
        m_display_order.emplace_back("Rounds");
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Losses");
    }

    std::atomic<uint64_t>& rounds;
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& losses;
};
std::unique_ptr<StatsTracker> ArceusFight_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


ArceusFight::ArceusFight()
    : HOW_TO(
        "<b>Experimental:</b> not tried on a console, and there were no pictures of this battle to build it with. It may "
        "well not win.<br>"
        "<b>What it does:</b> it locks on, throws balms and dodges in a fixed pattern. It does not see the attacks coming. "
        "What helps is that the game lets you go on from a checkpoint after you were knocked out: every piece that is "
        "done stays done.<br>"
        "<b>Before you start:</b> begin the battle yourself and start the program as soon as you can move. Put the "
        "Pokémon that should fight first in your party, with its best move in the first place. The nobles have the same "
        "kind of battle, so it can try those too.<br>"
        "<b>Not for the rematches</b> after the story: those have no checkpoints.<br>"
        "The program stops when there is one dialog after the other: then the battle is over."
    )
    , THROWS(
        "<b>Balms per Round:</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        2, 0, 10
    )
    , DODGES(
        "<b>Dodges per Round:</b><br>More is safer and slower.",
        LockMode::UNLOCK_WHILE_RUNNING,
        3, 0, 10
    )
    , THROW_TIME(
        "<b>Time per Throw:</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        "600 ms"
    )
    , DODGE_TIME(
        "<b>Time per Dodge:</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        "900 ms"
    )
    , THROWS_WHEN_OPEN(
        "<b>Balms after a Won Battle:</b><br>Arceus does not move for a moment then.",
        LockMode::UNLOCK_WHILE_RUNNING,
        10, 0, 50
    )
    , AFTER_LOSS(
        "<b>When Knocked Out:</b>",
        {
            {AfterLoss::CHECKPOINT, "checkpoint",   "Go on from the checkpoint"},
            {AfterLoss::START_OVER, "start-over",   "Start the battle over"},
            {AfterLoss::STOP,       "stop",         "Stop the program"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        AfterLoss::CHECKPOINT
    )
    , MENU_DELAY(
        "<b>Time per Menu:</b><br>How long a menu needs to appear after you were knocked out.",
        LockMode::UNLOCK_WHILE_RUNNING,
        "2500 ms"
    )
    , MAX_LOSSES(
        "<b>Most Losses:</b><br>Stop after being knocked out more often than this.",
        LockMode::LOCK_WHILE_RUNNING,
        50, 0, 1000
    )
    , MAX_MINUTES(
        "<b>Longest Time in Minutes:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        120, 1, 1440
    )
    , NOTIFICATION_STATUS("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(THROWS);
    PA_ADD_OPTION(DODGES);
    PA_ADD_OPTION(THROW_TIME);
    PA_ADD_OPTION(DODGE_TIME);
    PA_ADD_OPTION(THROWS_WHEN_OPEN);
    PA_ADD_OPTION(AFTER_LOSS);
    PA_ADD_OPTION(MENU_DELAY);
    PA_ADD_OPTION(MAX_LOSSES);
    PA_ADD_OPTION(MAX_MINUTES);
    PA_ADD_OPTION(NOTIFICATIONS);
}



class ArceusFight::OnConsole : public FightGame{
public:
    OnConsole(ArceusFight& program, SingleSwitchProgramEnvironment& env, ProControllerContext& context)
        : m_program(program)
        , m_env(env)
        , m_stream(env.console)
        , m_context(context)
        , m_start(current_time())
    {}

    virtual FightEvent attack(bool even) override{
        ArceusFight_Descriptor::Stats& stats = m_env.current_stats<ArceusFight_Descriptor::Stats>();
        stats.rounds++;
        m_env.update_stats();
        send_program_status_notification(m_env, m_program.NOTIFICATION_STATUS);

        const Milliseconds throw_time = m_program.THROW_TIME;
        const Milliseconds dodge_time = m_program.DODGE_TIME;
        const uint8_t throws = m_program.THROWS;
        const uint8_t dodges = m_program.DODGES;
        const double side = even ? 1 : -1;
        return watched([=](ProControllerContext& context){
            const Milliseconds total = throw_time * throws + dodge_time * dodges;
            //  Locked on, and round the opponent all the time.
            ssf_press_button(context, BUTTON_ZL, 0ms, total + 200ms);
            ssf_press_left_joystick(context, {side, 0}, 0ms, total + 200ms);
            pbf_wait(context, 200ms);
            for (uint8_t c = 0; c < throws; c++){
                throw_one(context, throw_time);
            }
            for (uint8_t c = 0; c < dodges; c++){
                ssf_press_button(context, BUTTON_Y, dodge_time, 160ms);
            }
        });
    }

    virtual FightEvent throw_all() override{
        m_stream.log("The opponent is open: only throwing.", COLOR_BLUE);
        const Milliseconds throw_time = m_program.THROW_TIME;
        const uint8_t throws = m_program.THROWS_WHEN_OPEN;
        return watched([=](ProControllerContext& context){
            ssf_press_button(context, BUTTON_ZL, 0ms, throw_time * throws + 200ms);
            pbf_wait(context, 200ms);
            for (uint8_t c = 0; c < throws; c++){
                throw_one(context, throw_time);
            }
        });
    }

    virtual void pokemon_battle() override{
        ArceusFight_Descriptor::Stats& stats = m_env.current_stats<ArceusFight_Descriptor::Stats>();
        stats.battles++;
        m_env.update_stats();
        m_stream.log("A battle with your own Pokemon.", COLOR_BLUE);

        size_t next_pokemon = 1;
        const WallClock deadline = current_time() + std::chrono::minutes(10);
        while (current_time() < deadline){
            //  "Fight", and the first move.
            pbf_mash_button(m_context, BUTTON_A, 3000ms);
            m_context.wait_for_all_requests();

            BattleMenuDetector menu(m_stream.logger(), m_stream.overlay(), true);
            BattlePokemonSwitchDetector fainted(m_stream.logger(), m_stream.overlay(), true);
            BlackOutDetector blackout(m_stream.logger(), m_stream.overlay());
            const int ret = wait_until(
                m_stream, m_context,
                std::chrono::seconds(25),
                {{menu}, {fainted}, {blackout}}
            );
            if (ret == 0){
                continue;
            }
            if (ret == 1){
                m_stream.log("Sending the next Pokemon.");
                next_pokemon = switch_pokemon(m_stream, m_context, next_pokemon, 6) + 1;
                continue;
            }
            m_stream.log("The battle is over.");
            return;
        }
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            "The battle with your own Pokemon did not end in 10 minutes.",
            m_stream
        );
    }

    virtual void next_dialog() override{
        pbf_mash_button(m_context, BUTTON_A, 2000ms);
        pbf_wait(m_context, 2000ms);
        m_context.wait_for_all_requests();
    }

    virtual void continue_from_checkpoint() override{
        ArceusFight_Descriptor::Stats& stats = m_env.current_stats<ArceusFight_Descriptor::Stats>();
        stats.losses++;
        m_env.update_stats();
        m_stream.log("Knocked out.", COLOR_ORANGE);

        if (m_program.AFTER_LOSS == AfterLoss::STOP){
            throw ProgramFinishedException();
        }

        //  The menu: restart the battle, continue it (then: from the
        //  checkpoint, or from the start), admit defeat.
        const Milliseconds delay = m_program.MENU_DELAY;
        pbf_press_button(m_context, BUTTON_A, 160ms, delay);
        if (m_program.AFTER_LOSS == AfterLoss::CHECKPOINT){
            pbf_press_dpad(m_context, DPAD_DOWN, 160ms, 340ms);
        }
        pbf_press_button(m_context, BUTTON_A, 160ms, delay);
        pbf_press_button(m_context, BUTTON_A, 160ms, 0ms);
        m_context.wait_for_all_requests();

        BlackScreenOverWatcher black_screen(COLOR_RED, {0.1, 0.1, 0.8, 0.6});
        const int ret = run_until<ProControllerContext>(
            m_stream, m_context,
            [](ProControllerContext& context){
                pbf_wait(context, 5000ms);
                pbf_mash_button(context, BUTTON_A, 40000ms);
            },
            {{black_screen}}
        );
        if (ret < 0){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "The battle did not start again after a loss.",
                m_stream
            );
        }
        m_context.wait_for(std::chrono::seconds(3));
    }

    virtual double seconds() override{
        return std::chrono::duration<double>(current_time() - m_start).count();
    }

private:
    static void throw_one(ProControllerContext& context, Milliseconds time){
        //  Holding ZR aims and letting go throws.
        ssf_press_button(context, BUTTON_ZR, time, std::min<Milliseconds>(200ms, time));
    }

    template <typename Commands>
    FightEvent watched(Commands&& commands){
        //  A loss before a dialog: its text is one too.
        BlackOutDetector blackout(m_stream.logger(), m_stream.overlay());
        BattleMenuDetector battle(m_stream.logger(), m_stream.overlay(), true);
        EventDialogDetector event(m_stream.logger(), m_stream.overlay(), true);
        NormalDialogDetector normal(m_stream.logger(), m_stream.overlay(), true);
        const int ret = run_until<ProControllerContext>(
            m_stream, m_context,
            [&](ProControllerContext& context){
                commands(context);
                pbf_wait(context, 100ms);
                context.wait_for_all_requests();
            },
            {{blackout}, {battle}, {event}, {normal}}
        );
        switch (ret){
        case 0: return FightEvent::LOST;
        case 1: return FightEvent::BATTLE;
        case 2:
        case 3:
            m_stream.log("There is a dialog.");
            return FightEvent::DIALOG;
        default:
            return FightEvent::NONE;
        }
    }

private:
    ArceusFight& m_program;
    SingleSwitchProgramEnvironment& m_env;
    VideoStream& m_stream;
    ProControllerContext& m_context;
    const WallClock m_start;
};



void ArceusFight::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    //  Connect the controller.
    require_player(env.console, context, BUTTON_LCLICK);

    FightRules rules;
    rules.max_losses = MAX_LOSSES;
    rules.max_seconds = 60. * MAX_MINUTES;
    OnConsole game(*this, env, context);
    const FightResult result = fight(game, rules);

    std::string message;
    switch (result.end){
    case FightResult::End::OVER:
        message = "The battle seems to be over: there is one dialog after the other.";
        break;
    case FightResult::End::LOSSES:
        message = "Stopped: knocked out " + std::to_string(result.losses) + " times.";
        break;
    case FightResult::End::TIME_UP:
        message = "Stopped: the time is up.";
        break;
    }
    env.log(message, COLOR_BLUE);
    env.update_stats();
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, message, env.console.video().snapshot());
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

class MadeUpFight : public FightGame{
public:
    std::map<size_t, FightEvent> script;
    std::string log;
    size_t steps = 0;
    double clock = 0;

    FightEvent next(){
        clock += 5;
        auto iter = script.find(steps++);
        return iter == script.end() ? FightEvent::NONE : iter->second;
    }
    virtual FightEvent attack(bool even) override{
        log += even ? "r" : "l";
        return next();
    }
    virtual FightEvent throw_all() override{
        log += "T";
        return next();
    }
    virtual void pokemon_battle() override{
        log += "P";
        clock += 60;
    }
    virtual void next_dialog() override{
        log += "D";
    }
    virtual void continue_from_checkpoint() override{
        log += "C";
        clock += 20;
    }
    virtual double seconds() override{
        return clock;
    }
};

class Test_ArceusFight : public UnitTest{
public:
    Test_ArceusFight() : UnitTest("PokemonLA::ArceusFight - a made-up fight"){}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        FightRules rules;
        rules.max_losses = 2;
        rules.max_seconds = 1000;
        rules.dialogs_at_end = 3;
        std::string failures;
        auto check = [&](const std::string& name, const MadeUpFight& game, const std::string& log, bool ok){
            if (game.log != log){
                failures += name + ": " + game.log + "\n";
            }
            if (!ok){
                failures += name + ": wrong result\n";
            }
        };

        {   //  A battle, a throw while it is open, one dialog in between, a
            //  loss, and the dialogs at the end.
            MadeUpFight game;
            game.script[2] = FightEvent::BATTLE;
            game.script[4] = FightEvent::DIALOG;
            game.script[6] = FightEvent::LOST;
            game.script[8] = FightEvent::DIALOG;
            game.script[9] = FightEvent::DIALOG;
            game.script[10] = FightEvent::DIALOG;
            const FightResult result = fight(game, rules);
            check(
                "won", game, "rlrPTlDrlCrlDrDl",
                result.end == FightResult::End::OVER && result.battles == 1 && result.losses == 1 && result.rounds == 10
            );
        }
        {   //  Too many losses.
            MadeUpFight game;
            game.script[0] = FightEvent::LOST;
            game.script[1] = FightEvent::LOST;
            game.script[2] = FightEvent::LOST;
            const FightResult result = fight(game, rules);
            check("lost", game, "rClCr", result.end == FightResult::End::LOSSES && result.losses == 3);
        }
        {   //  A battle right after a battle, and out of time.
            MadeUpFight game;
            game.script[0] = FightEvent::BATTLE;
            game.script[1] = FightEvent::BATTLE;
            rules.max_seconds = 140;
            const FightResult result = fight(game, rules);
            check("time", game, "rPTPTl", result.end == FightResult::End::TIME_UP && result.battles == 2);
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_ArceusFight(UnitTestDatabase& database){
    database.add<Test_ArceusFight>();
}



}
}
}
