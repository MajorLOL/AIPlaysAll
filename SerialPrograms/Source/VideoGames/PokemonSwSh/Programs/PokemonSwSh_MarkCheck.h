/*  Mark Check
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Look in the summary of a Pokemon whether it has a mark, and which one.
 */

#ifndef PokemonAutomation_PokemonSwSh_MarkCheck_H
#define PokemonAutomation_PokemonSwSh_MarkCheck_H

#include "CommonFramework/Language.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_MarkReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


//  Load what is needed to read the text of the game. Throws if it can't be had. Call this
//  at the start, so that a program doesn't find out after it caught the right Pokemon.
void prepare_mark_check(Language language);

//  The cursor of the box system must be on the Pokemon. Opens its summary, reads the pages up to
//  the last one, which has the ribbons and marks, and leaves the game there. If these pages can't
//  be read, the result is Mark::UNKNOWN: that is not the same as no mark.
//  Throws OperationFailedException if the summary doesn't open: then the Pokemon is still
//  there and the player can look.
MarkResult check_mark_from_box(
    VideoStream& stream, ProControllerContext& context,
    Language language
);



}
}
}
#endif
