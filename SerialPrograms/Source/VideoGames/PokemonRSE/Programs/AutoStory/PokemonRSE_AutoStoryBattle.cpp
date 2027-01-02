/*  Pokemon RSE Autostory Battles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <utility>
#include "Common/Cpp/Time.h"
#include "CommonFramework/GlobalSettingsPanel.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "AIPlaysAll/AIPlaysAll_Commentary.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryBattle.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_AutoStoryFight.h"
#include "PokemonRSE_AutoStoryBattle.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

namespace Dex = PokemonFRLG::AutoStoryDex;


////////////////////////////////////////////////////////////////////////////////
//  The screen

namespace StoryBattleScreen{

namespace{

struct Rgb{
    int r;
    int g;
    int b;
    int high() const{ return std::max({r, g, b}); }
    int low() const{ return std::min({r, g, b}); }
};
struct Area{        //  in GBA pixels
    double x;
    double y;
    double width;
    double height;
};

//  The colors, with room for what a capture card makes of them.
//  textbox_0.pal color 15 (106,164,164).
bool is_teal(const Rgb& c){
    return c.r >= 50 && c.r <= 150 && c.g >= 125 && c.g <= 205 && c.b >= 125 && c.b <= 210 && c.g - c.r >= 25 && c.b - c.r >= 25;
}
bool is_window_white(const Rgb& c){
    return c.low() >= 215;
}
//  The letters and the cursor of the menus: text.pal color 13 (74,74,74),
//  textbox_0.pal color 9 (74,65,82), the health box (66,66,66).
bool is_dark(const Rgb& c){
    return c.high() <= 140;
}
//  textbox_0.pal color 1; its shadow is (106,90,115).
bool is_letter_white(const Rgb& c){
    return c.low() >= 190;
}
//  The arrow under a text that waits (graphics/fonts/down_arrow*.png).
bool is_arrow_red(const Rgb& c){
    return c.r >= 180 && c.g <= 100 && c.b <= 100;
}
//  The summary (graphics/summary_screen/tiles.png): the names in the list are
//  white, the new one is (255,189,180), both on (172,222,222).
bool is_list_letter(const Rgb& c){
    return c.r >= 214 && c.g >= 145;
}
bool is_list_blue(const Rgb& c){        //  (82,0,255)
    return c.b >= 190 && c.g <= 70 && c.r <= 140;
}
bool is_list_green(const Rgb& c){       //  (156,222,164)
    return c.g >= 185 && c.g - c.r >= 30 && c.g - c.b >= 25;
}
bool is_list_frame(const Rgb& c){       //  move_select.png (255,82,49)
    return c.r >= 190 && c.g <= 135 && c.b <= 120;
}


//  The health boxes (healthbox_singles_player.png, ..._opponent.png): the line
//  under the upper edge (32,57,0), and (255,255,222) behind the letters.
bool is_box_line(const Rgb& c){
    return c.high() <= 110;
}
bool is_box_light(const Rgb& c){
    return c.r >= 220 && c.g >= 220 && c.b >= 175;
}


class GbaPicture{
public:
    explicit GbaPicture(const ImageViewRGB32& frame)
        : m_game(extract_box_reference(frame, GameSettings::instance().GAME_BOX))
        , m_scale_x((double)m_game.width() / 240)
        , m_scale_y((double)m_game.height() / 160)
    {}

    bool usable() const{
        return m_game.width() >= 240 && m_game.height() >= 160;
    }
    double scale() const{ return m_scale_x; }

    //  The middle of a GBA pixel.
    Rgb pixel(int x, int y) const{
        const size_t cx = std::min((size_t)((x + 0.5) * m_scale_x), m_game.width() - 1);
        const size_t cy = std::min((size_t)((y + 0.5) * m_scale_y), m_game.height() - 1);
        const size_t reach = m_scale_x >= 3 ? 1 : 0;
        int sum[3] = {0, 0, 0};
        int count = 0;
        for (size_t py = cy - std::min(cy, reach); py <= std::min(cy + reach, m_game.height() - 1); py++){
            for (size_t px = cx - std::min(cx, reach); px <= std::min(cx + reach, m_game.width() - 1); px++){
                const uint32_t value = m_game.pixel(px, py);
                sum[0] += (int)((value >> 16) & 0xff);
                sum[1] += (int)((value >> 8) & 0xff);
                sum[2] += (int)(value & 0xff);
                count++;
            }
        }
        return Rgb{sum[0] / count, sum[1] / count, sum[2] / count};
    }
    int count(const Area& area, bool (*test)(const Rgb&)) const{
        int found = 0;
        for (int y = (int)area.y; y < (int)(area.y + area.height); y++){
            for (int x = (int)area.x; x < (int)(area.x + area.width); x++){
                found += test(pixel(x, y)) ? 1 : 0;
            }
        }
        return found;
    }
    double share(const Area& area, bool (*test)(const Rgb&)) const{
        return count(area, test) / (area.width * area.height);
    }
    //  Where the arrow under a text is: it goes up and down by two pixels and
    //  has an outline in the color of the letters (down_arrow_alt.png), so it
    //  is no part of the text. It stands behind the last letter of one of the
    //  two lines of 16 pixels. No width: there is none.
    Area arrow(const Area& area) const{
        int count = 0;
        int left = 0;
        int rows = 0;
        for (int x = (int)area.x; x < (int)(area.x + area.width); x++){
            for (int y = (int)area.y; y < (int)(area.y + area.height); y++){
                if (is_arrow_red(pixel(x, y))){
                    left = count == 0 ? x : left;
                    rows += y - (int)area.y;
                    count++;
                }
            }
        }
        if (count < 4){
            return {0, 0, 0, 0};
        }
        const double line = rows / count >= 16 ? 16 : 0;
        return {left - 1.5, area.y + line, area.x + area.width - left + 1.5, 16};
    }
    std::vector<uint8_t> look(const Area& area, bool (*test)(const Rgb&), const Area& hidden) const{
        std::vector<uint8_t> found;
        found.reserve((size_t)(area.width * area.height));
        for (int y = (int)area.y; y < (int)(area.y + area.height); y++){
            for (int x = (int)area.x; x < (int)(area.x + area.width); x++){
                found.emplace_back(!is_in(hidden, x + 0.5, y + 0.5) && test(pixel(x, y)) ? (uint8_t)1 : (uint8_t)0);
            }
        }
        return found;
    }
    //  Black letters on white in the full resolution, with a white edge
    //  around them.
    ImageRGB32 letters(const Area& area, bool (*test)(const Rgb&), const Area& hidden) const{
        const size_t x0 = (size_t)(area.x * m_scale_x);
        const size_t y0 = (size_t)(area.y * m_scale_y);
        const size_t x1 = std::min((size_t)((area.x + area.width) * m_scale_x), m_game.width());
        const size_t y1 = std::min((size_t)((area.y + area.height) * m_scale_y), m_game.height());
        const size_t edge = (size_t)(3 * m_scale_x);
        ImageRGB32 image(x1 - x0 + 2 * edge, y1 - y0 + 2 * edge);
        image.fill(0xffffffff);
        for (size_t y = y0; y < y1; y++){
            for (size_t x = x0; x < x1; x++){
                const uint32_t value = m_game.pixel(x, y);
                const Rgb color{(int)((value >> 16) & 0xff), (int)((value >> 8) & 0xff), (int)(value & 0xff)};
                if (test(color) && !is_in(hidden, (double)x / m_scale_x, (double)y / m_scale_y)){
                    image.pixel(x - x0 + edge, y - y0 + edge) = 0xff000000;
                }
            }
        }
        return image;
    }

private:
    static bool is_in(const Area& area, double x, double y){
        return x >= area.x && x < area.x + area.width && y >= area.y && y < area.y + area.height;
    }

private:
    ImageViewRGB32 m_game;
    double m_scale_x;
    double m_scale_y;
};


//  The menu cursor (tiles 1 and 2 of the text box, 8 x 16 pixels) at one of
//  some places: the one with its pixels, if the others have none.
int find_cursor(const GbaPicture& picture, const std::vector<Area>& places){
    int best = -1;
    int most = 0;
    int second = 0;
    for (size_t c = 0; c < places.size(); c++){
        const int dark = picture.count(places[c], is_dark);
        if (dark > most){
            second = most;
            most = dark;
            best = (int)c;
        }else{
            second = std::max(second, dark);
        }
    }
    return most >= 12 && second <= most / 3 ? best : -1;
}

//  An HP bar of 48 pixels, the two rows with its color (MoveBattleBarGraphically).
double read_bar(const GbaPicture& picture, int left, int top){
    int filled = 0;
    int empty = 0;
    int wrong = 0;
    for (int c = 0; c < 48; c++){
        const Rgb a = picture.pixel(left + c, top);
        const Rgb b = picture.pixel(left + c, top + 1);
        const Rgb color{(a.r + b.r) / 2, (a.g + b.g) / 2, (a.b + b.b) / 2};
        if (color.high() - color.low() > 50 && color.high() > 150){
            filled++;
            wrong += empty > 0 ? 1 : 0;
        }else if (color.high() < 140 && color.high() - color.low() < 60){
            empty++;
        }else{
            wrong++;
        }
    }
    return wrong > 2 ? -1 : filled / 48.0;
}

//  Whether a health box is there: its dark line, and the three light rows
//  between that and the letters. Without this a black or dark background is an empty HP
//  bar: the evolution keeps the text box and turns the rest black
//  (Task_EvolutionScene in src/evolution_scene.c), and the background after it
//  (building/palette.pal) has the light, but not the line.
//  left, top: where the line is (the box at 12,14 and 126,72, row 3 of it).
bool is_health_box(const GbaPicture& picture, double left, double top){
    return picture.share({left, top, 76, 1}, is_box_line) >= 0.9 && picture.share({left, top + 1, 76, 1}, is_box_line) <= 0.1 &&
        picture.share({left, top + 2, 76, 2}, is_box_light) >= 0.9;
}
bool is_foe_box(const GbaPicture& picture){
    return picture.usable() && is_health_box(picture, 24, 17);
}
//  How many pixels lower than usual the own box is: up to two while an action is
//  chosen (DoBounceEffect). -1: it is not there.
int own_box_drop(const GbaPicture& picture){
    for (int c = 0; c <= 2 && picture.usable(); c++){
        if (is_health_box(picture, 142, 75 + c)){
            return c;
        }
    }
    return -1;
}

//  A digit in the small font of the health boxes, 4 x 7 pixels, by which of its
//  strokes are there: left and right in the rows 1, 2 and 4, the middle of row 3.
//  -1: no digit.
int find_digit(const GbaPicture& picture, int left, int top){
    auto dark = [&](int x, int y){ return is_dark(picture.pixel(left + x, top + y)); };
    if (!dark(0, 0) && !dark(1, 0) && !dark(2, 0) && !dark(3, 0)){
        return -1;
    }
    const std::string strokes = {
        dark(0, 1) ? '#' : '.', dark(3, 1) ? '#' : '.',
        dark(0, 2) ? '#' : '.', dark(3, 2) ? '#' : '.',
        dark(0, 4) ? '#' : '.', dark(3, 4) ? '#' : '.',
        dark(1, 3) || dark(2, 3) ? '#' : '.',
    };
    static const char* const DIGITS[10] = {
        "######.", "......#", "##.#..#", "##.#.##", "#.#.#.#", "#.#..##", "###.###", ".#.#..#", "#######", "####.##",
    };
    for (int c = 0; c < 10; c++){
        if (strokes == DIGITS[c]){
            return c;
        }
    }
    return -1;
}
//  UpdateLvlInHealthbox(): "Lv" (8 pixels) and up to three digits of 5 pixels
//  that end at the same place. "left": where "Lv100" begins.
int read_box_level(const GbaPicture& picture, int left, int top){
    int level = 0;
    int digits = 0;
    int factor = 1;
    for (; digits < 3; digits++, factor *= 10){
        const int digit = find_digit(picture, left + 18 - 5 * digits, top);
        if (digit < 0){
            break;
        }
        level += digit * factor;
    }
    //  The stem of the "L" right before them: nothing is missing.
    const int stem = left + 5 * (3 - digits);
    for (int c = 0; c < 7; c++){
        if (digits == 0 || !is_dark(picture.pixel(stem, top + c))){
            return 0;
        }
    }
    return level >= 1 && level <= 100 && level * 10 >= factor ? level : 0;
}


//  --------------------------------------------------------- Ruby and Sapphire
//  src/battle_bg.c and src/battle_controller_player.c of pret/pokeruby: the text
//  box is Emerald's, but the menus are windows in the frame that the player
//  chose, and their cursor is a red outline around the word, 16 pixels high
//  (src/menu_cursor.c).

//  The outline, (255,99,90) or paler where a picture is soft.
bool is_outline(const Rgb& c){
    return c.r >= 190 && c.r - c.g >= 55 && c.r - c.b >= 55;
}
bool is_not_white(const Rgb& c){
    return c.low() <= 205;
}
//  White, or a little red from the outline in the next row.
bool is_white_at_outline(const Rgb& c){
    return is_window_white(c) || (c.r >= 215 && c.low() >= 130 && std::abs(c.g - c.b) <= 40);
}
//  graphics/interface/status_screen.pal: (82,82,197) under the list and around
//  it, (189,173,238) around the picture.
bool is_ruby_list_blue(const Rgb& c){
    return c.b >= 150 && c.r <= 135 && c.g <= 135 && c.b - c.r >= 60;
}
bool is_ruby_list_violet(const Rgb& c){
    return c.b >= 200 && c.r >= 150 && c.r <= 225 && c.g >= 135 && c.g <= 210 && c.b - c.g >= 25;
}

//  Which of some words has the outline around it. "x", "y": where the word
//  begins, "width": of the outline.
int find_outline(const GbaPicture& picture, const std::vector<Area>& words){
    int best = -1;
    for (size_t c = 0; c < words.size(); c++){
        const Area& word = words[c];
        //  Without the round corners: above, under, left and right.
        const double lines[] = {
            picture.share({word.x + 1, word.y, word.width - 2, 1}, is_outline),
            picture.share({word.x + 1, word.y + 15, word.width - 2, 1}, is_outline),
            picture.share({word.x - 1, word.y + 2, 1, 12}, is_outline),
            picture.share({word.x + word.width, word.y + 2, 1, 12}, is_outline),
        };
        if (*std::min_element(lines, lines + 4) < 0.8){
            continue;
        }
        if (best >= 0){
            return -1;
        }
        best = (int)c;
    }
    return best;
}

//  A window in the player's frame with words in it. Its corners: these tiles
//  (Menu_DrawStdWindowFrame() in src/menu.c). With each of the 20 frames the
//  pixels next to the tiles of the letters are white (the last row of the upper
//  edge, the first one of the lower edge).
bool is_word_window(const GbaPicture& picture, int left, int top, int right, int bottom){
    const Area inside{8.0 * (left + 1), 8.0 * (top + 1), 8.0 * (right - left - 1), 8.0 * (bottom - top - 1)};
    return picture.share({inside.x + 4, inside.y - 1, inside.width - 8, 1}, is_window_white) >= 0.85 &&
        picture.share({inside.x + 4, inside.y + inside.height, inside.width - 8, 1}, is_window_white) >= 0.85 &&
        picture.share(inside, is_window_white) >= 0.55 &&
        picture.count(inside, is_dark) >= 20;
}

//  The digits of these games by the pixels that tell them apart: no two have
//  less than two of those different.
struct DigitShapes{
    int width;
    int height;
    int pixels[10][2];
    const char* digits[10];     //  '#': dark
};
//  -1: no digit. An empty place sets "empty".
int find_digit(const GbaPicture& picture, const DigitShapes& shapes, int left, int top, bool& empty){
    empty = picture.count({(double)left, (double)top, (double)shapes.width, (double)shapes.height}, is_dark) == 0;
    std::string found;
    for (const auto& pixel : shapes.pixels){
        found += is_dark(picture.pixel(left + pixel[0], top + pixel[1])) ? '#' : '.';
    }
    for (int c = 0; c < 10; c++){
        if (found == shapes.digits[c]){
            return c;
        }
    }
    return -1;
}
//  The small ones of the health boxes, and those of the texts.
constexpr DigitShapes BOX_DIGITS{
    4, 7,
    {{0, 2}, {3, 1}, {0, 5}, {0, 3}, {3, 2}, {0, 4}, {3, 3}, {2, 3}, {3, 4}, {3, 6}},
    {
        ".#..#.#.#.", ".......#.#", ".##.#..#.#", ".##.#..##.", "#.##.#.#..",
        "#.##...##.", "####.#.##.", ".#..#..#..", "###.##.##.", "###.#.###.",
    },
};
constexpr DigitShapes TEXT_DIGITS{
    5, 11,
    {{2, 5}, {0, 3}, {4, 5}, {3, 7}, {4, 8}, {0, 10}, {0, 8}, {1, 0}, {2, 2}, {0, 0}},
    {
        "..#.#.....", "#......##.", ".#...#.#..", "#...#..#..", ".#.##.#...",
        ".##.#..#.#", ".##.#.##..", ".......#.#", "##..#.##..", "###.#..#..",
    },
};
//  UpdateLvlInHealthbox(): ":" and up to two digits of 5 pixels each from the
//  left ("Lv" belongs to the picture of the box), 100 without the ":".
//  "left": where the ":" is.
int read_ruby_box_level(const GbaPicture& picture, int left, int top){
    int level = 0;
    int digits = 0;
    bool empty = false;
    for (int c = 0; c < 2; c++){
        const int digit = find_digit(picture, BOX_DIGITS, left + 4 + 5 * c, top, empty);
        if (digit < 0){
            if (!empty){
                return 0;
            }
            break;
        }
        level = level * 10 + digit;
        digits++;
    }
    const int first = find_digit(picture, BOX_DIGITS, left - 1, top, empty);
    if (first == 1){
        return digits == 2 && level == 0 ? 100 : 0;
    }
    auto dark = [&](int y){ return is_dark(picture.pixel(left, top + y)) && is_dark(picture.pixel(left + 1, top + y)); };
    const bool colon = dark(1) && dark(5) && !is_dark(picture.pixel(left, top + 3)) && !is_dark(picture.pixel(left + 1, top + 3));
    return colon && digits > 0 && level > 0 && (digits == 1 || level >= 10) ? level : 0;
}

//  read_picture() where the two differ from Emerald: the bottom of the screen
//  is not black there. True: "ret" is what it is.
bool read_ruby_picture(const GbaPicture& picture, Picture& ret){
    //  The text box above and under the letters. The menus begin right of x 136.
    auto rows = [&](double left, double width, bool (*test)(const Rgb&), double least){
        return picture.share({left, 119, width, 1}, test) >= least && picture.share({left, 152, width, 1}, test) >= least;
    };
    //  In a window with the player's frame only these two rows are white with
    //  each of the 20 frames (graphics/text_window), and the outline is next to them.
    const double WHITE = 0.85;

    if (rows(10, 106, is_teal, 0.9)){
        if (rows(148, 80, is_teal, 0.9)){
            ret.screen = Screen::TEXT;
            ret.arrow = picture.count({16, 120, 206, 32}, is_arrow_red) >= 4;
            //  sub_8023A80(): a window at tiles (24, 8) to (29, 13), "Yes" and "No"
            //  from x 200 on.
            if (picture.share({223, 74, 7, 12}, is_window_white) >= 0.95 && picture.share({223, 90, 7, 12}, is_window_white) >= 0.95 &&
                picture.count({200, 73, 20, 14}, is_dark) >= 8 && picture.count({200, 89, 20, 14}, is_dark) >= 8
            ){
                ret.screen = Screen::YES_NO;
                ret.cursor = find_outline(picture, {{200, 72, 32, 16}, {200, 88, 32, 16}});
                return true;
            }
            //  atk6C_drawlvlupbox(): a window at tiles (11, 0) to (29, 7), over the
            //  foe's health box: three lines from y 8 on, white between them.
            if (picture.share({97, 22, 134, 2}, is_window_white) >= 0.95 && picture.share({97, 38, 134, 2}, is_window_white) >= 0.95 &&
                picture.share({97, 54, 134, 2}, is_window_white) >= 0.95 && picture.count({96, 8, 48, 14}, is_dark) >= 30 &&
                picture.count({96, 24, 48, 14}, is_dark) >= 30 && picture.count({96, 40, 48, 14}, is_dark) >= 30
            ){
                ret.screen = Screen::STATS;
            }
            return true;
        }
        //  The menu at tiles (17, 14) to (29, 19).
        if (rows(142, 92, is_white_at_outline, WHITE)){
            ret.screen = Screen::ACTION_MENU;
            ret.cursor = find_outline(picture, {{144, 120, 42, 16}, {190, 120, 42, 16}, {144, 136, 42, 16}, {190, 136, 42, 16}});
        }
        return true;
    }

    //  The moves at tiles (0, 14) to (21, 19), PP and type at (22, 14) to (29, 19):
    //  between them a line of the frame, elsewhere for each frame.
    if (rows(8, 160, is_white_at_outline, WHITE) && rows(184, 48, is_window_white, WHITE) &&
        picture.count({184, 120, 16, 16}, is_dark) >= 15
    ){
        for (int x = 170; x <= 181; x++){
            if (picture.share({(double)x, 118, 1, 36}, is_not_white) >= 0.9){
                ret.screen = Screen::FIGHT_MENU;
                ret.cursor = find_outline(picture, {{8, 120, 72, 16}, {88, 120, 72, 16}, {8, 136, 72, 16}, {88, 136, 72, 16}});
                return true;
            }
        }
    }

    //  The summary: the blue left and right of the new move and its cursor, the
    //  violet above the picture.
    if (picture.share({82, 98, 3, 13}, is_ruby_list_blue) >= 0.9 && picture.share({235, 98, 4, 13}, is_ruby_list_blue) >= 0.9 &&
        picture.share({4, 20, 72, 10}, is_ruby_list_violet) >= 0.9
    ){
        ret.screen = Screen::MOVE_LIST;
        for (int slot = 0; slot < 5; slot++){
            const double top = 32 + 16 * slot;
            if (picture.share({88, top, 144, 2}, is_list_frame) >= 0.8 && picture.share({88, top + 14, 144, 2}, is_list_frame) >= 0.8){
                ret.cursor = slot;
            }
        }
        return true;
    }
    return false;
}


struct LettersPlace{
    Area area;
    bool (*test)(const Rgb&);
};
Area arrow_at(const GbaPicture& picture, Letters what, const LettersPlace& place){
    const bool text = what == Letters::BATTLE_TEXT || what == Letters::WHITE_BOX_TEXT || what == Letters::PARTY_TEXT;
    return text ? picture.arrow(place.area) : Area{0, 0, 0, 0};
}
LettersPlace letters_place(Letters what, StoryGame game){
    if (game == StoryGame::RUBY_SAPPHIRE){
        switch (what){
        //  The outline of the cursor is no dark color.
        case Letters::MOVE_1:       return {{8, 121, 72, 14}, is_dark};
        case Letters::MOVE_2:       return {{88, 121, 72, 14}, is_dark};
        case Letters::MOVE_3:       return {{8, 137, 72, 14}, is_dark};
        case Letters::MOVE_4:       return {{88, 137, 72, 14}, is_dark};
        //  From tile (15, 4) on: it is white left and right of the names.
        case Letters::LIST_1:       return {{120, 34, 72, 12}, is_list_letter};
        case Letters::LIST_2:       return {{120, 50, 72, 12}, is_list_letter};
        case Letters::LIST_3:       return {{120, 66, 72, 12}, is_list_letter};
        case Letters::LIST_4:       return {{120, 82, 72, 12}, is_list_letter};
        case Letters::LIST_5:       return {{120, 98, 72, 12}, is_list_letter};
        default:
            break;
        }
    }
    switch (what){
    case Letters::BATTLE_TEXT:      return {{16, 120, 208, 32}, is_letter_white};
    case Letters::WHITE_BOX_TEXT:   return {{8, 120, 224, 32}, is_dark};
    //  The inside of the window at tiles (3, 14) to (26, 19), see read_picture().
    case Letters::PARTY_TEXT:       return {{32, 120, 176, 32}, is_dark};
    //  UpdateNickInHealthbox(), UpdateLvlInHealthbox(): the text begins at
    //  row 3 of its window, letters from row 5 on. The own box goes up and
    //  down by two pixels while an action is chosen (BOUNCE_HEALTHBOX).
    case Letters::FOE_NAME:         return {{19, 19, 57, 11}, is_dark};
    case Letters::FOE_LEVEL:        return {{76, 19, 26, 11}, is_dark};
    case Letters::OWN_NAME:         return {{141, 77, 57, 12}, is_dark};
    case Letters::OWN_LEVEL:        return {{198, 77, 26, 12}, is_dark};
    //  B_WIN_MOVE_NAME_1 to 4.
    case Letters::MOVE_1:           return {{16, 121, 64, 15}, is_dark};
    case Letters::MOVE_2:           return {{88, 121, 64, 15}, is_dark};
    case Letters::MOVE_3:           return {{16, 137, 64, 15}, is_dark};
    case Letters::MOVE_4:           return {{88, 137, 64, 15}, is_dark};
    //  PSS_DATA_WINDOW_MOVE_NAMES, without the rows with the frame of the cursor.
    case Letters::LIST_1:           return {{119, 34, 74, 12}, is_list_letter};
    case Letters::LIST_2:           return {{119, 50, 74, 12}, is_list_letter};
    case Letters::LIST_3:           return {{119, 66, 74, 12}, is_list_letter};
    case Letters::LIST_4:           return {{119, 82, 74, 12}, is_list_letter};
    case Letters::LIST_5:           return {{119, 98, 74, 12}, is_list_letter};
    }
    return {{16, 120, 208, 32}, is_letter_white};
}

}


const char* screen_name(Screen screen){
    switch (screen){
    case Screen::OTHER:         return "no part of a battle";
    case Screen::BLACK:         return "black";
    case Screen::TEXT:          return "the battle text";
    case Screen::ACTION_MENU:   return "the battle menu";
    case Screen::FIGHT_MENU:    return "the FIGHT menu";
    case Screen::YES_NO:        return "a YES/NO question";
    case Screen::STATS:         return "the stats of the new level";
    case Screen::MOVE_LIST:     return "the list of moves";
    case Screen::WHITE_TEXT:    return "a white text box";
    case Screen::WHITE_YES_NO:  return "a YES/NO question in a white text box";
    }
    return "";
}

Picture read_picture(const ImageViewRGB32& frame, StoryGame game){
    Picture ret;
    const GbaPicture picture(frame);
    if (!picture.usable()){
        return ret;
    }

    int high = 0;
    int colored = 0;
    for (int y = 4; y < 160; y += 8){
        for (int x = 4; x < 240; x += 8){
            const Rgb color = picture.pixel(x, y);
            high = std::max(high, color.high());
            colored += y < 112 && !is_window_white(color) ? 1 : 0;
        }
    }
    if (high <= 30){
        ret.screen = Screen::BLACK;
        return ret;
    }
    const bool ruby = game == StoryGame::RUBY_SAPPHIRE;
    if (ruby && read_ruby_picture(picture, ret)){
        return ret;
    }

    //  The rows of the box above and under the letters: 118 to 120, 152 and 153.
    auto rows = [&](double left, double width, bool (*test)(const Rgb&)){
        return picture.share({left, 118, width, 3}, test) >= 0.9 && picture.share({left, 152, width, 2}, test) >= 0.9;
    };

    //  The menus are windows in the frame that the player chose. Inside of it,
    //  above and under the letters, they are white with each of the 20 frames.
    auto window_rows = [&](double left, double width){
        return picture.share({left, 120, width, 1}, is_window_white) >= 0.9 &&
            picture.share({left, 151, width, 1}, is_window_white) >= 0.9;
    };

    if (!ruby && rows(10, 106, is_teal)){
        if (rows(148, 80, is_teal)){
            ret.screen = Screen::TEXT;
            ret.arrow = picture.count({16, 120, 206, 32}, is_arrow_red) >= 4;
            //  HandleBattleWindow(YESNOBOX_X_Y), B_WIN_YESNO: "Yes" and "No"
            //  end before x 226. All white without words is the flash at the end
            //  of an evolution (EvolutionSparkles_SprayAndFlash).
            if (picture.share({227, 72, 4, 32}, is_window_white) >= 0.95 &&
                picture.share({201, 88, 30, 2}, is_window_white) >= 0.95 &&
                picture.count({208, 73, 18, 15}, is_dark) >= 8 && picture.count({208, 89, 18, 15}, is_dark) >= 8
            ){
                ret.screen = Screen::YES_NO;
                ret.cursor = find_cursor(picture, {{200, 72, 7, 16}, {200, 88, 7, 16}});
            }
            return ret;
        }
        //  B_WIN_ACTION_MENU: the prompt left, the menu right.
        if (window_rows(128, 105)){
            ret.screen = Screen::ACTION_MENU;
            ret.cursor = find_cursor(picture, {{128, 120, 7, 16}, {184, 120, 7, 16}, {128, 136, 7, 16}, {184, 136, 7, 16}});
            return ret;
        }
        //  Cmd_drawlvlupbox: a window over the right end of the text box. The
        //  names of the stats end before x 194, the numbers begin at 208. Between
        //  the lines it is white over its whole width.
        if (picture.share({196, 64, 11, 88}, is_window_white) >= 0.95 &&
            picture.share({153, 78, 78, 3}, is_window_white) >= 0.95 && picture.share({153, 138, 78, 3}, is_window_white) >= 0.95
        ){
            ret.screen = Screen::STATS;
            return ret;
        }
        return ret;
    }

    //  Between the moves and the PP a line of the frame, elsewhere for each frame.
    //  "TYPE/" is always dark, "PP" is not.
    if (!ruby && window_rows(8, 144) && window_rows(168, 64) && picture.count({168, 137, 24, 14}, is_dark) >= 20){
        for (int x = 152; x < 168; x++){
            if (picture.share({(double)x, 118, 1, 36}, is_not_white) >= 0.9){
                ret.screen = Screen::FIGHT_MENU;
                ret.cursor = find_cursor(picture, {{8, 120, 7, 16}, {80, 120, 7, 16}, {8, 136, 7, 16}, {80, 136, 7, 16}});
                return ret;
            }
        }
    }

    //  The summary: the dark blue under the list, the green around the picture.
    if (!ruby && picture.share({86, 152, 148, 5}, is_list_blue) >= 0.9 && picture.share({5, 22, 70, 6}, is_list_green) >= 0.9){
        ret.screen = Screen::MOVE_LIST;
        for (int slot = 0; slot < 5; slot++){
            const double top = 32 + 16 * slot;
            if (picture.share({86, top, 148, 2}, is_list_frame) >= 0.8 && picture.share({86, top + 14, 148, 2}, is_list_frame) >= 0.8){
                ret.cursor = slot;
            }
        }
        return ret;
    }

    //  DrawDialogueFrame() in the field, WIN_MSG of the party menu: white from
    //  x 8 to 231, the letters from row 123 on. A flash is white everywhere.
    if (colored >= 40 && picture.share({8, 120, 224, 2}, is_window_white) >= 0.95 &&
        picture.share({8, 151, 224, 1}, is_window_white) >= 0.85 &&
        picture.share({8, 120, 224, 32}, is_window_white) >= 0.55
    ){
        ret.screen = Screen::WHITE_TEXT;
        ret.arrow = picture.count({8, 120, 224, 32}, is_arrow_red) >= 4;
        if (ruby){
            //  DisplayYesNoMenu(20, 8): "YES" and "NO" from x 168 on.
            if (picture.share({196, 74, 10, 12}, is_window_white) >= 0.95 && picture.share({196, 90, 10, 12}, is_window_white) >= 0.95 &&
                picture.count({168, 73, 22, 14}, is_dark) >= 8 && picture.count({168, 89, 22, 14}, is_dark) >= 8
            ){
                ret.screen = Screen::WHITE_YES_NO;
                ret.cursor = find_outline(picture, {{168, 72, 40, 16}, {168, 88, 40, 16}});
            }
            return ret;
        }
        //  sPartyMenuYesNoWindowTemplate, sYesNo_WindowTemplates: tiles 21 to
        //  25, 9 to 12. The cursor is a letter there.
        if (picture.share({198, 72, 9, 32}, is_window_white) >= 0.95 && picture.share({168, 72, 40, 1}, is_window_white) >= 0.95){
            const int upper = picture.count({168, 73, 7, 15}, is_dark);
            const int lower = picture.count({168, 89, 7, 14}, is_dark);
            ret.screen = Screen::WHITE_YES_NO;
            ret.cursor = upper >= 8 && lower == 0 ? 0 : lower >= 8 && upper == 0 ? 1 : -1;
        }
        return ret;
    }

    //  The party menu of Ruby and Sapphire has no such box: its words are in a
    //  window at tiles (3, 14) to (26, 19), and its YES/NO is at (23, 8) to
    //  (29, 13) (src/party_menu.c, DisplayPartyMenuMessage() and DisplayYesNoMenu(23, 8, 1)).
    if (ruby && colored >= 40 && is_word_window(picture, 3, 14, 26, 19)){
        ret.screen = Screen::WHITE_TEXT;
        ret.party = true;
        ret.arrow = picture.count({32, 120, 176, 32}, is_arrow_red) >= 4;
        if (picture.share({220, 74, 10, 12}, is_window_white) >= 0.95 && picture.share({220, 90, 10, 12}, is_window_white) >= 0.95 &&
            picture.count({192, 73, 22, 14}, is_dark) >= 8 && picture.count({192, 89, 22, 14}, is_dark) >= 8
        ){
            ret.screen = Screen::WHITE_YES_NO;
            ret.cursor = find_outline(picture, {{192, 72, 40, 16}, {192, 88, 40, 16}});
        }
    }
    return ret;
}


double read_foe_hp(const ImageViewRGB32& frame){
    const GbaPicture picture(frame);
    return is_foe_box(picture) ? read_bar(picture, 52, 33) : -1;
}
double read_own_hp(const ImageViewRGB32& frame){
    const GbaPicture picture(frame);
    const int drop = own_box_drop(picture);
    return drop < 0 ? -1 : read_bar(picture, 174, 91 + drop);
}
int read_foe_level(const ImageViewRGB32& frame, StoryGame game){
    const GbaPicture picture(frame);
    if (!is_foe_box(picture)){
        return 0;
    }
    return game == StoryGame::EMERALD ? read_box_level(picture, 76, 21) : read_ruby_box_level(picture, 85, 22);
}
int read_own_level(const ImageViewRGB32& frame, StoryGame game){
    const GbaPicture picture(frame);
    const int drop = own_box_drop(picture);
    if (drop < 0){
        return 0;
    }
    return game == StoryGame::EMERALD ? read_box_level(picture, 198, 79 + drop) : read_ruby_box_level(picture, 207, 80 + drop);
}


PpColor read_pp_color(const ImageViewRGB32& frame){
    const GbaPicture picture(frame);
    if (!picture.usable()){
        return PpColor::UNKNOWN;
    }
    //  "PP" and the numbers, upper row of the window: text_pp.pal.
    int counts[4] = {0, 0, 0, 0};
    for (int y = 122; y < 135; y++){
        for (int x = 168; x < 232; x++){
            const Rgb c = picture.pixel(x, y);
            if (c.high() <= 125){
                counts[0]++;                                    //  (74,74,74)
            }else if (c.r >= 185 && c.g <= 70 && c.b <= 90){
                counts[3]++;                                    //  (230,24,0)
            }else if (c.r >= 215 && c.g >= 95 && c.g <= 165 && c.b <= 80){
                counts[2]++;                                    //  (255,131,0)
            }else if (c.r >= 175 && c.g >= 170 && c.b <= 80){
                counts[1]++;                                    //  (213,197,0)
            }
        }
    }
    const int best = (int)(std::max_element(counts, counts + 4) - counts);
    if (counts[best] < 15){
        return PpColor::UNKNOWN;
    }
    static const PpColor COLORS[] = {PpColor::PLENTY, PpColor::HALF, PpColor::QUARTER, PpColor::EMPTY};
    return COLORS[best];
}
int pp_from_color(PpColor color, int max_pp, int left){
    //  GetCurrentPPToMaxPPState() in src/battle_message.c.
    int low = 0;
    int high = max_pp;
    switch (color){
    case PpColor::UNKNOWN:
        break;
    case PpColor::EMPTY:
        high = 0;
        break;
    case PpColor::QUARTER:
        low = 1;
        high = max_pp <= 7 ? 1 : max_pp / 4;
        break;
    case PpColor::HALF:
        low = max_pp <= 7 ? 2 : max_pp / 4 + 1;
        high = max_pp <= 7 ? 2 : max_pp / 2;
        break;
    case PpColor::PLENTY:
        low = max_pp <= 2 ? 2 : max_pp <= 7 ? 3 : max_pp / 2 + 1;
        low = std::min(low, max_pp);
        break;
    }
    return std::clamp(left, std::min(low, high), high);
}
bool read_pp_numbers(const ImageViewRGB32& frame, int& left, int& max_pp){
    const GbaPicture picture(frame);
    if (!picture.usable()){
        return false;
    }
    //  MoveSelectionDisplayPpNumber(): "PP", then two digits, "/" and two digits from x 202 on, 6
    //  pixels each. A number below 10 has nothing before it.
    auto number = [&](int x, int& value){
        bool empty = false;
        const int tens = find_digit(picture, TEXT_DIGITS, x, 122, empty);
        if (tens < 0 && !empty){
            return false;
        }
        const int ones = find_digit(picture, TEXT_DIGITS, x + 6, 122, empty);
        value = 10 * std::max(tens, 0) + ones;
        return ones >= 0 && tens != 0;
    };
    int a = 0;
    int b = 0;
    if (!number(202, a) || !number(220, b) || b == 0 || a > b){
        return false;
    }
    left = a;
    max_pp = b;
    return true;
}


int read_start_menu_row(const ImageViewRGB32& frame){
    const GbaPicture picture(frame);
    if (!picture.usable()){
        return -1;
    }
    //  start_menu.c, InitStartMenuMultistep(): the words begin at tile (23, 2),
    //  the outline is 6 tiles wide. Eight lines at most.
    std::vector<Area> lines;
    for (int row = 0; row < 8; row++){
        lines.emplace_back(Area{184, 16.0 + 16 * row, 48, 16});
    }
    return find_outline(picture, lines);
}
int read_start_menu_lines(const ImageViewRGB32& frame){
    const GbaPicture picture(frame);
    if (!picture.usable()){
        return 0;
    }
    //  Dark letters in each line, and white under the last one, where a longer
    //  menu has the letters of its next line.
    for (int lines = 0; lines <= 8; lines++){
        const double top = 16.0 + 16 * lines;
        if (picture.share({185, top + 2, 46, 4}, is_window_white) >= 0.97){
            return lines >= 5 ? lines : 0;
        }
        if (picture.count({184, top + 1, 48, 14}, is_dark) < 15){
            return 0;
        }
    }
    return 0;
}


int read_outline_line(const ImageViewRGB32& frame, int x, int y, int width, int lines){
    const GbaPicture picture(frame);
    if (!picture.usable()){
        return -1;
    }
    std::vector<Area> places;
    for (int line = 0; line < lines; line++){
        places.emplace_back(Area{(double)x, y + 16.0 * line, (double)width, 16});
    }
    return find_outline(picture, places);
}
WindowWords read_window_words(const ImageViewRGB32& frame, int left, int top, int right, int bottom){
    WindowWords ret;
    const GbaPicture picture(frame);
    if (!picture.usable() || !is_word_window(picture, left, top, right, bottom)){
        return ret;
    }
    //  Not a wider window, a white wall or a flash: the tiles left and right of
    //  it are not white too.
    const double beside = 8.0 * (top + 1);
    const double height = 8.0 * (bottom - top - 1);
    if ((left > 0 && picture.share({8.0 * left - 8, beside, 8, height}, is_window_white) > 0.7) ||
        (right < 29 && picture.share({8.0 * right + 8, beside, 8, height}, is_window_white) > 0.7)
    ){
        return ret;
    }
    ret.shown = true;
    ret.arrow = picture.count(
        {8.0 * (left + 1), beside, 8.0 * (right - left - 1), height}, is_arrow_red
    ) >= 4;
    return ret;
}


ImageRGB32 letters_picture(const ImageViewRGB32& frame, Letters what, StoryGame game){
    const LettersPlace place = letters_place(what, game);
    const GbaPicture picture(frame);
    return picture.letters(place.area, place.test, arrow_at(picture, what, place));
}
std::vector<uint8_t> letters_look(const ImageViewRGB32& frame, Letters what, StoryGame game){
    const LettersPlace place = letters_place(what, game);
    const GbaPicture picture(frame);
    return picture.usable() ? picture.look(place.area, place.test, arrow_at(picture, what, place)) : std::vector<uint8_t>();
}
std::string read_letters(const ImageViewRGB32& frame, Letters what, StoryGame game){
    const GbaPicture picture(frame);
    if (!picture.usable()){
        return std::string();
    }
    const LettersPlace place = letters_place(what, game);
    return PokemonFRLG::read_story_letters(
        Language::English, picture.letters(place.area, place.test, arrow_at(picture, what, place)), picture.scale()
    );
}


}


////////////////////////////////////////////////////////////////////////////////
//  The words

namespace StoryBattleText{

namespace{

//  Letters and digits only, lower case, and the ones that a text recognition
//  takes for each other in this font are the same: "Lv. 1O!" is "lvlo".
char fold_letter(char c){
    c = (char)std::tolower((unsigned char)c);
    switch (c){
    case 'i':
    case '1':
    case '|':
        return 'l';
    case '0':
        return 'o';
    case '5':
        return 's';
    case '8':
        return 'b';
    case '2':
        return 'z';
    default:
        return std::isalnum((unsigned char)c) ? c : '\0';
    }
}
std::string fold(const std::string& text){
    std::string ret;
    for (char c : text){
        const char letter = fold_letter(c);
        if (letter != '\0'){
            ret += letter;
        }
    }
    return ret;
}

//  Letters that look much the same in the small fonts of the health boxes and
//  the FIGHT menu: MUK was read as "hue", JYNX as "jvnh".
bool look_alike(char a, char b){
    for (const char* group : {"ahmnxw", "kerbpfg", "uvwyj", "odqcgu", "ltz", "sbgez"}){
        const std::string letters = group;
        if (letters.find(a) != std::string::npos && letters.find(b) != std::string::npos){
            return true;
        }
    }
    return false;
}
//  Two for each letter that is wrong, missing or too much, one for a letter
//  that only looks like the right one.
int distance(const std::string& a, const std::string& b){
    std::vector<int> row(b.size() + 1);
    for (size_t c = 0; c <= b.size(); c++){
        row[c] = 2 * (int)c;
    }
    for (size_t r = 1; r <= a.size(); r++){
        int diagonal = row[0];
        row[0] = 2 * (int)r;
        for (size_t c = 1; c <= b.size(); c++){
            const int above = row[c];
            const int change = a[r - 1] == b[c - 1] ? 0 : look_alike(a[r - 1], b[c - 1]) ? 1 : 2;
            row[c] = std::min({above + 2, row[c - 1] + 2, diagonal + change});
            diagonal = above;
        }
    }
    return row[b.size()];
}

//  Where a phrase is in a folded text, with a letter wrong for each six.
struct Found{
    bool found = false;
    size_t begin = 0;
    size_t end = 0;
    explicit operator bool() const{ return found; }
};
Found find_phrase(const std::string& text, const char* words){
    const std::string phrase = fold(words);
    //  row[c]: the fewest changes to make the phrase so far of a part of the
    //  text that ends at c, start[c]: where that part begins.
    std::vector<int> row(text.size() + 1, 0);
    std::vector<size_t> start(text.size() + 1);
    for (size_t c = 0; c <= text.size(); c++){
        start[c] = c;
    }
    for (size_t r = 1; r <= phrase.size(); r++){
        int diagonal = row[0];
        size_t diagonal_start = start[0];
        row[0] = (int)r;
        for (size_t c = 1; c <= text.size(); c++){
            const int above = row[c];
            const size_t above_start = start[c];
            int best = diagonal + (phrase[r - 1] == text[c - 1] ? 0 : 1);
            size_t best_start = diagonal_start;
            if (above + 1 < best){
                best = above + 1;
                best_start = above_start;
            }
            if (row[c - 1] + 1 < best){
                best = row[c - 1] + 1;
                best_start = start[c - 1];
            }
            row[c] = best;
            start[c] = best_start;
            diagonal = above;
            diagonal_start = above_start;
        }
    }
    Found ret;
    int best = (int)(phrase.size() / 6) + 1;
    for (size_t c = 1; c <= text.size(); c++){
        if (row[c] < best){
            best = row[c];
            ret.found = true;
            ret.begin = start[c];
            ret.end = c;
        }
    }
    return ret;
}

//  The name in a list that is nearest to what was read: at most a letter in
//  three wrong, and no other name as near.
class NameSearch{
public:
    explicit NameSearch(const std::string& read) : m_read(fold(read)) {}
    void test(const std::string& name){
        const std::string folded = fold(name);
        if (m_read.empty() || folded.empty()){
            return;
        }
        const int value = distance(m_read, folded);
        if (value * 3 > 2 * (int)std::max(folded.size(), m_read.size())){
            return;
        }
        if (m_best.empty() || value < m_distance){
            m_best = name;
            m_distance = value;
            m_unique = true;
        }else if (value == m_distance && name != m_best){
            m_unique = false;
        }
    }
    std::string result() const{
        return m_unique ? m_best : std::string();
    }
private:
    std::string m_read;
    std::string m_best;
    int m_distance = 0;
    bool m_unique = false;
};

//  Who a text begins with: "Foe GEODUDE", "Wild GEODUDE" or the lead.
Who who_is(const std::string& folded, const std::vector<std::string>& own){
    for (const char* prefix : {"foe", "wild"}){
        const std::string word = fold(prefix);
        const std::string start = folded.substr(0, word.size());
        //  "Will ... change POKeMON?" is not a wild one.
        if (folded.size() > word.size() + 2 && start != fold("will") && distance(start, word) <= (word.size() > 3 ? 2 : 0)){
            return Who::FOE;
        }
    }
    for (const std::string& name : own){
        const std::string word = fold(name);
        if (!word.empty() && folded.size() + 1 >= word.size() &&
            distance(folded.substr(0, word.size()), word) * 3 <= 2 * (int)word.size()
        ){
            return Who::OWN;
        }
    }
    return Who::UNKNOWN;
}

}


std::string closest_move(const std::string& read, const std::vector<std::string>& likely){
    NameSearch search(read);
    for (const std::string& name : likely){
        search.test(name);
    }
    if (!search.result().empty()){
        return search.result();
    }
    NameSearch all(read);
    for (const Dex::MoveInfo& move : Dex::moves()){
        all.test(move.name);
    }
    return all.result();
}
std::string closest_species(const std::string& read){
    NameSearch search(read);
    for (const Dex::SpeciesInfo& species : Dex::species()){
        search.test(species.name);
    }
    return search.result();
}

std::string sure_starter(const std::string& read){
    //  Nearer to it than to any other species, and half of the letters right:
    //  the nine names are at least six letters apart from each other.
    const std::string species = closest_species(read);
    for (const char* starter : {"TREECKO", "TORCHIC", "MUDKIP"}){
        for (int level : {5, 16, 36}){
            const std::string name = StoryFight::lead_species_name(starter, level);
            if (name == species && distance(fold(read), fold(name)) * 2 <= (int)name.size()){
                return name;
            }
        }
    }
    return std::string();
}

int read_level(const std::string& read){
    std::string lower;
    for (char c : read){
        lower += (char)std::tolower((unsigned char)c);
    }
    size_t at = 0;
    for (const char* sign : {"lv", "ly", "lu", "iv", "1v", "|v", "l.v"}){
        const size_t found = lower.rfind(sign);
        if (found != std::string::npos){
            at = found + std::string(sign).size();
            break;
        }
    }
    int number = 0;
    int digits = 0;
    for (; at < lower.size() && digits < 3; at++){
        int digit = -1;
        switch (lower[at]){
        case 'o':
        case 'q':
            digit = 0;
            break;
        case 'l':
        case 'i':
        case '|':
            digit = 1;
            break;
        case 'z':
            digit = 2;
            break;
        case 's':
            digit = 5;
            break;
        case 'b':
            digit = 8;
            break;
        case 'e':
        case '\xce':            //  A 6 was read as the Greek "\xce\xbe".
            digit = 6;
            break;
        case '\xbe':
            continue;
        default:
            if (lower[at] >= '0' && lower[at] <= '9'){
                digit = lower[at] - '0';
            }
        }
        if (digit >= 0){
            number = number * 10 + digit;
            digits++;
        }else if (digits > 0 && lower[at] != ' '){
            break;
        }
    }
    //  "12!" read as "121".
    return number > 100 ? number / 10 : number;
}


Message understand(const std::string& read, const std::vector<std::string>& own){
    const std::string text = fold(read);
    Message ret;
    if (text.empty()){
        return ret;
    }
    ret.who = who_is(text, own);
    auto says = [&](const char* words){ return find_phrase(text, words); };
    auto after = [&](const Found& found){ return text.substr(found.end); };

    //  The texts of src/battle_message.c, src/evolution_scene.c (the same ones)
    //  and src/party_menu.c.
    if (says("whited out") || says("is out of usable")){
        ret.kind = Kind::OUT_OF_POKEMON;
        return ret;
    }
    if (says("there's no running") || says("running from a trainer")){
        ret.kind = Kind::TRAINER_NO_RUN;
        return ret;
    }
    if (Found found = says("doesn't affect")){
        ret.kind = Kind::NO_EFFECT;
        ret.who = who_is(after(found), own);
        return ret;
    }
    //  LEVITATE and WONDER GUARD (gMissStringIds): it stays like that.
    if (says("moves miss with") || says("avoided damage with")){
        ret.kind = Kind::NO_EFFECT;
        return ret;
    }
    if (says("attack missed") || says("avoided the attack") || says("evaded the attack") ||
        says("protected itself") || says("substitute took damage")
    ){
        ret.kind = Kind::MISSED;
        return ret;
    }
    //  The texts before "X used Y!" (CANCELLER_* of AtkCanceller_UnableToUseMove);
    //  after "is confused!" and "is in love" the move may still come.
    for (const char* words : {
        "fast asleep", "frozen solid", "it can't move", "immobilized by love", "is in love with",
        "flinched", "is confused", "must recharge", "loafing around"
    }){
        if (says(words)){
            ret.kind = Kind::HELD_BACK;
            return ret;
        }
    }
    if (says("had no effect") || says("but it failed")){
        ret.kind = Kind::FAILED;
        return ret;
    }
    if (says("no pp left")){
        ret.kind = Kind::NO_PP;
        return ret;
    }
    if (says("no moves left")){
        ret.kind = Kind::NO_MOVES;
        return ret;
    }
    if (says("due to the torment")){
        ret.kind = Kind::REFUSED_ONCE;
        return ret;
    }
    if (says("is disabled") || says("after the taunt") || says("the sealed") || says("allows the use of only")){
        ret.kind = Kind::REFUSED;
        return ret;
    }
    //  (PROF. BIRCH: "Don't leave me like this!" in Emerald, "D-don't leave me
    //  here like this!" in Ruby and Sapphire.)
    if (says("prevents escape") || says("don't leave me like") || says("don't leave me here") || says("can't escape now")){
        ret.kind = Kind::TRAPPED;
        return ret;
    }
    if (Found found = says("can't escape")){
        ret.kind = found.begin == 0 ? Kind::CANNOT_ESCAPE : Kind::TRAPPED;
        return ret;
    }
    //  FORESIGHT, ODOR SLEUTH and DROUGHT: "identified" has "fled" in it once
    //  every i is an l.
    if (says("identified") || says("intensified")){
        return ret;
    }
    if (says("got away safely") || says("fled using") || says("fled from") || says("fled")){
        ret.kind = Kind::ESCAPED;
        return ret;
    }

    if (says("knows four moves") || says("more than four moves")){
        return ret;
    }
    if (Found found = says("grew to")){
        ret.kind = Kind::LEVEL_UP;
        ret.number = read_level(after(found));
        return ret;
    }
    if (Found found = says("trying to learn")){
        ret.kind = Kind::OFFERED;
        ret.name = closest_move(after(found));
        return ret;
    }
    if (Found found = says("wants to learn the move")){
        ret.kind = Kind::OFFERED;
        ret.name = closest_move(after(found));
        return ret;
    }
    if (says("delete a move to") || says("a move be deleted")){
        ret.kind = Kind::DELETE_QUESTION;
        Found found = says("make room for");
        if (!found){
            found = says("replaced with");
        }
        if (found){
            ret.name = closest_move(after(found));
        }
        return ret;
    }
    if (says("stop learning") || says("stop trying to teach")){
        ret.kind = Kind::STOP_QUESTION;
        return ret;
    }
    if (says("did not learn")){
        ret.kind = Kind::NOT_LEARNED;
        return ret;
    }
    if (says("should be forgotten")){
        ret.kind = Kind::WHICH_MOVE;
        return ret;
    }
    if (says("can't be forgotten")){
        ret.kind = Kind::HM_KEPT;
        return ret;
    }
    if (says("not compatible") || says("can't be learned") || says("already knows")){
        ret.kind = Kind::NOT_POSSIBLE;
        return ret;
    }
    if (says("is evolving")){
        ret.kind = Kind::EVOLVING;
        return ret;
    }
    if (Found found = says("evolved into")){
        ret.kind = Kind::EVOLVED;
        ret.name = closest_species(after(found));
        return ret;
    }
    if (says("change pokemon")){
        ret.kind = Kind::CHANGE_QUESTION;
        return ret;
    }
    if (says("like to battle")){
        ret.kind = Kind::TRAINER;
        return ret;
    }
    if (Found found = says("sent out")){
        ret.kind = Kind::SENT_OUT;
        ret.name = closest_species(after(found));
        return ret;
    }
    if (Found found = says("appeared")){
        Found wild = says("wild");
        if (wild && wild.end < found.begin){
            ret.kind = Kind::WILD_APPEARED;
            ret.name = closest_species(text.substr(wild.end, found.begin - wild.end));
        }
        return ret;
    }
    if (says("player defeated") || says("for winning")){
        ret.kind = Kind::TRAINER_BEATEN;
        return ret;
    }
    if (says("fainted")){
        ret.kind = Kind::FAINTED;
        return ret;
    }
    if (Found found = says("learned")){
        ret.kind = Kind::LEARNED;
        ret.name = closest_move(after(found));
        return ret;
    }
    if (says("confused")){
        return ret;
    }
    if (Found found = says("used")){
        ret.kind = Kind::USED;
        ret.name = closest_move(after(found));
        return ret;
    }
    return ret;
}

}


////////////////////////////////////////////////////////////////////////////////
//  The memory

void StoryBattleMemory::healed(){
    for (int& used : pp_used){
        used = 0;
    }
}
void StoryBattleMemory::forget_moves(){
    moves_read = false;
    look.clear();
}
int StoryBattleMemory::pp_left(int slot) const{
    if (slot < 0 || slot >= 4 || moves[slot].empty()){
        return 0;
    }
    const int move = StoryFight::find_move(moves[slot]);
    const int max = move < 0 ? 5 : (int)Dex::moves()[(size_t)move].pp;
    return std::max(0, max - pp_used[slot]);
}

namespace{

//  A move that hurts: STRUGGLE and the like are never in the list.
bool does_damage(const std::string& name){
    const int move = StoryFight::find_move(name);
    if (move < 0){
        return false;
    }
    const Dex::MoveClass kind = Dex::moves()[(size_t)move].move_class;
    return kind != Dex::MoveClass::STATUS && kind != Dex::MoveClass::AVOID;
}

}

bool low_on_damage_pp(const StoryBattleMemory& memory, int* left, int* total){
    int sum_left = 0;
    int sum_total = 0;
    for (int c = 0; c < 4; c++){
        if (memory.moves_read && does_damage(memory.moves[c])){
            sum_left += memory.pp_left(c);
            sum_total += (int)Dex::moves()[(size_t)StoryFight::find_move(memory.moves[c])].pp;
        }
    }
    if (left != nullptr){
        *left = sum_left;
    }
    if (total != nullptr){
        *total = sum_total;
    }
    return sum_total > 0 && sum_left * 4 <= sum_total;
}


////////////////////////////////////////////////////////////////////////////////
//  The player

namespace{

using namespace std::chrono_literals;
using StoryBattleScreen::Letters;
using StoryBattleScreen::Picture;
using StoryBattleScreen::PpColor;
using StoryBattleScreen::Screen;
using StoryBattleText::Kind;
using StoryBattleText::Message;
using StoryBattleText::Who;

std::string percent(double share){
    return share < 0 ? "?" : std::to_string((int)std::lround(share * 100)) + "%";
}
size_t differences(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b){
    if (a.size() != b.size()){
        return std::max(a.size(), b.size());
    }
    size_t count = 0;
    for (size_t c = 0; c < a.size(); c++){
        count += a[c] != b[c] ? 1 : 0;
    }
    return count;
}


//  Reads the texts and answers what is asked about a new move: the part that a
//  battle and a TM have in common.
class StoryTextPlayer{
public:
    StoryTextPlayer(
        ConsoleHandle& console, ProControllerContext& context,
        const std::string& starter, StoryBattleMemory& memory, int level, StoryGame game
    )
        : m_console(console)
        , m_context(context)
        , m_game(game)
        , m_starter(starter)
        , m_memory(memory)
        , m_level(level)
        , m_own{
            StoryFight::lead_species_name(starter, 5), StoryFight::lead_species_name(starter, 16),
            StoryFight::lead_species_name(starter, 36)
        }
    {
        if (starter.empty()){
            m_own.clear();
        }
    }

protected:
    ~StoryTextPlayer() = default;

    void log(const std::string& text, Color color = Color()) const{
        m_console.log(text, color);
    }
    [[noreturn]] void fail(const std::string& text) const{
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::NO_ERROR_REPORT, text, m_console);
    }
    //  The picture now, never an empty one.
    VideoSnapshot snapshot() const{
        m_context.wait_for_all_requests();
        const WallClock start = current_time();
        while (true){
            VideoSnapshot frame = m_console.video().snapshot();
            if (frame){
                return frame;
            }
            if (current_time() - start > 30s){
                fail("No picture from the video input.");
            }
            wait(200ms);
        }
    }
    void wait(Milliseconds time) const{
        m_context.wait_for(time);
    }
    void press_a(Milliseconds after = 150ms) const{
        pbf_press_button(m_context, BUTTON_A, 100ms, after);
        m_context.wait_for_all_requests();
    }
    void press_b(Milliseconds after = 150ms) const{
        pbf_press_button(m_context, BUTTON_B, 100ms, after);
        m_context.wait_for_all_requests();
    }
    //  The cursor moves a moment after the button, and the picture comes later still.
    void press_dpad(DpadPosition direction) const{
        pbf_press_dpad(m_context, direction, 100ms, 200ms);
        m_context.wait_for_all_requests();
    }
    //  Until something else than "screen" is shown. False: it stays.
    bool wait_until_gone(Screen screen, Milliseconds time) const{
        const WallClock end = current_time() + time;
        while (current_time() < end){
            VideoSnapshot frame = snapshot();
            if (StoryBattleScreen::read_picture(*frame.frame, m_game).screen != screen){
                return true;
            }
            wait(60ms);
        }
        return false;
    }


    //  ------------------------------------------------------------- the text
    //  Looks at the text in the box. True when a new one is complete and was
    //  read: m_message, m_text.
    bool read_new_text(const ImageViewRGB32& frame, Letters place){
        std::vector<uint8_t> look = StoryBattleScreen::letters_look(frame, place, m_game);
        const WallClock now = current_time();
        const size_t change = differences(look, m_look);
        m_look = std::move(look);
        //  Printed letter by letter: complete when nothing came for a while. The
        //  longest text takes about two seconds: a picture that never stands
        //  still (noise) is read all the same.
        if (change <= 3 || now - m_looked_at > 500ms){
            m_moving_since = now;
        }
        m_looked_at = now;
        if (change > 3){
            m_look_since = now;
            if (now - m_moving_since < 4000ms){
                return false;
            }
            m_moving_since = now;
        }else if (now - m_look_since < 90ms){
            return false;
        }
        if (differences(m_look, m_read_look) <= 3){
            return false;
        }
        m_read_look = m_look;
        m_text_since = m_look_since;
        const size_t letters = (size_t)std::count(m_look.begin(), m_look.end(), (uint8_t)1);
        if (letters < 8){
            m_text.clear();
            m_message = Message();
            return false;
        }
        m_text = StoryBattleScreen::read_letters(frame, place, m_game);
        m_message = StoryBattleText::understand(m_text, m_own);
        log("Text: " + m_text);
        return true;
    }
    //  The same words again are a new text (after an answer).
    void forget_text(){
        m_read_look.clear();
        m_text.clear();
        m_message = Message();
    }
    //  A press of A for a text that waits. "arrow": its arrow is seen. Without
    //  one only the few that wait all the same ({PAUSE_UNTIL_PRESS}), and those
    //  that stand still for long. A, never B: B stops an evolution.
    void press_on(bool arrow){
        const WallClock now = current_time();
        if (now - m_last_press < 350ms){
            return;
        }
        const bool waits =
            m_message.kind == Kind::WHICH_MOVE || m_message.kind == Kind::NOT_LEARNED ||
            m_message.kind == Kind::OUT_OF_POKEMON || m_message.kind == Kind::NOT_POSSIBLE ||
            m_message.kind == Kind::HM_KEPT;
        const bool read = differences(m_look, m_read_look) <= 3;
        if ((arrow && read) || (waits && read && now - m_text_since > 700ms) || now - m_look_since > 3500ms){
            m_last_press = now;
            press_a();
        }
    }

    //  Puts the cursor of a YES/NO question on the answer, and A.
    void answer(bool yes){
        const int want = yes ? 0 : 1;
        for (int attempt = 0; attempt < 20; attempt++){
            VideoSnapshot frame = snapshot();
            const Picture picture = StoryBattleScreen::read_picture(*frame.frame, m_game);
            if (picture.screen != Screen::YES_NO && picture.screen != Screen::WHITE_YES_NO){
                return;
            }
            if (picture.cursor < 0){
                wait(100ms);
                continue;
            }
            if (picture.cursor != want){
                press_dpad(want == 0 ? DPAD_UP : DPAD_DOWN);
                continue;
            }
            press_a(100ms);
            m_last_press = current_time();
            if (wait_until_gone(picture.screen, 1500ms)){
                return;
            }
        }
        fail("A YES/NO question does not take the answer: " + m_text);
    }


    //  ------------------------------------------------------------- new moves
    //  What the texts say about a move that is offered. True if it was one of these.
    bool learn_text(){
        switch (m_message.kind){
        case Kind::OFFERED:
            offered(m_message.name);
            return true;
        case Kind::DELETE_QUESTION:
            if (m_offer.empty()){
                offered(m_message.name);
            }
            return true;
        case Kind::LEARNED:
            learned(m_message.name.empty() ? m_offer : m_message.name);
            return true;
        case Kind::NOT_LEARNED:
            log("Not learned: " + (m_offer.empty() ? std::string("the new move") : m_offer) + ".", COLOR_BLUE);
            m_offer.clear();
            m_forget = -1;
            m_want = false;
            m_asks_to_stop = false;
            return true;
        case Kind::STOP_QUESTION:
        case Kind::WHICH_MOVE:
        case Kind::HM_KEPT:
            return true;
        default:
            return false;
        }
    }
    void offered(const std::string& name){
        m_offer = name;
        m_forget = -1;
        m_want = false;
        m_asks_to_stop = false;
        for (const StoryFight::Learn& learn : StoryFight::learns()){
            if (m_starter == learn.starter && name == learn.move){
                m_want = true;
            }
        }
        if (m_want && m_memory.moves_read && StoryFight::forget_slot(m_starter, m_memory.moves, name) < 0){
            m_want = false;
        }
        log(
            "A new move: " + (name.empty() ? "(not read)" : name) + (m_want ? ", to be learned." : ", not wanted."),
            COLOR_BLUE
        );
    }
    void learned(const std::string& name){
        log("Learned: " + (name.empty() ? std::string("a move") : name) + ".", COLOR_BLUE);
        int slot = m_forget;
        if (slot < 0 && m_memory.moves_read){
            for (int c = 3; c >= 0; c--){
                if (m_memory.moves[c].empty()){
                    slot = c;
                }
            }
        }
        if (slot >= 0 && !name.empty()){
            m_memory.moves[slot] = name;
            m_memory.pp_used[slot] = 0;
        }
        //  Read again when the FIGHT menu shows them.
        m_memory.look.clear();
        m_offer.clear();
        m_forget = -1;
        m_want = false;
        m_asks_to_stop = false;
        m_learned = true;
    }
    //  True if the question was about a move.
    bool answer_learn_question(){
        if (m_message.kind == Kind::DELETE_QUESTION){
            m_asks_to_stop = false;
        }else if (m_message.kind == Kind::STOP_QUESTION){
            m_asks_to_stop = true;
        }else{
            return false;
        }
        answer_by_turn();
        return true;
    }
    //  A question that was not understood. The two about a move come in turns
    //  until one gets a YES (BattleScript_AskToLearnMove), so NO to both would
    //  go on for ever. Any other one is the first of its kind: NO.
    void answer_unknown_question(){
        const bool yes = m_asks_to_stop != m_want;
        log((yes ? "YES to: " : "NO to: ") + (m_text.empty() ? std::string("(not read)") : m_text), COLOR_ORANGE);
        answer_by_turn();
    }
    void answer_by_turn(){
        const bool yes = m_asks_to_stop != m_want;
        answer(yes);
        m_asks_to_stop = !m_asks_to_stop && !yes;
        forget_text();
    }

    //  The summary with the four moves and the new one: which one goes.
    void choose_in_list(){
        std::string names[4];
        bool read = false;
        for (int attempt = 0; attempt < 4 && !read; attempt++){
            VideoSnapshot frame = snapshot();
            if (StoryBattleScreen::read_picture(*frame.frame, m_game).screen != Screen::MOVE_LIST){
                return;
            }
            read = true;
            static const Letters PLACES[] = {Letters::LIST_1, Letters::LIST_2, Letters::LIST_3, Letters::LIST_4};
            for (int c = 0; c < 4; c++){
                if (names[c].empty()){
                    names[c] = StoryBattleText::closest_move(
                        StoryBattleScreen::read_letters(*frame.frame, PLACES[c], m_game), likely_moves()
                    );
                }
                read &= !names[c].empty();
            }
            const std::string fresh = StoryBattleText::closest_move(
                StoryBattleScreen::read_letters(*frame.frame, Letters::LIST_5, m_game), likely_moves()
            );
            if (!fresh.empty() && fresh != m_offer){
                log("The list says that the new move is " + fresh + ".", COLOR_ORANGE);
                offered(fresh);
            }
            if (!read){
                wait(300ms);
            }
        }
        if (!read && m_memory.moves_read){
            //  The FIGHT menu has the same four in the same order.
            read = true;
            for (int c = 0; c < 4; c++){
                read &= !m_memory.moves[c].empty() && (names[c].empty() || names[c] == m_memory.moves[c]);
            }
            for (int c = 0; c < 4 && read; c++){
                names[c] = m_memory.moves[c];
            }
        }
        for (int c = 0; c < 4; c++){
            if (names[c].empty()){
                //  No free slot, which "" stands for.
                names[c] = "?";
            }else if (m_memory.moves[c] != names[c]){
                m_memory.moves[c] = names[c];
                m_memory.pp_used[c] = 0;
            }
        }
        //  A name that is still missing: the FIGHT menu is read again.
        m_memory.moves_read = read;
        log(
            "The moves: " + names[0] + ", " + names[1] + ", " + names[2] + ", " + names[3] + ".",
            read ? Color() : COLOR_ORANGE
        );
        int slot = StoryFight::forget_slot(m_starter, names, m_offer);
        if (slot == m_kept){
            slot = -1;
        }
        if (slot < 0){
            //  B: no move goes ("Stop learning ...?" comes).
            m_want = false;
            m_asks_to_stop = true;
            log("None of them is given up for " + m_offer + ".", COLOR_BLUE);
            press_b(300ms);
            wait_until_gone(Screen::MOVE_LIST, 2000ms);
            return;
        }

        log("Giving up " + names[slot] + " for " + m_offer + ".", COLOR_BLUE);
        int unseen = 0;
        for (int attempt = 0; attempt < 60; attempt++){
            VideoSnapshot frame = snapshot();
            const Picture picture = StoryBattleScreen::read_picture(*frame.frame, m_game);
            if (picture.screen != Screen::MOVE_LIST){
                if (m_forget >= 0){
                    return;
                }
                //  A fade before the button was pressed: the list went by itself?
                if (++unseen > 5){
                    return;
                }
                wait(100ms);
                continue;
            }
            if (picture.cursor < 0){
                wait(60ms);         //  The frame blinks: 7 of 32 frames off.
                continue;
            }
            if (picture.cursor != slot){
                press_dpad(picture.cursor < slot ? DPAD_DOWN : DPAD_UP);
                continue;
            }
            m_forget = slot;
            press_a(300ms);
            if (wait_until_gone(Screen::MOVE_LIST, 2500ms)){
                return;
            }
            if (attempt > 40){
                break;
            }
            m_presses_in_list++;
            if (m_presses_in_list >= 3){
                //  "HM moves can't be forgotten now." (a button closes it)
                log("The game does not let go of " + names[slot] + ".", COLOR_ORANGE);
                m_kept = slot;
                m_forget = -1;
                m_want = false;
                m_asks_to_stop = true;
                press_b(300ms);
                wait_until_gone(Screen::MOVE_LIST, 2000ms);
                return;
            }
        }
        fail("The list of moves does not take the move to forget: " + names[slot]);
    }
    std::vector<std::string> likely_moves() const{
        std::vector<std::string> names;
        for (const std::string& name : m_memory.moves){
            if (!name.empty()){
                names.emplace_back(name);
            }
        }
        for (const StoryFight::Learn& learn : StoryFight::learns()){
            if (m_starter != learn.starter){
                continue;
            }
            names.emplace_back(learn.move);
            const std::string forget = std::string(learn.forget) + "|";
            size_t at = 0;
            for (size_t end = forget.find('|'); end != std::string::npos; end = forget.find('|', at)){
                names.emplace_back(forget.substr(at, end - at));
                at = end + 1;
            }
        }
        if (!m_offer.empty()){
            names.emplace_back(m_offer);
        }
        return names;
    }

protected:
    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    const StoryGame m_game;
    const std::string m_starter;
    StoryBattleMemory& m_memory;
    int m_level;
    std::vector<std::string> m_own;     //  the names of the lead

    //  The text: how it looks now, how the one that was read looked.
    std::vector<uint8_t> m_look;
    std::vector<uint8_t> m_read_look;
    WallClock m_looked_at;
    WallClock m_moving_since;
    WallClock m_look_since;
    WallClock m_text_since;
    WallClock m_last_press;
    std::string m_text;
    Message m_message;

    //  The move that is offered, and the slot that was given up for it.
    std::string m_offer;
    bool m_want = false;
    int m_forget = -1;
    int m_kept = -2;            //  a slot the game does not let go of
    int m_presses_in_list = 0;
    bool m_learned = false;
    bool m_asks_to_stop = false;    //  the next question is "Stop learning X?"
};


class StoryBattle : public StoryTextPlayer{
public:
    StoryBattle(
        ConsoleHandle& console, ProControllerContext& context,
        const StoryBattleSettings& settings, StoryBattleMemory& memory,
        const std::function<void(int level)>& level_changed
    )
        : StoryTextPlayer(console, context, settings.starter, memory, settings.level, settings.game)
        , m_settings(settings)
        , m_level_changed(level_changed)
        , m_flee(settings.run_from_wild)
        , m_watch(settings.watch)
    {
        if (any_lead()){
            m_report.lead = settings.lead;
            if (!settings.lead.empty()){
                m_own.emplace_back(settings.lead);
            }
        }
    }

    StoryBattleReport run(){
        const std::string lead = lead_name();
        log(
            "Battle: " + m_settings.label + " (" + (lead.empty() ? std::string("the lead") : lead) +
            ", level " + std::to_string(m_level) +
            (m_watch ? ", only watched)" : m_settings.run_from_wild ? ")" : ", wild Pokemon are fought)")
        );
        const WallClock start = current_time();
        m_change = start;
        m_nothing_since = start;
        m_notes.start();
        while (!m_over){
            VideoSnapshot snap = snapshot();
            const ImageViewRGB32 frame = *snap.frame;
            const Picture picture = StoryBattleScreen::read_picture(frame, m_game);
            const WallClock now = current_time();
            if (picture.screen != m_screen){
                m_screen = picture.screen;
                m_change = now;
                m_screen_since = now;
                if (m_screen == Screen::BLACK || m_screen == Screen::OTHER || m_screen == Screen::WHITE_TEXT){
                    m_nothing_since = now;
                }
            }
            if (now - start > 20min){
                fail("The battle did not end in 20 minutes: " + m_settings.label);
            }
            if (now - m_change > 60s){
                fail(
                    std::string("The battle is stuck at ") + StoryBattleScreen::screen_name(picture.screen) + ": " +
                    m_settings.label + (m_text.empty() ? "" : " (last text: " + m_text + ")")
                );
            }
            if (m_level_text && picture.screen != Screen::TEXT){
                count_level(frame, true);
            }
            switch (picture.screen){
            case Screen::ACTION_MENU:
            case Screen::FIGHT_MENU:
                m_seen = true;
                if (m_watch && now - m_change > 10s){
                    //  WALLY takes one or two seconds.
                    log("Nobody chooses a move: this is the lead's own battle.", COLOR_ORANGE);
                    m_watch = false;
                }
                if (m_watch){
                    break;
                }
                if (picture.screen == Screen::ACTION_MENU){
                    on_action_menu(frame);
                }else{
                    on_fight_menu(frame);
                }
                break;
            case Screen::TEXT:
                m_seen = true;
                on_text(frame, picture);
                break;
            case Screen::YES_NO:
                m_seen = true;
                on_question(frame);
                break;
            case Screen::STATS:
                //  Two pages, a button each (Cmd_drawlvlupbox).
                m_seen = true;
                m_level_counted = false;
                press_a(250ms);
                break;
            case Screen::MOVE_LIST:
                m_seen = true;
                choose_in_list();
                forget_text();
                break;
            case Screen::BLACK:
                m_black |= m_seen;
                break;
            case Screen::OTHER:
            case Screen::WHITE_TEXT:
            case Screen::WHITE_YES_NO:
                on_nothing(picture.screen, now);
                break;
            }
            if (picture.screen != Screen::BLACK && picture.screen != Screen::OTHER){
                m_black = false;
                m_tried_b = false;
            }
            wait(50ms);
        }

        m_report.level = m_level;
        if (m_report.end == StoryBattleEnd::WON && m_empty_bar >= 2){
            //  The words about it were not read.
            m_report.end = StoryBattleEnd::LOST;
            m_own_hp = 0;
        }
        m_report.hp_left = std::max(0., m_own_hp);
        m_report.hp_lost = m_notes.lost();
        if (m_report.end == StoryBattleEnd::RAN){
            tell_stream(AIPlaysAll::FightTalk::Kind::LEFT);
        }
        m_report.low_pp = low_on_damage_pp(m_memory);
        m_report.levels_gained = m_levels_gained;
        m_report.level_read = m_level_checked && m_memory.doubtful_level == 0;
        log(
            std::string("Battle over: ") +
            (m_report.end == StoryBattleEnd::WON ? "won" : m_report.end == StoryBattleEnd::RAN ? "ran away" : "lost") +
            ". Level " + std::to_string(m_level) + ", HP " + percent(m_own_hp) +
            (m_report.low_pp ? ", few PP left." : "."),
            m_report.end == StoryBattleEnd::LOST ? COLOR_RED : COLOR_BLUE
        );
        return m_report;
    }


private:
    //  Not the starter of the story: any Pokemon.
    bool any_lead() const{
        return m_starter.empty();
    }
    std::string lead_name() const{
        if (any_lead()){
            return m_name_read.empty() ? m_settings.lead : m_name_read;
        }
        //  The starter evolves after the battle in which it got to 16 or 36.
        return m_name_read.empty() ? StoryFight::lead_species_name(m_starter, m_level_at_start) : m_name_read;
    }

    //  The bar in the own health box, when the box is there. Empty means that
    //  the lead fainted: with 1 HP it has a pixel (CalcBarFilledPixels).
    void look_at_own_hp(const ImageViewRGB32& frame){
        const double own = StoryBattleScreen::read_own_hp(frame);
        if (own >= 0){
            m_own_hp = own;
            m_empty_bar = own == 0 ? m_empty_bar + 1 : 0;
            m_notes.own_hp(own, m_screen == Screen::ACTION_MENU || m_screen == Screen::MOVE_LIST);
        }
    }

    //  For the commentator of the stream, who talks through the fight
    //  (AIPlaysAll_FightTalk.h).
    void tell_stream(AIPlaysAll::FightTalk::Kind kind){
        using AIPlaysAll::FightTalk::Kind;
        if (m_watch || (kind == Kind::BEGINS && m_told_start)){
            return;
        }
        m_told_start |= kind == Kind::BEGINS;
        AIPlaysAll::FightTalk::Moment moment;
        moment.kind = kind;
        moment.wild = !m_trainer;
        moment.label = m_settings.label;
        moment.foe = m_notes.foe_out();
        if (kind == Kind::TURN){
            moment.turn = m_notes.turn();
        }
        AIPlaysAll::Commentary::fight_talk(std::move(moment));
    }

    //  ------------------------------------------------------------- the text
    void on_text(const ImageViewRGB32& frame, const Picture& picture){
        if (m_watch){
            if (read_new_text(frame, Letters::BATTLE_TEXT)){
                m_change = current_time();
            }
            press_on(picture.arrow);
            return;
        }
        look_at_own_hp(frame);
        if (read_new_text(frame, Letters::BATTLE_TEXT)){
            m_change = current_time();
            if (m_message.kind != Kind::LEVEL_UP){
                if (m_level_text){
                    count_level(frame, true);
                }
                m_level_counted = false;
                look_at_own_level(frame);
            }
            understand();
            if (m_over){
                return;
            }
        }
        if (m_level_text){
            //  The text waits with an arrow: it is complete then.
            count_level(frame, picture.arrow || current_time() - m_text_since > 1500ms);
        }
        if (!m_level_text){
            press_on(picture.arrow);
        }
    }

    void understand(){
        if (learn_text()){
            return;
        }
        const int last = m_last_slot;
        switch (m_message.kind){
        case Kind::WILD_APPEARED:
            m_report.wild = true;
            new_foe(m_message.name);
            tell_stream(AIPlaysAll::FightTalk::Kind::BEGINS);
            break;
        case Kind::TRAINER:
            m_trainer = true;
            tell_stream(AIPlaysAll::FightTalk::Kind::BEGINS);
            break;
        case Kind::SENT_OUT:
            m_trainer = true;
            tell_stream(AIPlaysAll::FightTalk::Kind::BEGINS);
            new_foe(m_message.name);
            break;
        case Kind::TRAINER_NO_RUN:
            m_trainer = true;
            m_flee = false;
            break;
        case Kind::USED:
            m_user = m_message.who;
            if (m_user == Who::OWN){
                m_used = true;
            }
            break;
        case Kind::MISSED:
            if (m_user == Who::OWN){
                m_missed = true;
            }
            break;
        case Kind::HELD_BACK:
            if (m_message.who == Who::OWN){
                m_held_back = true;
            }
            break;
        case Kind::NO_EFFECT:
            if (last >= 0 && (m_message.who == Who::FOE || (m_message.who == Who::UNKNOWN && m_user == Who::OWN))){
                block(m_no_effect, last, "has no effect");
            }
            break;
        case Kind::FAILED:
            if (last >= 0 && m_user == Who::OWN){
                block(m_no_effect, last, "failed");
            }
            break;
        case Kind::NO_PP:
            if (last >= 0){
                const int move = StoryFight::find_move(m_memory.moves[last]);
                m_memory.pp_used[last] = move < 0 ? 40 : (int)Dex::moves()[(size_t)move].pp;
                block(m_refused, last, "has no PP left");
                no_turn();
            }
            break;
        case Kind::REFUSED:
        case Kind::REFUSED_ONCE:
            if (last >= 0){
                block(m_refused, last, "cannot be used now");
                m_refused_turns = m_message.kind == Kind::REFUSED_ONCE ? 1 : 4;
                no_turn();
            }
            break;
        case Kind::CANNOT_ESCAPE:
            log("The escape did not work.", COLOR_ORANGE);
            break;
        case Kind::TRAPPED:
            log("No way out of this battle: fighting.", COLOR_ORANGE);
            m_trapped = true;
            break;
        case Kind::ESCAPED:
            m_escaped = true;
            m_report.wild = true;
            m_report.end = StoryBattleEnd::RAN;
            break;
        case Kind::FAINTED:
            //  A nickname that was not read well: its bar is empty.
            if (m_message.who == Who::OWN || (any_lead() && m_message.who == Who::UNKNOWN && m_own_hp == 0)){
                //  The only one of the party.
                lost();
            }else if (m_message.who == Who::FOE){
                log("Down: " + (m_foe_name.empty() ? std::string("the foe") : m_foe_name) + ".", COLOR_BLUE);
                if (!m_foe_down && !m_foe_name.empty()){
                    m_report.fainted.emplace_back(m_foe_name);
                }
                if (m_notes.foe_down() && m_trainer){
                    tell_stream(AIPlaysAll::FightTalk::Kind::FOE_DOWN);
                }
                m_foe_down = true;
            }
            break;
        case Kind::OUT_OF_POKEMON:
            lost();
            break;
        case Kind::LEVEL_UP:
            //  Counted once: a text that was read half printed is read again.
            m_level_text = !m_level_counted;
            m_empty_bar = 0;
            break;
        case Kind::EVOLVING:
            m_empty_bar = 0;
            log("The evolution begins. No B from here on.", COLOR_BLUE);
            break;
        case Kind::EVOLVED:
            log("Evolved into " + (m_message.name.empty() ? std::string("the next form") : m_message.name) + ".", COLOR_BLUE);
            if (any_lead()){
                m_report.lead = m_message.name;
            }
            break;
        case Kind::TRAINER_BEATEN:
            m_trainer = true;
            m_escaped = false;
            m_empty_bar = 0;
            break;
        default:
            break;
        }
    }
    void lost(){
        log(any_lead() ? "The lead fainted." : "The lead fainted, and there is no other Pokemon.", COLOR_RED);
        m_own_hp = 0;
        m_report.end = StoryBattleEnd::LOST;
        m_over = true;
    }
    //  "X grew to LV. N!" One level at a time (Cmd_getexp), and the health box
    //  has the new one before this text comes (Task_UpdateLvlInHealthbox in
    //  src/battle_controller_player.c), so the box decides. "complete": nothing
    //  more of the text will come. Else a number that does not fit, or none, may
    //  be a half printed text: nothing is counted yet.
    void count_level(const ImageViewRGB32& frame, bool complete){
        const int next = std::min(m_level + 1, 100);
        const int read = m_message.kind == Kind::LEVEL_UP ? m_message.number : 0;
        const int box = StoryBattleScreen::read_own_level(frame, m_game);
        const bool clear = box > 0 ? box == next || box == read : read == next;
        if (!clear && !complete){
            return;
        }
        m_level_text = false;
        m_level_counted = true;
        int level = next;
        if (box > 0 && !(box == m_level && read == next)){
            level = box;
        }else if (read == m_level){
            level = m_level;        //  counted before
        }
        if (read != level){
            log(
                "The new level reads as " + std::to_string(read) + " after " + std::to_string(m_level) +
                ": taken as " + std::to_string(level) + (box > 0 ? ", as in the health box." : "."), COLOR_ORANGE
            );
        }
        m_level_checked = box > 0;
        m_levels_gained++;
        log("Level " + std::to_string(level) + ".", COLOR_BLUE);
        set_level(level);
    }
    void set_level(int level){
        if (level == m_level){
            return;
        }
        m_level = level;
        if (m_level_changed){
            m_level_changed(level);
        }
    }
    //  Lower ones too: the program can go on from a save with a wrong level.
    void correct_level(int level){
        if (any_lead()){
            log("The lead is at level " + std::to_string(level) + ".", COLOR_BLUE);
        }else{
            log("The lead is at level " + std::to_string(level) + ", not " + std::to_string(m_level) + ".", COLOR_ORANGE);
        }
        m_level_at_start = std::max(1, level - m_levels_gained);
        set_level(level);
    }
    void new_foe(const std::string& name){
        m_foe_name = name;
        m_foe_look.clear();
        m_foe_level = 0;
        m_foe_down = false;
        m_foe_hp = 1;
        m_hp_before = -1;
        m_no_effect = 0;
        m_refused = 0;
        std::fill(std::begin(m_no_change), std::end(m_no_change), 0);
        std::fill(std::begin(m_same_bar), std::end(m_same_bar), 0);
        std::fill(std::begin(m_hit), std::end(m_hit), 0.);
        if (!name.empty()){
            m_report.foes.emplace_back(name);
            m_notes.foe(name);
        }
    }
    //  The move that was picked last did not happen: no turn went by.
    void no_turn(){
        if (m_moved && !m_report.moves.empty()){
            m_report.moves.pop_back();
            m_notes.no_move();
        }
        m_moved = false;
    }
    void block(uint8_t& slots, int slot, const std::string& why){
        slots |= (uint8_t)(1 << slot);
        log(m_memory.moves[slot] + " " + why + ": not again.", COLOR_ORANGE);
        m_hp_before = -1;
        m_last_slot = -1;
    }

    void on_question(const ImageViewRGB32& frame){
        //  The window comes when the text is there: read it first.
        const std::string before = m_text;
        if (read_new_text(frame, Letters::BATTLE_TEXT)){
            if (m_text != before){
                m_change = current_time();
            }
            understand();
        }
        if (differences(m_look, m_read_look) <= 3 && !m_text.empty()){
            if (answer_learn_question()){
                m_screen_since = current_time();
                return;
            }
            if (m_message.kind == Kind::CHANGE_QUESTION){
                log("NO to: " + m_text, COLOR_BLUE);
                answer(false);
                forget_text();
                m_screen_since = current_time();
                return;
            }
        }
        if (current_time() - m_screen_since < 1500ms){
            //  Maybe the text was read too early.
            m_read_look.clear();
            return;
        }
        answer_unknown_question();
        m_screen_since = current_time();
    }


    //  ------------------------------------------------------------- the menus
    //  The cursor of a menu to "place" and A. False if the menu went away first
    //  or does not react.
    bool choose(Screen menu, int place){
        for (int attempt = 0; attempt < 16; attempt++){
            VideoSnapshot frame = snapshot();
            const Picture picture = StoryBattleScreen::read_picture(*frame.frame, m_game);
            if (picture.screen != menu){
                return false;
            }
            if (picture.cursor < 0){
                wait(80ms);
                continue;
            }
            if ((picture.cursor & 1) != (place & 1)){
                press_dpad(place & 1 ? DPAD_RIGHT : DPAD_LEFT);
                continue;
            }
            if ((picture.cursor & 2) != (place & 2)){
                press_dpad(place & 2 ? DPAD_DOWN : DPAD_UP);
                continue;
            }
            return true;
        }
        return false;
    }

    void on_action_menu(const ImageViewRGB32& frame){
        m_level_counted = false;
        m_asks_to_stop = false;
        check_own_name(frame);
        read_fighters(frame);
        if (m_flee && can_run() && m_run_tries >= MAX_RUN_TRIES){
            log("Five times no escape: fighting.", COLOR_ORANGE);
            m_trapped = true;
        }
        const bool run = m_flee && can_run();
        if (!choose(Screen::ACTION_MENU, run ? 3 : 0)){
            return;
        }
        press_a(100ms);
        if (!wait_until_gone(Screen::ACTION_MENU, 1500ms)){
            return;         //  The press got lost: once more.
        }
        forget_text();
        m_change = current_time();
        if (run){
            m_run_tries++;
            log("RUN.", COLOR_BLUE);
        }
    }

    bool can_run() const{
        return !m_trainer && !m_trapped;
    }

    //  The names, levels and HP bars in the health boxes.
    void read_fighters(const ImageViewRGB32& frame){
        const double foe_hp = StoryBattleScreen::read_foe_hp(frame);
        look_at_own_hp(frame);
        check_own_level(frame);

        const std::vector<uint8_t> look = StoryBattleScreen::letters_look(frame, Letters::FOE_NAME, m_game);
        if (differences(look, m_foe_look) > 6){
            const std::string read = StoryBattleScreen::read_letters(frame, Letters::FOE_NAME, m_game);
            const std::string name = StoryBattleText::closest_species(read);
            const bool was_read = !m_foe_look.empty();
            if (name.empty()){
                log("The name of the foe reads as \"" + read + "\".", COLOR_ORANGE);
            }
            if (was_read || m_foe_down || (m_foe_name.empty() && m_report.foes.empty())){
                //  Its text was missed.
                new_foe(name);
            }else if (!name.empty() && name != m_foe_name){
                //  The box has the name in plain letters: it counts.
                if (m_foe_name.empty()){
                    m_report.foes.emplace_back(name);
                }else if (!m_report.foes.empty()){
                    m_report.foes.back() = name;
                }
                m_foe_name = name;
            }
            m_foe_look = look;
            int level = StoryBattleScreen::read_foe_level(frame, m_game);
            if (level == 0){
                level = StoryBattleText::read_level(StoryBattleScreen::read_letters(frame, Letters::FOE_LEVEL, m_game));
            }
            if (level >= 2 && level <= 100){
                m_foe_level = level;
            }else{
                log("The level of the foe was not read: taken as the lead's.", COLOR_ORANGE);
                m_foe_level = m_level;
            }
        }

        //  A move that was used three times and changed nothing on its bar. Not
        //  the turns in which the lead slept, was paralyzed or in love ("used"
        //  does not come then) or did not hit. Turns whose texts were not
        //  understood count too, but it takes eight of them.
        if (m_last_slot >= 0 && m_moved && m_held_back && !m_used && m_memory.pp_used[m_last_slot] > 0){
            m_memory.pp_used[m_last_slot]--;        //  counted at the press
        }
        if (m_last_slot >= 0 && m_moved && foe_hp >= 0 && m_hp_before >= 0 && !m_foe_down){
            if (foe_hp >= m_hp_before - 0.01){
                m_same_bar[m_last_slot] += m_missed || (m_held_back && !m_used) ? 0 : 1;
                m_no_change[m_last_slot] += m_used && !m_missed ? 1 : 0;
                if (m_no_change[m_last_slot] >= 3 || m_same_bar[m_last_slot] >= 8){
                    block(
                        m_no_effect, m_last_slot,
                        "did nothing " + std::to_string(std::max(m_no_change[m_last_slot], m_same_bar[m_last_slot])) + " times"
                    );
                }
            }else{
                m_no_change[m_last_slot] = 0;
                m_same_bar[m_last_slot] = 0;
                m_hit[m_last_slot] = m_hp_before - foe_hp;
            }
        }
        if (foe_hp >= 0){
            m_foe_hp = foe_hp;
        }
        if (!m_foe_down){
            m_notes.foe(m_foe_name);
            m_notes.foe_hp(foe_hp);
        }
        if (m_refused != 0 && m_moved && --m_refused_turns <= 0){
            m_refused = 0;
        }
        m_last_slot = -1;
        m_moved = false;
        m_used = false;
        m_missed = false;
        m_held_back = false;
        log(
            "Foe: " + (m_foe_name.empty() ? std::string("(not read)") : m_foe_name) + " Lv. " + std::to_string(m_foe_level) +
            ", HP " + percent(foe_hp) + ". " + lead_name() + " Lv. " + std::to_string(m_level) + ", HP " + percent(m_own_hp) + "."
        );
    }

    //  The level in the own health box: a run that goes on from a save, or a
    //  missed text, can leave a wrong one. The shape of the digits has to say
    //  the same in two pictures. The text recognition can take a 16 for an 18
    //  each time it is shown: that one has to say it in two battles.
    //  (Tesseract cannot read these small digits.)
    void check_own_level(const ImageViewRGB32& frame){
        if (m_level_checked){
            return;
        }
        int level = StoryBattleScreen::read_own_level(frame, m_game);
        if (level > 0){
            if (level != m_level){
                wait(120ms);
                VideoSnapshot again = snapshot();
                if (StoryBattleScreen::read_own_level(*again.frame, m_game) != level){
                    return;
                }
                correct_level(level);
            }
            m_level_checked = true;
            m_memory.doubtful_level = 0;
            return;
        }
        if (GlobalSettings::instance().OCR_LIBRARY != OcrLibrary::PADDLE_OCR){
            return;
        }
        level = StoryBattleText::read_level(StoryBattleScreen::read_letters(frame, Letters::OWN_LEVEL, m_game));
        if (level < 2 || level > 100){
            return;
        }
        m_level_checked = true;
        if (level == m_level){
            m_memory.doubtful_level = 0;
        }else if (level == m_memory.doubtful_level){
            m_memory.doubtful_level = 0;
            correct_level(level);
        }else{
            log("The level of the lead may be " + std::to_string(level) + ", not " + std::to_string(m_level) + ".", COLOR_ORANGE);
            m_memory.doubtful_level = level;
        }
    }
    //  The same while a text is shown: one about a new level was not understood.
    //  In two texts, as the box is a moment ahead of the words.
    void look_at_own_level(const ImageViewRGB32& frame){
        const int level = StoryBattleScreen::read_own_level(frame, m_game);
        if (level > 0 && level != m_level && level == m_other_level){
            correct_level(level);
        }
        m_level_checked |= level > 0 && level == m_level;
        m_other_level = level;
    }

    //  Whose name the own health box has. Next to the starter that was wanted lie
    //  two others in PROF. BIRCH's bag. Only a sure reading counts, twice.
    void check_own_name(const ImageViewRGB32& frame){
        if (m_name_looks >= 3 || !m_name_read.empty()){
            return;
        }
        m_name_looks++;
        if (any_lead()){
            read_any_name(frame);
            return;
        }
        const std::string name = StoryBattleText::sure_starter(StoryBattleScreen::read_letters(frame, Letters::OWN_NAME, m_game));
        if (name.empty()){
            return;
        }
        if (std::find(m_own.begin(), m_own.end(), name) == m_own.end()){
            wait(200ms);
            VideoSnapshot again = snapshot();
            if (StoryBattleText::sure_starter(StoryBattleScreen::read_letters(*again.frame, Letters::OWN_NAME, m_game)) != name){
                return;
            }
            log("The lead is " + name + ", not of the family of " + m_starter + ".", COLOR_RED);
            m_report.other_lead = name;
            m_own.emplace_back(name);
        }
        m_name_read = name;
    }

    //  The name of any Pokemon: its species, or a nickname, which is still the
    //  name that the texts have.
    void read_any_name(const ImageViewRGB32& frame){
        const std::string read = StoryBattleScreen::read_letters(frame, Letters::OWN_NAME, m_game);
        const std::string name = StoryBattleText::closest_species(read);
        m_own.clear();
        for (const std::string& own : {name, read}){
            if (!own.empty()){
                m_own.emplace_back(own);
            }
        }
        if (name.empty()){
            if (m_name_looks == 3){
                log(
                    "The lead's name is no species that is known: \"" + read +
                    "\". Its moves are chosen by their power.", COLOR_ORANGE
                );
                m_report.lead.clear();
            }
            return;
        }
        m_name_read = name;
        m_report.lead = name;
    }

    //  The four names, when they are not known or look different.
    bool read_moves(const ImageViewRGB32& frame){
        static const Letters PLACES[] = {Letters::MOVE_1, Letters::MOVE_2, Letters::MOVE_3, Letters::MOVE_4};
        std::vector<uint8_t> look;
        std::vector<uint8_t> parts[4];
        for (int c = 0; c < 4; c++){
            parts[c] = StoryBattleScreen::letters_look(frame, PLACES[c], m_game);
            look.insert(look.end(), parts[c].begin(), parts[c].end());
        }
        if (m_memory.moves_read && differences(look, m_memory.look) <= 8){
            return true;
        }
        std::string names[4];
        bool all = true;
        for (int c = 0; c < 4; c++){
            //  "-" in a free slot: a few pixels.
            if (std::count(parts[c].begin(), parts[c].end(), (uint8_t)1) < 12){
                continue;
            }
            const std::string read = StoryBattleScreen::read_letters(frame, PLACES[c], m_game);
            names[c] = StoryBattleText::closest_move(read, likely_moves());
            if (names[c].empty()){
                log("Move " + std::to_string(c + 1) + " reads as \"" + read + "\".", COLOR_ORANGE);
                all = false;
            }
        }
        if (!all && m_read_tries < 3){
            m_read_tries++;
            return false;
        }
        m_read_tries = 0;
        std::string list;
        for (int c = 0; c < 4; c++){
            if (m_memory.moves[c] != names[c]){
                m_memory.moves[c] = names[c];
                m_memory.pp_used[c] = 0;
            }
            list += (c == 0 ? "" : ", ") + (names[c].empty() ? std::string("-") : names[c]);
        }
        m_memory.moves_read = all;
        m_memory.look = look;
        log("The moves: " + list + ".", COLOR_BLUE);
        return true;
    }

    //  The slot to use, and why. "share": of the foe's HP, 0 if it does not hurt.
    int pick(std::string& why, double& share){
        share = 0;
        int moves[4];
        uint8_t empty = 0;
        uint8_t no_pp = 0;
        for (int c = 0; c < 4; c++){
            moves[c] = m_memory.moves[c].empty() ? -1 : StoryFight::find_move(m_memory.moves[c]);
            empty |= m_memory.moves[c].empty() ? (uint8_t)(1 << c) : (uint8_t)0;
            no_pp |= m_memory.pp_left(c) == 0 ? (uint8_t)(1 << c) : (uint8_t)0;
        }
        StoryFight::Fighter me;
        me.species = StoryFight::find_species(lead_name());
        me.level = m_level;
        me.hp = m_own_hp;
        StoryFight::Fighter foe;
        foe.species = StoryFight::find_species(m_foe_name);
        foe.level = m_foe_level > 0 ? m_foe_level : m_level;
        foe.hp = m_foe_hp;

        const bool ruby_sapphire = m_game == StoryGame::RUBY_SAPPHIRE;
        int slot = StoryFight::pick_move(moves, (uint8_t)(no_pp | m_refused | m_no_effect), me, foe, ruby_sapphire);
        if (slot >= 0){
            share = StoryFight::hit_share(Dex::moves()[(size_t)moves[slot]], me, foe);
            why = share > 0 ? "about " + percent(share) + " of its HP" : "the foe is not known";
            share = share > 0 ? share : 0.2;
            return slot;
        }
        //  Nothing that hurts: what did nothing before may do it now (it was read
        //  wrong, or the foe is another one), then any move with PP.
        slot = StoryFight::pick_move(moves, (uint8_t)(no_pp | m_refused), me, foe, ruby_sapphire);
        if (slot >= 0){
            m_no_effect = 0;
            why = "nothing else hurts";
            return slot;
        }
        for (int c = 0; c < 4; c++){
            if (((empty | no_pp | m_refused | m_no_effect) & (1 << c)) == 0){
                why = "no move that hurts is left";
                return c;
            }
        }
        for (int c = 0; c < 4; c++){
            if (((empty | no_pp | m_refused) & (1 << c)) == 0){
                why = "no move that hurts is left";
                return c;
            }
        }
        //  The PP may be counted wrong: the game says so if they are gone.
        for (int c = 0; c < 4; c++){
            if (((empty | m_refused) & (1 << c)) == 0){
                why = "all PP seem to be used up";
                return c;
            }
        }
        m_refused = 0;
        why = "nothing else is left";
        return 0;
    }

    //  Ruby and Sapphire have no colors for few PP, but the numbers can be
    //  read. What the memory counts is out of the PP that the move has without
    //  PP UP: more than that left counts as all of them.
    void correct_pp(const ImageViewRGB32& frame, int slot){
        const int move = StoryFight::find_move(m_memory.moves[slot]);
        const int max = move < 0 ? 0 : (int)Dex::moves()[(size_t)move].pp;
        int left = 0;
        int max_shown = 0;
        if (max > 0 && StoryBattleScreen::read_pp_numbers(frame, left, max_shown) && max_shown >= max){
            m_memory.pp_used[slot] = max - std::min(left, max);
        }
    }

    void on_fight_menu(const ImageViewRGB32& first){
        if (m_flee && can_run()){
            //  A lost press: B leads from here to FIGHT / BAG / POKEMON / RUN.
            press_b(200ms);
            return;
        }
        if (!read_moves(first)){
            wait(200ms);
            return;
        }
        //  Up to four moves without PP before the one that is used.
        for (int attempt = 0; attempt < 6; attempt++){
            std::string why;
            double share;
            const int slot = pick(why, share);
            //  Fighting a wild one is for its experience: not if nothing hurts it,
            //  or if this may lose half of the money.
            const double hit = m_hit[slot] > 0 ? std::min(share, m_hit[slot]) : share;
            if (can_run() && !m_flee && (share <= 0 || (m_own_hp <= 0.15 && hit < m_foe_hp))){
                log(
                    share <= 0 ? "No move that hurts it: running away." : "Few HP left: running away.",
                    COLOR_ORANGE
                );
                m_flee = true;
                return;
            }
            if (!choose(Screen::FIGHT_MENU, slot)){
                return;
            }
            VideoSnapshot frame = snapshot();
            if (m_game == StoryGame::RUBY_SAPPHIRE){
                correct_pp(*frame.frame, slot);
                if (m_memory.pp_left(slot) == 0 && pick(why, share) != slot){
                    log(m_memory.moves[slot] + " has no PP left.", COLOR_ORANGE);
                    continue;
                }
            }
            const PpColor color = m_game == StoryGame::EMERALD ? StoryBattleScreen::read_pp_color(*frame.frame) : PpColor::UNKNOWN;
            const int move = StoryFight::find_move(m_memory.moves[slot]);
            const int max = move < 0 ? 0 : (int)Dex::moves()[(size_t)move].pp;
            if (max > 0){
                const int left = StoryBattleScreen::pp_from_color(color, max, m_memory.pp_left(slot));
                if (color == PpColor::EMPTY && m_memory.pp_left(slot) > 0){
                    log(m_memory.moves[slot] + " has no PP left.", COLOR_ORANGE);
                    m_memory.pp_used[slot] = max;
                    continue;
                }
                m_memory.pp_used[slot] = max - left;
            }
            log(
                "Move " + std::to_string(slot + 1) + ": " +
                (m_memory.moves[slot].empty() ? std::string("(not read)") : m_memory.moves[slot]) + " (" + why + ", " +
                std::to_string(m_memory.pp_left(slot)) + " PP)",
                COLOR_BLUE
            );
            press_a(100ms);
            if (!wait_until_gone(Screen::FIGHT_MENU, 1500ms)){
                return;     //  Lost press: the loop comes here again.
            }
            forget_text();
            m_change = current_time();
            m_last_slot = slot;
            m_hp_before = m_foe_hp;
            m_moved = true;
            m_report.moves.emplace_back(m_memory.moves[slot]);
            m_notes.move(m_memory.moves[slot]);
            tell_stream(AIPlaysAll::FightTalk::Kind::TURN);
            m_used = false;
            m_missed = false;
            m_held_back = false;
            m_user = Who::UNKNOWN;
            m_memory.pp_used[slot]++;
            return;
        }
        //  Every PP is gone. FIGHT gives STRUGGLE then, without this menu:
        //  the game takes A and says what is wrong.
        press_a(300ms);
    }


    //  ------------------------------------------------------------- the end
    void on_nothing(Screen screen, WallClock now){
        const WallDuration shown = now - m_nothing_since;
        if (m_watch && m_seen){
            //  The bag opens for five seconds before the ball. After the
            //  battle, someone talks in the field.
            m_over = shown > (screen == Screen::OTHER ? 8000ms : 300ms);
            return;
        }
        if (!m_seen){
            if (now - m_change > 25s){
                fail("No battle came: " + m_settings.label);
            }
            //  The trainer's words before the battle.
            if (screen == Screen::WHITE_TEXT && shown > 700ms && now - m_last_press > 700ms){
                m_last_press = now;
                press_b();
            }
            return;
        }
        if (screen == Screen::WHITE_TEXT || screen == Screen::WHITE_YES_NO){
            //  Someone talks: the field is back.
            m_over = shown > 300ms;
            return;
        }
        //  Black after the battle, then a picture without the text box: the
        //  field. (The evolution has the box, and the list of moves is known.)
        if (m_black){
            m_over = shown > 800ms;
            return;
        }
        //  The black was not seen, or this is the bag or the party, opened by a
        //  button that went wrong: B leaves those. It does nothing in the field.
        if (shown > 3000ms && !m_tried_b){
            m_tried_b = true;
            m_nothing_since = now;
            if (!m_escaped && !m_foe_down){
                press_b();
            }
            return;
        }
        m_over = m_tried_b && shown > 2000ms;
    }


private:
    const StoryBattleSettings& m_settings;
    const std::function<void(int level)>& m_level_changed;
    int m_level_at_start = m_settings.level;
    int m_levels_gained = 0;
    bool m_level_checked = false;   //  with the own health box
    int m_other_level = 0;          //  what the box had in the last text
    bool m_level_text = false;      //  "grew to LV. N!" is shown and not counted yet
    bool m_level_counted = false;   //  it is counted
    std::string m_name_read;        //  the lead's name, in its health box
    int m_name_looks = 0;
    StoryBattleReport m_report;
    AIPlaysAll::FightRecap::FightNotes m_notes;
    bool m_told_start = false;

    Screen m_screen = Screen::OTHER;
    WallClock m_screen_since;       //  or since the last answer
    WallClock m_change;             //  the last time something went on
    WallClock m_nothing_since;      //  no part of a battle since then
    bool m_seen = false;
    bool m_black = false;
    bool m_tried_b = false;
    bool m_over = false;

    bool m_trainer = false;
    static constexpr int MAX_RUN_TRIES = 5;
    bool m_flee;                    //  RUN and not FIGHT, if it can
    bool m_watch;                   //  someone else's battle
    bool m_trapped = false;
    bool m_escaped = false;
    int m_run_tries = 0;

    std::string m_foe_name;
    std::vector<uint8_t> m_foe_look;
    int m_foe_level = 0;
    double m_foe_hp = 1;
    bool m_foe_down = false;
    double m_own_hp = 1;
    int m_empty_bar = 0;            //  how often in a row it was seen empty

    int m_read_tries = 0;
    int m_last_slot = -1;           //  used in this turn
    bool m_moved = false;           //  a turn was played
    bool m_used = false;            //  "X used Y!" of the lead came
    bool m_missed = false;
    bool m_held_back = false;
    Who m_user = Who::UNKNOWN;      //  whose move the text is about
    double m_hp_before = -1;
    int m_no_change[4] = {0, 0, 0, 0};
    int m_same_bar[4] = {0, 0, 0, 0};   //  also counts turns that were not understood
    double m_hit[4] = {0, 0, 0, 0};     //  what the last hit took off this foe
    uint8_t m_no_effect = 0;        //  slots that do nothing to this foe
    uint8_t m_refused = 0;          //  slots the game does not take now
    int m_refused_turns = 0;
};


class StoryLearn : public StoryTextPlayer{
public:
    StoryLearn(
        ConsoleHandle& console, ProControllerContext& context,
        const std::string& starter, StoryBattleMemory& memory, const std::string& move, StoryGame game
    )
        : StoryTextPlayer(console, context, starter, memory, 0, game)
        , m_name(move)
    {}

    StoryLearnEnd run(){
        const WallClock start = current_time();
        WallClock change = start;
        WallClock nothing_since = start;
        WallClock screen_since = start;
        Screen last = Screen::OTHER;
        bool words = false;
        bool refused = false;
        while (true){
            VideoSnapshot snap = snapshot();
            const ImageViewRGB32 frame = *snap.frame;
            const Picture picture = StoryBattleScreen::read_picture(frame, m_game);
            const WallClock now = current_time();
            if (picture.screen != last){
                last = picture.screen;
                change = now;
                nothing_since = now;
                screen_since = now;
            }
            if (now - change > 45s || now - start > 5min){
                fail(
                    std::string("Learning a move is stuck at ") + StoryBattleScreen::screen_name(picture.screen) +
                    (m_text.empty() ? "" : " (last text: " + m_text + ")")
                );
            }
            switch (picture.screen){
            case Screen::WHITE_TEXT:
            case Screen::WHITE_YES_NO:
                if (read_new_text(frame, picture.party ? Letters::PARTY_TEXT : Letters::WHITE_BOX_TEXT)){
                    change = now;
                    if ((m_message.kind == Kind::OFFERED || m_message.kind == Kind::DELETE_QUESTION) && !m_name.empty()){
                        m_message.name = m_name;
                    }
                    if (m_message.kind == Kind::NOT_POSSIBLE){
                        log("The move cannot be learned.", COLOR_ORANGE);
                        refused = true;
                        words = true;
                    }
                    words |= learn_text();
                }
                if (picture.screen == Screen::WHITE_TEXT){
                    //  "X learned Y!" waits for a button without an arrow.
                    if (m_message.kind == Kind::LEARNED && now - m_text_since > 1500ms && now - m_last_press > 800ms){
                        m_last_press = now;
                        press_a();
                    }else{
                        press_on(picture.arrow);
                    }
                    break;
                }
                if (differences(m_look, m_read_look) <= 3 && !m_text.empty() && answer_learn_question()){
                    screen_since = current_time();
                }else if (words && now - screen_since > 1500ms){
                    answer_unknown_question();
                    screen_since = current_time();
                }
                break;
            case Screen::MOVE_LIST:
                words = true;
                choose_in_list();
                forget_text();
                break;
            case Screen::BLACK:
                break;
            default:
                if (!words && now - start > 10s){
                    log("No words about a new move came.", COLOR_ORANGE);
                    return StoryLearnEnd::NOTHING;
                }
                if (words && now - nothing_since > 1200ms){
                    return m_learned ? StoryLearnEnd::LEARNED : StoryLearnEnd::NOT_LEARNED;
                }
                break;
            }
            if ((m_learned || refused) && picture.screen != Screen::WHITE_TEXT && picture.screen != Screen::WHITE_YES_NO &&
                picture.screen != Screen::MOVE_LIST && now - nothing_since > 500ms
            ){
                return m_learned ? StoryLearnEnd::LEARNED : StoryLearnEnd::NOT_LEARNED;
            }
            wait(50ms);
        }
    }

private:
    const std::string m_name;
};

}


StoryBattleReport run_story_battle(
    ConsoleHandle& console, ProControllerContext& context,
    const StoryBattleSettings& settings, StoryBattleMemory& memory,
    const std::function<void(int level)>& level_changed
){
    return StoryBattle(console, context, settings, memory, level_changed).run();
}
AIPlaysAll::FightRecap::Fight fight_of(
    const StoryBattleReport& report, const std::string& where, const std::string& starter
){
    using AIPlaysAll::FightRecap::End;
    AIPlaysAll::FightRecap::FightNotes notes;
    notes.start();
    std::vector<std::string> fainted = report.fainted;
    const std::string lead = starter.empty()
        ? report.lead : std::string(StoryFight::lead_species_name(starter, report.level));
    for (const std::string& foe : report.foes){
        notes.foe(foe);
        const auto iter = std::find(fainted.begin(), fainted.end(), foe);
        if (iter != fainted.end()){
            fainted.erase(iter);
            notes.foe_down();
            notes.own(lead);
        }
    }
    for (const std::string& move : report.moves){
        notes.move(move);
    }
    //  (Won only if a foe was seen to faint: the end alone is not told.)
    const End end = report.end == StoryBattleEnd::LOST ? End::LOST
        : report.end == StoryBattleEnd::WON && !report.fainted.empty() ? End::WON : End::NONE;
    AIPlaysAll::FightRecap::Fight fight = notes.finish(end, report.wild, where);
    fight.hp = report.hp_left;
    fight.lost = report.hp_lost;
    return fight;
}
StoryLearnEnd run_story_learn(
    ConsoleHandle& console, ProControllerContext& context,
    const std::string& starter, StoryBattleMemory& memory, const std::string& move, StoryGame game
){
    return StoryLearn(console, context, starter, memory, move, game).run();
}


}
}
}
