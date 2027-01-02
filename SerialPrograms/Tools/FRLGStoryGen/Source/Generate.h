/*  FRLG Story Generator: the files it writes
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The C++ form of the former Python generator's generate.py:
 *  builds the story for each starter and writes
 *    PokemonFRLG_AutoStoryData.h   the data of the C++ program (byte for byte
 *                                  what the Python generator writes)
 *    story.json                    everything, for inspection
 *    STORY.md                      an overview per segment
 *  (The pictures of the legs, render.py, are not made here.)
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_Generate_H
#define PokemonAutomation_FRLGStoryGen_Generate_H

#include <string>
#include <vector>
#include "Story.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


struct VariantStory{
    std::string variant;
    std::vector<Leg> legs;
    std::vector<Json> segments;
};

std::string header_text(const std::vector<VariantStory>& results, const Decomp& decomp);
std::string story_json_text(const std::vector<VariantStory>& results);
//  STORY.md of one starter (generate.py: BULBASAUR).
//  images: the pictures of each (variant, leg id) (render_images()), listed
//  under the WALK steps.
using LegImages = std::map<std::pair<std::string, int>, std::vector<std::string>>;
std::string story_markdown(
    const std::vector<VariantStory>& results, const std::string& which = "BULBASAUR",
    const LegImages& images = LegImages()
);

//  VermilionCity_PokemonCenter_1F -> Vermilion City Pokemon Center 1F.
std::string readable_map_name(const std::string& name);

//  The lower-case hex SHA-1 of the bytes.
std::string sha1_hex(const std::string& data);

//  generate.py: 0 when every starter was built and the files written.
//  images: also draw every leg on its maps into <out_dir>/images/ (generate.py
//  without --no-images).
int generate(const std::string& decomp_root, const std::string& out_dir, const std::string& variants, bool images = false);

//  The Emerald generator (the former Python Emerald generator's generate.py):
//  the same builder on pret/pokeemerald with the story of SpecEmerald.h.
//  Writes PokemonRSE_AutoStoryData.h, story.json and STORY.md.
std::string emerald_header_text(const std::vector<VariantStory>& results, const Decomp& decomp);
int generate_emerald(const std::string& decomp_root, const std::string& out_dir, const std::string& variants);

//  Ruby and Sapphire: the same builder on pret/pokeruby with SpecRuby.h.
//  Variants: RUBY_TREECKO, SAPPHIRE_MUDKIP, ...
//  Writes PokemonRSE_AutoStoryDataRS.h, story.json and STORY.md.
int generate_ruby(const std::string& decomp_root, const std::string& out_dir, const std::string& variants);
//  The training places of the Level Trainer in the two games.
//  Writes PokemonRSE_LevelTrainerDataRS.h and story.json.
int generate_ruby_places(const std::string& decomp_root, const std::string& out_dir);

//  The ways of the program "Professor Oak Challenge" (SpecOakChallenge.h):
//  a header of its own, "out_file", with story_PART1() (the same for the three
//  starters) and more parts later. story: not empty: also as JSON.
int generate_oak_challenge(const std::string& decomp_root, const std::string& out_file, const std::string& story);



}
}
#endif
