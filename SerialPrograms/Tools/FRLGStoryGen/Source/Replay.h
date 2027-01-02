/*  FRLG Story Generator: plays a generated story of a Hoenn game and checks it
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Plays the legs and steps of story.json (written by generate) in
 *  EmeraldWorld, with the inputs the AutoStory program of these games makes
 *  (PokemonRSE_AutoStory.cpp, ..._AutoStoryScenes.cpp, ..._AutoStoryWalk.cpp),
 *  and says where the game does something else than the story thinks.
 *
 *  The game comes from the name of the variant: "RUBY_TREECKO" and
 *  "SAPPHIRE_TREECKO" are played on pret/pokeruby, "TREECKO" on pokeemerald.
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_Replay_H
#define PokemonAutomation_FRLGStoryGen_Replay_H

#include <string>
#include "EmeraldWorld.h"
#include "Json.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


//  The game of a variant, and its starter: 0 TREECKO, 1 TORCHIC, 2 MUDKIP.
HoennGame game_of_variant(const std::string& variant);
int starter_of_variant(const std::string& variant);


struct ReplayOptions{
    bool ruby = false;          //  Ruby and Sapphire, not Emerald
    std::string decomp;
    std::string story;          //  story.json
    std::string variants;       //  "TREECKO,TORCHIC,MUDKIP" or "RUBY_TREECKO,SAPPHIRE_MUDKIP"
    std::string from;           //  report from this segment ("C2_01") on (all is played)
    bool trace = false;         //  each step, and what changed in each segment
};
//  0 = the game does what the story says, 1 = it does not somewhere.
int replay_hoenn(const ReplayOptions& options);


//  Starts a new game in "world" and plays the story ("story" is the whole
//  story.json) of the variant ("treecko", "TORCHIC", "ruby_mudkip"...) up to
//  the step with this index (from 0) in the segment's steps: that step is the
//  next one to play. Throws std::runtime_error where the game does not do what
//  the story says, or when the world is another game than the variant's. What
//  the world has as turning_trainers_see and european_trainers stays as it is.
void play_until(
    EmeraldWorld& world, const Json& story, const std::string& variant,
    const std::string& segment_id, int step_index
);



}
}
#endif
