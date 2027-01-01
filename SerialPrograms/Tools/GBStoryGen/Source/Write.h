/*  Game Boy Story Generator: the tables of the program and the guides
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#ifndef GBStoryGen_Write_H
#define GBStoryGen_Write_H

#include <string>
#include <vector>
#include "Game.h"
#include "Spec.h"

namespace GBStoryGen{


//  What a story leaves out: the chapter of each segment, and the labels of the
//  steps that say themselves what they do ("Buy 5 Poke Balls").
void finish_story(Story& story);

struct Told{
    const Game* game = nullptr;
    const Story* story = nullptr;
};
//  GameBoyStory_RedBlueYellowData.h with the stories of the family, as text.
std::string data_header(const std::string& file_name, const std::vector<Told>& stories);
//  docs/RBY-AUTOSTORY.md; "title": "Red, Blue and Yellow".
std::string guide(const std::string& title, const std::vector<Told>& stories);

//  For whom a step is, in words: "Charmander", "Red"; empty: for all.
std::string for_whom(const Story& story, const Step& step);
//  "VIRIDIAN_FOREST" -> "Viridian Forest", "TM_BUBBLEBEAM" -> "TM Bubblebeam"
std::string nice_name(const std::string& constant);


}
#endif
