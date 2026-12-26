/*  Summary Number Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Reads the numbers on the summary screen that StatsReader does not read: the Trainer ID of
 *  the Pokemon on page 1, and its experience points on page 2.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_SummaryNumberReader_H
#define PokemonAutomation_PokemonFRLG_SummaryNumberReader_H

#include <cstdint>
#include <optional>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/Language.h"

namespace PokemonAutomation{

class Logger;
class ImageViewRGB32;
class VideoOverlaySet;

namespace NintendoSwitch{
namespace PokemonFRLG{


class SummaryNumberReader{
public:
    SummaryNumberReader(Color color = COLOR_RED);

    void make_overlays(VideoOverlaySet& items) const;

    //  Page 1: the ID of the trainer who caught the Pokemon ("IDNo"). It always shows five
    //  digits, with leading zeros. Returns std::nullopt if the picture doesn't give exactly
    //  five digits of a number up to 65535.
    std::optional<uint16_t> read_trainer_id(
        Logger& logger, Language language, const ImageViewRGB32& frame
    ) const;

    //  Page 2: "EXP. POINTS". A digit that can't be read is left out, so check the number
    //  against the level. Returns std::nullopt if there is no number.
    std::optional<uint32_t> read_experience(
        Logger& logger, Language language, const ImageViewRGB32& frame
    ) const;

private:
    Color m_color;
    ImageFloatBox m_box_trainer_id;
    ImageFloatBox m_box_trainer_id_jpn;
    ImageFloatBox m_box_experience;
    ImageFloatBox m_box_experience_jpn;
};


void add_tests_SummaryNumberReader(UnitTestDatabase& database);


}
}
}
#endif
