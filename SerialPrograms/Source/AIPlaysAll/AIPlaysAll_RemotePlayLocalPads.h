/*  AIPlaysAll: a gamepad of this PC for player 2, 3 or 4
 *
 *  A friend on the couch plays along with a gamepad of this computer (USB or
 *  Bluetooth, through SDL), on the board of their seat: player 2 on the
 *  board of the program that is open, players 3 and 4 on a board of their
 *  own. Each seat takes either a gamepad here or a player over the internet.
 *  Every gamepad is read every 8 ms on a thread of its own; a change goes to
 *  the board at once, a held state again every 500 ms. Gamepads are known
 *  by their name (and which one of that name), so a seat finds its gamepad
 *  again after a restart. Experimental: not tried on a console yet.
 *
 */

#ifndef AIPlaysAll_RemotePlayLocalPads_H
#define AIPlaysAll_RemotePlayLocalPads_H

#include <functional>
#include <string>
#include <vector>
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProControllerState.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace RemotePlay{

//  Whether this build reads gamepads (SDL).
bool local_pads_in_build();

struct LocalPad{
    std::string key;    //  "<name>#<n>": the n-th gamepad of that name
    std::string name;   //  as it is shown, "<name> (2)" for the second of a name
};
//  The gamepads that are plugged in now (seen within the last second).
std::vector<LocalPad> local_pads();

//  The key of the n-th (from 1) gamepad of a name, and its name to show.
std::string local_pad_key(const std::string& name, int nth);
std::string local_pad_shown(const std::string& name, int nth);

//  Where the presses go: called on the thread of the gamepads.
using LocalSend = std::function<void(int seat, const NintendoSwitch::ProControllerState& state)>;
void set_local_send(LocalSend send);

//  The gamepad that plays a seat ("" none). The thread runs while a seat has one.
void set_local_pad(int seat, const std::string& key);
std::string local_pad(int seat);
//  Whether the gamepad of a seat is plugged in and open.
bool local_pad_connected(int seat);
//  Stops the thread (on closing; before SDL ends).
void stop_local_pads();

}
}
}
#endif
