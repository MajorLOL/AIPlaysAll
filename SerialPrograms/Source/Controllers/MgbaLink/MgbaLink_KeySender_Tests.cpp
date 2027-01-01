/*  MgbaLink Key Sender Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <charconv>
#include <chrono>
#include <format>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <thread>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/ConditionVariable.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#ifdef _WIN32
#include "Common/Cpp/Sockets/ServerSocket_WinSocket.h"
#else
#include "Common/Cpp/Sockets/ServerSocket_POSIX.h"
#endif
#include "MgbaLink_Connection.h"
#include "MgbaLink_KeySender.h"
#include "MgbaLink_KeySender_Tests.h"
#include "MgbaLink_Pacer.h"
#include "MgbaLink_SharedLink.h"

namespace PokemonAutomation{
namespace MgbaLink{

namespace{

#ifdef _WIN32
using FakeServerSocket = ServerSocket_WinSocket;
#else
using FakeServerSocket = ServerSocket_POSIX;
#endif

using std::chrono::milliseconds;

//  The fake emulator is about to run this frame until a LOAD or RESET.
constexpr uint64_t BRIDGE_FRAME = 120;
//  The frame the fake emulator is on after a RESET.
constexpr uint64_t RESET_FRAME = 1;


std::string join_lines(const std::vector<std::string>& lines){
    std::string text;
    for (const std::string& line : lines){
        text += text.empty() ? "<" : ", <";
        text += line;
        text += ">";
    }
    return text;
}

//  The number after "<prefix> ", if "line" is that.
std::optional<uint64_t> number_after(std::string_view line, std::string_view prefix){
    if (!line.starts_with(prefix)){
        return std::nullopt;
    }
    std::string_view rest = line.substr(prefix.size());
    uint64_t value = 0;
    std::from_chars_result result = std::from_chars(rest.data(), rest.data() + rest.size(), value);
    if (result.ec != std::errc() || rest.empty()){
        return std::nullopt;
    }
    return value;
}



//  A bridge stand-in that answers every command the controller side sends.
class FakeBridge : public AbstractServerSocket::Listener{
public:
    explicit FakeBridge(ThreadPool& thread_pool)
        : m_server(thread_pool)
    {
        m_server.add_listener(*this);
    }
    ~FakeBridge(){
        m_server.remove_listener(*this);
    }

    //  Listens on a random port in 40000..59999; nullopt if 8 tries fail.
    std::optional<uint16_t> start(){
        std::mt19937 rng{std::random_device{}()};
        for (int attempt = 0; attempt < 8; attempt++){
            uint16_t port = (uint16_t)(40000 + rng() % 20000);
            {
                std::lock_guard<Mutex> lg(m_lock);
                m_listen_error.reset();
            }
            m_server.start("127.0.0.1", port);
            std::unique_lock<Mutex> lg(m_lock);
            m_cv.wait_for(lg, std::chrono::seconds(10), [this]{ return m_listen_error.has_value(); });
            if (m_listen_error && m_listen_error->empty()){
                return port;
            }
        }
        return std::nullopt;
    }

    //  Waits up to 5 s for "line"; then returns every command seen.
    std::vector<std::string> commands_until(std::string_view line){
        std::unique_lock<Mutex> lg(m_lock);
        m_cv.wait_for(lg, std::chrono::seconds(5), [&]{
            return !m_commands.empty() && m_commands.back() == line;
        });
        return m_commands;
    }

private:
    virtual void on_listen_finished(const std::string& error_message) override{
        std::lock_guard<Mutex> lg(m_lock);
        m_listen_error = error_message;
        m_cv.notify_all();
    }
    virtual void on_receive_data(AbstractServerSocket::ConnectionPtr connection, const void* data, size_t bytes) override{
        std::vector<std::string> lines = m_splitter.push(std::string_view(static_cast<const char*>(data), bytes));
        for (const std::string& line : lines){
            {
                std::lock_guard<Mutex> lg(m_lock);
                m_commands.emplace_back(line);
                m_cv.notify_all();
            }
            std::string reply = reply_for(line);
            connection->send(reply.data(), reply.size());
            if (line == "BYE"){
                connection->close();
            }
        }
    }

    //  "LOAD <n>" loads a state taken on frame <n>; any other file fails.
    std::string reply_for(std::string_view line){
        std::lock_guard<Mutex> lg(m_lock);
        if (line == "HELLO 1"){
            return "OK 1 BPRE bridge-0.1 paced\n";
        }
        if (std::optional<uint64_t> grant = number_after(line, "GRANT ")){
            if (m_stuck != 0){
                m_stuck--;
            }else if (*grant != KeySender::RUN_ON_GRANT){
                m_frame = std::max(m_frame, *grant);
                m_paced |= *grant != 0;
            }
            return std::format("OK {}\n", m_frame);
        }
        //  (Not of the protocol either: has the pacer granted since the last
        //  LOAD or RESET?)
        if (line == "PACED"){
            return m_paced ? "OK 1\n" : "OK 0\n";
        }
        //  (Not of the protocol: the emulator does not get to run for so many
        //  GRANTs, on a computer that is too busy.)
        if (std::optional<uint64_t> grants = number_after(line, "STUCK ")){
            m_stuck = *grants;
            return "OK\n";
        }
        if (line.starts_with("LOAD ")){
            m_paced = false;
            std::optional<uint64_t> loaded = number_after(line, "LOAD ");
            if (!loaded){
                return "ERR load failed\n";
            }
            m_frame = *loaded;
            return std::format("OK {}\n", m_frame);
        }
        if (line == "RESET"){
            m_paced = false;
            m_frame = RESET_FRAME;
            return "OK\n";
        }
        if (line.starts_with("KEYS ")){
            return "OK\n";
        }
        if (line == "BYE"){
            return "OK BYE\n";
        }
        return std::format("ERR unknown {}\n", line.substr(0, line.find(' ')));
    }

private:
    FakeServerSocket m_server;
    LineSplitter m_splitter;
    Mutex m_lock;
    ConditionVariable m_cv;
    std::optional<std::string> m_listen_error;
    std::vector<std::string> m_commands;
    uint64_t m_frame = BRIDGE_FRAME;
    uint64_t m_stuck = 0;
    //  A test without a LOAD or RESET has nothing to wait for.
    bool m_paced = true;
};

//  The registry: which connection a lookup finds after publications start
//  and end. Connections are numbered by publish order, from 0.
enum class RegistryStep{
    PUBLISH_FIRST,
    PUBLISH_SECOND,
    END_FIRST,
    END_SECOND,
};
struct RegistryInput{
    std::vector<RegistryStep> steps;
};
struct RegistryExpectation{
    //  The connection found at the end, by number; nullopt = none.
    std::optional<size_t> found;
};
struct RegistryCase{
    std::string name;
    RegistryInput input;
    RegistryExpectation expectation;
};

class Test_Registry : public UnitTest{
public:
    Test_Registry(RegistryCase test_case)
        : UnitTest(std::format("Controllers::MgbaLink - link registry - {}", test_case.name))
        , m_case(std::move(test_case))
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        ThreadPool& thread_pool = GlobalThreadPools::unlimited_normal();
        std::shared_ptr<Connection> connections[2] = {
            std::make_shared<Connection>(logger, thread_pool, "127.0.0.1", 47801),
            std::make_shared<Connection>(logger, thread_pool, "127.0.0.1", 47801),
        };
        LinkRegistry registry;
        LinkRegistry::Publication publications[2];
        for (RegistryStep step : m_case.input.steps){
            switch (step){
            case RegistryStep::PUBLISH_FIRST:
                publications[0] = registry.publish("127.0.0.1:47801", connections[0]);
                break;
            case RegistryStep::PUBLISH_SECOND:
                publications[1] = registry.publish("127.0.0.1:47801", connections[1]);
                break;
            case RegistryStep::END_FIRST:
                publications[0] = LinkRegistry::Publication();
                break;
            case RegistryStep::END_SECOND:
                publications[1] = LinkRegistry::Publication();
                break;
            }
        }
        std::optional<LinkRegistry::Link> link = registry.find("127.0.0.1:47801");
        std::optional<size_t> found;
        if (link){
            found = link->connection == connections[0] ? 0 : 1;
        }
        if (found != m_case.expectation.found){
            auto text = [](std::optional<size_t> x){
                return x ? std::format("connection {}", *x) : std::string("none");
            };
            return std::format("found {}, expected {}", text(found), text(m_case.expectation.found));
        }
        if (registry.find("127.0.0.1:47802")){
            return "found a connection under another address";
        }
        return true;
    }

private:
    RegistryCase m_case;
};


void add_registry_tests(UnitTestDatabase& database){
    const RegistryCase REGISTRY_CASES[] = {
        {
            .name = "nothing published",
            .input = {{}},
            .expectation = {std::nullopt},
        },
        {
            .name = "published",
            .input = {{RegistryStep::PUBLISH_FIRST}},
            .expectation = {0},
        },
        {
            .name = "publication ended",
            .input = {{RegistryStep::PUBLISH_FIRST, RegistryStep::END_FIRST}},
            .expectation = {std::nullopt},
        },
        {
            //  A reconnect publishes before the old publication ends.
            .name = "a newer publication outlives the older one",
            .input = {{RegistryStep::PUBLISH_FIRST, RegistryStep::PUBLISH_SECOND, RegistryStep::END_FIRST}},
            .expectation = {1},
        },
        {
            .name = "the newer publication ended",
            .input = {{RegistryStep::PUBLISH_FIRST, RegistryStep::PUBLISH_SECOND, RegistryStep::END_SECOND}},
            .expectation = {std::nullopt},
        },
    };
    for (const RegistryCase& test_case : REGISTRY_CASES){
        database.add<Test_Registry>(test_case);
    }
}



//  Runs "body" against a fake bridge with a connection to it published
//  under its address in "registry". Returns every command the bridge saw,
//  BYE last; nullopt if no port was free.
template <typename Body>
std::optional<std::vector<std::string>> with_fake_link(Logger& logger, Body&& body){
    ThreadPool& thread_pool = GlobalThreadPools::unlimited_normal();
    FakeBridge bridge(thread_pool);
    std::optional<uint16_t> port = bridge.start();
    if (!port){
        return std::nullopt;
    }
    {
        LinkRegistry registry;
        std::string address = std::format("127.0.0.1:{}", *port);
        std::shared_ptr<Connection> connection = std::make_shared<Connection>(logger, thread_pool, "127.0.0.1", *port);
        connection->open();
        LinkRegistry::Publication publication = registry.publish(address, connection);
        body(thread_pool, registry, address, connection);
    }
    return bridge.commands_until("BYE");
}



//  The pacer: GRANTs that follow app time, two frames ahead.
struct PacerInput{
    milliseconds run_time{};
};
struct PacerExpectation{
    uint64_t first_grant = 0;
    size_t min_grants = 0;
};
struct PacerCase{
    std::string name;
    PacerInput input;
    PacerExpectation expectation;
};

class Test_Pacer : public UnitTest{
public:
    Test_Pacer(PacerCase test_case)
        : UnitTest(std::format("Controllers::MgbaLink - pacer - {}", test_case.name))
        , m_case(std::move(test_case))
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        WallClock start;
        WallClock stop;
        std::optional<std::vector<std::string>> commands = with_fake_link(
            logger,
            [&](ThreadPool& thread_pool, LinkRegistry&, const std::string&, std::shared_ptr<Connection> connection){
                start = current_time();
                {
                    Pacer pacer(logger, thread_pool, connection, FrameClock(start, BRIDGE_FRAME));
                    std::this_thread::sleep_for(m_case.input.run_time);
                }
                stop = current_time();
            }
        );
        if (!commands){
            return UnitTestResult(UnitTestResult::SKIPPED, "No free port for the fake bridge.");
        }
        std::vector<uint64_t> grants;
        for (const std::string& line : *commands){
            if (std::optional<uint64_t> grant = number_after(line, "GRANT ")){
                grants.emplace_back(*grant);
            }
        }
        if (grants.size() < m_case.expectation.min_grants){
            return std::format("{} GRANT(s), expected at least {}: {}", grants.size(), m_case.expectation.min_grants, join_lines(*commands));
        }
        //  The pacer's thread may start a frame or two late on a loaded runner.
        if (grants.front() < m_case.expectation.first_grant || grants.front() > m_case.expectation.first_grant + 2){
            return std::format("first GRANT {}, expected {}..{}", grants.front(), m_case.expectation.first_grant, m_case.expectation.first_grant + 2);
        }
        for (size_t i = 1; i < grants.size(); i++){
            if (grants[i] <= grants[i - 1]){
                return std::format("GRANTs not increasing: {}", join_lines(*commands));
            }
        }
        uint64_t latest = grant_frame(FrameClock(start, BRIDGE_FRAME), stop, KeySchedule::LEAD_FRAMES);
        if (grants.back() > latest){
            return std::format("last GRANT {} is past {}, the grant at the time the pacer stopped", grants.back(), latest);
        }
        return true;
    }

private:
    PacerCase m_case;
};


//  A pacer that holds the emulator still says so again and again, and grants
//  nothing.
class Test_PacerHolds : public UnitTest{
public:
    Test_PacerHolds()
        : UnitTest("Controllers::MgbaLink - pacer - it keeps an emulator standing still")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::optional<std::vector<std::string>> commands = with_fake_link(
            logger,
            [&](ThreadPool& thread_pool, LinkRegistry&, const std::string&, std::shared_ptr<Connection> connection){
                Pacer pacer(logger, thread_pool, connection, Pacer::HoldStill(), milliseconds(20));
                std::this_thread::sleep_for(milliseconds(400));
            }
        );
        if (!commands){
            return UnitTestResult(UnitTestResult::SKIPPED, "No free port for the fake bridge.");
        }
        size_t holds = 0;
        for (const std::string& line : *commands){
            if (line == "GRANT 0"){
                holds++;
            }else if (line.starts_with("GRANT ")){
                return "it granted frames: " + join_lines(*commands);
            }
        }
        //  (20 of them on a computer that has nothing else to do.)
        return holds >= 2 && holds <= 20
            ? UnitTestResult(true)
            : UnitTestResult(std::format("it said so {} times", holds));
    }
};


//  A pacer that waits for the keys after a press grants nothing past its end.
class Test_PacerWaits : public UnitTest{
public:
    Test_PacerWaits()
        : UnitTest("Controllers::MgbaLink - pacer - it waits at the end of a press")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        constexpr uint64_t UNTIL = BRIDGE_FRAME + 5;
        std::string wrong;
        std::optional<std::vector<std::string>> commands = with_fake_link(
            logger,
            [&](ThreadPool& thread_pool, LinkRegistry&, const std::string&, std::shared_ptr<Connection> connection){
                Pacer pacer(
                    logger, thread_pool, connection, FrameClock(current_time(), BRIDGE_FRAME),
                    Pacer::DEFAULT_PERIOD, UNTIL
                );
                std::this_thread::sleep_for(milliseconds(300));
                const uint64_t waits_at = pacer.pause().value_or(0);
                if (waits_at > UNTIL){
                    wrong += std::format("it granted {}; ", waits_at);
                }
                std::this_thread::sleep_for(milliseconds(100));
                if (pacer.pause().value_or(0) != waits_at){
                    wrong += "it grants while it is paused; ";
                }
                connection->command("GRANT 0");
                pacer.resume(std::nullopt);
                //  (300 ms is 18 frames: it goes on at once.)
                const WallClock deadline = current_time() + std::chrono::seconds(10);
                uint64_t granted = 0;
                while (granted <= UNTIL && current_time() < deadline){
                    std::this_thread::sleep_for(milliseconds(5));
                    granted = pacer.pause().value_or(0);
                    pacer.resume(std::nullopt);
                }
                if (granted <= UNTIL){
                    wrong += "it does not go on; ";
                }
            }
        );
        if (!commands){
            return UnitTestResult(UnitTestResult::SKIPPED, "No free port for the fake bridge.");
        }
        for (const std::string& line : *commands){
            if (line == "GRANT 0"){
                break;
            }
            if (number_after(line, "GRANT ").value_or(0) > UNTIL){
                wrong += "the bridge saw " + line + "; ";
            }
        }
        return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong + join_lines(*commands));
    }
};


//  Keys that never come do not keep the emulator waiting for ever.
class Test_PacerGoesOn : public UnitTest{
public:
    Test_PacerGoesOn()
        : UnitTest("Controllers::MgbaLink - pacer - it does not wait for ever at the end of a press")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        constexpr uint64_t UNTIL = BRIDGE_FRAME + 5;
        const WallClock start = current_time();
        WallDuration waited{};
        std::optional<uint64_t> frame;
        std::optional<std::vector<std::string>> commands = with_fake_link(
            logger,
            [&](ThreadPool& thread_pool, LinkRegistry&, const std::string&, std::shared_ptr<Connection> connection){
                Pacer pacer(
                    logger, thread_pool, connection, FrameClock(start, BRIDGE_FRAME),
                    Pacer::DEFAULT_PERIOD, UNTIL
                );
                while (frame.value_or(0) <= UNTIL && current_time() < start + std::chrono::seconds(20)){
                    std::this_thread::sleep_for(milliseconds(20));
                    frame = parse_ok_frame_reply(connection->command("GRANT 0"));
                }
                waited = current_time() - start;
            }
        );
        if (!commands){
            return UnitTestResult(UnitTestResult::SKIPPED, "No free port for the fake bridge.");
        }
        if (frame.value_or(0) <= UNTIL){
            return std::format("it still waits on frame {}", frame.value_or(0));
        }
        if (waited < Pacer::KEYS_PATIENCE){
            return std::format("it waited {} ms", std::chrono::duration_cast<milliseconds>(waited).count());
        }
        return true;
    }
};


void add_pacer_tests(UnitTestDatabase& database){
    database.add<Test_PacerHolds>();
    database.add<Test_PacerWaits>();
    database.add<Test_PacerGoesOn>();
    const PacerCase PACER_CASES[] = {
        {
            //  About 18 frames in 300 ms, one GRANT per new frame. The pacer
            //  thread runs on the real clock and the unit tests run side by
            //  side, so on a loaded runner it may wake only a few times: ask
            //  for 3. What it must never do (grant ahead of app time, or not
            //  in order) is checked exactly.
            .name = "grants follow app time",
            .input = {milliseconds(300)},
            .expectation = {.first_grant = BRIDGE_FRAME + 2, .min_grants = 3},
        },
    };
    for (const PacerCase& test_case : PACER_CASES){
        database.add<Test_Pacer>(test_case);
    }
}



//  The key sender: what reaches the bridge for a sequence of pushes.
enum class SenderStep{
    PUSH,
    WAIT_FOR_ALL,
    CANCEL,
    //  This thread does not get to run for "duration".
    LATE,
};
struct SenderAction{
    SenderStep step = SenderStep::PUSH;
    uint16_t mask = 0;
    milliseconds duration{};
};
struct SenderInput{
    bool published = true;
    std::vector<SenderAction> actions;
};
struct SenderExpectation{
    //  "KEYS +<frames after the first KEYS> <mask>", the anchoring
    //  "GRANT 0" and the closing run-on grant, in order; or "no connection".
    std::vector<std::string> commands;
    //  The run lasts no longer than this (a cancel cuts a long hold).
    milliseconds max_run_time{};
    //  How many frames later than in "commands" a KEYS may come: the steps
    //  run on the real clock, and on a loaded machine (the unit tests run side
    //  by side) a step can start a frame or two late. Never earlier.
    uint64_t late_frames = 2;
};
struct SenderCase{
    std::string name;
    SenderInput input;
    SenderExpectation expectation;
};

SenderAction push(uint16_t mask, int ms){
    return SenderAction{SenderStep::PUSH, mask, milliseconds(ms)};
}
SenderAction wait_for_all(){
    return SenderAction{SenderStep::WAIT_FOR_ALL, 0, milliseconds(0)};
}
SenderAction cancel(){
    return SenderAction{SenderStep::CANCEL, 0, milliseconds(0)};
}
SenderAction late(int ms){
    return SenderAction{SenderStep::LATE, 0, milliseconds(ms)};
}

void run_actions(KeySender& sender, const std::vector<SenderAction>& actions){
    for (const SenderAction& action : actions){
        switch (action.step){
        case SenderStep::PUSH:
            sender.push(nullptr, action.mask, action.duration);
            break;
        case SenderStep::WAIT_FOR_ALL:
            sender.wait_for_all(nullptr);
            break;
        case SenderStep::CANCEL:
            sender.cancel();
            break;
        case SenderStep::LATE:
            std::this_thread::sleep_for(action.duration);
            break;
        }
    }
}

//  Keeps KEYS (frames relative to the first one), "GRANT 0" and the
//  run-on grant; drops the pacer's grants and the session lines. Also
//  returns the first KEYS frame.
std::vector<std::string> relative_keys(const std::vector<std::string>& commands, std::optional<uint64_t>& first_frame){
    std::vector<std::string> kept;
    const std::string run_on = std::format("GRANT {}", KeySender::RUN_ON_GRANT);
    for (const std::string& line : commands){
        if (line == "GRANT 0" || line == run_on){
            kept.emplace_back(line == run_on ? "GRANT run-on" : line);
            continue;
        }
        std::optional<uint64_t> frame = number_after(line, "KEYS ");
        if (!frame){
            continue;
        }
        if (!first_frame){
            first_frame = frame;
        }
        std::string_view mask = std::string_view(line).substr(line.rfind(' ') + 1);
        kept.emplace_back(std::format("KEYS +{} {}", *frame - *first_frame, mask));
    }
    return kept;
}

//  "seen" is "expected", except that each "KEYS +<n> <mask>" may be up to
//  "late_frames" frames later.
bool same_within(const std::vector<std::string>& seen, const std::vector<std::string>& expected, uint64_t late_frames){
    if (seen.size() != expected.size()){
        return false;
    }
    for (size_t c = 0; c < seen.size(); c++){
        if (seen[c] == expected[c]){
            continue;
        }
        std::optional<uint64_t> got = number_after(seen[c], "KEYS +");
        std::optional<uint64_t> want = number_after(expected[c], "KEYS +");
        if (!got || !want || *got < *want || *got > *want + late_frames){
            return false;
        }
        //  The same keys.
        if (seen[c].substr(seen[c].rfind(' ')) != expected[c].substr(expected[c].rfind(' '))){
            return false;
        }
    }
    return true;
}

class Test_Sender : public UnitTest{
public:
    Test_Sender(SenderCase test_case)
        : UnitTest(std::format("Controllers::MgbaLink - key sender - {}", test_case.name))
        , m_case(std::move(test_case))
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        WallClock start = current_time();
        std::vector<std::string> results;
        std::optional<std::vector<std::string>> commands = with_fake_link(
            logger,
            [&](ThreadPool& thread_pool, LinkRegistry& registry, const std::string& address, std::shared_ptr<Connection>){
                LinkRegistry other;
                KeySender sender(logger, thread_pool, m_case.input.published ? registry : other, address);
                try{
                    run_actions(sender, m_case.input.actions);
                }catch (ConnectionException&){
                    results.emplace_back("no connection");
                }
            }
        );
        milliseconds run_time = std::chrono::duration_cast<milliseconds>(current_time() - start);
        if (!commands){
            return UnitTestResult(UnitTestResult::SKIPPED, "No free port for the fake bridge.");
        }
        std::optional<uint64_t> first_frame;
        std::vector<std::string> kept = relative_keys(*commands, first_frame);
        results.insert(results.end(), kept.begin(), kept.end());
        if (!same_within(results, m_case.expectation.commands, m_case.expectation.late_frames)){
            return std::format("the bridge saw {}, expected {} (each KEYS up to {} frames later)", join_lines(results), join_lines(m_case.expectation.commands), m_case.expectation.late_frames);
        }
        //  Anchored at BRIDGE_FRAME, the first state starts two frames
        //  later (a few more on a loaded machine).
        if (first_frame && (*first_frame < BRIDGE_FRAME + 2 || *first_frame > BRIDGE_FRAME + 6)){
            return std::format("first KEYS on frame {}, expected {}..{}", *first_frame, BRIDGE_FRAME + 2, BRIDGE_FRAME + 6);
        }
        if (run_time > m_case.expectation.max_run_time){
            return std::format("took {} ms, expected at most {} ms", run_time.count(), m_case.expectation.max_run_time.count());
        }
        return true;
    }

private:
    SenderCase m_case;
};


void add_sender_tests(UnitTestDatabase& database){
    const SenderCase SENDER_CASES[] = {
        {
            .name = "press and release",
            .input = {.actions = {push(GBA_KEY_A, 80), push(GBA_KEY_NONE, 80), wait_for_all()}},
            .expectation = {
                .commands = {"GRANT 0", "KEYS +0 1", "KEYS +5 0", "GRANT run-on"},
                .max_run_time = milliseconds(2000),
            },
        },
        {
            .name = "wait for all releases a held key",
            .input = {.actions = {push(GBA_KEY_START, 80), wait_for_all()}},
            .expectation = {
                .commands = {"GRANT 0", "KEYS +0 8", "KEYS +5 0", "GRANT run-on"},
                .max_run_time = milliseconds(2000),
            },
        },
        {
            //  50 ms is 2.99 frames; ends are placed from app time, so two
            //  holds of A take 6 frames, not 3 + 3 rounded separately.
            .name = "same keys are one command",
            .input = {.actions = {push(GBA_KEY_A, 50), push(GBA_KEY_A, 50), push(GBA_KEY_NONE, 50), wait_for_all()}},
            .expectation = {
                .commands = {"GRANT 0", "KEYS +0 1", "KEYS +6 0", "GRANT run-on"},
                .max_run_time = milliseconds(2000),
            },
        },
        {
            //  Up is held from frame +10 on, two states after A. Ends are
            //  placed from app time: 3 x 80 ms is 14.33 frames, so Up is
            //  released on +14, not on 3 x 5 = +15.
            .name = "a later state waits for its turn",
            .input = {.actions = {push(GBA_KEY_A, 80), push(GBA_KEY_NONE, 80), push(GBA_KEY_UP, 80), wait_for_all()}},
            .expectation = {
                .commands = {"GRANT 0", "KEYS +0 1", "KEYS +5 0", "KEYS +10 64", "KEYS +14 0", "GRANT run-on"},
                .max_run_time = milliseconds(2000),
            },
        },
        {
            //  The emulator waits at the end of a press for what comes next: A
            //  and B take exactly their 6 frames, a whole 200 ms late.
            .name = "a late release does not make a press longer",
            .input = {.actions = {push(GBA_KEY_A, 100), late(300), push(GBA_KEY_B, 100), late(300), wait_for_all()}},
            .expectation = {
                .commands = {"GRANT 0", "KEYS +0 1", "KEYS +6 2", "KEYS +12 0", "GRANT run-on"},
                .max_run_time = milliseconds(10000),
                .late_frames = 0,
            },
        },
    };
    for (const SenderCase& test_case : SENDER_CASES){
        database.add<Test_Sender>(test_case);
    }
}

void add_sender_cancel_tests(UnitTestDatabase& database){
    const SenderCase SENDER_CASES[] = {
        {
            //  A 3 s hold, cancelled at once: released one frame later, or
            //  a few frames later on a loaded machine. Without the cancel
            //  the release would be on +180.
            .name = "cancel releases at once",
            .input = {.actions = {push(GBA_KEY_B, 3000), cancel(), wait_for_all()}},
            .expectation = {
                .commands = {"GRANT 0", "KEYS +0 2", "KEYS +1 0", "GRANT run-on"},
                .max_run_time = milliseconds(1500),
                .late_frames = 5,
            },
        },
        {
            .name = "no connection published",
            .input = {.published = false, .actions = {push(GBA_KEY_A, 80)}},
            .expectation = {
                .commands = {"no connection"},
                .max_run_time = milliseconds(2000),
            },
        },
    };
    for (const SenderCase& test_case : SENDER_CASES){
        database.add<Test_Sender>(test_case);
    }
}



//  LOAD and RESET: the emulator jumps to another frame, so the sender
//  re-anchors its clock there. Every KEYS and GRANT after the jump is on
//  the new timeline, and nothing queued for the old one plays.
enum class ReanchorStep{
    PUSH,
    WAIT_FOR_ALL,
    LOAD,
    //  A LOAD from another thread, 100 ms after the step.
    LOAD_LATER,
    RESET,
};
struct ReanchorAction{
    ReanchorStep step = ReanchorStep::PUSH;
    uint16_t mask = 0;
    milliseconds duration{};
    std::string file = {};
};
struct ReanchorInput{
    std::vector<ReanchorAction> actions;
};
struct ReanchorExpectation{
    //  "KEYS <mask>", "GRANT 0", "LOAD <file>", "RESET" and "GRANT run-on",
    //  in order.
    std::vector<std::string> commands;
    //  How many steps threw ConnectionException.
    size_t failed_steps = 0;
    milliseconds max_run_time{};
};
struct ReanchorCase{
    std::string name;
    ReanchorInput input;
    ReanchorExpectation expectation;
};

ReanchorAction hold(uint16_t mask, int ms){
    return ReanchorAction{.step = ReanchorStep::PUSH, .mask = mask, .duration = milliseconds(ms)};
}
ReanchorAction finish(){
    return ReanchorAction{.step = ReanchorStep::WAIT_FOR_ALL};
}
ReanchorAction load(std::string file){
    return ReanchorAction{.step = ReanchorStep::LOAD, .file = std::move(file)};
}
ReanchorAction load_later(std::string file){
    return ReanchorAction{.step = ReanchorStep::LOAD_LATER, .file = std::move(file)};
}
ReanchorAction reset(){
    return ReanchorAction{.step = ReanchorStep::RESET};
}

void run_reanchor_actions(
    const std::vector<ReanchorAction>& actions,
    KeySender& sender, ThreadPool& thread_pool,
    std::vector<std::string>& results
){
    AsyncTask later;
    for (const ReanchorAction& action : actions){
        try{
            switch (action.step){
            case ReanchorStep::PUSH:
                sender.push(nullptr, action.mask, action.duration);
                break;
            case ReanchorStep::WAIT_FOR_ALL:
                sender.wait_for_all(nullptr);
                break;
            case ReanchorStep::LOAD:
                sender.jump(JumpCommand::load_state(action.file));
                break;
            case ReanchorStep::LOAD_LATER:
                later = thread_pool.dispatch_now_blocking([&sender, file = action.file]{
                    std::this_thread::sleep_for(milliseconds(100));
                    sender.jump(JumpCommand::load_state(file));
                });
                break;
            case ReanchorStep::RESET:
                sender.jump(JumpCommand::reset());
                break;
            }
        }catch (ConnectionException&){
            results.emplace_back("error");
        }
    }
    later.wait_and_ignore_exceptions();
}

//  The pacer grants on a thread of its own, and nothing while keys are sent.
//  When its first turn falls in such a moment, a computer that is busy with
//  other tests can keep it waiting for the next one for longer than a short
//  case takes (a build of 29 December 2026: no GRANT in 0.13 s, and the test
//  failed). So the case ends when the first GRANT is there; one that never
//  comes still fails it.
void wait_for_the_pacer(Connection& connection){
    const WallClock give_up = current_time() + std::chrono::seconds(5);
    try{
        while (connection.command("PACED") != "OK 1" && current_time() < give_up){
            std::this_thread::sleep_for(milliseconds(5));
        }
    }catch (ConnectionException&){}
}

//  Checks the frames of every KEYS and pacer GRANT against the timeline
//  they belong to, and keeps the other commands and the KEYS masks in
//  order (see ReanchorExpectation).
class TimelineCheck{
public:
    void read(const std::string& line){
        if (line == "GRANT 0"){
            m_kept.emplace_back(line);
            start_timeline();
        }else if (line == std::format("GRANT {}", KeySender::RUN_ON_GRANT)){
            m_kept.emplace_back("GRANT run-on");
        }else if (line.starts_with("LOAD ") || line == "RESET"){
            m_kept.emplace_back(line);
            m_jumped = true;
            m_grants_since_jump = 0;
            m_next_anchor = line == "RESET" ? std::optional<uint64_t>(RESET_FRAME) : number_after(line, "LOAD ");
        }else if (std::optional<uint64_t> grant = number_after(line, "GRANT ")){
            check_on_timeline(line, *grant);
            m_grants_since_jump++;
        }else if (std::optional<uint64_t> frame = number_after(line, "KEYS ")){
            read_keys(line, *frame);
        }
    }

    //  Empty if every frame fits.
    std::string error() const{
        //  The pacer runs again after every LOAD or RESET, failed or not.
        if (m_error.empty() && m_jumped && m_grants_since_jump == 0){
            return "no GRANT after the last LOAD or RESET: mGBA stays stalled";
        }
        return m_error;
    }
    const std::vector<std::string>& kept() const{
        return m_kept;
    }

private:
    //  Generous: a short case never runs a second past its anchor.
    static constexpr uint64_t MAX_FRAMES_PAST_ANCHOR = 60;

    void start_timeline(){
        if (!m_next_anchor){
            return;
        }
        m_anchor = *m_next_anchor;
        m_next_anchor.reset();
        m_reanchored = true;
        m_last_keys_frame.reset();
    }
    void check_on_timeline(std::string_view line, uint64_t frame){
        if (m_error.empty() && (frame < m_anchor || frame > m_anchor + MAX_FRAMES_PAST_ANCHOR)){
            m_error = std::format("<{}> is off the timeline anchored at frame {}", line, m_anchor);
        }
    }
    void read_keys(const std::string& line, uint64_t frame){
        check_on_timeline(line, frame);
        std::string_view mask = std::string_view(line).substr(line.rfind(' ') + 1);
        //  The release that starts a new timeline is on its first frame.
        if (m_error.empty() && m_reanchored && !m_last_keys_frame && mask == "0" && frame != m_anchor){
            m_error = std::format("<{}>: the release after a jump is not on frame {}", line, m_anchor);
        }
        if (m_error.empty() && m_last_keys_frame && frame <= *m_last_keys_frame){
            m_error = std::format("<{}> is not after the KEYS before it", line);
        }
        m_last_keys_frame = frame;
        m_kept.emplace_back(std::format("KEYS {}", mask));
    }

    std::vector<std::string> m_kept;
    std::string m_error;
    uint64_t m_anchor = BRIDGE_FRAME;
    std::optional<uint64_t> m_next_anchor;
    bool m_reanchored = false;
    std::optional<uint64_t> m_last_keys_frame;
    bool m_jumped = false;
    size_t m_grants_since_jump = 0;
};

class Test_Reanchor : public UnitTest{
public:
    Test_Reanchor(ReanchorCase test_case)
        : UnitTest(std::format("Controllers::MgbaLink - key sender re-anchor - {}", test_case.name))
        , m_case(std::move(test_case))
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        WallClock start = current_time();
        milliseconds run_time{};
        std::vector<std::string> results;
        std::optional<std::vector<std::string>> commands = with_fake_link(
            logger,
            [&](ThreadPool& thread_pool, LinkRegistry& registry, const std::string& address, std::shared_ptr<Connection> connection){
                KeySender sender(logger, thread_pool, registry, address);
                run_reanchor_actions(m_case.input.actions, sender, thread_pool, results);
                run_time = std::chrono::duration_cast<milliseconds>(current_time() - start);
                wait_for_the_pacer(*connection);
            }
        );
        if (!commands){
            return UnitTestResult(UnitTestResult::SKIPPED, "No free port for the fake bridge.");
        }
        TimelineCheck check;
        for (const std::string& line : *commands){
            check.read(line);
        }
        if (!check.error().empty()){
            return std::format("{}: {}", check.error(), join_lines(*commands));
        }
        const std::vector<std::string>& kept = check.kept();
        if (results.size() != m_case.expectation.failed_steps){
            return std::format("{} step(s) threw, expected {}", results.size(), m_case.expectation.failed_steps);
        }
        if (kept != m_case.expectation.commands){
            return std::format("the bridge saw {}, expected {}", join_lines(kept), join_lines(m_case.expectation.commands));
        }
        if (run_time > m_case.expectation.max_run_time){
            return std::format("took {} ms, expected at most {} ms", run_time.count(), m_case.expectation.max_run_time.count());
        }
        return true;
    }

private:
    ReanchorCase m_case;
};


//  AIPlaysAll: the emulator stands still while somebody thinks, and goes on
//  with the next keys.
enum class StandStep{
    PUSH,
    WAIT_FOR_ALL,
    STAND_STILL,
    THINK,
    CANCEL,
    LOAD,
    RUN_ON,
};
struct StandAction{
    StandStep step = StandStep::PUSH;
    uint16_t mask = 0;
    milliseconds duration{};
    std::string file = {};
};
struct StandCase{
    std::string name;
    std::vector<StandAction> actions;
    //  "KEYS <mask>", "hold" (one GRANT 0 or more in a row), "[" and "]" around
    //  the time that somebody thinks, and the rest as it is sent. The grants of
    //  the pacer only where none may be: "run" in that time, or after it and
    //  before the first keys.
    std::vector<std::string> commands;
    //  What is_standing_still() says at the end.
    bool stands_at_end = false;
};

StandAction stand_push(uint16_t mask, int ms){
    return StandAction{.step = StandStep::PUSH, .mask = mask, .duration = milliseconds(ms)};
}
StandAction stand_step(StandStep step){
    return StandAction{.step = step, .duration = milliseconds(100)};
}

class Test_StandStill : public UnitTest{
public:
    Test_StandStill(StandCase test_case)
        : UnitTest(std::format("Controllers::MgbaLink - key sender stands still - {}", test_case.name))
        , m_case(std::move(test_case))
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string wrong;
        std::optional<std::vector<std::string>> commands = with_fake_link(
            logger,
            [&](ThreadPool& thread_pool, LinkRegistry& registry, const std::string& address, std::shared_ptr<Connection> connection){
                //  Between the commands of the sender. (The bridge does not know it.)
                auto note = [&](const std::string& word){
                    try{
                        connection->command("NOTE " + word);
                    }catch (ConnectionException&){}
                };
                LinkRegistry nowhere;
                KeySender lost(logger, thread_pool, nowhere, address);
                if (lost.stand_still() || lost.is_standing_still()){
                    wrong += "it stands still without a connection; ";
                }
                lost.run_on();
                KeySender sender(logger, thread_pool, registry, address);
                for (const StandAction& action : m_case.actions){
                    switch (action.step){
                    case StandStep::PUSH:
                        sender.push(nullptr, action.mask, action.duration);
                        break;
                    case StandStep::WAIT_FOR_ALL:
                        sender.wait_for_all(nullptr);
                        break;
                    case StandStep::STAND_STILL:
                        if (!sender.stand_still() || !sender.is_standing_still()){
                            wrong += "it does not stand still; ";
                        }
                        break;
                    case StandStep::THINK:
                        note("[");
                        std::this_thread::sleep_for(action.duration);
                        note("]");
                        break;
                    case StandStep::CANCEL:
                        sender.cancel();
                        break;
                    case StandStep::LOAD:
                        try{
                            sender.jump(JumpCommand::load_state(action.file));
                        }catch (ConnectionException&){}
                        break;
                    case StandStep::RUN_ON:
                        sender.run_on();
                        //  (The pacer's own thread may take a moment to grant.)
                        std::this_thread::sleep_for(action.duration);
                        break;
                    }
                }
                if (sender.is_standing_still() != m_case.stands_at_end){
                    wrong += m_case.stands_at_end ? "it no longer stands still; " : "it still stands still; ";
                }
            }
        );
        if (!commands){
            return UnitTestResult(UnitTestResult::SKIPPED, "No free port for the fake bridge.");
        }
        std::vector<std::string> kept;
        bool no_grants = false;
        for (const std::string& line : *commands){
            if (line == "GRANT 0"){
                if (kept.empty() || kept.back() != "hold"){
                    kept.emplace_back("hold");
                }
            }else if (line == std::format("GRANT {}", KeySender::RUN_ON_GRANT)){
                kept.emplace_back("run-on");
            }else if (line.starts_with("GRANT ")){
                if (no_grants && kept.back() != "run"){
                    kept.emplace_back("run");
                }
            }else if (line.starts_with("KEYS ")){
                kept.emplace_back("KEYS " + line.substr(line.rfind(' ') + 1));
                no_grants = false;
            }else if (line.starts_with("LOAD ")){
                kept.emplace_back(line);
            }else if (line.starts_with("NOTE ")){
                kept.emplace_back(line.substr(5));
                no_grants = true;
            }
        }
        if (!wrong.empty()){
            return UnitTestResult(wrong + join_lines(*commands));
        }
        if (kept != m_case.commands){
            return std::format("the bridge saw {}, expected {}", join_lines(kept), join_lines(m_case.commands));
        }
        return true;
    }

private:
    StandCase m_case;
};

//  An emulator that lags behind app time still gets to the end of what was sent
//  before it stands still.
class Test_StandStillLagging : public UnitTest{
public:
    Test_StandStillLagging()
        : UnitTest("Controllers::MgbaLink - key sender stands still - an emulator that lags behind gets there first")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string wrong;
        std::optional<std::vector<std::string>> commands = with_fake_link(
            logger,
            [&](ThreadPool& thread_pool, LinkRegistry& registry, const std::string& address, std::shared_ptr<Connection> connection){
                KeySender sender(logger, thread_pool, registry, address);
                sender.push(nullptr, GBA_KEY_A, milliseconds(80));
                connection->command("STUCK 14");
                sender.wait_for_all(nullptr);
                if (!sender.stand_still()){
                    wrong += "it does not stand still; ";
                }
                const uint64_t frame = parse_ok_frame_reply(connection->command("GRANT 0")).value_or(0);
                //  "<frame> 1\n<frame> 0\n": the release lasts one frame.
                const std::string log = sender.input_log_text();
                const uint64_t release = number_after(
                    std::string_view(log).substr(0, log.rfind(' ')).substr(log.find('\n') + 1), ""
                ).value_or(0);
                if (release == 0 || frame < release + 1){
                    wrong += std::format("it stands on frame {}, A is released on {}; ", frame, release);
                }
            }
        );
        if (!commands){
            return UnitTestResult(UnitTestResult::SKIPPED, "No free port for the fake bridge.");
        }
        return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong + join_lines(*commands));
    }
};

void add_stand_still_tests(UnitTestDatabase& database){
    database.add<Test_StandStillLagging>();
    const StandCase CASES[] = {
        {
            //  Nothing is granted meanwhile, and the next keys are there before
            //  the first grant.
            .name = "the next keys end it",
            .actions = {
                stand_push(GBA_KEY_A, 80), stand_step(StandStep::WAIT_FOR_ALL),
                stand_step(StandStep::STAND_STILL), stand_step(StandStep::THINK), stand_step(StandStep::STAND_STILL),
                stand_push(GBA_KEY_B, 80), stand_step(StandStep::WAIT_FOR_ALL),
            },
            .commands = {"hold", "KEYS 1", "KEYS 0", "hold", "[", "]", "hold", "KEYS 2", "KEYS 0", "run-on"},
        },
        {
            .name = "a cancel ends it",
            .actions = {
                stand_push(GBA_KEY_A, 80), stand_step(StandStep::WAIT_FOR_ALL),
                stand_step(StandStep::STAND_STILL), stand_step(StandStep::THINK),
                stand_step(StandStep::CANCEL),
            },
            .commands = {"hold", "KEYS 1", "KEYS 0", "hold", "[", "]", "hold", "KEYS 0", "run-on"},
        },
        {
            .name = "a load leaves it standing, on the new frame",
            .actions = {
                stand_push(GBA_KEY_A, 80), stand_step(StandStep::WAIT_FOR_ALL),
                stand_step(StandStep::STAND_STILL),
                StandAction{.step = StandStep::LOAD, .file = "9000"},
                stand_step(StandStep::THINK),
            },
            .commands = {"hold", "KEYS 1", "KEYS 0", "hold", "LOAD 9000", "hold", "KEYS 0", "[", "]", "hold", "run-on"},
            .stands_at_end = true,
        },
        {
            .name = "a load that fails leaves it standing",
            .actions = {
                stand_step(StandStep::STAND_STILL),
                StandAction{.step = StandStep::LOAD, .file = "missing"},
                stand_step(StandStep::THINK),
            },
            .commands = {"hold", "LOAD missing", "[", "]", "hold", "run-on"},
            .stands_at_end = true,
        },
        {
            .name = "running on by itself",
            .actions = {
                stand_push(GBA_KEY_A, 80), stand_step(StandStep::WAIT_FOR_ALL),
                stand_step(StandStep::STAND_STILL), stand_step(StandStep::THINK),
                stand_step(StandStep::RUN_ON), stand_push(GBA_KEY_NONE, 100), stand_step(StandStep::WAIT_FOR_ALL),
            },
            .commands = {"hold", "KEYS 1", "KEYS 0", "hold", "[", "]", "hold", "run", "KEYS 0", "run-on"},
        },
        {
            //  A key that was held when it began: released, on a frame that
            //  comes soon (not where the clock of before would be by now).
            .name = "the end of the program while it stands still with a key held",
            .actions = {
                stand_push(GBA_KEY_A, 80),
                stand_step(StandStep::STAND_STILL), stand_step(StandStep::THINK),
            },
            .commands = {"hold", "KEYS 1", "hold", "[", "]", "hold", "KEYS 0", "run-on"},
            .stands_at_end = true,
        },
    };
    for (const StandCase& test_case : CASES){
        database.add<Test_StandStill>(test_case);
    }
}


void add_load_tests(UnitTestDatabase& database){
    const ReanchorCase LOAD_CASES[] = {
        {
            //  The pacer must not grant the old frames past the loaded one.
            .name = "load moves keys and grants to the loaded frame",
            .input = {{hold(GBA_KEY_A, 80), load("9000"), hold(GBA_KEY_B, 80), finish()}},
            .expectation = {
                .commands = {"GRANT 0", "KEYS 1", "LOAD 9000", "GRANT 0", "KEYS 0", "KEYS 2", "KEYS 0", "GRANT run-on"},
                .max_run_time = milliseconds(2000),
            },
        },
        {
            //  Old grants would let mGBA run free for 90 frames.
            .name = "load of an earlier frame",
            .input = {{hold(GBA_KEY_A, 80), load("30"), hold(GBA_KEY_B, 80), finish()}},
            .expectation = {
                .commands = {"GRANT 0", "KEYS 1", "LOAD 30", "GRANT 0", "KEYS 0", "KEYS 2", "KEYS 0", "GRANT run-on"},
                .max_run_time = milliseconds(2000),
            },
        },
        {
            //  Nothing held yet: nothing to release.
            .name = "load before any key",
            .input = {{load("9000"), hold(GBA_KEY_A, 80), finish()}},
            .expectation = {
                .commands = {"GRANT 0", "LOAD 9000", "GRANT 0", "KEYS 1", "KEYS 0", "GRANT run-on"},
                .max_run_time = milliseconds(2000),
            },
        },
    };
    for (const ReanchorCase& test_case : LOAD_CASES){
        database.add<Test_Reanchor>(test_case);
    }
}

void add_reset_and_drop_tests(UnitTestDatabase& database){
    const ReanchorCase RESET_AND_DROP_CASES[] = {
        {
            //  RESET replies without a frame: "GRANT 0" reads it.
            .name = "reset moves keys and grants to the reset frame",
            .input = {{hold(GBA_KEY_A, 80), reset(), hold(GBA_KEY_B, 80), finish()}},
            .expectation = {
                .commands = {"GRANT 0", "KEYS 1", "RESET", "GRANT 0", "KEYS 0", "KEYS 2", "KEYS 0", "GRANT run-on"},
                .max_run_time = milliseconds(2000),
            },
        },
        {
            //  B waits ~3 s for its turn behind A; the LOAD drops it.
            .name = "load drops a state waiting for its turn",
            .input = {{hold(GBA_KEY_A, 3000), load_later("9000"), hold(GBA_KEY_B, 80), finish()}},
            .expectation = {
                .commands = {"GRANT 0", "KEYS 1", "LOAD 9000", "GRANT 0", "KEYS 0", "GRANT run-on"},
                .max_run_time = milliseconds(1500),
            },
        },
        {
            //  mGBA did not jump: the old clock and the pacer carry on.
            .name = "failed load keeps the old timeline",
            .input = {{hold(GBA_KEY_A, 80), load("missing"), hold(GBA_KEY_B, 80), finish()}},
            .expectation = {
                .commands = {"GRANT 0", "KEYS 1", "LOAD missing", "KEYS 2", "KEYS 0", "GRANT run-on"},
                .failed_steps = 1,
                .max_run_time = milliseconds(2000),
            },
        },
    };
    for (const ReanchorCase& test_case : RESET_AND_DROP_CASES){
        database.add<Test_Reanchor>(test_case);
    }
}

}  // namespace


void add_key_sender_tests(UnitTestDatabase& database){
    add_registry_tests(database);
    add_pacer_tests(database);
    add_sender_tests(database);
    add_sender_cancel_tests(database);
    add_stand_still_tests(database);
    add_load_tests(database);
    add_reset_and_drop_tests(database);
}


}  // namespace MgbaLink
}  // namespace PokemonAutomation
