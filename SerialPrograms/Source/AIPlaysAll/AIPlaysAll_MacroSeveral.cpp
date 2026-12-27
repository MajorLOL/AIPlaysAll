/*  AIPlaysAll Macro on Several Switches
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <exception>
#include <mutex>
#include <string>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "Controllers/ControllerSession.h"
#include "Controllers/ControllerTypeStrings.h"
#include "GameConsole/Framework/ConsoleSystemSession.h"
#include "AIPlaysAll_Macro.h"
#include "AIPlaysAll_MacroSeveral.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;



void play_rounds_together(
    CancellableScope& scope, size_t consoles,
    const std::function<bool(CancellableScope& scope, size_t console)>& play,
    const std::function<bool(size_t rounds, size_t still_playing)>& another
){
    //  Time for the threads to get ready: they may not wait for each other
    //  (ThreadPool::run_in_parallel()), so they all wait for the same moment.
    //  The first time the threads may still have to be made.
    const std::chrono::milliseconds FIRST_LEAD(50);
    const std::chrono::milliseconds LEAD(5);

    std::vector<size_t> playing;
    for (size_t c = 0; c < consoles; c++){
        playing.emplace_back(c);
    }

    for (size_t rounds = 0; !playing.empty(); rounds++){
        scope.throw_if_cancelled();

        CancellableHolder<CancellableScope> round(scope);
        Mutex lock;
        std::exception_ptr error;
        std::vector<size_t> go_on;

        const WallClock start = current_time() + (rounds == 0 ? FIRST_LEAD : LEAD);
        GlobalThreadPools::unlimited_realtime().run_in_parallel(
            [&](size_t index){
                try{
                    round.wait_until(start);
                    if (play(round, playing[index])){
                        std::lock_guard<Mutex> lg(lock);
                        go_on.emplace_back(playing[index]);
                    }
                }catch (...){
                    //  The first one: what the others then say is that they were
                    //  cancelled.
                    const std::exception_ptr reason = std::current_exception();
                    {
                        std::lock_guard<Mutex> lg(lock);
                        if (error == nullptr){
                            error = reason;
                        }
                    }
                    round.cancel(reason);
                }
            },
            0, playing.size(), 1
        );
        if (error != nullptr){
            std::rethrow_exception(error);
        }
        playing = std::move(go_on);
        if (!another(rounds + 1, playing.size())){
            break;
        }
    }
}



MacroSeveral_Descriptor::MacroSeveral_Descriptor()
    : MultiSwitchProgramDescriptor(
        "NintendoSwitch:MacroSeveral",
        "Nintendo Switch", "Macro on Several Switches",
        "",
        "Plays the same macro on 2 to 4 consoles at the same time.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        //  The video only for the steps with pictures.
        FeedbackType::OPTIONAL_,
        AllowCommandsWhenRunning::DISABLE_COMMANDS,
        2, 4, 2
    )
{}

struct MacroSeveral_Descriptor::Stats : public StatsTracker{
    Stats()
        : loops(m_stats["Rounds"])
        , steps(m_stats["Steps"])
    {
        m_display_order.emplace_back("Rounds");
        m_display_order.emplace_back("Steps");
    }

    std::atomic<uint64_t>& loops;
    //  Of all the consoles together.
    std::atomic<uint64_t>& steps;
};
std::unique_ptr<StatsTracker> MacroSeveral_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


MacroSeveral::~MacroSeveral(){
    MODE.remove_listener(*this);
}
MacroSeveral::MacroSeveral()
    : HOW_TO(
        "Plays the same steps on every console of this page (experimental). Each round starts on all of them at the "
        "same moment, and the next one waits until all are done. Each console needs a board of its own.<br><br>"
        "<b>Play</b> plays a macro that you recorded with the program Macro (in the list Other Games) on one "
        "console. "
        "<b>Play the list</b> plays steps you type in below. "
        "<b>Play the steps with pictures</b> plays several macros and looks at the screen between them. The pictures "
        "come from the program Macro too. Every console is judged by its own picture: one that is done, or that "
        "does not show what it should, stops while the others go on.<br><br>"
        "Games drift apart by themselves: loading times and random events are not the same on two consoles. Leave "
        "room for that with longer waits, or wait for a picture."
    )
    , MODE(
        "<b>What to do:</b>",
        {
            {Mode::PLAY,        "play",         "Play"},
            {Mode::PLAY_LIST,   "play-list",    "Play the list"},
            {Mode::PLAY_STEPS,  "play-steps",   "Play the steps with pictures"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Mode::PLAY
    )
    , NAME(
        false,
        "<b>Name of the macro:</b><br>The name you gave it in the program Macro.",
        LockMode::LOCK_WHILE_RUNNING,
        "My macro",
        "My macro"
    )
    , LOOPS(
        "<b>Rounds to play:</b><br>0: until you press Stop.",
        LockMode::UNLOCK_WHILE_RUNNING,
        1, 0
    )
    , PAUSE_MS(
        "<b>Pause between two rounds (ms):</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        0, 0, 600000
    )
    , SPEED(
        "<b>Speed (%):</b><br>100: as recorded. 200: twice as fast.",
        LockMode::LOCK_WHILE_RUNNING,
        100, 10, 1000
    )
    , DIFFERENCE(
        "<b>The screen looks like the picture when at most this part of it differs (%):</b><br>"
        "Two capture cards do not show the same colors: allow a little more for the consoles that you did not save "
        "the picture with.",
        LockMode::LOCK_WHILE_RUNNING,
        10, 0, 100
    )
    , LIST(
        "List of steps:",
        {
            ControllerClass::NintendoSwitch_ProController,
            ControllerClass::NintendoSwitch_LeftJoycon,
            ControllerClass::NintendoSwitch_RightJoycon,
        }
    )
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(HOW_TO);
    PA_ADD_OPTION(MODE);
    PA_ADD_OPTION(NAME);
    PA_ADD_OPTION(LOOPS);
    PA_ADD_OPTION(PAUSE_MS);
    PA_ADD_OPTION(SPEED);
    PA_ADD_OPTION(DIFFERENCE);
    PA_ADD_OPTION(STEPS);
    PA_ADD_OPTION(LIST);
    PA_ADD_OPTION(NOTIFICATIONS);

    MacroSeveral::on_config_value_changed(this);
    MODE.add_listener(*this);
}

void MacroSeveral::on_config_value_changed(void*){
    const Mode mode = MODE;
    const auto show = [](ConfigOption& option, bool shown){
        option.set_visibility(shown ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    };
    show(NAME, mode == Mode::PLAY);
    show(SPEED, mode != Mode::PLAY_LIST);
    show(DIFFERENCE, mode == Mode::PLAY_STEPS);
    show(STEPS, mode == Mode::PLAY_STEPS);
    show(LIST, mode == Mode::PLAY_LIST);
}


namespace{

std::string console_name(const ConsoleHandle& console){
    return "Console " + std::to_string(console.index());
}

//  The list as it is now. Of all the consoles the same one: it can be edited
//  while it plays.
std::unique_ptr<ControllerCommandTable> list_now(const ControllerCommandTables& list){
    const JsonValue json = list.to_json();
    const JsonValue& table = json.to_object_throw().get_value_throw("m_table");
    std::unique_ptr<ControllerCommandTable> ret = std::make_unique<ControllerCommandTable>(
        ControllerClass::NintendoSwitch_ProController, "", LockMode::LOCK_WHILE_RUNNING
    );
    //  With the kind of controller it is for.
    ret->load_json(table);
    return ret;
}

}


void MacroSeveral::start_program_feedback_check(
    const GameConsole::MultiConsoleProgramDescriptor& descriptor,
    size_t console_index, VideoStream& stream
){
    if (MODE == Mode::PLAY_STEPS){
        MultiSwitchProgramInstance::start_program_feedback_check(descriptor, console_index, stream);
    }
}

void MacroSeveral::program(MultiSwitchProgramEnvironment& env, CancellableScope& scope){
    //  Before the first press on any of them.
    for (size_t c = 0; c < env.consoles(); c++){
        ConsoleHandle& console = env.console(c);
        if (console.controller().controller_class() == ControllerClass::None){
            const std::string why = console.system_session().controller(0).why_no_controller();
            throw UserSetupError(
                console.logger(),
                console_name(console) + " has no controller, so nothing was played." + (why.empty() ? "" : "\n\n" + why)
            );
        }
    }

    switch ((Mode)MODE){
    case Mode::PLAY:
        play(env, scope);
        break;
    case Mode::PLAY_LIST:
        play_list(env, scope);
        break;
    case Mode::PLAY_STEPS:
        play_with_pictures(env, scope);
        break;
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}


void MacroSeveral::play_rounds(MultiSwitchProgramEnvironment& env, CancellableScope& scope, const Round& round){
    MacroSeveral_Descriptor::Stats& stats = env.current_stats<MacroSeveral_Descriptor::Stats>();
    play_rounds_together(
        scope, env.consoles(),
        [&](CancellableScope& one, size_t c){
            ConsoleHandle& console = env.console(c);
            //  The error says which console it is about. Not when that is another
            //  one, or Stop.
            const std::string name = console_name(console) + ": ";
            const std::string gone = name + "the connection with its board is gone, so all the consoles stopped.";
            try{
                AbstractControllerContext context(one, console.controller());
                const bool go_on = round(console, context);
                //  Nothing stays pressed between two rounds.
                release_macro(context, std::chrono::milliseconds(1));
                context.wait_for_all_requests();
                return go_on;
            }catch (OperationCancelledException&){
                //  A connection that ends cancels its own commands.
                if (one.cancelled()){
                    throw;
                }
                throw InvalidConnectionStateException(gone);
            }catch (InvalidConnectionStateException& e){
                if (one.cancelled()){
                    throw;
                }
                throw InvalidConnectionStateException(gone + (e.message().empty() ? "" : "\n\n" + e.message()));
            }catch (UserSetupError& e){
                if (one.cancelled()){
                    throw;
                }
                throw UserSetupError(console.logger(), name + e.message());
            }
        },
        [&](size_t rounds, size_t still_playing){
            stats.loops++;
            env.update_stats();
            if (still_playing == 0 || (LOOPS != 0 && rounds >= LOOPS)){
                return false;
            }
            scope.wait_for(std::chrono::milliseconds((uint32_t)PAUSE_MS));
            return true;
        }
    );
}


void MacroSeveral::play(MultiSwitchProgramEnvironment& env, CancellableScope& scope){
    //  One for each: it says if it was recorded with that console's kind of
    //  controller.
    std::vector<JsonValue> macros;
    for (size_t c = 0; c < env.consoles(); c++){
        ConsoleHandle& console = env.console(c);
        try{
            macros.emplace_back(load_macro(console.logger(), console.controller(), NAME));
        }catch (UserSetupError& e){
            throw UserSetupError(env.logger(), console_name(console) + ": " + e.message());
        }
    }
    const uint32_t speed = SPEED;
    env.log(
        "Playing \"" + std::string(NAME) + "\" on " + std::to_string(env.consoles()) + " consoles, speed " +
        std::to_string(speed) + "%.",
        COLOR_BLUE
    );
    MacroSeveral_Descriptor::Stats& stats = env.current_stats<MacroSeveral_Descriptor::Stats>();
    play_rounds(env, scope, [&](ConsoleHandle& console, AbstractControllerContext& context){
        stats.steps += play_macro(context, macros[console.index()], speed);
        return true;
    });
}


void MacroSeveral::play_list(MultiSwitchProgramEnvironment& env, CancellableScope& scope){
    std::unique_ptr<ControllerCommandTable> list = list_now(LIST);
    if (list->current_rows() == 0){
        throw UserSetupError(env.logger(), "The list of steps is empty.");
    }
    for (size_t c = 0; c < env.consoles(); c++){
        ConsoleHandle& console = env.console(c);
        const ControllerClass type = console.controller().controller_class();
        if (type != list->type()){
            throw UserSetupError(
                console.logger(),
                "The list of steps is for another kind of controller (" +
                CONTROLLER_CLASS_STRINGS().get_string(list->type()) + ") than " + console_name(console) + " has (" +
                CONTROLLER_CLASS_STRINGS().get_string(type) + "): give every console the same kind."
            );
        }
    }
    env.log("Playing the list of steps on " + std::to_string(env.consoles()) + " consoles.", COLOR_BLUE);

    MacroSeveral_Descriptor::Stats& stats = env.current_stats<MacroSeveral_Descriptor::Stats>();
    play_rounds(env, scope, [&](ConsoleHandle&, AbstractControllerContext& context){
        stats.steps += list->run(context, context.controller());
        return true;
    });
}


void MacroSeveral::play_with_pictures(MultiSwitchProgramEnvironment& env, CancellableScope& scope){
    const std::vector<MacroStep> steps = STEPS.steps();
    const std::string problem = macro_steps_problem(steps);
    if (!problem.empty()){
        throw UserSetupError(
            env.logger(),
            problem + "\n\nMacros and pictures are saved with the program Macro, in the list Other Games."
        );
    }

    const uint32_t speed = SPEED;
    std::vector<std::unique_ptr<MacroStepsPlayer>> players;
    for (size_t c = 0; c < env.consoles(); c++){
        ConsoleHandle& console = env.console(c);
        try{
            players.emplace_back(std::make_unique<MacroStepsPlayer>(
                console.logger(), console, console.controller(),
                steps, speed, DIFFERENCE / 100.0, macro_picture_delay(ClaudePlays::GameId::OTHER_GAMES)
            ));
        }catch (UserSetupError& e){
            //  Which console it is about.
            throw UserSetupError(env.logger(), console_name(console) + ": " + e.message());
        }
    }
    env.log(
        "Playing the steps with pictures on " + std::to_string(env.consoles()) + " consoles (rows: " +
        std::to_string(steps.size()) + ", macros: " + std::to_string(players[0]->macros()) + ", pictures: " +
        std::to_string(players[0]->pictures()) + "), speed " + std::to_string(speed) + "%.",
        COLOR_BLUE
    );

    MacroSeveral_Descriptor::Stats& stats = env.current_stats<MacroSeveral_Descriptor::Stats>();
    const std::function<void(uint64_t)> count_steps = [&](uint64_t played){
        stats.steps += played;
        env.update_stats();
    };
    Mutex failed_lock;
    std::string failed;
    play_rounds(env, scope, [&](ConsoleHandle& console, AbstractControllerContext& context){
        std::string why;
        switch (players[console.index()]->play(context, count_steps, why)){
        case MacroStepsEnd::ROUND_OVER:
            return true;
        case MacroStepsEnd::STOP_SEEN:
            console.log(why + " This console is done.", COLOR_BLUE);
            console.overlay().add_log("Done: the picture of \"Stop\" is on the screen", COLOR_GREEN);
            return false;
        case MacroStepsEnd::NOT_SEEN:{
            const std::string message = console_name(console) + ": " + why;
            console.log(message + " This console stops.", COLOR_RED);
            console.overlay().add_log("Stopped: a picture did not come", COLOR_RED);
            const VideoSnapshot snapshot = console.video().snapshot();
            send_program_recoverable_error_notification(
                env, NOTIFICATION_ERROR_RECOVERABLE,
                message + " This console stops, the others go on.",
                snapshot ? ImageViewRGB32(*snapshot.frame) : ImageViewRGB32()
            );
            std::lock_guard<Mutex> lg(failed_lock);
            failed += message + "\n";
            return false;
        }
        }
        return false;
    });
    if (!failed.empty()){
        throw OperationFailedException(
            ErrorReportMode::NO_ERROR_REPORT,
            failed + "At most " + std::to_string(DIFFERENCE) +
            "% may differ: raise it if this was the right screen, or give the step more seconds."
        );
    }
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

class Test_MacroSeveral : public UnitTest{
    //  A build server can be so busy that a thread starts a second late: what the
    //  tests need of each other they wait for, and not for a time that is enough.
    static void wait_for(CancellableScope& scope, Mutex& lock, const std::function<bool()>& ready){
        const WallClock until = current_time() + std::chrono::seconds(30);
        while (current_time() < until){
            {
                std::lock_guard<Mutex> lg(lock);
                if (ready()){
                    return;
                }
            }
            scope.wait_for(std::chrono::milliseconds(1));
        }
    }

public:
    Test_MacroSeveral()
        : UnitTest("AIPlaysAll::MacroSeveral - rounds on several consoles")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        {
            //  Four consoles, of which one is much slower, and one that is done
            //  after its second round.
            Mutex lock;
            std::vector<size_t> played(4);
            size_t busy = 0;
            size_t most_busy = 0;
            size_t between = 0;
            std::string still;
            bool overlap = false;
            play_rounds_together(
                scope, 4,
                [&](CancellableScope& one, size_t c){
                    {
                        std::lock_guard<Mutex> lg(lock);
                        busy++;
                        most_busy = std::max(most_busy, busy);
                        overlap |= played[c] != between;
                        played[c]++;
                    }
                    wait_for(one, lock, [&]{ return most_busy == 4; });
                    one.wait_for(std::chrono::milliseconds(c == 1 ? 60 : 20));
                    std::lock_guard<Mutex> lg(lock);
                    busy--;
                    return c != 2 || played[c] < 2;
                },
                [&](size_t rounds, size_t still_playing){
                    std::lock_guard<Mutex> lg(lock);
                    overlap |= busy != 0;
                    between = rounds;
                    still += std::to_string(still_playing);
                    return rounds < 3;
                }
            );
            check(played == std::vector<size_t>({3, 3, 2, 3}), "the rounds of each console");
            check(still == "433", "how many still take part: " + still);
            check(most_busy == 4, "all of them at the same time");
            check(!overlap, "a round starts when all are done with the one before it");
        }
        {
            //  All of them are done: no more rounds.
            size_t rounds_played = 0;
            play_rounds_together(
                scope, 2,
                [](CancellableScope&, size_t){ return false; },
                [&](size_t rounds, size_t still_playing){
                    rounds_played = rounds;
                    return still_playing == 0;
                }
            );
            check(rounds_played == 1, "nobody left to play");
        }
        {
            //  An error of one: the others do not play on, and it is that error
            //  that is thrown, whichever console it is.
            for (size_t bad = 0; bad < 3; bad++){
                size_t playing = 0;
                size_t cancelled = 0;
                Mutex lock;
                std::string message;
                const WallClock start = current_time();
                try{
                    play_rounds_together(
                        scope, 3,
                        [&](CancellableScope& one, size_t c){
                            if (c == bad){
                                wait_for(one, lock, [&]{ return playing == 2; });
                                throw InvalidConnectionStateException("board " + std::to_string(c));
                            }
                            {
                                std::lock_guard<Mutex> lg(lock);
                                playing++;
                            }
                            try{
                                one.wait_for(std::chrono::seconds(60));
                            }catch (...){
                                std::lock_guard<Mutex> lg(lock);
                                cancelled++;
                                throw;
                            }
                            return true;
                        },
                        [](size_t, size_t){ return true; }
                    );
                }catch (InvalidConnectionStateException& e){
                    message = e.message();
                }
                check(message == "board " + std::to_string(bad), "the error of the board: " + message);
                check(cancelled == 2, "the others were cancelled");
                check(current_time() - start < std::chrono::seconds(30), "at once");
            }
        }
        {
            //  Stop.
            CancellableHolder<CancellableScope> program(scope);
            size_t rounds_played = 0;
            bool stopped = false;
            try{
                play_rounds_together(
                    program, 2,
                    [&](CancellableScope& one, size_t c){
                        if (c == 0){
                            program.cancel(std::make_exception_ptr(ProgramCancelledException()));
                        }
                        one.wait_for(std::chrono::seconds(60));
                        return true;
                    },
                    [&](size_t rounds, size_t){
                        rounds_played = rounds;
                        return true;
                    }
                );
            }catch (ProgramCancelledException&){
                stopped = true;
            }
            check(stopped && rounds_played == 0, "Stop");
        }

        {
            //  The list of the page, as each console gets it.
            ControllerCommandTables list(
                "",
                {ControllerClass::NintendoSwitch_ProController, ControllerClass::NintendoSwitch_LeftJoycon}
            );
            JsonValue json = list.to_json();
            JsonObject row;
            row["ms"] = "80 ms";
            JsonArray rows;
            rows.push_back(row.clone());
            rows.push_back(std::move(row));
            JsonObject table;
            table["ControllerClass"] = CONTROLLER_CLASS_STRINGS().get_string(ControllerClass::NintendoSwitch_LeftJoycon);
            table["Schedule"] = std::move(rows);
            json.to_object_throw()["m_type"] = CONTROLLER_CLASS_STRINGS().get_string(ControllerClass::NintendoSwitch_LeftJoycon);
            json.to_object_throw()["m_table"] = std::move(table);
            list.load_json(json);
            const std::unique_ptr<ControllerCommandTable> now = list_now(list);
            check(now->type() == ControllerClass::NintendoSwitch_LeftJoycon, "the kind of controller of the list");
            check(now->current_rows() == 2, "the rows of the list: " + std::to_string(now->current_rows()));
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_MacroSeveral(UnitTestDatabase& database){
    database.add<Test_MacroSeveral>();
}


}
}
