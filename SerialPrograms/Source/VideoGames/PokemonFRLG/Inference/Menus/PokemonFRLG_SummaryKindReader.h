/*  Pokemon FRLG Summary Kind Reader
 *
 *  AIPlaysAll's own.
 *
 *  What the first page of a summary tells besides its texts:
 *
 *  -   Whether it is of a Pokemon or of an egg. The page has three dots at the
 *      top, one per page, the last two dark blue on a light blue bar. An egg
 *      has only one page: the bar and its dots are not there, and all that is
 *      left is the plain blue of the top of the screen. (Pokemon Automation's
 *      SummaryDetector sees two blue boxes there both times, and answers yes
 *      for an egg too.)
 *
 *  -   Whether the Pokemon is shiny. The game gives a shiny another palette for
 *      the frame around its picture: cyan in place of purple (pokefirered,
 *      pokemon_summary_screen.c, PokeSum_HandleLoadBgGfx()). That is a bar of
 *      112 by 14 pixels, where the star of a shiny is 8 by 8.
 *
 *  -   Its gender, also of a Nidoran. The game leaves the symbol away for a
 *      Nidoran without a nickname, since its name has one already (BufferMonInfo()
 *      there).
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_SummaryKindReader_H
#define PokemonAutomation_PokemonFRLG_SummaryKindReader_H

#include <optional>
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_StatsReader.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonFRLG{


enum class SummaryKind{
    UNCLEAR,
    POKEMON,
    EGG,
};
enum class SummaryFrame{
    UNCLEAR,
    NORMAL,
    SHINY,
};

//  Of the first page of a summary, as SummaryDetector sees it. "screen" is the
//  whole picture of the console.
SummaryKind read_summary_kind(const ImageViewRGB32& screen);
SummaryFrame read_summary_frame(const ImageViewRGB32& screen);

//  "stats": what StatsReader read on this page. Empty: no symbol was seen. That
//  is a Pokemon without a gender, or a symbol that was missed.
std::optional<SummaryGender> read_summary_gender(
    const ImageViewRGB32& screen, const PokemonFRLG_Stats& stats, bool shiny
);

//  The kind and the frame, of the game's own picture (240 by 160, at any size).
SummaryKind read_summary_kind_of_game(const ImageViewRGB32& game);
SummaryFrame read_summary_frame_of_game(const ImageViewRGB32& game);


void add_tests_SummaryKindReader(UnitTestDatabase& database);


}
}
}
#endif
