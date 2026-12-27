/*  Friend Request Decline
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Declines the friend requests that a user of the Switch received, one by one.
 *
 *  The page of a request has a button to become friends and one to decline, and
 *  the cursor starts on the first. Which way the other one is, and what the
 *  console asks after it, differs per console and version, and nobody has
 *  checked that for this program. So it does not count buttons:
 *    - It reads the texts of the screen before each press.
 *    - On the page of a request it only presses A when the frame of the cursor
 *      is around the button to decline.
 *    - After that it only presses A on a button that wasn't on the page of the
 *      request (a dialog), at most twice, and never on a page of the menus.
 *  If a screen isn't what it expects, it stops. The log has no names of users.
 *
 */

#ifndef PokemonAutomation_NintendoSwitch_FriendRequestDecline_H
#define PokemonAutomation_NintendoSwitch_FriendRequestDecline_H

#include <stdint.h>
#include <string>
#include <vector>
#include "CommonFramework/Language.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"

namespace PokemonAutomation{
    class Logger;
    class UnitTestDatabase;
    class VideoStream;
namespace NintendoSwitch{
namespace FriendRequests{


//  One text on the screen.
struct ScreenText{
    std::string text;
    double x = 0;               //  The middle, 0 to 1.
    double y = 0;
    bool selected = false;      //  The frame of the cursor is around it.
};

//  The console: what is on the screen, and its buttons.
class Console{
public:
    virtual ~Console() = default;
    virtual std::vector<ScreenText> read() = 0;
    virtual void press(Button button) = 0;
    virtual void move(DpadPosition direction) = 0;
    //  A moment between two looks at the same screen.
    virtual void wait() = 0;
};

struct Result{
    uint16_t declined = 0;
    //  False: it stopped at something that it doesn't know.
    bool ok = false;
    std::string message;
};

//  Starts at the list of received requests, with the cursor on the first one.
//  Stops after "count" requests or when there are no more.
Result decline_requests(
    Logger& logger, Console& console,
    const std::string& accept_text, const std::string& decline_text,
    uint16_t count
);

//  The same on a real console.
Result decline_requests(
    VideoStream& stream, ProControllerContext& context, Language language,
    const std::string& accept_text, const std::string& decline_text,
    uint16_t count
);


void add_tests(UnitTestDatabase& database);


}
}
}
#endif
