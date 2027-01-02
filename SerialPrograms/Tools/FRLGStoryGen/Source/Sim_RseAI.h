/*  FRLG Story Generator: the AI of the trainers of Pokemon Emerald, Ruby and Sapphire
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The scripts of data/battle_ai_scripts.s, read as they are (pokeruby's with
 *  the names of pokeemerald's commands: Sim_RubyData.cpp) and played by the
 *  rules of src/battle_ai_script_commands.c.
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_Sim_RseAI_H
#define PokemonAutomation_FRLGStoryGen_Sim_RseAI_H

#include <array>
#include <map>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace FRLGStoryGen{
namespace Sim{
namespace Rse{


enum class AiCmd;

class AiScripts{
public:
    explicit AiScripts(const std::string& root);        //  the decompilation's folder

    struct Op{
        AiCmd cmd;
        std::array<int, 3> args{};
        int jump = -1;                      //  index into ops, or into lists (if_in_bytes)
        int list = -1;
    };
    std::vector<Op> ops;
    std::vector<std::vector<int>> lists;    //  .byte / .2byte tables
    std::map<int, int> entry;               //  sym("AI_SCRIPT_RISKY") -> index into ops
};


}
}
}
}
#endif
