/*  Game Boy Story Generator: whether a story can be played as it is written
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef GBStoryGen_Check_H
#define GBStoryGen_Check_H

#include <string>
#include <vector>
#include "Game.h"
#include "Spec.h"

namespace GBStoryGen{


//  Everything that is wrong with it, with the segment and the step. Empty: nothing.
std::vector<std::string> check_story(const Game& game, const Story& story);

//  What a step does, in words: "Talk to Brock in PEWTER_GYM". For the log of the
//  tool; "game" may be null.
std::string step_words(const Step& step);
std::string condition_words(const Done& done);

//  The number behind each condition; throws when the name is not there.
struct Numbers{
    int a = 0;
    int b = 0;
};
Numbers condition_numbers(const Game& game, const Cond& condition);

//  "C1_03_BROCK": 1. -1: not written like that.
int chapter_of(const std::string& id);
std::vector<std::string> words_of(const std::string& list);     //  "A|B"


}
#endif
