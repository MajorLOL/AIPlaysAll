/*  AIPlaysAll Switch Wake: wake a sleeping Switch 2
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <deque>
#include <mutex>
#include <optional>
#include <sstream>
#include <utility>
#include <vector>
#include <QCoreApplication>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/SerialConnection/SerialConnection.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "SwitchWake/main/wake_advert.h"
#include "AIPlaysAll_Firmware.h"
#include "AIPlaysAll_SwitchWake.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


SwitchWakeAnswer parse_switch_wake(const std::string& line){
    static const std::vector<std::string> WORDS{
        "switch-wake", "listening", "seen", "learned", "nothing", "sending", "sent", "empty", "forgotten", "error"
    };
    std::istringstream words(line);
    SwitchWakeAnswer answer;
    words >> answer.word;
    if (std::find(WORDS.begin(), WORDS.end(), answer.word) == WORDS.end()){
        return {};
    }
    if (answer.word == "switch-wake"){
        std::string version;
        std::string state;
        words >> version >> answer.chip >> state;
        if (version != "1"){
            return {};
        }
        if (state == "learned"){
            words >> answer.address;
        }
    }else if (answer.word == "seen" || answer.word == "learned"){
        words >> answer.address;
    }else if (answer.word == "error"){
        std::getline(words >> std::ws, answer.error);
    }
    return answer;
}


namespace{

//  A port, open, and its lines. It is let go when this ends.
class SwitchWakeLink : private StreamListener{
public:
    SwitchWakeLink(Logger& logger, const std::string& port)
        : m_claim(logger, port)
        , m_serial(GlobalThreadPools::unlimited_normal(), port, 115200)
    {
        m_serial.add_listener(*this);
    }
    ~SwitchWakeLink(){
        m_serial.remove_listener(*this);
        m_serial.stop();
    }

    void send(const std::string& line){
        const std::string text = line + "\n";
        UnreliableStreamSender& sender = m_serial;
        sender.unreliable_send(text.data(), text.size());
    }

    //  The next line of this firmware; none when it takes too long.
    std::optional<SwitchWakeAnswer> wait(CancellableScope& scope, std::chrono::milliseconds timeout){
        const WallClock end = current_time() + timeout;
        while (true){
            {
                std::lock_guard<std::mutex> lock(m_lock);
                while (!m_lines.empty()){
                    const SwitchWakeAnswer answer = parse_switch_wake(m_lines.front());
                    m_lines.pop_front();
                    if (!answer.word.empty()){
                        return answer;
                    }
                }
            }
            if (current_time() >= end){
                return std::nullopt;
            }
            scope.wait_for(std::chrono::milliseconds(20));
        }
    }

    //  Opening the port can restart the board, so it is asked a few times.
    std::optional<SwitchWakeAnswer> hello(CancellableScope& scope){
        for (int attempt = 0; attempt < 8; attempt++){
            send("hello");
            const std::optional<SwitchWakeAnswer> answer = wait(scope, std::chrono::milliseconds(500));
            if (answer && (answer->word == "switch-wake" || answer->word == "error")){
                //  A late answer to an earlier hello must not be taken for
                //  the answer to what comes next.
                while (wait(scope, std::chrono::milliseconds(200))){}
                return answer;
            }
        }
        return std::nullopt;
    }

private:
    virtual void on_recv(const void* data, size_t bytes) override{
        std::lock_guard<std::mutex> lock(m_lock);
        m_pending.append((const char*)data, bytes);
        size_t end;
        while ((end = m_pending.find('\n')) != std::string::npos){
            m_lines.push_back(m_pending.substr(0, end));
            m_pending.erase(0, end + 1);
        }
        if (m_pending.size() > 1000){
            //  Not lines of text: another firmware.
            m_pending.clear();
        }
    }

    //  The other installations see that the port is in use.
    struct Claim{
        Claim(Logger& logger, const std::string& p_port) : port(p_port){
            std::string why;
            if (!claim_board_port(port, why)){
                throw UserSetupError(logger, why);
            }
        }
        ~Claim(){
            release_board_port(port);
        }
        std::string port;
    };

private:
    std::mutex m_lock;
    std::string m_pending;
    std::deque<std::string> m_lines;
    Claim m_claim;
    SerialConnection m_serial;
};

std::string firmware_resource(const std::string& chip){
    return ":/aiplaysall/firmware/switch-wake-" + chip + ".bin";
}

}



SwitchWake_Descriptor::SwitchWake_Descriptor()
    : ComputerProgramDescriptor(
        "NintendoSwitch:SwitchWake",
        "Nintendo Switch", "Wake the Switch 2",
        "",
        "Wake a sleeping Switch 2 with a second ESP32 board.",
        PanelQualityStanding::EXPERIMENTAL
    )
{}

SwitchWake::SwitchWake()
    : HOW_TO(
        "<b>What you need:</b> a second ESP32 or ESP32-S3, next to the board that plays, and a controller of the "
        "Switch 2 (Joy-Con 2 or Pro Controller 2) that belongs to your console. The board that plays cannot do "
        "this: its firmware does not have it.<br><br>"
        "<b>Once:</b> connect the second board to this computer, type its port below, choose <i>Put the firmware "
        "on the board</i> and press Start. Then put the Switch 2 to sleep, choose <i>Learn from the "
        "controller</i>, press Start and press HOME on the controller, close to the board. The console wakes up "
        "from it: that is fine.<br><br>"
        "<b>After that:</b> choose <i>Wake the Switch 2</i> and press Start. The board must be in the same room "
        "as the console.<br><br>"
        "Experimental: not tried on a board or a console yet."
    )
    , TASK(
        "<b>What to do:</b>",
        {
            {Task::WAKE, "wake", "Wake the Switch 2"},
            {Task::LEARN, "learn", "Learn from the controller"},
            {Task::INSTALL_ESP32, "install-esp32", "Put the firmware on the board (ESP32)"},
            {Task::INSTALL_ESP32S3, "install-esp32s3", "Put the firmware on the board (ESP32-S3)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Task::WAKE
    )
    , PORT(
        false,
        "<b>Port of the second board:</b><br>Not the board that plays: the firmware on this port is replaced when "
        "you put the new one on it.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "COM7"
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(TASK);
    PA_ADD_OPTION(PORT);
}


void SwitchWake::install(ProgramEnvironment& env, CancellableScope& scope, const std::string& chip){
    const std::string port = PORT;
    std::string why;
    if (!claim_board_port(port, why)){
        throw UserSetupError(env.logger(), why);
    }
    //  esptool opens the port itself. The claim was only to ask.
    release_board_port(port);

    const FlashTool tool = find_flash_tool(QCoreApplication::applicationDirPath());
    if (!tool.found){
        throw UserSetupError(env.logger(), "The flash tool (esptool) is not on this computer.");
    }
    QTemporaryDir folder;
    const QString file = folder.filePath("switch-wake.bin");
    if (!folder.isValid() || !QFile::copy(QString::fromStdString(firmware_resource(chip)), file)){
        throw UserSetupError(env.logger(), "The firmware could not be written to the folder for temporary files.");
    }

    env.log("Putting the firmware on the board at " + port + "...", COLOR_BLUE);
    //  esptool before version 5 wants an underscore in the command.
    QString output;
    for (bool underscore : {false, true}){
        QProcess process;
        process.setProcessChannelMode(QProcess::MergedChannels);
        process.start(tool.program, flash_arguments(
            tool, QString::fromStdString(chip), QString::fromStdString(port), file, 460800, underscore
        ));
        if (!process.waitForStarted(10000)){
            throw UserSetupError(env.logger(), "The flash tool (esptool) does not start.");
        }
        const WallClock end = current_time() + std::chrono::minutes(3);
        output.clear();
        while (!process.waitForFinished(100) && process.state() != QProcess::NotRunning){
            if (current_time() >= end){
                process.kill();
                process.waitForFinished(2000);
                throw UserSetupError(env.logger(), "The flash tool (esptool) takes too long. Unplug the board and try again.");
            }
            try{
                scope.throw_if_cancelled();
            }catch (...){
                process.kill();
                process.waitForFinished(2000);
                throw;
            }
        }
        output = QString::fromLocal8Bit(process.readAll());
        if (process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0){
            env.log("The firmware is on the board. Now let it learn from the controller.", COLOR_GREEN);
            return;
        }
        if (!output.contains("invalid choice") && !output.contains("No such command")){
            break;
        }
    }
    env.log("esptool: " + output.right(2000).toStdString(), COLOR_RED);
    const QString other = parse_wrong_chip(output);
    if (!other.isEmpty()){
        throw UserSetupError(env.logger(), "This board is an " + other.toStdString() + ". Choose that one.");
    }
    throw UserSetupError(
        env.logger(),
        "The firmware did not get on the board at " + port + ". Hold BOOT on the board while it connects, and try again. "
        "The log has what the flash tool said."
    );
}


void SwitchWake::program(ProgramEnvironment& env, CancellableScope& scope){
    const std::string port = PORT;
    if (port.empty()){
        std::string ports;
        for (const PortInfo& info : find_ports()){
            if (is_board_port(info)){
                ports += (ports.empty() ? "" : ", ") + board_port_name(info.name).toStdString();
            }
        }
        throw UserSetupError(
            env.logger(),
            "Type the port of the second board. Boards on this computer: " + (ports.empty() ? "none" : ports) + "."
        );
    }
    const Task task = TASK;
    if (task == Task::INSTALL_ESP32 || task == Task::INSTALL_ESP32S3){
        install(env, scope, task == Task::INSTALL_ESP32 ? "esp32" : "esp32s3");
        return;
    }

    SwitchWakeLink link(env.logger(), port);
    const std::optional<SwitchWakeAnswer> hello = link.hello(scope);
    if (!hello){
        throw UserSetupError(
            env.logger(),
            "The board at " + port + " does not answer, or has another firmware. Put the firmware on it first."
        );
    }
    auto fail = [&](const std::string& what){
        throw UserSetupError(env.logger(), "The board says: " + what);
    };
    if (hello->word == "error"){
        fail(hello->error);
    }
    env.log(
        "The board (" + hello->chip + ") " +
            (hello->address.empty() ? "has learned nothing yet." : "knows the controller " + hello->address + "."),
        COLOR_BLUE
    );

    if (task == Task::WAKE){
        //  The board sends for 2 seconds each time, about as long as a
        //  controller does after a press of HOME. The console can miss that,
        //  so the board is asked three times. Never without an end: as long
        //  as this is sent, the console wakes up each time it goes to sleep.
        const int TIMES = 3;
        for (int c = 1; c <= TIMES; c++){
            link.send("wake");
            bool sent = false;
            while (!sent){
                const std::optional<SwitchWakeAnswer> answer = link.wait(scope, std::chrono::seconds(6));
                if (!answer){
                    throw UserSetupError(env.logger(), "The board stopped answering.");
                }
                if (answer->word == "error"){
                    fail(answer->error);
                }
                if (answer->word == "empty"){
                    throw UserSetupError(env.logger(), "The board has nothing to send yet. Let it learn from the controller first.");
                }
                sent = answer->word == "sent";
            }
            env.log("Sent " + std::to_string(c) + " of " + std::to_string(TIMES) + ".", COLOR_BLUE);
        }
        env.log(
            "The Switch 2 should be awake now. If nothing happened: move the board closer to it. The console must have been "
            "asleep, not switched off, and still be paired with the controller that the board learned from.",
            COLOR_GREEN
        );
        return;
    }

    link.send("learn");
    while (true){
        const std::optional<SwitchWakeAnswer> answer = link.wait(scope, std::chrono::seconds(66));
        if (!answer){
            throw UserSetupError(env.logger(), "The board stopped answering.");
        }
        if (answer->word == "error"){
            fail(answer->error);
        }
        if (answer->word == "listening"){
            env.log("The board listens for a minute. Press HOME on the controller of the sleeping Switch 2.", COLOR_BLUE);
        }
        if (answer->word == "seen"){
            env.log(
                "A controller is near (" + answer->address + "), but the board cannot learn from this. While the "
                "Switch 2 sleeps, press HOME, not the pairing button, on a controller that is paired with it.",
                COLOR_ORANGE
            );
        }
        if (answer->word == "nothing"){
            throw UserSetupError(
                env.logger(),
                "Nothing was heard that can wake a Switch 2. Put the Switch 2 to sleep, hold the controller close to the board and press HOME. "
                "It must be a Joy-Con 2 or another controller made for the Switch 2: those of the first Switch do not wake it."
            );
        }
        if (answer->word == "learned"){
            env.log("Learned from the controller " + answer->address + ". The board can wake the Switch 2 now.", COLOR_GREEN);
            return;
        }
    }
}



namespace{

class Test_SwitchWake : public UnitTest{
public:
    Test_SwitchWake()
        : UnitTest("AIPlaysAll::SwitchWake - the lines of the board and what a controller sends")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        SwitchWakeAnswer answer = parse_switch_wake("switch-wake 1 esp32s3 learned 02:00:00:00:00:01\r");
        check(answer.word == "switch-wake" && answer.chip == "esp32s3" && answer.address == "02:00:00:00:00:01",
            "a board that has learned: " + answer.address);
        answer = parse_switch_wake("switch-wake 1 esp32 empty");
        check(answer.chip == "esp32" && answer.address.empty(), "a board that has not");
        check(parse_switch_wake("switch-wake 2 esp32 empty").word.empty(), "a version that is not known");
        check(parse_switch_wake("learned 02:00:00:00:00:01").address == "02:00:00:00:00:01", "learned");
        check(parse_switch_wake("error sending (12)").error == "sending (12)", "an error");
        check(parse_switch_wake("ets Jul 29 2019 12:21:46").word.empty(), "what the chip says when it starts");
        check(parse_switch_wake("").word.empty(), "an empty line");

        //  Made up: a controller 0x2066 that wakes the console
        //  02:00:00:00:00:01.
        std::vector<uint8_t> advert{
            0x02, 0x01, 0x06,
            0x1b, 0xff, 0x53, 0x05, 0x01, 0x00, 0x03, 0x7e, 0x05, 0x66, 0x20, 0x00, 0x01, 0x81,
            0x01, 0x00, 0x00, 0x00, 0x00, 0x02,
            0x0f, 0, 0, 0, 0, 0, 0, 0,
        };
        check(advert.size() == WAKE_ADVERT_MAX, "the advertisement is full");
        check(read_wake_advert(advert.data(), advert.size()) == WAKE_ADVERT_WAKE, "this one wakes");
        check(read_wake_advert(advert.data(), advert.size() - 1) == WAKE_ADVERT_OTHER, "cut off");
        advert[16] = 0;
        check(read_wake_advert(advert.data(), advert.size()) == WAKE_ADVERT_CONTROLLER, "this one only looks for its console");
        //  Another button than HOME: the board makes it the one that wakes.
        const std::vector<uint8_t> reconnect = advert;
        check(make_wake_advert(advert.data(), advert.size()), "learned from another button");
        check(read_wake_advert(advert.data(), advert.size()) == WAKE_ADVERT_WAKE && advert[16] == 0x81, "and it wakes");
        advert[16] = 0;
        check(advert == reconnect, "nothing else of it changed");
        advert[16] = 0x81;
        std::fill(advert.begin() + 17, advert.begin() + 23, (uint8_t)0);
        check(read_wake_advert(advert.data(), advert.size()) == WAKE_ADVERT_CONTROLLER, "not paired with a console");
        advert[16] = 0;
        check(!make_wake_advert(advert.data(), advert.size()) && advert[16] == 0, "nothing to learn from the pairing button");
        advert[5] = 0x4c;
        check(read_wake_advert(advert.data(), advert.size()) == WAKE_ADVERT_OTHER, "of another maker");
        check(!make_wake_advert(advert.data(), advert.size()), "nothing to learn from another maker");
        //  Made up: a console that looks for the controller 02:00:00:00:00:02.
        std::vector<uint8_t> search{
            0x02, 0x01, 0x18,
            0x0f, 0xff, 0x53, 0x05, 0x03, 0x00, 0x01, 0x00, 0x80, 0x02, 0x00, 0x00, 0x00, 0x00, 0x02, 0x01,
        };
        check(read_wake_advert(search.data(), search.size()) == WAKE_ADVERT_OTHER, "of a console");
        check(!make_wake_advert(search.data(), search.size()), "nothing to learn from a console");

        //  The firmware is in the program (the command line version has none
        //  of these files). An image starts with 0xe9: at 0x1000 on the
        //  ESP32, at 0 on the ESP32-S3.
        const bool has_files = QFile::exists(":/aiplaysall/shell.qss");
        for (const auto& [chip, start] : {std::pair<const char*, qint64>{"esp32", 0x1000}, std::pair<const char*, qint64>{"esp32s3", 0}}){
            QFile file(QString::fromStdString(firmware_resource(chip)));
            check(!has_files || (file.open(QIODevice::ReadOnly) && file.seek(start) && file.read(1) == QByteArray(1, '\xe9')),
                std::string("the firmware for the ") + chip);
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_SwitchWake(UnitTestDatabase& database){
    database.add<Test_SwitchWake>();
}


}
}
