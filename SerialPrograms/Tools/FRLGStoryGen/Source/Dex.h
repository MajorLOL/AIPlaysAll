/*  FRLG Story Generator: the battle data of the AutoStory (gen_dex.py)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_Dex_H
#define PokemonAutomation_FRLGStoryGen_Dex_H

#include <set>
#include <string>

namespace PokemonAutomation{
namespace FRLGStoryGen{


//  PokemonFRLG_AutoStoryDex.h for the decompilation at root (CRLF), and the
//  line gen_dex.py prints ("moves N, species N, chart entries N").
std::string dex_header(const std::string& root, std::string& summary);



}
}
#endif
