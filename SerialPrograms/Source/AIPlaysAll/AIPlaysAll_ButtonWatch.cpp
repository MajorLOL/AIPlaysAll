/*  AIPlaysAll Button Watch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/PABotBase2/Controllers/PABotBase2_Controller_NS1_OemController.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "Controllers/ControllerDescriptor.h"
#include "Controllers/ControllerOption.h"
#include "Controllers/ControllerSession.h"
#include "Controllers/ControllerTypes.h"
#include "Controllers/NullController.h"
#include "Controllers/PABotBase2/PABotBase2_CommandQueueManager.h"
#include "AIPlaysAll_AutoRestart.h"
#include "AIPlaysAll_ButtonWatch.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


using ButtonProgress = ControllerConnection::ButtonProgress;

const char* const BOARD_LOST_TEXT = "does not answer this computer any more";
const char* const NO_BUTTONS_TEXT = "does not take its buttons";
const char* const NOT_TAKEN_TEXT = "does not take it as a controller";

static std::atomic<bool> NO_BUTTONS(false);

bool console_takes_no_buttons(){
    return NO_BUTTONS.load(std::memory_order_relaxed);
}


static bool is_wireless(ControllerType type){
    switch (type){
    case ControllerType::NintendoSwitch_WirelessProController:
    case ControllerType::NintendoSwitch_WirelessLeftJoycon:
    case ControllerType::NintendoSwitch_WirelessRightJoycon:
    case ControllerType::NintendoSwitch2_WirelessProController:
    case ControllerType::NintendoSwitch2_WirelessLeftJoycon:
    case ControllerType::NintendoSwitch2_WirelessRightJoycon:
        return true;
    default:
        return false;
    }
}

static std::string board_name(const ControllerSession& controller){
    const std::shared_ptr<ControllerDescriptor> descriptor = controller.descriptor();
    return descriptor ? descriptor->display_name() : "";
}

//  Its port as the settings keep it, without the name that a person gave it.
static std::string board_port(const ControllerSession& controller){
    const std::shared_ptr<ControllerDescriptor> descriptor = controller.descriptor();
    const JsonValue json = descriptor ? descriptor->to_json() : JsonValue();
    const std::string* port = json.to_string();
    return port != nullptr ? *port : "";
}

//  "The board (COM4) answers, but the console does not take its buttons"
static std::string no_buttons(const std::string& board){
    return "The board" + (board.empty() ? "" : " (" + board + ")") +
        " answers, but the console " + NO_BUTTONS_TEXT;
}
std::string no_buttons_error(const std::string& board, bool wireless){
    return no_buttons(board) + ".\n\n" + (wireless
        ? "Check that the console is on and that the board is paired with it "
          "(on a Switch: Controllers > Change Grip/Order), and press Start again."
        : "Check that the console is on. Unplug the USB cable between the board and the console (or its dock), "
          "wait 10 seconds, plug it in again and press Start.\n\n"
          "If that does not help, unplug both cables of the board, and plug in the one to this computer first. "
          "On a Switch, Pro Controller Wired Communication has to be on (System Settings > Controllers and Sensors)."
    );
}
std::string not_taken_error(ControllerType type, const std::string& reason){
    return std::string("The console sees the board, but ") + NOT_TAKEN_TEXT + ".\n\n" + (is_wireless(type)
        ? "Check that the board is paired with the console (Controllers > Change Grip/Order), "
          "disconnect all other controllers and press Start again."
        : "On the Switch, turn on Pro Controller Wired Communication (System Settings > Controllers and Sensors). "
          "Then unplug the USB cable between the board and the console (or its dock), wait 10 seconds, "
          "plug it in again and press Start.\n\n"
          "If it is on already, disconnect all other controllers."
    ) + (reason.empty() ? "" : "\n\nThe controller says: " + reason);
}
static std::string seconds_text(WallDuration duration){
    return std::to_string(std::chrono::duration_cast<std::chrono::seconds>(duration).count()) + " seconds";
}
std::string board_lost_error(const std::string& board){
    return "The board" + (board.empty() ? "" : " (" + board + ")") + " " + BOARD_LOST_TEXT + ".\n\n"
        "Its USB cable to this computer came loose, or the board restarted (from too little power, or its reset "
        "button). Check that cable: straight into the computer is better than into a hub. When the light Board "
        "is green again, press Start.";
}



ButtonWatchRules::ButtonWatchRules(const ButtonWatchTimes& times, bool wireless, const ButtonProgress& now)
    : m_times(times)
    , m_stop_after(wireless ? times.stop_wireless : times.stop_wired)
    , m_finished(now.finished)
{}

ButtonWatchRules::Event ButtonWatchRules::poll(WallDuration step, const ButtonProgress& now){
    //  Not more than a second: after the computer slept, the clock says that
    //  the button is hours late.
    step = std::min<WallDuration>(step, std::chrono::seconds(1));

    if (now.silent){
        m_silent += step;
        if (m_stopped || m_silent < m_times.lost){
            return Event::NONE;
        }
        m_stopped = true;
        return Event::LOST;
    }
    m_silent = WallDuration::zero();

    //  A board that does not answer the computer says nothing of the console.
    if (!now.answers){
        return Event::NONE;
    }

    //  (Less than before: the board was connected again.)
    const bool pressed = now.finished > m_finished;
    m_finished = now.finished;
    if (pressed){
        m_worked = true;
        m_over = true;
        const bool logged = m_logged;
        m_logged = false;
        m_sent = false;
        return logged ? Event::AGAIN : Event::NONE;
    }

    //  In time, or nothing to do.
    if (now.overdue < m_times.late){
        return Event::NONE;
    }

    if (m_over){
        m_over = false;
        m_waited = WallDuration::zero();
    }
    m_waited += step;

    if (!m_worked){
        if (m_stopped || m_waited < m_stop_after){
            return Event::NONE;
        }
        m_stopped = true;
        return Event::STOP;
    }
    if (!m_logged && m_waited >= m_times.log){
        m_logged = true;
        return Event::LOG;
    }
    if (!m_sent && m_waited >= m_times.message){
        m_sent = true;
        return Event::MESSAGE;
    }
    return Event::NONE;
}



ButtonWatch::ButtonWatch(
    Logger& logger, CancellableScope& scope,
    const std::vector<const ControllerSession*>& controllers,
    std::function<void(const std::string& message)> send,
    const ButtonWatchTimes& times
)
    : m_logger(logger)
    , m_scope(scope)
    , m_send(std::move(send))
    , m_times(times)
{
    for (const ControllerSession* controller : controllers){
        const bool wireless = is_wireless(controller->controller_type());
        m_boards.push_back(Board{controller, wireless, ButtonWatchRules(m_times, wireless, controller->button_progress())});
    }
    if (m_boards.empty()){
        return;
    }
    m_thread = GlobalThreadPools::unlimited_normal().dispatch_now_blocking([this]{ run(); });
}
ButtonWatch::~ButtonWatch(){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_stopping = true;
    }
    m_cv.notify_all();
    m_thread.wait_and_ignore_exceptions();
    NO_BUTTONS.store(false, std::memory_order_relaxed);
}

void ButtonWatch::run() noexcept{
    try{
        WallClock last = current_time();
        while (true){
            {
                std::unique_lock<Mutex> lg(m_lock);
                if (m_cv.wait_for(lg, m_times.poll, [this]{ return m_stopping; })){
                    return;
                }
            }
            const WallClock now = current_time();
            const WallDuration step = std::max(now - last, WallDuration::zero());
            last = now;

            bool light = false;
            for (Board& board : m_boards){
                const ButtonWatchRules::Event what = board.rules.poll(step, board.controller->button_progress());
                light |= board.rules.light();
                say(board, what);
            }
            NO_BUTTONS.store(light, std::memory_order_relaxed);
        }
    }catch (...){
        m_logger.log("ButtonWatch: stopped by an exception.", COLOR_RED);
    }
}
void ButtonWatch::say(const Board& board, ButtonWatchRules::Event what){
    switch (what){
    case ButtonWatchRules::Event::NONE:
        return;
    case ButtonWatchRules::Event::STOP:
        m_scope.cancel(std::make_exception_ptr(UserSetupError(
            m_logger, no_buttons_error(board_name(*board.controller), board.wireless)
        )));
        return;
    case ButtonWatchRules::Event::LOST:
        note_board_lost(board_port(*board.controller));
        m_scope.cancel(std::make_exception_ptr(UserSetupError(m_logger, board_lost_error(board_name(*board.controller)))));
        return;
    case ButtonWatchRules::Event::LOG:
        m_logger.log(
            no_buttons(board_name(*board.controller)) + " (for " + seconds_text(board.rules.waited()) +
            " now). The program waits for it. Check that the console is on, and its cable to the board.",
            COLOR_RED
        );
        return;
    case ButtonWatchRules::Event::MESSAGE:
        if (m_send){
            m_send(
                no_buttons(board_name(*board.controller)) + ". The program waits for it.\n"
                "Check that the console is on, and its cable to the board."
            );
        }
        return;
    case ButtonWatchRules::Event::AGAIN:
        m_logger.log(
            "The console takes the buttons again, after " + seconds_text(board.rules.waited()) + ". The program goes on.",
            COLOR_BLUE
        );
        return;
    }
}



//
//  Tests
//

namespace{


using std::chrono::milliseconds;
using std::chrono::seconds;


//  The other side of the board's queue: it takes everything.
class TestStream final : public ReliableStreamConnectionPushing{
public:
    virtual void reliable_send_all_or_nothing(Cancellable*, const void*, size_t) override{}
    virtual bool reliable_send_all_or_nothing(Cancellable*, const void*, size_t, WallClock) override{ return true; }
    virtual bool wait_for_pending(WallDuration) override{ return true; }
};

class Test_CommandQueue_Progress : public UnitTest{
public:
    Test_CommandQueue_Progress()
        : UnitTest("PABotBase2::CommandQueueManager::progress - a console that does not listen")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        TestStream stream;
        PABotBase2::MessageLogger message_loggers;
        CancellableHolder<CancellableScope> device(scope);
        PABotBase2::CommandQueueManager queue(logger, device, stream, message_loggers);

        const auto press = [&](uint16_t duration){
            PABotBase2::Message_Command_NS1_OemController_Buttons command{};
            command.message_bytes = sizeof(command);
            command.opcode = PABB2_MESSAGE_CMD_NS1_OEM_CONTROLLER_BUTTONS;
            command.milliseconds = duration;
            return queue.send_command(&scope, command);
        };
        const auto finish = [&](uint8_t id){
            PABotBase2::Message_u32 message{};
            message.message_bytes = sizeof(message);
            message.opcode = PABB2_MESSAGE_OPCODE_CQ_COMMAND_FINISHED;
            message.id = id;
            queue.report_command_finished(message);
        };

        if (queue.progress().finished != 0 || queue.progress().overdue != WallDuration::zero()){
            return "Something to do before the first button.";
        }
        //  A button, and the console does not listen.
        const uint8_t first = press(20);
        scope.wait_for(milliseconds(200));
        if (queue.progress().overdue < milliseconds(100) || queue.progress().finished != 0){
            return "Not late, while nothing was done.";
        }
        //  Another one behind it that takes a minute: which of the two the
        //  board is busy with is not known, so it is in time.
        const uint8_t second = press(60000);
        if (queue.progress().overdue != WallDuration::zero()){
            return "Late before the longest one could be done.";
        }
        //  The console listens: the first one is done, then the other one.
        finish(first);
        if (queue.progress().finished != 1 || queue.progress().overdue != WallDuration::zero()){
            return "Late after the first one was done.";
        }
        finish(second);
        scope.wait_for(milliseconds(50));
        if (queue.progress().finished != 2 || queue.progress().overdue != WallDuration::zero()){
            return "Late with nothing to do.";
        }
        //  The time begins with a new button, not with the last one.
        const uint8_t third = press(60000);
        if (queue.progress().overdue != WallDuration::zero()){
            return "Late right after the press.";
        }
        finish(third);
        //  Late, and then cancelled (Stop): nothing to do. One that was done
        //  just before it still counts.
        const uint8_t fourth = press(0);
        scope.wait_for(milliseconds(50));
        if (queue.progress().overdue < milliseconds(20)){
            return "Not late again.";
        }
        queue.send_cancel();
        if (queue.progress().overdue != WallDuration::zero()){
            return "Late after everything was cancelled.";
        }
        finish(fourth);
        if (queue.progress().finished != 4){
            return "What was done just before the cancel does not count.";
        }
        return true;
    }
};


class Test_ButtonWatch_Rules : public UnitTest{
public:
    Test_ButtonWatch_Rules()
        : UnitTest("AIPlaysAll::ButtonWatch - when to say what")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Event = ButtonWatchRules::Event;
        const ButtonWatchTimes times;
        std::string errors;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                errors += what + "\n";
            }
        };
        const auto at = [](uint64_t finished, WallDuration overdue, bool answers = true){
            ButtonProgress ret;
            ret.answers = answers;
            ret.finished = finished;
            ret.overdue = overdue;
            return ret;
        };
        //  Polls until something is said, at most "limit"; how long that took.
        const auto until = [&](ButtonWatchRules& rules, const ButtonProgress& now, WallDuration limit, Event& event){
            WallDuration time = WallDuration::zero();
            event = Event::NONE;
            while (event == Event::NONE && time < limit){
                time += times.poll;
                event = rules.poll(times.poll, now);
            }
            return time;
        };
        Event event = Event::NONE;

        {
            //  Nothing was done since the start. (The board did things before.)
            ButtonWatchRules rules(times, false, at(7, WallDuration::zero()));
            check(until(rules, at(7, milliseconds(900)), seconds(30), event) == seconds(30) && event == Event::NONE,
                "It is said of a button that is not late.");
            check(until(rules, at(7, seconds(2)), seconds(4), event) == seconds(4) && !rules.light(), "The light after 4 seconds.");
            until(rules, at(7, seconds(2)), seconds(1), event);
            check(rules.light(), "No light after 5 seconds.");
            check(until(rules, at(7, seconds(9)), seconds(60), event) == seconds(10) && event == Event::STOP,
                "The program does not stop after 15 seconds.");
            check(until(rules, at(7, seconds(30)), seconds(300), event) == seconds(300), "It is said twice.");
        }
        {
            //  A wireless controller: a minute.
            ButtonWatchRules rules(times, true, at(0, WallDuration::zero()));
            check(until(rules, at(0, seconds(2)), seconds(300), event) == seconds(60) && event == Event::STOP,
                "Wireless: the program does not stop after a minute.");
        }
        {
            //  It works, the cable is out for two minutes, and it works again.
            ButtonWatchRules rules(times, false, at(0, WallDuration::zero()));
            for (uint64_t c = 1; c < 100; c++){
                check(rules.poll(times.poll, at(c, WallDuration::zero())) == Event::NONE, "Something is said while it works.");
            }
            check(until(rules, at(99, seconds(2)), seconds(300), event) == seconds(15) && event == Event::LOG, "No line in the log.");
            //  A program that cancels its buttons and presses new ones: they are not late yet, but nothing was done.
            check(until(rules, at(99, WallDuration::zero()), seconds(5), event) == seconds(5) && rules.light(), "It is over too early.");
            check(until(rules, at(99, seconds(2)), seconds(300), event) == seconds(45) && event == Event::MESSAGE, "No message.");
            check(until(rules, at(99, seconds(2)), seconds(60), event) == seconds(60), "A second message.");
            check(rules.poll(times.poll, at(100, WallDuration::zero())) == Event::AGAIN && rules.waited() == seconds(120) && !rules.light(),
                "It is not said that it works again.");
            check(rules.poll(times.poll, at(101, WallDuration::zero())) == Event::NONE, "It is said twice that it works again.");
            //  And once more, for a short time.
            check(until(rules, at(101, seconds(2)), seconds(10), event) == seconds(10) && rules.light(), "No light the second time.");
            check(rules.poll(times.poll, at(102, WallDuration::zero())) == Event::NONE && !rules.light(), "A short one is in the log.");
        }
        {
            //  The board does not answer the computer: not the console's fault.
            ButtonWatchRules rules(times, false, at(0, WallDuration::zero()));
            check(until(rules, at(0, seconds(2), false), seconds(300), event) == seconds(300), "The board itself is silent.");
        }
        {
            //  It confirms nothing any more either: its cable to the computer is out.
            ButtonProgress lost = at(8, seconds(2), false);
            lost.silent = true;
            ButtonWatchRules rules(times, false, at(7, WallDuration::zero()));
            check(until(rules, lost, seconds(11), event) == seconds(11) && event == Event::NONE, "The program stops at once.");
            check(rules.poll(times.poll, at(8, WallDuration::zero())) == Event::NONE, "It was there all the time.");
            check(until(rules, lost, seconds(300), event) == seconds(12) && event == Event::LOST && !rules.light(),
                "The program does not stop without its board.");
            check(until(rules, lost, seconds(300), event) == seconds(300), "It stops twice.");
        }
        {
            //  The board is connected again while the program runs: it counts from zero.
            ButtonWatchRules rules(times, false, at(7, WallDuration::zero()));
            check(until(rules, at(0, seconds(2)), seconds(60), event) == seconds(15) && event == Event::STOP, "A new connection counts as a button.");
        }
        {
            //  The computer slept for 8 hours.
            ButtonWatchRules rules(times, false, at(0, WallDuration::zero()));
            check(rules.poll(std::chrono::hours(8), at(0, std::chrono::hours(8))) == Event::NONE && !rules.light(), "The computer slept.");
            ButtonProgress lost = at(0, WallDuration::zero(), false);
            lost.silent = true;
            check(rules.poll(std::chrono::hours(8), lost) == Event::NONE, "The computer slept, and the board has to wake up too.");
        }

        check(no_buttons_error("COM4", false).find("The board (COM4) answers, but the console does not take its buttons.") == 0,
            "The first line of the error.");
        check(no_buttons_error("", true).find("The board answers, but") == 0, "The error without a name.");
        check(board_lost_error("COM4").find("The board (COM4) does not answer this computer any more.\n") == 0,
            "The first line of the error of a lost board.");
        if (!errors.empty()){
            return errors;
        }
        return true;
    }
};


//  A board that says what the test wants.
class TestBoard final : public ControllerConnection{
public:
    TestBoard(
        std::shared_ptr<std::atomic<uint64_t>> finished,
        std::shared_ptr<std::atomic<bool>> listens,
        std::shared_ptr<std::atomic<bool>> lost
    )
        : m_finished(std::move(finished))
        , m_listens(std::move(listens))
        , m_lost(std::move(lost))
    {
        m_current_controller.store(ControllerType::NintendoSwitch_WiredProController);
        declare_ready();
    }
    virtual ButtonProgress button_progress() const override{
        ButtonProgress ret;
        ret.silent = m_lost->load();
        ret.answers = !ret.silent;
        ret.finished = m_finished->load();
        ret.overdue = m_listens->load() ? WallDuration::zero() : seconds(5);
        return ret;
    }
private:
    const std::shared_ptr<std::atomic<uint64_t>> m_finished;
    const std::shared_ptr<std::atomic<bool>> m_listens;
    const std::shared_ptr<std::atomic<bool>> m_lost;
};
class TestDescriptor final : public UiState<TestDescriptor, ControllerDescriptor>{
public:
    TestDescriptor()
        : UiState<TestDescriptor, ControllerDescriptor>(ControllerInterface::TcpSysbotBase)
    {}
    virtual bool operator==(const ControllerDescriptor& x) const override{ return this == &x; }
    virtual std::string display_name() const override{ return "COM4"; }
    virtual JsonValue to_json() const override{ return JsonValue("COM4"); }
    virtual void load_json(const JsonValue&) override{}
    virtual std::unique_ptr<ControllerConnection> open_connection(Logger&) const override{
        return std::make_unique<TestBoard>(finished, listens, lost);
    }
    virtual std::unique_ptr<AbstractController> make_controller(
        Logger& logger, ControllerConnection&, ControllerType
    ) const override{
        return std::make_unique<NullController>(logger);
    }

    const std::shared_ptr<std::atomic<uint64_t>> finished = std::make_shared<std::atomic<uint64_t>>(3);
    const std::shared_ptr<std::atomic<bool>> listens = std::make_shared<std::atomic<bool>>(false);
    const std::shared_ptr<std::atomic<bool>> lost = std::make_shared<std::atomic<bool>>(false);
};

class Test_ButtonWatch : public UnitTest{
public:
    Test_ButtonWatch()
        : UnitTest("AIPlaysAll::ButtonWatch - a program on a console that does not listen")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        ButtonWatchTimes times;
        times.poll = milliseconds(10);
        times.light = milliseconds(100);
        times.stop_wired = milliseconds(300);
        times.log = milliseconds(300);
        times.message = milliseconds(400);
        times.lost = milliseconds(300);

        std::atomic<int> messages(0);
        const auto send = [&](const std::string& message){
            if (message.find("The board (COM4) answers, but the console does not take its buttons.") == 0){
                messages++;
            }
        };
        const auto wait_for = [&](const std::function<bool()>& what){
            const WallClock start = current_time();
            while (!what() && current_time() - start < seconds(10)){
                scope.wait_for(milliseconds(5));
            }
            return what();
        };

        const std::shared_ptr<TestDescriptor> board = std::make_shared<TestDescriptor>();
        ControllerOption option(true);
        option.set_descriptor(board);
        ControllerSession session(logger, option, std::nullopt);
        if (session.button_progress().finished != 3){
            return "The session does not ask its board.";
        }

        {
            //  From the start: the program stops with the error.
            CancellableHolder<CancellableScope> program(scope);
            ButtonWatch watch(logger, program, {&session}, send, times);
            if (!wait_for([&]{ return program.cancelled(); })){
                return "The program did not stop.";
            }
            try{
                program.throw_if_cancelled();
                return "The program stopped without an error.";
            }catch (UserSetupError& e){
                if (e.message() != no_buttons_error("COM4", false)){
                    return "Another error: " + e.message();
                }
            }
            if (!wait_for([]{ return console_takes_no_buttons(); })){
                return "The light stayed green.";
            }
        }
        if (console_takes_no_buttons()){
            return "The light is not green without a program.";
        }
        {
            //  A button was done: the program waits, sends one message, and goes on.
            //  (A slow computer: not stopped before that button is seen.)
            times.stop_wired = std::chrono::hours(1);
            CancellableHolder<CancellableScope> program(scope);
            ButtonWatch watch(logger, program, {&session}, send, times);
            board->finished->fetch_add(1);
            if (!wait_for([&]{ return messages.load() == 1; })){
                return "No message.";
            }
            if (!console_takes_no_buttons()){
                return "The light stayed green, the second time.";
            }
            board->listens->store(true);
            board->finished->fetch_add(1);
            if (!wait_for([]{ return !console_takes_no_buttons(); })){
                return "The light does not get green again.";
            }
            scope.wait_for(milliseconds(200));
            if (program.cancelled() || messages.load() != 1){
                return "The program stopped, or sent more messages.";
            }
        }
        {
            //  The watch ends at once with the program.
            const WallClock start = current_time();
            {
                CancellableHolder<CancellableScope> program(scope);
                ButtonWatch watch(logger, program, {&session}, send);
                ButtonWatch no_boards(logger, program, {}, send);
            }
            if (current_time() - start > seconds(5)){
                return "The watch did not end with the program.";
            }
        }
        {
            //  The board comes loose from the computer: the program stops, and
            //  a program that may start again does so when COM4 is back.
            allow_restart(true);
            CancellableHolder<CancellableScope> program(scope);
            ButtonWatch watch(logger, program, {&session}, send, times);
            board->lost->store(true);
            if (!wait_for([&]{ return program.cancelled(); })){
                return "The program did not stop without its board.";
            }
            try{
                program.throw_if_cancelled();
                return "The program stopped without an error, without its board.";
            }catch (UserSetupError& e){
                if (e.message() != board_lost_error("COM4")){
                    return "Another error without its board: " + e.message();
                }
            }
        }
        const RestartDecision next = note_program_end("Test", RunEnd::OTHER_ERROR);
        cancel_restart();
        if (!next.restart || next.board != "COM4"){
            return "It does not start again when COM4 is back: " + next.why;
        }
        allow_restart(true);
        const RestartDecision other = note_program_end("Test", RunEnd::OTHER_ERROR);
        cancel_restart();
        if (other.restart || !other.board.empty()){
            return "The next error is taken for a lost board too.";
        }
        return true;
    }
};


}


void add_tests_ButtonWatch(UnitTestDatabase& database){
    database.add<Test_CommandQueue_Progress>();
    database.add<Test_ButtonWatch_Rules>();
    database.add<Test_ButtonWatch>();
}


}
}
