/*  RSE Trainer IDs
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  How a new game gets its Trainer ID (TID) and its Secret ID (SID), only
 *  calculated. The facts come from pret/pokeemerald and pret/pokeruby
 *  (new_game.c, naming_screen.c, main.c) and from IDs that players published.
 *
 *  Emerald: the TID is what a timer of the processor shows when the screen for
 *  the player's name closes. The same number then starts the random numbers
 *  over. The SID is the next one drawn when the introduction is over: 700 to
 *  1,500 numbers later, one per picture. So a TID has only some hundreds of
 *  SIDs, and a program that knows its own time has a few.
 *
 *  Ruby and Sapphire: both are drawn at the end of the introduction, first the
 *  SID and then the TID. With a dry battery (or without a clock) the random
 *  numbers always start at 05A0, so the picture on which the introduction ends
 *  decides both.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_TrainerIds_H
#define PokemonAutomation_PokemonRSE_TrainerIds_H

#include <stddef.h>
#include <stdint.h>
#include <optional>
#include <string>
#include <vector>
#include "VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_SidSearch.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonRSE{


struct IdPair{
    //  Which random number the SID is, counted from 1 after the seed.
    uint32_t advance = 0;
    uint16_t tid = 0;
    uint16_t sid = 0;
};


//  Emerald: the SID that this TID gets with that many random numbers.
uint16_t emerald_sid(uint16_t tid, uint32_t advance);

//  The published pairs lie here. With the introduction read slowly it is more.
inline constexpr uint32_t EMERALD_SID_FIRST = 700;
inline constexpr uint32_t EMERALD_SID_LAST = 1500;

//  "count" of them around "middle", the closest first.
std::vector<IdPair> emerald_sids(uint16_t tid, uint32_t middle, size_t count);


//  Ruby and Sapphire with a dry battery.
IdPair dry_battery_ids(uint32_t advance);

//  Every way to this TID from "first" to "last", at most "max_results".
std::vector<IdPair> dry_battery_ids_with(uint16_t tid, uint32_t first, uint32_t last, size_t max_results);


//  Every SID that a save with this TID can have, however long the player took.
//  "share": how likely. Taking twice as long is half as likely: most people are
//  done in a minute, but nobody knows who put the console away for a while.
enum class SidSource{
    EMERALD,
    DRY_BATTERY,
    //  Ruby and Sapphire with a clock that ran: the TID says nothing.
    CLOCK,
};
std::vector<PokemonFRLG::PossibleSid> possible_sids(SidSource source, uint16_t tid);


//  Ruby and Sapphire with a dry battery: when to press the last A of the
//  introduction for a chosen TID. Learns from every TID how many random
//  numbers more there are than pictures between the reset and that press.
class DryBatteryTiming{
public:
    //  "pictures": from the reset to the last press. False when no number
    //  near it gives this TID: then the game did not start with 05A0.
    bool add(double pictures, uint16_t tid);

    bool learned() const{ return !m_offsets.empty(); }
    const std::vector<double>& offsets() const{ return m_offsets; }
    void set_offsets(std::vector<double> offsets){ m_offsets = std::move(offsets); }
    //  The middle one of the last few.
    double offset() const;

    struct Plan{
        IdPair ids;
        double pictures = 0;
    };
    //  The first moment not before "min_pictures" that gives one of these TIDs.
    std::optional<Plan> next(const std::vector<uint16_t>& tids, double min_pictures) const;

private:
    std::vector<double> m_offsets;
};


void add_tests_TrainerIds(UnitTestDatabase& database);


}
}
}
#endif
