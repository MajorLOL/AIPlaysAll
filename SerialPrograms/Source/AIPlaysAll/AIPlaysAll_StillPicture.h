/*  AIPlaysAll: a picture that stands still
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Programs that press by the clock do not notice when the console no longer
 *  plays: its HOME Menu is on the screen, it sleeps, the controller is gone,
 *  or the game asks something that these presses do not answer. All of that
 *  looks the same: the picture stands still, and the presses change nothing.
 *  StillPicture says so. It knows no game: it looks at the brightness of a
 *  grid of 32 x 18 places, so the noise of a capture card does not count.
 *
 *  No controller and no clock of its own; tested (add_tests_StillPicture()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_StillPicture_H
#define PokemonAutomation_AIPlaysAll_StillPicture_H

#include <stdint.h>
#include <array>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"

namespace PokemonAutomation{

class ImageViewRGB32;

namespace AIPlaysAll{


//  The brightness of 32 x 18 places of a picture. All 0 for a picture that is
//  too small to look at.
constexpr size_t PICTURE_COLUMNS = 32;
constexpr size_t PICTURE_ROWS = 18;
using PictureGrid = std::array<uint8_t, PICTURE_COLUMNS * PICTURE_ROWS>;
PictureGrid picture_grid(const ImageViewRGB32& image);

//  How many of the 576 places are not the same any more: more than the noise
//  of a card.
size_t changed_places(const PictureGrid& before, const PictureGrid& after);

//  From this many places on it is another picture altogether: a third of them.
//  (In a menu only a cursor and a small part of the picture change.)
constexpr size_t OTHER_PICTURE = 192;


class StillPicture{
public:
    //  Still for "limit_ms". The picture counts as changed from "places" places
    //  on. The usual number: a cursor that blinks is less than that, one that
    //  moves over a menu is more. With a third of the places (OTHER_PICTURE)
    //  only another picture altogether counts, as when a battle begins.
    explicit StillPicture(uint64_t limit_ms, size_t places = 4);

    //  One look, at "now_ms". True when the picture has been the same for the
    //  limit.
    bool look(uint64_t now_ms, const ImageViewRGB32& image);

    //  How long it has been the same, up to the last look.
    uint64_t still_ms() const{ return m_last_ms - m_since_ms; }

private:
    uint64_t m_limit_ms;
    size_t m_places;
    bool m_any = false;
    PictureGrid m_grid{};
    uint64_t m_since_ms = 0;
    uint64_t m_last_ms = 0;
};


void add_tests_StillPicture(UnitTestDatabase& database);



}
}
#endif
