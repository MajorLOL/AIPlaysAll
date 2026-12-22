/*  AIPlaysAll Island Finder: which screen of the start of the game this is
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  From switching on to the four islands, Animal Crossing: New Horizons goes
 *  through talk, choices, a keyboard for the name, a page for the birthday
 *  and one for the looks. This tells them apart by their colours and shapes,
 *  not by their texts, so the language of the game does not matter for it.
 *
 *  This is a C++ version of vision_service/screen_classifier.py, and of the
 *  parts of candidate_ocr.py and backend.py that look at the picture, of
 *  island-finder (https://github.com/loopwic/island-finder), MIT License,
 *  Copyright (c) 2026 Island Finder contributors: see
 *  Licenses/island-finder-MIT.txt. The numbers in it are that project's,
 *  measured on a Switch 2 at 1080p.
 *
 *  It has no Qt and no controller.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_IslandFinderScreen_H
#define PokemonAutomation_AIPlaysAll_IslandFinderScreen_H

#include <array>
#include <cstdint>
#include <opencv2/core/mat.hpp>

namespace PokemonAutomation{
namespace AIPlaysAll{


enum class IslandScreen : uint8_t{
    NO_SIGNAL,
    LOADING,
    NAME_KEYBOARD,
    BIRTHDAY,
    STYLE,          //  the two round pictures: which style
    APPEARANCE,     //  the mirror
    CHOICE,
    MAPS,           //  the four islands
    HOME_MENU,
    ACCOUNT,        //  the console asks which user plays
    DIALOGUE,
    STARTUP,        //  a title with "press A"
    UNKNOWN,
};
const char* island_screen_name(IslandScreen screen);

struct IslandScreenResult{
    IslandScreen screen = IslandScreen::UNKNOWN;
    double confidence = 0;
};

//  The picture in BGR, of any size from 640 x 360. For the same answer as
//  the original, give it exactly that size.
IslandScreenResult read_island_screen(const cv::Mat& bgr);


//  One of the four maps (0 and 1 above, 2 and 3 below) in the picture.
constexpr size_t ISLAND_MAPS = 4;
cv::Mat crop_island_map(const cv::Mat& bgr, size_t index);

//  The maps fade in. How far they are: the part of the weakest map that has
//  its full colour.
double island_maps_shown(const cv::Mat& bgr);
//  A small grey picture to compare with that of the next look: of the four
//  maps, or of the whole screen.
cv::Mat island_maps_signature(const cv::Mat& bgr);
cv::Mat island_screen_signature(const cv::Mat& bgr);
//  How different two of them are, 0 to 1.
double island_signature_change(const cv::Mat& before, const cv::Mat& now);

//  The key of the keyboard that is lit, or 0 when none is seen.
char lit_keyboard_key(const cv::Mat& bgr);


}
}
#endif
