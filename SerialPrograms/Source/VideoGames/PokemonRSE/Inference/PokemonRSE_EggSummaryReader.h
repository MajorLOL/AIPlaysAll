/*  Egg Summary Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The first page of the summary in Emerald: whether it is of an egg or of a
 *  Pokémon that hatched, and the color of the number (yellow of a shiny).
 *
 *  Where things are (pokeemerald, src/pokemon_summary_screen.c and the
 *  tilemaps of the two pages; the picture is 240 x 160):
 *
 *  -   The top bar has a white dot for this page at (94, 7). A Pokémon has
 *      three more pages, dark dots at x = 110, 126 and 142. An egg has none.
 *  -   The second box on the right, from y = 73 on, is green with a white lower
 *      half for a Pokémon (its ability), and all white for an egg (its state).
 *  -   The number at (8, 17) is white, or yellow of a shiny. An egg has none,
 *      and neither has a species outside of the Hoenn POKéDEX before the
 *      player has the National one.
 *
 *  ShinyNumberDetector reads the same number by its average color; it says "not
 *  shiny" also when there is no number, or when something covers it.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_EggSummaryReader_H
#define PokemonAutomation_PokemonRSE_EggSummaryReader_H

namespace PokemonAutomation{
    class ImageViewRGB32;
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonRSE{


enum class SummaryOf{
    NOT_SHOWN,      //  Another screen, or not clear.
    EGG,
    POKEMON,
};
SummaryOf read_summary_of(const ImageViewRGB32& screen);

enum class SummaryNumber{
    UNCLEAR,        //  No number, or something in front of it.
    WHITE,
    YELLOW,         //  Shiny.
};
SummaryNumber read_summary_number(const ImageViewRGB32& screen);


void add_tests_EggSummaryReader(UnitTestDatabase& database);


}
}
}
#endif
