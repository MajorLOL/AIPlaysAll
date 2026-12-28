/*  AIPlaysAll Wii U (a Raspberry Pi as the GamePad)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stdio.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>
#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QSslSocket>
#include <QTcpSocket>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_Qt.h"
#include "CommonFramework/Language.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "ComputerPrograms/ComputerProgram.h"
#include "ClaudePlays/ClaudePlays_AnyGame.h"
#include "ClaudePlays/ClaudePlays_Consoles.h"
#include "ClaudePlays/ClaudePlays_Measure.h"
#include "ClaudePlays/ClaudePlays_Ending.h"
#include "ClaudePlays/ClaudePlays_Engine.h"
#include "ClaudePlays/ClaudePlays_External.h"
#include "ClaudePlays/ClaudePlays_GameCard.h"
#include "ClaudePlays/ClaudePlays_Orders.h"
#include "AIPlaysAll_Mobile.h"
#include "AIPlaysAll_PiTls.h"
#include "AIPlaysAll_WiiU.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace WiiU{

using namespace ClaudePlays;


const char* const WIIU_LIST_NAME = "Nintendo Wii U";


std::string sync_code_of(const std::string& typed){
    //  The symbols as UTF-8: spade, heart, diamond, club (filled and outlined).
    static const struct{
        const char* text;
        char letter;
    } SYMBOLS[] = {
        {"\xE2\x99\xA0", 'S'}, {"\xE2\x99\xA4", 'S'},
        {"\xE2\x99\xA5", 'H'}, {"\xE2\x99\xA1", 'H'},
        {"\xE2\x99\xA6", 'D'}, {"\xE2\x99\xA2", 'D'},
        {"\xE2\x99\xA3", 'C'}, {"\xE2\x99\xA7", 'C'},
    };
    std::string code;
    size_t c = 0;
    while (c < typed.size()){
        const char ch = typed[c];
        if (ch == ' ' || ch == '\t' || ch == ',' || ch == '-'){
            c++;
            continue;
        }
        bool symbol = false;
        for (const auto& s : SYMBOLS){
            const size_t length = std::char_traits<char>::length(s.text);
            if (typed.compare(c, length, s.text) == 0){
                code += s.letter;
                c += length;
                symbol = true;
                break;
            }
        }
        if (symbol){
            continue;
        }
        switch (ch){
        case 'S': case 's': case '0':
            code += 'S';
            break;
        case 'H': case 'h': case '1':
            code += 'H';
            break;
        case 'D': case 'd': case '2':
            code += 'D';
            break;
        case 'C': case 'c': case '3':
            code += 'C';
            break;
        default:
            return std::string();
        }
        c++;
    }
    return code.size() == 4 ? code : std::string();
}

void touch_point(int x, int y, int width, int height, int& gamepad_x, int& gamepad_y){
    const double fx = width > 1 ? (double)x / (double)(width - 1) : 0.5;
    const double fy = height > 1 ? (double)y / (double)(height - 1) : 0.5;
    gamepad_x = std::clamp((int)std::lround(fx * (GAMEPAD_WIDTH - 1)), 0, GAMEPAD_WIDTH - 1);
    gamepad_y = std::clamp((int)std::lround(fy * (GAMEPAD_HEIGHT - 1)), 0, GAMEPAD_HEIGHT - 1);
}

std::string vanilla_error_text(int code){
    //  The codes of vanilla.h (Vanilla, the commit that the bridge is built
    //  against), with what Vanilla's own app says about them.
    const char* text = nullptr;
    switch (code){
    case -2: text = "Vanilla's pipe does not know a command (a vanilla-pipe and a bridge of different versions?)"; break;
    case -3: text = "Vanilla's pipe calls an argument invalid (a vanilla-pipe and a bridge of different versions?)"; break;
    case -4: text = "vanilla-pipe does not answer: is \"sudo vanilla-pipe -local wlan1\" running on the same Pi as the bridge? Restart it, or the Pi"; break;
    case -5: text = "out of memory on the Pi"; break;
    case -6: text = "vanilla-pipe is busy: try again in a moment"; break;
    case -7: text = "the ports that Vanilla needs on the Pi are taken (another Vanilla or bridge still running?)"; break;
    case -9: text = "stopped"; break;
    case -10: text = "already connected"; break;
    case -11: text = "the Wii U ended the link: it was switched off, went to standby, is too far from the adapter, or the real GamePad took over"; break;
    case -12: text = "vanilla-pipe could not read or write its files on the Pi (rights, or a full SD card)"; break;
    case -13: text = "interrupted"; break;
    case -14: text = "connected, but no data came from the Wii U for 5 seconds: a firewall on the Pi blocks UDP ports 50110, 50120 to 50123"; break;
    case -15: text = "only a warning, it goes on: the bridge has --region USA, but the Wi-Fi country of the Pi is another one, so the adapter may not see the channel of the Wii U"; break;
    case -200: text = "the Wi-Fi adapter could not be started (wpa_supplicant of vanilla-pipe): is it the right adapter, and is it free (not used by the Pi's own network)?"; break;
    case -201: text = "the Pi got no address from the Wii U (DHCP): a weak signal, the Wii U off, or the adapter too far away"; break;
    case -202: text = "the pairing failed: wrong symbols, or they ran out (press SYNC again and use the new symbols)"; break;
    case -203: text = "the adapter found the Wii U but would not connect: this adapter may not work with Vanilla (see Vanilla's list of adapters)"; break;
    case -204: text = "the Wii U refused the Pi: pair again (\"Connect the GamePad\" with new symbols)"; break;
    case -205: text = "the Wi-Fi adapter cannot do 5 GHz: another adapter is needed"; break;
    case -206: text = "the adapter's 5 GHz channels are off, likely the Wi-Fi country of the Pi: set it (sudo raspi-config, Localisation, WLAN Country) and try again"; break;
    case -207: text = "the Wi-Fi adapter is not there: check its name with \"ip link\" (wlan1?) and start vanilla-pipe with that name"; break;
    case -300: text = "the video decoder failed"; break;
    case -301: text = "cleaning up failed"; break;
    case -302: text = "a process could not be started on the Pi"; break;
    case -303: text = "vanilla-pipe could not get the rights it needs: start it with sudo"; break;
    default: break;
    }
    return "Vanilla error " + std::to_string(code) + ": " + (text ? text : "unknown to AIPlaysAll; see vanilla.h");
}

BridgeStatus parse_bridge_status(const std::string& reply){
    BridgeStatus status;
    const QStringList words = QString::fromStdString(reply).split(' ', Qt::SkipEmptyParts);
    for (qsizetype c = 0; c + 1 < words.size(); c += 2){
        const QString& key = words[c];
        const QString& value = words[c + 1];
        if (key == "STATE"){
            status.state = value.toStdString();
        }else if (key == "CONSOLE"){
            status.paired = value == "yes";
        }else if (key == "REGION"){
            status.region = value.toStdString();
        }else if (key == "FRAMES"){
            status.frames = value.toLongLong();
        }else if (key == "LAST_ERROR"){
            status.last_error = value.toInt();
        }
    }
    return status;
}


namespace{


//  The Raspberry Pi of the Wii U, as the settings have it. (The phone's Pi that it used
//  when it had no address of its own is moved here at the start: AIPlaysAll_Language.cpp.)
QString bridge_host(){
    GlobalSettings& settings = GlobalSettings::instance();
    return QString::fromStdString(std::string(settings.WIIU_HOST)).trimmed();
}


//  One connection to the bridge's commands. The program's thread uses it,
//  and waits for each answer (a line that starts with OK or ERR). Lines that
//  start with EVENT come whenever something happens (paired, connected, an
//  error of the Wii U's link) and are kept until they are asked for.
class Bridge{
public:
    Bridge(Logger& logger, QString host)
        : m_logger(logger)
        , m_host(std::move(host))
    {}

    std::string where() const{
        return m_host.toStdString() + ":" + std::to_string(BRIDGE_COMMAND_PORT);
    }

    void open(){
        if (m_host.isEmpty()){
            throw UserSetupError(
                m_logger,
                "The address of the Raspberry Pi is not set. Open the setup (Settings, \"Open the setup\") and pick the "
                "Wii U: it asks for the address."
            );
        }
        //  Over TLS with the bridge's pinned certificate when it has one (bridge 3, AIPlaysAll_PiTls.h); the same
        //  commands and token then go through it. Without a token (a bridge for this Pi only): plain.
        const QString pin_token = mobile_token().trimmed();
        QString why;
        bool reached = false;
        if (pin_token.isEmpty()){
            m_socket.connectToHost(m_host, (quint16)BRIDGE_COMMAND_PORT);
            reached = m_socket.waitForConnected(5000);
            why = m_socket.errorString();
        }else{
            reached = PiTls::connect(m_socket, m_host, BRIDGE_COMMAND_PORT, pin_token, 5000,
                [this](QTcpSocket& socket, int port, int msec){
                    socket.connectToHost(m_host, (quint16)port);
                    return socket.waitForConnected(msec);
                },
                why
            );
            if (!reached && why.isEmpty()){
                why = m_socket.errorString();
            }
        }
        if (!reached){
            throw UserSetupError(
                m_logger,
                "Cannot reach the bridge on the Raspberry Pi at " + where() + " (" + why.toStdString() +
                "). Start vanilla-pipe and aiplaysall-wiiu-bridge on the Pi first (see WiiU/vanilla-bridge/README.md)."
            );
        }
        const QString hello = read_line(5000);
        m_logger.log("Bridge at " + where() + " says: " + hello.left(80).toStdString());
        if (hello.startsWith("ERR")){
            throw UserSetupError(
                m_logger,
                "The bridge at " + where() + " turned this connection away (\"" + hello.left(80).toStdString() + "\"). "
                "Close other programs that use it, or restart aiplaysall-wiiu-bridge on the Pi."
            );
        }
        if (!hello.startsWith("HELLO aiplaysall-wiiu-bridge")){
            throw UserSetupError(
                m_logger,
                "Something answers at " + where() + ", but it is not aiplaysall-wiiu-bridge (it said \"" +
                hello.left(60).toStdString() + "\")."
            );
        }
        //  "... auth": the bridge asks for a token first (the one AIPlaysAll has
        //  for the phone's agent; the setup has no field for the bridge's own yet).
        if (hello.split(' ', Qt::SkipEmptyParts).contains("auth")){
            const QString token = mobile_token().trimmed();
            if (token.isEmpty()){
                throw UserSetupError(
                    m_logger,
                    "The bridge at " + where() + " asks for a token, and AIPlaysAll has none for it. Start the bridge "
                    "without a token on a network you trust (--bind 0.0.0.0 --no-token, see WiiU/vanilla-bridge/README.md)."
                );
            }
            try{
                command("AUTH " + token);
                m_logger.log("Bridge: the token was accepted.");
            }catch (OperationFailedException&){
                throw UserSetupError(
                    m_logger,
                    "The bridge at " + where() + " does not accept the token of AIPlaysAll. Start the bridge without a "
                    "token on a network you trust (--bind 0.0.0.0 --no-token, see WiiU/vanilla-bridge/README.md)."
                );
            }
        }
    }

    //  Sends one command; the answer without "OK" in front. An answer ERR
    //  throws, with what the bridge said.
    QString command(const QString& line){
        const QByteArray bytes = (line + "\n").toUtf8();
        QElapsedTimer timer;
        timer.start();
        if (m_socket.write(bytes) != bytes.size() || !m_socket.waitForBytesWritten(3000)){
            fail("the command could not be sent to the bridge");
        }
        for (;;){
            const int left = 5000 - (int)timer.elapsed();
            if (left <= 0){
                fail("the bridge did not answer \"" + shown(line) + "\"");
            }
            const QString reply = read_line(left);
            if (reply.startsWith("EVENT")){
                note_event(reply);
                continue;
            }
            if (reply == "OK" || reply.startsWith("OK ") || reply.startsWith("ERR")){
                //  How long a command takes there and back: the most a press
                //  is late on top of the Wi-Fi of the Wii U.
                const double ms = (double)timer.nsecsElapsed() / 1e6;
                m_commands++;
                m_total_ms += ms;
                m_max_ms = std::max(m_max_ms, ms);
            }
            if (reply == "OK"){
                return QString();
            }
            if (reply.startsWith("OK ")){
                return reply.mid(3);
            }
            if (reply.startsWith("ERR")){
                m_logger.log("Bridge: \"" + shown(line) + "\" -> " + reply.toStdString(), COLOR_ORANGE);
                throw OperationFailedException(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "The bridge says: " + reply.mid(4).toStdString() + " (to \"" + shown(line) + "\")"
                );
            }
            m_logger.log("Bridge: an answer it should not give: " + reply.left(80).toStdString(), COLOR_ORANGE);
        }
    }

    //  Takes in the lines that came without waiting: an EVENT ERROR while
    //  playing says that the link to the Wii U ended.
    void poll_events(){
        if (m_socket.bytesAvailable() > 0 || m_socket.waitForReadyRead(0)){
            m_buffer += m_socket.readAll();
        }
        for (;;){
            const qsizetype end = m_buffer.indexOf('\n');
            if (end < 0){
                return;
            }
            const QString line = QString::fromUtf8(m_buffer.left(end)).trimmed();
            m_buffer.remove(0, end + 1);
            if (line.startsWith("EVENT")){
                note_event(line);
            }else if (!line.isEmpty()){
                m_logger.log("Bridge: a line nobody asked for: " + line.left(80).toStdString(), COLOR_ORANGE);
            }
        }
    }

    //  Throws when the bridge said that the link to the Wii U ended (EVENT
    //  ERROR), so that Claude does not go on with a picture that stands still.
    void throw_if_lost(){
        poll_events();
        if (m_lost.isEmpty()){
            return;
        }
        const QString event = m_lost;
        m_lost.clear();
        throw OperationFailedException(
            ErrorReportMode::NO_ERROR_REPORT,
            "The link to the Wii U ended (" + event.toStdString() + "). " + error_text_of(event) +
            ". Run \"Connect the GamePad\" again."
        );
    }

    //  "12 commands, there and back 3.1 ms on average, 9.4 ms at most".
    std::string stats_text() const{
        if (m_commands == 0){
            return "no commands";
        }
        char text[128];
        snprintf(
            text, sizeof(text), "%llu commands, there and back %.1f ms on average, %.1f ms at most",
            (unsigned long long)m_commands, m_total_ms / (double)m_commands, m_max_ms
        );
        return text;
    }

    //  The text of a Vanilla code in "EVENT ERROR <code>" or "EVENT WARNING <code>".
    static std::string error_text_of(const QString& event){
        bool number = false;
        const int code = event.section(' ', 2, 2).toInt(&number);
        return number ? vanilla_error_text(code) : "the bridge gave no code";
    }

    //  Waits up to "seconds" for an event that starts with one of "wanted"
    //  ("EVENT SYNCED", ...), or "EVENT ERROR". Empty: none came.
    QString wait_event(CancellableScope& scope, const QStringList& wanted, int seconds){
        QElapsedTimer timer;
        timer.start();
        for (;;){
            while (!m_events.isEmpty()){
                const QString event = m_events.takeFirst();
                if (event.startsWith("EVENT ERROR")){
                    m_lost.clear();     //  handed to the caller
                    return event;
                }
                for (const QString& prefix : wanted){
                    if (event.startsWith(prefix)){
                        return event;
                    }
                }
            }
            scope.throw_if_cancelled();
            if (timer.elapsed() > seconds * 1000LL){
                return QString();
            }
            const QString line = read_line(250, true);
            if (line.startsWith("EVENT")){
                note_event(line);
            }else if (!line.isEmpty()){
                m_logger.log("Bridge: a line nobody asked for: " + line.left(80).toStdString(), COLOR_ORANGE);
            }
        }
    }

    //  The bridge's state (and the whole answer in the log).
    BridgeStatus status(){
        const QString reply = command("STATUS");
        m_logger.log("Bridge STATUS: " + reply.toStdString());
        return parse_bridge_status(reply.toStdString());
    }

    //  Forgets an earlier lost link (before a new SYNC or CONNECT).
    void clear_lost(){
        m_lost.clear();
        m_events.clear();
    }

    void release_quietly(){
        try{
            if (m_socket.state() == QAbstractSocket::ConnectedState){
                command("RELEASE");
            }
        }catch (...){}
    }

private:
    //  For the log: a command without the token.
    static std::string shown(const QString& line){
        return line.startsWith("AUTH ") ? std::string("AUTH ...") : line.toStdString();
    }

    void note_event(const QString& event){
        const bool has_code = event.startsWith("EVENT ERROR") || event.startsWith("EVENT WARNING");
        m_logger.log(
            "Bridge: " + event.toStdString() +
            (has_code ? " (" + error_text_of(event) + ")" : std::string()),
            has_code ? COLOR_ORANGE : COLOR_BLUE
        );
        if (event.startsWith("EVENT ERROR")){
            m_lost = event;
        }
        m_events.append(event);
    }

    [[noreturn]] void fail(const std::string& what){
        throw OperationFailedException(
            ErrorReportMode::NO_ERROR_REPORT,
            "The connection to the bridge at " + where() + " failed: " + what + "."
        );
    }

    //  One line, without its end. "may_time_out": an empty line when none
    //  came in time, otherwise that is an error.
    QString read_line(int msec, bool may_time_out = false){
        QElapsedTimer timer;
        timer.start();
        for (;;){
            const qsizetype end = m_buffer.indexOf('\n');
            if (end >= 0){
                const QString line = QString::fromUtf8(m_buffer.left(end)).trimmed();
                m_buffer.remove(0, end + 1);
                return line;
            }
            if (m_socket.state() != QAbstractSocket::ConnectedState && m_socket.bytesAvailable() == 0){
                fail("the bridge closed the connection");
            }
            const int left = msec - (int)timer.elapsed();
            if (left <= 0){
                if (may_time_out){
                    return QString();
                }
                fail("no answer in time");
            }
            if (m_socket.bytesAvailable() > 0 || m_socket.waitForReadyRead(std::min(left, 200))){
                m_buffer += m_socket.readAll();
            }
        }
    }

    Logger& m_logger;
    QString m_host;
    QSslSocket m_socket;
    QByteArray m_buffer;
    QStringList m_events;
    QString m_lost;             //  an EVENT ERROR that nobody has handled yet
    uint64_t m_commands = 0;
    double m_total_ms = 0;
    double m_max_ms = 0;
};


//  Connects the bridge to the Wii U, when it is not connected yet, and waits
//  for the first picture of the Wii U.
void make_connected(ProgramEnvironment& env, CancellableScope& scope, Bridge& bridge){
    const BridgeStatus status = bridge.status();
    if (status.region.empty()){
        env.log(
            "The bridge on the Pi is older than this program (no \"connecting\" state, fewer lines in its log): update it "
            "on the Pi (git pull and build it again, WiiU/vanilla-bridge/README.md).",
            COLOR_ORANGE
        );
    }
    if (status.last_error != 0){
        env.log("The bridge's last error: " + vanilla_error_text(status.last_error), COLOR_ORANGE);
    }
    if (status.state == "connected"){
        env.log("The bridge is connected to the Wii U already" +
            (status.frames >= 0 ? " (" + std::to_string(status.frames) + " pictures of the Wii U since)" : std::string()) + ".");
        return;
    }
    if (!status.paired){
        throw UserSetupError(
            env.logger(),
            "The Raspberry Pi is not paired with a Wii U yet: run \"Connect the GamePad\" with the four symbols "
            "that the Wii U shows after a press of its SYNC button."
        );
    }
    env.log("Connecting to the Wii U...", COLOR_BLUE);
    bridge.clear_lost();
    QElapsedTimer timer;
    timer.start();
    bridge.command("CONNECT");
    const QString event = bridge.wait_event(scope, {"EVENT CONNECTED"}, 40);
    if (event.isEmpty()){
        throw OperationFailedException(
            ErrorReportMode::NO_ERROR_REPORT,
            "The Wii U did not answer within 40 seconds. Is it on, and near the Wi-Fi adapter of the Pi? (A Wii U "
            "only talks to one GamePad: the real GamePad must be off.)"
        );
    }
    if (event.startsWith("EVENT ERROR")){
        throw OperationFailedException(
            ErrorReportMode::NO_ERROR_REPORT,
            "The connection to the Wii U failed (" + event.toStdString() + "). " + Bridge::error_text_of(event) + "."
        );
    }
    env.log(
        "Connected in " + QString::number((double)timer.elapsed() / 1000.0, 'f', 1).toStdString() + " s: the Wii U sends the GamePad's picture.",
        COLOR_BLUE
    );
}


//  The GamePad, worked through the bridge, and its screen.
class WiiUConsole : public PlayConsole{
public:
    WiiUConsole(Logger& logger, CancellableScope& scope, Bridge& bridge, MobileVideo& video, Language language)
        : m_logger(logger)
        , m_scope(scope)
        , m_bridge(bridge)
        , m_video(video)
        , m_language(language)
    {}

    static const PadLayout& gamepad_layout(){
        static const PadLayout layout{
            "a Wii U GamePad (the program plays it through a Raspberry Pi; it has a touch screen too, see the tool "
            "\"touch\")",
            {
                "A", "B", "X", "Y", "L", "R", "ZL", "ZR", "PLUS", "MINUS", "LSTICK", "RSTICK",
                "UP", "DOWN", "LEFT", "RIGHT",
            },
            {"left_stick", "right_stick"},
            false,
            "a real Nintendo Wii U",
            "On a Wii U, A is usually yes and B usually no or back.",
            true,
        };
        return layout;
    }

    virtual const PadLayout& layout() const override{
        return gamepad_layout();
    }
    virtual void hold(const PadInput& input, std::chrono::milliseconds duration) override{
        m_bridge.throw_if_lost();
        for (const std::string& name : input.buttons){
            m_bridge.command("BTN " + bridge_button(name) + " 1");
        }
        set_stick("LX", input.stick_x);
        set_stick("LY", -input.stick_y);   //  the bridge has up negative
        set_stick("RX", input.stick2_x);
        set_stick("RY", -input.stick2_y);
        try{
            m_scope.wait_for(duration);
        }catch (...){
            release_quietly();
            throw;
        }
        release();
    }
    virtual void mash(const std::string& name, std::chrono::milliseconds duration) override{
        m_bridge.throw_if_lost();
        const QString button = bridge_button(name);
        const auto end = std::chrono::steady_clock::now() + duration;
        try{
            while (std::chrono::steady_clock::now() < end){
                m_bridge.command("BTN " + button + " 1");
                m_scope.wait_for(std::chrono::milliseconds(60));
                m_bridge.command("BTN " + button + " 0");
                m_scope.wait_for(std::chrono::milliseconds(60));
            }
        }catch (...){
            release_quietly();
            throw;
        }
    }
    virtual void wait(std::chrono::milliseconds duration) override{
        m_scope.wait_for(duration);
    }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        //  A picture that came after what was done: the stream is a tenth of
        //  a second behind at most.
        m_bridge.throw_if_lost();
        QImage picture;
        quint64 serial = 0;
        m_video.latest(picture, &serial);
        if (m_video.wait_newer(picture, serial, 1500)){
            if (m_stale > 0){
                m_logger.log("The GamePad's picture moves again (after " + std::to_string(m_stale) + " looks without a new one).");
                m_stale = 0;
            }
        }else{
            //  The stream stands still: the Wi-Fi of the Wii U, ffmpeg on the
            //  Pi or the network to this computer. Said once, then counted.
            m_stale++;
            m_stale_total++;
            if (m_stale == 1){
                const QString error = m_video.error();
                m_logger.log(
                    "No new picture of the GamePad for 1.5 s" +
                    (error.isEmpty() ? std::string() : " (" + error.toStdString() + ")") +
                    ": the AI gets the last one.",
                    COLOR_ORANGE
                );
            }
            if (!m_video.latest(picture)){
                return false;
            }
        }
        const ImageRGB32 frame = QImage_to_ImageRGB32(picture);
        use(frame);
        return true;
    }
    virtual bool picture_is_new() const override{
        return m_stale == 0;
    }
    virtual std::string read_text(const ImageViewRGB32& picture) override{
        return OCR::ocr_read(m_language, picture, OCR::PageSegMode::AUTO);
    }

    //  Touches (x, y) of the GamePad's screen for "duration".
    void touch(int x, int y, std::chrono::milliseconds duration){
        m_bridge.throw_if_lost();
        m_bridge.command("TOUCH " + QString::number(x) + " " + QString::number(y));
        try{
            m_scope.wait_for(duration);
        }catch (...){
            release_quietly();
            throw;
        }
        m_bridge.command("TOUCH OFF");
    }

    //  Lets go of everything (also of the sticks this side remembers).
    void release(){
        m_bridge.command("RELEASE");
        std::fill(std::begin(m_axes), std::end(m_axes), 0);
    }
    void release_quietly(){
        m_bridge.release_quietly();
        std::fill(std::begin(m_axes), std::end(m_axes), 0);
    }

    //  For the log at the end.
    uint64_t looks_without_new_picture() const{
        return m_stale_total;
    }

private:
    //  The names of the layout as the bridge has them.
    static QString bridge_button(const std::string& name){
        if (name == "LSTICK"){
            return "L3";
        }
        if (name == "RSTICK"){
            return "R3";
        }
        return QString::fromStdString(name);
    }
    //  Only what changes is sent: a press of a button then waits for one
    //  command, not five (the sticks stay where RELEASE left them, in the middle).
    void set_stick(const char* axis, double value){
        const int v = (int)std::lround(std::clamp(value, -1.0, 1.0) * 32767.0);
        const int index =
            axis[0] == 'L' ? (axis[1] == 'X' ? 0 : 1) : (axis[1] == 'X' ? 2 : 3);
        if (m_axes[index] == v){
            return;
        }
        m_bridge.command(QString("AXIS ") + axis + " " + QString::number(v));
        m_axes[index] = v;
    }

    Logger& m_logger;
    CancellableScope& m_scope;
    Bridge& m_bridge;
    MobileVideo& m_video;
    const Language m_language;
    int m_axes[4] = {0, 0, 0, 0};   //  LX, LY, RX, RY as last sent
    uint64_t m_stale = 0;           //  looks in a row without a new picture
    uint64_t m_stale_total = 0;
};


//  The tools of any game, and a touch on the GamePad's screen.
class WiiUGame : public Game{
public:
    WiiUGame(WiiUConsole& console, GameFacts facts, AnyGameOptions options)
        : m_console(console)
        , m_options(options)
        , m_any(console, std::move(facts), options)
    {}

    virtual std::vector<PlayTool> tools() const override{
        std::vector<PlayTool> list = m_any.tools();
        PlayTool touch;
        touch.name = "touch";
        touch.description =
            "Touches the GamePad's touch screen at a point and lets go. x and y are pixels of a picture of the "
            "whole screen as \"look\" sends it (" + std::to_string(m_options.picture_width) + " x " +
            std::to_string(m_options.picture_height) + ", 0, 0 at the top left). ms: how long, 50 to 3000 "
            "(100 when left out). The GamePad's screen is the picture you see.";
        touch.input_schema =
            "{\"type\":\"object\",\"properties\":{"
            "\"x\":{\"type\":\"integer\",\"description\":\"from the left\"},"
            "\"y\":{\"type\":\"integer\",\"description\":\"from the top\"},"
            "\"ms\":{\"type\":\"integer\",\"description\":\"how long the touch lasts\"}"
            "},\"required\":[\"x\",\"y\"]}";
        list.push_back(std::move(touch));
        return list;
    }
    virtual std::string instructions() const override{
        return m_any.instructions() +
            "\n\nThe pictures are of the Wii U GamePad's own screen (854 x 480). Some games show something else on "
            "the TV: what you see is what the GamePad shows. Many Wii U games are played with the touch screen "
            "too (menus, maps): use the tool \"touch\" for it.";
    }
    virtual std::string screen() override{
        return m_any.screen();
    }
    virtual std::string tried() const override{
        return m_any.tried();
    }
    virtual PlayResult run(const PlayCall& call) override{
        if (call.name != "touch"){
            return m_any.run(call);
        }
        PlayResult result;
        const QJsonObject input = QJsonDocument::fromJson(QByteArray::fromStdString(call.input)).object();
        if (!input.contains("x") || !input.contains("y")){
            result.is_error = true;
            result.text = "touch needs x and y.";
            return result;
        }
        const int x = input.value("x").toInt();
        const int y = input.value("y").toInt();
        if (x < 0 || y < 0 || x >= m_options.picture_width || y >= m_options.picture_height){
            result.is_error = true;
            result.text = "x and y must be inside the picture: 0 to " + std::to_string(m_options.picture_width - 1) +
                " and 0 to " + std::to_string(m_options.picture_height - 1) + ".";
            return result;
        }
        const int ms = std::clamp(input.contains("ms") ? input.value("ms").toInt() : 100, 50, 3000);
        int gx = 0;
        int gy = 0;
        touch_point(x, y, m_options.picture_width, m_options.picture_height, gx, gy);
        m_console.touch(gx, gy, std::chrono::milliseconds(ms));
        m_any.done(call);
        result.text = "Touched (" + std::to_string(x) + ", " + std::to_string(y) + ") for " + std::to_string(ms) +
            " ms. Look to see what it did.";
        return result;
    }

private:
    WiiUConsole& m_console;
    const AnyGameOptions m_options;
    AnyGame m_any;
};


class WiiUHost : public Host{
public:
    WiiUHost(ProgramEnvironment& env, CancellableScope& scope)
        : m_env(env)
        , m_scope(scope)
    {}
    virtual void log(const std::string& text, Color color) override{
        m_env.log(text, color);
    }
    virtual void show(const std::string& text, Color color) override{
        //  No video panel for this program: what would be on it goes in the log.
        (void)text;
        (void)color;
    }
    virtual void count(uint64_t actions, const PlayUsage& usage) override{
        (void)actions;
        (void)usage;
    }
    virtual CancellableScope& scope() override{
        return m_scope;
    }

private:
    ProgramEnvironment& m_env;
    CancellableScope& m_scope;
};


const std::string EXPERIMENTAL =
    "<b>Experimental:</b> new, and not tried on a Wii U yet: tell us how it goes (the issue \"Wii U: testers "
    "wanted\" on GitHub). ";

const std::string NEEDS =
    "<b>What it needs:</b> a Raspberry Pi with a USB Wi-Fi adapter that does 5 GHz (one that Vanilla lists as "
    "working), near the Wii U, running vanilla-pipe and aiplaysall-wiiu-bridge (the steps are in "
    "WiiU/vanilla-bridge/README.md), and its address, which the setup asks for (Settings, \"Open the setup\"). "
    "The Wii U then takes the Pi as its GamePad: the real GamePad must be off, and is paired again with the "
    "SYNC button when you want it back.";


//  What the log needs to help from afar: where the bridge is, whether
//  there is a token (never the token itself), and this program's build.
void log_setup(ProgramEnvironment& env, const char* program){
    env.log(
        PROGRAM_NAME + " build " + PROGRAM_BUILD + " (Wii U: " + program + ", experimental). Raspberry Pi: " +
        (bridge_host().isEmpty() ? std::string("not set") : bridge_host().toStdString()) +
        ", token " + (mobile_token().trimmed().isEmpty() ? "none" : "set") + ".",
        COLOR_BLUE
    );
}

//  How much two pictures of the GamePad differ, 0 to 100: the mean
//  difference of their grey levels at 64 x 36.
double picture_difference(const QImage& a, const QImage& b){
    if (a.isNull() || b.isNull()){
        return 0;
    }
    const QImage x = a.scaled(64, 36, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_Grayscale8);
    const QImage y = b.scaled(64, 36, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_Grayscale8);
    double sum = 0;
    for (int r = 0; r < 36; r++){
        const uchar* p = x.constScanLine(r);
        const uchar* q = y.constScanLine(r);
        for (int c = 0; c < 64; c++){
            sum += std::abs((int)p[c] - (int)q[c]);
        }
    }
    return sum / (64.0 * 36.0) / 255.0 * 100.0;
}

//  Saves a picture of the GamePad in the folder WiiU of the user files.
void save_gamepad_picture(ProgramEnvironment& env, const QImage& picture, const char* what){
    const QString folder = QString::fromStdString(USER_FILE_PATH()) + "WiiU/";
    QDir().mkpath(folder);
    const QString file = folder + "GamePad-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + "-" + what + ".png";
    if (picture.save(file)){
        env.log("Saved " + file.toStdString() + ".");
    }else{
        env.log("Could not save " + file.toStdString() + ".", COLOR_ORANGE);
    }
}


//  ---- Connect the GamePad

class ConnectProgram_Descriptor : public ComputerProgramDescriptor{
public:
    ConnectProgram_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:WiiUConnect",
            WIIU_LIST_NAME, "Connect the GamePad",
            "",
            "Pairs the Raspberry Pi with the Wii U as its GamePad, connects, and checks the picture and a button.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
};

class ConnectProgram : public ComputerProgramInstance{
public:
    ConnectProgram()
        : SETUP_TEXT(
            EXPERIMENTAL + NEEDS + "<br>"
            "<b>What it does:</b> the first time, press the red SYNC button on the Wii U (or pick the GamePad "
            "pairing in its settings): the TV shows four symbols. Type them below and start. The Pi is paired, "
            "connects, and a picture of the GamePad's screen is saved. After that, leave the symbols empty: it "
            "only connects and checks."
        )
        , SYNC_CODE(
            false,
            "<b>The four symbols (only to pair):</b><br>As letters: S spade, H heart, D diamond, C club, from left "
            "to right, for example SHDC. Empty: the Pi was paired before.",
            LockMode::LOCK_WHILE_RUNNING,
            "", "SHDC"
        )
        , PRESS_HOME(
            "<b>Press HOME as a test:</b><br>When connected, the program presses HOME once: the Wii U's HOME "
            "menu should open on the GamePad's screen. Off: no button is pressed.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , SAVE_PICTURE(
            "<b>Save a picture of the GamePad's screen</b> in the folder WiiU of the program's user files.",
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
    {
        PA_ADD_OPTION(SETUP_TEXT);
        PA_ADD_OPTION(SYNC_CODE);
        PA_ADD_OPTION(PRESS_HOME);
        PA_ADD_OPTION(SAVE_PICTURE);
    }

    virtual std::string check_validity() const override{
        const std::string typed = SYNC_CODE;
        if (!typed.empty() && sync_code_of(typed).empty()){
            return "The symbols are four of S, H, D and C (spade, heart, diamond, club), like SHDC.";
        }
        return std::string();
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        log_setup(env, "Connect the GamePad");
        Bridge bridge(env.logger(), bridge_host());
        bridge.open();
        env.log("The bridge answers at " + bridge.where() + ".");
        //  The network between this computer and the Pi: every press waits
        //  for one of these.
        for (int c = 0; c < 10; c++){
            bridge.command("PING");
        }
        env.log("Network to the Pi: " + bridge.stats_text() + ".");

        const std::string code = sync_code_of(SYNC_CODE);
        if (!code.empty()){
            env.log("Pairing with the symbols " + code + "...", COLOR_BLUE);
            bridge.clear_lost();
            bridge.command(QString::fromStdString("SYNC " + code));
            const QString event = bridge.wait_event(scope, {"EVENT SYNCED"}, 120);
            if (event.isEmpty()){
                throw OperationFailedException(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "No pairing within two minutes. Were the symbols still on the TV? (They change with each press of SYNC.)"
                );
            }
            if (event.startsWith("EVENT ERROR")){
                throw OperationFailedException(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "The pairing failed (" + event.toStdString() + "). " + Bridge::error_text_of(event) + "."
                );
            }
            env.log("Paired: the Pi is the Wii U's GamePad now.", COLOR_BLUE);
        }

        make_connected(env, scope, bridge);

        MobileVideo video(bridge_host(), BRIDGE_PICTURE_PORT, mobile_token().trimmed(), 10, GAMEPAD_WIDTH);
        video.start();
        try{
            QElapsedTimer timer;
            timer.start();
            QImage picture;
            quint64 serial = 0;
            if (!video.wait_newer(picture, 0, 15000, &serial)){
                const QString video_error = video.error();
                throw OperationFailedException(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "Connected, but no picture of the GamePad's screen came in 15 seconds" +
                    (video_error.isEmpty() ? std::string() : " (" + video_error.toStdString() + ")") +
                    ". Is ffmpeg installed on the Pi (sudo apt install ffmpeg)? The bridge's own window on the Pi says more."
                );
            }
            env.log(
                "The picture works: " + std::to_string(picture.width()) + " x " + std::to_string(picture.height()) +
                ", the first after " + std::to_string(timer.elapsed()) + " ms.",
                COLOR_BLUE
            );
            //  How many pictures a second come here (the bridge makes 10).
            const quint64 first = serial;
            scope.wait_for(std::chrono::seconds(3));
            video.latest(picture, &serial);
            const double fps = (double)(serial - first) / 3.0;
            env.log(
                "Pictures a second: " + QString::number(fps, 'f', 1).toStdString() + " (the bridge sends 10).",
                fps >= 7 ? COLOR_BLUE : COLOR_ORANGE
            );
            if (SAVE_PICTURE){
                save_gamepad_picture(env, picture, "connected");
            }

            if (PRESS_HOME){
                const QImage before = picture;
                env.log("Pressing HOME...");
                bridge.throw_if_lost();
                bridge.command("BTN HOME 1");
                scope.wait_for(std::chrono::milliseconds(150));
                bridge.command("BTN HOME 0");
                //  The HOME menu takes a moment to open.
                scope.wait_for(std::chrono::milliseconds(2000));
                QImage after;
                video.latest(after);
                const double difference = picture_difference(before, after);
                if (difference >= 3){
                    env.log(
                        "Pressed HOME: the GamePad's screen changed (" + QString::number(difference, 'f', 1).toStdString() +
                        "%), so the press arrived. The HOME menu should be on it now (HOME again closes it).",
                        COLOR_BLUE
                    );
                }else{
                    env.log(
                        "Pressed HOME, but the GamePad's screen hardly changed (" + QString::number(difference, 'f', 1).toStdString() +
                        "%). Either the press did not arrive, or the screen was one where HOME does nothing. Look at the "
                        "TV and the saved pictures.",
                        COLOR_ORANGE
                    );
                }
                if (SAVE_PICTURE){
                    save_gamepad_picture(env, after, "after-home");
                }
            }
            bridge.throw_if_lost();
            bridge.status();
            env.log("Bridge: " + bridge.stats_text() + ".");
        }catch (...){
            video.stop();
            throw;
        }
        video.stop();

        env.log("The GamePad works. AI Plays (Wii U) can play now.", COLOR_GREEN);
    }

private:
    StaticTextOption SETUP_TEXT;
    StringOption SYNC_CODE;
    BooleanCheckBoxOption PRESS_HOME;
    BooleanCheckBoxOption SAVE_PICTURE;
};

std::unique_ptr<ComputerProgramInstance> ConnectProgram_Descriptor::make_instance() const{
    return std::make_unique<ConnectProgram>();
}


//  ---- AI Plays

enum class Picture{
    SMALL,
    NORMAL,
    LARGE,
};

class PlayProgram_Descriptor : public ComputerProgramDescriptor{
public:
    PlayProgram_Descriptor()
        : ComputerProgramDescriptor(
            "AIPlaysAll:WiiUClaudePlays",
            WIIU_LIST_NAME, "AI Plays",
            "",
            "An AI plays the game on the Wii U toward a goal you give it: it looks at the GamePad's screen and "
            "works its buttons, sticks and touch screen.",
            PanelQualityStanding::EXPERIMENTAL
        )
    {}
    virtual std::unique_ptr<ComputerProgramInstance> make_instance() const override;
};

class PlayProgram : public ComputerProgramInstance{
public:
    PlayProgram()
        : SETUP_TEXT(
            EXPERIMENTAL + "<b>Many games save by themselves:</b> what the AI does in the game can be final. Where "
            "that matters, make a save or a backup of your own first.<br>"
            "<b>What it does:</b> an AI plays the game toward the goal below. It gets "
            "small pictures of the GamePad's screen and the text the program reads from it, and works the GamePad: "
            "buttons pressed, buttons and sticks held, a button mashed, the touch screen touched. It sees the "
            "GamePad, not the TV: in a game that shows the game on the TV only, switch it to play on the GamePad "
            "where the game has that.<br>"
            "<b>Who pays:</b> with \"The program's AI\", the AI of the panel \"AI Assistant\": the pictures go to its "
            "service, which bills you for each request (Anthropic, with your Claude API key). Without a key: let another AI program of "
            "your own play, such as Claude Code or Codex (see \"Who plays\").<br>" + NEEDS + " Run \"Connect the GamePad\" once first."
        )
        , KNOWN_GAME(
            KNOWN_GAME_LABEL, known_games_database(known_games_on("wiiu")), LockMode::LOCK_WHILE_RUNNING, 0
        )
        , WHO()
        , GOAL(
            "<b>Goal:</b><br>What the AI should do, in your own words (any language). Say where the game is at, if "
            "that helps, and when the goal is reached. (Not used when another AI program plays: give the goal to that program.)",
            LockMode::LOCK_WHILE_RUNNING,
            "Look at the screen and say which game it shows, where it is at and what could be done from here. "
            "Do not press anything.",
            "For example: Open the map on the GamePad and tell me where the player is."
        )
        , ABOUT(
            "<b>About the game (optional):</b><br>Which game it is and what the AI should know about it: its "
            "controls, where the save is, what to stay away from. Without it the AI finds out from the screen.",
            LockMode::LOCK_WHILE_RUNNING,
            "",
            "For example: Mario Kart 8. The race is played on the GamePad's screen."
        )
        , TEXT_LANGUAGE(
            "<b>Language of the text:</b><br>The language of the text in the game. The program reads text from the "
            "screen (the tool \"read_text\") in this language, and the AI is told which it is.",
            LanguageSet{
                Language::English, Language::Japanese, Language::Spanish, Language::French, Language::German,
                Language::Italian, Language::Korean, Language::ChineseSimplified, Language::ChineseTraditional,
            },
            LockMode::LOCK_WHILE_RUNNING,
            true
        )
        , MODEL(
            "<b>Model:</b><br>(Only when the program's AI plays.) The smallest model is the fastest and by far the "
            "cheapest, and enough for simple goals. A larger one finds its way better, and costs many times more.",
            {
                {Model::HAIKU,  "haiku",    "Claude Haiku 5.5 (fastest, cheapest)"},
                {Model::SONNET, "sonnet",   "Claude Sonnet 5.6 (about 20 times the price)"},
                {Model::OPUS,   "opus",     "Claude Opus 5.6 (about 40 times the price)"},
                {Model::FABLE,  "fable",    "Claude Fable 5.2 (about 80 times the price)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Model::HAIKU
        )
        , MAX_ACTIONS(
            "<b>Stop after actions:</b><br>An action is one thing the AI has the program do: a look, a reading, "
            "some button presses, a touch, a wait.",
            LockMode::LOCK_WHILE_RUNNING,
            100, 1, 100000
        )
        , MAX_COST(
            "<b>Stop at a cost of (US dollars):</b><br>(Only when the program's AI plays.) Estimated from "
            "the public prices; the invoice is what counts. 0: no limit.",
            LockMode::LOCK_WHILE_RUNNING,
            0.50, 0, 1000
        )
        , PICTURE(
            "<b>Pictures for the AI:</b><br>Of the whole GamePad screen. Larger pictures show more and cost more "
            "tokens each.",
            {
                {Picture::SMALL,    "small",    "427 x 240 (about 137 tokens a picture)"},
                {Picture::NORMAL,   "normal",   "640 x 360 (about 299 tokens)"},
                {Picture::LARGE,    "large",    "854 x 480 (about 547 tokens, the GamePad's own size)"},
            },
            LockMode::LOCK_WHILE_RUNNING,
            Picture::NORMAL
        )
        , ALLOW_HOME(
            "<b>The AI may press HOME:</b><br>HOME leaves the game for the Wii U's HOME menu. Off: the program "
            "does not press it, whatever the AI asks for.",
            LockMode::LOCK_WHILE_RUNNING,
            false
        )
        , MEASURE_TIMING(MEASURE_TIMING_LABEL, LockMode::LOCK_WHILE_RUNNING, false)
        , PRESS_MS(PRESS_MS_LABEL, LockMode::LOCK_WHILE_RUNNING, 0, 0, 500)
        , VIDEO_DELAY_MS(VIDEO_DELAY_MS_LABEL, LockMode::LOCK_WHILE_RUNNING, 0, 0, 1000)
    {
        PA_ADD_OPTION(SETUP_TEXT);
        PA_ADD_OPTION(KNOWN_GAME);
        add_option(TELL.ORDERS, "ORDERS");
        add_option(WHO.PLAYER, "PLAYER");
        add_option(WHO.PORT, "MCP_PORT");
        add_option(WHO.IDLE, "MCP_IDLE");
        PA_ADD_OPTION(GOAL);
        PA_ADD_OPTION(ABOUT);
        PA_ADD_OPTION(TEXT_LANGUAGE);
        PA_ADD_OPTION(MODEL);
        PA_ADD_OPTION(MAX_ACTIONS);
        PA_ADD_OPTION(MAX_COST);
        PA_ADD_OPTION(PICTURE);
        PA_ADD_OPTION(ALLOW_HOME);
        add_option(TELL.ALOUD, "ALOUD");
        add_option(TELL.VIEWERS, "VIEWERS");
        PA_ADD_OPTION(MEASURE_TIMING);
        PA_ADD_OPTION(PRESS_MS);
        PA_ADD_OPTION(VIDEO_DELAY_MS);
    }

    virtual void program(ProgramEnvironment& env, CancellableScope& scope) override{
        log_setup(env, "AI Plays");

        const bool external = WHO.claude_code();
        const std::string goal = trimmed(GOAL);
        if (!external){
            if (goal.empty()){
                throw UserSetupError(env.logger(), "Write down a goal for the AI first.");
            }
            const std::string unavailable = PlaySession::why_unavailable(scope);
            if (!unavailable.empty()){
                throw UserSetupError(env.logger(), unavailable);
            }
        }

        AnyGameOptions options;
        switch ((Picture)PICTURE){
        case Picture::SMALL:
            options.picture_width = 427;
            options.picture_height = 240;
            break;
        case Picture::NORMAL:
            options.picture_width = 640;
            options.picture_height = 360;
            break;
        case Picture::LARGE:
            options.picture_width = GAMEPAD_WIDTH;
            options.picture_height = GAMEPAD_HEIGHT;
            break;
        }
        options.allow_home = ALLOW_HOME;
        options.external = external;
        //  How presses are played and how late the picture comes, over Wi-Fi
        //  (ClaudePlays_Consoles.cpp).
        {
            const ConsoleTraits traits = console_traits("wiiu");
            const uint32_t press_ms = PRESS_MS;
            const uint32_t video_delay_ms = VIDEO_DELAY_MS;
            options.timing = timing_by_hand(traits.timing, press_ms, video_delay_ms);
            env.log(
                "Timing: " + timing_text(options.timing) +
                (press_ms > 0 || video_delay_ms > 0 ? " (set by hand). " : ". ") + traits.why
            );
        }

        GameFacts facts;
        facts.notes =
            "The console is a Wii U, played through its GamePad. Wii U games use A, B, X, Y, L, R, ZL, ZR, PLUS "
            "(often the pause or start menu), MINUS, the two sticks, the d-pad and the touch screen.";
        facts.user_notes = trimmed(ABOUT);
        //  A well-known game that the user picked: its controls.
        if (const KnownGame* known = chosen_known_game(known_games_on("wiiu"), KNOWN_GAME.current_value())){
            facts.name = known->name;
            facts.notes += " " + known->notes;
            if (!known->yes_no.empty()){
                facts.yes_no = known->yes_no;
            }
            env.log("Game: " + known->name, COLOR_BLUE);
        }
        const Language text_language = TEXT_LANGUAGE;
        if (text_language != Language::English){
            facts.text_language = language_data(text_language).name;
        }

        Limits limits;
        limits.max_actions = (uint64_t)(uint32_t)MAX_ACTIONS;
        limits.max_cost = MAX_COST;
        const Model model = MODEL;

        Bridge bridge(env.logger(), bridge_host());
        bridge.open();
        make_connected(env, scope, bridge);

        MobileVideo video(bridge_host(), BRIDGE_PICTURE_PORT, mobile_token().trimmed(), 10, GAMEPAD_WIDTH);
        video.start();
        try{
            QImage first;
            if (!video.wait_newer(first, 0, 15000)){
                const QString error = video.error();
                throw OperationFailedException(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "No picture of the GamePad's screen came in 15 seconds" +
                    (error.isEmpty() ? std::string() : " (" + error.toStdString() + ")") + "."
                );
            }

            WiiUConsole console(env.logger(), scope, bridge, video, text_language);
            //  Measured on this setup first, when asked (a menu that DOWN and UP
            //  move in on the screen).
            if (MEASURE_TIMING){
                options.timing = measured_timing(
                    console, "wiiu", options.timing,
                    [&](const std::string& text, bool measured){
                        env.log(text, measured ? COLOR_BLUE : COLOR_ORANGE);
                    }
                );
            }else if ((uint32_t)PRESS_MS == 0 && (uint32_t)VIDEO_DELAY_MS == 0){
                //  Measured before on this console: that.
                options.timing = saved_timing("wiiu", options.timing, [&](const std::string& text){
                    env.log(text, COLOR_BLUE);
                });
            }
            WiiUGame game(console, facts, options);
            WiiUHost host(env, scope);
            PlayerSession player(
                env.logger(), scope, host, game, TELL,
                (facts.name.empty() ? std::string("Wii U") : facts.name) + ": AI Plays", external
            );
            Ending ending;
            if (external){
                ending = serve_claude_code(env.logger(), player.host(), player.game(), WHO, limits);
            }else{
                PlaySession::Setup setup = make_setup(player.game(), model);
                setup.viewers = player.viewers();
                PlaySession claude(std::move(setup));
                env.log(
                    "AI Plays: " + PlaySession::who_answers(scope, model_id(model)) + ", at most " + std::to_string(limits.max_actions) +
                    " actions" + (limits.max_cost > 0 ? ", at most about " + money(limits.max_cost) : std::string(", no cost limit")) +
                    ". Goal: " + one_line(goal, 300),
                    COLOR_BLUE
                );
                ending = play(player.host(), player.game(), claude, goal, limits);
                if (ending.failed){
                    player.ended(scope, ending);
                    throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, ending.summary);
                }
            }
            env.log("AI Plays: " + ending.summary, ending.reached ? COLOR_BLUE : COLOR_ORANGE);
            player.ended(scope, ending);
            note_ending(ending);
            env.log(
                "Bridge: " + bridge.stats_text() + "; " + std::to_string(console.looks_without_new_picture()) +
                " looks without a new picture."
            );
        }catch (...){
            env.log("Bridge: " + bridge.stats_text() + ".");
            bridge.release_quietly();
            video.stop();
            throw;
        }
        bridge.release_quietly();
        video.stop();
    }

private:
    StaticTextOption SETUP_TEXT;
    IntegerEnumDropdownOption KNOWN_GAME;
    WhoPlays WHO;
    //  The player tells the AI something, and a voice reads it out; viewers vote.
    PlayerOptions TELL;
    TextEditOption GOAL;
    TextEditOption ABOUT;
    OCR::LanguageOCROption TEXT_LANGUAGE;
    EnumDropdownOption<Model> MODEL;
    SimpleIntegerOption<uint32_t> MAX_ACTIONS;
    FloatingPointOption MAX_COST;
    EnumDropdownOption<Picture> PICTURE;
    BooleanCheckBoxOption ALLOW_HOME;
    BooleanCheckBoxOption MEASURE_TIMING;
    SimpleIntegerOption<uint32_t> PRESS_MS;
    SimpleIntegerOption<uint32_t> VIDEO_DELAY_MS;
};

std::unique_ptr<ComputerProgramInstance> PlayProgram_Descriptor::make_instance() const{
    return std::make_unique<PlayProgram>();
}


}   //  namespace



WiiUList::WiiUList()
    : PanelListDescriptor(WIIU_LIST_NAME)
{
    m_icon = QImage_to_ImageRGB32(make_game_card(WIIU_LIST_NAME, qRgb(0x1f, 0x8f, 0xc4)));
}

std::vector<PanelEntry> WiiUList::make_panels() const{
    std::vector<PanelEntry> ret;
    ret.emplace_back("---- Nintendo Wii U (experimental) ----");
    ret.emplace_back(std::make_unique<ConnectProgram_Descriptor>());
    ret.emplace_back(std::make_unique<PlayProgram_Descriptor>());
    return ret;
}

size_t wiiu_program_count(){
    return 2;
}



}
}
}
