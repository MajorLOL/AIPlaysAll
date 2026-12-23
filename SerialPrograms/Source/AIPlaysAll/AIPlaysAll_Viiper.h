/*  AIPlaysAll VIIPER: a controller without hardware
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  VIIPER (https://github.com/Alia5/VIIPER) is a separate program that the
 *  user installs. It makes a USB controller without hardware: Windows and
 *  Linux see a real Xbox 360 controller or DualShock 4, and another program
 *  says over a connection on this computer what is held down on it. A game on
 *  this computer, and a console through its Remote Play client, can then be
 *  played without a board.
 *
 *  This is our side of that connection, written after VIIPER's documentation
 *  (docs/api/overview.md, docs/devices). Nothing of VIIPER is in here: it is
 *  GPL-3.0, and we only talk to it.
 *
 *  A question is a connection of its own: its text and a zero byte. The answer
 *  is one line of JSON, and VIIPER closes the connection. The controller is
 *  a connection that stays open: every packet on it is all that is held down.
 *  VIIPER takes the controller away five seconds after that connection ends.
 *
 *  No Qt in here.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Viiper_H
#define PokemonAutomation_AIPlaysAll_Viiper_H

#include <stdint.h>
#include <chrono>
#include <memory>
#include <string>
#include <vector>
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerWithScheduler.h"

namespace PokemonAutomation{

class Cancellable;
class ThreadPool;

namespace AIPlaysAll{
namespace Viiper{


//  Where VIIPER listens, unless its user chose something else.
constexpr uint16_t DEFAULT_PORT = 3242;


enum class Pad{
    XBOX_360,
    DUALSHOCK_4,
};
struct PadInfo{
    Pad pad;
    const char* slug;       //  In VIIPER and in our saved settings.
    const char* name;       //  For the user.
};
const std::vector<PadInfo>& all_pads();
const PadInfo& pad_info(Pad pad);
//  The pad with this slug. Without one: the Xbox 360 controller, which works
//  in the most places.
Pad pad_with_slug(const std::string& slug);


//  The packet for what a program holds down. The program thinks in the buttons
//  of a Switch; they go by their place: B, the lowest one, is A on the Xbox
//  360 controller and CROSS on the DualShock 4. ZL and ZR are the triggers,
//  pressed all the way. CAPTURE is the press of the DualShock 4's touchpad;
//  the Xbox 360 controller has nothing for it.
std::vector<uint8_t> make_packet(Pad pad, const NintendoSwitch::SwitchControllerState& state);


enum class Problem{
    NONE,
    NOT_RUNNING,    //  Nothing listens there.
    NOT_VIIPER,     //  Something listens, but it is another program.
    NO_DRIVER,      //  VIIPER made the controller, but this computer did not take it.
    REFUSED,        //  VIIPER said no, or something we do not understand.
    LOST,           //  The connection ended.
};
struct Outcome{
    Problem problem = Problem::NONE;
    //  The answer; with a problem, what VIIPER or the system said about it.
    std::string text;

    bool ok() const{
        return problem == Problem::NONE;
    }
};


//  Asks one question ("bus/list") on this computer. It waits for at most
//  "timeout" for the connection, and as long again for the answer; an answer
//  that is an error is the problem REFUSED. Throws OperationCancelledException
//  if "cancellable" (may be null) is cancelled.
Outcome ask(
    ThreadPool& thread_pool, Cancellable* cancellable,
    uint16_t port, const std::string& question, std::chrono::milliseconds timeout
);

//  Is VIIPER there? The text is its version.
Outcome find_viiper(ThreadPool& thread_pool, Cancellable* cancellable, uint16_t port);


//  One connection to VIIPER.
class Line;

//  One controller in VIIPER. It is there from open() until this object goes
//  away.
class VirtualPad{
public:
    VirtualPad(ThreadPool& thread_pool, Pad pad, uint16_t port);
    ~VirtualPad();

    //  Finds VIIPER, adds the controller and opens its connection. Call it
    //  once; for another try, make another object. Throws like ask().
    Outcome open(Cancellable* cancellable);

    //  VIIPER's version, once open() found it.
    const std::string& version() const{
        return m_version;
    }

    //  Safe from any thread.
    bool is_open() const;
    //  Sends a packet of make_packet(). False if the connection is gone.
    bool send(const std::vector<uint8_t>& packet);
    //  Why the connection is gone.
    std::string why_lost() const;


private:
    ThreadPool& m_thread_pool;
    const Pad m_pad;
    const uint16_t m_port;

    std::string m_version;
    //  The controller in VIIPER ("bus/1" and "2"), while it is there.
    std::string m_bus;
    std::string m_device;
    std::unique_ptr<Line> m_line;
};



}
}
}
#endif
