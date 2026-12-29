/*  Sinnoh Story Generator: reading Diamond's scripts
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  A script file starts with one offset per script, up to the mark 0xFD13;
 *  the scripts, the movements and the data they point at follow.
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_Script_H
#define PokemonAutomation_SinnohStoryGen_Script_H

#include "Decomp.h"

#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


struct Instruction{
    size_t at = 0;
    int opcode = 0;
    //  Numbers as they stand; jumps and movements as the place they point at.
    std::vector<int64_t> args;
    size_t next = 0;

    const char* name() const;
};

struct MovementStep{
    int action = 0;
    int count = 0;
};

//  Which file and messages a script number means, as the game's own table.
struct ScriptPlace{
    int file = 0;
    int index = 0;
    int messages = 0;
    bool of_map = false;
};
ScriptPlace script_place(const MapHeader& map, int script);

//  The places where the scripts of a file start.
std::vector<size_t> script_entries(const Bytes& file);

Instruction read_instruction(const Bytes& file, size_t at);
std::vector<MovementStep> read_movement(const Bytes& file, size_t at);

//  Every instruction that can be reached from a place, in order of address.
std::vector<Instruction> reachable(const Bytes& file, const std::vector<size_t>& starts);

void print_script(std::ostream& out, const Decomp& decomp, const MapHeader& map, int script);
void print_scripts(std::ostream& out, const Decomp& decomp, const MapHeader& map);

//  Reads all scripts of all maps and the common ones. Throws when one of them
//  does not parse. Returns how many instructions there are.
size_t check_scripts(std::ostream& out, const Decomp& decomp);


}
}
#endif
