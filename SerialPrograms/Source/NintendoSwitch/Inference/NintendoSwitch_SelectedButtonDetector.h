/*  Selected Button Detector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Whether the cursor is on a button of a menu or a dialog of the Switch
 *  itself. The console draws a thick colored frame around it: teal on the
 *  Switch 1, a gradient of blue and pink on the Switch 2.
 *
 */

#ifndef PokemonAutomation_NintendoSwitch_SelectedButtonDetector_H
#define PokemonAutomation_NintendoSwitch_SelectedButtonDetector_H

#include "CommonFramework/ImageTools/ImageBoxes.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
    class UnitTestDatabase;
namespace NintendoSwitch{


//  "text": where the words of the button are. True if there is a thick colored
//  line right above and right below them.
bool is_selected_button(const ImageViewRGB32& screen, const ImagePixelBox& text);


void add_tests_SelectedButtonDetector(UnitTestDatabase& database);


}
}
#endif
