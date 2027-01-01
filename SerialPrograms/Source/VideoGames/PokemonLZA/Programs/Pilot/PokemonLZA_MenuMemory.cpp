/*  PokemonLZA - Which row of a menu to take
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <utility>
#include "PokemonLZA_MenuMemory.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;


bool same_menu(const PilotMenu& a, const PilotMenu& b){
    if (a.rows != b.rows || a.picture.size() != b.picture.size()){
        return false;
    }
    if (a.picture.empty()){
        return true;
    }
    size_t different = 0;
    size_t text = 0;
    for (size_t c = 0; c < a.picture.size(); c++){
        different += a.picture[c] != b.picture[c];
        text += a.picture[c] || b.picture[c];
    }
    //  Of the text, not of the box: two short questions are mostly box.
    return different * 5 <= text;
}


int MenuMemory::choose(const PilotMenu& menu, WallClock when, bool after_loss, std::optional<int> known_row){
    //  "Restart battle / Continue with previous progress / Give up": the middle
    //  row shows only when there is progress to go on with.
    if (after_loss && menu.rows == 3){
        return 1;
    }

    constexpr Milliseconds STRAIGHT_BACK = 60s;
    const auto known = std::find_if(m_answers.begin(), m_answers.end(), [&](const Answer& answer){
        return same_menu(answer.menu, menu);
    });
    if (known_row && (menu.rows == 0 || *known_row < menu.rows)){
        went_on();
        const Answer answer{
            .menu = menu, .when = when, .row = *known_row, .times = 1, .closed = false, .taken = false, .left = false, .uses = 1,
        };
        if (known == m_answers.end()){
            m_answers.push_back(answer);
        }else{
            *known = answer;
        }
        return *known_row;
    }
    if (known == m_answers.end()){
        constexpr size_t MOST = 40;
        if (m_answers.size() >= MOST){
            m_answers.erase(m_answers.begin());
        }
        went_on();
        //  The story asks with a few rows. This many are the goods of a stall.
        const bool goods = menu.rows >= 6;
        m_answers.push_back(Answer{
            .menu = menu, .when = when, .row = 0, .times = 1, .closed = false, .taken = false, .left = goods, .uses = 1,
        });
        return goods ? LEAVE : 0;
    }
    for (Answer& answer : m_answers){
        answer.taken = answer.taken || &answer != &*known;
    }
    const bool taken = std::exchange(known->taken, false);
    const bool straight_back = !known->closed && when - known->when <= STRAIGHT_BACK;
    known->when = when;
    known->closed = false;
    if (!straight_back){
        //  Asked again later on: the first answer that did not come straight back.
        known->times = 1;
        known->left = menu.rows >= 6;
        if (known->left){
            return LEAVE;
        }
        //  An elevator between the same two floors: the next floor. The last
        //  row is "Never mind" or "Give up".
        constexpr size_t MOST_USES = 2;
        if (menu.rows >= 3 && ++known->uses > MOST_USES){
            known->uses = 1;
            known->row = (known->row + 1) % (menu.rows - 1);
        }
        return known->row;
    }
    known->times++;
    if (known->times == 2 && !taken && !known->left){
        return known->row;      //  The press may have been lost.
    }
    if (!known->left){
        //  The menus of a nurse and of a shop come back until the player leaves.
        known->left = true;
        return LEAVE;
    }
    if (menu.rows <= 1){
        known->left = false;
        return 0;
    }
    known->row = (known->row + 1) % menu.rows;
    known->uses = 1;
    return known->row;
}

void MenuMemory::went_on(){
    for (Answer& answer : m_answers){
        answer.taken = true;
    }
}

void MenuMemory::something_happened(){
    for (Answer& answer : m_answers){
        answer.closed = true;
    }
}

void MenuMemory::battle_happened(){
    something_happened();
    for (Answer& answer : m_answers){
        answer.uses = 0;
    }
}

void MenuMemory::clear(){
    m_answers.clear();
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
