/*  AIPlaysAll: a gamepad of this PC for player 2, 3 or 4
 *
 *  A friend on the couch plays along with a gamepad of this computer (USB or
 *  Bluetooth, through SDL), on the board of their seat: player 2 on the
 *  board of the program that is open, players 3 and 4 on a board of their
 *  own. Each seat takes either a gamepad here or a player over the internet.
 *  Every gamepad is read every 8 ms on a thread of its own; a change goes to
 *  the board at once, a held state again every 500 ms. Gamepads are known
 *  by their name (and which one of that name), so a seat finds its gamepad
 *  again after a restart. The buttons of a gamepad become Switch presses with
 *  Pokemon Automation's table in the settings (Gamepad to Controller
 *  Mappings, Pro Controller; #2097), read when a gamepad is opened, so a
 *  change counts the next time a gamepad is plugged in or chosen. Experimental:
 *  not tried on a console yet.
 *
 */

#ifndef AIPlaysAll_RemotePlayLocalPads_H
#define AIPlaysAll_RemotePlayLocalPads_H

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "ControllerInput/Gamepad/GamepadInput_State.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_VirtualControllerState.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProControllerState.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
    class ProControllerFromGamepadTable;
}
}

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace RemotePlay{

//  Whether this build reads gamepads (SDL).
bool local_pads_in_build();

//  The rows of the gamepad table, as a flat list: read once, then used for
//  every poll without a lock.
struct PadMapping{
    std::vector<std::pair<GamepadButton, NintendoSwitch::ProControllerDeltas>> rows;
};
PadMapping pad_mapping(const NintendoSwitch::ProControllerFromGamepadTable& table);
//  The table of the settings.
PadMapping pad_mapping();
//  A gamepad as Switch presses: the mapped buttons, and the sticks as they
//  are unless a held button moves that stick (as Pokemon Automation's Pro
//  Controller does with a gamepad).
NintendoSwitch::ProControllerState pad_state(const GamepadInputState& pad, const PadMapping& mapping);

struct LocalPad{
    std::string key;    //  "<name>#<n>": the n-th gamepad of that name
    std::string name;   //  as it is shown, "<name> (2)" for the second of a name
};
//  The gamepads that are plugged in now (seen within the last second).
std::vector<LocalPad> local_pads();

//  A USB id of a controller of the Switch 2: Joy-Con 2, Pro Controller 2, and
//  the GameCube controller of Nintendo Switch Online.
bool is_switch2_pad(uint16_t vendor, uint16_t product);
//  Whether one of those is plugged in that cannot be read. SDL's driver for them
//  is only in a build of SDL with libusb, and the SDL3.dll here is not one: such a
//  controller is then a joystick to SDL but no gamepad, so it is not in
//  local_pads(). From SDL's source (3.4.20); not tried with a real one.
bool switch2_pad_unread();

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
