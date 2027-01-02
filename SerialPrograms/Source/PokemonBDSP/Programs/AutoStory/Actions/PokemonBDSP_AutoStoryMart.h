/*  BDSP AutoStory - Poke Mart
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Buys at the counter: "I'm here to buy", each item looked up in the list
 *  by its name, the number set and read back, and Yes. The order of the
 *  menus and the screens are from a video of Shining Pearl; they have not
 *  been played on a console by the program yet.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryMart_H
#define PokemonAutomation_PokemonBDSP_AutoStoryMart_H

#include <optional>
#include <string>
#include <vector>
#include "CommonFramework/Tools/VideoStream.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/AutoStory/Grid/Pokemon_GridStoryArgs.h"
#include "Pokemon/AutoStory/Pokemon_StoryFailure.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  How the number at "So how many?" goes to "wanted". It starts at 1, Up adds
//  one, and above what the money is enough for it starts at 1 again. It is
//  told the number that it reads after each press.
class QuantityPicker{
public:
    enum class Press{
        UP,
        DOWN,
        DONE,
    };
    explicit QuantityPicker(int wanted);

    //  "read": nothing when no number reads. The presses are counted then.
    Press next(std::optional<int> read);

    //  The number that it should be at now.
    int quantity() const{
        return m_at;
    }
    //  The money was not enough for all of them.
    bool capped() const{
        return m_capped;
    }

private:
    const int m_wanted;
    int m_at = 1;
    bool m_capped = false;
    size_t m_presses = 0;
};


//  From right before the counter, facing the clerk: buys until there are as
//  many of each item as "items" says, in that order, as far as the money
//  goes, and back to where we stood. An item that the shop does not have is
//  only logged; fails when none of them is there.
std::optional<Pokemon::StoryFailure> buy_items(
    VideoStream& stream, ProControllerContext& context,
    const std::vector<Pokemon::StoryItem>& items
);



}
}
}
#endif
