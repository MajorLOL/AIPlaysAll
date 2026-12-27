/*  AIPlaysAll: the consoles over the network in the setup
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The Nintendo Wii U (a Raspberry Pi as its GamePad), the PlayStation Vita
 *  (vita-agent-bridge) and the Nintendo 3DS (Luma3DS and NTR-HR) need no
 *  board: what they need is an address, and for the Vita a token. The setup
 *  asks for those on a page of its own ("net"), with the steps on the console
 *  and a test of the connection. This file is the part of that page that
 *  talks to the console and keeps what was typed; the page itself is in
 *  AIPlaysAll_Setup.cpp.
 *
 *  The test only asks whether the console answers (the bridge's hello, the
 *  Vita's status, NTR-HR's port): it presses nothing. Pairing the GamePad and
 *  the first picture stay with the programs "Connect the GamePad", "Connect
 *  the Vita" and "Connect the 3DS".
 */

#ifndef PokemonAutomation_AIPlaysAll_NetConsoles_H
#define PokemonAutomation_AIPlaysAll_NetConsoles_H

#include <QString>
#include <QStringList>

namespace PokemonAutomation{
namespace AIPlaysAll{

struct SetupRequest;

//  "wiiu", "vita" or "3ds": a console of the setup with no board, connected
//  over the network.
bool is_net_console(const QString& code);

//  A Nintendo Switch with custom firmware and sys-botbase 3 ("sysbot"): not a
//  console of its own but another way to work the Switch, picked on the page of
//  the boards. Its page is the same as that of the consoles above; its address
//  is the setting SYSBOT_HOST, one text "IP:port".
constexpr int SYSBOT_PORT = 6000;
//  "192.168.1.90:6000" -> "192.168.1.90" and 6000; no port: SYSBOT_PORT.
void split_sysbot_address(const QString& text, QString& host, int& port);
//  The address that is kept (SYSBOT_HOST). False: none.
bool sysbot_address(QString& host, int& port);

//  A Raspberry Pi as the controller of a Switch (SWITCH_PI_CODE of
//  AIPlaysAll_SwitchPiSetup.h) has that page as well. Its address and its token
//  are kept there, and not among the settings of the program.

//  The virtual controller (VIRTUAL_PAD_CODE of AIPlaysAll_VirtualPadSetup.h) has
//  the same page too, for the consoles that this computer plays. It has no
//  address: "host" is the console then.

//  Fills in what the page asks for, as it is kept, and the test and the keeping
//  of it (SetupRequest::net_*).
void fill_net_consoles(SetupRequest& request);

//  Asks the console at "host" whether it answers, in a few seconds at most.
//  "message": one line of what was found; when it does not work, more lines
//  follow after a line break, one thing to try each. True: it answers.
//  Called on a thread of its own.
bool check_net_console(const QString& code, const QString& host, const QString& token, QString& message);

//  Keeps the address in the settings ("Wii U, address of the Raspberry Pi",
//  "PlayStation Vita, address", "Nintendo 3DS, address", "Modded Switch,
//  address of sys-botbase"), and a token that was
//  typed for the Vita in the file that vita-agent-bridge's README names
//  (.vita-agent-token in the home folder). An empty token keeps the one there.
bool keep_net_console(const QString& code, const QString& host, const QString& token, QString& error);

//  The checks of the parts above that need no console (for --setup-test):
//  the number of failures; each one adds a line to "report".
int net_consoles_self_test(QStringList& report);

}
}
#endif
