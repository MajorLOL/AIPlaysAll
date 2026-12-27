/*  Den Stars Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  How many stars the raid of a den has. They are the white stars in the top
 *  left corner of the den's screen, above the types.
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_DenStarsReader_H
#define PokemonAutomation_PokemonSwSh_DenStarsReader_H

#include "Common/Cpp/Options/EnumDropdownOption.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSwSh{


//  1 to 5, or 0 if the stars can't be read. "screen" must be the screen of a
//  den (DenMonReader tells that). It compares each star with the background
//  next to it, so the colors of the capture card don't matter much.
int read_den_stars(const ImageViewRGB32& screen);


enum class DenStarsFilter{
    ANY,
    AT_LEAST_2,
    AT_LEAST_3,
    AT_LEAST_4,
    EXACTLY_1,
    EXACTLY_2,
    EXACTLY_3,
    EXACTLY_4,
    EXACTLY_5,
};
class DenStarsFilterOption : public EnumDropdownOption<DenStarsFilter>{
public:
    DenStarsFilterOption();
};

//  "stars": 1 to 5.
bool den_stars_match(DenStarsFilter filter, int stars);


void add_tests_DenStarsReader(UnitTestDatabase& database);


}
}
}
#endif
