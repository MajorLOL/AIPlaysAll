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

//  PtOp::DoDWWarp and so on: Platinum has other commands from number 707 on.
//  They have numbers of their own here, from PLATINUM_COMMANDS on.
constexpr int PLATINUM_COMMANDS = 1000;
constexpr int PLATINUM_FIRST = 707;
struct PtOp{
#define SCRIPT_COMMAND(name, params) name,
    enum Number : int{
        BEFORE = PLATINUM_COMMANDS - 1,
#include "ScriptCommandsPlatinum.inc"
        END
    };
#undef SCRIPT_COMMAND
};

constexpr size_t SCRIPT_COMMANDS = static_cast<size_t>(Op::COUNT);
extern const ScriptCommand SCRIPT_TABLE[SCRIPT_COMMANDS];

//  Of Diamond's table and of Platinum's own commands.
const ScriptCommand& script_command(int opcode);


}
}
#endif
