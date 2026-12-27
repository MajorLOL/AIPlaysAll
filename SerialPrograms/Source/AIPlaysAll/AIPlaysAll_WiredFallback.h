/*  AIPlaysAll Wired Fallback
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A Switch that does not allow a Pro Controller on a cable.
 *
 *  A board on the USB of a Switch is a "NS1: Wired Pro Controller" unless
 *  another type is chosen. The Switch only takes that one when "Pro Controller
 *  Wired Communication" is on in its settings. If not, it says so once, just
 *  after it greeted the board. After that the board says that every button was
 *  done, and has no player number: each program stopped with "Failed to
 *  connect controller" (26 December 2026, 19 starts in a row).
 *
 *  "NS1: Wired Controller", a controller of another brand, needs no setting,
 *  is as fast, and has every button (no motion controls and no rumble, which
 *  the programs do not use). So before a program uses the controller:
 *
 *    - the console took the board: nothing happens, and nothing waits;
 *    - the console refused it: the board becomes NS1: Wired Controller, and
 *      the log says so;
 *    - the board has no player number and it is not known why (the console
 *      said it before this page was open): the board is unplugged and plugged
 *      in again, with the type "None" in between, to hear it again. That also
 *      finds a setting that was turned on since.
 *
 *  The type stays on the board until it loses its power, and is not saved: it
 *  starts as a Pro Controller again, and is looked at again.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_WiredFallback_H
#define PokemonAutomation_AIPlaysAll_WiredFallback_H

#include <string>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Time.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Controllers/ControllerTypes.h"

namespace PokemonAutomation{

class CancellableScope;
class ControllerSession;
class Logger;

namespace AIPlaysAll{


struct WiredFallbackTimes{
    WallDuration poll = std::chrono::milliseconds(100);
    //  A console greets a board about 2.6 seconds after it is plugged in.
    WallDuration greeting = std::chrono::seconds(5);
    //  And refuses it 0.06 seconds, or gives it a number 0.4 seconds, later.
    WallDuration answer = std::chrono::seconds(2);
    //  How long the board is unplugged.
    WallDuration unplugged = std::chrono::seconds(1);
    //  How long the console may take to see the NS1: Wired Controller.
    WallDuration connect = std::chrono::seconds(5);
};

//  The board and its console, as the rules below see them.
class WiredFallbackBoard{
public:
    enum class Console{
        SILENT,     //  it did not greet the board (yet), or it is off
        NO_PLAYER,  //  it greeted the board, and gave it no player number
        TAKEN,      //  the board is a player
        REFUSED,    //  it said that it does not allow the board
    };

    virtual ~WiredFallbackBoard() = default;

    //  As a wired Pro Controller.
    virtual Console console() = 0;
    //  As a NS1: Wired Controller: the console uses it.
    virtual bool wired_controller_works() = 0;

    //  Does not wait, and does not throw when the program is stopped.
    virtual void set_type(ControllerType type) = 0;
    //  Until the board has that type. These two throw when the program is stopped.
    virtual void wait_for_type() = 0;
    virtual void wait_for(WallDuration duration) = 0;

    virtual void log(const std::string& text, Color color) = 0;
};

//  The rules, apart from the board and the clock. Returns true if the board is
//  a NS1: Wired Controller now. Otherwise it is a wired Pro Controller, as it was.
bool run_wired_fallback(WiredFallbackBoard& board, const WiredFallbackTimes& times = WiredFallbackTimes());


//  When a program starts, before it uses the controller. Throws only when
//  "scope" is cancelled.
void use_wired_controller_if_refused(Logger& logger, CancellableScope& scope, ControllerSession& session);


void add_tests_WiredFallback(UnitTestDatabase& database);


}
}
#endif
