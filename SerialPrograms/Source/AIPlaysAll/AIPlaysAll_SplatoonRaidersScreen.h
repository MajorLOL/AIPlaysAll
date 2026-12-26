/*  AIPlaysAll Splatoon Raiders: what is on the screen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Which screen of Splatoon Raiders a picture shows, for the Den farmer
 *  (AIPlaysAll_SplatoonRaiders.h). Every screen is told by its colours and
 *  where they are, never by its text, so the language of the game does not
 *  matter. No pictures of the game are needed for it either.
 *
 *  The colours and the places were measured on public recordings of whole
 *  rounds in three dens (the game in English and in Chinese, 480 lines
 *  high). Not tried on a Switch: a capture card with other colours may need
 *  other limits.
 *
 *  Nothing here presses a button, and all of it is tested
 *  (add_tests_SplatoonRaiders()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SplatoonRaidersScreen_H
#define PokemonAutomation_AIPlaysAll_SplatoonRaidersScreen_H

#include <cstddef>
#include <optional>

namespace PokemonAutomation{

class ImageViewRGB32;

namespace AIPlaysAll{


enum class RaidersScreen{
    UNKNOWN,
    BLACK,          //  Loading, or fading in or out.
    PAIRING,        //  The Switch asks for L + R on a controller.
    SHIP_MENU,      //  The menu of the ship: Treasure Map, Mechanic's Shack, ...
    MAP,            //  The treasure map, with a den under the cursor.
    RAID_CARD,      //  "Go on a raid here?", with the three difficulties.
    DESCENT,        //  "Sublevel 1": on the way down.
    RAID,           //  In a den, with the bar of the Power Eggs at the top.
    PLAYER,         //  The health of the player, and no Power Eggs: on the
                    //  ship, or in a den before the clock starts.
    TREASURE,       //  The chest was touched: everyone jumps around it.
    FAILED,         //  "Raid failed..."
    RESULTS,        //  "Clear!" or "Result", next to the ship.
    LOOT,           //  The chest that opens, and what is in it.
    WHAT_YOU_GOT,   //  The list of everything the raid gave.
};
//  For the log.
const char* raiders_screen_name(RaidersScreen screen);

struct RaidersPicture{
    RaidersScreen screen = RaidersScreen::UNKNOWN;
    //  RAID: how full the bar of the Power Eggs is, 0 to 1.
    double eggs = 0;
    //  SHIP_MENU: the Treasure Map is the selected line.
    bool treasure_map_selected = false;
};
RaidersPicture read_raiders_screen(const ImageViewRGB32& image);


//  The light of the treasure chest, once the Power Eggs are full.
struct ChestLight{
    double x;           //  Its middle, as a fraction of the picture's width.
    size_t points;      //  How much light: points of a grid of 320 by 180.
};
std::optional<ChestLight> find_chest_light(const ImageViewRGB32& image);
//  Close to it the light goes out and a wooden chest with a white glow stands
//  there. Other things are white too: only for who has just seen the light.
std::optional<ChestLight> find_chest_glow(const ImageViewRGB32& image);


//  Notices that the Power Eggs are full. The bar fills up, and when it is
//  full the bot takes them all: it runs empty and the chest comes up. An
//  almost full bar that is empty soon after is the sign.
class PowerEggs{
public:
    //  "eggs" of a picture of the raid. Returns full().
    bool see(double eggs);
    bool full() const{ return m_full; }
    double most() const{ return m_most; }

private:
    double m_most = 0;
    int m_empty = 0;
    bool m_full = false;
};



}
}
#endif
