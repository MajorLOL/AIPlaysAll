/*  FRLG Story Generator: the Pokedex collection table (dex_availability.py, dex_report.py)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_DexCollection_H
#define PokemonAutomation_FRLGStoryGen_DexCollection_H

#include <string>
#include "Json.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


//  What dex_availability.py writes as JSON: per game and starter every
//  species one save can register as caught (no trading), and why the others
//  cannot. summary: the lines it prints ("FireRed_BULBASAUR 175 story 129").
Json dex_availability(const std::string& root, std::string& summary);

//  What dex_report.py writes from that JSON: the page Pokedex-Availability.md
//  (LF) and PokemonFRLG_AutoStoryDexCollection.h (CRLF).
void dex_report(const Json& availability, std::string& markdown, std::string& header);



}
}
#endif
