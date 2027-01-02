/*  AIPlaysAll Nintendo 3DS: its picture on the page, also without a program
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <vector>
#include <QColor>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/PersistentSettings.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_3DSMemory.h"
#include "AIPlaysAll_3DSLive.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ThreeDS{


LivePicture::LivePicture(World world)
    : m_world(std::move(world))
{}

void LivePicture::page(int64_t now_ms, bool playing){
    std::lock_guard<std::mutex> lg(m_lock);
    m_page_ms = now_ms;
    m_playing = playing;
}
void LivePicture::ask(){
    std::lock_guard<std::mutex> lg(m_lock);
    m_asked = true;
    m_state = State::LOOKS;
}
LivePicture::State LivePicture::state() const{
    std::lock_guard<std::mutex> lg(m_lock);
    return m_state;
}
void LivePicture::set(State state){
    std::lock_guard<std::mutex> lg(m_lock);
    m_state = state;
}

void LivePicture::let_go(){
    if (m_stream){
        m_stream->stop();
        m_stream.reset();
    }
}

void LivePicture::tick(int64_t now_ms){
    bool page = false;
    bool playing = false;
    bool asked = false;
    bool nothing = false;
    {
        std::lock_guard<std::mutex> lg(m_lock);
        page = m_page_ms >= 0 && now_ms - m_page_ms < PAGE_GONE_MS;
        playing = m_playing;
        asked = m_asked;
        m_asked = false;
        nothing = m_state == State::NOTHING;
    }
    const QString host = m_world.host();
    const bool on = m_world.on();
    if (!on || !page || host != m_host){
        let_go();
    }
    if (host.isEmpty() || !on || !page){
        set(host.isEmpty() ? State::WITHOUT_ADDRESS : !on ? State::OFF : State::WAITS);
        m_next_ms = now_ms;
        return;
    }

    const ProgramPicture program = m_world.program(host);
    if (program == ProgramPicture::OTHER_WAY){
        let_go();
        m_other_way = true;
        set(State::OFF);
        return;
    }
    if (program != ProgramPicture::NONE || asked){
        m_other_way = false;
    }

    if (m_stream){
        const uint64_t count = m_stream->latest().count;
        if (count != m_count){
            m_count = count;
            m_last_ms = now_ms;
        }
        //  (A program that looks as well has the same connection: it goes on with it.)
        if (now_ms - m_last_ms < (m_count > 0 ? STOPPED_MS : FIRST_MS) || program != ProgramPicture::NONE){
            if (m_count > 0){
                set(State::COMES);
            }
            return;
        }
        let_go();
        m_next_ms = now_ms + AGAIN_MS;
        set(State::NOTHING);
        return;
    }

    bool begin = asked || program == ProgramPicture::COMES;
    if (!begin && !m_other_way && program == ProgramPicture::NONE && now_ms >= m_next_ms){
        begin = m_world.game_is_open(host, playing);
        m_next_ms = now_ms + (playing ? 0 : AGAIN_MS);
        if (!begin){
            set(State::WAITS);
        }
    }
    if (!begin){
        return;
    }
    m_stream = m_world.stream(host);
    m_host = host;
    m_count = 0;
    m_last_ms = now_ms;
    m_stream->start();
    if (asked || !nothing){
        set(State::LOOKS);
    }
}


//  ---- The one of this installation

namespace{

QString host_now(){
    return QString::fromStdString(std::string(GlobalSettings::instance().N3DS_HOST)).trimmed();
}

const char* name_of(ConsolePicture::State state){
    switch (state){
    case ConsolePicture::State::WITHOUT_ADDRESS: return "the address of the 3DS is not known";
    case ConsolePicture::State::OFF:        return "stopped";
    case ConsolePicture::State::WAITS:      return "waits for a game that is open, with the debugger of Luma3DS on";
    case ConsolePicture::State::LOOKS:      return "looks for it";
    case ConsolePicture::State::NOTHING:    return "none came";
    case ConsolePicture::State::COMES:      return "it comes";
    case ConsolePicture::State::PROGRAM:    return "a program has it";
    }
    return "?";
}

//  Calls tick() on a thread of its own from the first page on, until the window ends.
class Runner{
public:
    static Runner& instance(){
        static Runner runner;
        return runner;
    }
    ~Runner(){
        stop();
    }

    ConsolePicture::State step(bool playing){
        m_picture.page(clock_ms(), playing);
        if (!m_thread.joinable() && !m_ended){
            m_thread = PoolThread([this]{ run(); });
        }
        return program_picture_now(host_now()) != ProgramPicture::NONE ? ConsolePicture::State::PROGRAM : m_picture.state();
    }
    void show(bool on){
        GlobalSettings::instance().N3DS_LIVE_PICTURE = on;
        try{
            PERSISTENT_SETTINGS().write();
        }catch (...){
            global_logger_tagged().log("The setting for the picture of the 3DS could not be written.", COLOR_RED);
        }
        if (on){
            m_picture.ask();
        }
    }
    void stop(){
        {
            std::lock_guard<std::mutex> lg(m_lock);
            m_ended = true;
        }
        m_wake.notify_all();
        if (m_thread.joinable()){
            m_thread.join();
        }
    }

private:
    Runner()
        : m_picture({
            []{ return (bool)GlobalSettings::instance().N3DS_LIVE_PICTURE; },
            host_now,
            [](const QString& host, bool playing){
                const int64_t read = since_memory_read_ms();
                return (read >= 0 && read < 2000) || (!playing && debugger_is_on(host, 1500));
            },
            program_picture_now,
            [](const QString& host){ return make_live_stream(host); },
        })
    {}

    void run(){
        ConsolePicture::State said = ConsolePicture::State::PROGRAM;
        std::unique_lock<std::mutex> lg(m_lock);
        while (!m_ended){
            lg.unlock();
            m_picture.tick(clock_ms());
            const ConsolePicture::State now = m_picture.state();
            if (now != said){
                said = now;
                global_logger_tagged().log(std::string("The picture of the 3DS on the page: ") + name_of(now) + ".");
            }
            lg.lock();
            m_wake.wait_for(lg, std::chrono::milliseconds(250), [this]{ return m_ended.load(); });
        }
        lg.unlock();
        m_picture.let_go();
    }

    LivePicture m_picture;
    std::mutex m_lock;
    std::condition_variable m_wake;
    std::atomic<bool> m_ended{false};
    PoolThread m_thread;
};

}

ConsolePicture live_picture(){
    return ConsolePicture{
        [](bool playing){ return Runner::instance().step(playing); },
        page_picture,
        [](bool on){ Runner::instance().show(on); },
    };
}
void stop_live_picture(){
    Runner::instance().stop();
}


//  ---- Tests

namespace{

class Test_ThreeDSLive : public UnitTest{
public:
    Test_ThreeDSLive()
        : UnitTest("AIPlaysAll::ThreeDS - the picture on the page without a program")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using State = ConsolePicture::State;
        std::string failures;

        //  A made-up 3DS.
        struct Console{
            bool on = true;
            QString host = "192.168.1.70";
            bool game = false;
            bool comes = true;
            ProgramPicture program = ProgramPicture::NONE;
            int streams = 0;    //  connected now
            int begun = 0;
            int looked = 0;     //  whether a game is open
            int bothered = 0;   //  ... while a program played
        };
        class Made : public Stream{
        public:
            explicit Made(Console& console) : m_console(console) {}
            ~Made(){ Made::stop(); }
            virtual void start() override{ m_on = true; m_console.streams++; m_console.begun++; }
            virtual void stop() override{ m_console.streams -= m_on ? 1 : 0; m_on = false; }
            virtual std::string advice() const override{ return std::string(); }
            void send(){ publish(true, QImage(4, 4, QImage::Format_RGB32)); }
        private:
            Console& m_console;
            bool m_on = false;
        };
        Console console;
        Made* stream = nullptr;
        LivePicture picture({
            [&]{ return console.on; },
            [&]{ return console.host; },
            [&](const QString&, bool playing){
                (playing ? console.bothered : console.looked)++;
                return console.game;
            },
            [&](const QString&){ return console.program; },
            [&](const QString&){
                std::unique_ptr<Made> made = std::make_unique<Made>(console);
                stream = made.get();
                return std::unique_ptr<Stream>(std::move(made));
            },
        });
        int64_t now = 1000;
        bool page = true;
        bool playing = false;
        const auto wait = [&](int msec){
            for (int ms = 0; ms < msec; ms += 250){
                now += 250;
                if (page){
                    picture.page(now, playing);
                }
                if (console.streams > 0 && console.comes){
                    stream->send();
                }
                picture.tick(now);
            }
        };
        const auto check = [&](State state, int streams, const std::string& what){
            if (picture.state() != state || console.streams != streams){
                failures += what + ": state " + name_of(picture.state()) + ", " + std::to_string(console.streams) + " streams\n";
            }
        };

        wait(30000);
        check(State::WAITS, 0, "no game is open");
        if (console.looked < 4 || console.looked > 7){
            failures += "it looked " + std::to_string(console.looked) + " times in half a minute\n";
        }
        console.game = true;
        wait(5500);
        check(State::COMES, 1, "a game is open");
        const int looked = console.looked;
        wait(60000);
        check(State::COMES, 1, "it stays");
        if (console.looked != looked || console.begun != 1){
            failures += "it looks no more while the picture comes\n";
        }

        //  The 3DS starts again: it lets go soon, and waits for a game.
        console.comes = false;
        console.game = false;
        wait(7500);
        check(State::COMES, 1, "a picture can be late");
        wait(1000);
        check(State::NOTHING, 0, "nothing comes any more");
        wait(5500);
        check(State::WAITS, 0, "the game is closed");

        //  A game, but the program for the picture does not run.
        console.game = true;
        wait(5500);
        check(State::LOOKS, 1, "it looks");
        wait(20000);
        check(State::NOTHING, 0, "nothing came");
        wait(6000);
        check(State::NOTHING, 1, "it looks again, and says what is wrong meanwhile");
        console.comes = true;
        wait(500);
        check(State::COMES, 1, "now it comes");

        //  The button.
        console.on = false;
        wait(500);
        check(State::OFF, 0, "stopped");
        wait(20000);
        check(State::OFF, 0, "it stays stopped");
        console.game = false;
        console.on = true;
        picture.ask();
        check(State::LOOKS, 0, "the page says at once that it looks");
        wait(500);
        check(State::COMES, 1, "asked for, without the debugger");

        //  The page is gone for a moment, and for good.
        page = false;
        wait(5000);
        check(State::COMES, 1, "the page is away for a moment");
        wait(6000);
        check(State::WAITS, 0, "the page is closed");
        page = true;

        //  A program plays that is not in the game yet: it is left alone.
        playing = true;
        const int alone = console.looked;
        wait(5000);
        check(State::WAITS, 0, "the program is not in the game yet");
        console.game = true;
        wait(500);
        check(State::COMES, 1, "the program is in the game");
        if (console.looked != alone || console.bothered == 0){
            failures += "the 3DS was asked while a program plays\n";
        }

        //  A program with a picture of its own over Wi-Fi: the same connection.
        console.program = ProgramPicture::LOOKS;
        console.comes = false;
        wait(30000);
        check(State::COMES, 1, "the program goes on looking, and the page with it");
        console.program = ProgramPicture::NONE;
        console.comes = true;
        wait(500);
        check(State::COMES, 1, "the program is done, and the picture stays");

        //  One that takes it from a window: that one may need the only connection.
        console.program = ProgramPicture::OTHER_WAY;
        wait(500);
        check(State::OFF, 0, "a window has the picture");
        console.program = ProgramPicture::NONE;
        playing = false;
        wait(20000);
        check(State::OFF, 0, "not by itself after that");
        picture.ask();
        wait(500);
        check(State::COMES, 1, "only when it is asked for");

        //  A program has the picture, and the page joins it.
        console.host = "192.168.1.71";
        console.game = false;
        wait(500);
        check(State::WAITS, 0, "another 3DS");
        console.program = ProgramPicture::LOOKS;
        wait(3000);
        check(State::WAITS, 0, "the program looks: no connection for the page alone");
        console.program = ProgramPicture::COMES;
        wait(500);
        check(State::COMES, 1, "the page has it too");
        console.host.clear();
        wait(500);
        check(State::WITHOUT_ADDRESS, 0, "no address");

        picture.let_go();
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}


void add_tests_ThreeDSLive(UnitTestDatabase& database){
    database.add<Test_ThreeDSLive>();
}


}
}
}
