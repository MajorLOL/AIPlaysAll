/*  AIPlaysAll Pokemon games of the DS: the Pokemon that you want, by the clock
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Diamond, Pearl, Platinum, HeartGold and SoulSilver begin their row of random
 *  numbers when Continue is chosen, from two things: the date and the time of the
 *  DS, and how many pictures it has shown since the game was started (the
 *  "delay"). So whoever sets the clock and presses A on the right moments chooses
 *  the row, and with it the first Pokemon, a gift or a fossil.
 *
 *  That works on every DS and 3DS, without a change to it. A player can press the
 *  buttons to the beeps of the program; with a control board built in
 *  (AIPlaysAll_3DSLink.h) the program presses them.
 *
 *  A tile of its own for the 3DS and DS, with four programs:
 *
 *    - Auto Story: Pokemon Platinum, in a DS emulator (DsStory/).
 *    - Seed Finder: the date, the time and the delay for a Pokemon.
 *    - Timed Start: beeps (or presses) on the right moments. Also for Black,
 *      White and their sequels, and for games of the Game Boy Advance.
 *    - Which Seed Was It: what came instead, from the Coin Toss or from calls to
 *      Professor Elm, and how to correct that.
 *
 *  How the games make the number was read in the community's source of the games
 *  (pret/pokeplatinum and pret/pokeheartgold); no code of it is here.
 *
 *  Experimental: the calculation was checked in the tests, nothing was tried on a
 *  DS.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonDS_H
#define PokemonAutomation_AIPlaysAll_PokemonDS_H

#include <stdint.h>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Panels/PanelList.h"
#include "AIPlaysAll_PokemonXdEevee.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonDS{


extern const char* const LIST_NAME;

class PokemonDSList : public PanelListDescriptor{
public:
    PokemonDSList();

protected:
    virtual std::vector<PanelEntry> make_panels() const override;
};

//  How many programs the list has (for the test).
size_t program_count();


//  Pictures a second: of a DS, and of a game of the Game Boy Advance on a DS and
//  on a Game Boy Advance.
constexpr double DS_RATE = 33513982. / (355 * 263 * 6);
constexpr double GBA_ON_DS_RATE = 33513982. / 2 / 280896;
constexpr double GBA_RATE = 16777216. / 280896;


struct ClockTime{
    int year = 2009;
    int month = 1;
    int day = 1;
    int hour = 0;
    int minute = 0;
    int second = 0;

    //  As it is typed: "2009-06-20 14:35:41".
    std::string to_str() const;
    static std::optional<ClockTime> parse(const std::string& text);
    //  The same, this many seconds later (or earlier). Only within the day.
    std::optional<ClockTime> later(int seconds) const;
};

//  The number that the row begins with.
uint32_t seed_at(const ClockTime& time, uint32_t delay);
//  The step to the next number.
uint32_t next_state(uint32_t state);


struct DsPokemon{
    uint32_t pid = 0;
    int nature = 0;         //  0 to 24, see xd_nature_names().
    XdStats ivs{};          //  HP, Attack, Defense, Sp. Atk, Sp. Def, Speed.
};
//  A Pokemon that is given, after "advances" numbers were used.
DsPokemon pokemon_at(uint32_t seed, uint32_t advances);
bool is_shiny(uint32_t pid, uint16_t tid, uint16_t sid);


struct Wish{
    std::optional<std::pair<uint16_t, uint16_t>> shiny;     //  TID and SID.
    int nature = -1;                                        //  -1: any.
    XdStats least_ivs{};
    int year = 2009;
    uint32_t least_delay = 600;
    uint32_t most_delay = 1000;
    uint32_t most_advances = 50;
};
struct Found{
    uint32_t seed = 0;
    uint32_t delay = 0;
    uint32_t advances = 0;
    ClockTime time;
    DsPokemon pokemon;
};
//  Up to "count" of them, the fewest advances first.
std::vector<Found> find_seeds(const Wish& wish, size_t count);


//  The Coin Toss of the Poketch: H for heads and T for tails.
std::string coin_tosses(uint32_t seed, size_t count);
//  What Professor Elm says on the phone after the first "skip" numbers: E
//  (evolution), K (Kanto) or P (Pokerus, only when he told about it before).
std::string elm_calls(uint32_t seed, size_t skip, size_t count, bool pokerus);

struct Hit{
    int seconds_off = 0;
    int delay_off = 0;
    uint32_t seed = 0;
    size_t skipped = 0;     //  Numbers that the game used before the first call.
};
//  Which seeds around the one that was meant fit what was seen, the closest first.
//  "seen": letters H and T, or E, K and P. Others are left out.
std::vector<Hit> find_hits(
    const ClockTime& time, uint32_t delay, int seconds_around, int delay_around, const std::string& seen, bool pokerus
);


//  When to press, in seconds since the clock of the DS was started.
struct Plan{
    int minutes_before = 0;     //  The clock is set to this many minutes before the time that is meant.
    double start = 0;           //  The game is started,
    double press = 0;           //  and A on Continue (0: not timed).
};
//  "delay": pictures between the start and Continue, 0 for a game that only looks
//  at the clock when it starts (Black and White). "correction": milliseconds.
Plan make_plan(int second, uint32_t delay, double correction_ms, double least_seconds);

//  "6 START, 8.5 A": buttons and when to press them. Empty when it is not that.
struct TimedButton{
    double at;
    std::string button;
};
std::optional<std::vector<TimedButton>> parse_buttons(const std::string& text);


void add_tests_PokemonDS(UnitTestDatabase& database);


}
}
}
#endif
