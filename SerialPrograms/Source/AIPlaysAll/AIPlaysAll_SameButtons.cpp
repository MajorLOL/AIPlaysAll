/*  AIPlaysAll Same Buttons: one keyboard plays several consoles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <chrono>
#include <exception>
#include <mutex>
#include <utility>
#include <QString>
#include <QStringList>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "ControllerInput/Gamepad/GamepadInput_State.h"
#include "ControllerInput/Keyboard/KeyboardInput_State.h"
#include "Controllers/Controller.h"
#include "Controllers/ControllerSession.h"
#include "GameConsole/Framework/ConsoleSystemSession.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_SameButtons.h"
#include "AIPlaysAll_SwitchInputState.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using GameConsole::ConsoleSystemSession;
using GameConsole::MultiConsoleSystemSession;



std::shared_ptr<ControllerInputState> copy_input(const ControllerInputState& state){
    switch (state.type()){
    case ControllerInputType::HID_Keyboard:{
        std::shared_ptr<KeyboardInputState> copy = std::make_shared<KeyboardInputState>();
        for (KeyboardKey key : static_cast<const KeyboardInputState&>(state).keys()){
            copy->add(key);
        }
        return copy;
    }
    case ControllerInputType::StandardGamepad:
        return std::make_shared<GamepadInputState>(static_cast<const GamepadInputState&>(state));
    case ControllerInputType::NintendoSwitch_State:
        return std::make_shared<SwitchInputState>(static_cast<const SwitchInputState&>(state).controller_state);
    }
    return nullptr;
}



//  ---------------------------------------------------------------------
//  One input to several receivers
//  ---------------------------------------------------------------------

InputFanOut::~InputFanOut(){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_on.store(false, std::memory_order_release);
        let_go();
        m_stopping = true;
        for (std::unique_ptr<Line>& line : m_lines){
            line->cv.notify_all();
        }
    }
    for (std::unique_ptr<Line>& line : m_lines){
        line->thread.wait_and_ignore_exceptions();
    }
}
InputFanOut::InputFanOut(const std::vector<Receiver*>& receivers)
    : m_on(false)
{
    for (Receiver* receiver : receivers){
        m_lines.emplace_back(std::make_unique<Line>())->receiver = receiver;
    }
    for (std::unique_ptr<Line>& line : m_lines){
        line->thread = GlobalThreadPools::unlimited_realtime().dispatch_now_blocking(
            [this, one = line.get()]{ run(*one); }
        );
    }
}

void InputFanOut::set_on(bool on){
    std::lock_guard<Mutex> lg(m_lock);
    m_on.store(on, std::memory_order_release);
    if (!on){
        let_go();
    }
}
void InputFanOut::focus_in(size_t index){
    std::lock_guard<Mutex> lg(m_lock);
    m_lines[index]->focus = true;
}
void InputFanOut::focus_out(size_t index){
    std::lock_guard<Mutex> lg(m_lock);
    m_lines[index]->focus = false;
    let_go();
}
bool InputFanOut::has_focus(size_t index) const{
    std::lock_guard<Mutex> lg(m_lock);
    return m_lines[index]->focus;
}

void InputFanOut::input(size_t from, const ControllerInputState& state){
    if (!on()){
        return;
    }
    std::lock_guard<Mutex> lg(m_lock);
    //  Once more: switched off, or the focus gone, while this was on its way.
    if (!on() || !m_lines[from]->focus){
        return;
    }
    for (size_t c = 0; c < m_lines.size(); c++){
        if (c == from){
            continue;
        }
        std::shared_ptr<ControllerInputState> copy = copy_input(state);
        if (copy != nullptr){
            m_lines[c]->holds = !state.is_neutral();
            put(*m_lines[c], std::move(copy));
        }
    }
}

void InputFanOut::put(Line& line, std::shared_ptr<ControllerInputState> state){
    //  Each one says all that is held, so of a line that does not move (a board
    //  that hangs) the oldest can go. The last one always gets there.
    const size_t MOST_WAITING = 32;
    if (line.waiting.size() >= MOST_WAITING){
        line.waiting.pop_front();
    }
    line.waiting.emplace_back(std::move(state));
    line.cv.notify_all();
}
void InputFanOut::let_go(){
    for (std::unique_ptr<Line>& line : m_lines){
        if (line->holds){
            line->holds = false;
            put(*line, nullptr);
        }
    }
}

void InputFanOut::run(Line& line){
    while (true){
        std::shared_ptr<ControllerInputState> state;
        {
            std::unique_lock<Mutex> lg(m_lock);
            line.cv.wait(lg, [&]{ return m_stopping || !line.waiting.empty(); });
            if (line.waiting.empty()){
                return;
            }
            state = std::move(line.waiting.front());
            line.waiting.pop_front();
        }
        try{
            if (state != nullptr){
                line.receiver->take(*state);
            }else{
                line.receiver->let_go();
            }
        }catch (...){
            //  The next one is for this receiver all the same.
        }
    }
}



//  ---------------------------------------------------------------------
//  The consoles of a page
//  ---------------------------------------------------------------------

class SameButtons::Console final
    : public InputFanOut::Receiver
    , private ConsoleSystemSession::Listener
    , private VideoDisplayHidListener
{
public:
    Console(ConsoleSystemSession& session, size_t index, const std::function<void()>& changed)
        : m_session(session)
        , m_index(index)
        , m_changed(changed)
    {}

    void start(InputFanOut& fan_out){
        m_fan_out = &fan_out;
        //  After the session's own listener: when the focus goes, no input of
        //  that console is on its way any more by the time this one hears it.
        m_session.overlay().add_hid_listener(*this);
        m_session.add_listener(*this);
    }
    //  Waits for a call that is busy.
    void stop(){
        m_session.remove_listener(*this);
        m_session.overlay().remove_hid_listener(*this);
    }

    ConsoleState state() const{
        ConsoleState ret;
        ret.number = m_session.console_number();
        ret.has_focus = m_fan_out->has_focus(m_index);
        for (size_t c = 0; c < m_session.controllers(); c++){
            ControllerSession& controller = m_session.controller(c);
            if (controller.ready()){
                //  Of more than one: any that is on will do.
                ret.takes_input = (ret.has_controller && ret.takes_input) || controller.input_enabled();
                ret.has_controller = true;
            }
        }
        return ret;
    }

    virtual void take(const ControllerInputState& state) override{
        send([&](AbstractController& controller){
            controller.run_controller_input(state);
        });
    }
    virtual void let_go() override{
        send([](AbstractController& controller){
            controller.cancel_all_commands();
        });
    }


private:
    virtual void on_controller_input(const ControllerInputState& state) override{
        m_fan_out->input(m_index, state);
    }
    virtual void on_focus_in() override{
        m_fan_out->focus_in(m_index);
        m_changed();
    }
    virtual void on_focus_out() override{
        m_fan_out->focus_out(m_index);
        m_changed();
    }

    template <typename Lambda>
    void send(Lambda&& command){
        for (size_t c = 0; c < m_session.controllers(); c++){
            ControllerSession& controller = m_session.controller(c);
            if (!controller.ready()){
                //  Left out, as the page says.
                continue;
            }
            const std::string error = controller.try_run<AbstractController>(command);
            //  Once, not for every key.
            if (error != m_last_error){
                m_last_error = error;
                if (!error.empty()){
                    controller.logger().log("Same buttons: this console does not get them: " + error, COLOR_RED);
                }
            }
        }
    }


private:
    ConsoleSystemSession& m_session;
    const size_t m_index;
    const std::function<void()>& m_changed;
    InputFanOut* m_fan_out = nullptr;
    //  Only used on the thread of this receiver.
    std::string m_last_error;
};


SameButtons::~SameButtons(){
    m_system.remove_listener(*this);
    detach();
}
SameButtons::SameButtons(MultiConsoleSystemSession& system, std::function<void()> changed)
    : m_system(system)
    , m_changed(std::move(changed))
{
    attach();
    m_system.add_listener(*this);
}

void SameButtons::set_on(bool on){
    std::lock_guard<Mutex> lg(m_consoles_lock);
    m_on = on;
    if (m_fan_out != nullptr){
        m_fan_out->set_on(on);
    }
}
std::vector<SameButtons::ConsoleState> SameButtons::consoles() const{
    std::lock_guard<Mutex> lg(m_consoles_lock);
    std::vector<ConsoleState> ret;
    for (const std::unique_ptr<Console>& console : m_consoles){
        ret.emplace_back(console->state());
    }
    return ret;
}

void SameButtons::shutdown(){
    //  The page gets another number of consoles: these are about to go.
    detach();
}
void SameButtons::startup(size_t){
    attach();
    m_changed();
}

void SameButtons::attach(){
    std::lock_guard<Mutex> lg(m_consoles_lock);
    std::vector<InputFanOut::Receiver*> receivers;
    for (size_t c = 0; c < m_system.active_consoles(); c++){
        receivers.emplace_back(
            m_consoles.emplace_back(std::make_unique<Console>(m_system[c], c, m_changed)).get()
        );
    }
    m_fan_out = std::make_unique<InputFanOut>(receivers);
    m_fan_out->set_on(m_on);
    for (std::unique_ptr<Console>& console : m_consoles){
        console->start(*m_fan_out);
    }
}
void SameButtons::detach(){
    std::lock_guard<Mutex> lg(m_consoles_lock);
    for (std::unique_ptr<Console>& console : m_consoles){
        console->stop();
    }
    //  Lets go of what is still held, before the controllers are gone.
    m_fan_out.reset();
    m_consoles.clear();
}



//  ---------------------------------------------------------------------
//  The page
//  ---------------------------------------------------------------------

std::string same_buttons_text(bool on, const std::vector<SameButtons::ConsoleState>& consoles){
    if (!on){
        return tr_ui("Now only the console you clicked on gets the buttons.").toStdString();
    }
    QStringList part;
    QStringList out;
    bool focus = false;
    for (const SameButtons::ConsoleState& console : consoles){
        const QString name = tr_ui("Console %1").arg((qulonglong)console.number);
        focus = focus || console.has_focus;
        if (console.takes_part()){
            part += name;
        }else{
            const QString why = console.has_controller
                ? tr_ui("its controller is switched off")
                : tr_ui("no controller");
            out += name + " (" + why + ")";
        }
    }
    QString text;
    if (!part.isEmpty()){
        text += tr_ui("<b>Take part:</b> %1.").arg(part.join(", "));
    }
    if (!out.isEmpty()){
        text += (text.isEmpty() ? "" : " ") + tr_ui("<b>Left out:</b> %1.").arg(out.join(", "));
    }
    if (part.size() < 2){
        text += "<br>" + tr_ui("Choose a controller for at least two consoles above.");
    }else if (!focus){
        text += "<br>" + tr_ui("Click on the picture of one of them to start: it does not matter which one.");
    }
    return text.toStdString();
}


SameButtonsOption::~SameButtonsOption(){
    ON.remove_listener(*this);
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_stopping = true;
        m_cv.notify_all();
    }
    m_thread.wait_and_ignore_exceptions();
}
SameButtonsOption::SameButtonsOption(MultiConsoleSystemSession& system)
    : BatchOption(LockMode::UNLOCK_WHILE_RUNNING)
    , ON(
        "<b>Same buttons on every console (experimental):</b><br>"
        "What you press on the keyboard, or on a controller plugged into this computer, goes to every console on "
        "this page at the same moment, not only to the one you clicked on.",
        LockMode::UNLOCK_WHILE_RUNNING,
        false
    )
    , WHO("")
    , NOTE(
        "Games drift apart by themselves: loading times and random events are not the same on two consoles. So this "
        "is for menus, codes and playing by hand while you watch all the pictures. For steps that repeat there is "
        "the program \"Macro on Several Switches\" in the same list."
    )
    , m_same(system, [this]{ look_again(); })
{
    PA_ADD_OPTION(ON);
    PA_ADD_STATIC(WHO);
    PA_ADD_STATIC(NOTE);

    WHO.set_text(same_buttons_text(ON, m_same.consoles()));
    m_thread = GlobalThreadPools::unlimited_normal().dispatch_now_blocking([this]{ run(); });
    ON.add_listener(*this);
}

void SameButtonsOption::on_config_value_changed(void*){
    m_same.set_on(ON);
    look_again();
}
void SameButtonsOption::look_again(){
    std::lock_guard<Mutex> lg(m_lock);
    m_look = true;
    m_cv.notify_all();
}
void SameButtonsOption::run(){
    while (true){
        try{
            WHO.set_text(same_buttons_text(ON, m_same.consoles()));
        }catch (...){
            //  Again in a moment.
        }
        //  A controller that comes or goes is asked for, instead of listened to:
        //  its session says so while it is busy with that, and asking back from
        //  there waits for itself.
        std::unique_lock<Mutex> lg(m_lock);
        m_cv.wait_for(lg, std::chrono::milliseconds(500), [this]{ return m_stopping || m_look; });
        m_look = false;
        if (m_stopping){
            return;
        }
    }
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

//  Writes down what it gets: "A", "AB", "-" (nothing pressed), "let go".
class TestReceiver final : public InputFanOut::Receiver{
public:
    virtual void take(const ControllerInputState& state) override{
        std::unique_lock<Mutex> lg(m_lock);
        m_busy = true;
        m_cv.notify_all();
        m_cv.wait(lg, [this]{ return !m_hangs; });
        m_busy = false;
        std::string keys;
        for (KeyboardKey key : static_cast<const KeyboardInputState&>(state).keys()){
            keys += (char)('A' + ((int)key - (int)KEY_A));
        }
        add(keys.empty() ? "-" : keys);
        if (throws){
            throw std::exception();
        }
    }
    virtual void let_go() override{
        std::lock_guard<Mutex> lg(m_lock);
        add("let go");
    }

    //  All that it got, once there are this many (or after 30 seconds).
    std::string got(size_t count){
        std::unique_lock<Mutex> lg(m_lock);
        m_cv.wait_for(lg, std::chrono::seconds(30), [&]{ return m_got.size() >= count; });
        std::string ret;
        for (const std::string& one : m_got){
            ret += (ret.empty() ? "" : ", ") + one;
        }
        return ret;
    }
    void hang(bool hangs){
        std::lock_guard<Mutex> lg(m_lock);
        m_hangs = hangs;
        m_cv.notify_all();
    }
    void wait_until_busy(){
        std::unique_lock<Mutex> lg(m_lock);
        m_cv.wait_for(lg, std::chrono::seconds(30), [this]{ return m_busy; });
    }

    bool throws = false;

private:
    //  Under the lock.
    void add(std::string what){
        m_got.emplace_back(std::move(what));
        m_cv.notify_all();
    }

    Mutex m_lock;
    ConditionVariable m_cv;
    bool m_hangs = false;
    bool m_busy = false;
    std::vector<std::string> m_got;
};

//  The keys "AB" of a keyboard. Empty: nothing.
KeyboardInputState test_keys(const std::string& keys){
    KeyboardInputState ret;
    for (char key : keys){
        ret.add((KeyboardKey)((int)KEY_A + (key - 'A')));
    }
    return ret;
}


class Test_SameButtons : public UnitTest{
public:
    Test_SameButtons()
        : UnitTest("AIPlaysAll::SameButtons - one input for several consoles")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](const std::string& found, const std::string& expected, const std::string& what){
            if (found != expected){
                failures += what + ": \"" + found + "\" instead of \"" + expected + "\"\n";
            }
        };

        {
            //  Press, press more, hold, release: the same for each, in order.
            TestReceiver r[4];
            {
                InputFanOut fan_out({&r[0], &r[1], &r[2], &r[3]});
                fan_out.focus_in(1);
                fan_out.input(1, test_keys("C"));       //  Still off.
                fan_out.set_on(true);
                for (const char* keys : {"A", "AB", "AB", "B", ""}){
                    fan_out.input(1, test_keys(keys));
                }
                for (size_t c : std::vector<size_t>{0, 2, 3}){
                    check(r[c].got(5), "A, AB, AB, B, -", "the steps of receiver " + std::to_string(c));
                }
                fan_out.input(2, test_keys("C"));       //  Without the focus.
            }
            check(r[1].got(0), "", "the one that is played gets it by itself");
            check(r[0].got(0), "A, AB, AB, B, -", "nothing more once all is released");
        }
        {
            //  Switched off while something is held, and the input goes on.
            TestReceiver r[3];
            InputFanOut fan_out({&r[0], &r[1], &r[2]});
            fan_out.set_on(true);
            fan_out.focus_in(0);
            fan_out.input(0, test_keys("A"));
            fan_out.set_on(false);
            fan_out.input(0, test_keys("A"));
            fan_out.set_on(false);
            check(r[1].got(2), "A, let go", "switched off while held");
            check(r[2].got(2), "A, let go", "switched off while held, the other");
            fan_out.set_on(true);
            fan_out.input(0, test_keys("B"));
            check(r[1].got(3), "A, let go, B", "switched on again");
        }
        {
            //  The focus goes while something is held, then to another console.
            TestReceiver r[3];
            {
                InputFanOut fan_out({&r[0], &r[1], &r[2]});
                fan_out.set_on(true);
                fan_out.focus_in(0);
                fan_out.input(0, test_keys("A"));
                fan_out.focus_out(0);
                fan_out.input(0, test_keys("A"));       //  Late: not any more.
                fan_out.focus_in(1);
                fan_out.input(1, test_keys("B"));
                check(r[2].got(3), "A, let go, B", "the focus went to another console");
                check(r[1].got(2), "A, let go", "the one that is played now");
                check(r[0].got(1), "B", "the one that was played first");
            }
            //  The page closes while a key is held.
            check(r[0].got(0), "B, let go", "let go when it closes");
            check(r[1].got(0), "A, let go", "let go of only once");
            check(r[2].got(0), "A, let go, B, let go", "let go when it closes, the other");
        }
        {
            //  One that hangs does not hold up the others, and is not left with
            //  something pressed.
            TestReceiver r[3];
            //  What it was busy with, and the last 32 that waited.
            std::string late = "A";
            for (size_t c = 18; c < 50; c++){
                late += c % 2 == 0 ? ", B" : ", A";
            }
            {
                InputFanOut fan_out({&r[0], &r[1], &r[2]});
                fan_out.set_on(true);
                fan_out.focus_in(0);
                r[1].hang(true);
                fan_out.input(0, test_keys("A"));
                r[1].wait_until_busy();
                std::string all = "A";
                for (size_t c = 0; c < 50; c++){
                    fan_out.input(0, test_keys(c % 2 == 0 ? "B" : "A"));
                    all += c % 2 == 0 ? ", B" : ", A";
                    //  As fast as it takes them: not one is left out.
                    if (r[2].got(c + 2) != all){
                        break;
                    }
                }
                check(r[2].got(51), all, "the others go on");
                check(r[1].got(0), "", "the one that hangs has nothing yet");
                r[1].hang(false);
                check(r[1].got(33), late, "the oldest of a long line are left out");
            }
            check(r[1].got(0), late + ", let go", "the end is always there");
        }
        {
            TestReceiver r[2];
            InputFanOut fan_out({&r[0], &r[1]});
            fan_out.set_on(true);
            fan_out.focus_in(0);
            r[1].throws = true;
            fan_out.input(0, test_keys("A"));
            fan_out.input(0, test_keys(""));
            check(r[1].got(2), "A, -", "an error of one step is not the end");
        }

        //  A copy is the same as the input.
        GamepadInputState pad;
        pad.left_stick.x = 0.5;
        const SwitchInputState pressed{[]{
            NintendoSwitch::ProControllerState state;
            state.buttons = NintendoSwitch::BUTTON_A;
            return state;
        }()};
        const KeyboardInputState keys = test_keys("AZ");
        for (const ControllerInputState* state : {(const ControllerInputState*)&pad, (const ControllerInputState*)&pressed, (const ControllerInputState*)&keys}){
            const std::shared_ptr<ControllerInputState> copy = copy_input(*state);
            check(copy != nullptr && *copy == *state && !copy->is_neutral() ? "same" : "", "same", "a copy of the input");
        }

        //  What the page says. (In the language of the interface.)
        const auto console = [](size_t number, bool controller, bool on, bool focus){
            SameButtons::ConsoleState ret;
            ret.number = number;
            ret.has_controller = controller;
            ret.takes_input = on;
            ret.has_focus = focus;
            return ret;
        };
        const auto name = [](int number){ return tr_ui("Console %1").arg(number); };
        const QString click = "<br>" + tr_ui("Click on the picture of one of them to start: it does not matter which one.");
        check(
            same_buttons_text(false, {console(0, true, true, true)}),
            tr_ui("Now only the console you clicked on gets the buttons.").toStdString(), "off"
        );
        check(
            same_buttons_text(true, {console(0, true, true, true), console(1, true, true, false)}),
            tr_ui("<b>Take part:</b> %1.").arg(name(0) + ", " + name(1)).toStdString(), "both"
        );
        check(
            same_buttons_text(true, {
                console(0, true, true, false), console(1, false, true, false),
                console(2, true, true, false), console(3, true, false, false)
            }),
            (
                tr_ui("<b>Take part:</b> %1.").arg(name(0) + ", " + name(2)) + " " +
                tr_ui("<b>Left out:</b> %1.").arg(
                    name(1) + " (" + tr_ui("no controller") + "), " + name(3) + " (" + tr_ui("its controller is switched off") + ")"
                ) + click
            ).toStdString(),
            "two of four, and no focus yet"
        );
        check(
            same_buttons_text(true, {console(0, true, true, true), console(1, false, true, false)}),
            (
                tr_ui("<b>Take part:</b> %1.").arg(name(0)) + " " +
                tr_ui("<b>Left out:</b> %1.").arg(name(1) + " (" + tr_ui("no controller") + ")") +
                "<br>" + tr_ui("Choose a controller for at least two consoles above.")
            ).toStdString(),
            "only one"
        );

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_SameButtons(UnitTestDatabase& database){
    database.add<Test_SameButtons>();
}


}
}
