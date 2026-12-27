/*  Box Info Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  What the box screen says about the slot under the cursor: a Pokemon, an egg
 *  or nothing, and of a Pokemon its Tera type, its level and its species.
 */

#ifndef PokemonAutomation_PokemonSV_BoxInfoReader_H
#define PokemonAutomation_PokemonSV_BoxInfoReader_H

#include <stdint.h>
#include <string>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "Pokemon/Pokemon_Types.h"

namespace PokemonAutomation{
    class Logger;
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonSV{


enum class BoxSlotKind{
    UNKNOWN,    //  Not clear. Look again, and never take it for an empty slot.
    EMPTY,
    EGG,
    POKEMON,
};


class BoxInfoReader{
public:
    BoxInfoReader(Color color = COLOR_BLUE);
    void make_overlays(VideoOverlaySet& items) const;

    //  What the cursor is on. This works in every view of the box screen.
    //  The yellow title bar at the top right is there for a Pokemon and for an
    //  egg. Only a Pokemon has its level in it.
    BoxSlotKind read_kind(const ImageViewRGB32& screen) const;

    //  There is a picture in this slot of the box, of a Pokemon or an egg. The
    //  game is slow to load these, so none does not mean that the slot is empty.
    //  Only for the slot under the cursor: the bubble with the name of the Pokemon
    //  covers the slot above it.
    bool has_picture(const ImageViewRGB32& screen, uint8_t row, uint8_t col) const;

    //  The types of the Pokemon are on the screen: the view with the stats or
    //  the one of the judge.
    bool types_are_visible(const ImageViewRGB32& screen) const;

    //  The boxes are open on the tab "Party and Boxes". On the tab "Held Items"
    //  the Y button takes the item instead of the Pokemon.
    bool is_party_and_boxes_tab(const ImageViewRGB32& screen) const;

    //  NONE if it could not be read. "score" is how well the symbol fits, from
    //  0 to 1.
    Pokemon::PokemonTeraType read_tera_type(const ImageViewRGB32& screen, double* score = nullptr) const;

    //  0 if it could not be read.
    uint8_t read_level(Logger& logger, const ImageViewRGB32& screen) const;

    //  The slug of the species. Empty if it could not be read.
    std::string read_species(Logger& logger, Language language, const ImageViewRGB32& screen) const;

private:
    Color m_color;
    ImageFloatBox m_title;
    ImageFloatBox m_level;
    ImageFloatBox m_species;
    ImageFloatBox m_tab;
};



//  The name of a box, as a picture. Only for telling two boxes apart: every
//  time that the box is changed, the name has to change too.
class BoxNamePicture{
public:
    static const ImageFloatBox& BOX();

    BoxNamePicture() = default;
    BoxNamePicture(const ImageViewRGB32& screen);

    //  0 is the same name. Above MAX_SAME it is another one.
    double difference(const BoxNamePicture& other) const;
    bool is_same(const BoxNamePicture& other) const{ return difference(other) <= MAX_SAME; }

    //  The bubble with the name of the Pokemon under the cursor hides the name
    //  of the box while the cursor is on these slots.
    static bool is_hidden_by_cursor(uint8_t row, uint8_t col){
        return row == 0 && col != 0 && col != 5;
    }

private:
    static constexpr double MAX_SAME = 0.006;

    std::vector<bool> m_text;   //  Where the text is.
    size_t m_pixels = 0;
};



void add_tests_BoxInfoReader(UnitTestDatabase& database);


}
}
}
#endif
