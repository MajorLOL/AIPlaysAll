/*  Stats Reset Check
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: look in the boxes whether a Pokemon is the one to keep, for the programs that
 *  start the game again if it isn't. What can't be read is not taken for wrong: the right one
 *  would be lost without anybody knowing.
 */

#ifndef PokemonAutomation_PokemonSwSh_StatsResetCheck_H
#define PokemonAutomation_PokemonSwSh_StatsResetCheck_H

#include <stdint.h>
#include <atomic>
#include <set>
#include <string>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Inference/Pokemon_IvJudgeReader.h"
#include "Pokemon/Pokemon_IvJudge.h"
#include "Pokemon/Pokemon_NatureChecker.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSwSh{


struct StatsResetFilter{
    Pokemon::IvJudgeFilter hp;
    Pokemon::IvJudgeFilter attack;
    Pokemon::IvJudgeFilter defense;
    Pokemon::IvJudgeFilter spatk;
    Pokemon::IvJudgeFilter spdef;
    Pokemon::IvJudgeFilter speed;
    Pokemon::NatureCheckerFilter nature;
};

enum class StatsMatch{
    NO,
    YES,
    UNSURE,     //  Nothing is wrong, but something that matters could not be read.
};
StatsMatch match_stats(
    const StatsResetFilter& filter,
    const Pokemon::IvJudgeReader::Results& ivs, Pokemon::NatureCheckerValue nature
);


//  The names of Pokemon that the text in this box can be. Empty if it can't be read. The second
//  tries it a few times.
std::set<std::string> read_pokemon_name(
    Logger& logger, Language language,
    const ImageViewRGB32& screen, const ImageFloatBox& box
);
std::set<std::string> read_pokemon_name(
    VideoStream& stream, ProControllerContext& context,
    Language language, const ImageFloatBox& box
);
std::string names_to_string(const std::set<std::string>& slugs);

//  In the boxes: which Pokemon the cursor is on, below the name that the player can give.
const ImageFloatBox& BOX_POKEMON_KIND();


//  The cursor of the boxes must be on the Pokemon, and they must show the judge. Reads again if
//  something is unclear. "errors" counts that. "screen" is the picture that was read.
StatsMatch check_stats_in_box(
    VideoStream& stream, ProControllerContext& context,
    Language language, const StatsResetFilter& filter,
    std::atomic<uint64_t>& errors, VideoSnapshot& screen
);


void add_tests_StatsResetCheck(UnitTestDatabase& database);



}
}
}
#endif
