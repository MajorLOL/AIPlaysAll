/*  Capture Card Calibration
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  A developer tool that identifies the capture card in front of the Switch.
 *
 *  The user opens the Switch user-icon "Edit Background" color picker (a grid of flat
 *  color patches) and runs this tool. It grabs frames from the capture card and samples the
 *  visible color patches, matching the way the profiles were measured: it needs both pages
 *  of the picker (the top "Up" rows and the bottom "Down" rows, 60 patches total), so after
 *  it captures the page that is currently shown it asks the user to scroll to the other end
 *  and captures that page too. It then matches all 60 captured colors against the measured
 *  color distortions in the CommandLineTests repo's
 *  CaptureCardCalibration/color_profile_to_transform.json (see measure_capture_card_colors.py
 *  in that folder for how the profiles were measured).
 *
 *  The tool automatically detects which console layout (Switch 1 / Switch 2) and which page
 *  of the color picker each frame shows, so no layout input is needed. If the captured
 *  colors match a known profile, it reports the capture card's label; otherwise it fits and
 *  reports the raw 3x4 color transform so it can be added as a new profile.
 */

#ifndef PokemonAutomation_NintendoSwitch_CaptureCardCalibration_H
#define PokemonAutomation_NintendoSwitch_CaptureCardCalibration_H

#include <array>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "GameConsole/ConsoleProgram.h"

namespace PokemonAutomation{

class ImageViewRGB32;
class ImageRGB32;

namespace NintendoSwitch{



//  The color check without the program around it, so that AIPlaysAll's page with the
//  programs can do it on the picture it already shows (CHANGES.md): one picture at a time.

//  What one picture shows: the 30 colors of the page of the picker that is on it.
struct CaptureCardColorPage{
    //  The picture is still (not scrolling) and looks like the color picker.
    bool found = false;
    bool flat = false;
    bool switch2 = false;
    bool up = true;
    double max_stddev = 0.0;
    double best_error = 1e300;
    std::vector<std::array<double, 3>> colors;
};
CaptureCardColorPage capture_card_read_page(const ImageViewRGB32& image);

//  The second picture shows the other page of the same picker.
bool capture_card_other_page(const CaptureCardColorPage& first, const CaptureCardColorPage& second);

struct CaptureCardColorResult{
    std::string console;            //  "Switch 1" or "Switch 2"
    size_t colors = 0;              //  60 with both pages, 30 with one
    bool matched = false;
    std::string label;              //  the closest profile
    double error = 0.0;             //  its clip-aware color error, in levels (0-255)
    std::vector<std::pair<double, std::string>> ranking;  //  closest first
    std::string raw_transform;      //  when nothing matched: the fitted transform, as a json entry
};
//  "second" may be null: then the colors of one page only.
CaptureCardColorResult capture_card_match(
    const CaptureCardColorPage& first, const CaptureCardColorPage* second,
    double threshold = 5.0
);

//  A made-up picture of one page of the picker, as the card of profile "profile" would show
//  it (the reference colors when the name is unknown), for the tests.
ImageRGB32 capture_card_test_page(bool switch2, bool up, size_t width, size_t height, const std::string& profile);

//  Where the profiles came from, for the log: the built-in ones or the file of CommandLineTests.
std::string capture_card_profiles_source();




class CaptureCardCalibration_Descriptor : public GameConsole::ConsoleProgramDescriptor{
public:
    CaptureCardCalibration_Descriptor();
};




class CaptureCardCalibration : public GameConsole::ConsoleProgramInstance{
public:
    using Descriptor = CaptureCardCalibration_Descriptor;

    CaptureCardCalibration();

    virtual void program(GameConsole::ConsoleProgramEnvironment& env, CancellableScope& scope) override;

private:
    //  The sampled colors match a profile when the clip-aware RMS color error (in 0-255 levels)
    //  is below this. Even with both pages (60 colors), high-saturation / high-contrast cards
    //  can reach ~4.8 because of gamut clipping on the most saturated patches, so the default
    //  is generous.
    FloatingPointOption THRESHOLD;
};



}
}
#endif
