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
    class ProgramEnvironment;
namespace AIPlaysAll{


//  The ports with a board on them: "COM4, COM7", or "none".
std::string boards_on_this_computer();

//  Writes the file "resource" of the program to the board with esptool. "chip"
//  is "esp32" or "esp32s3"; nothing is written to another one. Throws a
//  UserSetupError that says what to do when it does not work.
void put_firmware_on_board(
    ProgramEnvironment& env, CancellableScope& scope,
    const std::string& chip, const std::string& port, const QString& resource
);


}
}
#endif
