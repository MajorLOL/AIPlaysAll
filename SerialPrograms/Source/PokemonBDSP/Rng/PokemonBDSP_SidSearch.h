/*  BDSP SID Search
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Finds the Secret ID (SID) of a new game from the RNG state that Intro Seed Finder read and
 *  the ID No. that the game shows.
 *
 *  Why that works:
 *   1. The game makes the whole ID of the player from one random number, when the player picks
 *      how the character looks in the intro. The ID No. on the Trainer Card is that number
 *      modulo 1,000,000. The TID is its low half, the SID its high half.
 *   2. Intro Seed Finder gives the state of the same RNG at some moment of the intro. So the ID
 *      is one of the numbers near that state: after it, or before it when the character was
 *      picked before Munchlax was watched.
 *   3. The RNG only moves about once every eight seconds in the intro, so there are few numbers
 *      to choose from, and one in a million has the right ID No. by accident.
 *
 *  How the game makes the ID was learned from niart120/Pokecon-BDSPRNG (MIT, see CREDITS.md).
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_SidSearch_H
#define PokemonAutomation_PokemonBDSP_SidSearch_H

#include <stddef.h>
#include <stdint.h>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "Pokemon/Pokemon_Xorshift128.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


struct BdspTrainerId{
    uint32_t full = 0;

    //  The six digits of "ID No." in the game.
    uint32_t shown() const{ return full % 1000000; }
    //  What comes before those six digits. The game never shows it.
    uint32_t hidden() const{ return full / 1000000; }

    uint16_t tid() const{ return (uint16_t)(full & 0xffff); }
    uint16_t sid() const{ return (uint16_t)(full >> 16); }
};

struct SidMatch{
    BdspTrainerId id;
    //  0 is the first number that the RNG gives after the state, -1 the last one before it.
    int64_t advances = 0;
};

//  Every ID within "max_distance" of the state that shows one of these ID No.s. The nearest one
//  is first: it is the likeliest.
std::vector<SidMatch> search_sids(
    const Pokemon::Xorshift128State& state,
    const std::set<uint32_t>& shown_ids,
    uint64_t max_distance
);

//  The chance, from 0 to 1, that a wrong state gives a match at least as near as this one.
double sid_coincidence_chance(int64_t advances, size_t shown_ids);


//  The numbers of exactly six digits in a text, such as what was read from the screen.
std::set<uint32_t> six_digit_numbers(const std::string& text);

//  "012345"
std::string shown_id_to_string(uint32_t shown_id);


//  Reads a state as Intro Seed Finder shows and logs it: the two seeds of PokeFinder, or the four
//  words of the state. A whole line of the log is fine too.
//  Returns std::nullopt if the text has no state in it.
std::optional<Pokemon::Xorshift128State> parse_rng_state(const std::string& text);


//  The last state that Intro Seed Finder found, so that SID Finder can use it later.
struct SavedIntroState{
    Pokemon::Xorshift128State state;
    std::string found_at;
};
std::string intro_state_file();
void save_intro_state(const std::string& file, const SavedIntroState& saved);
//  Returns std::nullopt if there is no such file, or if it can't be read.
std::optional<SavedIntroState> load_intro_state(const std::string& file);


}
}
}
#endif
