/*  Underground Navigation
 *
 *  From: AIPlaysAll
 *
 *  Moving around in the tunnel of the Grassland Cave in the middle of the Grand Underground.
 *
 *  Ported from dayfine/GamePilot (MIT): Outdoor_transit of bdsp/programs/underground, and
 *  Overworld_actions, Overworld_timing and Fly of bdsp/actions.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_UndergroundNavigation_H
#define PokemonAutomation_PokemonBDSP_UndergroundNavigation_H

#include <vector>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "PokemonBDSP/Options/PokemonBDSP_ShortcutDirection.h"
#include "PokemonBDSP_UndergroundRoute.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  Waits for all buttons, then takes a picture. Throws if there is none.
VideoSnapshot underground_snapshot(VideoStream& stream, ProControllerContext& context);


//  Run with B held.
void underground_run(ProControllerContext& context, MapDirection direction, Milliseconds hold);
void underground_run(ProControllerContext& context, const std::vector<TimedRun>& runs);

//  Run until the time is over or the screen goes black. Returns true if it went black: then the
//  player is on the way through a doorway.
bool underground_run_until_faded(
    VideoStream& stream, ProControllerContext& context, MapDirection direction, Milliseconds hold
);
//  In the Pokemon Hideaway, or on the way in: go back to the tunnel. If a Pokemon attacks, flee.
//  Returns false if that did not work.
bool leave_hideaway(VideoStream& stream, ProControllerContext& context, size_t& battles);
//  The same runs, but the last one may lead through a doorway: then come back at once.
void underground_run_to_door(
    VideoStream& stream, ProControllerContext& context, const std::vector<TimedRun>& runs, size_t& battles
);

//  From anywhere in the right half of the tunnel to the south doorway: against one wall after the
//  other.
void home_to_south_door(VideoStream& stream, ProControllerContext& context, const RunTiming& timing);


//  Press "button" until no dialog shows. Returns false if there still is one.
bool clear_dialog(VideoStream& stream, ProControllerContext& context, Button button, size_t presses = 8);

//  A wall to dig in. The colors of the game's menu look like its tools, so that is ruled out.
bool is_at_dig(const ImageViewRGB32& screen);

bool is_battle_menu(const ImageViewRGB32& screen);
//  In a battle: wait for the menu and run. Throws if that does not work.
void flee_underground_battle(VideoStream& stream, ProControllerContext& context);


//  If the player is not in the Grand Underground: fly to Oreburgh City and use the Explorer Kit,
//  which leads to the tunnel. Throws if the shortcut is not set or if it does not work.
//  Ends at the south doorway.
void enter_underground(
    VideoStream& stream, ProControllerContext& context,
    ShortcutDirectionOption& explorer_kit, const RunTiming& timing
);


struct DoorwayBounce{
    //  Where the player is now. When the doorway was missed, this is the south doorway.
    RingTile door;
    size_t battles = 0;
};
//  Into the Pokemon Hideaway and out again. New dig spots and new Diglett appear.
//  Throws if it does not work.
DoorwayBounce bounce_doorway(
    VideoStream& stream, ProControllerContext& context,
    const RingTile& door, const RunTiming& timing
);


//  Open the large map, read the dig spots and close it.
std::vector<RingTarget> open_underground_map(VideoStream& stream, ProControllerContext& context);


//  Returns false if it did not work. The game is back in the tunnel either way.
bool save_in_underground(VideoStream& stream, ProControllerContext& context);


//  After an error: out of any menu, dialog or battle, and back to the south doorway.
void recover_in_underground(VideoStream& stream, ProControllerContext& context, const RunTiming& timing);


}
}
}
#endif
