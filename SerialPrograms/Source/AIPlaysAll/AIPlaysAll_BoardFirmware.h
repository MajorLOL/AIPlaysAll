/*  AIPlaysAll Board Firmware
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Puts a firmware of AIPlaysAll's own on a board, from a program: that of
 *  "Wake the Switch 2" (SwitchWake/) and that of "Wireless Switch 2 Board"
 *  (Switch2Wireless/). The setup has its own pages for the boards of Pokemon
 *  Automation.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_BoardFirmware_H
#define PokemonAutomation_AIPlaysAll_BoardFirmware_H

#include <string>
#include <QString>

namespace PokemonAutomation{
    class CancellableScope;
    class Logger;
    class ProgramEnvironment;
namespace AIPlaysAll{


//  The ports with a board on them: "COM4, COM7", or "none".
std::string boards_on_this_computer();

//  The port that somebody typed ("com7", "ttyUSB0", "/dev/ttyUSB0"), by its
//  short name: "COM7", "ttyUSB0". That is the name that a controller has.
//  Throws a UserSetupError when this computer does not have it.
std::string find_typed_port(Logger& logger, const std::string& typed);

//  Writes the file "resource" of the program to the board with esptool. "port"
//  is a short name, from find_typed_port(). "chip" is "esp32" or "esp32s3";
//  nothing is written to another one. Throws a UserSetupError that says what
//  to do when it does not work.
void put_firmware_on_board(
    ProgramEnvironment& env, CancellableScope& scope,
    const std::string& chip, const std::string& port, const QString& resource
);


}
}
#endif
