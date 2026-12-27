/*  RSE New Game Screens
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_NewGameScreens.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace std::chrono_literals;


namespace{

//  A part of the game's picture, in its own pixels (240 x 160).
ImageFloatBox part(double x, double y, double width, double height){
    return ImageFloatBox(x / 240, y / 160, width / 240, height / 160);
}
//  E: from pret/pokeemerald, RS: from pret/pokeruby.
const ImageFloatBox CONTINUE_LOWER_HALF = part(18, 28, 204, 9);         //  In the box of CONTINUE, or between NEW GAME and OPTION.
const ImageFloatBox LEFT_OF_CONTINUE = part(2, 28, 8, 9);
const ImageFloatBox GENDER_MENU = part(26, 42, 37, 28);                 //  E: tiles (3, 5) to (8, 8). RS: (3, 5) to (7, 8).
const ImageFloatBox LEFT_OF_GENDER_MENU = part(3, 44, 10, 24);
const ImageFloatBox RIGHT_OF_GENDER_MENU = part(92, 40, 14, 16);
const ImageFloatBox TEXT_BOX = part(28, 122, 180, 20);                  //  E: tiles (2, 15) to (28, 18). RS: (3, 14) to (26, 17).
const ImageFloatBox NAME_FIELD = part(60, 62, 130, 3);
const ImageFloatBox RIGHT_OF_KEYS = part(171, 84, 6, 56);
const ImageFloatBox BESIDE_KEYBOARD = part(228, 100, 8, 48);

struct Colors{
    double white = 0;           //  Share of the pixels.
    double dark = 0;
    double red = 0;             //  Mean, 0 to 255.
    double green = 0;
    double blue = 0;
    double brightness() const{ return (red + green + blue) / 3; }
};
Colors colors_of(const ImageViewRGB32& screen, const ImageFloatBox& box){
    const ImageViewRGB32 image = extract_box_reference(
        extract_box_reference(screen, GameSettings::instance().GAME_BOX), box
    );
    Colors ret;
    double count = 0;
    const size_t step = std::max<size_t>(1, image.height() / 60);
    for (size_t y = 0; y < image.height(); y += step){
        for (size_t x = 0; x < image.width(); x += step){
            const uint32_t pixel = image.pixel(x, y);
            const uint32_t red = (pixel >> 16) & 0xff;
            const uint32_t green = (pixel >> 8) & 0xff;
            const uint32_t blue = pixel & 0xff;
            count++;
            ret.red += red;
            ret.green += green;
            ret.blue += blue;
            ret.white += std::min({red, green, blue}) > 190 ? 1 : 0;
            ret.dark += std::max({red, green, blue}) < 140 ? 1 : 0;
        }
    }
    if (count > 0){
        ret.white /= count;
        ret.dark /= count;
        ret.red /= count;
        ret.green /= count;
        ret.blue /= count;
    }
    return ret;
}
void add_box(VideoOverlaySet& items, const ImageFloatBox& box){
    items.add(COLOR_RED, GameSettings::instance().GAME_BOX.inner_to_outer(box));
}

//  The brightness at which a fade to black is nearly over.
const double BLACK = 25;

bool is_gender_menu(const ImageViewRGB32& screen){
    const Colors menu = colors_of(screen, GENDER_MENU);
    return menu.white > 0.50 && menu.dark > 0.03 && menu.dark < 0.40 &&
        colors_of(screen, LEFT_OF_GENDER_MENU).white < 0.3 &&
        colors_of(screen, RIGHT_OF_GENDER_MENU).white < 0.5 &&
        colors_of(screen, TEXT_BOX).white > 0.4;
}

}   //  namespace


bool load_menu_has_save(const ImageViewRGB32& screen){
    return colors_of(screen, CONTINUE_LOWER_HALF).white > 0.5 && colors_of(screen, LEFT_OF_CONTINUE).white < 0.5;
}
bool is_naming_screen(const ImageViewRGB32& screen){
    if (colors_of(screen, NAME_FIELD).white < 0.8){
        return false;
    }
    const Colors keys = colors_of(screen, RIGHT_OF_KEYS);
    if (keys.blue < 110 || keys.blue - keys.red < 30){
        return false;
    }
    const Colors beside = colors_of(screen, BESIDE_KEYBOARD);
    return beside.brightness() > 170 && beside.red - beside.blue > 10;
}


GenderMenuWatcher::GenderMenuWatcher()
    : VisualInferenceCallback("GenderMenuWatcher")
{}
void GenderMenuWatcher::make_overlays(VideoOverlaySet& items) const{
    add_box(items, GENDER_MENU);
}
bool GenderMenuWatcher::process_frame(const ImageViewRGB32& frame, WallClock timestamp){
    if (!is_gender_menu(frame)){
        m_since = WallClock::max();
        return false;
    }
    m_since = std::min(m_since, timestamp);
    return timestamp - m_since >= 250ms;
}


NamingScreenWatcher::NamingScreenWatcher()
    : VisualInferenceCallback("NamingScreenWatcher")
{}
void NamingScreenWatcher::make_overlays(VideoOverlaySet& items) const{
    add_box(items, NAME_FIELD);
    add_box(items, RIGHT_OF_KEYS);
}
bool NamingScreenWatcher::process_frame(const ImageViewRGB32& frame, WallClock){
    return is_naming_screen(frame);
}


NamingScreenMissing::NamingScreenMissing(WallClock from, WallClock until)
    : VisualInferenceCallback("NamingScreenMissing")
    , m_from(from)
    , m_until(until)
{}
void NamingScreenMissing::make_overlays(VideoOverlaySet& items) const{
    add_box(items, NAME_FIELD);
    add_box(items, RIGHT_OF_KEYS);
}
bool NamingScreenMissing::process_frame(const ImageViewRGB32& frame, WallClock){
    if (m_seen){
        return false;
    }
    const WallClock now = current_time();
    if (now >= m_from && is_naming_screen(frame)){
        m_seen = true;
        return false;
    }
    return now >= m_until;
}


NewGameTimesWatcher::NewGameTimesWatcher(bool from_name_screen, WallClock from)
    : VisualInferenceCallback("NewGameTimesWatcher")
    , m_from(from)
    , m_state(from_name_screen ? State::NAME_SCREEN : State::TEXT)
{}
void NewGameTimesWatcher::make_overlays(VideoOverlaySet& items) const{
    add_box(items, TEXT_BOX);
}
bool NewGameTimesWatcher::process_frame(const ImageViewRGB32& frame, WallClock timestamp){
    if (timestamp < m_from){
        return false;
    }
    switch (m_state){
    case State::NAME_SCREEN:
        if (is_naming_screen(frame)){
            m_state = State::NAME_SCREEN_BLACK;
        }
        return false;
    case State::NAME_SCREEN_BLACK:
        if (colors_of(frame, ImageFloatBox(0, 0, 1, 1)).brightness() < BLACK){
            m_name_black = timestamp;
            m_state = State::TEXT;
        }
        return false;
    case State::TEXT:
        //  For half a second: not what flashes by in a fade.
        if (colors_of(frame, TEXT_BOX).brightness() < 120){
            m_text_since = WallClock::max();
            return false;
        }
        m_text_since = std::min(m_text_since, timestamp);
        if (timestamp - m_text_since >= 500ms){
            m_state = State::TEXT_BLACK;
        }
        return false;
    case State::TEXT_BLACK:
        if (colors_of(frame, TEXT_BOX).brightness() < BLACK){
            m_text_black = timestamp;
            m_state = State::DONE;
        }
        return m_state == State::DONE;
    case State::DONE:
        return true;
    }
    return false;
}



}
}
}
