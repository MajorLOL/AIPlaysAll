/*  PokemonLZA - Claim a Mystery Gift
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The way from the main menu to a gift and back, after dayfine's GamePilot
 *  (MIT): one from the list of the Internet, or the one of a code. It gets the
 *  console as functions, so that the tests play it against pictures.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_GiftClaim_H
#define PokemonAutomation_PokemonLZA_GiftClaim_H

#include <functional>
#include <optional>
#include <string>
#include "Common/Cpp/Time.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


struct GiftConsole{
    std::function<void(Button button, Milliseconds hold, Milliseconds release)> press;
    std::function<void(Milliseconds duration)> wait;
    //  What shows once the presses are done.
    std::function<VideoSnapshot()> frame;
    //  The row of the gift list with the wanted gift. Not asked for a code.
    std::function<std::optional<size_t>(const ImageViewRGB32& frame)> find_gift;
    std::function<void(const std::string& line)> log;
};

enum class GiftOutcome{
    RECEIVED,
    //  The game's card with a message instead of the gift. Its text is not
    //  read: "received before", or that the code was used before, is the only
    //  one that was seen after a claim.
    RECEIVED_BEFORE,
    //  The game closed the keyboard and gives nothing for the code.
    CODE_REFUSED,
    //  Not found by its name. A gift that was received before is still listed.
    NOT_LISTED,
    //  The main menu has no Link Play yet.
    NOT_UNLOCKED,
    FAILED,
};

struct GiftClaim{
    GiftOutcome outcome = GiftOutcome::FAILED;
    //  Of FAILED: what went wrong.
    std::string problem = {};
    //  What showed at the end of it.
    VideoSnapshot frame = {};
    //  Whether it ends in the main menu, where it began.
    bool in_main_menu = false;
};

//  From the main menu.
GiftClaim claim_internet_gift(const GiftConsole& console);

//  The same for a code, as normalize_gift_code() gives it and without a
//  gift_code_problem().
GiftClaim claim_gift_with_code(const GiftConsole& console, const std::string& code);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
