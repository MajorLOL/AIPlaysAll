/*  AIPlaysAll Virtual Pad: Setup
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The virtual controller (AIPlaysAll_VirtualPad.h) as an answer of the setup,
 *  in place of a board: for which consoles it is, its test, and that this
 *  installation uses it. A program whose controller was never chosen takes it
 *  then, as it takes the board otherwise.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_VirtualPadSetup_H
#define PokemonAutomation_AIPlaysAll_VirtualPadSetup_H

#include <memory>
#include <QString>

namespace PokemonAutomation{

class ControllerDescriptor;

namespace AIPlaysAll{


//  The code of this answer, where the setup has the code of a board or of a
//  console.
constexpr const char* VIRTUAL_PAD_CODE = "virtualpad";

//  A controller on this computer plays this console (a code of the setup):
//  its Remote Play client takes it, or the game runs here.
bool takes_virtual_pad(const QString& console);

//  Makes the controller for this console and takes it away again. "message":
//  what was found and what to do about it, in one line (the setup shows its
//  steps beside it, and more lines would take their place).
bool check_virtual_pad(const QString& console, QString& message);

//  True: this installation uses it. False: it uses a board.
void keep_virtual_pad(bool use);

//  The controller for a program whose controller was never chosen. Null: this
//  installation uses a board, or plays another console now.
std::shared_ptr<ControllerDescriptor> setup_virtual_pad();



}
}
#endif
