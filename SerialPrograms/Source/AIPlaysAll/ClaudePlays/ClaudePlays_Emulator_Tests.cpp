/*  AIPlaysAll AI Plays: tests of a console that is an emulator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The real emulator with a tiny made-up game (written here: no code, no text
 *  and no picture of a real one), the real controller on it, AI Plays on top of
 *  that, and an AI whose calls are written down here.
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "Controllers/MgbaLink/MgbaLink_Connection.h"
#include "Controllers/MgbaLink/MgbaLink_SharedLink.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/MgbaLink/NintendoSwitch_MgbaLink_ProController.h"
#include "AIPlaysAll/AIPlaysAll_MgbaBuiltIn.h"
#include "AIPlaysAll/AIPlaysAll_PoolThread.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_Emulator.h"
#include "ClaudePlays_Engine.h"
#include "ClaudePlays_Expert.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

using namespace NintendoSwitch;
using std::chrono::milliseconds;

namespace{


//  A game that counts, once in each frame: the frames (at 0xc000, two bytes),
//  those with A held (0xc002) and those with RIGHT held (0xc004). The screen is
//  white, and black once A was held for a frame.
std::vector<uint8_t> counting_game(){
    std::vector<uint8_t> rom(0x8000, 0);
    //  nop;  jp $0150
    const uint8_t entry[] = {0x00, 0xc3, 0x50, 0x01};
    std::copy(std::begin(entry), std::end(entry), rom.begin() + 0x100);
    //  The four bytes by which libmgba knows a Game Boy game.
    const uint8_t mark[] = {0xce, 0xed, 0x66, 0x66};
    std::copy(std::begin(mark), std::end(mark), rom.begin() + 0x104);
    const std::string title = "AIPLAYSALL COUNT";
    std::copy(title.begin(), title.end(), rom.begin() + 0x134);
    rom[0x14a] = 1;
    uint8_t check = 0;
    for (size_t c = 0x134; c < 0x14d; c++){
        check = (uint8_t)(check - rom[c] - 1);
    }
    rom[0x14d] = check;

    std::vector<uint8_t> code;
    const auto put = [&](std::initializer_list<int> bytes){
        for (int byte : bytes){
            code.push_back((uint8_t)byte);
        }
    };
    put({0xf3});                                //  di
    put({0x21, 0x00, 0xc0, 0xaf});              //  ld hl, $c000;  xor a
    put({0x22, 0x22, 0x22, 0x22, 0x22, 0x22});  //  ld (hl+), a    (six times)
    const size_t loop = code.size();
    put({0xf0, 0x44, 0xfe, 0x90, 0x20, 0xfa});  //  until the line is 144
    put({0x21, 0x00, 0xc0});                    //  ld hl, $c000
    put({0x34, 0x20, 0x02, 0x2c, 0x34});        //  inc (hl), and the high byte
    put({0x3e, 0x10, 0xe0, 0x00});              //  the buttons
    put({0xf0, 0x00, 0xf0, 0x00});
    put({0xcb, 0x47, 0x20, 0x08});              //  bit 0, a;  jr nz, +8
    put({0x21, 0x02, 0xc0});                    //  ld hl, $c002
    put({0x34, 0x20, 0x02, 0x2c, 0x34});
    put({0x3e, 0x20, 0xe0, 0x00});              //  the d-pad
    put({0xf0, 0x00, 0xf0, 0x00});
    put({0xcb, 0x47, 0x20, 0x08});
    put({0x21, 0x04, 0xc0});                    //  ld hl, $c004
    put({0x34, 0x20, 0x02, 0x2c, 0x34});
    put({0xfa, 0x02, 0xc0, 0xb7});              //  ld a, ($c002);  or a
    put({0x28, 0x02, 0x3e, 0xff});              //  jr z, +2;  ld a, $ff
    put({0xe0, 0x47});                          //  ldh ($47), a   (the palette)
    put({0xf0, 0x44, 0xfe, 0x90, 0x28, 0xfa});  //  until the line is another
    put({0x18, (int)(uint8_t)(loop - code.size() - 2)});
    std::copy(code.begin(), code.end(), rom.begin() + 0x150);
    return rom;
}


//  The emulator with that game, and a controller on it, as the program has
//  them. (The program's connection is made by its video source.)
struct Emulator{
    std::unique_ptr<MgbaBuiltIn> mgba;
    std::shared_ptr<MgbaLink::Connection> connection;
    MgbaLink::LinkRegistry::Publication publication;
    std::unique_ptr<ProController_MgbaLink> controller;
    std::string error;

    explicit Emulator(Logger& logger){
        std::random_device random;
        const std::string address = "a made-up game " + std::to_string(random());
        MgbaBuiltIn::Options options;
        options.rom_bytes = counting_game();
        options.listen = false;
        mgba = std::make_unique<MgbaBuiltIn>(logger, GlobalThreadPools::unlimited_normal(), std::move(options));
        if (!mgba->ok() || !mgba->attach_local_client()){
            error = "The built-in mGBA did not start: " + mgba->error();
            return;
        }
        connection = std::make_shared<MgbaLink::Connection>(
            logger, GlobalThreadPools::unlimited_normal(), address,
            [this](std::string_view line){ return mgba->command(line); }
        );
        connection->open();
        publication = MgbaLink::link_registry().publish(address, connection);
        controller = std::make_unique<ProController_MgbaLink>(logger, address);
    }
};

class EmulatorConsole : public PlayConsole{
public:
    EmulatorConsole(MgbaBuiltIn& mgba, ProControllerContext& context)
        : m_mgba(mgba)
        , m_context(context)
        , m_emulator(EmulatorSide::of(context.controller()))
    {}

    bool ok() const{ return m_emulator != nullptr; }

    virtual const PadLayout& layout() const override{ return game_boy_layout(); }
    virtual void hold(const PadInput& input, milliseconds duration) override{
        Button buttons = BUTTON_NONE;
        DpadPosition dpad = DPAD_NONE;
        for (const std::string& name : input.buttons){
            if (name == "A"){
                buttons |= BUTTON_A;
            }else if (name == "RIGHT"){
                dpad = DPAD_RIGHT;
            }
        }
        pbf_controller_state(m_context, buttons, dpad, JoystickPosition(0, 0), JoystickPosition(0, 0), duration);
    }
    virtual void mash(const std::string&, milliseconds duration) override{
        pbf_mash_button(m_context, BUTTON_A, duration);
    }
    virtual void wait(milliseconds duration) override{
        pbf_wait(m_context, duration);
    }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        m_context.wait_for_all_requests();
        m_context.wait_for(m_emulator->picture_in());
        const MgbaBuiltIn::Frame frame = m_mgba.latest_frame();
        if (!frame.pixels){
            return false;
        }
        std::vector<uint32_t> pixels = *frame.pixels;
        use(ImageViewRGB32(pixels.data(), frame.width * sizeof(uint32_t), frame.width, frame.height));
        return true;
    }
    virtual std::string read_text(const ImageViewRGB32&) override{ return ""; }

    virtual GameBus* bus() override{ return &m_emulator->bus(); }
    virtual bool stand_still() override{
        m_context.wait_for_all_requests();
        return m_emulator->stand_still();
    }
    virtual void run_on() override{ m_emulator->run_on(); }
    virtual bool can_go_back() const override{ return m_emulator->can_go_back(); }
    virtual bool keep_place(size_t slot) override{
        m_context.wait_for_all_requests();
        return m_emulator->keep_place(slot);
    }
    virtual bool go_back(size_t slot) override{
        m_context.wait_for_all_requests();
        return m_emulator->go_back(slot, [this]{
            pbf_wait(m_context, milliseconds(50));
            m_context.wait_for_all_requests();
        });
    }

private:
    MgbaBuiltIn& m_mgba;
    ProControllerContext& m_context;
    const std::unique_ptr<EmulatorSide> m_emulator;
};

//  What the program knows of that game: its three numbers.
class CountingExpert : public GameExpert{
public:
    explicit CountingExpert(GameBus& bus) : m_bus(bus){}
    virtual std::string name() const override{ return "Counting"; }
    virtual std::string instructions() const override{ return "It counts."; }
    virtual std::string sees() override{
        return "frame " + std::to_string(m_bus.read16(0xc000)) + ", A " + std::to_string(m_bus.read16(0xc002)) + ", RIGHT " +
            std::to_string(m_bus.read16(0xc004));
    }

private:
    GameBus& m_bus;
};

//  The three numbers, from the emulator itself.
struct Counts{
    int frames;
    int a;
    int right;

    static Counts of(const MgbaBuiltIn& mgba){
        const std::vector<uint8_t> bytes = mgba.read_memory(0xc000, 6);
        return Counts{bytes[0] | (bytes[1] << 8), bytes[2] | (bytes[3] << 8), bytes[4] | (bytes[5] << 8)};
    }
    bool operator==(const Counts& other) const = default;
    std::string text() const{
        return "frame " + std::to_string(frames) + ", A " + std::to_string(a) + ", RIGHT " + std::to_string(right);
    }
};


class Test_EmulatorSession : public UnitTest{
public:
    Test_EmulatorSession()
        : UnitTest("AIPlaysAll::ClaudePlays Emulator - a session: the game waits while the AI thinks, holds are exact, going back")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        std::string failures;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += (failures.empty() ? "" : "\n") + what;
            }
        };
        Emulator emulator(logger);
        if (!emulator.error.empty()){
            return UnitTestResult(emulator.error);
        }
        const MgbaBuiltIn& mgba = *emulator.mgba;

        struct TestHost : public Host{
            explicit TestHost(CancellableScope& p_scope) : m_scope(p_scope){}
            virtual void log(const std::string&, Color) override{}
            virtual void show(const std::string&, Color) override{}
            virtual void count(uint64_t, const PlayUsage&) override{}
            virtual CancellableScope& scope() override{ return m_scope; }
            virtual bool asks_to_check() const override{ return false; }
            CancellableScope& m_scope;
        };
        //  The AI thinks for a while each time, and looks at the numbers of the
        //  game before and after that.
        struct ThinkingAi : public Conversation{
            const MgbaBuiltIn& mgba;
            std::vector<PlayCall> calls;
            std::vector<PlayResult> results;
            //  At each turn, before the AI thought and after it.
            std::vector<Counts> before;
            std::vector<Counts> after;
            std::vector<uint64_t> ran;
            milliseconds thinks{150};

            explicit ThinkingAi(const MgbaBuiltIn& p_mgba) : mgba(p_mgba){}
            void add(const std::string& name, const std::string& input){
                PlayCall call;
                call.name = name;
                call.input = input;
                calls.push_back(call);
            }
            virtual void start(const std::string& message) override{ first = message; }
            virtual void say(const std::string&) override{}
            virtual PlayEvent wait(CancellableScope&) override{
                const uint64_t frames = mgba.frames_run();
                before.push_back(Counts::of(mgba));
                std::this_thread::sleep_for(thinks);
                after.push_back(Counts::of(mgba));
                ran.push_back(mgba.frames_run() - frames);
                PlayEvent event;
                event.kind = PlayEvent::Kind::CALL;
                event.call = calls.at(before.size() - 1);
                return event;
            }
            virtual void finish(const PlayCall&, PlayResult result) override{ results.push_back(std::move(result)); }
            virtual PlayUsage usage() const override{ return PlayUsage(); }
            std::string first;
        };

        std::set<int> lengths;
        try{
            ProControllerContext context(scope, *emulator.controller);
            EmulatorConsole console(*emulator.mgba, context);
            if (!console.ok()){
                return UnitTestResult("the controller is not known as one of an mGBA");
            }
            const CartridgeHeader header = read_cartridge_header(*console.bus());
            check(header.game_boy && header.title == "AIPLAYSALL COUNT", "the header: \"" + header.title + "\"");
            check(console.can_go_back(), "it can keep a place");

            GameFacts facts;
            facts.name = "a game made up for the test";
            AnyGameOptions options;
            options.stand_still = true;
            options.go_back = true;
            AnyGame game(console, facts, options, std::make_shared<CountingExpert>(*console.bus()));

            ThinkingAi ai(mgba);
            //  0: RIGHT, five times the same, 6 frames each.
            for (int c = 0; c < 5; c++){
                ai.add("hold", R"({"buttons":["RIGHT"],"ms":101})");
            }
            //  5: a look, that lets nothing go on.
            ai.add("look", "{}");
            //  6: A turns the screen black, and is taken back.
            ai.add("hold", R"({"buttons":["A"],"ms":170})");
            ai.add("wait", R"({"ms":170})");
            ai.add("go_back", R"({"actions":2})");
            //  9: and once more.
            ai.add("hold", R"({"buttons":["A"],"ms":170})");
            ai.add("done", R"({"reached":true,"summary":"Counted."})");
            TestHost host(context);
            const Ending ending = play(host, game, ai, "Count.", Limits());
            check(ending.reached && ending.actions == 10, "the session: " + ending.summary);
            check(ai.first.find("The game, from its memory: frame ") != std::string::npos, "the first message: " + ai.first);

            for (size_t turn = 0; turn < ai.before.size(); turn++){
                check(ai.before[turn] == ai.after[turn] && ai.ran[turn] == 0,
                    "turn " + std::to_string(turn) + ": " + std::to_string(ai.ran[turn]) + " frames ran while the AI thought");
            }
            const std::string all = [&]{
                std::string text;
                for (const PlayResult& result : ai.results){
                    text += "\n- " + result.text;
                }
                return text;
            }();
            if (ai.after.size() != 11 || ai.results.size() != 10){
                return UnitTestResult("not all was played:" + all);
            }
            int fewest = 1000;
            for (size_t turn = 0; turn < 5; turn++){
                const int held = ai.before[turn + 1].right - ai.before[turn].right;
                const int frames = ai.before[turn + 1].frames - ai.before[turn].frames;
                lengths.insert(held);
                check(held == 6, "hold " + std::to_string(turn) + ": " + std::to_string(held) + " frames, not 6");
                check(frames >= held, "hold " + std::to_string(turn) + ": " + std::to_string(frames) + " frames ran for it");
                fewest = std::min(fewest, frames);
            }
            //  The emulator goes on for a few frames around it: it runs two
            //  ahead, and stops when it is told. (More where the computer was
            //  busy: it catches up with the clock. That is not all the time.)
            check(fewest <= 6 + 12, "at least " + std::to_string(fewest) + " frames ran for each hold");
            check(ai.before[6] == ai.before[5], "a look lets nothing go on");
            check(ai.before[7].a == 10, "A is held for " + std::to_string(ai.before[7].a) + " frames, not 10");
            check(ai.before[8].a == ai.before[7].a && ai.before[8].frames >= ai.before[7].frames + 10, "a wait presses nothing");
            check(ai.before[9] == ai.before[6], "back to " + ai.before[9].text() + ", it was " + ai.before[6].text());
            check(ai.before[10].a == 10, "A is held again for " + std::to_string(ai.before[10].a) + " frames");
            check(
                ai.results[6].text.find("Screen: black (") != std::string::npos &&
                ai.results[6].text.find("The game, from its memory: " + ai.before[7].text()) != std::string::npos,
                "the screen is black after A: " + ai.results[6].text
            );
            check(
                ai.results[8].text.find("back to how it was before your last 2 actions") != std::string::npos &&
                ai.results[8].text.find("100% of the picture differs") != std::string::npos &&
                ai.results[8].text.find("The game, from its memory: " + ai.before[6].text()) != std::string::npos,
                "going back: " + ai.results[8].text
            );
            if (!failures.empty()){
                failures += "\nThe results:" + all;
            }

            //  Holds that follow each other: nothing is let go in between.
            {
                console.stand_still();
                const Counts start = Counts::of(mgba);
                PadInput right;
                right.buttons = {"RIGHT"};
                PadInput both;
                both.buttons = {"RIGHT", "A"};
                console.hold(right, milliseconds(168));
                console.hold(both, milliseconds(84));
                console.hold(right, milliseconds(168));
                console.settle();
                console.stand_still();
                const Counts end = Counts::of(mgba);
                check(end.right - start.right == 25 && end.a - start.a == 5,
                    "a jump while running: RIGHT " + std::to_string(end.right - start.right) + " frames and A " +
                    std::to_string(end.a - start.a) + ", not 25 and 5");
            }

            //  The end of a session: the game goes on by itself.
            console.run_on();
            const uint64_t from = mgba.frames_run();
            const WallClock deadline = current_time() + std::chrono::seconds(10);
            while (mgba.frames_run() < from + 5 && current_time() < deadline){
                std::this_thread::sleep_for(milliseconds(5));
            }
            check(mgba.frames_run() >= from + 5, "it goes on by itself in the end");

            //  Stopped while the game stands still: the controller is let go of,
            //  and that ends it too.
            console.stand_still();
        }catch (Exception& e){
            check(false, e.message());
        }
        emulator.controller.reset();
        const uint64_t from = mgba.frames_run();
        const WallClock deadline = current_time() + std::chrono::seconds(10);
        while (mgba.frames_run() < from + 5 && current_time() < deadline){
            std::this_thread::sleep_for(milliseconds(5));
        }
        check(mgba.frames_run() >= from + 5, "it goes on once the controller is gone");
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};


//  The player takes over with the keyboard while the game stands still: it goes
//  on with that very key, and stands still again afterwards.
class Test_EmulatorPlayer : public UnitTest{
public:
    Test_EmulatorPlayer()
        : UnitTest("AIPlaysAll::ClaudePlays Emulator - the player's keys while the game stands still")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        Emulator emulator(logger);
        if (!emulator.error.empty()){
            return UnitTestResult(emulator.error);
        }
        const MgbaBuiltIn& mgba = *emulator.mgba;
        ProController& controller = *emulator.controller;
        const auto until = [](const std::function<bool()>& there){
            const WallClock deadline = current_time() + std::chrono::seconds(10);
            while (!there()){
                if (current_time() > deadline){
                    return false;
                }
                std::this_thread::sleep_for(milliseconds(5));
            }
            return true;
        };
        ProControllerContext context(scope, *emulator.controller);
        EmulatorConsole console(*emulator.mgba, context);
        if (!console.stand_still()){
            return "it does not stand still";
        }
        //  As ProController::run_controller_input() does for a key that goes down
        //  and up. (From the thread of the window.)
        const Counts start = Counts::of(mgba);
        PoolThread window([&]{
            controller.replace_on_next_command();
            controller.issue_full_controller_state(
                nullptr, false, milliseconds(2000),
                BUTTON_A, DPAD_NONE, JoystickPosition(0, 0), JoystickPosition(0, 0)
            );
        });
        window.join();
        if (!until([&]{ return Counts::of(mgba).a >= start.a + 3; })){
            return "the player's key does not reach the game";
        }
        controller.cancel_all_commands();
        //  (The key comes up within the few frames that were granted already.)
        const Counts let_go = Counts::of(mgba);
        if (!until([&]{ return Counts::of(mgba).frames >= let_go.frames + 10; })){
            return "the game does not go on once the key is let go of";
        }
        const Counts up = Counts::of(mgba);
        if (!until([&]{ return Counts::of(mgba).frames >= up.frames + 10; })){
            return "the game does not go on with the player";
        }
        if (Counts::of(mgba).a != up.a){
            return "the key stays down";
        }
        //  He gives it back: the AI thinks on, and plays on.
        if (!console.stand_still()){
            return "it does not stand still again";
        }
        const Counts still = Counts::of(mgba);
        std::this_thread::sleep_for(milliseconds(150));
        if (Counts::of(mgba) != still){
            return "it goes on while the AI thinks";
        }
        PadInput pad;
        pad.buttons = {"RIGHT"};
        console.hold(pad, milliseconds(101));
        console.settle();
        console.stand_still();
        const Counts end = Counts::of(mgba);
        if (end.right != still.right + 6 || end.a != still.a){
            return "the AI's hold after that: " + end.text() + ", from " + still.text();
        }
        return true;
    }
};


}   //  namespace


void add_tests_Emulator(UnitTestDatabase& database){
    database.add<Test_EmulatorSession>();
    database.add<Test_EmulatorPlayer>();
}


}
}
}
