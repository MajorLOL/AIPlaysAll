/*  AIPlaysAll Legends: Arceus: the coming spawns of a spot
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A spot of Legends: Arceus where wild Pokemon appear keeps one 64-bit
 *  number, its group seed. Everything that will appear there follows from it:
 *
 *  - Xoroshiro128+ with the group seed (the second word is always
 *    0x82A2B175229D6A5B) gives two numbers for each Pokemon that appears: the
 *    seed of its slot, and one for the move of an alpha. The number after
 *    the last Pokemon is the next group seed. So how many leave at a time
 *    changes what comes: that is the "path".
 *  - The seed of the slot gives a number that picks the kind of Pokemon by
 *    weight (100 to 1 for the alpha in a mass outbreak), and the seed of the
 *    Pokemon itself.
 *  - The seed of the Pokemon gives, in this order: the EC, a made-up trainer
 *    ID, the PID (again for each shiny roll, until one is shiny), the IVs that
 *    are always 31, the other IVs, the ability, the gender (only when there
 *    are two), the nature, the height (0 to 255 as the sum of 0-128 and 0-127)
 *    and the weight. An alpha has no roll for these last two: both are 255.
 *
 *  These are facts of the game, described by the tools PermuteMMO
 *  (https://github.com/kwsch/PermuteMMO), PLA-Live-Map
 *  (https://github.com/Lincoln-LM/PLA-Live-Map) and ParLiAment
 *  (https://github.com/LegoFigure11/ParLiAment). Those are GPL-3.0: nothing of
 *  their code is used here, this is written new from the facts.
 *
 *  The group seed is not shown in the game. It takes a modded Switch
 *  (AIPlaysAll_LAMemory.h) or another tool to know it.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_LASpawns_H
#define PokemonAutomation_AIPlaysAll_LASpawns_H

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace LegendsArceus{


//  ---- One Pokemon

struct SpawnedPokemon{
    uint64_t seed = 0;
    size_t slot = 0;            //  which of the slots, from 0
    bool alpha = false;
    bool shiny = false;
    uint8_t rolls = 0;          //  PIDs that were rolled
    uint32_t ec = 0;
    uint32_t pid = 0;           //  as rolled: the game changes the upper half of a shiny's
    int ivs[6] = {};            //  HP, Atk, Def, SpA, SpD, Spe
    int nature = 0;             //  0 to 24, the usual order
    uint8_t height = 0;         //  0 (smallest) to 255
    uint8_t weight = 0;
};

//  What the seed of a Pokemon makes. "max_rolls" 0: it can't be shiny (one PID
//  all the same). "gender_roll": the species has two genders.
SpawnedPokemon make_spawned(uint64_t seed, uint8_t max_rolls, int guaranteed_ivs, bool gender_roll, bool alpha);

//  "XXXS" (0) to "XXXL" (255): the classes of the games after this one.
const char* size_class(uint8_t height);
const char* nature_name(int nature);


//  ---- What appears in a spot

struct SpawnSlot{
    float weight = 0;
    bool alpha = false;
};
//  "100 1a": the weights in the order of the game's table, "a" for an alpha.
bool parse_slots(const std::string& text, std::vector<SpawnSlot>& table);

struct SpawnRules{
    std::vector<SpawnSlot> table;
    uint8_t max_rolls = 1;      //  shiny rolls; 0: can't be shiny
    //  Of a Pokemon that is no alpha: 0 for most, 3 for a legendary and for the
    //  second wave of a massive mass outbreak. Alphas then have 3 and 4.
    int guaranteed_ivs = 0;
    bool gender_roll = true;
    size_t at_once = 4;         //  Pokemon there at the same time
    size_t total = 0;           //  Pokemon until it is over (10 to 15 in an outbreak); 0: no end
};

int guaranteed_ivs_of(const SpawnRules& rules, bool alpha);

struct SpawnBatch{
    std::vector<SpawnedPokemon> pokemon;
    uint64_t next_group_seed = 0;
};
SpawnBatch spawn_batch(uint64_t group_seed, size_t count, const SpawnRules& rules);


//  ---- The search

struct IvRange{
    int min = 0;
    int max = 31;
};
//  "x 0 x x x 0-5": one per stat (HP Atk Def SpA SpD Spe), x for any. Empty is
//  all of them any.
bool parse_iv_ranges(const std::string& text, IvRange ranges[6]);

struct SpawnFilter{
    bool shiny = false;
    bool alpha = false;
    uint8_t min_height = 0;
    uint8_t max_height = 255;
    IvRange ivs[6];

    bool matches(const SpawnedPokemon& pokemon) const;
};

struct SpawnFind{
    //  How many to remove each time (defeat, catch or scare off), before
    //  this one appears. Empty: it is among the first ones. The last step is
    //  the fewest: with more removed it comes too.
    std::vector<uint8_t> path;
    size_t index = 0;           //  which of the ones that appear then, from 1
    SpawnedPokemon pokemon;
};
struct SpawnSearchResult{
    std::vector<SpawnFind> finds;   //  the shortest path first
    size_t paths = 0;               //  looked at
    bool complete = true;           //  false: stopped at a limit
};
//  All paths of at most "max_steps" steps. Stops after "max_finds" finds or
//  "max_paths" paths.
SpawnSearchResult search_spawns(
    uint64_t group_seed, const SpawnRules& rules, const SpawnFilter& filter,
    size_t max_steps, size_t max_finds, size_t max_paths
);

//  "at the start", "remove 2, 1, 4".
std::string path_text(const std::vector<uint8_t>& path);

//  "0xB2C0..." or with a letter A to F: hex. Only digits: decimal, as
//  PermuteMMO writes it.
bool parse_seed(const std::string& text, uint64_t& seed);


//  ---- The files of PermuteMMO
//  The formats are in its README and wiki.

//  An outbreak or a massive one, as in its "spawner.json".
struct OutbreakSpawner{
    bool massive = false;
    std::string area;
    uint16_t species = 0;       //  Pokedex number
    uint16_t form = 0;
    float x = 0;                //  on the map of 1024 x 1024
    float z = 0;
    uint64_t group_seed = 0;
    uint8_t base_count = 0;
    uint8_t bonus_count = 0;
    uint64_t base_table = 0;
    uint64_t bonus_table = 0;
};
std::string spawner_json(const OutbreakSpawner& spawner);

//  The two blocks of the game's memory (or save) with the outbreaks.
constexpr size_t OUTBREAK_BLOCK_SIZE = 0x190;           //  "mo.bin"
constexpr size_t MASSIVE_OUTBREAK_BLOCK_SIZE = 0x3980;  //  "mmo.bin"; "combo.bin" is both

//  The outbreaks in it. False with "error" when the bytes cannot be such a
//  block: then the place in memory is wrong and nothing must be written.
bool read_outbreaks(const std::vector<uint8_t>& block, std::vector<OutbreakSpawner>& spawners, std::string& error);
bool read_massive_outbreaks(const std::vector<uint8_t>& block, std::vector<OutbreakSpawner>& spawners, std::string& error);


void add_tests_LASpawns(UnitTestDatabase& database);



}
}
}
#endif
