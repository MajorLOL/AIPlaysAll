/*  PokemonSwSh AutoStory: the party screen, and the order of the party
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <format>
#include <numeric>
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryParty.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


namespace{

constexpr Milliseconds OPEN_PARTY = 1800ms;
constexpr Milliseconds MOVE_CURSOR = 400ms;
constexpr Milliseconds SELECT_ROW = 800ms;
//  The X menu still fades out when it is not seen anymore, and a walk that
//  starts then takes that for standing still.
constexpr Milliseconds MENU_FADES_OUT = 1500ms;

//  What was read of both of them is the same.
bool can_be_same(const StoryPartyMember& a, const StoryPartyMember& b){
    return (!a.level || !b.level || a.level == b.level) &&
        (a.species.empty() || b.species.empty() || a.species == b.species);
}

//  Whether two rows swapped. What could not be read tells nothing, and what was read
//  wrong before must not look like a swap that failed: a second one would undo it.
enum class Swapped{
    YES,
    NO,
    UNCLEAR,
};
Swapped did_swap(const StoryParty& before, const StoryParty& after, size_t first, size_t second){
    if (!after.shows || after.members.size() != before.members.size()){
        return Swapped::UNCLEAR;
    }
    for (size_t row = 0; row < after.members.size(); row++){
        if (row != first && row != second && !can_be_same(before.members[row], after.members[row])){
            return Swapped::UNCLEAR;
        }
    }
    //  What fits the new order less what fits the old one.
    int fits = 0;
    auto compare = [&](const StoryPartyMember& was, const StoryPartyMember& came, const StoryPartyMember& is){
        if (is.level){
            fits += (is.level == came.level ? 1 : 0) - (is.level == was.level ? 1 : 0);
        }
        if (!is.species.empty()){
            fits += (is.species == came.species ? 1 : 0) - (is.species == was.species ? 1 : 0);
        }
    };
    const StoryPartyMember& from_first = before.members[first];
    const StoryPartyMember& from_second = before.members[second];
    compare(from_first, from_second, after.members[first]);
    compare(from_second, from_first, after.members[second]);
    if (fits == 0){
        //  Two that look the same can be in either row.
        return from_first == from_second ? Swapped::YES : Swapped::UNCLEAR;
    }
    return fits > 0 ? Swapped::YES : Swapped::NO;
}

//  "cursor": the row that it is on. It is looked at after each press, and counted
//  where it does not show: the row that was taken can look different.
StoryResult go_to_row(SwShStoryBackend& backend, size_t& cursor, size_t row){
    constexpr size_t MAX_PRESSES = 12;
    for (size_t presses = 0; cursor != row; presses++){
        if (presses >= MAX_PRESSES){
            return StoryFailure{
                .code = "party_row_not_reached",
                .detail = std::format("the cursor did not get to row {} of the party", row + 1)
            };
        }
        const bool down = cursor < row;
        backend.tap(down ? DPAD_DOWN : DPAD_UP, MOVE_CURSOR);
        cursor = backend.read_party(false).cursor.value_or(down ? cursor + 1 : cursor - 1);
    }
    return std::nullopt;
}

}   //  namespace


StoryResult open_story_party(SwShStoryBackend& backend, StoryParty& party){
    if (StoryResult failure = go_to_story_menu_tile(backend, X_MENU_POKEMON)){
        return failure;
    }
    backend.tap(BUTTON_A, OPEN_PARTY);
    const bool shows = backend.wait_for(5s, [&]{
        party = backend.read_party(true);
        return party.shows;
    });
    if (!shows){
        return StoryFailure{.code = "party_not_seen", .detail = "the party did not show"};
    }
    for (size_t looks = 0; looks < 3 && party.levels() < party.members.size(); looks++){
        backend.wait(300ms);
        StoryParty again = backend.read_party(true);
        if (again.levels() > party.levels()){
            party = std::move(again);
        }
    }
    return std::nullopt;
}

StoryResult close_story_party(SwShStoryBackend& backend){
    constexpr size_t MAX_BACK_PRESSES = 4;
    for (size_t presses = 0; !backend.read_screen().main_menu; presses++){
        if (presses >= MAX_BACK_PRESSES){
            return StoryFailure{.code = "party_not_closed", .detail = "B did not go back from the party to the menu"};
        }
        backend.tap(BUTTON_B, MOVE_CURSOR);
        backend.wait_for_screen(1500ms, [](const StoryScreen& screen){ return screen.main_menu; });
    }
    if (StoryResult failure = close_story_menu(backend)){
        return failure;
    }
    backend.wait(MENU_FADES_OUT);
    return std::nullopt;
}

StoryResult look_at_story_party(SwShStoryBackend& backend, StoryParty& party){
    StoryResult failure = open_story_party(backend, party);
    //  Also back out of whatever showed instead of the party.
    StoryResult not_closed = close_story_party(backend);
    return failure ? failure : not_closed;
}


StoryResult swap_story_party_rows(SwShStoryBackend& backend, StoryParty& party, size_t first, size_t second){
    if (first == second){
        return std::nullopt;
    }
    if (std::max(first, second) >= party.members.size()){
        return StoryFailure{.code = "bad_args", .detail = "the party has no such row", .repeats = true};
    }
    const StoryParty before = party;

    //  Y takes the one of the first row, and A puts it down. If it does not, Y
    //  does it.
    for (const Button put_down : {BUTTON_A, BUTTON_Y}){
        //  The game opens the party with the cursor on the first one.
        size_t cursor = party.cursor.value_or(0);
        if (StoryResult failure = go_to_row(backend, cursor, first)){
            return failure;
        }
        backend.tap(BUTTON_Y, SELECT_ROW);
        if (StoryResult failure = go_to_row(backend, cursor, second)){
            return failure;
        }
        backend.tap(put_down, SELECT_ROW);
        if (backend.wait_for(2500ms, [&]{
            party = backend.read_party(true);
            return did_swap(before, party, first, second) == Swapped::YES;
        })){
            if (!party.cursor){
                party.cursor = second;
            }
            return std::nullopt;
        }
        //  Whatever A did, it is all let go of outside of the party.
        if (StoryResult failure = close_story_party(backend)){
            return failure;
        }
        if (StoryResult failure = open_story_party(backend, party)){
            return failure;
        }
        const Swapped swapped = did_swap(before, party, first, second);
        if (swapped == Swapped::YES){
            return std::nullopt;
        }
        if (swapped == Swapped::UNCLEAR){
            break;
        }
    }
    return StoryFailure{
        .code = "party_not_swapped",
        .detail = std::format("rows {} and {} of the party did not swap", first + 1, second + 1)
    };
}

std::vector<std::pair<size_t, size_t>> swaps_for_order(const std::vector<size_t>& order){
    std::vector<std::pair<size_t, size_t>> ret;
    //  Which one of the old rows is in each row now.
    std::vector<size_t> now(order.size());
    std::iota(now.begin(), now.end(), (size_t)0);
    for (size_t row = 0; row < order.size(); row++){
        const size_t found = (size_t)(std::find(now.begin(), now.end(), order[row]) - now.begin());
        if (found != row && found < now.size()){
            ret.emplace_back(row, found);
            std::swap(now[row], now[found]);
        }
    }
    return ret;
}



}
}
}
