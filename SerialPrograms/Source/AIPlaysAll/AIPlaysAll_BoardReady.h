/*  AIPlaysAll Board Ready
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Whether the board that is plugged in works already, for the setup of the
 *  first installation: when a Switch (or a Switch 2) is picked there, the
 *  board is asked first, and when it answers as a controller of that console
 *  the steps of the board are left out ("Everything is already set up", see
 *  SetupRequest::board_ready_check). A second installation is set up by its
 *  user, as always.
 *
 *  The board is asked the way a program asks it (Pokemon Automation's
 *  SerialPABotBase2_Connection: the reliable channel, then the device and the
 *  controllers it can be), and let go again at once, so that the program
 *  that comes next can open the port. Nothing is pressed on the console. It
 *  cannot tell whether the cable goes to the console: only that the board
 *  works and can be that console's controller.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_BoardReady_H
#define PokemonAutomation_AIPlaysAll_BoardReady_H

#include <vector>
#include <QString>
#include "Controllers/ControllerTypes.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  One of these controllers can be a controller of this console ("switch":
//  one of the first Switch; "switch2": one of either Switch, as the Switch 2
//  takes the controllers of the first one too). Any other console: false.
bool board_fits_console(const QString& console, const std::vector<ControllerType>& controllers);

//  Asks the boards that are plugged in (at most three, the ones with a known
//  USB chip first, as the page of the boards shows them) whether one works as
//  a controller of this console. True: "port" is where it is ("COM4") and
//  "device" what it says it is ("PABotBase2-ESP32-S3 (2026101400)"). False:
//  "device" says why not. Takes some seconds for each board; call it on a
//  thread of its own. What it does is in the log. A board that restarted
//  from too little power while it was asked is counted by brownouts_seen()
//  (AIPlaysAll_Brownout.h).
bool check_board_ready(const QString& console, QString& port, QString& device);


}
}
#endif
