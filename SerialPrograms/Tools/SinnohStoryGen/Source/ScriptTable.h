/*  Sinnoh Story Generator: the commands of Diamond's scripts
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The rows are in ScriptCommands.inc.
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_ScriptTable_H
#define PokemonAutomation_SinnohStoryGen_ScriptTable_H

#include <cstddef>

namespace PokemonAutomation{
namespace SinnohStoryGen{


struct ScriptCommand{
    const char* name;
    const char* params;
};

//  Op::Warp and so on: the number of each command.
struct Op{
#define SCRIPT_COMMAND(name, params) name,
    enum Number : int{
#include "ScriptCommands.inc"
        COUNT
    };
#undef SCRIPT_COMMAND
};

constexpr size_t SCRIPT_COMMANDS = static_cast<size_t>(Op::COUNT);
extern const ScriptCommand SCRIPT_TABLE[SCRIPT_COMMANDS];


}
}
#endif
