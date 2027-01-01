/*  Game Boy Story Generator: what the stories of Gold, Silver and Crystal share
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Nearly all of it: the maps and the flags are the same, and where Crystal goes
 *  its own way (Floria, Suicune, the elder's quiz) the parts ask "crystal".
 *
 */

#ifndef GBStoryGen_Spec_Gen2_H
#define GBStoryGen_Spec_Gen2_H

#include <string>
#include "Spec.h"

namespace GBStoryGen{
namespace Gen2{


//  Who takes a HM, the best one first. The lead is only asked where it helps it.
extern const char* const CUTTERS;
extern const char* const FLIERS;
extern const char* const SURFERS;
extern const char* const PUSHERS;
extern const char* const SWIMMERS;      //  WHIRLPOOL and WATERFALL


//  The chapters, in this order.
void add_new_bark(Story& story, bool crystal);
void add_violet(Story& story, bool crystal);
void add_azalea(Story& story, bool crystal);
void add_goldenrod(Story& story, bool crystal);
void add_ecruteak(Story& story, bool crystal);
void add_olivine(Story& story, bool crystal);
void add_mahogany(Story& story, bool crystal);
void add_radio_tower(Story& story, bool crystal);
void add_blackthorn(Story& story, bool crystal);
void add_league(Story& story, bool crystal);
void add_fast_ship(Story& story, bool crystal);
void add_saffron(Story& story, bool crystal);
void add_cerulean(Story& story, bool crystal);
void add_fuchsia(Story& story, bool crystal);
void add_pewter(Story& story, bool crystal);
void add_viridian(Story& story, bool crystal);
void add_mt_silver(Story& story, bool crystal);

//  The badges and what the guide tells before the first chapter.
void add_head(Story& story);
//  All chapters.
void add_all(Story& story, bool crystal);


}
}
#endif
