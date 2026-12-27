/*  AIPlaysAll Switch Pi: the setup
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The setup offers a Raspberry Pi (AIPlaysAll_SwitchPiController.h) on the
 *  page of the boards, for a first Switch: this checks it, and keeps which Pi
 *  this installation plays with. A program whose controller was never chosen
 *  takes it then, as it takes the board otherwise.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SwitchPiSetup_H
#define PokemonAutomation_AIPlaysAll_SwitchPiSetup_H

#include <memory>
#include <QString>

namespace PokemonAutomation{

class ControllerDescriptor;

namespace AIPlaysAll{


//  The code of this answer, where the setup has the code of a board or of a
//  console.
constexpr const char* SWITCH_PI_CODE = "switchpi";

//  The address of the Pi of this installation. Empty: none.
QString kept_switch_pi();
//  The token that is kept for an address: is there one?
bool switch_pi_token_kept(const QString& address);

//  Asks the Pi how it goes. An empty token: the one that is kept. "message":
//  what was found, and after a line break what to do about it. True: the Pi
//  takes our buttons (the Switch does not have to be there yet).
bool check_switch_pi(const QString& address, const QString& token, QString& message);

//  This installation plays with this Pi. An empty token keeps the one there.
bool keep_switch_pi(const QString& address, const QString& token, QString& error);
//  This installation uses a board after all. (The address stays in the field.)
void leave_switch_pi();

//  The controller for a program whose controller was never chosen. Null: this
//  installation uses something else, or plays another console now.
std::shared_ptr<ControllerDescriptor> setup_switch_pi();



}
}
#endif
