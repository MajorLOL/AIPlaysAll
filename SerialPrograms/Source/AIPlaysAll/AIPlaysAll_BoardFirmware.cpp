/*  AIPlaysAll Board Firmware
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <errno.h>
#include <chrono>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryDir>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/SerialConnection/SerialConnection.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "AIPlaysAll_CardClaim.h"
#include "AIPlaysAll_Firmware.h"
#include "AIPlaysAll_BoardFirmware.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


std::string boards_on_this_computer(){
    std::string ports;
    for (const PortInfo& info : find_ports()){
        if (is_board_port(info)){
            ports += (ports.empty() ? "" : ", ") + board_port_name(info.name).toStdString();
        }
    }
    return ports.empty() ? "none" : ports;
}


namespace{

//  The port as the system calls it: "COM7", "/dev/ttyUSB0". Empty: not there.
QString system_name_of_port(const std::string& port){
    const QString name = board_port_name(QString::fromStdString(port));
    for (const PortInfo& info : find_ports()){
        if (!name.isEmpty() && board_port_name(info.name).compare(name, Qt::CaseInsensitive) == 0){
            return info.name;
        }
    }
    return QString();
}

UserSetupError no_such_port(Logger& logger, const std::string& port){
    return UserSetupError(
        logger, port + " is not a port of this computer. Boards on this computer: " + boards_on_this_computer() + "."
    );
}

}


std::string find_typed_port(Logger& logger, const std::string& typed){
    const QString name = system_name_of_port(typed);
    if (name.isEmpty()){
        throw no_such_port(logger, typed);
    }
    return board_port_name(name).toStdString();
}


void put_firmware_on_board(
    ProgramEnvironment& env, CancellableScope& scope,
    const std::string& chip, const std::string& port, const QString& resource
){
    const QString system_name = system_name_of_port(port);
    if (system_name.isEmpty()){
        throw no_such_port(env.logger(), port);
    }

    //  Co-op of this same window can have the board. That of player 2 is let go
    //  as soon as a program starts, those of players 3 and 4 are not.
    auto used_for_coop = [&]{
        return CardClaim::held_board_ports().contains(QString::fromStdString(port), Qt::CaseInsensitive);
    };
    for (int c = 0; c < 30 && used_for_coop(); c++){
        scope.wait_for(std::chrono::milliseconds(100));
    }
    if (used_for_coop()){
        throw UserSetupError(
            env.logger(),
            "This window uses the board at " + port + " itself, for co-op. Choose no board for that player in Co-op, and try again."
        );
    }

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
    const QString file = folder.filePath("firmware.bin");
    if (!folder.isValid() || !QFile::copy(resource, file)){
        throw UserSetupError(env.logger(), "The firmware could not be written to the folder for temporary files.");
    }

    env.log("Putting the firmware on the board at " + port + "...", COLOR_BLUE);
    //  esptool before version 5 wants an underscore in the command.
    QString output;
    for (bool underscore : {false, true}){
        QProcess process;
        process.setProcessChannelMode(QProcess::MergedChannels);
        process.start(tool.program, flash_arguments(
            tool, QString::fromStdString(chip), system_name, file, 460800, underscore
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
            return;
        }
        if (!output.contains("invalid choice") && !output.contains("No such command")){
            break;
        }
    }
    env.log("esptool: " + output.right(2000).toStdString(), COLOR_RED);
    const QString other = parse_wrong_chip(output);
    if (!other.isEmpty()){
        throw UserSetupError(env.logger(), "This board is an " + other.toStdString() + ", and this firmware is for an " + (chip == "esp32" ? "ESP32" : "ESP32-S3") + ".");
    }
    if (output.contains("Permission denied")){
        //  Linux. (Windows says "Access is denied" when another program has it.)
        throw UserSetupError(
            env.logger(),
            serial_open_error_posix(system_name.toStdString(), EACCES, QFileInfo(system_name).group().toStdString())
        );
    }
    if (output.contains("could not open", Qt::CaseInsensitive)){
        throw UserSetupError(
            env.logger(),
            "The port " + port + " cannot be opened: the board was unplugged, or another program uses it. Close that program, "
            "and try again."
        );
    }
    throw UserSetupError(
        env.logger(),
        "The firmware did not get on the board at " + port + ". Hold BOOT on the board while it connects, and try again. "
        "The log has what the flash tool said."
    );
}


}
}
