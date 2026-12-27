/*  Diglett Meter
 *
 *  From: AIPlaysAll
 *
 *  Reads the counter of the Diglett Hunt ("12/40"), below the small map in the Grand Underground.
 *
 *  GamePilot (dayfine, MIT) gave the place of the counter, not how its digits look: no picture of
 *  it was at hand. So this tries a few text colors and takes what most of them read.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_DiglettMeter_H
#define PokemonAutomation_PokemonBDSP_DiglettMeter_H

#include <optional>
#include <string>
#include "CommonFramework/ImageTools/ImageBoxes.h"

namespace PokemonAutomation{
    class Logger;
    class ImageViewRGB32;
namespace NintendoSwitch{
namespace PokemonBDSP{


const int DIGLETT_METER_FULL = 40;

ImageFloatBox diglett_meter_box();

//  "12/40" gives 12. Nothing if the text has no such number.
std::optional<int> diglett_count_from_text(const std::string& text);

//  Nothing if it can't be read. Needs the text recognition for English.
std::optional<int> read_diglett_meter(Logger& logger, const ImageViewRGB32& screen);


}
}
}
#endif
