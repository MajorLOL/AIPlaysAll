/*  Sinnoh Story Generator: the chapters of Diamond and Pearl on the DS
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Both versions walk the same way. What is not the same (who lives in the
 *  grass, who waits at Spear Pillar) comes from the files of the version.
 *
 */

#include "Story.h"

#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_diamond_00(Story& story);
void play_diamond_01(Story& story);
void play_diamond_02(Story& story);
void play_diamond_03(Story& story);
void play_diamond_04(Story& story);
void play_diamond_05(Story& story);
void play_diamond_06(Story& story);
void play_diamond_07(Story& story);
void play_diamond_08(Story& story);
void play_diamond_09(Story& story);
void play_diamond_10(Story& story);

const std::vector<Chapter>& diamond_chapters(){
    static const std::vector<Chapter> LIST = {
        {"00", "Twinleaf Town to Jubilife City", play_diamond_00},
        {"01", "Roark, to Floaroma Town", play_diamond_01},
        {"02", "To the Forest Badge", play_diamond_02},
        {"03", "Jupiter, the Bicycle, and Hearthome City", play_diamond_03},
        {"04", "The Lost Tower, Maylene, and the warehouse", play_diamond_04},
        {"05", "Crasher Wake, to Celestic Town", play_diamond_05},
        {"06", "Fantina and Byron", play_diamond_06},
        {"07", "The three lakes, and Candice", play_diamond_07},
        {"08", "Team Galactic's building, and up Mt. Coronet", play_diamond_08},
        {"09", "To Sunyshore City, and Volkner", play_diamond_09},
        {"10", "Victory Road and the Pokemon League", play_diamond_10},
    };
    return LIST;
}


}
}
