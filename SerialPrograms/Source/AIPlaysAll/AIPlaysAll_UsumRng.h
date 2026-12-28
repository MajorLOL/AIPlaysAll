/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: the random numbers of the game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  When the game starts it takes a seed, and from it comes one long row of random
 *  numbers. Everybody on the screen who can blink takes numbers from it, thirty
 *  times a second. So whoever knows the seed knows the whole row, and at which
 *  moment the press of A at a Pokemon makes it shiny. The trainer ID of a new game
 *  comes out of the same row.
 *
 *  How the games do it was found by the people of the Pokemon RNG community. The
 *  calculation here was ported from 3DSRNGTool by wwwwwwzx (MIT, see CREDITS.md),
 *  and the tests compare it with what that program answers. New here is the
 *  Follower: it finds out by itself, from a few readings of a game that runs, who
 *  blinks when.
 *
 *  Nothing in this file knows a 3DS, a window or Qt.
 *
 *  Experimental: not tried on a 3DS yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_UsumRng_H
#define PokemonAutomation_AIPlaysAll_UsumRng_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumRng{


//  ---- The row of numbers

//  SFMT-19937, as the game uses it: 64 bits at a time. The numbers are kept, so
//  that going back costs nothing.
class Numbers{
public:
    explicit Numbers(uint32_t seed);

    uint32_t seed() const{ return m_seed; }

    //  The number at this place in the row (the first is 0).
    uint64_t at(size_t advance){
        while (advance >= m_numbers.size()){
            refill();
        }
        return m_numbers[advance];
    }

    //  The generator makes its numbers 312 at a time ("a block"). The last four
    //  words of a block, by which a block in the memory of the 3DS is recognized.
    //  Block 0 is what the seed leaves, before the first number.
    using BlockEnd = std::array<uint32_t, 4>;
    static constexpr size_t BLOCK = 312;
    const BlockEnd& block_end(size_t block);

private:
    void refill();

private:
    uint32_t m_seed;
    std::array<uint32_t, 624> m_state;
    std::vector<uint64_t> m_numbers;
    std::vector<BlockEnd> m_ends;
};


//  Where the generator stands, from its state in the memory of the 3DS: the last
//  four words of the block, and the index in it (0 to 624). std::nullopt: these
//  are not of this seed (within "most" advances).
std::optional<size_t> advance_of_state(Numbers& numbers, const Numbers::BlockEnd& end, uint32_t index, size_t from, size_t most);


//  ---- Who blinks

//  The player and the others on the screen ("models"). Each of them takes a
//  number at every tick, except while it blinks.
constexpr size_t MOST_MODELS = 12;
constexpr double TICKS_A_SECOND = 59.8261 / 2;
constexpr double TICK_MS = 1000 / TICKS_A_SECOND;

struct Models{
    size_t count = 1;
    //  0 or 1: the eyes are open. Below 0, and above 1: a blink, counted down.
    std::array<int, MOST_MODELS> wait{};
    //  A player who may walk stretches now and then ("fidget"), which takes two
    //  numbers. In this many ticks, -1 for never.
    int fidget = -1;
    bool boy = true;
};

//  One tick: gives the place in the row after it.
size_t tick(Numbers& numbers, size_t advance, Models& models);


//  ---- The Pokemon

enum class Version{ BOTH, ULTRA_SUN, ULTRA_MOON };

struct Encounter{
    const char* name;
    uint16_t species;
    Version version;
    uint8_t level;
    //  Handed over, instead of a battle.
    bool gift;
    //  Others on the screen, besides the player.
    uint8_t others;
    //  From the press of A until the Pokemon is made, in pictures (60 a second),
    //  and what happens on the screen meanwhile (the numbers of 3DSRNGTool).
    int16_t delay;
    uint8_t delay_type;
    //  Three IVs are always 31.
    bool three_ivs;
    //  1 or 2, 0: one of the two at random.
    uint8_t ability;
    //  0: none, 1: male, 2: female. Above 15: random, that many of 252 are female.
    uint8_t gender;
    //  The player can walk at the last moment, so the stretching counts.
    bool can_walk;
};

//  All that can be shiny, and that these programs know the timing of.
const std::vector<Encounter>& encounters();
const Encounter* find_encounter(const std::string& name);


struct Trainer{
    //  (TID ^ SID) / 16, and what is left.
    uint16_t tsv = 0;
    uint8_t trv = 0;
    bool shiny_charm = false;
    //  The nature of a Pokemon with Synchronize at the front, -1 for none.
    int synchronize = -1;
};

struct Pokemon{
    uint32_t ec = 0;
    uint32_t pid = 0;
    bool shiny = false;
    //  HP, Attack, Defense, Sp. Atk, Sp. Def, Speed.
    std::array<uint8_t, 6> ivs{};
    uint8_t ability = 1;
    uint8_t nature = 0;
    uint8_t gender = 0;
};
const char* nature_name(size_t nature);

//  The Pokemon that comes when A is pressed at this place in the row. "correction":
//  ticks that the delay is longer than in the list (to find out why another one
//  came).
Pokemon pokemon_at(
    const Encounter& encounter, const Trainer& trainer,
    Numbers& numbers, size_t advance, const Models& models, int correction = 0
);


//  A moment to press A.
struct Moment{
    //  Ticks after the start.
    int64_t tick = 0;
    size_t advance = 0;
    Pokemon pokemon;
    //  The same shiny also comes this many ticks later (0: only at this tick).
    int more_ticks = 0;
};

//  The shinies from "from" to "to" ticks after the start, at most "most" of them.
//  "nature": only this one, -1 for any.
std::vector<Moment> find_shinies(
    const Encounter& encounter, const Trainer& trainer,
    Numbers& numbers, size_t advance, Models models,
    int64_t from, int64_t to, size_t most, int nature = -1
);

//  Which one to go for: soon, but one that stays for more than one tick is worth
//  a longer wait. An index, -1 for an empty list.
int best_moment(const std::vector<Moment>& moments, int64_t now);


//  ---- The trainer ID

struct TrainerId{
    uint16_t tid = 0;
    uint16_t sid = 0;
    uint16_t tsv = 0;
    uint8_t trv = 0;
    //  The six digits on the trainer card.
    uint32_t shown = 0;
};
TrainerId trainer_id(uint32_t both);
TrainerId trainer_id_of_number(uint64_t number);
std::string shown_id(uint32_t shown);

//  "123456", or with a star for any digit: "7777**".
bool id_pattern_valid(const std::string& pattern);
bool id_fits(const std::string& pattern, uint32_t shown);


//  ---- Following a game that runs

//  Gets readings of the place in the row while the game runs, and finds out how
//  many are blinking and when each does. From then on every tick is known.
//
//  It goes on by itself when something happened that it cannot know (a menu, a
//  talk): then it is LOOKING again for some seconds.
class Follower{
public:
    //  "boy": the player, who stretches in another way than a girl does.
    Follower(Numbers& numbers, bool boy);

    //  Forgets everything (after a reset).
    void restart();

    //  "ms": when it was read, on any clock that goes on.
    void read(double ms, size_t advance);

    //  It is known who blinks when.
    bool known() const{ return m_known; }

    //  Raised when what is known has changed: a moment that was found before may
    //  not be right any more.
    uint64_t changes() const{ return m_changes; }

    //  While it is known:
    size_t models() const;
    //  A stretch of the player was seen.
    bool fidgets() const;
    //  Everything up to this tick is sure, but not further than "horizon". A player
    //  who may walk stretches every 13 to 17 seconds, and until that was seen
    //  nothing after it can be sure. "standing_still": nobody stretches here (a
    //  menu or a talk is open).
    int64_t sure_until(int64_t horizon, bool standing_still);

    //  The tick at this time, and the time in the middle of a tick.
    int64_t tick_at(double ms) const;
    double middle_of(int64_t tick) const;
    //  The place in the row at a tick, and who blinks then.
    size_t advance_at(int64_t tick);
    Models models_at(int64_t tick);

private:
    struct Step{
        size_t advance;
        Models models;
    };
    struct Seen{
        double ms;
        size_t advance;
    };
    //  One idea of what happens on the screen.
    struct Guess{
        int64_t base = 0;           //  the tick of the first step
        std::vector<Step> steps;    //  one a tick
        bool fidgets = false;       //  a stretch was seen, so the next one is known
        size_t fits = 0;
        size_t misses = 0;
        size_t misses_in_a_row = 0;
        double cost = 0;            //  how far the readings were from it
        double first_ms = 0;
        double last_ms = 0;
        //  When tick 0 was, from the latest readings that fit.
        std::vector<double> starts;
        double start = 0;
        int64_t last_fit = 0;
        int64_t next_try = 0;

        size_t count() const{ return steps.front().models.count; }
        double average() const{ return cost / (double)(fits + misses + 1); }
    };

    const Step& step_at(Guess& guess, int64_t tick) const;
    void extend_to_advance(Guess& guess, size_t advance) const;
    void look(Guess& guess, const Seen& seen) const;
    void first_guesses(size_t count, size_t from);
    bool runs_ahead(const Guess& guess) const;
    void add_stretched(std::vector<Guess>& guesses, Guess& known) const;
    bool good_enough(const Guess& guess) const;
    //  The first tick at which another idea says something else (at most "until").
    int64_t same_until(Guess& guess, Guess& other, int64_t from, int64_t until) const;
    void find_the_one();
    void keep_the_best();

private:
    Numbers& m_numbers;
    const bool m_boy;
    bool m_known = false;
    uint64_t m_changes = 0;
    std::vector<Seen> m_seen;
    //  While it is known the first is the best, and the others say the same for now.
    std::vector<Guess> m_guesses;
};


}
}
}
#endif
