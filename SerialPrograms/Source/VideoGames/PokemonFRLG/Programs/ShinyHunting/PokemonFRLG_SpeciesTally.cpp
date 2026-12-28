/*  Species Tally
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_WildEncounterReader.h"
#include "PokemonFRLG_SpeciesTally.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


SpeciesTallyOption::SpeciesTallyOption()
    : AIPlaysAll::SpeciesTallyOption("PokemonFRLG", Pokemon::PokemonNameReader::instance().languages())
{}

std::string SpeciesTallyOption::read_species(ConsoleHandle& console, Language language) const{
    WildEncounterReader reader(COLOR_RED);
    VideoOverlaySet overlays(console.overlay());
    reader.make_overlays(overlays);
    VideoSnapshot screen = console.video().snapshot();
    return reader.read_encounter(console.logger(), language, screen, {}).name;
}


}
}
}
