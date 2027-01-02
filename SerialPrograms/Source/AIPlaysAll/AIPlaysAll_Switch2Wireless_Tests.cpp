/*  AIPlaysAll Switch 2 Wireless: the tests of the firmware
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The firmware for the board (the folder Switch2Wireless of the repository)
 *  has everything but Bluetooth and the cable in one file: BoardCore.h. Here
 *  that same file runs with a made-up radio. First alone, with a clock that
 *  the test moves; then behind the program's own connection and controller, as
 *  with a board on the cable.
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <QByteArray>
#include <QFile>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/PABotBase2/ReliableConnectionLayer/PABotBase2CC_ReliableStreamConnection.h"
#include "Common/PABotBase2/ReliableConnectionLayer/PABotBase2FW_ReliableStreamConnection.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "Controllers/PABotBase2/PABotBase2_Connection.h"
#include "Controllers/PABotBase2/PABotBase2_DeviceHandle.h"
#include "NintendoSwitch/Controllers/PABotBase2/NintendoSwitch2_PABotBase2_ProController.h"
#include "Switch2Wireless/main/BoardCore.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_SwitchInputState.h"
#include "AIPlaysAll_Switch2Wireless.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

namespace{

using namespace Switch2Wireless;
using namespace std::chrono_literals;


//  Byte 0 of the buttons.
constexpr uint8_t A = 1 << 1;
constexpr uint8_t R = 1 << 4;
//  Byte 1.
constexpr uint8_t L = 1 << 4;
//  Byte 2.
constexpr uint8_t HOME = 1 << 0;

State buttons(uint8_t byte0, uint8_t byte1 = 0, uint8_t byte2 = 0){
    State state = neutral_state();
    state.buttons[0] = byte0;
    state.buttons[1] = byte1;
    state.buttons[2] = byte2;
    return state;
}

//  "A", "L+R", "HOME" or "-".
std::string pressed(const State& state){
    if (state.buttons[0] == R && state.buttons[1] == L){
        return "L+R";
    }
    if (state.buttons[0] == A){
        return "A";
    }
    if (state.buttons[2] == HOME){
        return "HOME";
    }
    return is_pressed(state) ? "?" : "-";
}


//  A radio with a console that does what the test says.
class FakeRadio : public Radio{
public:
    virtual bool is_paired() const override{ return paired; }
    virtual bool is_connected() const override{ return connected; }
    virtual bool is_streaming() const override{ return streaming; }
    virtual uint32_t reports_sent() const override{ return reports; }
    virtual uint8_t player_lights() const override{ return streaming ? 1 : 0; }
    virtual void own_address(uint8_t address[6]) const override{
        const uint8_t ADDRESS[6] = {0x02, 0, 0, 0, 0, 0x01};
        memcpy(address, ADDRESS, 6);
    }
    virtual void console_address(uint8_t address[6]) const override{
        const uint8_t ADDRESS[6] = {0x02, 0, 0, 0, 0xab, 0xcd};
        memcpy(address, ADDRESS, 6);
    }
    virtual void set_state(const State& state) override{
        std::lock_guard<Mutex> lg(m_lock);
        m_state = state;
    }
    virtual void start_calling() override{ calling = true; calls++; }
    virtual void stop_calling() override{ calling = false; }
    virtual void forget_console() override{ paired = false; connected = false; streaming = false; }
    virtual Design design() const override{
        std::lock_guard<Mutex> lg(m_lock);
        return m_design;
    }
    virtual void set_design(const Design& design) override{
        std::lock_guard<Mutex> lg(m_lock);
        m_design = design;
        designs++;
    }

    void connect(bool on){
        connected = on;
        streaming = on;
    }

    State state() const{
        std::lock_guard<Mutex> lg(m_lock);
        return m_state;
    }

    //  The console gets a report.
    void report(){
        if (!streaming){
            return;
        }
        const std::string now = pressed(state());
        std::lock_guard<Mutex> lg(m_lock);
        reports++;
        if (m_seen.empty() || m_seen.back() != now){
            m_seen.emplace_back(now);
        }
    }
    //  What the console saw, without what stayed the same: "- A -".
    std::string seen() const{
        std::lock_guard<Mutex> lg(m_lock);
        std::string ret;
        for (const std::string& item : m_seen){
            ret += (ret.empty() ? "" : " ") + item;
        }
        return ret;
    }
    void forget_seen(){
        std::lock_guard<Mutex> lg(m_lock);
        m_seen.clear();
    }

public:
    std::atomic<bool> paired = true;
    std::atomic<bool> connected = false;
    std::atomic<bool> streaming = false;
    std::atomic<bool> calling = false;
    std::atomic<int> calls = 0;
    std::atomic<uint32_t> reports = 0;
    std::atomic<int> designs = 0;

private:
    mutable Mutex m_lock;
    Design m_design = make_design(0x232323, 0xa0a0a0, 0xe6e6e6, 0x323232);
    State m_state = neutral_state();
    std::vector<std::string> m_seen;
};



//  The controller of the board with a clock that the test moves.
class Bench{
public:
    explicit Bench(bool connected = true)
        : controller(radio)
    {
        radio.connect(connected);
        run_ms(10);
    }

    void press(uint16_t milliseconds, const State& state){
        accepted = controller.push(next_id++, milliseconds, state, now_us);
    }

    void run_ms(int64_t milliseconds){
        for (int64_t c = 0; c < milliseconds; c++){
            now_us += 1000;
            //  A report every 5 ms. The state is what it was just before.
            if (now_us / 1000 % 5 == 0){
                radio.report();
            }
            controller.run(now_us, [this](uint8_t id){
                finished.emplace_back(id);
                finished_ms.emplace_back(now_us / 1000);
            });
        }
    }
    void goodbye(Goodbye reason){
        radio.connect(false);
        controller.on_goodbye(reason, now_us, [this](uint8_t id){
            finished.emplace_back(id);
            finished_ms.emplace_back(now_us / 1000);
        });
    }

public:
    FakeRadio radio;
    Controller controller;
    int64_t now_us = 1'000'000;
    uint8_t next_id = 1;
    bool accepted = true;
    std::vector<uint8_t> finished;
    std::vector<int64_t> finished_ms;
};


class Checks{
public:
    void check(bool ok, const std::string& what){
        if (!ok){
            m_failures += what + "\n";
        }
    }
    void same(const std::string& actual, const std::string& expected, const std::string& what){
        check(actual == expected, what + ": \"" + actual + "\" instead of \"" + expected + "\"");
    }
    UnitTestResult result() const{
        return m_failures.empty() ? UnitTestResult(true) : UnitTestResult(m_failures);
    }
private:
    std::string m_failures;
};



class Test_Controller : public UnitTest{
public:
    Test_Controller()
        : UnitTest("AIPlaysAll::Switch2Wireless - the presses of the board")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        {
            Bench bench;
            bench.press(50, buttons(A));
            bench.press(100, neutral_state());
            bench.press(50, buttons(0, 0, HOME));
            const int64_t start = bench.now_us / 1000 + 1;
            bench.run_ms(300);
            checks.same(bench.radio.seen(), "- A - HOME -", "three commands");
            checks.check(bench.finished == std::vector<uint8_t>{1, 2, 3}, "each of them is reported once, in order");
            if (bench.finished_ms.size() == 3){
                checks.check(bench.finished_ms[0] - start == 50, "50 ms is 50 ms, not " + std::to_string(bench.finished_ms[0] - start));
                checks.check(bench.finished_ms[1] - start == 150, "the wait after it ends at 150 ms");
                checks.check(bench.finished_ms[2] - start == 200, "the last one ends at 200 ms");
            }
        }
        {
            //  Shorter than the time between two reports.
            Bench bench;
            bench.press(1, buttons(A));
            bench.press(1, neutral_state());
            bench.press(1, buttons(A));
            bench.run_ms(100);
            checks.same(bench.radio.seen(), "- A - A -", "a very short press still arrives");
            checks.check(bench.finished.size() == 3, "and it is over");
        }
        {
            //  Many commands after each other do not get later and later.
            Bench bench;
            const int64_t start = bench.now_us / 1000 + 1;
            for (int c = 0; c < 50; c++){
                bench.press(17, buttons(c % 2 == 0 ? A : 0));
            }
            bench.run_ms(1000);
            checks.check(bench.finished_ms.size() == 50, "all 50 are played");
            if (!bench.finished_ms.empty()){
                const int64_t took = bench.finished_ms.back() - start;
                checks.check(took >= 850 && took <= 855, "50 times 17 ms takes 850 ms, not " + std::to_string(took));
            }
        }
        {
            Bench bench;
            for (size_t c = 0; c < QUEUE_CAPACITY; c++){
                bench.press(10, buttons(A));
            }
            checks.check(bench.accepted, "the board takes as many commands as it says");
            bench.press(10, buttons(A));
            checks.check(!bench.accepted, "and not more");
        }
        {
            Bench bench;
            bench.press(1000, buttons(A));
            bench.press(1000, buttons(0, 0, HOME));
            bench.run_ms(100);
            bench.controller.cancel();
            checks.same(pressed(bench.radio.state()), "-", "a cancel lets go at once");
            bench.run_ms(100);
            checks.check(bench.finished.empty(), "what was cancelled is not reported");

            bench.press(1000, buttons(A));
            bench.press(1000, neutral_state());
            bench.run_ms(100);
            bench.controller.replace_on_next();
            bench.run_ms(50);
            checks.same(pressed(bench.radio.state()), "A", "a replace goes on until the next command");
            bench.press(20, buttons(0, 0, HOME));
            bench.run_ms(100);
            checks.same(bench.radio.seen(), "- A - A HOME -", "and then takes that one");
            checks.check(bench.finished == std::vector<uint8_t>{5}, "only the new one is reported");
        }
        for (int late = 0; late < 5; late++){
            //  The same button again right after a cancel, at any moment
            //  between two reports.
            Bench bench;
            bench.press(1000, buttons(A));
            bench.run_ms(100 + late);
            bench.controller.cancel();
            bench.press(100, buttons(A));
            bench.run_ms(300);
            checks.same(bench.radio.seen(), "- A - A -", "the same button after a cancel is a new press");
            checks.check(bench.finished == std::vector<uint8_t>{2}, "and that one is reported");
        }
        {
            //  The sticks: 2047 and 2048 are both the middle.
            State state = neutral_state();
            const uint8_t MIDDLE[3] = {0xff, 0xf7, 0x7f};
            memcpy(state.left_stick, MIDDLE, 3);
            checks.check(!is_pressed(state), "a stick in the middle is no press");
            state.left_stick[2] = 0xff;
            checks.check(is_pressed(state), "a stick up is one");
        }
        return checks.result();
    }
};



class Test_Console : public UnitTest{
public:
    Test_Console()
        : UnitTest("AIPlaysAll::Switch2Wireless - a console that comes and goes")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        {
            //  The first press wakes the console, and is played after it.
            Bench bench(false);
            bench.press(100, neutral_state());
            bench.run_ms(1000);
            checks.check(bench.radio.calls == 0, "a wait wakes nobody");
            bench.press(50, buttons(0, 0, HOME));
            bench.run_ms(3000);
            checks.check(bench.radio.calling, "a press calls the console");
            checks.check(bench.finished.empty(), "nothing is over while there is no console");
            bench.radio.connect(true);
            bench.run_ms(300);
            checks.same(bench.radio.seen(), "- HOME -", "it is played when the console is there");
            checks.check(!bench.radio.calling, "and the calling stops");
            checks.check(bench.finished.size() == 2, "both are over");
        }
        {
            //  A console that wakes can come and go before it stays.
            Bench bench(false);
            bench.press(50, buttons(A));
            bench.run_ms(1000);
            bench.radio.connected = true;
            bench.run_ms(500);
            bench.radio.connected = false;
            bench.run_ms(500);
            checks.check(bench.radio.calling, "it keeps calling");
        }
        {
            //  No console near: not for ever, and again as long as a press waits.
            Bench bench(false);
            bench.press(50, buttons(A));
            bench.run_ms(19'000);
            checks.check(bench.radio.calling, "it calls for 20 seconds");
            bench.run_ms(2'000);
            checks.check(!bench.radio.calling, "then it stops");
            bench.run_ms(10'000);
            checks.check(bench.radio.calling && bench.radio.calls == 2, "and it tries again after a while");
            bench.controller.cancel();
            bench.run_ms(1);
            checks.check(!bench.radio.calling, "it ends when the program stops");
            bench.run_ms(60'000);
            checks.check(bench.radio.calls == 2, "and it stays silent");
        }
        {
            //  A key of the keyboard: the program sends a long press, and a
            //  cancel as soon as the key is up.
            Bench bench(false);
            bench.press(2000, buttons(0, 0, HOME));
            bench.run_ms(100);
            bench.controller.cancel();
            bench.run_ms(10'000);
            checks.check(bench.radio.calling && bench.radio.calls == 1, "a short tap calls as long as a long one");
            bench.run_ms(60'000);
            checks.check(!bench.radio.calling && bench.radio.calls == 1, "but only once");
            bench.press(2000, buttons(0, 0, HOME));
            bench.run_ms(100);
            checks.check(bench.radio.calling && bench.radio.calls == 2, "the next tap calls again");
            bench.controller.cancel();
            bench.radio.forget_console();
            bench.run_ms(1);
            checks.check(!bench.radio.calling, "not after the console was forgotten");
        }
        {
            Bench bench(false);
            bench.press(2000, buttons(0, 0, HOME));
            bench.run_ms(100);
            bench.controller.cancel();
            bench.run_ms(19'400);
            bench.press(2000, buttons(0, 0, HOME));
            bench.run_ms(100);
            bench.controller.cancel();
            bench.run_ms(19'000);
            checks.check(bench.radio.calling && bench.radio.calls == 1, "a second tap calls for 20 seconds too");
            bench.run_ms(60'000);
            checks.check(!bench.radio.calling && bench.radio.calls == 1, "and not longer");
        }
        {
            //  A console that does not know the board any more: it connects,
            //  and ends that itself.
            Bench bench(false);
            bench.press(2000, buttons(0, 0, HOME));
            bench.run_ms(1000);
            bench.goodbye(Goodbye::REJECTED);
            bench.run_ms(1);
            checks.check(!bench.radio.calling, "a console that says no is not called again and again");
        }
        {
            //  The program stops while the board calls a lost console back. The
            //  console can be put to sleep now, and has to stay asleep.
            Bench bench;
            bench.press(5000, neutral_state());
            bench.run_ms(1000);
            bench.goodbye(Goodbye::LINK_LOST);
            bench.run_ms(500);
            checks.check(bench.radio.calling, "a lost console is called back");
            bench.controller.cancel();
            bench.run_ms(1);
            checks.check(!bench.radio.calling, "but not after Stop");
            bench.press(2000, buttons(0, 0, HOME));
            bench.run_ms(100);
            bench.controller.cancel();
            bench.run_ms(10'000);
            checks.check(bench.radio.calling, "a tap calls it all the same");
            bench.run_ms(60'000);
            checks.check(!bench.radio.calling, "for its 20 seconds");
            bench.press(5000, neutral_state());
            bench.run_ms(500);
            checks.check(bench.radio.calling, "the next program calls it back again");
            bench.controller.cancel();
            bench.run_ms(1);
            checks.check(!bench.radio.calling, "and that ends with Stop too");
        }
        {
            Bench bench(false);
            bench.radio.paired = false;
            bench.press(50, buttons(A));
            bench.run_ms(1000);
            checks.check(bench.radio.calls == 0, "without a console of its own there is nobody to call");
        }
        {
            //  Out of reach in the middle of a press.
            Bench bench;
            bench.press(100, buttons(A));
            bench.press(100, neutral_state());
            bench.press(50, buttons(0, 0, HOME));
            bench.run_ms(50);
            bench.goodbye(Goodbye::LINK_LOST);
            bench.run_ms(5000);
            checks.check(bench.radio.calling, "it calls the console back by itself");
            bench.radio.reports = 0;
            bench.radio.connect(true);
            bench.run_ms(500);
            checks.same(bench.radio.seen(), "- A - HOME -", "the half press is not made twice");
            checks.check(bench.finished == std::vector<uint8_t>{1, 2, 3}, "and all are over");
        }
        {
            //  A wait goes on where it was.
            Bench bench;
            bench.press(1000, neutral_state());
            bench.press(50, buttons(A));
            bench.run_ms(400);
            bench.goodbye(Goodbye::LINK_LOST);
            bench.run_ms(5000);
            bench.radio.connect(true);
            bench.run_ms(550);
            checks.same(bench.radio.seen(), "-", "the rest of the wait");
            bench.run_ms(200);
            checks.same(bench.radio.seen(), "- A -", "and then the press");
        }
        {
            //  Out of reach with nothing but a wait to go: the program waits
            //  for its end, so nothing else will ever call the console.
            Bench bench;
            bench.press(50, buttons(A));
            bench.press(5000, neutral_state());
            bench.run_ms(1000);
            bench.goodbye(Goodbye::LINK_LOST);
            bench.run_ms(100);
            checks.check(bench.radio.calling, "a wait calls back the console that was lost");
            bench.radio.connect(true);
            bench.run_ms(5000);
            checks.check(bench.finished == std::vector<uint8_t>{1, 2}, "and goes on");
        }
        {
            Bench bench;
            bench.goodbye(Goodbye::LINK_LOST);
            bench.run_ms(1000);
            checks.check(bench.radio.calls == 0, "nobody is called for nothing");
            bench.press(100, neutral_state());
            bench.run_ms(100);
            checks.check(bench.radio.calling, "a wait that comes later calls it too");
        }
        {
            //  A console that goes to sleep while a program plays.
            Bench bench;
            bench.press(1000, buttons(A));
            bench.press(1000, neutral_state());
            bench.press(1000, buttons(A));
            bench.run_ms(100);
            bench.goodbye(Goodbye::CONSOLE_OFF);
            bench.run_ms(1000);
            bench.press(1000, buttons(A));
            bench.run_ms(60'000);
            checks.check(bench.radio.calls == 0, "a console that went to sleep stays asleep");
            bench.press(50, buttons(A));
            bench.run_ms(10);
            checks.check(bench.radio.calls == 1, "a press later on wakes it");
        }
        {
            Bench bench;
            bench.goodbye(Goodbye::CONSOLE_OFF);
            bench.run_ms(100);
            bench.press(50, buttons(0, 0, HOME));
            bench.run_ms(10);
            checks.check(bench.radio.calls == 1, "HOME wakes it at any time");
        }
        {
            //  Paired just now: the console asks for L + R.
            Bench bench(false);
            bench.controller.on_paired();
            bench.radio.connect(true);
            bench.run_ms(500);
            checks.same(bench.radio.seen(), "L+R", "L + R after pairing");
            bench.run_ms(1000);
            checks.same(bench.radio.seen(), "L+R -", "for a second");
            bench.radio.forget_seen();
            bench.goodbye(Goodbye::SENT_AWAY);
            bench.radio.connect(true);
            bench.run_ms(500);
            checks.same(bench.radio.seen(), "-", "and not when it comes back later");
        }
        {
            Bench bench(false);
            bench.controller.on_paired();
            bench.radio.connect(true);
            bench.run_ms(100);
            bench.press(50, buttons(A));
            bench.run_ms(200);
            checks.same(bench.radio.seen(), "L+R - A -", "a program that starts does not wait for that");
        }
        return checks.result();
    }
};



//  The colors, in the part of the memory that the console asks for.
class Test_Design : public UnitTest{
public:
    Test_Design()
        : UnitTest("AIPlaysAll::Switch2Wireless - the colors of the controller")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        const Design design = make_design(0x112233, 0x445566, 0x778899, 0xaabbcc);
        const uint8_t EXPECTED[13] = {
            0x01, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xaa, 0xbb, 0xcc
        };
        checks.check(memcmp(design.bytes, EXPECTED, 13) == 0, "the format, and then the four colors");
        checks.check(
            std::all_of(design.bytes + 13, design.bytes + sizeof(design.bytes), [](uint8_t x){ return x == 0; }),
            "the rest is empty"
        );
        checks.check(design.is_pro_controller(), "it is that of a Pro Controller 2");
        Design joycon = design;
        joycon.bytes[0] = 0x02;
        checks.check(!joycon.is_pro_controller(), "that of a Joy-Con 2 is not");

        //  Each part of the memory that touches it, against the whole.
        constexpr uint32_t START = DESIGN_ADDRESS - 0x18;
        std::vector<uint8_t> whole(0x60, 0xee);
        std::copy(design.bytes, design.bytes + sizeof(design.bytes), whole.begin() + 0x18);
        for (size_t from = 0; from < whole.size(); from++){
            for (size_t bytes = 0; from + bytes <= whole.size(); bytes++){
                std::vector<uint8_t> part(bytes, 0xee);
                const bool touches = put_design(design, START + (uint32_t)from, part.data(), bytes);
                if (!std::equal(part.begin(), part.end(), whole.begin() + from) ||
                    touches != (from < 0x18 + sizeof(design.bytes) && from + bytes > 0x18 && bytes > 0)
                ){
                    return "Wrong: " + std::to_string(bytes) + " bytes from " + std::to_string(from) + ".";
                }
            }
        }
        uint8_t last[4] = {1, 2, 3, 4};
        checks.check(!put_design(design, 0xfffffffe, last, 4) && last[3] == 4, "the end of the memory");
        return checks.result();
    }
};



//  The board on a cable: a thread that does what app_main() does, and one that
//  brings its answers to the program, as the thread of the serial port does.
class CableAndBoard{
    class HostSide final : public UnreliableStreamConnectionPushing{
    public:
        explicit HostSide(CableAndBoard& parent) : m_parent(parent) {}
        virtual size_t unreliable_send(const void* data, size_t bytes) noexcept override{
            std::lock_guard<Mutex> lg(m_parent.m_lock);
            const uint8_t* ptr = (const uint8_t*)data;
            m_parent.m_to_board.insert(m_parent.m_to_board.end(), ptr, ptr + bytes);
            return bytes;
        }
        using UnreliableStreamConnectionPushing::on_unreliable_recv;
    private:
        CableAndBoard& m_parent;
    };
    class BoardSide final : public UnreliableStreamConnectionPolling{
    public:
        explicit BoardSide(CableAndBoard& parent) : m_parent(parent) {}
        virtual size_t unreliable_send(const void* data, size_t bytes) noexcept override{
            {
                std::lock_guard<Mutex> lg(m_parent.m_lock);
                const uint8_t* ptr = (const uint8_t*)data;
                m_parent.m_to_host.insert(m_parent.m_to_host.end(), ptr, ptr + bytes);
            }
            m_parent.m_cv.notify_all();
            return bytes;
        }
        virtual size_t unreliable_recv(void* data, size_t max_bytes, const WallDuration&) noexcept override{
            std::lock_guard<Mutex> lg(m_parent.m_lock);
            const size_t bytes = std::min(max_bytes, m_parent.m_to_board.size());
            std::copy(m_parent.m_to_board.begin(), m_parent.m_to_board.begin() + bytes, (uint8_t*)data);
            m_parent.m_to_board.erase(m_parent.m_to_board.begin(), m_parent.m_to_board.begin() + bytes);
            return bytes;
        }
    private:
        CableAndBoard& m_parent;
    };

public:
    CableAndBoard()
        : m_host(*this)
        , m_board(*this)
        , m_board_thread([this]{ board_loop(); })
        , m_host_thread([this]{ host_loop(); })
    {}
    ~CableAndBoard(){
        m_stopping = true;
        m_board_thread.join();
        {
            std::lock_guard<Mutex> lg(m_lock);
            m_closed = true;
        }
        m_cv.notify_all();
        m_host_thread.join();
    }

    UnreliableStreamConnectionPushing& cable(){ return m_host; }
    FakeRadio& radio(){ return m_radio; }

    void say_goodbye(){
        m_goodbye = true;
    }

private:
    void board_loop(){
        SessionWatcher session(m_board);
        PABotBase2::ReliableStreamConnectionFW stream(session);
        Board board(stream, session, m_radio);
        const auto start = std::chrono::steady_clock::now();
        int64_t last_report = 0;
        while (!m_stopping){
            stream.run_recv_events(WallDuration::zero());
            stream.run_send_events(WallDuration::zero());
            const int64_t now_us = std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - start
            ).count();
            if (now_us - last_report >= 5000){
                last_report = now_us;
                m_radio.report();
            }
            if (m_goodbye.exchange(false)){
                m_radio.connect(false);
                board.on_goodbye(Goodbye::CONSOLE_OFF, true, now_us);
            }
            board.run(now_us);
            bool empty;
            {
                std::lock_guard<Mutex> lg(m_lock);
                empty = m_to_board.empty();
            }
            if (empty){
                std::this_thread::sleep_for(500us);
            }
        }
    }
    void host_loop(){
        std::unique_lock<Mutex> lg(m_lock);
        while (!m_closed){
            if (m_to_host.empty()){
                m_cv.wait(lg);
                continue;
            }
            const std::vector<uint8_t> data(m_to_host.begin(), m_to_host.end());
            m_to_host.clear();
            lg.unlock();
            m_host.on_unreliable_recv(data.data(), data.size());
            lg.lock();
        }
    }

private:
    FakeRadio m_radio;
    Mutex m_lock;
    ConditionVariable m_cv;
    std::deque<uint8_t> m_to_board;
    std::deque<uint8_t> m_to_host;
    std::atomic<bool> m_stopping = false;
    std::atomic<bool> m_goodbye = false;
    bool m_closed = false;
    HostSide m_host;
    BoardSide m_board;
    PoolThread m_board_thread;
    PoolThread m_host_thread;
};


//  The connection of the program on that cable, opened as with a serial port.
class CableConnection final : public PABotBase2::Connection{
public:
    CableConnection(Logger& logger, UnreliableStreamConnectionPushing& cable){
        m_stream = std::make_unique<PABotBase2::ReliableStreamConnection>(
            static_cast<CancellableScope*>(this), logger, false,
            GlobalThreadPools::unlimited_realtime(), cable, 80ms
        );
        if (!m_stream->reset(5s)){
            m_error = "no answer";
            return;
        }
        for (int request : {
            PABB2_CONNECTION_OPCODE_ASK_VERSION,
            PABB2_CONNECTION_OPCODE_ASK_PACKET_SIZE,
            PABB2_CONNECTION_OPCODE_ASK_BUFFER_SLOTS,
        }){
            m_stream->send_request((uint8_t)request);
            m_stream->wait_for_pending();
        }
        if (!m_stream->remote_protocol_is_compatible()){
            m_error = "another protocol";
            return;
        }
        m_device = std::make_unique<PABotBase2::DeviceHandle>(
            static_cast<CancellableScope*>(this), logger, *m_stream
        );
        m_device->connect();
        m_controller_list = m_device->controller_list();
        m_current_controller.store(m_device->refresh_controller_type());
        //  Without a first line the program shows no second one.
        set_status_line0("The board of the test");
        declare_ready();
    }
    ~CableConnection(){
        CableConnection::cancel(nullptr);
        m_device.reset();
        m_stream.reset();
    }
    virtual bool cancel(std::exception_ptr exception = nullptr) noexcept override{
        if (Connection::cancel(std::move(exception))){
            return true;
        }
        m_status.store(Status::NOT_CONNECTED);
        return false;
    }

    const std::string& error() const{
        return m_error;
    }

private:
    std::unique_ptr<PABotBase2::ReliableStreamConnection> m_stream;
    std::string m_error;
};


template <typename Condition>
bool wait_until_true(Condition&& condition){
    for (int c = 0; c < 1000; c++){
        if (condition()){
            return true;
        }
        std::this_thread::sleep_for(5ms);
    }
    return false;
}


class Test_Program : public UnitTest{
public:
    Test_Program()
        : UnitTest("AIPlaysAll::Switch2Wireless - the program with this board")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        using namespace NintendoSwitch;
        Checks checks;
        CableAndBoard board;
        board.radio().connect(true);

        //  Twice: the program that opens the board again is a new session.
        for (int session = 0; session < 2; session++){
            CableConnection connection(logger, board.cable());
            if (!connection.error().empty()){
                return "The connection: " + connection.error();
            }
            checks.same(connection.device().device_name(), DEVICE_NAME, "the name");
            checks.check(connection.device().device_firmware_version() == FIRMWARE_VERSION, "the version");
            checks.check(
                connection.controller_list() == std::vector<ControllerType>{ControllerType::NintendoSwitch2_WirelessProController},
                "the board is a wireless Pro Controller of the Switch 2"
            );
            checks.check(
                connection.current_controller() == ControllerType::NintendoSwitch2_WirelessProController,
                "and it is that from the start"
            );

            NintendoSwitch2::PABotBase2_ProController controller(
                logger, connection, ControllerType::NintendoSwitch2_WirelessProController
            );
            checks.check(controller.get_player_number(scope) == ControllerPlayerNumber::PLAYER1, "the player number");

            //  The colors. The board keeps them, so the second time they are
            //  there already, and the console does not have to be let go.
            const Design design = make_design(0xff0000, 0xffffff, 0x00ff00, 0x0000ff);
            checks.check(put_design_on_board(connection.device(), design), "the board takes the colors");
            checks.check(board.radio().design() == design, "and they are the right ones");
            checks.check(board.radio().designs == 1, "once");
            Design joycon = design;
            joycon.bytes[0] = 0x02;
            checks.check(!put_design_on_board(connection.device(), joycon), "not those of another controller");
            checks.check(board.radio().design() == design && board.radio().designs == 1, "that changes nothing");

            board.radio().forget_seen();
            checks.check(wait_until_true([&]{ return board.radio().seen() == "-"; }), "no button at first");
            controller.issue_buttons(&scope, 100ms, 50ms, 50ms, BUTTON_A);
            controller.issue_buttons(&scope, 100ms, 50ms, 50ms, BUTTON_HOME);
            controller.issue_buttons(&scope, 100ms, 50ms, 50ms, BUTTON_L | BUTTON_R);
            controller.wait_for_all(&scope);
            checks.check(
                wait_until_true([&]{ return board.radio().seen() == "- A - HOME - L+R -"; }),
                "what the console sees: \"" + board.radio().seen() + "\""
            );

            //  More than fits in the queue of the board.
            board.radio().forget_seen();
            for (int c = 0; c < 100; c++){
                controller.issue_buttons(&scope, 20ms, 10ms, 10ms, BUTTON_A);
            }
            controller.wait_for_all(&scope);
            const std::string many = board.radio().seen();
            checks.check(
                std::count(many.begin(), many.end(), 'A') == 100,
                "100 presses: " + std::to_string(std::count(many.begin(), many.end(), 'A'))
            );

            //  Stop in the middle of a long press.
            controller.issue_buttons(&scope, 10s, 10s, 0ms, BUTTON_A);
            checks.check(wait_until_true([&]{ return pressed(board.radio().state()) == "A"; }), "a long press");
            controller.cancel_all_commands();
            checks.check(wait_until_true([&]{ return pressed(board.radio().state()) == "-"; }), "that is stopped");

            //  A player of co-op on this board.
            ProControllerState held;
            held.buttons = BUTTON_A;
            controller.run_controller_input(SwitchInputState(held));
            checks.check(wait_until_true([&]{ return pressed(board.radio().state()) == "A"; }), "co-op holds a button");
            controller.run_controller_input(SwitchInputState());
            checks.check(wait_until_true([&]{ return pressed(board.radio().state()) == "-"; }), "co-op lets it go");

            if (session == 1){
                board.say_goodbye();
                checks.check(
                    wait_until_true([&]{
                        controller.get_player_number(scope);
                        return connection.status_text().find("Console turned off.") != std::string::npos;
                    }),
                    "the program says that the console is off: " + connection.status_text()
                );
                board.radio().connect(true);

                //  Shift + click on "Reset Ctrl.".
                connection.try_set_controller_type(ControllerType::NintendoSwitch2_WirelessProController, true);
                checks.check(wait_until_true([&]{ return !board.radio().paired; }), "the board forgets the console");
            }else{
                //  Close it in the middle of a press.
                controller.issue_buttons(&scope, 10s, 10s, 0ms, BUTTON_A);
                checks.check(wait_until_true([&]{ return pressed(board.radio().state()) == "A"; }), "a press at the end");
            }
        }
        return checks.result();
    }
};


//  The file that the program puts on the board. The library alone does not have
//  the files of the program.
class Test_Firmware : public UnitTest{
public:
    Test_Firmware()
        : UnitTest("AIPlaysAll::Switch2Wireless - the firmware is in the program")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        if (!QFile::exists(":/aiplaysall/shell.qss")){
            return true;
        }
        QFile file(":/aiplaysall/firmware/switch2-wireless-esp32s3.bin");
        if (!file.open(QIODevice::ReadOnly)){
            return std::string("The file is missing.");
        }
        //  An image starts with 0xe9: that of the boot loader at 0, that of the
        //  firmware at 0x10000.
        const QByteArray image = file.readAll();
        for (qsizetype at : {0, 0x10000}){
            if (image.size() <= at || image[at] != '\xe9'){
                return "No image at " + std::to_string(at) + ".";
            }
        }
        if (!image.contains(DEVICE_NAME)){
            return std::string("This firmware has another name.");
        }
        return true;
    }
};


}


void add_tests_Switch2Wireless(UnitTestDatabase& database){
    database.add<Test_Controller>();
    database.add<Test_Console>();
    database.add<Test_Design>();
    database.add<Test_Program>();
    database.add<Test_Firmware>();
}


}
}
