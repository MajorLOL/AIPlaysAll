/*  RSE Stats Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: reads a Pokemon from the first two pages of its summary: level, gender, nature and Trainer ID, then the
 *  stats and the item.
 *
 *  Numbers are read by the shape of the digits, which are always the same pixels, so without text recognition. Emerald
 *  and Ruby and Sapphire have other digits and other places.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_StatsReader_H
#define PokemonAutomation_PokemonRSE_StatsReader_H

#include <stdint.h>
#include <optional>
#include <string>
#include <vector>
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/Language.h"
#include "Pokemon/Pokemon_AdvRng.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
    class Logger;
    class ImageViewRGB32;
    class VideoOverlaySet;
namespace NintendoSwitch{
namespace PokemonRSE{


class StatsReader{
public:
    explicit StatsReader(bool emerald)
        : m_emerald(emerald)
    {}

    void make_overlays(VideoOverlaySet& items, int page) const;

    //  Which page of the summary is on the screen: 0 = info, 1 = skills, 2 and 3 = moves. -1: not a summary.
    int page(const ImageViewRGB32& screen) const;

    //  On every page. Level 0: not read. Gender Any: no symbol, so it has none.
    uint8_t read_level(const ImageViewRGB32& screen) const;
    Pokemon::AdvGender read_gender(const ImageViewRGB32& screen) const;

    //  The first page.
    std::optional<uint16_t> read_trainer_id(const ImageViewRGB32& screen) const;
    //  Any: not read.
    Pokemon::AdvNature read_nature(Logger& logger, Language language, const ImageViewRGB32& screen) const;

    //  The second page. Nothing if one of the six was not read.
    std::optional<Pokemon::StatReads> read_stats(const ImageViewRGB32& screen) const;
    //  Which of these names stands under "ITEM". -1: none of them. Text in English only.
    int read_item(Logger& logger, const ImageViewRGB32& screen, const std::vector<std::string>& names) const;

private:
    bool m_emerald;
};


//  The numbers in a part of the screen, from left to right. "area" in pixels of the GBA (240 x 160).
//  "light": light digits on something darker.
std::vector<std::string> read_gba_numbers(
    const ImageViewRGB32& screen, const ImageFloatBox& area, bool emerald_digits, bool light
);

//  In a battle: the symbol behind the name of the other Pokemon. Any: none seen.
Pokemon::AdvGender read_foe_gender(const ImageViewRGB32& screen);

//  How much two texts are alike, letters and digits only and without case: 0 to 1.
double text_likeness(const std::string& a, const std::string& b);


void add_tests_StatsReader(UnitTestDatabase& database);


}
}
}
#endif
