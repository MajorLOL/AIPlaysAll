/*  AIPlaysAll Wired Fallback
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Controllers/ControllerDescriptor.h"
#include "Controllers/ControllerSession.h"
#include "NintendoSwitch/Controllers/PABotBase2/NintendoSwitch_PABotBase2_OemController.h"
#include "NintendoSwitch/Controllers/PABotBase2/NintendoSwitch_PABotBase2_WiredController.h"
#include "AIPlaysAll_WiredFallback.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


using Console = WiredFallbackBoard::Console;


//  Waits until the console has said what it does with the board. "greeted": the
//  greeting was seen here, and so everything that the console says after it.
static Console wait_for_answer(WiredFallbackBoard& board, const WiredFallbackTimes& times, bool& greeted){
    greeted = false;
    Console now = board.console();
    WallDuration waited = WallDuration::zero();
    while (now == Console::SILENT && waited < times.greeting){
        greeted = true;
        board.wait_for(times.poll);
        waited += times.poll;
        now = board.console();
    }
    waited = WallDuration::zero();
    while (now == Console::NO_PLAYER && waited < times.answer){
        board.wait_for(times.poll);
        waited += times.poll;
        now = board.console();
    }
    return now;
}

bool run_wired_fallback(WiredFallbackBoard& board, const WiredFallbackTimes& times){
    bool greeted = false;
    Console console = wait_for_answer(board, times, greeted);

    if (console == Console::NO_PLAYER && !greeted){
        board.log(
            "Controller: the console gave the board no player number, and it is not known why. "
            "The board is plugged in again (by itself) to ask the console once more...",
            COLOR_ORANGE
        );
        board.set_type(ControllerType::None);
        try{
            board.wait_for_type();
            board.wait_for(times.unplugged);
        }catch (...){
            board.set_type(ControllerType::NintendoSwitch_WiredProController);
            throw;
        }
        board.set_type(ControllerType::NintendoSwitch_WiredProController);
        board.wait_for_type();
        console = wait_for_answer(board, times, greeted);
    }

    if (console != Console::REFUSED){
        return false;
    }

    board.log(
        "Controller: the Switch refuses the board as a wired Pro Controller, because \"Pro Controller Wired Communication\" "
        "is off in its settings. The program goes on with the type \"NS1: Wired Controller\", which does not need it...",
        COLOR_ORANGE
    );
    board.set_type(ControllerType::NintendoSwitch_WiredController);
    board.wait_for_type();
    for (WallDuration waited = WallDuration::zero();; waited += times.poll){
        if (board.wired_controller_works()){
            board.log("Controller: the Switch takes the board as NS1: Wired Controller.", COLOR_BLUE);
            return true;
        }
        if (waited >= times.connect){
            break;
        }
        board.wait_for(times.poll);
    }

    //  The error of the program for a Switch that refuses the board says what to do.
    board.log("Controller: the Switch does not take the board as NS1: Wired Controller either.", COLOR_RED);
    board.set_type(ControllerType::NintendoSwitch_WiredProController);
    board.wait_for_type();
    return false;
}



namespace{

class SessionBoard final : public WiredFallbackBoard{
public:
    SessionBoard(Logger& logger, CancellableScope& scope, ControllerSession& session)
        : m_logger(logger)
        , m_scope(scope)
        , m_session(session)
    {}

    virtual Console console() override{
        //  (The program has the options locked: nobody else changes the controller.)
        auto* controller = dynamic_cast<NintendoSwitch::PABotBase2_OemController*>(m_session.controller());
        if (controller == nullptr){
            return Console::SILENT;
        }
        const NintendoSwitch::ControllerPlayerNumber player = controller->get_player_number(m_scope);
        if (player != NintendoSwitch::ControllerPlayerNumber::UNKNOWN && player != NintendoSwitch::ControllerPlayerNumber::DISCONNECTED){
            return Console::TAKEN;
        }
        if (controller->usb_refused()){
            return Console::REFUSED;
        }
        return player == NintendoSwitch::ControllerPlayerNumber::DISCONNECTED ? Console::NO_PLAYER : Console::SILENT;
    }
    virtual bool wired_controller_works() override{
        auto* controller = dynamic_cast<NintendoSwitch::PABotBase2_WiredController*>(m_session.controller());
        return controller != nullptr && controller->console_connected();
    }
    virtual void set_type(ControllerType type) override{
        m_type = type;
        m_session.set_controller_of_program(type);
    }
    virtual void wait_for_type() override{
        if (m_type != ControllerType::None){
            m_session.wait_until_connected(m_scope, std::chrono::seconds(10));
            return;
        }
        //  No controller is made. (A board that starts anew when its port opens
        //  is a Pro Controller again by now: it was unplugged all the same.)
        const WallClock start = current_time();
        while (m_session.connection_status() == ControllerConnection::Status::NOT_CONNECTED &&
            current_time() - start < std::chrono::seconds(10)
        ){
            m_scope.wait_for(std::chrono::milliseconds(50));
        }
    }
    virtual void wait_for(WallDuration duration) override{
        m_scope.wait_for(std::chrono::duration_cast<std::chrono::milliseconds>(duration));
    }
    virtual void log(const std::string& text, Color color) override{
        m_logger.log(text, color);
    }

private:
    Logger& m_logger;
    CancellableScope& m_scope;
    ControllerSession& m_session;
    ControllerType m_type = ControllerType::NintendoSwitch_WiredProController;
};

}

void use_wired_controller_if_refused(Logger& logger, CancellableScope& scope, ControllerSession& session){
    if (session.controller_type() != ControllerType::NintendoSwitch_WiredProController){
        return;
    }
    //  Another kind of board or connection, or one that did not connect.
    if (dynamic_cast<NintendoSwitch::PABotBase2_OemController*>(session.controller()) == nullptr || !session.ready()){
        return;
    }
    const std::vector<ControllerType> types = session.available_controllers();
    if (std::find(types.begin(), types.end(), ControllerType::NintendoSwitch_WiredController) == types.end()){
        return;
    }

    try{
        SessionBoard board(logger, scope, session);
        run_wired_fallback(board);
    }catch (...){
        scope.throw_if_cancelled();
        //  The board was lost, for example. The program finds that out itself.
        logger.log("Controller: it is not known whether the console takes the board. The program goes on.", COLOR_RED);
    }
}



//
//  Tests
//

namespace{


using std::chrono::milliseconds;
using std::chrono::seconds;


//  A board in a made-up Switch, with a clock of its own. It does what the log
//  of 27 December 2026 shows.
class TestBoard final : public WiredFallbackBoard{
public:
    //  The Switch.
    bool on = true;
    bool allows_pro = false;            //  "Pro Controller Wired Communication"
    bool turned_on_since = false;       //  the same, but for a board that is plugged in from now on
    bool says_refused = true;
    bool takes_wired_controller = true;
    //  The program is stopped at this time.
    WallDuration stop = std::chrono::hours(1);

    WallDuration time = WallDuration::zero();
    ControllerType type = ControllerType::NintendoSwitch_WiredProController;
    std::string types;      //  that it was given
    std::string logged;

    //  "plugged_in": how long ago, when the program starts. The page with the
    //  board was opened just now, unless "page" says how long ago.
    TestBoard(WallDuration plugged_in, WallDuration page = WallDuration::zero())
        : m_plugged_in(-plugged_in)
        , m_listens(-page)
    {}

    virtual Console console() override{
        if (type != ControllerType::NintendoSwitch_WiredProController || !on || time < greeting()){
            return Console::SILENT;
        }
        if (allows_pro || (turned_on_since && !types.empty())){
            return time < greeting() + milliseconds(400) ? Console::NO_PLAYER : Console::TAKEN;
        }
        //  It says so once.
        const WallDuration refusal = greeting() + milliseconds(60);
        return says_refused && refusal >= m_listens && time >= refusal ? Console::REFUSED : Console::NO_PLAYER;
    }
    virtual bool wired_controller_works() override{
        return type == ControllerType::NintendoSwitch_WiredController && on && takes_wired_controller &&
            time >= m_plugged_in + milliseconds(1500);
    }
    virtual void set_type(ControllerType new_type) override{
        type = new_type;
        types += type == ControllerType::None ? "0"
            : type == ControllerType::NintendoSwitch_WiredProController ? "P"
            : type == ControllerType::NintendoSwitch_WiredController ? "W" : "?";
        m_plugged_in = time;
        m_listens = time;
    }
    virtual void wait_for_type() override{
        wait_for(milliseconds(300));
    }
    virtual void wait_for(WallDuration duration) override{
        time += duration;
        if (time >= stop){
            throw OperationCancelledException();
        }
    }
    virtual void log(const std::string& text, Color) override{
        logged += text + "\n";
    }

private:
    WallDuration greeting() const{ return m_plugged_in + milliseconds(2600); }

    WallDuration m_plugged_in;
    WallDuration m_listens;     //  since when the messages of the board are heard
};

class Test_WiredFallback : public UnitTest{
public:
    Test_WiredFallback()
        : UnitTest("AIPlaysAll::WiredFallback - a Switch that refuses a wired Pro Controller")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string errors;
        const auto check = [&](TestBoard& board, bool changed, const std::string& types, WallDuration at_most, const std::string& what){
            const bool now = run_wired_fallback(board);
            const ControllerType type = changed
                ? ControllerType::NintendoSwitch_WiredController
                : ControllerType::NintendoSwitch_WiredProController;
            if (now != changed || board.type != type || board.types != types){
                errors += what + ": wrong type, or on a wrong way (" + board.types + ").\n";
            }
            if (board.time > at_most){
                errors += what + ": it takes too long (" +
                    std::to_string(std::chrono::duration_cast<milliseconds>(board.time).count()) + " ms).\n";
            }
            if (board.logged.empty() != types.empty()){
                errors += what + ": the log.\n";
            }
        };

        {
            TestBoard board(std::chrono::hours(1));
            board.allows_pro = true;
            check(board, false, "", WallDuration::zero(), "The Switch took the board before");
        }
        {
            TestBoard board(WallDuration::zero());
            board.allows_pro = true;
            check(board, false, "", milliseconds(3100), "The Switch takes a board that was just started");
        }
        {
            TestBoard board(WallDuration::zero());
            check(board, true, "W", seconds(5), "The Switch refuses a board that was just started");
        }
        {
            TestBoard board(std::chrono::minutes(5), std::chrono::minutes(10));
            check(board, true, "W", seconds(2), "The Switch refused the board while the page was open");
        }
        {
            TestBoard board(std::chrono::hours(6));
            check(board, true, "0PW", seconds(10), "The Switch refused the board before the page was open");
        }
        {
            //  The page is opened between the greeting and the refusal.
            TestBoard board(milliseconds(2630));
            check(board, true, "W", seconds(2), "The Switch refuses the board just after the page was opened");
        }
        {
            //  The board stayed in: the Switch does not look at it again by itself.
            TestBoard board(std::chrono::hours(6));
            board.turned_on_since = true;
            check(board, false, "0P", seconds(8), "The setting was turned on after the Switch refused the board");
        }
        {
            TestBoard board(WallDuration::zero());
            board.on = false;
            check(board, false, "", seconds(5), "The Switch is off");
        }
        {
            TestBoard board(std::chrono::hours(6));
            board.says_refused = false;
            check(board, false, "0P", seconds(9), "No player number, and no refusal");
        }
        {
            //  Everything that the Switch said was heard: once more does not help.
            TestBoard board(WallDuration::zero());
            board.says_refused = false;
            check(board, false, "", seconds(5), "No player number, and no refusal, of a board that was just started");
        }
        {
            TestBoard board(WallDuration::zero());
            board.takes_wired_controller = false;
            check(board, false, "WP", seconds(9), "The Switch does not take a NS1: Wired Controller either");
        }

        //  Stopped at any time: never left as "None".
        for (WallDuration stop = milliseconds(100); stop < seconds(10); stop += milliseconds(100)){
            TestBoard board(std::chrono::hours(6));
            board.stop = stop;
            try{
                run_wired_fallback(board);
            }catch (OperationCancelledException&){}
            if (board.type == ControllerType::None){
                errors += "Stopped, and the board is left without a type.\n";
                break;
            }
        }

        if (!errors.empty()){
            return errors;
        }
        return true;
    }
};


}

void add_tests_WiredFallback(UnitTestDatabase& database){
    database.add<Test_WiredFallback>();
}


}
}
