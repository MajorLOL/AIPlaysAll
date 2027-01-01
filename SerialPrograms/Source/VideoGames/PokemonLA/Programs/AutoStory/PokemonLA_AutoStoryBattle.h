/*  Pokemon Legends: Arceus - AutoStory, which move
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The screen of a battle says the names of the four moves, of the own Pokemon
 *  and of the one in front. What those are (types, power) comes from the data of
 *  Pokemon Showdown that the program has (Showdown_Dex.h).
 *
 */

#ifndef PokemonAutomation_PokemonLA_AutoStoryBattle_H
#define PokemonAutomation_PokemonLA_AutoStoryBattle_H

#include <stddef.h>
#include <string>
#include <vector>
#include "CommonFramework/Language.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonLA{


struct BattleMoveRow{
    //  As it was read. Empty: there is no move in this place.
    std::string name;
    //  -1: not read.
    int pp = -1;
};
struct BattleSight{
    std::vector<BattleMoveRow> moves;
    //  "Buizel", and with "-Hisui" behind it for one that has other types
    //  here. Empty: not read.
    std::string own;
    std::string foe;
    int own_level = 0;
};

//  With the list of moves on the screen.
BattleSight read_battle(const ImageViewRGB32& screen, Language language);

//  The name of a Pokemon in a text, as Showdown writes it. Empty: none.
std::string pokemon_in_text(const std::string& text);

//  What the move is worth, about its damage. 0: none, or it does nothing.
double move_value(const std::string& move, const std::string& own, const std::string& foe);

//  0 to 3: the place of the best one that can be used.
size_t best_move(const BattleSight& sight);


}
}
}
#endif
