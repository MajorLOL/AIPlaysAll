/*  Wild Name Reader
 *
 *  From: AIPlaysAll
 *
 */

#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "PokemonBDSP_WildNameReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


WildNameReader::WildNameReader(Logger& logger, Language language, Color color)
    : m_logger(logger)
    , m_language(language)
    , m_color(color)
    //  The same place as in StandardEncounterDetection.
    , m_box(0.740, 0.06, 0.16, 0.050)
{}

void WildNameReader::make_overlays(VideoOverlaySet& items) const{
    items.add(m_color, m_box);
}

std::set<std::string> WildNameReader::read(const ImageViewRGB32& screen) const{
    std::set<std::string> ret;
    if (!screen || m_language == Language::None){
        return ret;
    }
    const OCR::StringMatchResult result = Pokemon::PokemonNameReader::instance().read_substring(
        m_logger, m_language,
        extract_box_reference(screen, m_box),
        OCR::BLACK_TEXT_FILTERS()
    );
    for (const auto& item : result.results){
        ret.insert(item.second.token);
    }
    return ret;
}


}
}
}
