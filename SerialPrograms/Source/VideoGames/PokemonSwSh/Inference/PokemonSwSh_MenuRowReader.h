/*  Menu Row Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: the text beside the arrow of a list, such as the shop, the bag or "Yes / No".
 */

#ifndef PokemonAutomation_PokemonSwSh_MenuRowReader_H
#define PokemonAutomation_PokemonSwSh_MenuRowReader_H

#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/Language.h"

namespace PokemonAutomation{
    class Logger;
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonSwSh{


//  The box with the text beside the arrow: from the arrow to "right" (0 to 1). "skip" leaves out what
//  stands first, such as a small picture.
ImageFloatBox menu_row_text_box(const ImageFloatBox& arrow, double right, double skip = 0);

//  Reads the text beside the arrow in several ways: white text on black, as it is in the choices of a
//  talk, black text on white, and the picture as it is. They should all say the same. What came out
//  empty is left out.
std::vector<std::string> read_menu_row(
    Logger& logger, Language language,
    const ImageViewRGB32& screen, const ImageFloatBox& arrow, double right, double skip = 0
);


void add_tests_MenuRowReader(UnitTestDatabase& database);


}
}
}
#endif
