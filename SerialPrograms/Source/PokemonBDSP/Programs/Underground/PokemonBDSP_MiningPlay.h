/*  Mining Play
 *
 *  From: AIPlaysAll
 *
 *  One dig in the Grand Underground: from the question whether to dig to the last item.
 *
 *  Ported from dayfine/GamePilot (MIT): Mining_play and Dig_yields of bdsp/actions, and
 *  Mining_minigame of bdsp/underground.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_MiningPlay_H
#define PokemonAutomation_PokemonBDSP_MiningPlay_H

#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "PokemonBDSP/Inference/Underground/PokemonBDSP_UndergroundReader.h"
#include "PokemonBDSP_MiningSolver.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


struct DigResult{
    int hits = 0;
    bool bailed = false;        //  The rest of the wall was left: nothing in it to dig for.
    std::vector<DugItem> items;
};

//  For a wall that is worked out in advance.
struct DigForecast{
    //  With the question whether to dig on the screen: press A at the right moment.
    std::function<void()> press;
    //  With the wall on the screen, before the first hit. "cursor" hides 4 tiles. "announced_items"
    //  is 0 if it may not have been read. Returns the items in it, or nothing if they are not known.
    std::function<std::vector<KnownItem>(
        const MiningCells& cells, const MiningTile& cursor, int announced_items
    )> find_items;
};


//  With a dialog on the screen: if it asks whether to dig, do so. If not, close it and return
//  nothing.
std::optional<DigResult> dig_from_dialog(
    VideoStream& stream, ProControllerContext& context, MiningGoal goal,
    const DigForecast& forecast = DigForecast()
);

//  With the wall on the screen, or fading in.
DigResult dig_wall(
    VideoStream& stream, ProControllerContext& context, MiningGoal goal, int announced_items,
    const DigForecast& forecast = DigForecast()
);

//  Press through the items that came out of the wall.
std::vector<DugItem> collect_dug_items(VideoStream& stream, ProControllerContext& context);


//  How many items there are, from the dialog before the dig ("4 items confirmed"). 3 if it can't
//  be read.
const int DEFAULT_ANNOUNCED_ITEMS = 3;
int announced_items_from_text(const std::string& text);


}
}
}
#endif
