/*  FRLG Story Generator: the files it writes
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The C++ form of SerialPrograms/Scripts/PokemonFRLG/AutoStory/generate.py:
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
std::string story_markdown(const std::vector<VariantStory>& results);

//  The lower-case hex SHA-1 of the bytes.
std::string sha1_hex(const std::string& data);

//  generate.py: 0 when every starter was built and the files written.
int generate(const std::string& decomp_root, const std::string& out_dir, const std::string& variants);



}
}
#endif
