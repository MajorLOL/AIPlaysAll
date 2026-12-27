/*  BDSP Summary Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_SummaryReader_H
#define PokemonAutomation_PokemonBDSP_SummaryReader_H

#include <stdint.h>
#include <string>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/Language.h"
#include "Pokemon/Pokemon_BdspRng.h"
#include "Pokemon/Pokemon_NatureChecker.h"
#include "Pokemon/Pokemon_StatsCalculation.h"

namespace PokemonAutomation{
    class Logger;
    class ImageViewRGB32;
    class UnitTestDatabase;
    class VideoOverlaySet;
namespace NintendoSwitch{
namespace PokemonBDSP{


const LanguageSet& summary_nature_languages();
const LanguageSet& summary_ability_languages();


class SummaryReader{
public:
    SummaryReader(Color color = COLOR_RED);

    void make_memo_overlays(VideoOverlaySet& items) const;
    void make_skills_overlays(VideoOverlaySet& items) const;

    Pokemon::NatureCheckerValue read_nature(
        Logger& logger, Language language, const ImageViewRGB32& frame
    ) const;

    Pokemon::BdspGender read_gender(Logger& logger, const ImageViewRGB32& frame) const;

    Pokemon::StatReads read_stats(Logger& logger, const ImageViewRGB32& frame) const;

    //  On the first page (Pokemon Info), whether the shiny sparkle is shown. Returns
    //  false if the page could not be read.
    bool read_shiny(Logger& logger, const ImageViewRGB32& frame, bool& shiny) const;

    //  Also on the first page: how much of the place of the sparkle is red, from 0 to 1.
    //  It is about 0.1 with a sparkle and 0 without one.
    //  Returns -1 if the page could not be read.
    double read_shiny_share(Logger& logger, const ImageViewRGB32& frame) const;

    //  Whether this is the third page (Pokemon Skills), which has the stats and the ability.
    bool is_skills_page(const ImageViewRGB32& frame) const;

    //  On the third page, the English name of the ability, such as "Shell Armor", as AbilityOCR.json
    //  has it. Returns an empty string on another page, or if it could not be read.
    std::string read_ability(Logger& logger, Language language, const ImageViewRGB32& frame) const;

    //  On any page, the level next to the name. Returns -1 if it could not be read.
    int16_t read_level(Logger& logger, const ImageViewRGB32& frame) const;

private:
    int16_t read_stat(
        Logger& logger, const ImageViewRGB32& frame, const ImageFloatBox& box
    ) const;

    int16_t read_hp_total(Logger& logger, const ImageViewRGB32& frame) const;

    Color m_color;
    ImageFloatBox m_box_nature;
    ImageFloatBox m_box_gender;
    ImageFloatBox m_box_hp;
    ImageFloatBox m_box_attack;
    ImageFloatBox m_box_defense;
    ImageFloatBox m_box_spatk;
    ImageFloatBox m_box_spdef;
    ImageFloatBox m_box_speed;
    ImageFloatBox m_box_shiny;
    ImageFloatBox m_box_level;
    ImageFloatBox m_box_ability;
    ImageFloatBox m_box_ability_label;
    ImageFloatBox m_box_ability_field;
};


void add_tests_SummaryReader(UnitTestDatabase& database);


}
}
}
#endif
