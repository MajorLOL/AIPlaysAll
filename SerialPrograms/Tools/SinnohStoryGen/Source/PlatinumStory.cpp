/*  Sinnoh Story Generator: the chapters of Platinum
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Story.h"

#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


void play_platinum_00(Story& story);
void play_platinum_01(Story& story);
void play_platinum_02(Story& story);
void play_platinum_03(Story& story);
void play_platinum_04(Story& story);
void play_platinum_05(Story& story);
void play_platinum_06(Story& story);
void play_platinum_07(Story& story);
void play_platinum_08(Story& story);
void play_platinum_09(Story& story);
void play_platinum_10(Story& story);

const std::vector<Chapter>& platinum_chapters(){
    static const std::vector<Chapter> LIST = {
        {"00", "Twinleaf Town to Jubilife City", play_platinum_00},
        {"01", "Roark, to Floaroma Town", play_platinum_01},
        {"02", "Mars and Gardenia", play_platinum_02},
        {"03", "Jupiter, Hearthome City and Fantina", play_platinum_03},
        {"04", "Maylene and the warehouse of Veilstone City", play_platinum_04},
        {"05", "Crasher Wake, to Celestic Town", play_platinum_05},
        {"06", "Byron and Iron Island", play_platinum_06},
        {"07", "The three lakes and Candice", play_platinum_07},
        {"08", "Team Galactic's Veilstone Building and Mt. Coronet", play_platinum_08},
        {"09", "The Distortion World and Sunyshore City", play_platinum_09},
        {"10", "Volkner, Victory Road and the Pokemon League", play_platinum_10},
    };
    return LIST;
}


}
}
