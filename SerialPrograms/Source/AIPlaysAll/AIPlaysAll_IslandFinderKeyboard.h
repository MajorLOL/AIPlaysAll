/*  AIPlaysAll Island Finder: the keys of the console's keyboard
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The letters are where they are on a QWERTY keyboard: four rows of eleven
 *  keys, one step of the d-pad apart. The signs at the end of the rows
 *  differ per language and are not typed here.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_IslandFinderKeyboard_H
#define PokemonAutomation_AIPlaysAll_IslandFinderKeyboard_H

namespace PokemonAutomation{
namespace AIPlaysAll{


constexpr int KEYBOARD_COLUMNS = 11;
constexpr int KEYBOARD_ROWS = 4;

constexpr char keyboard_key(int column, int row){
    constexpr const char* ROWS[KEYBOARD_ROWS] = {
        "1234567890-",
        "qwertyuiop/",
        "asdfghjkl:\\",
        "zxcvbnm,.?!",
    };
    return ROWS[row][column];
}


}
}
#endif
