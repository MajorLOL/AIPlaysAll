/*  Remember Move
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Let a Pokemon of the party remember a move, on its summary.
 */

#ifndef PokemonAutomation_PokemonSV_RememberMove_H
#define PokemonAutomation_PokemonSV_RememberMove_H

#include <stdint.h>
#include <string>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"

namespace PokemonAutomation{
    struct ProgramInfo;
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonSV{


//  The page "Moves and Stats" of the summary: whether one of the four moves is
//  this one.
bool knows_move(
    Logger& logger, Language language,
    const ImageViewRGB32& screen, const std::string& move_slug
);

//  The list "Remember Moves": the line (0 to 4) where this move is. -1 if it is
//  not in sight.
int find_move_to_remember(
    Logger& logger, Language language,
    const ImageViewRGB32& screen, const std::string& move_slug
);


//  The list "Remember Moves" of a Pokemon that knows everything it can: "No moves available."
//  It has no cursor. Only for the screen after "Remember moves" in the menu.
bool is_empty_move_list(const ImageViewRGB32& screen);


enum class RememberMoveResult{
    ALREADY_KNOWN,
    REMEMBERED,
    NOT_IN_LIST,        //  Or the list is empty.
};

//  From the main menu and back to it. If the Pokemon has four moves, the first
//  one makes room. It can be remembered again in the same way.
RememberMoveResult remember_move(
    const ProgramInfo& info,
    VideoStream& stream, ProControllerContext& context,
    Language language,
    uint8_t party_slot, const std::string& move_slug
);


void add_tests_RememberMove(UnitTestDatabase& database);


}
}
}
#endif
