/*  AIPlaysAll: the capture cards of the test images
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  With --augment-color-distortions the image tests also run on their images
 *  in the wrong colors of other capture cards (Common/Cpp/TestRunners/
 *  TestImageDistortionManager.h). That takes knowing which capture card an
 *  image comes from. Pokemon Automation's repository of test images says so
 *  for its own images; this is the same for the images that our tests get
 *  from somewhere else.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_TestImageColors_H
#define PokemonAutomation_AIPlaysAll_TestImageColors_H

#include <map>
#include <string>

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Image, or the folder it is in -> the capture setup that it was captured
//  with (a name in CaptureCardCalibration/color_profile_to_transform.json).
//  For `enable_test_image_distortions()`.
const std::map<std::string, std::string>& more_test_image_labels();



}
}
#endif
