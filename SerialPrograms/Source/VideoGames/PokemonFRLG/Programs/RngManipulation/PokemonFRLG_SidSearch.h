/*  SID Search
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Finds the Secret ID (SID) of an existing save from one shiny that was caught in it.
 *
 *  Why that works (all of it from the game's code, pret/pokefirered):
 *   1. The IVs, nature, gender and ability of a Pokemon come from the random numbers next to
 *      those of its PID. The stats on the summary screen narrow down the IVs, the IVs narrow
 *      down the random numbers, and those give the PIDs that it can have.
 *   2. It is shiny when TID ^ SID ^ (high half of PID) ^ (low half of PID) is below 8. So a
 *      PID leaves 8 SIDs, which only differ in their last 3 bits. Those 8 are the same for
 *      every Pokemon: what is shiny with one of them is shiny with all of them. For hunting
 *      shinies it doesn't matter which of the 8 it is, and no shiny can tell.
 *   3. Which of the 8 is the likeliest follows from the TID. The game takes the TID from a
 *      timer when the name of the player is confirmed, and starts its random numbers again
 *      with the TID as the seed (SeedRngAndSetTrainerId()). The SID is the first one after
 *      the talk of Professor Oak (InitPlayerTrainerId()). So it is one of the numbers that
 *      follow from the TID, and which one only depends on how long the talk took.
 *
 *  The stats of a Pokemon that has battled also hold EVs, and an egg takes IVs from its
 *  parents, so neither can be used. The three beasts that roam can't either: a bug in the
 *  game throws most of their IVs away.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_SidSearch_H
#define PokemonAutomation_PokemonFRLG_SidSearch_H

#include <cstdint>
#include <set>
#include <vector>
#include "Pokemon/Pokemon_AdvRng.h"
#include "Pokemon/Pokemon_StatsCalculation.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


//  What is known of a shiny.
struct ShinyForSidSearch{
    uint16_t tid = 0;
    Pokemon::AdvNature nature = Pokemon::AdvNature::Any;
    //  Any: not known, or it has none.
    Pokemon::AdvGender gender = Pokemon::AdvGender::Any;
    int16_t gender_threshold = 126;
    Pokemon::AdvAbility ability = Pokemon::AdvAbility::Any;
    Pokemon::IvRanges ivs = {{0, 31}, {0, 31}, {0, 31}, {0, 31}, {0, 31}, {0, 31}};
    //  Met in the wild. If not, it is a gift or it stood on the map.
    bool wild = true;
    //  The game rolls the two halves of the PID of an Unown in the other order.
    bool unown = false;
};

//  Up to 8 SIDs that are the same for shinies.
struct PossibleSid{
    //  The likeliest of them, and how many advances after the name it comes, counted as SID
    //  Helper does.
    uint16_t sid;
    uint64_t advances;
    //  The part of the total likelihood that the 8 together have, from 0 to 1. An estimate.
    double share;
};

struct SidSearchResult{
    //  False: so little is known of the shiny that hundreds of SIDs or more fit it. "sids" is empty.
    bool enough_known = false;
    //  The likeliest one first. Empty: no SID fits.
    std::vector<PossibleSid> sids;
};

//  The SIDs for which "shiny" is shiny. With "only", those that are the same for shinies as
//  one in that list.
SidSearchResult search_sids(const ShinyForSidSearch& shiny, const std::set<uint16_t>& only = {});

//  AIPlaysAll: the same for Ruby, Sapphire and Emerald, where a save gets its SID in another way.
//  "possible": the SIDs that a save with this TID can have. Of "share" only the ratio counts.
SidSearchResult search_sids(
    const ShinyForSidSearch& shiny, const std::vector<PossibleSid>& possible, const std::set<uint16_t>& only
);

//  The stats of a Pokemon without EVs on one level.
struct StatsOnLevel{
    uint8_t level;
    Pokemon::StatReads stats;
};

//  The IVs that fit the stats on all levels. The stats are read from the picture, so one can be
//  wrong: when no IV fits all levels, this gives the IVs that fit the most of them.
//  An IV that fits no level at all is {-1, -1}.
Pokemon::IvRanges ivs_from_stats(
    const Pokemon::BaseStats& base_stats, Pokemon::AdvNature nature,
    const std::vector<StatsOnLevel>& levels
);


//  True when what is shiny with one SID is shiny with the other.
bool same_for_shinies(uint16_t sid0, uint16_t sid1);


//  True when "experience" is what a Pokemon of one of the game's six growth rates has at the
//  moment it reaches "level". A Pokemon that was just caught has exactly that, and a Rare
//  Candy gives exactly that too. One that has battled since has more.
bool is_first_experience_of_level(uint8_t level, uint32_t experience);



}
}
}
#endif
