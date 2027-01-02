/*  Max Lair Dynite Ore
 *
 *  AIPlaysAll: when to stop because of the ore, and when to finish adventures
 *  instead of resetting to earn ore back. No screen and no buttons in here.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_MaxLair_Ore_H
#define PokemonAutomation_PokemonSwSh_MaxLair_Ore_H

#include <stdint.h>
#include <string>
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_QuantityReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{
namespace MaxLairInternal{


//  Leaving adventures early (which is what a reset does) is free two times in a
//  row. Then it costs 3 ore and one more each time, up to this. Finishing an
//  adventure, won or lost, starts that count over.
const uint16_t MAX_ORE_FEE = 10;


struct OreLimits{
    //  Never go below this. 10 is what the program always did: stop under 20.
    uint16_t keep = 10;

    //  Below this, finish adventures instead of resetting. Zero is never.
    uint16_t earn_below = 0;

    //  Reset again from here on.
    uint16_t earn_until = 100;

    //  Pay whatever the game asks, also when it cannot be read how much there is:
    //  the game itself lets nobody in for too little. "keep" does not count then.
    bool pay_always = false;

    //  The least ore that it takes to pay the next fee.
    uint16_t stop_below() const{ return (uint16_t)(keep + MAX_ORE_FEE); }

    //  Returns an empty string if these numbers can work together.
    std::string check_validity() const;
};


//  The ore that finishing an adventure gives for sure, from the number of
//  Pokemon on the screen with your catches. 1 for each Pokemon and 2 more after
//  beating the boss. The game gives more than this if nobody fainted, if you
//  play with others and if you catch the boss, but those are not counted here.
uint16_t minimum_ore_reward(size_t caught);


//  Keeps track of the ore of one Switch.
//
//  The ore is only on screen when the game asks to pay. Between those times this
//  only knows the least it can be.
//
class OreKeeper{
public:
    enum class Decision{
        PAY,
        STOP,       //  Paying can bring the ore below the limit.
        UNREADABLE, //  The number has never been readable.
    };

public:
    void set_limits(const OreLimits& limits){ m_limits = limits; }
    const OreLimits& limits() const{ return m_limits; }

    //  The game asks to pay. "ore" is the number on the screen, negative if it
    //  wasn't readable.
    Decision on_ask_to_pay(int16_t ore);

    //  An adventure was finished without resetting the game.
    void on_adventure_finished(size_t caught);

    //  True while adventures are finished to earn ore, instead of resetting.
    bool earning() const{ return m_earning; }

    //  Set if this Switch stopped at the limit that the player has set.
    const std::string& stop_message() const{ return m_stop_message; }
    void set_stop_message(std::string message){ m_stop_message = std::move(message); }

    //  The last number on the screen. (for notifications and errors)
    const ReadableQuantity999& last_seen() const{ return m_last_seen; }
    std::string to_str() const;

private:
    void update_earning();

private:
    OreLimits m_limits;
    ReadableQuantity999 m_last_seen;
    bool m_known = false;
    int32_t m_at_least = 0;
    bool m_earning = false;
    std::string m_stop_message;
};



}
}
}
}
#endif
