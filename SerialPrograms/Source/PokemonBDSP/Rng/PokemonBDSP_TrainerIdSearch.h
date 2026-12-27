/*  BDSP Trainer ID Search
 *
 *  From: AIPlaysAll
 *
 *  Which ID No.s are wanted, when Munchlax' blinks bring one of them, and how long
 *  that takes on average. No picture and no buttons here: Trainer ID RNG does that.
 *
 *  Why it works:
 *   1. Each blink of Munchlax in the intro takes one number of the RNG, and that number says how
 *      long it is until the next blink. So a known state gives every later blink.
 *   2. The game makes the ID from one number of the same RNG (see PokemonBDSP_SidSearch.h). When
 *      that happens between blink b and blink b + 1, it is the number after the one of blink b.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_TrainerIdSearch_H
#define PokemonAutomation_PokemonBDSP_TrainerIdSearch_H

#include <stddef.h>
#include <stdint.h>
#include <optional>
#include <string>
#include <vector>
#include "Pokemon/Pokemon_Xorshift128.h"
#include "PokemonBDSP_SidSearch.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//
//  What is wanted.
//

//  How many ID No.s there are: 000000 to 999999.
const uint32_t SHOWN_ID_COUNT = 1000000;

//  All six digits the same, such as 777777.
bool is_same_digits(uint32_t shown_id);
//  Six digits in a row, up or down, such as 123456 and 543210. 9 and 0 are not neighbours.
bool is_straight(uint32_t shown_id);
//  The same from back to front, such as 123321.
bool is_palindrome(uint32_t shown_id);
//  One or two different digits, such as 122121.
bool is_two_digits(uint32_t shown_id);

//  Reads ID No.s of six digits each, with anything but letters and digits between them.
//  Returns std::nullopt if there is something else in the text.
std::optional<std::vector<uint32_t>> parse_shown_ids(const std::string& text);

struct TrainerIdWishes{
    std::vector<uint32_t> numbers;
    bool same_digits = false;
    bool straights = false;
    bool palindromes = false;
    bool two_digits = false;
    bool below_1000 = false;
};

class WantedTrainerIds{
public:
    explicit WantedTrainerIds(const TrainerIdWishes& wishes);

    bool wants(uint32_t shown_id) const{ return shown_id < SHOWN_ID_COUNT && m_wanted[shown_id]; }
    //  How many of the 1,000,000 are wanted.
    size_t count() const{ return m_count; }

private:
    std::vector<bool> m_wanted;
    size_t m_count = 0;
};


//
//  When the blinks come.
//

//  Everything that follows from a known state while only Munchlax takes numbers.
//  Blink 0 is the first blink of the watch that gave the state: it takes the first number after
//  the state. So the numbers are counted as SID Finder counts them.
class MunchlaxTimeline{
public:
    explicit MunchlaxTimeline(const Pokemon::Xorshift128State& state);

    //  Seconds from blink 0 to this blink.
    double seconds_at(uint64_t blink);
    //  Seconds from this blink to the next one.
    double gap_after(uint64_t blink);
    //  The ID that the game makes from this number, 0 being the first one after the state.
    BdspTrainerId id_at(uint64_t advance);

private:
    void extend(uint64_t blink);

private:
    Pokemon::Xorshift128 m_rng;
    std::vector<uint32_t> m_numbers;
    std::vector<double> m_seconds;
};


//  Knows which blink was seen last, also when one was missed or seen where there was none.
//  Times are in seconds, of any clock that stays the same.
class MunchlaxTracker{
public:
    explicit MunchlaxTracker(const Pokemon::Xorshift128State& state);

    //  "blinks" are the times of the blinks that gave the state, in order.
    //  Returns false if they do not fit the state.
    bool start(const std::vector<double>& blinks);
    //  "blinks" are the times of the blinks of the last two minutes, in order.
    //  Returns false if the last of them fits nowhere. Then nothing changes.
    bool update(const std::vector<double>& blinks);

    uint64_t last_blink() const{ return m_last_blink; }
    double last_blink_seconds() const{ return m_last_seconds; }

    //  When this blink comes, or came, on the same clock.
    double expected_seconds(uint64_t blink);
    //  Whether too many blinks in a row were not seen.
    bool lost(double now);

    MunchlaxTimeline& timeline(){ return m_timeline; }

private:
    bool match(const std::vector<double>& blinks, uint64_t expected, uint64_t reach);

private:
    MunchlaxTimeline m_timeline;
    uint64_t m_last_blink = 0;
    double m_last_seconds = 0;
};


//
//  The plan.
//

struct TrainerIdPlan{
    //  How many numbers are taken between the blink and the ID by something else than the ID.
    //  This is the correction that the user finds with SID Finder.
    int32_t advances_correction = 0;
    //  How long after a blink the ID is surely made. The next blink has to come later.
    double needed_seconds = 0;
};

struct TrainerIdTarget{
    //  The ID has to be made between this blink and the next one.
    uint64_t blink = 0;
    //  The number that makes it, as SID Finder counts.
    uint64_t advance = 0;
    BdspTrainerId id;
    //  From the blink to the next one.
    double gap_seconds = 0;
};

//  The first target from "first_blink" up to and including "last_blink".
std::optional<TrainerIdTarget> find_trainer_id(
    MunchlaxTimeline& timeline,
    const WantedTrainerIds& wanted, const TrainerIdPlan& plan,
    uint64_t first_blink, uint64_t last_blink
);

//  The correction for the next try, when the last one was aimed at "aimed_advance" with
//  "correction", and SID Finder says that the ID was made at "actual_advance".
int64_t next_advances_correction(
    int64_t correction, uint64_t aimed_advance, int64_t actual_advance
);


//
//  How long it takes.
//

//  The average time between two blinks.
double munchlax_seconds_per_advance();

//  The share of the gaps between two blinks that is at least this long, from 0 to 1.
double munchlax_gap_share(double needed_seconds);

//  The average time to a wanted ID, when each number is a target with this chance, a try costs
//  "seconds_per_try" to start (closing the game, the texts and finding the state), and the game
//  is closed when the nearest target is more than "longest_wait" numbers away.
double average_search_seconds(double chance, uint64_t longest_wait, double seconds_per_try);

//  The "longest_wait" that makes that average the shortest.
uint64_t best_longest_wait(double chance, double seconds_per_try);


}
}
}
#endif
