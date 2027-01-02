/*  Sinnoh Story Generator: the story file for the game on the DS
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The format "aiplaysall-ds-story/1". Unlike the file for the remakes
 *  (StoryJson.h) its places are in the game's own tile numbers, as the game
 *  keeps them in its memory, and people, texts and items are their numbers.
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_DsStoryJson_H
#define PokemonAutomation_SinnohStoryGen_DsStoryJson_H

#include "Story.h"
#include "../../FRLGStoryGen/Source/Json.h"

#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


//  As one starter plays it.
FRLGStoryGen::Json ds_story_json(Story& story);
//  One file for all of them (the species of each, and its story): the first one's,
//  and where the others differ. Throws when one of them walks another way.
FRLGStoryGen::Json ds_story_for_all(const std::vector<std::pair<int, FRLGStoryGen::Json>>& stories);
//  Plays it at other hours too: some trainers only come out at night or in the
//  morning. Adds what is not the same then as "clock", and leaves it out of the states.
FRLGStoryGen::Json ds_story_any_hour(std::ostream& out, const Decomp& decomp, const FRLGStoryGen::Json& story);
//  Compact, one checkpoint per line.
std::string ds_story_text(const FRLGStoryGen::Json& story);
//  Two versions of a game have nearly the same story. The file of the second one
//  then has "like": the game of the first, and only what is not the same there:
//  members of the file, and whole checkpoints, each for the one with its id.
FRLGStoryGen::Json ds_story_like(const FRLGStoryGen::Json& first, const FRLGStoryGen::Json& story);
//  And back to all of it. The first one is the file of that name next to it.
FRLGStoryGen::Json read_ds_story(const std::string& path);

//  Plays the file again from its own directions, answers and lists alone, with
//  each starter, and at other hours: each step has to start where the one before ended, and has to do
//  exactly what the file says; and each checkpoint has to leave the party, the
//  money and the game's flags as the file says. Throws when it is not so. True
//  when it ends in the Hall of Fame.
bool check_ds_story(std::ostream& out, const Decomp& decomp, const FRLGStoryGen::Json& story);


}
}
#endif
