/*  PokemonSwSh AutoStory: what is on the screen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "PokemonSwSh_AutoStoryScreens.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


namespace{


//  A part of the frame, in pixels of 1920 x 1080.
struct Box{
    int x;
    int y;
    int w;
    int h;
};

ImageViewRGB32 part(const ImageViewRGB32& frame, const Box& box){
    return extract_box_reference(
        frame,
        ImageFloatBox(box.x / 1920., box.y / 1080., box.w / 1920., box.h / 1080.)
    );
}
ImageStats stats(const ImageViewRGB32& frame, const Box& box){
    return image_stats(part(frame, box));
}

bool all_at_least(const FloatPixel& color, double limit){
    return color.r >= limit && color.g >= limit && color.b >= limit;
}
bool all_at_most(const FloatPixel& color, double limit){
    return color.r <= limit && color.g <= limit && color.b <= limit;
}
bool between(double value, double low, double high){
    return low <= value && value <= high;
}

//  The game's white is 253 of 255, and 225 to 227 on a dark capture card (MYPIN).
//  Next below it is the edge of the new game's screens: 203, 210, 208 there.
bool is_white(const FloatPixel& color){
    return all_at_least(color, 215) &&
        std::max({color.r, color.g, color.b}) - std::min({color.r, color.g, color.b}) <= 12;
}


bool main_menu_shows(const ImageViewRGB32& frame){
    //  The red band along the top: 254, 46, 60, but 198, 27, 51 on a dark capture
    //  card and 255, 0, 47 on one with a high contrast. The red dome over Motostoke
    //  has hardly any blue: at most 209, 0, 0 and 191, 0, 4, but 224, 0, 13 on a card
    //  with a lighter picture. It is less even: 8.5 to 16.3, the band 5 or less.
    const ImageStats band = stats(frame, {500, 20, 900, 50});
    return band.average.r >= 180 &&
        band.average.g <= 90 &&
        between(band.average.b, 15, 90) &&
        band.stddev.sum() <= 8;
}

std::optional<size_t> read_battle_slot(const ImageViewRGB32& frame){
    constexpr size_t SLOTS = 4;
    std::optional<size_t> selected;
    for (size_t c = 0; c < SLOTS; c++){
        const ImageStats pill = stats(frame, {1620, 620 + 115 * (int)c, 120, 10});
        if (pill.stddev.sum() > 20){
            return std::nullopt;
        }
        if (all_at_most(pill.average, 35)){
            if (selected){
                return std::nullopt;
            }
            selected = c;
        }else if (!is_white(pill.average)){
            return std::nullopt;
        }
    }
    return selected;
}

StoryDialog read_dialog(const ImageViewRGB32& frame){
    const ImageStats box = stats(frame, {500, 1030, 900, 16});
    if (box.stddev.sum() > 12){
        return StoryDialog::NONE;
    }
    if (is_white(box.average)){
        return StoryDialog::WHITE;
    }
    if (all_at_least(box.average, 20) && all_at_most(box.average, 75)){
        return StoryDialog::BLACK;
    }
    return StoryDialog::NONE;
}

StoryFade read_fade(const ImageViewRGB32& frame){
    const ImageStats top = stats(frame, {500, 20, 900, 40});
    if (top.stddev.sum() > 12){
        return StoryFade::NONE;
    }
    const ImageStats bottom = stats(frame, {500, 1010, 900, 40});
    if (bottom.stddev.sum() > 12){
        return StoryFade::NONE;
    }
    if (all_at_most(top.average, 15) && all_at_most(bottom.average, 15)){
        return StoryFade::BLACK;
    }
    //  As white at the top as at the bottom: not a dialog under a light sky.
    if (is_white(top.average) && is_white(bottom.average) && std::abs(top.average.sum() - bottom.average.sum()) <= 30){
        return StoryFade::WHITE;
    }
    return StoryFade::NONE;
}

StorySaveScreen read_save_screen(const ImageViewRGB32& frame){
    const ImageStats cyan = stats(frame, {1350, 50, 450, 120});
    if (cyan.average.r > 85 || cyan.average.g < 160 || cyan.average.b < 160 || cyan.stddev.sum() > 20){
        return StorySaveScreen::NOT_SHOWN;
    }
    //  The black "Yes, save" button, which is gone once A is pressed.
    const ImageStats button = stats(frame, {1060, 770, 620, 40});
    return all_at_most(button.average, 80)
        ? StorySaveScreen::PROMPT
        : StorySaveScreen::SAVING_OR_DONE;
}

bool y_comm_shows(const ImageViewRGB32& frame){
    for (const Box& box : {Box{6, 1050, 18, 21}, Box{63, 1050, 18, 18}}){
        const ImageStats white = stats(frame, box);
        if (!all_at_least(white.average, 205) || white.stddev.sum() > 45){
            return false;
        }
    }
    const ImageStats stem = stats(frame, {43, 1057, 5, 9});
    return stem.average.b >= 140 && stem.average.r <= 130 && stem.average.g <= 175;
}


constexpr size_t OPTIONS_ROWS = 7;

Box options_row_box(size_t row, int x, int w){
    return {x, 227 + 88 * (int)row + 10, w, 50};
}

bool options_show(const ImageViewRGB32& frame){
    const ImageStats header = stats(frame, {350, 90, 200, 80});
    return between(header.average.r, 140, 220) &&
        between(header.average.g, 130, 210) &&
        header.average.b >= 210 &&
        header.stddev.sum() <= 20;
}

std::optional<size_t> read_options_row(const ImageViewRGB32& frame){
    for (size_t row = 0; row < OPTIONS_ROWS; row++){
        if (all_at_most(stats(frame, options_row_box(row, 900, 500)).average, 55)){
            return row;
        }
    }
    return std::nullopt;
}

//  How much of the box is white: the text of the highlighted value.
double white_share(const ImageViewRGB32& frame, const Box& box){
    const ImageViewRGB32 image = part(frame, box);
    size_t white = 0;
    for (size_t y = 0; y < image.height(); y++){
        for (size_t x = 0; x < image.width(); x++){
            const Color pixel(image.pixel(x, y));
            white += pixel.red() >= 200 && pixel.green() >= 200 && pixel.blue() >= 200;
        }
    }
    const size_t total = image.width() * image.height();
    return total == 0 ? 0 : (double)white / (double)total;
}

std::optional<StoryOptionsColumn> read_options_column(const ImageViewRGB32& frame, size_t row){
    const double left = white_share(frame, options_row_box(row, 800, 250));
    const double middle = white_share(frame, options_row_box(row, 1050, 190));
    const double right = white_share(frame, options_row_box(row, 1240, 310));
    if (std::max({left, middle, right}) < 0.03){
        return std::nullopt;
    }
    if (right >= left && right >= middle){
        return StoryOptionsColumn::RIGHT;
    }
    return middle >= left ? StoryOptionsColumn::MIDDLE : StoryOptionsColumn::LEFT;
}


bool new_game_background(const ImageViewRGB32& frame){
    const ImageStats corner = stats(frame, {96, 32, 192, 32});
    return is_white(corner.average) && all_at_most(corner.stddev, 10);
}

//  The mint green of what is highlighted.
bool is_mint(const ImageViewRGB32& frame, const Box& box){
    const FloatPixel color = stats(frame, box).average;
    return color.g >= 175 && color.g - color.r >= 65 && color.b >= 110;
}


}   //  namespace


StoryScreen read_story_screen(const ImageViewRGB32& frame){
    StoryScreen ret;
    ret.main_menu = main_menu_shows(frame);
    ret.battle_slot = read_battle_slot(frame);
    ret.dialog = read_dialog(frame);
    ret.fade = read_fade(frame);
    ret.save = read_save_screen(frame);
    ret.y_comm = y_comm_shows(frame);
    ret.options = options_show(frame);
    if (ret.options){
        ret.options_row = read_options_row(frame);
        if (ret.options_row){
            ret.options_column = read_options_column(frame, *ret.options_row);
        }
    }
    return ret;
}

bool story_left_overworld(const ImageViewRGB32& frame){
    return read_dialog(frame) != StoryDialog::NONE ||
        read_fade(frame) != StoryFade::NONE ||
        read_battle_slot(frame).has_value();
}

std::optional<size_t> read_new_game_language(const ImageViewRGB32& frame){
    if (!new_game_background(frame)){
        return std::nullopt;
    }
    for (size_t c = 0; c < NEW_GAME_LANGUAGES; c++){
        const int column = (int)(c / NEW_GAME_LANGUAGE_ROWS);
        const int row = (int)(c % NEW_GAME_LANGUAGE_ROWS);
        if (is_mint(frame, {420 + 690 * column, 151 + 120 * row, 380, 9})){
            return c;
        }
    }
    return std::nullopt;
}

std::optional<size_t> read_new_game_look(const ImageViewRGB32& frame){
    if (!new_game_background(frame)){
        return std::nullopt;
    }
    for (size_t c = 0; c < NEW_GAME_LOOKS; c++){
        const int column = (int)(c % NEW_GAME_LOOK_COLUMNS);
        const int row = (int)(c / NEW_GAME_LOOK_COLUMNS);
        if (is_mint(frame, {336 + 340 * column, 110 + 340 * row, 230, 9})){
            return c + 1;
        }
    }
    return std::nullopt;
}

bool new_game_confirm_yes(const ImageViewRGB32& frame){
    return new_game_background(frame) && is_mint(frame, {1000, 480, 250, 9});
}

StoryNewGameScreen read_new_game_screen(const ImageViewRGB32& frame){
    StoryNewGameScreen ret;
    ret.language = read_new_game_language(frame);
    ret.look = read_new_game_look(frame);
    ret.confirm_yes = new_game_confirm_yes(frame);
    return ret;
}



}
}
}
