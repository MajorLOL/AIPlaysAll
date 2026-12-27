/*  Wild Name Reader
 *
 *  From: AIPlaysAll
 *
 *  Reads the name of the wild Pokemon in a single battle, while the battle menu is up.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_WildNameReader_H
#define PokemonAutomation_PokemonBDSP_WildNameReader_H

#include <set>
#include <string>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"

namespace PokemonAutomation{
    class Logger;
    class VideoOverlaySet;
namespace NintendoSwitch{
namespace PokemonBDSP{


class WildNameReader{
public:
    WildNameReader(Logger& logger, Language language, Color color = COLOR_GREEN);

    void make_overlays(VideoOverlaySet& items) const;

    //  The slugs that the name can be: more than one if it isn't sure, none if it can't be read.
    std::set<std::string> read(const ImageViewRGB32& screen) const;

private:
    Logger& m_logger;
    const Language m_language;
    const Color m_color;
    const ImageFloatBox m_box;
};


}
}
}
#endif
