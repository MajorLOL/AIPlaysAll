/*  AIPlaysAll Legends: Arceus: the memory of a modded Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Reads, never writes: the outbreaks, the seed of the spot nearest to the
 *  player, and the wild Pokemon of a battle, over sys-botbase
 *  (AIPlaysAll_SysBot.h).
 *
 *  The places in memory are those of version 1.1.1 of the game, the last one,
 *  as PLA-Live-Map (https://github.com/Lincoln-LM/PLA-Live-Map) lists them.
 *  Only those numbers are used, no code (it is GPL-3.0). That the block of the
 *  massive mass outbreaks comes right after the one of the mass outbreaks
 *  follows from the "combo.bin" of PermuteMMO.
 *
 *  Not tried on a Switch: everything that is read is checked before it is
 *  used, and an answer that makes no sense stops the program.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_LAMemory_H
#define PokemonAutomation_AIPlaysAll_LAMemory_H

#include <stddef.h>
#include <stdint.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "AIPlaysAll_LASeedFinder.h"
#include "AIPlaysAll_LASpawns.h"

namespace PokemonAutomation{
    class CancellableScope;
    class Logger;
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace LegendsArceus{


class GameMemory{
public:
    virtual ~GameMemory() = default;
    //  See SysBot::PointerChain.
    virtual uint64_t follow(const std::vector<uint64_t>& chain) = 0;
    virtual std::vector<uint8_t> read(uint64_t address, size_t bytes) = 0;
};

//  Connects and checks that version 1.1.1 of the game runs. "typed" is what
//  the user typed in the option named "field"; empty is the address of the
//  setup. Throws UserSetupError with what to do.
std::unique_ptr<GameMemory> connect_to_game(
    Logger& logger, CancellableScope& scope,
    const std::string& typed, const std::string& field
);


//  ---- The outbreaks (in Jubilife Village)

struct OutbreakBlocks{
    std::vector<uint8_t> outbreaks;             //  "mo.bin"
    std::vector<uint8_t> massive_outbreaks;     //  "mmo.bin"
    std::vector<OutbreakSpawner> spawners;      //  of both
};
//  Throws OperationFailedException when what is there is not that.
OutbreakBlocks read_outbreak_blocks(GameMemory& memory);


//  ---- The spots of a region (in that region)

struct MemorySpot{
    size_t group = 0;
    float x = 0;
    float y = 0;
    float z = 0;
    double distance = 0;        //  from the player, on the map
    uint64_t group_seed = 0;    //  the one that made what is there now
};
//  The "limit" nearest ones, the nearest first. "progress" (may be empty)
//  gets the part done now and then. Throws OperationFailedException when
//  there is none.
std::vector<MemorySpot> read_nearest_spots(
    GameMemory& memory, size_t limit,
    const std::function<void(double)>& progress
);


//  ---- The wild Pokemon of a battle

//  Throws OperationFailedException when there is no battle or what is there is
//  no Pokemon.
std::vector<BoxPokemon> read_battle(GameMemory& memory);

//  For a hunt that found something: reads the wild Pokemon with this number
//  of the Pokedex from the battle, looks for its seed (about a minute), and
//  keeps it for the Seed Finder. Says in the log what it does. Does not throw
//  when something is wrong, so that the find is not lost, except when the
//  program is stopped. Returns one line on how it went.
std::string find_seed_of_battle(
    Logger& logger, CancellableScope& scope,
    const std::string& typed_address, const std::string& field,
    uint16_t species, const std::string& name
);


void add_tests_LAMemory(UnitTestDatabase& database);



}
}
}
#endif
