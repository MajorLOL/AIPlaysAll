/*  LGPE Hidden Item RNG
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Pokemon Let's Go, Pikachu! and Eevee!: when does a hidden item of Cerulean
 *  Cave become a Master Ball. What there is to calculate, without a controller
 *  and without a picture, so that it can be tested (add_tests_HiddenItemRNG());
 *  the program is PokemonLGPE_HiddenItemRNG_Program.
 *
 *  The game rolls the item of such a spot when it is picked up: a number from 0
 *  to 300, of which one is the Master Ball. The numbers come from a
 *  Xoroshiro128+ that starts anew with the game: one half of its state is
 *  random, the other half is always the same. A partner that is asleep shows
 *  that generator: each time "Play with Pikachu/Eevee" is opened, the game says
 *  one of two texts about its sleep, and which one is the last bit of a number.
 *  Some 70 of those texts give the 64 bits that are not known. From then on
 *  every number to come is known, and the item can wait for the right one.
 *
 *  Facts from (CREDITS.md; no code taken): e52301147's article of October 2024,
 *  and the research of Lincoln-LM and Anubis.
 *
 */

#ifndef PokemonAutomation_PokemonLGPE_HiddenItemRNG_H
#define PokemonAutomation_PokemonLGPE_HiddenItemRNG_H

#include <stddef.h>
#include <stdint.h>
#include <functional>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Pokemon/Pokemon_Xoroshiro128Plus.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{

using Pokemon::Xoroshiro128Plus;
using Pokemon::Xoroshiro128PlusState;


//  The half of the generator that every start of the game has in common.
constexpr uint64_t RNG_FIXED_HALF = 0x82A2B175229D6A5Bull;

//  One text about the sleep of the partner: a number below 121 (for something
//  else), and then the bit of the text. True: "sleeping peacefully"
//  (Japanese: gussuri), false: "deep sleep" (bakusui).
bool next_sleep_text(Xoroshiro128Plus& rng);

//  The items of the balls in Cerulean Cave, by the number of the game.
constexpr uint64_t ITEM_ROLLS = 301;
constexpr uint64_t MASTER_BALL_ROLL = 275;
//  "Poke Ball", "Great Ball", "Ultra Ball", "Master Ball" or "10 Ultra Balls".
const char* item_of_roll(uint64_t roll);
//  What the item is when "lead" numbers are used up before the game rolls it.
const char* item_after(Xoroshiro128Plus rng, uint64_t lead);


//
//  The state of the generator, from the texts
//

struct TextSearchOptions{
    //  The numbers that the game may have used up before the first text.
    uint32_t max_start = 0;
    //  Gives up after about this many steps of the search (each less than half
    //  a microsecond).
    uint64_t max_steps = 3000000;
    //  Asked now and then: true stops the search.
    std::function<bool()> stop;
};
struct TextSearchResult{
    //  The states that give exactly these texts, as they are after the last
    //  text. One: that is it. More: more texts are needed.
    std::vector<Xoroshiro128PlusState> after;
    uint64_t steps = 0;
};

//  The texts that are needed at least: 64 bits, and some to be sure.
constexpr size_t MIN_TEXTS = 72;

//  Which starts of the game give these texts. (Each number below 121 takes the
//  game a second try 7 times in 128. That is what there is to search for: where
//  those were. Between two of them every text is a sum of the 64 bits.)
TextSearchResult find_state(const std::vector<bool>& texts, const TextSearchOptions& options);


//
//  Until the Master Ball
//

//  When only texts are read from here on, one after the other: after which of
//  them the item is a Master Ball.
struct WalkPlan{
    bool found = false;
    //  The texts to read, and the numbers that they use up.
    uint64_t texts = 0;
    uint64_t advances = 0;
};
WalkPlan plan_walk(Xoroshiro128Plus rng, uint64_t lead, uint64_t max_advances);

//  How many numbers from here the next Master Ball is, texts or not.
//  max_advances: none before that.
uint64_t next_master_ball(Xoroshiro128Plus rng, uint64_t lead, uint64_t max_advances);


struct HiddenItemOptions{
    //  The numbers that are used up from the last text until the item is rolled
    //  (closing the menus, and pressing A in front of it).
    uint64_t lead = 2;
    //  Set the date a day ahead when it is far.
    bool skip_days = true;
    //  "Far": more numbers than this.
    uint64_t max_walk = 260;
    //  The most days in a row, without reading in between.
    uint32_t max_days = 10;
};

//  Setting the date a day ahead uses 129 to 134 numbers.
constexpr uint64_t NUMBERS_PER_DAY = 134;

//  Decides what to do next. It knows the state of the generator at one moment,
//  and how many numbers the game may have used since: all those places are kept
//  that agree with the texts that are read.
class HiddenItemHunt{
public:
    enum class Action{
        READ,       //  Open the menu of the partner, read the text, close it.
        SKIP_DAYS,  //  Set the date of the console a day ahead, days() times.
        PICK_UP,    //  Close the menus and press A in front of the item.
        LOST,       //  No place agrees with the texts.
    };

    //  "known": a state that the generator had. "max_used": the numbers that
    //  the game may have used since; 0: it is the state of now.
    HiddenItemHunt(
        const HiddenItemOptions& options,
        const Xoroshiro128PlusState& known, uint64_t max_used
    );

    Action next() const;

    //  What came of it.
    void read(bool text);
    void skipped_days(uint32_t days);
    //  Looks again from the last state that was sure: "wider" after LOST, four
    //  times as far. Not wider after a text that could not be read, which only
    //  used a few numbers. False: that is too far.
    bool look_again(bool wider);
    //  From here on only texts: the days do not count for the game.
    void stop_skipping(){ m_options.skip_days = false; }
    //  How far is looked now.
    uint64_t range() const{ return m_range; }
    static constexpr uint64_t MAX_RANGE = 5000000;

    //  The place is known.
    bool sure() const;
    size_t places() const{ return m_places.size(); }
    //  The texts since the place was not known.
    size_t texts() const{ return m_texts; }
    //  The state of now. Only when sure().
    Xoroshiro128PlusState state() const;
    //  From here on. Only when sure().
    WalkPlan plan() const;
    //  For SKIP_DAYS: as many as fit before the Master Ball, with room for the
    //  texts that find the place again.
    uint32_t days() const;
    //  The numbers used since the place was not known. Only when sure().
    uint64_t used() const;

private:
    void start(const Xoroshiro128PlusState& known, uint64_t max_used);

private:
    struct Place{
        uint64_t advances;
        Xoroshiro128Plus rng;
    };

    HiddenItemOptions m_options;
    //  The last state that was sure, before the places.
    Xoroshiro128PlusState m_known;
    std::vector<Place> m_places;
    uint64_t m_range = 0;
    size_t m_since_known = 0;
    size_t m_texts = 0;
    size_t m_needed = 0;
};


//
//  The two texts, as they are read
//

//  Tells the two texts apart without knowing the language: they are the only
//  two that come. The first text that is read gets a kind, and the first that
//  is not like it the other one.
class SleepTextSorter{
public:
    enum class Kind{
        FIRST,
        SECOND,
        OTHER,      //  Like neither: something else is on the screen.
        NONE,       //  No text.
    };
    Kind add(const std::string& text);

    //  Which kind is "sleeping peacefully", when the words say so (English and
    //  Japanese are known): 1: the first one, 0: the second one, -1: not known.
    int first_is_peaceful() const;
    bool both_seen() const{ return !m_second.empty(); }
    const std::string& first() const{ return m_first; }
    const std::string& second() const{ return m_second; }

private:
    //  From this likeness on a text is the first one again, as long as the
    //  second one was not seen; below ANY of both it is neither.
    static constexpr double SAME = 0.8;
    static constexpr double ANY = 0.55;

    std::string m_first;
    std::string m_second;
};

//  How alike two texts are, 0 to 1. Capitals, spaces and marks do not count.
double text_likeness(const std::string& first, const std::string& second);


//  The state as text, for the option that keeps it ("0123...-4567..."), and
//  back. False: that is not one.
std::string state_to_text(const Xoroshiro128PlusState& state);
bool state_from_text(const std::string& text, Xoroshiro128PlusState& state);


void add_tests_HiddenItemRNG(UnitTestDatabase& database);


}
}
}
#endif
