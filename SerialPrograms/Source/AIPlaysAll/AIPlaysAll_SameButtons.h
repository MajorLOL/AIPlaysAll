/*  AIPlaysAll Same Buttons: one keyboard plays several consoles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The switch "Same buttons on every console" of the page Multi-Console Viewer
 *  (the list Nintendo Switch). Pokemon Automation gives the keyboard and the
 *  gamepad of this computer to the one console that has the focus. With the
 *  switch on, the other consoles of the page get the same input at the same
 *  moment.
 *
 *  How it goes: the console with the focus says what input it is about to send
 *  (ConsoleSystemSession::Listener::on_controller_input()), and InputFanOut
 *  hands a copy to each of the others. Every console has a thread of its own,
 *  so a board that hangs does not hold up the rest.
 *
 *  Nothing stays pressed: when the console loses the focus, when the switch
 *  goes off and when the page closes, or gets another number of consoles,
 *  whatever the others still hold is let go. (And as always, a press that is
 *  not repeated ends by itself on the board after 2 seconds.)
 *
 *  A console without a controller is left out. The page says which ones take
 *  part.
 *
 *  Experimental: tried with made-up boards only.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SameButtons_H
#define PokemonAutomation_AIPlaysAll_SameButtons_H

#include <stddef.h>
#include <atomic>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Options/BatchOption.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "ControllerInput/ControllerInput.h"
#include "GameConsole/Framework/MultiConsoleSystemSession.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  A copy of what is held. Null: a kind of input that is not known here.
//  Shared, because that one knows what it has to delete: a ControllerInputState
//  has no virtual destructor.
std::shared_ptr<ControllerInputState> copy_input(const ControllerInputState& state);


//  Hands the input of the player that is played to all the others.
class InputFanOut{
public:
    //  One that gets the input. The two calls come from a thread of its own,
    //  one at a time and in the order of the input.
    struct Receiver{
        virtual ~Receiver() = default;
        //  What is held from now on. Nothing (neutral) is a release.
        virtual void take(const ControllerInputState& state) = 0;
        //  Let go of everything.
        virtual void let_go() = 0;
    };

public:
    //  Lets go of everything, and waits until the receivers did.
    ~InputFanOut();
    //  The receivers must live longer than this.
    explicit InputFanOut(const std::vector<Receiver*>& receivers);

    bool on() const{
        return m_on.load(std::memory_order_acquire);
    }
    //  Off: the others let go of what they hold.
    void set_on(bool on);

    //  Which one the user plays. Input of one that does not have the focus is
    //  not handed on, so nothing can be pressed after the focus is gone.
    void focus_in(size_t index);
    void focus_out(size_t index);
    bool has_focus(size_t index) const;

    //  "from" is about to get this input.
    void input(size_t from, const ControllerInputState& state);


private:
    struct Line{
        Receiver* receiver = nullptr;
        ConditionVariable cv;
        //  Null: let go.
        std::deque<std::shared_ptr<ControllerInputState>> waiting;
        bool focus = false;
        //  The last one that was put in line has something pressed.
        bool holds = false;
        AsyncTask thread;
    };

    //  Both under "m_lock".
    void put(Line& line, std::shared_ptr<ControllerInputState> state);
    void let_go();

    void run(Line& line);

private:
    std::atomic<bool> m_on;
    mutable Mutex m_lock;
    bool m_stopping = false;
    std::vector<std::unique_ptr<Line>> m_lines;
};


//  The consoles of a page with more than one, and the input that goes to all.
class SameButtons final : private GameConsole::MultiConsoleSystemSession::Listener{
public:
    //  What the page says about a console.
    struct ConsoleState{
        size_t number = 0;
        bool has_controller = false;
        //  The box in front of the controller is on.
        bool takes_input = true;
        bool has_focus = false;

        bool takes_part() const{
            return has_controller && takes_input;
        }
    };

public:
    ~SameButtons();
    //  "changed" is called when the focus moves or the consoles change. It must
    //  be quick, and must not call this class.
    SameButtons(GameConsole::MultiConsoleSystemSession& system, std::function<void()> changed);

    void set_on(bool on);
    std::vector<ConsoleState> consoles() const;


private:
    virtual void on_console_count_lock(bool) override{}
    virtual void shutdown() override;
    virtual void startup(size_t console_count) override;

    void attach();
    void detach();

private:
    class Console;

    GameConsole::MultiConsoleSystemSession& m_system;
    const std::function<void()> m_changed;

    //  Which consoles there are: not while their input is handed on, that would
    //  wait for this page's own questions to a board.
    mutable Mutex m_consoles_lock;
    bool m_on = false;
    std::vector<std::unique_ptr<Console>> m_consoles;
    std::unique_ptr<InputFanOut> m_fan_out;
};


//  What the page says, in the language of the interface.
std::string same_buttons_text(bool on, const std::vector<SameButtons::ConsoleState>& consoles);


//  The switch on the page.
class SameButtonsOption final : public BatchOption, private ConfigOption::Listener{
public:
    ~SameButtonsOption();
    explicit SameButtonsOption(GameConsole::MultiConsoleSystemSession& system);

private:
    virtual void on_config_value_changed(void* object) override;

    //  Keeps WHO up to date.
    void run();
    void look_again();

private:
    BooleanCheckBoxOption ON;
    StaticTextOption WHO;
    StaticTextOption NOTE;

    Mutex m_lock;
    ConditionVariable m_cv;
    bool m_look = false;
    bool m_stopping = false;

    SameButtons m_same;
    AsyncTask m_thread;
};


void add_tests_SameButtons(UnitTestDatabase& database);


}
}
#endif
