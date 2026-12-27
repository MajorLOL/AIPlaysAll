/*  RSE RNG Core
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: the random numbers of Ruby, Sapphire and Emerald, only calculated (no
 *  screen, no controller). The order in which the games use them comes from
 *  the decompiled games (pret/pokeemerald and pret/pokeruby), written anew here.
 *
 *  Words:
 *   - state: the 32 bits of the generator. Random() steps it once and gives its high half.
 *   - advance n: the state after n steps from the seed. "The Pokemon at advance n" is made of
 *     the numbers n+1, n+2, ... So advance 0 is the seed itself, as in the usual tools.
 *   - picture: 1/59.7275 of a second. The games step the generator once per picture, and
 *     twice in a battle. Everything else that uses a number comes on top of that.
 *
 *  Emerald starts at seed 0 after every reset. Ruby and Sapphire take the minutes of the
 *  cartridge's clock: a new seed every minute, and 05A0 for ever with a dry battery.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_RngCore_H
#define PokemonAutomation_PokemonRSE_RngCore_H

#include <stdint.h>
#include <optional>
#include <string>
#include <vector>
#include "Pokemon/Pokemon_AdvRng.h"
#include "PokemonRSE_RngData.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


enum class RseGame{
    RUBY,
    SAPPHIRE,
    EMERALD,
};


////////////////////////////////////////////////////////////////////////////////////////////
//  The generator.

//  One step: state * 0x41C64E6D + 0x6073.
constexpr uint32_t rng_next(uint32_t state){
    return state * 0x41c64e6d + 0x6073;
}
constexpr uint32_t rng_previous(uint32_t state){
    return state * 0xeeb9eb65 + 0x0a3561a1;
}
//  What Random() returned when it left the generator in "state".
constexpr uint16_t rng_output(uint32_t state){
    return static_cast<uint16_t>(state >> 16);
}

//  "advances" steps on, in at most 32 multiplications. A distance below zero goes back.
uint32_t rng_skip(uint32_t state, int64_t advances);
inline uint32_t rng_state(uint16_t seed, uint64_t advances){
    return rng_skip(seed, static_cast<int64_t>(advances & 0xffffffff));
}
//  How many steps take "from" to "to". The generator visits every state once before it starts
//  over, so there is always exactly one answer.
uint32_t rng_distance(uint32_t from, uint32_t to);

//  Takes numbers the way the games do.
class RngStream{
public:
    explicit RngStream(uint32_t state) : m_state(state) {}

    //  Random()
    uint16_t next(){
        m_state = rng_next(m_state);
        m_used++;
        return rng_output(m_state);
    }
    //  Random32(): the low half comes first.
    uint32_t next32(){
        const uint32_t low = next();
        const uint32_t high = next();
        return low | (high << 16);
    }
    void skip(uint32_t numbers){
        m_state = rng_skip(m_state, numbers);
        m_used += numbers;
    }
    uint32_t state() const{ return m_state; }
    //  Numbers taken so far.
    uint32_t used() const{ return m_used; }

private:
    uint32_t m_state;
    uint32_t m_used = 0;
};


////////////////////////////////////////////////////////////////////////////////////////////
//  The starting seed.

inline constexpr uint16_t EMERALD_SEED = 0x0000;
//  Ruby and Sapphire with a dry battery: the clock always says 1 January 2000, 0:00.
inline constexpr uint16_t DRY_BATTERY_SEED = 0x05a0;

//  Ruby and Sapphire with a working clock. "days": 1 = 1 January 2000 of the cartridge's clock.
uint16_t clock_seed(uint32_t days, uint8_t hour, uint8_t minute);


////////////////////////////////////////////////////////////////////////////////////////////
//  Pictures and time.

inline constexpr double PICTURES_PER_SECOND = 16777216. / 280896.;  //  59.7275
inline constexpr double MILLISECONDS_PER_PICTURE = 1000. / PICTURES_PER_SECOND;

inline constexpr double pictures_to_ms(double pictures){ return pictures * MILLISECONDS_PER_PICTURE; }
inline constexpr double ms_to_pictures(double ms){ return ms / MILLISECONDS_PER_PICTURE; }

//  The numbers that loading a save uses on top of one per picture.
//  Emerald: 3 for the new place and the key of the save in memory, and 1 for the TV programs once they run
//  (some way into the story; again on every map that is entered later).
//  Ruby and Sapphire: only that 1.
uint32_t load_save_advances(RseGame game, bool tv_programs);


////////////////////////////////////////////////////////////////////////////////////////////
//  Pokemon from the generator.

//  A starter, a gift or a Pokemon that waits in the field ("Method 1"): two numbers for the PID, two for the
//  IVs. "state" is the state right before the first of them.
Pokemon::AdvPokemonResult method1_pokemon(uint32_t state);

//  PID and trainer give a number from 0 to 65535: below 8 is shiny, and 0 shows squares in later games.
constexpr uint16_t shiny_value(uint32_t pid, uint16_t tid, uint16_t sid){
    return static_cast<uint16_t>((pid >> 16) ^ (pid & 0xffff) ^ tid ^ sid);
}
constexpr bool is_shiny(uint32_t pid, uint16_t tid, uint16_t sid){
    return shiny_value(pid, tid, sid) < 8;
}
Pokemon::AdvShinyType shiny_type(uint32_t pid, uint16_t tid, uint16_t sid);

//  The roaming Latias or Latios: made like a gift, but Ruby and Sapphire only keep the HP and three bits of the
//  Attack. The other IVs are 0 when it is met. Emerald keeps all of them.
Pokemon::AdvPokemonResult roamer_pokemon(uint32_t state, RseGame game);


////////////////////////////////////////////////////////////////////////////////////////////
//  Wild Pokemon.

using WildKind = RngData::Kind;

struct WildSlot{
    std::string species;
    uint8_t min_level;
    uint8_t max_level;
};
struct WildPlace{
    std::string name;
    WildKind kind;
    //  Rock Smash: how often something comes out (out of 180).
    uint8_t rate;
    std::vector<WildSlot> slots;
};
//  Every place where a wild Pokemon can be met this way, by name.
std::vector<WildPlace> wild_places(RseGame game, WildKind kind);

//  The slot that the first number picks.
uint8_t wild_slot(WildKind kind, uint16_t number);

//  Making a wild Pokemon takes long, and once per picture the game stops to step the generator. Where that falls
//  is the "method": H1 nowhere, H2 between the PID and the IVs, H4 between the two numbers for the IVs. The
//  PID, and so nature and shiny, is the same for all three.
enum class WildMethod{
    H1,
    H2,
    H4,
};
//  The one that players see most: H2 in Emerald, where the first Pokemon's ability is looked up first, and H1 in
//  Ruby and Sapphire. (Emerald with an Egg in the first place: H1.)
WildMethod usual_method(RseGame game);

struct WildPokemon{
    //  Rock Smash: nothing may come out of the rock. The rest is empty then.
    bool appears = false;
    uint8_t slot = 0;
    uint8_t level = 0;
    Pokemon::AdvPokemonResult pokemon{};
    //  PIDs thrown away because of their nature. From about 100 on in Emerald and 220 in Ruby and Sapphire the game
    //  stops in the middle of this, and another Pokemon comes than the one calculated.
    uint32_t rejected_pids = 0;
    //  The state after the last number.
    uint32_t end_state = 0;
};
//  The order: slot, level, nature, PIDs until one has that nature, IVs. Rock Smash first draws whether anything
//  comes. "synchronize" (Emerald only): the nature of a first Pokemon with that ability, tried in half of the cases.
WildPokemon wild_pokemon(
    uint32_t state, const WildPlace& place, WildMethod method,
    std::optional<Pokemon::AdvNature> synchronize = std::nullopt
);
//  Above this many rejected PIDs a target is not to be trusted.
uint32_t max_rejected_pids(RseGame game);


//  What a wild Pokemon holds. Drawn when the battle starts, a fixed number of steps after the Pokemon was made
//  as long as the place, the species and the first Pokemon of the party are the same.
enum class HeldItem{
    NONE,
    COMMON,
    RARE,
};
struct SpeciesFacts{
    uint8_t catch_rate;
    bool water_or_bug;
    std::string common_item;
    std::string rare_item;
};
//  Null for a species that these games never let you meet.
const SpeciesFacts* species_facts(const std::string& slug);
//  "delay": how many steps after "end_state" the number for the item comes.
HeldItem held_item(uint32_t end_state, uint32_t delay, const SpeciesFacts& species);


////////////////////////////////////////////////////////////////////////////////////////////
//  Searching.

struct RngFilters{
    //  With the IDs of the player.
    bool shiny = false;
    uint16_t tid = 0;
    uint16_t sid = 0;
    //  Empty: any.
    std::vector<Pokemon::AdvNature> natures;
    Pokemon::AdvGender gender = Pokemon::AdvGender::Any;
    Pokemon::AdvAbility ability = Pokemon::AdvAbility::Any;
    Pokemon::AdvIVs min_ivs;
    //  Only for wild ones. Empty: any.
    std::string species;
    HeldItem item = HeldItem::NONE;     //  NONE: it does not matter.
    uint32_t item_delay = 0;
};
bool passes(const Pokemon::AdvPokemonResult& pokemon, const RngFilters& filters, int16_t gender_threshold);

struct RngTarget{
    uint32_t advance = 0;
    Pokemon::AdvPokemonResult pokemon{};
    //  Only for wild ones.
    uint8_t slot = 0;
    uint8_t level = 0;
    uint32_t rejected_pids = 0;
    HeldItem item = HeldItem::NONE;
};

//  The first "max_results" that pass, from "min_advance" to "max_advance".
std::vector<RngTarget> search_method1(
    uint16_t seed, const RngFilters& filters, int16_t gender_threshold,
    uint32_t min_advance, uint32_t max_advance, size_t max_results
);
//  "gender_threshold" is that of the species in the filters. Leaves out the targets with too many rejected PIDs.
std::vector<RngTarget> search_wild(
    RseGame game, uint16_t seed, const WildPlace& place, WildMethod method,
    std::optional<Pokemon::AdvNature> synchronize,
    const RngFilters& filters, int16_t gender_threshold,
    uint32_t min_advance, uint32_t max_advance, size_t max_results
);


//  The other way round: whether what was read from the screen fits a calculated Pokemon. An IV range that is not
//  known (-1) fits everything.
bool fits_reading(
    const Pokemon::AdvPokemonResult& pokemon, const Pokemon::AdvRngFilters& reading, int16_t gender_threshold
);
//  The same for a wild one, with its species and level, for any of the three methods. An empty species and level 0
//  fit everything.
bool fits_wild_reading(
    uint32_t state, const WildPlace& place, std::optional<Pokemon::AdvNature> synchronize,
    const Pokemon::AdvRngFilters& reading, int16_t gender_threshold
);


////////////////////////////////////////////////////////////////////////////////////////////
//  Catching.

enum class Ball{
    POKE,
    GREAT,
    ULTRA,
    MASTER,
    NET,
    NEST,
    DIVE,
    REPEAT,
    TIMER,
    LUXURY,
    PREMIER,
};
//  The number that each of the four draws has to stay below. "hp" and "max_hp": 1 and 1 for a Pokemon that was not hurt.
//  65,536: caught without a draw.
uint32_t catch_threshold(
    const SpeciesFacts& species, uint8_t level, Ball ball,
    uint32_t hp = 1, uint32_t max_hp = 1, bool underwater = false, bool caught_before = false, uint32_t turn = 0
);
//  How often the ball shakes when the first of the draws is the next number: 0 to 3, and 4 = caught.
int ball_shakes(uint32_t state, uint32_t threshold);
//  The chance to be caught at any moment.
double catch_chance(uint32_t threshold);




}
}
}
#endif
