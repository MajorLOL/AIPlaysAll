/*  Sinnoh Story Generator: the commands of Diamond's scripts
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "ScriptTable.h"

namespace PokemonAutomation{
namespace SinnohStoryGen{


#define SCRIPT_COMMAND(name, params) {#name, params},
const ScriptCommand SCRIPT_TABLE[SCRIPT_COMMANDS] = {
#include "ScriptCommands.inc"
};
#undef SCRIPT_COMMAND


}
}
