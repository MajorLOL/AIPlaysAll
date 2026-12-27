/*  FRLG Story Generator: plays a generated Emerald story and checks it
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Plays the legs and steps of story.json (written by generate) in
 *  EmeraldWorld, with the inputs the AutoStory program of Emerald makes
 *  (PokemonRSE_AutoStory.cpp, ..._AutoStoryScenes.cpp, ..._AutoStoryWalk.cpp),
 *  and says where the game does something else than the story thinks.
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_Replay_H
#define PokemonAutomation_FRLGStoryGen_Replay_H

#include <string>
#include "EmeraldWorld.h"
#include "Json.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


struct ReplayOptions{
    std::string decomp;
    std::string story;          //  story.json
    std::string variants;       //  "TREECKO,TORCHIC,MUDKIP"
    std::string from;           //  report from this segment on (all is played)
    bool trace = false;         //  each step, and what changed in each segment
};
//  0 = the game does what the story says, 1 = it does not somewhere.
int replay_emerald(const ReplayOptions& options);


//  Starts a new game in "world" and plays the story ("story" is the whole
//  story.json) of the starter ("treecko", "TORCHIC"...) up to the step with
//  this index (from 0) in the segment's steps: that step is the next one to
//  play. Throws std::runtime_error where the game does not do what the story
//  says. What the world has as turning_trainers_see stays as it is.
void play_until(
    EmeraldWorld& world, const Json& story, const std::string& starter,
    const std::string& segment_id, int step_index
);



}
}
#endif
