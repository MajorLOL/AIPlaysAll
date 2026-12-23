/*  PokemonLZA AutoStory - Files of your own
 *
 *  AIPlaysAll: checkpoint files from a folder of the user, on top of the ones
 *  built into the program. A part of the story after Main Mission 3 can be
 *  written and tried on a console without a build of the program, and so can
 *  a change to a built-in one (docs/LZA-AUTOSTORY.md).
 *
 */

#ifndef PokemonAutomation_PokemonLZA_AutoStoryFiles_H
#define PokemonAutomation_PokemonLZA_AutoStoryFiles_H

#include <string>
#include <vector>
#include "PokemonLZA_AutoStoryPlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


struct OwnStoryFiles{
    //  The files the story can be played with, by name.
    StoryPlanTexts plans = {};
    //  One line for each file that cannot be used: its name and why.
    std::vector<std::string> problems = {};
};

//  "LegendsZA-Story/" in the user's files.
std::string own_story_folder();

//  The .json files of `folder`, each checked with the built-in story and the
//  files before it. No folder: no files.
OwnStoryFiles read_own_story_files(const std::string& folder);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
