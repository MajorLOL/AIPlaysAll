/*  Wild Item
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Whether a wild Pokemon of FireRed and LeafGreen holds an item, for Wild RNG.
 *
 *  The game rolls the item when the battle starts, long after the Pokemon was
 *  made (SetWildMonHeldItem() in pret/pokefirered): one random number modulo
 *  100. 45 to 94 gives the common item of the species and 95 to 99 the rare
 *  one. How many random numbers lie between the two depends on the transition
 *  to the battle, so on the place, the species and the levels. Players counted
 *  it in the emulator mGBA, from the one that gave the low half of the PID: 92
 *  at Mt. Moon and 94 in the Safari Zone, and one more for Method2 and Method4.
 *  Nobody counted it on a Switch. That one uses two numbers per frame instead
 *  of one, so it may be about twice as many there.
 *
 *  So the program starts with a number that the user can set, and learns from
 *  each Pokemon of the wanted species of which it knows the exact advance: did
 *  it hold an item or not. The next target is the one with the best chance over
 *  all numbers that are still possible.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_WildItem_H
#define PokemonAutomation_PokemonFRLG_WildItem_H

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>
#include "Pokemon/Pokemon_AdvRng.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  What a wild Pokemon of this species can hold in FireRed and LeafGreen, for
//  the species that can be met there. Empty: nothing.
struct WildItems{
    std::string common;     //  50%
    std::string rare;       //  5%
};
WildItems wild_items(const std::string& species);

enum class WildItemRoll{
    NOTHING,
    COMMON,
    RARE,
};

//  The state that gave the low half of the PID, or the one after it for Method2
//  and Method4. "state" is that of an AdvRngWildSearcher. Not for Unown.
uint32_t wild_item_start(const Pokemon::AdvRngState& state);

//  What the game rolls this many random numbers after that state.
WildItemRoll wild_item_roll(uint32_t start, uint32_t distance);


//  Learns the distance from the Pokemon that were caught.
class WildItemDistance{
public:
    static constexpr uint32_t LOWEST = 40;
    static constexpr uint32_t HIGHEST = 300;

    WildItemDistance(uint32_t distance);

    //  A caught Pokemon that can hold these items: did it hold one? "hits" are
    //  the ways the game can have made it: one advance, but the method is not
    //  always known.
    void add(const std::vector<Pokemon::AdvRngState>& hits, const WildItems& items, bool held);

    //  How likely the game rolls this, from 0 to 1.
    double chance(uint32_t start, WildItemRoll item) const;

    //  The one that fits best. Of those that fit equally well, the closest to
    //  the number it started with.
    uint32_t distance() const;
    //  How likely that one is, from 0 to 1.
    double certainty() const;
    size_t catches() const{ return m_catches; }

private:
    //  They add up to 1.
    std::vector<double> m_weights;
    size_t m_catches = 0;
};


struct WildItemWish{
    std::string species;
    WildItemRoll item = WildItemRoll::RARE;
    //  Also shiny, for this Trainer ID and Secret ID.
    bool shiny = false;
    uint16_t tid_xor_sid = 0;
};

//  The advance of this seed, from "first" to "last", with the wanted Pokemon
//  and the best chance of the item for the time that a try takes. False: there
//  is no such Pokemon, or none with a chance worth a try.
struct WildItemTarget{
    uint64_t advances = 0;
    double chance = 0;
};
bool find_wild_item_target(
    WildItemTarget& target,
    uint16_t seed, uint64_t first, uint64_t last, Pokemon::AdvRngMethod method,
    const std::vector<Pokemon::AdvEncounterSlot>& slots, bool super_rod,
    const WildItemWish& wish, const WildItemDistance& distance,
    const std::set<uint64_t>& tried
);

//  "12345/54321", the Trainer ID and the Secret ID. False when it is something
//  else.
bool parse_tid_and_sid(const std::string& text, uint16_t& tid, uint16_t& sid);


}
}
}
#endif
