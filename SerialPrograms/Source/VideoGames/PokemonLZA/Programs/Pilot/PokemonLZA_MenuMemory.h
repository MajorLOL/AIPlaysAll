/*  PokemonLZA - Which row of a menu to take
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The first row goes on with the story in nearly every menu of Legends: Z-A.
 *  A menu that comes straight back wanted another answer.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_MenuMemory_H
#define PokemonAutomation_PokemonLZA_MenuMemory_H

#include <cstddef>
#include <optional>
#include <vector>
#include "Common/Cpp/Time.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


struct PilotMenu{
    int rows = 0;
    //  What its text looks like, in black and white; empty when unknown.
    std::vector<bool> picture;
};

//  The same question with the same rows.
bool same_menu(const PilotMenu& a, const PilotMenu& b);


class MenuMemory{
public:
    //  No row: B, which is "no" or "nothing for me".
    static constexpr int LEAVE = -1;

    //  The row to take, 0 the top. `after_loss`: the first menu since a battle
    //  that was not followed by free control. `known_row`: what the story is known
    //  to want here.
    int choose(const PilotMenu& menu, WallClock when, bool after_loss, std::optional<int> known_row = std::nullopt);

    //  A text or a film came after the last answer, so its press was taken.
    void went_on();
    //  Something else happened since the last menu: the next one is no answer to it.
    void something_happened();
    //  A battle did. The menus after a lost one come back after every loss, and
    //  their other rows throw the progress away.
    void battle_happened();
    void clear();

private:
    struct Answer{
        PilotMenu menu;
        WallClock when;
        int row;
        size_t times;   //  In a row, straight after each other.
        bool closed;    //  Something else happened since.
        bool taken;     //  Something came of it.
        bool left;      //  B did not end it.
        size_t uses;    //  Of this row, each with only walking and talking in between.
    };

    std::vector<Answer> m_answers;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
