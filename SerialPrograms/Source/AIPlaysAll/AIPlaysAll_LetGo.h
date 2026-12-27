/*  AIPlaysAll Let Go
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  After Stop the board lets go of the console.
 *
 *  The board gets its power from the computer, so it stays a controller of the
 *  console when a program is stopped, and also when AIPlaysAll is closed. A game
 *  for one player takes no second controller: after Stop nobody could play on
 *  with their own Joy-Cons without unplugging the board (MajorLOL, 27 December
 *  2026, Scarlet and Violet).
 *
 *    - Stop (on the page, in the program's own panel, or from far away), and the
 *      end of "Play with the keyboard" when no program ran: just before the
 *      connection is closed the board gets the type "None". For the console that
 *      is a controller that is unplugged. Not after an error or a program that
 *      ended by itself, which may start again by itself.
 *    - The type that it had is kept with its port, also while AIPlaysAll is
 *      closed, because the board stays "None" until it loses its power.
 *    - Whatever opens the board next (Start, the keyboard, co-op) gives it that
 *      type again, before anything looks at its controller.
 *    - A program that starts with such a board waits until the console uses it.
 *      A game shows a page of the console then, that asks for a controller:
 *      L + R (and A) are pressed there first. Nobody made a picture of that page
 *      yet, so it is also taken for that page when the picture stands still right
 *      after the board came back. Small pictures of it go into the folder Debug.
 *
 *  Not for a wireless controller (it is not known whether it finds its console
 *  again without being paired), a keyboard (USB), or a connection that is not a
 *  board (sys-botbase lets go by itself when it is closed).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_LetGo_H
#define PokemonAutomation_AIPlaysAll_LetGo_H

#include <string>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Time.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Controllers/ControllerTypes.h"

namespace PokemonAutomation{

class CancellableScope;
class ControllerSession;
class ImageViewRGB32;
class Logger;
class VideoFeed;
namespace PABotBase2{
    class Connection;
}

namespace AIPlaysAll{


//  The board of this session lets go of its console. The session is closed
//  after this. False: it has no board, or one that cannot do it.
bool let_go_of_console(Logger& logger, ControllerSession& session);

//  A board let go since the last call: for the message on the page.
bool take_let_go_message();


//  The board on this port was just opened: when it let go of its console, it
//  gets its type again. Before the connection is ready.
void take_back_console(Logger& logger, PABotBase2::Connection& connection, const std::string& port);

//  When a program starts, before it uses the controller. Does nothing unless the
//  board was let go of before it was opened. Throws only when "scope" is cancelled.
void reach_console_again(
    Logger& logger, CancellableScope& scope,
    ControllerSession& session, VideoFeed& video
);


//  What is kept: the type that the board on a port had when it let go.
//  None: it did not.
void keep_let_go(const std::string& port, ControllerType type);
ControllerType kept_let_go(const std::string& port);



//  A whole page of the console itself (not its home menu, and not a game): all
//  along its edges it has the one grey of the light or the dark theme.
bool is_console_page(const ImageViewRGB32& screen);

//  The page that asks for a controller, as the rules below see it.
class ControllerPage{
public:
    struct Look{
        bool console_page = false;  //  is_console_page()
        bool still = false;         //  nothing moves
        bool changed = false;       //  the picture is not what it was at the last look
    };

public:
    virtual ~ControllerPage() = default;

    //  These three throw when the program is stopped.
    virtual Look look() = 0;
    virtual void press_l_r() = 0;
    virtual void press_a() = 0;

    virtual void log(const std::string& text, Color color) = 0;
};

//  The rules, apart from the console. L + R does nothing on the other pages of
//  the console; A could, so that is only pressed when L + R did something.
//  "just_back": the board came back a moment ago. Then a picture that stands
//  still is the page too, whatever it looks like. True when no such page is in
//  front (any more).
bool pass_controller_page(ControllerPage& page, bool just_back);


void add_tests_LetGo(UnitTestDatabase& database);


}
}
#endif
