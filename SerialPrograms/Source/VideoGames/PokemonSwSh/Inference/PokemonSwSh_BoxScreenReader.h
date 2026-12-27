/*  Box Screen Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: what the boxes say about the box that is open and about the Pokemon under the cursor.
 */

#ifndef PokemonAutomation_PokemonSwSh_BoxScreenReader_H
#define PokemonAutomation_PokemonSwSh_BoxScreenReader_H

#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Language.h"

namespace PokemonAutomation{
    class Logger;
    class ImageViewRGB32;
    struct ImageFloatBox;
namespace NintendoSwitch{
namespace PokemonSwSh{


//  The shape of a dark text on a light background, without the empty space around it.
class TextShape{
public:
    TextShape() = default;
    TextShape(const ImageViewRGB32& screen, const ImageFloatBox& box);

    //  In pixels of a 1920x1080 picture. Zero if there is no text.
    double width() const{ return (double)m_width / m_scale; }
    double height() const{ return (double)m_height / m_scale; }

    //  Whether both say the same, for the same text in the same size.
    bool same_as(const TextShape& other) const;

private:
    bool get(ptrdiff_t x, ptrdiff_t y) const;
    //  How many pixels of this text have no pixel of "other" beside them.
    size_t missing_in(const TextShape& other) const;

private:
    double m_scale = 1;
    size_t m_width = 0;
    size_t m_height = 0;
    size_t m_count = 0;
    std::vector<bool> m_pixels;
};


//  Whether X is on "Sort Pokemon". In the other two views the same slots mean something else.
bool is_sort_pokemon_view(const ImageViewRGB32& screen);

//  The name of the box. The cursor must not be in the first row: its label covers the name.
TextShape read_box_name_shape(const ImageViewRGB32& screen);
std::string read_box_name(Logger& logger, Language language, const ImageViewRGB32& screen);

//  Whether the panel on the right shows a Pokemon (or an egg).
bool is_box_panel_visible(const ImageViewRGB32& screen);

//  The species in the panel, as a slug. Empty if it can't be read.
std::string read_box_species(Logger& logger, Language language, const ImageViewRGB32& screen);


enum class HeldItemState{
    UNKNOWN,    //  There is no such line in the panel: no panel, or an egg.
    NOTHING,    //  A dash.
    ITEM,
};
struct HeldItem{
    HeldItemState state = HeldItemState::UNKNOWN;
    TextShape text;
};
HeldItem read_held_item(const ImageViewRGB32& screen);
std::string read_held_item_name(Logger& logger, Language language, const ImageViewRGB32& screen);


void add_tests_BoxScreenReader(UnitTestDatabase& database);


}
}
}
#endif
