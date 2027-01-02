/*  AIPlaysAll: the consoles over the network in the setup
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <chrono>
#include <string>
#include <QByteArray>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <algorithm>
#include <initializer_list>
#include <memory>
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/PersistentSettings.h"
#include "AIPlaysAll_3DS.h"
#include "AIPlaysAll_3DSChiruno.h"
#include "AIPlaysAll_3DSLink.h"
#include "AIPlaysAll_3DSMemory.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_Setup.h"
#include "AIPlaysAll_SwitchPiSetup.h"
#include "AIPlaysAll_VirtualPadSetup.h"
#include "AIPlaysAll_Vita.h"
#include "AIPlaysAll_WiiU.h"
#include "AIPlaysAll_NetConsoles.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

namespace{

//  A test in the setup waits for this: a few seconds at most.
constexpr int WAIT_MS = 4000;

//  Where vita-agent-bridge's README keeps the token on the computer (as
//  AIPlaysAll_Vita.cpp reads it).
QString vita_token_file(){
    return QDir::homePath() + "/.vita-agent-token";
}
bool vita_token_there(){
    QFile file(vita_token_file());
    if (!file.open(QIODevice::ReadOnly)){
        return false;
    }
    return !Vita::token_of(file.read(4096).toStdString()).empty();
}

//  One line from the socket ("" when none came in time).
QString read_line(QTcpSocket& socket, int msec){
    QByteArray buffer;
    QElapsedTimer timer;
    timer.start();
    for (;;){
        const qsizetype end = buffer.indexOf('\n');
        if (end >= 0){
            return QString::fromUtf8(buffer.left(end)).trimmed();
        }
        const int left = msec - (int)timer.elapsed();
        if (left <= 0){
            return QString::fromUtf8(buffer).trimmed();
        }
        if (socket.bytesAvailable() > 0 || socket.waitForReadyRead(std::min(left, 300))){
            buffer += socket.readAll();
        }else if (socket.state() != QAbstractSocket::ConnectedState){
            return QString::fromUtf8(buffer).trimmed();
        }
    }
}

QString lines(std::initializer_list<const char*> advice){
    QString out;
    for (const char* one : advice){
        out += "\n" + tr_ui(one);
    }
    return out;
}

bool check_wiiu(const QString& host, QString& message){
    QTcpSocket socket;
    socket.connectToHost(host, (quint16)WiiU::BRIDGE_COMMAND_PORT);
    if (!socket.waitForConnected(WAIT_MS)){
        message = tr_ui("No answer from the Raspberry Pi at %1.").arg(host) + lines({
            "Start vanilla-pipe and the bridge on the Pi (steps 2 and 3), and leave both terminals open.",
            "Check the address: on the Pi, the command hostname -I shows it.",
            "The Pi and this computer must be on the same network, and a firewall must let ports 51200 to 51202 through.",
        });
        return false;
    }
    const QString hello = read_line(socket, WAIT_MS);
    if (!hello.startsWith("HELLO aiplaysall-wiiu-bridge")){
        message = tr_ui("Something answers at %1, but it is not the bridge of AIPlaysAll.").arg(host) + lines({
            "Check the address: it is the Raspberry Pi with the Wi-Fi adapter for the Wii U.",
            "Start the bridge again with the command of step 3.",
        });
        return false;
    }
    message = tr_ui("The bridge on the Raspberry Pi answers. Next: the program Connect the GamePad pairs it with the Wii U.");
    return true;
}

bool check_vita(const QString& host, const QString& token, QString& message){
    if (token.isEmpty()){
        message = tr_ui("Type the token first: the 64 characters of ur0:data/vita-agent-bridge/token.txt on the Vita.");
        return false;
    }
    QTcpSocket socket;
    socket.connectToHost(host, (quint16)Vita::BRIDGE_PORT);
    if (!socket.waitForConnected(WAIT_MS)){
        message = tr_ui("No answer from the Vita at %1.").arg(host) + lines({
            "Wake the Vita up: it cannot answer while it sleeps.",
            "Check the address under Settings, Network, Wi-Fi Settings on the Vita.",
            "Check that the plugin of vita-agent-bridge is under *KERNEL in ur0:tai/config.txt, and restart the Vita.",
        });
        return false;
    }
    const QByteArray bytes = ("AUTH " + token + " status\n").toUtf8();
    socket.write(bytes);
    socket.waitForBytesWritten(WAIT_MS);
    const QString reply = read_line(socket, WAIT_MS);
    if (reply == "ERR auth"){
        message = tr_ui("The Vita answers, but refuses the token.") + lines({
            "Copy the token again from ur0:data/vita-agent-bridge/token.txt on the Vita: all 64 characters.",
        });
        return false;
    }
    if (!reply.startsWith("OK vita-agent-bridge")){
        message = tr_ui("Something answers at %1, but it is not vita-agent-bridge.").arg(host) + lines({
            "Check the address under Settings, Network, Wi-Fi Settings on the Vita.",
        });
        return false;
    }
    message = tr_ui("Connected to the Vita: %1.").arg(reply.mid(3).left(80));
    return true;
}

//  ChirunoMod, or another program for the picture on its port: which one it is shows
//  in its pictures. False: nothing has that port.
bool find_chiruno(const QString& host, bool& ok, QString& message){
    const ThreeDS::ChirunoTest test = ThreeDS::test_chiruno(host, WAIT_MS, 20000);
    ok = test == ThreeDS::ChirunoTest::PICTURES;
    if (ok){
        message = tr_ui("ChirunoMod answers on the 3DS, and its pictures come in. The program Connect the 3DS checks the buttons.");
    }else{
        message = tr_ui("A program for the picture answers on the 3DS at %1, but no picture came.").arg(host) + lines({
            "Is the Rosalina menu still open on the 3DS? Close it with B: no picture comes while it is open.",
            "Close other 3DS viewers: the 3DS sends its picture to one program only.",
            "Does the light of the 3DS keep flashing yellow and purple? Then ChirunoMod hangs: turn the 3DS off and on, and start it again (step 3).",
            "Is it another program than ChirunoMod? Start ChirunoMod instead (step 3), and keep the 3DS awake.",
        });
    }
    return test != ThreeDS::ChirunoTest::NO_ANSWER;
}

bool check_3ds(const QString& host, QString& message){
    QHostAddress address;
    if (!address.setAddress(host)){
        message = tr_ui("Type the address as numbers, like 192.168.1.70: the 3DS has no name on the network.");
        return false;
    }
    const auto answers = [&](int port){
        QTcpSocket socket;
        socket.connectToHost(address, (quint16)port);
        if (!socket.waitForConnected(WAIT_MS)){
            return false;
        }
        socket.disconnectFromHost();
        return true;
    };
    //  NTR-HR takes its commands on this port; only connecting starts no
    //  stream. InputRedirection is UDP and answers nothing, so it cannot be
    //  asked here.
    if (answers(ThreeDS::NTR_PORT)){
        message = tr_ui("NTR-HR answers on the 3DS. The program Connect the 3DS checks the buttons and the pictures.");
        return true;
    }
    bool chiruno = false;
    if (find_chiruno(host, chiruno, message)){
        return chiruno;
    }
    //  The RNG programs of Ultra Sun and Ultra Moon need only Luma3DS itself.
    if (answers(ThreeDS::DEBUGGER_PORT)){
        message = tr_ui("Luma3DS answers: enough for Shiny RNG and Trainer ID RNG. The other programs need the picture too, and no program for it answers (step 3).");
        return true;
    }
    message = tr_ui("No answer from the 3DS at %1.").arg(host) + lines({
        "Start the program for the picture (step 3): after a restart of the 3DS it is off. Does the light of the 3DS keep flashing yellow and purple? Then turn the 3DS off and on first.",
        "Check the address: it is at the top right of the Rosalina menu while InputRedirection is on.",
        "Only for Shiny RNG and Trainer ID RNG? Those need no picture. In the Rosalina menu, under Debugger options, choose \"Enable debugger\" and test again.",
        "Keep the 3DS awake, with its Wi-Fi on, near the router.",
    });
    return false;
}

bool check_sysbot(const QString& text, QString& message){
    QString host;
    int port = SYSBOT_PORT;
    split_sysbot_address(text, host, port);
    QTcpSocket socket;
    socket.connectToHost(host, (quint16)port);
    if (!socket.waitForConnected(WAIT_MS)){
        message = tr_ui("No answer from sys-botbase at %1.").arg(host + ":" + QString::number(port)) + lines({
            "Check that the Switch is on, awake and running its custom firmware, with sys-botbase 3 installed.",
            "Check the address under System Settings, Internet on the Switch, and that the computer is on the same network.",
            "sys-botbase listens on port 6000: write the address as 192.168.1.90:6000.",
            "Did the Switch or Atmosphere get an update? Then put the newest sys-botbase 3 and ldn_mitm on the SD card too.",
        });
        return false;
    }
    socket.write("getVersion\r\n");
    socket.waitForBytesWritten(WAIT_MS);
    const QString version = read_line(socket, WAIT_MS);
    if (version.startsWith("3.")){
        message = tr_ui("sys-botbase %1 answers on the Switch.").arg(version.left(20));
        return true;
    }
    if (version.startsWith("2.")){
        message = tr_ui("This is sys-botbase %1: Pokemon Automation needs version 3.").arg(version.left(20)) + lines({
            "Install sys-botbase 3 as the Setup Guide of Pokemon Automation says, and restart the Switch.",
        });
        return false;
    }
    if (version.isEmpty()){
        //  Version 3 serves one connection at a time. A second one waits in the
        //  queue of the Switch: connected, and never answered.
        message = tr_ui("%1 connects but gives no answer: another program is probably using sys-botbase.").arg(host + ":" + QString::number(port)) + lines({
            "sys-botbase 3 talks to one program at a time. Close the program that uses TCP: sys-botbase (look in the other installations too), and tools such as owoow or SysBot. Then test again.",
            "Nothing else open? Restart the Switch: sys-botbase can hold on to a connection that broke off.",
            "Check the address under System Settings, Internet on the Switch.",
        });
        return false;
    }
    message = tr_ui("Something answers at %1, but it is not sys-botbase.").arg(host + ":" + QString::number(port)) + lines({
        "Check the address under System Settings, Internet on the Switch.",
    });
    return false;
}

}


void split_sysbot_address(const QString& text, QString& host, int& port){
    host = text.trimmed();
    port = SYSBOT_PORT;
    const qsizetype colon = host.lastIndexOf(':');
    if (colon > 0 && host.indexOf(':') == colon){
        bool ok = false;
        const int value = host.mid(colon + 1).toInt(&ok);
        if (ok && value >= 1 && value <= 65535){
            port = value;
        }
        host = host.left(colon).trimmed();
    }
}
bool sysbot_address(QString& host, int& port){
    split_sysbot_address(QString::fromStdString(std::string(GlobalSettings::instance().SYSBOT_HOST)), host, port);
    return !host.isEmpty();
}

bool is_net_console(const QString& code){
    return code == "wiiu" || code == "vita" || code == "3ds";
}

void fill_net_consoles(SetupRequest& request){
    GlobalSettings& settings = GlobalSettings::instance();
    request.wiiu_host = QString::fromStdString(std::string(settings.WIIU_HOST)).trimmed();
    request.vita_host = QString::fromStdString(std::string(settings.VITA_HOST)).trimmed();
    request.n3ds_host = QString::fromStdString(std::string(settings.N3DS_HOST)).trimmed();
    request.vita_token_kept = vita_token_there();
    request.sysbot_host = QString::fromStdString(std::string(settings.SYSBOT_HOST)).trimmed();
    request.switch_pi_host = kept_switch_pi();
    request.switch_pi_token_kept = switch_pi_token_kept(request.switch_pi_host);
    request.net_check = [](const QString& console, const QString& host, const QString& token, QString& message){
        const bool ok = check_net_console(console, host, token, message);
        //  (For a test log: whether it was tested, and what came out. Not the token.)
        global_logger_tagged().log(
            "Setup: test of the connection with " + console.toStdString() + " at " + host.trimmed().toStdString() + ": " +
            (ok ? "it works. " : "it does not work. ") + message.section('\n', 0, 0).toStdString()
        );
        return ok;
    };
    request.net_keep = [](const QString& console, const QString& host, const QString& token, QString& error){
        return keep_net_console(console, host, token, error);
    };
}

bool check_net_console(const QString& code, const QString& host_typed, const QString& token_typed, QString& message){
    const QString host = host_typed.trimmed();
    if (code == VIRTUAL_PAD_CODE){
        return check_virtual_pad(host, message);
    }
    if (host.isEmpty()){
        message = tr_ui("Type the address first.");
        return false;
    }
    if (code == "wiiu"){
        return check_wiiu(host, message);
    }
    if (code == "vita"){
        //  No token typed: the one in the file.
        QString token = QString::fromStdString(Vita::token_of(token_typed.toStdString()));
        if (token_typed.trimmed().isEmpty()){
            QFile file(vita_token_file());
            if (file.open(QIODevice::ReadOnly)){
                token = QString::fromStdString(Vita::token_of(file.read(4096).toStdString()));
            }
        }else if (token.isEmpty()){
            message = tr_ui("The token is 64 characters, the numbers 0 to 9 and the letters a to f.");
            return false;
        }
        return check_vita(host, token, message);
    }
    if (code == "3ds"){
        return check_3ds(host, message);
    }
    if (code == "sysbot"){
        return check_sysbot(host, message);
    }
    if (code == SWITCH_PI_CODE){
        return check_switch_pi(host, token_typed, message);
    }
    message = "Not a console over the network: " + code;
    return false;
}

bool keep_net_console(const QString& code, const QString& host_typed, const QString& token_typed, QString& error){
    if (code == VIRTUAL_PAD_CODE){
        keep_virtual_pad(true);
        global_logger_tagged().log("Setup: this installation uses a virtual controller on this computer, and no board.");
        return true;
    }
    if (code == SWITCH_PI_CODE){
        if (!keep_switch_pi(host_typed, token_typed, error)){
            return false;
        }
        global_logger_tagged().log("Setup: this installation uses the Raspberry Pi at " + host_typed.trimmed().toStdString() + " as the controller, and no board.");
        return true;
    }
    if (!is_net_console(code) && code != "sysbot"){
        error = "not a console over the network: " + code;
        return false;
    }
    GlobalSettings& settings = GlobalSettings::instance();
    const std::string host = host_typed.trimmed().toStdString();
    if (code == "wiiu"){
        settings.WIIU_HOST.set(host);
    }else if (code == "vita"){
        settings.VITA_HOST.set(host);
        if (!token_typed.trimmed().isEmpty()){
            const std::string token = Vita::token_of(token_typed.toStdString());
            if (token.empty()){
                error = "the token of the Vita is not 64 hexadecimal characters; it was not kept";
                return false;
            }
            QFile file(vita_token_file());
            if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write((token + "\n").c_str()) < 0){
                error = "the token could not be written to " + vita_token_file();
                return false;
            }
        }
    }else if (code == "3ds"){
        settings.N3DS_HOST.set(host);
    }else{
        settings.SYSBOT_HOST.set(host);
    }
    try{
        PERSISTENT_SETTINGS().write();
    }catch (...){
        error = "the address could not be written to the settings file";
        return false;
    }
    global_logger_tagged().log("Setup: the address of the console " + code.toStdString() + " is " + host + ".");
    return true;
}

namespace{

//  What the test of the connection says of a sys-botbase on this computer that
//  answers "reply". Empty: nothing looks after the connection, as with version
//  3 while it serves another program.
bool check_made_up_sysbot(const QByteArray& reply, QString& address, QString& message){
    QTcpServer server;
    if (!server.listen(QHostAddress::LocalHost, 0)){
        message = "no server for the test: " + server.errorString();
        return false;
    }
    address = "127.0.0.1:" + QString::number(server.serverPort());
    if (reply.isEmpty()){
        return check_net_console("sysbot", address, "", message);
    }
    bool answers = false;
    PoolThread asking([&]{
        answers = check_net_console("sysbot", address, "", message);
    });
    if (server.waitForNewConnection(WAIT_MS)){
        QTcpSocket* socket = server.nextPendingConnection();
        if (socket != nullptr && socket->waitForReadyRead(WAIT_MS)){
            socket->readAll();
            socket->write(reply);
            socket->waitForBytesWritten(WAIT_MS);
        }
    }
    asking.join();
    return answers;
}

}

int net_consoles_self_test(QStringList& report){
    int failures = 0;
    auto check = [&](bool ok, const QString& what){
        if (!ok){
            failures++;
            report << "FAILED: " + what;
        }
    };
    check(is_net_console("wiiu") && is_net_console("vita") && is_net_console("3ds"), "the three consoles over the network");
    check(!is_net_console("switch") && !is_net_console("mobile") && !is_net_console(""), "and no other");
    QString message;
    check(!check_net_console("wiiu", "  ", "", message) && !message.isEmpty(), "no address: no test, and a line that says so");
    check(!check_net_console("3ds", "my-3ds.local", "", message) && message.contains("192.168.1.70"), "the 3DS wants numbers");
    {
        //  (Only when nothing else on this computer has that port.)
        QTcpServer debugger;
        if (debugger.listen(QHostAddress::LocalHost, (quint16)ThreeDS::DEBUGGER_PORT)){
            check(
                check_net_console("3ds", "127.0.0.1", "", message) && message == tr_ui("Luma3DS answers: enough for Shiny RNG and Trainer ID RNG. The other programs need the picture too, and no program for it answers (step 3)."),
                "a 3DS without a program for the picture, with the debugger of Luma3DS on (" + message + ")"
            );
        }
    }
    {
        const ThreeDS::MadeUpChiruno console;
        if (console.listening()){
            //  (Asked first: the line below has its message.)
            bool answers = check_net_console("3ds", "127.0.0.1", "", message);
            check(answers && message.contains("ChirunoMod"), "an older 3DS with ChirunoMod (" + message + ")");
            //  A connection that is over too soon makes it hang.
            check(!console.hangs() && console.connections() == 1, "the test takes one connection (" + QString::number(console.connections()) + ")");
            answers = check_net_console("3ds", "127.0.0.1", "", message);
            check(answers && !console.hangs() && console.connections() == 2, "and it can be done again (" + message + ")");
        }
    }
    check(!check_net_console("vita", "192.168.1.80", "xyz", message) && message.contains("64"), "a token that is not one is refused before the Vita is asked");
    QString host;
    int port = 0;
    split_sysbot_address(" 192.168.1.90:6001 ", host, port);
    check(host == "192.168.1.90" && port == 6001, "an address of sys-botbase with its port");
    split_sysbot_address("192.168.1.91", host, port);
    check(host == "192.168.1.91" && port == SYSBOT_PORT, "and without: the port 6000");
    check(!check_net_console("sysbot", "", "", message) && !message.isEmpty(), "sys-botbase: no address, no test");
    QString address;
    const auto first_line = [&message]{
        return message.section('\n', 0, 0);
    };
    check(check_made_up_sysbot("3.33\r\n", address, message) && first_line() == tr_ui("sys-botbase %1 answers on the Switch.").arg("3.33"), "sys-botbase 3 is taken (" + message + ")");
    check(!check_made_up_sysbot("2.5\r\n", address, message) && first_line() == tr_ui("This is sys-botbase %1: Pokemon Automation needs version 3.").arg("2.5"), "version 2 is refused, and named (" + message + ")");
    check(!check_made_up_sysbot("HTTP/1.1 400 Bad Request\r\n", address, message) && first_line() == tr_ui("Something answers at %1, but it is not sys-botbase.").arg(address), "what is not sys-botbase is named so (" + message + ")");
    check(!check_made_up_sysbot("", address, message) && first_line() == tr_ui("%1 connects but gives no answer: another program is probably using sys-botbase.").arg(address) && message.count('\n') == 3, "one that is busy with another program is named so, with what to do (" + message + ")");
    QString error;
    check(!keep_net_console("switch", "1.2.3.4", "", error) && !error.isEmpty(), "only those three are kept");
    check(!check_net_console(SWITCH_PI_CODE, "", "", message) && !message.isEmpty(), "a Raspberry Pi: no address, no test");
    check(!check_net_console(SWITCH_PI_CODE, "raspberrypi", "", message) && message.count('\n') == 1, "and an address in numbers (" + message + ")");
    check(!keep_net_console(SWITCH_PI_CODE, "raspberrypi", "", error) && !error.isEmpty(), "which is kept only then");
    check(takes_virtual_pad("psremote") && takes_virtual_pad("xboxremote") && takes_virtual_pad("steam"), "a virtual controller for what this computer plays");
    check(!takes_virtual_pad("switch") && !takes_virtual_pad("ps3") && !takes_virtual_pad("psdirect") && !takes_virtual_pad(""), "and for no console with a board of its own");
    return failures;
}

}
}
