/*  AIPlaysAll Pokemon Showdown: a team
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A team as Pokemon Showdown's team builder exports it, to the one line in which a
 *  client sends it. The server checks whether the team is allowed; this only says
 *  what cannot be read.
 *
 *  No Qt in this header.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Showdown_Team_H
#define PokemonAutomation_AIPlaysAll_Showdown_Team_H

#include <stddef.h>
#include <string>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{


struct PackedTeam{
    //  For "/utm". Empty when there is an error.
    std::string packed;
    size_t pokemon = 0;
    //  What is wrong, for the user. Empty: nothing.
    std::string error;
};

//  Also takes a team that is packed already (one line with "|" in it).
PackedTeam pack_team(const std::string& text);


}
}
}
#endif
