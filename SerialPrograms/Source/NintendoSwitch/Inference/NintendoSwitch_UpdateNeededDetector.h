/*  Update Needed Detector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The windows that can show when a game is started from the Home menu while an
 *  update of it waits. NintendoSwitch_UpdatePopupDetector.h has the other one, with
 *  "Start Software" above "Cancel" and "Update".
 *
 *  All of them are for the Switch 1 and the Switch 2, in the light and the dark theme.
 *
 */

#ifndef PokemonAutomation_NintendoSwitch_UpdateNeededDetector_H
#define PokemonAutomation_NintendoSwitch_UpdateNeededDetector_H

#include <chrono>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonTools/VisualDetector.h"

namespace PokemonAutomation{
namespace NintendoSwitch{


//  "You need to update the software. Download the update data now?", with the buttons
//  "Cancel" and "Download". The second one is chosen.
class UpdateNeededDetector : public StaticScreenDetector{
public:
    UpdateNeededDetector(Color color = COLOR_RED) : m_color(color) {}

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool detect(const ImageViewRGB32& screen) override;

private:
    Color m_color;
};
class UpdateNeededWatcher : public DetectorToFinder<UpdateNeededDetector>{
public:
    UpdateNeededWatcher(Color color = COLOR_RED)
         : DetectorToFinder("UpdateNeededWatcher", std::chrono::milliseconds(250), color)
    {}
};


//  A window with a text and one button, "OK", which is chosen. Such as "There is no
//  internet connection. Connect to the internet to go on with the download."
//  "Checking if the software can be played..." has the same size and one button too,
//  but the console draws no frame around that one.
class OneButtonNoticeDetector : public StaticScreenDetector{
public:
    OneButtonNoticeDetector(Color color = COLOR_RED) : m_color(color) {}

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool detect(const ImageViewRGB32& screen) override;

private:
    Color m_color;
};
class OneButtonNoticeWatcher : public DetectorToFinder<OneButtonNoticeDetector>{
public:
    OneButtonNoticeWatcher(Color color = COLOR_RED)
         : DetectorToFinder("OneButtonNoticeWatcher", std::chrono::milliseconds(250), color)
    {}
};


//  "Downloading data...", with the button "Download Options" in the middle. Below it are
//  "Close" and "Start Software", or only "Close" when the game cannot run without the data.
class DownloadingDataDetector : public StaticScreenDetector{
public:
    DownloadingDataDetector(Color color = COLOR_RED) : m_color(color) {}

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool detect(const ImageViewRGB32& screen) override;

    //  On a screen for which detect() is true.
    static bool can_start_software(const ImageViewRGB32& screen);
    static bool start_software_is_chosen(const ImageViewRGB32& screen);

private:
    Color m_color;
};
class DownloadingDataWatcher : public DetectorToFinder<DownloadingDataDetector>{
public:
    DownloadingDataWatcher(Color color = COLOR_RED)
         : DetectorToFinder("DownloadingDataWatcher", std::chrono::milliseconds(250), color)
    {}
};


//  Whether the window of the size of "Checking if the software can be played..." has two
//  buttons next to each other.
bool notice_has_two_buttons(const ImageViewRGB32& screen);


void add_tests_UpdateNeededDetector(UnitTestDatabase& database);


}
}
#endif
