/*  PokemonSwSh AutoStory: party and boxes
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <format>
#include <functional>
#include <string>
#include <utility>
#include "PokemonSwSh_AutoStoryBoxes.h"
#include "PokemonSwSh_AutoStoryMenus.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


namespace{


constexpr size_t BOX_COLUMNS = 6;
constexpr size_t BOX_ROWS = 5;
constexpr size_t PARTY_SIZE = 6;

//  How long each press takes to do what it does.
constexpr Milliseconds MOVE_CURSOR = 400ms;
constexpr Milliseconds OPEN_POKEMON_MENU = 800ms;
constexpr Milliseconds PICK_UP = 600ms;
constexpr Milliseconds DROP = 800ms;
constexpr Milliseconds OPEN_PARTY = 1800ms;
constexpr Milliseconds OPEN_BOX = 2500ms;
//  A second B before the box has closed does nothing.
constexpr Milliseconds CLOSE_BOX = 2000ms;

constexpr size_t MAX_BACK_PRESSES = 3;
constexpr Milliseconds BACK_TIMEOUT = 1500ms;
//  The X menu still fades out when it is not seen anymore, and a walk that
//  starts then takes that for standing still.
constexpr Milliseconds MENU_FADES_OUT = 1500ms;


StoryFailure bad_args(std::string detail){
    return StoryFailure{.code = "bad_args", .detail = std::move(detail), .repeats = true};
}

//  Why it cannot be done.
StoryResult problem_of(const StoryDeposit& deposit){
    const std::vector<size_t>& rows = deposit.party_rows;
    if (rows.empty()){
        return bad_args("there is no row of the party to put into the box");
    }
    if (*std::max_element(rows.begin(), rows.end()) >= BOX_ROWS){
        return bad_args(std::format("only the first {} rows of the party have a row of the box beside them", BOX_ROWS));
    }
    if (std::adjacent_find(rows.begin(), rows.end(), std::greater_equal<size_t>()) != rows.end()){
        return bad_args("the rows of the party are not in rising order");
    }
    if (deposit.first_column + rows.size() > BOX_COLUMNS){
        return bad_args(std::format("{} Pokemon do not fit in the box from column {}", rows.size(), deposit.first_column + 1));
    }
    return std::nullopt;
}
StoryResult problem_of(const StoryWithdrawal& withdrawal){
    const std::vector<StoryBoxSlot>& slots = withdrawal.slots;
    if (slots.empty()){
        return bad_args("there is no slot of the box to take a Pokemon from");
    }
    for (auto slot = slots.begin(); slot != slots.end(); ++slot){
        if (slot->column >= BOX_COLUMNS || slot->row >= BOX_ROWS){
            return bad_args(std::format("the box has {} columns and {} rows", BOX_COLUMNS, BOX_ROWS));
        }
        if (std::find(slots.begin(), slot, *slot) != slot){
            return bad_args("a slot of the box is there twice");
        }
    }
    if (withdrawal.party_size < 1 || withdrawal.party_size + slots.size() > PARTY_SIZE){
        return bad_args("the party does not have room for these");
    }
    return std::nullopt;
}


//  Box 1 with the party to the left of it, level with its rows.
class BoxScreen{
public:
    BoxScreen(SwShStoryBackend& backend)
        : m_backend(backend)
    {}

    //  From the overworld.
    StoryResult open(){
        if (StoryResult failure = go_to_story_menu_tile(m_backend, X_MENU_POKEMON)){
            return failure;
        }
        m_backend.tap(BUTTON_A, OPEN_PARTY);
        m_backend.tap(BUTTON_R, OPEN_BOX);
        return std::nullopt;
    }

    //  And back to it.
    StoryResult close(const std::string& done){
        m_backend.tap(BUTTON_B, CLOSE_BOX);
        if (!back_to_menu()){
            return StoryFailure{.code = "box_not_closed", .detail = "B did not go back from the box to the menu"};
        }
        m_backend.log(done);
        if (StoryResult failure = close_story_menu(m_backend)){
            return failure;
        }
        m_backend.wait(MENU_FADES_OUT);
        return std::nullopt;
    }

    void to_party(size_t row){
        move_to(0, row);
    }
    void to_slot(const StoryBoxSlot& slot){
        move_to(slot.column + 1, slot.row);
    }

    //  A opens the menu of the Pokemon, with the cursor on "Move".
    void pick_up(){
        m_backend.tap(BUTTON_A, OPEN_POKEMON_MENU);
        m_backend.tap(BUTTON_A, PICK_UP);
    }
    void drop(){
        m_backend.tap(BUTTON_A, DROP);
    }

private:
    bool back_to_menu(){
        for (size_t presses = 0; presses < MAX_BACK_PRESSES; presses++){
            m_backend.tap(BUTTON_B, MOVE_CURSOR);
            if (m_backend.wait_for_screen(BACK_TIMEOUT, [](const StoryScreen& screen){ return screen.main_menu; })){
                return true;
            }
        }
        return false;
    }

    //  First along the row, then along the column.
    void move_to(size_t column, size_t row){
        for (; m_column < column; m_column++){
            m_backend.tap(DPAD_RIGHT, MOVE_CURSOR);
        }
        for (; m_column > column; m_column--){
            m_backend.tap(DPAD_LEFT, MOVE_CURSOR);
        }
        for (; m_row < row; m_row++){
            m_backend.tap(DPAD_DOWN, MOVE_CURSOR);
        }
        for (; m_row > row; m_row--){
            m_backend.tap(DPAD_UP, MOVE_CURSOR);
        }
    }

    SwShStoryBackend& m_backend;

    //  The cursor: column 0 is the party, column 1 the first one of the box,
    //  whose top left slot it starts on.
    size_t m_column = 1;
    size_t m_row = 0;
};


}   //  namespace


std::vector<StoryBoxSlot> box_slots_of(const StoryDeposit& deposit){
    std::vector<StoryBoxSlot> ret;
    if (problem_of(deposit)){
        return ret;
    }
    for (const size_t row : deposit.party_rows){
        //  The party closed up behind the ones before it.
        const size_t gone = ret.size();
        ret.emplace_back(StoryBoxSlot{.column = deposit.first_column + gone, .row = row - gone});
    }
    return ret;
}

StoryResult deposit_story_party(SwShStoryBackend& backend, const StoryDeposit& deposit){
    if (StoryResult problem = problem_of(deposit)){
        return problem;
    }
    BoxScreen box(backend);
    if (StoryResult failure = box.open()){
        return failure;
    }
    for (const StoryBoxSlot& slot : box_slots_of(deposit)){
        //  It is carried along its own row.
        box.to_party(slot.row);
        box.pick_up();
        box.to_slot(slot);
        box.drop();
    }
    return box.close(std::format("Boxes: {} of the party went into Box 1.", deposit.party_rows.size()));
}

StoryResult withdraw_story_party(SwShStoryBackend& backend, const StoryWithdrawal& withdrawal){
    if (StoryResult problem = problem_of(withdrawal)){
        return problem;
    }
    BoxScreen box(backend);
    if (StoryResult failure = box.open()){
        return failure;
    }
    size_t party_size = withdrawal.party_size;
    for (const StoryBoxSlot& slot : withdrawal.slots){
        box.to_slot(slot);
        box.pick_up();
        //  The first row without a Pokemon.
        box.to_party(party_size);
        box.drop();
        party_size++;
    }
    return box.close(std::format("Boxes: {} came out of Box 1 into the party.", withdrawal.slots.size()));
}



}
}
}
