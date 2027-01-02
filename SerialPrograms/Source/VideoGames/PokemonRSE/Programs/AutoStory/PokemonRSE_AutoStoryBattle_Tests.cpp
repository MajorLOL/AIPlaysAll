/*  Pokemon RSE Autostory Battles Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cctype>
#include <cmath>
#include <initializer_list>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDex.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_AutoStory.h"
#include "PokemonRSE_AutoStoryBattle.h"
#include "PokemonRSE_AutoStoryBattle_Tests.h"
#include "PokemonRSE_AutoStoryMenus.h"
#include "PokemonRSE_AutoStoryRuntime.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


namespace{

using namespace StoryBattleScreen;
namespace Dex = PokemonFRLG::AutoStoryDex;

//  Colors of graphics/battle_interface (textbox_0.pal, text.pal, text_pp.pal,
//  the health box, ball_display.png), graphics/text_window/1.png and
//  graphics/summary_screen.
const uint32_t WHITE = combine_rgb(255, 255, 255);
const uint32_t TEAL = combine_rgb(107, 165, 165);
const uint32_t TEAL_SHADOW = combine_rgb(107, 90, 115);
const uint32_t BOX_RED = combine_rgb(214, 74, 57);
const uint32_t BOX_DARK = combine_rgb(74, 66, 82);
const uint32_t ARROW_RED = combine_rgb(255, 0, 0);
const uint32_t LETTER = combine_rgb(74, 74, 74);
const uint32_t LETTER_SHADOW = combine_rgb(214, 214, 206);
const uint32_t WINDOW_FRAME = combine_rgb(115, 107, 132);
const uint32_t HEALTH_BOX = combine_rgb(255, 255, 222);
const uint32_t HEALTH_BOX_LETTER = combine_rgb(66, 66, 66);
const uint32_t HEALTH_BOX_FRAME = combine_rgb(33, 57, 0);

//  The pixels of the frame around a window that have a color. 8: all of them,
//  as half of the 20 frames have. In Ruby and Sapphire each of the 20 frames has
//  at least one row and column of white next to the letters: 7.
thread_local size_t frame_edge = 6;

class BattleScreen{
public:
    explicit BattleScreen(uint32_t background)
        : m_image(240, 160)
    {
        m_image.fill(background);
        for (size_t y = 0; y < 112; y += 4){
            rect(0, y, 240, 1, combine_rgb(214, 247, 206));
        }
    }

    void rect(size_t x, size_t y, size_t width, size_t height, uint32_t color){
        for (size_t r = y; r < y + height && r < 160; r++){
            for (size_t c = x; c < x + width && c < 240; c++){
                m_image.pixel(c, r) = color;
            }
        }
    }
    //  Letters of 5 pixels wide in the rows where the game's fonts have them.
    void text(size_t x, size_t y, const std::string& letters, uint32_t color, uint32_t shadow){
        for (char ch : letters){
            if (ch != ' '){
                const size_t top = std::islower((unsigned char)ch) ? 6 : 3;
                rect(x + 1, y + top + 1, 5, 12 - top, shadow);
                rect(x, y + top, 1, 12 - top, color);
                rect(x + 4, y + top, 1, 12 - top, color);
                rect(x, y + top + 3, 5, 1, color);
                rect(x + 1, y + top + 4, 3, 1, shadow);
            }
            x += 6;
        }
    }
    //  A window of tiles with the frame of the option FRAME TYPE 1, or a wide one.
    void window(size_t x0, size_t y0, size_t x1, size_t y1){
        rect(x0 * 8, y0 * 8, (x1 - x0 + 1) * 8, (y1 - y0 + 1) * 8, combine_rgb(41, 49, 49));
        rect(x0 * 8 + 2, y0 * 8 + 2, (x1 - x0 + 1) * 8 - 4, (y1 - y0 + 1) * 8 - 4, WINDOW_FRAME);
        rect(
            x0 * 8 + frame_edge, y0 * 8 + frame_edge,
            (x1 - x0 + 1) * 8 - 2 * frame_edge, (y1 - y0 + 1) * 8 - 2 * frame_edge, WHITE
        );
    }
    //  "bob": the arrow goes down by up to two pixels and up again.
    void text_box(const std::string& first, const std::string& second, bool arrow, size_t bob = 0){
        rect(0, 112, 240, 48, BOX_DARK);
        rect(1, 115, 238, 42, BOX_RED);
        rect(8, 117, 224, 38, TEAL);
        text(16, 121, first, WHITE, TEAL_SHADOW);
        text(16, 137, second, WHITE, TEAL_SHADOW);
        if (arrow){
            //  With an outline in the color of the letters.
            const size_t x = 17 + 6 * second.size();
            const size_t y = 140 + bob;
            rect(x, y, 7, 5, WHITE);
            rect(x + 2, y + 5, 3, 2, WHITE);
            rect(x + 1, y + 1, 5, 3, ARROW_RED);
            rect(x + 3, y + 4, 1, 2, ARROW_RED);
        }
    }
    //  Tiles 1 and 2 of the text box: an arrow to the right.
    void cursor(size_t x, size_t y){
        for (size_t c = 0; c < 5; c++){
            rect(x + 1 + c, y + 4 + c, 1, 11 - 2 * c, combine_rgb(74, 66, 82));
        }
    }
    void hp_bar(size_t x, size_t y, int filled, uint32_t color){
        rect(x - 1, y - 2, 50, 1, combine_rgb(82, 107, 90));
        rect(x, y - 1, 48, 4, WHITE);
        rect(x, y, 48, 2, combine_rgb(78, 86, 90));
        rect(x, y, (size_t)filled, 2, color);
        rect(x - 1, y + 3, 50, 1, combine_rgb(82, 107, 90));
    }
    //  A digit of the health boxes from its strokes: left and right in the rows
    //  1, 2 and 4, the middle.
    void digit(size_t x, size_t y, int digit){
        static const char* const STROKES[10] = {
            "######.", "......#", "##.#..#", "##.#.##", "#.#.#.#", "#.#..##", "###.###", ".#.#..#", "#######", "####.##",
        };
        const std::string strokes = STROKES[digit];
        rect(x + 1, y, 2, 1, HEALTH_BOX_LETTER);
        rect(x + 1, y + 6, 2, 1, HEALTH_BOX_LETTER);
        for (size_t c = 0; c < 6; c++){
            static const size_t ROWS[3] = {1, 2, 4};
            if (strokes[c] == '#'){
                rect(x + (c % 2) * 3, y + ROWS[c / 2], 1, 1, HEALTH_BOX_LETTER);
            }
        }
        if (strokes[6] == '#'){
            rect(x + 1, y + 3, 2, 1, HEALTH_BOX_LETTER);
        }
    }
    //  UpdateLvlInHealthbox(): "Lv" and up to three digits, the last one always
    //  at the same place. "x": where "Lv100" begins.
    void level(size_t x, size_t y, int level){
        const std::string digits = std::to_string(level);
        x += 5 * (3 - digits.size());
        rect(x, y, 1, 7, HEALTH_BOX_LETTER);
        rect(x + 1, y + 6, 2, 1, HEALTH_BOX_LETTER);
        rect(x + 4, y + 3, 1, 3, HEALTH_BOX_LETTER);
        rect(x + 5, y + 6, 1, 1, HEALTH_BOX_LETTER);
        rect(x + 6, y + 3, 1, 3, HEALTH_BOX_LETTER);
        x += 8;
        for (char c : digits){
            digit(x, y, c - '0');
            x += 5;
        }
    }
    void health_boxes(size_t bounce){
        rect(14, 16, 90, 25, HEALTH_BOX_FRAME);
        rect(16, 18, 86, 21, HEALTH_BOX);
        text(20, 17, "FOE", HEALTH_BOX_LETTER, combine_rgb(222, 214, 181));
        hp_bar(52, 33, 48, combine_rgb(102, 234, 152));
        rect(136, 74 + bounce, 90, 34, HEALTH_BOX_FRAME);
        rect(138, 76 + bounce, 86, 30, HEALTH_BOX);
        text(142, 75 + bounce, "OWN", HEALTH_BOX_LETTER, combine_rgb(222, 214, 181));
        hp_bar(174, 91 + bounce, 24, combine_rgb(230, 202, 32));
    }

    //  ------------------------------------------------- Ruby and Sapphire
    //  The red outline of the menus (src/menu_cursor.c of pret/pokeruby).
    void outline(size_t x, size_t y, size_t width){
        const uint32_t color = combine_rgb(255, 99, 90);
        rect(x, y, width, 1, color);
        rect(x, y + 15, width, 1, color);
        rect(x - 1, y + 1, 1, 14, color);
        rect(x + width, y + 1, 1, 14, color);
    }
    struct Stroke{
        uint8_t x, y, width, height;
    };
    void strokes(size_t x, size_t y, const std::vector<Stroke>& list, uint32_t color){
        for (const Stroke& stroke : list){
            rect(x + stroke.x, y + stroke.y, stroke.width, stroke.height, color);
        }
    }
    //  A digit of the health boxes: 4 pixels wide, 7 high.
    void ruby_digit(size_t x, size_t y, int digit){
        static const std::vector<Stroke> DIGITS[10] = {
            {{2, 0, 1, 1}, {1, 1, 1, 5}, {3, 1, 1, 5}, {2, 6, 1, 1}},
            {{2, 0, 1, 7}, {1, 1, 1, 1}, {1, 6, 3, 1}},
            {{1, 0, 2, 1}, {0, 1, 1, 1}, {3, 1, 1, 2}, {2, 3, 1, 1}, {1, 4, 1, 1}, {0, 5, 1, 1}, {0, 6, 4, 1}},
            {{1, 0, 2, 1}, {0, 1, 1, 1}, {3, 1, 1, 2}, {1, 3, 2, 1}, {3, 4, 1, 2}, {0, 5, 1, 1}, {1, 6, 2, 1}},
            {{1, 0, 2, 1}, {0, 1, 1, 5}, {2, 1, 1, 6}, {1, 5, 3, 1}},
            {{0, 0, 4, 1}, {0, 1, 1, 3}, {1, 3, 2, 1}, {3, 4, 1, 2}, {0, 5, 1, 1}, {1, 6, 2, 1}},
            {{1, 0, 2, 1}, {0, 1, 1, 5}, {3, 1, 1, 1}, {1, 3, 2, 1}, {3, 4, 1, 2}, {1, 6, 2, 1}},
            {{0, 0, 4, 1}, {3, 1, 1, 2}, {2, 3, 1, 2}, {1, 5, 1, 2}},
            {{1, 0, 2, 1}, {0, 1, 1, 2}, {3, 1, 1, 2}, {1, 3, 2, 1}, {0, 4, 1, 2}, {3, 4, 1, 2}, {1, 6, 2, 1}},
            {{1, 0, 2, 1}, {0, 1, 1, 2}, {3, 1, 1, 5}, {1, 3, 2, 1}, {0, 5, 1, 1}, {1, 6, 2, 1}},
        };
        strokes(x, y, DIGITS[digit], HEALTH_BOX_LETTER);
    }
    //  ":" and the digits from the left, 100 without the ":". "x": of the ":".
    void ruby_level(size_t x, size_t y, int level){
        if (level < 100){
            rect(x, y, 2, 2, HEALTH_BOX_LETTER);
            rect(x, y + 4, 2, 2, HEALTH_BOX_LETTER);
        }
        x += level < 100 ? 4 : 0;
        x -= level < 100 ? 0 : 1;
        for (char c : std::to_string(level)){
            ruby_digit(x, y, c - '0');
            x += 5;
        }
    }
    //  The PP: 5 pixels wide, 11 high. A number below 10 has nothing before it.
    void ruby_number(size_t x, size_t y, int number){
        static const std::vector<Stroke> DIGITS[10] = {
            {{2, 0, 2, 1}, {1, 1, 1, 9}, {4, 1, 1, 9}, {2, 10, 2, 1}},
            {{1, 0, 2, 1}, {2, 1, 1, 10}, {1, 10, 3, 1}},
            {{1, 0, 3, 1}, {0, 1, 1, 3}, {4, 1, 1, 4}, {3, 5, 1, 2}, {2, 7, 1, 1}, {1, 8, 1, 1}, {0, 9, 1, 1}, {0, 10, 5, 1}},
            {{1, 0, 3, 1}, {0, 1, 1, 2}, {4, 1, 1, 4}, {2, 5, 2, 1}, {4, 6, 1, 4}, {0, 9, 1, 1}, {1, 10, 3, 1}},
            {{2, 0, 2, 1}, {1, 1, 1, 2}, {3, 1, 1, 10}, {0, 3, 1, 6}, {0, 8, 5, 1}},
            {{0, 0, 5, 1}, {0, 1, 1, 4}, {1, 4, 3, 1}, {4, 5, 1, 5}, {0, 9, 1, 1}, {1, 10, 3, 1}},
            {{1, 0, 3, 1}, {0, 1, 1, 9}, {4, 1, 1, 1}, {1, 4, 3, 1}, {4, 5, 1, 5}, {1, 10, 3, 1}},
            {{0, 0, 5, 1}, {4, 1, 1, 4}, {3, 5, 1, 2}, {2, 7, 1, 4}},
            {{1, 0, 3, 1}, {0, 1, 1, 4}, {4, 1, 1, 4}, {1, 5, 3, 1}, {0, 6, 1, 4}, {4, 6, 1, 4}, {1, 10, 3, 1}},
            {{1, 0, 3, 1}, {0, 1, 1, 4}, {4, 1, 1, 9}, {1, 5, 3, 1}, {0, 9, 1, 1}, {1, 10, 3, 1}},
        };
        if (number >= 10){
            strokes(x, y, DIGITS[number / 10 % 10], LETTER);
        }
        strokes(x + 6, y, DIGITS[number % 10], LETTER);
    }

    ImageRGB32 screen(size_t height) const{
        const size_t width = height * 16 / 9;
        const ImageFloatBox box = GameSettings::instance().GAME_BOX.inner_to_outer({0, 0, 1, 1});
        ImageRGB32 out(width, height);
        for (size_t r = 0; r < height; r++){
            const double y = (((double)r + 0.5) / (double)height - box.y) / box.height * 160;
            for (size_t c = 0; c < width; c++){
                const double x = (((double)c + 0.5) / (double)width - box.x) / box.width * 240;
                out.pixel(c, r) = x < 0 || x >= 240 || y < 0 || y >= 160
                    ? combine_rgb(0, 0, 0)
                    : m_image.pixel((size_t)x, (size_t)y);
            }
        }
        return out;
    }

private:
    ImageRGB32 m_image;
};

const uint32_t FIELD = combine_rgb(222, 255, 214);

BattleScreen battle(){
    BattleScreen ret(FIELD);
    ret.health_boxes(0);
    return ret;
}
BattleScreen action_menu(int cursor){
    BattleScreen ret(FIELD);
    ret.health_boxes(2);
    ret.text_box("What will", "OWN do", false);
    ret.window(15, 14, 29, 19);
    ret.text(136, 121, "FIGHT", LETTER, LETTER_SHADOW);
    ret.text(192, 121, "BAG", LETTER, LETTER_SHADOW);
    ret.text(136, 137, "POKEMON", LETTER, LETTER_SHADOW);
    ret.text(192, 137, "RUN", LETTER, LETTER_SHADOW);
    ret.cursor(cursor & 1 ? 184 : 128, cursor & 2 ? 136 : 120);
    return ret;
}
BattleScreen fight_menu(int cursor, uint32_t pp_color){
    BattleScreen ret = battle();
    ret.rect(0, 112, 240, 48, combine_rgb(0, 0, 0));
    ret.window(0, 14, 19, 19);
    ret.window(20, 14, 29, 19);
    ret.rect(159, 112, 2, 48, combine_rgb(0, 0, 0));
    ret.text(16, 121, "MUD-SLAP", LETTER, LETTER_SHADOW);
    ret.text(88, 121, "TACKLE", LETTER, LETTER_SHADOW);
    ret.text(16, 137, "WATER GUN", LETTER, LETTER_SHADOW);
    ret.text(88, 137, "BIDE", LETTER, LETTER_SHADOW);
    ret.text(168, 121, "PP    10/35", pp_color, LETTER_SHADOW);
    ret.text(168, 137, "TYPE/NORMAL", LETTER, LETTER_SHADOW);
    ret.cursor(cursor & 1 ? 80 : 8, cursor & 2 ? 136 : 120);
    return ret;
}
BattleScreen yes_no(int cursor){
    BattleScreen ret = battle();
    ret.text_box("Delete a move to make", "room for MUD SHOT", false);
    ret.window(24, 8, 29, 13);
    ret.text(208, 73, "Yes", LETTER, LETTER_SHADOW);
    ret.text(208, 89, "No", LETTER, LETTER_SHADOW);
    ret.cursor(200, cursor == 0 ? 72 : 88);
    return ret;
}
BattleScreen stats(){
    BattleScreen ret = battle();
    ret.text_box("OWN grew to", "LV. 12", false);
    ret.window(18, 7, 29, 19);
    static const char* NAMES[] = {"MAX. HP", "ATTACK", "DEFENSE", "SP. ATK", "SP. DEF", "SPEED"};
    for (size_t c = 0; c < 6; c++){
        ret.text(152, 64 + 15 * c, NAMES[c], LETTER, LETTER_SHADOW);
        ret.text(208, 64 + 15 * c, "+ 2", LETTER, LETTER_SHADOW);
    }
    return ret;
}
//  "cursor" -1: the frame blinks, off now.
BattleScreen move_list(int cursor){
    BattleScreen ret(combine_rgb(82, 0, 255));
    ret.rect(0, 0, 240, 16, combine_rgb(255, 231, 255));
    ret.rect(0, 16, 240, 5, combine_rgb(0, 107, 99));
    ret.rect(0, 21, 80, 88, combine_rgb(156, 222, 165));
    ret.rect(80, 21, 2, 139, BOX_DARK);
    ret.rect(82, 23, 158, 135, combine_rgb(82, 0, 255));
    ret.rect(83, 32, 156, 80, combine_rgb(247, 255, 247));
    ret.rect(118, 32, 76, 80, combine_rgb(173, 222, 222));
    ret.rect(83, 120, 156, 32, combine_rgb(247, 255, 247));
    for (size_t c = 0; c < 5; c++){
        ret.text(
            120, 33 + 16 * c, "MOVE NAME",
            c < 4 ? WHITE : combine_rgb(255, 189, 181), c < 4 ? combine_rgb(99, 99, 99) : combine_rgb(214, 115, 107)
        );
    }
    if (cursor >= 0){
        const size_t y = 32 + 16 * (size_t)cursor;
        ret.rect(84, y, 154, 2, combine_rgb(255, 82, 49));
        ret.rect(84, y + 14, 154, 2, combine_rgb(255, 82, 49));
        ret.rect(84, y, 2, 16, combine_rgb(255, 82, 49));
        ret.rect(236, y, 2, 16, combine_rgb(255, 82, 49));
    }
    return ret;
}
//  The field and the party menu. "cursor" -2: no question.
BattleScreen white_box(int cursor, bool arrow){
    BattleScreen ret(combine_rgb(115, 198, 165));
    ret.rect(0, 113, 240, 45, combine_rgb(0, 206, 189));
    ret.rect(7, 117, 226, 38, WHITE);
    ret.text(16, 121, "Should a move be deleted", combine_rgb(99, 99, 99), LETTER_SHADOW);
    ret.text(16, 137, "and replaced with THIS", combine_rgb(99, 99, 99), LETTER_SHADOW);
    if (arrow){
        ret.rect(200, 142, 7, 2, ARROW_RED);
        ret.rect(202, 144, 3, 2, ARROW_RED);
    }
    if (cursor >= 0){
        ret.window(20, 8, 26, 13);
        ret.text(176, 73, "YES", combine_rgb(99, 99, 99), LETTER_SHADOW);
        ret.text(176, 89, "NO", combine_rgb(99, 99, 99), LETTER_SHADOW);
        const size_t y = cursor == 0 ? 73 : 89;
        for (size_t c = 0; c < 4; c++){
            ret.rect(168 + c, y + 4 + c, 1, 8 - 2 * c, combine_rgb(99, 99, 99));
        }
    }
    return ret;
}


//  ----------------------------------------------------------- Ruby and Sapphire
//  src/battle_bg.c, src/battle_controller_player.c, src/pokemon_summary_screen.c,
//  src/menu.c and src/start_menu.c of pret/pokeruby.
BattleScreen ruby_action_menu(int cursor){
    BattleScreen ret(FIELD);
    ret.health_boxes(2);
    ret.text_box("What will", "OWN do", false);
    ret.window(17, 14, 29, 19);
    ret.text(144, 121, "FIGHT", LETTER, LETTER_SHADOW);
    ret.text(190, 121, "BAG", LETTER, LETTER_SHADOW);
    ret.text(144, 137, "POKEMON", LETTER, LETTER_SHADOW);
    ret.text(190, 137, "RUN", LETTER, LETTER_SHADOW);
    ret.outline(cursor & 1 ? 190 : 144, cursor & 2 ? 136 : 120, 42);
    return ret;
}
BattleScreen ruby_fight_menu(int cursor, int left, int max){
    BattleScreen ret = battle();
    ret.window(0, 14, 21, 19);
    ret.window(22, 14, 29, 19);
    ret.text(8, 121, "MUD-SLAP", LETTER, LETTER_SHADOW);
    ret.text(88, 121, "TACKLE", LETTER, LETTER_SHADOW);
    ret.text(8, 137, "WATER GUN", LETTER, LETTER_SHADOW);
    ret.text(88, 137, "BIDE", LETTER, LETTER_SHADOW);
    ret.text(184, 121, "PP", LETTER, LETTER_SHADOW);
    ret.ruby_number(202, 122, left);
    ret.rect(216, 122, 1, 11, LETTER);
    ret.ruby_number(220, 122, max);
    ret.text(184, 137, "NORMAL", LETTER, LETTER_SHADOW);
    ret.outline(cursor & 1 ? 88 : 8, cursor & 2 ? 136 : 120, 72);
    return ret;
}
BattleScreen ruby_yes_no(int cursor){
    BattleScreen ret = battle();
    ret.text_box("Delete a move to make", "room for MUD SHOT", false);
    ret.window(24, 8, 29, 13);
    ret.text(200, 73, "Yes", LETTER, LETTER_SHADOW);
    ret.text(200, 89, "No", LETTER, LETTER_SHADOW);
    ret.outline(200, cursor == 0 ? 72 : 88, 32);
    return ret;
}
BattleScreen ruby_stats(){
    BattleScreen ret = battle();
    ret.text_box("OWN grew to", "LV. 12", false);
    ret.window(11, 0, 29, 7);
    static const char* NAMES[] = {"MAX. HP", "ATTACK", "DEFENSE", "SP. ATK", "SP. DEF", "SPEED"};
    for (size_t c = 0; c < 6; c++){
        ret.text(96 + 72 * (c / 3), 8 + 16 * (c % 3), NAMES[c], LETTER, LETTER_SHADOW);
        ret.text(142 + 72 * (c / 3), 8 + 16 * (c % 3), "+ 2", LETTER, LETTER_SHADOW);
    }
    return ret;
}
BattleScreen ruby_move_list(int cursor){
    const uint32_t blue = combine_rgb(82, 82, 198);
    BattleScreen ret(blue);
    ret.rect(0, 0, 240, 16, combine_rgb(156, 173, 82));
    ret.rect(0, 16, 240, 6, combine_rgb(107, 90, 82));
    ret.rect(0, 16, 80, 91, combine_rgb(189, 173, 239));
    ret.rect(8, 32, 64, 64, combine_rgb(222, 222, 206));
    ret.rect(80, 22, 160, 138, blue);
    ret.rect(86, 32, 148, 64, combine_rgb(247, 255, 247));
    ret.rect(120, 32, 72, 64, combine_rgb(173, 222, 222));
    ret.rect(86, 120, 148, 32, combine_rgb(247, 255, 247));
    for (size_t c = 0; c < 5; c++){
        ret.text(
            120, 33 + 16 * c, "MOVE NAME",
            c < 4 ? WHITE : combine_rgb(255, 189, 181), c < 4 ? combine_rgb(115, 123, 132) : combine_rgb(214, 115, 107)
        );
    }
    if (cursor >= 0){
        const size_t y = 32 + 16 * (size_t)cursor;
        const uint32_t frame = combine_rgb(255, 82, 49);
        ret.rect(86, y, 148, 2, frame);
        ret.rect(86, y + 14, 148, 2, frame);
        ret.rect(86, y, 2, 16, frame);
        ret.rect(232, y, 2, 16, frame);
    }
    return ret;
}
//  The field. "cursor" -2: no question.
BattleScreen ruby_white_box(int cursor, bool arrow){
    BattleScreen ret(combine_rgb(115, 198, 165));
    ret.rect(3, 115, 234, 42, combine_rgb(156, 206, 255));
    ret.rect(7, 117, 226, 38, WHITE);
    ret.text(16, 121, "Would you like to save", LETTER, LETTER_SHADOW);
    ret.text(16, 137, "the game", LETTER, LETTER_SHADOW);
    if (arrow){
        ret.rect(80, 142, 7, 2, ARROW_RED);
        ret.rect(82, 144, 3, 2, ARROW_RED);
    }
    if (cursor >= 0){
        ret.window(20, 8, 26, 13);
        ret.text(168, 73, "YES", LETTER, LETTER_SHADOW);
        ret.text(168, 89, "NO", LETTER, LETTER_SHADOW);
        ret.outline(168, cursor == 0 ? 72 : 88, 40);
    }
    return ret;
}
BattleScreen ruby_start_menu(size_t lines, int cursor){
    static const char* NAMES[] = {"OPTION", "SAVE", "PLAYER", "BAG", "MONSTER", "GEAR", "BOOK"};
    BattleScreen ret(combine_rgb(115, 198, 165));
    ret.window(22, 0, 29, 2 * lines + 3);
    for (size_t c = 0; c < lines; c++){
        ret.text(184, 16 + 16 * c, c + 1 == lines ? "EXIT" : NAMES[(lines - 2 - c) % 7], LETTER, LETTER_SHADOW);
    }
    ret.outline(184, 16 + 16 * (size_t)cursor, 48);
    return ret;
}


//  PROF. BIRCH's speech, src/main_menu.c: the window at tiles (2, 13) to (27, 18)
//  and a list of "lines" from (2, "top") on, as wide as "width" pixels inside.
BattleScreen ruby_birch(bool arrow){
    BattleScreen ret(combine_rgb(0, 0, 0));
    ret.rect(0, 0, 240, 160, combine_rgb(0, 0, 0));
    ret.rect(80, 60, 100, 24, combine_rgb(255, 255, 156));
    ret.window(2, 13, 27, 18);
    ret.text(24, 112, "Welcome to the world", LETTER, LETTER_SHADOW);
    ret.text(24, 128, "of this game", LETTER, LETTER_SHADOW);
    if (arrow){
        ret.rect(98, 133, 7, 2, ARROW_RED);
        ret.rect(100, 135, 3, 2, ARROW_RED);
    }
    return ret;
}
BattleScreen ruby_birch_list(size_t top, size_t width, size_t lines, int cursor){
    static const char* NAMES[] = {"ONE", "TWO", "THREE", "FOUR", "FIVE"};
    BattleScreen ret = ruby_birch(false);
    ret.window(2, top, 3 + width / 8, top + 2 * lines + 1);
    for (size_t c = 0; c < lines; c++){
        ret.text(24, 8 * top + 8 + 16 * c, NAMES[c], LETTER, LETTER_SHADOW);
    }
    ret.outline(24, 8 * top + 8 + 16 * (size_t)cursor, width);
    return ret;
}
//  The party menu, src/party_menu.c: DisplayPartyMenuMessage() draws a window at
//  tiles (3, 14) to (26, 19), its YES/NO is at (23, 8), and "Teach which
//  POKeMON?" is at (0, 16) to (23, 19). "cursor" -2: no question.
BattleScreen ruby_party(int cursor, bool arrow){
    BattleScreen ret(combine_rgb(66, 107, 82));
    ret.rect(0, 0, 240, 160, combine_rgb(66, 107, 82));
    ret.window(3, 14, 26, 19);
    ret.text(32, 121, "Should a move be deleted", LETTER, LETTER_SHADOW);
    ret.text(32, 137, "and replaced with THIS", LETTER, LETTER_SHADOW);
    if (arrow){
        ret.rect(168, 142, 7, 2, ARROW_RED);
        ret.rect(170, 144, 3, 2, ARROW_RED);
    }
    if (cursor >= 0){
        ret.window(23, 8, 29, 13);
        ret.text(192, 73, "YES", LETTER, LETTER_SHADOW);
        ret.text(192, 89, "NO", LETTER, LETTER_SHADOW);
        ret.outline(192, cursor == 0 ? 72 : 88, 40);
    }
    return ret;
}
BattleScreen ruby_party_prompt(){
    BattleScreen ret(combine_rgb(66, 107, 82));
    ret.rect(0, 0, 240, 160, combine_rgb(66, 107, 82));
    ret.window(0, 16, 23, 19);
    ret.text(8, 137, "Teach which MONSTER", LETTER, LETTER_SHADOW);
    return ret;
}
//  The bag, src/item_menu.c: the dots of the five pockets from (40, 72) on, the
//  list from (112, 16) on. A TM has a dark "No" before its number, an HM a
//  black box (sub_80A4548()).
BattleScreen ruby_bag(int pocket, int cursor, bool girl = false){
    const uint32_t orange = combine_rgb(255, 197, 90);
    BattleScreen ret(combine_rgb(57, 106, 139));
    ret.rect(0, 0, 240, 160, combine_rgb(57, 106, 139));
    ret.rect(109, 4, 126, 152, combine_rgb(41, 57, 65));
    ret.rect(111, 6, 122, 148, orange);
    ret.rect(112, 16, 120, 128, combine_rgb(255, 230, 172));
    for (size_t c = 0; c < 8; c++){
        const size_t y = 16 + 16 * c;
        if (c < 7){
            ret.rect(112, y + 5, 2, 7, LETTER);
            ret.rect(115, y + 5, 2, 7, LETTER);
        }else{
            ret.rect(112, y, 16, 15, combine_rgb(0, 0, 0));
        }
        ret.text(c < 7 ? 120 : 129, y, c < 7 ? "12" : "6", LETTER, LETTER_SHADOW);
        ret.text(136, y, "MOVE NAME", LETTER, LETTER_SHADOW);
        if (c < 7){
            ret.text(214, y, "x", LETTER, LETTER_SHADOW);
            ret.text(226, y, "1", LETTER, LETTER_SHADOW);
        }
    }
    //  The dots, on the lines that the tiles around them have.
    ret.rect(8, 72, 96, 8, girl ? combine_rgb(230, 123, 139) : combine_rgb(106, 180, 213));
    ret.rect(8, 73, 96, 2, girl ? combine_rgb(164, 49, 115) : combine_rgb(41, 123, 164));
    ret.rect(8, 77, 96, 2, girl ? combine_rgb(164, 49, 115) : combine_rgb(41, 123, 164));
    for (int c = 0; c < 5; c++){
        const size_t x = 40 + 8 * (size_t)c;
        if (c == pocket){
            ret.rect(x + 2, 75, 4, 4, girl ? combine_rgb(106, 180, 213) : combine_rgb(255, 0, 0));
        }else{
            ret.rect(x + 3, 76, 2, 2, orange);
        }
    }
    ret.rect(0, 104, 108, 48, WHITE);
    ret.text(4, 104, "What the machine", LETTER, LETTER_SHADOW);
    ret.outline(112, 16 + 16 * (size_t)cursor, 120);
    return ret;
}
//  "Teach ROCK SMASH to a POKeMON?" on it: DisplayYesNoMenu(7, 7, 1), and the
//  text box of the field.
BattleScreen ruby_teach_question(int cursor){
    BattleScreen ret = ruby_bag(2, 7);
    ret.rect(0, 112, 240, 48, combine_rgb(0, 0, 0));
    ret.rect(3, 115, 234, 42, combine_rgb(156, 206, 255));
    ret.rect(7, 117, 226, 38, WHITE);
    ret.text(16, 121, "Teach a move to a", LETTER, LETTER_SHADOW);
    ret.text(16, 137, "MONSTER", LETTER, LETTER_SHADOW);
    ret.window(7, 7, 13, 12);
    ret.text(64, 64, "YES", LETTER, LETTER_SHADOW);
    ret.text(64, 80, "NO", LETTER, LETTER_SHADOW);
    ret.outline(64, cursor == 0 ? 64 : 80, 40);
    return ret;
}
//  The OPTION menu of every game, src/option_menu.c: the row of the cursor on
//  white, the others darker. The brown shadow of what is not chosen is a little
//  redder than in the game, as in a sharp picture.
BattleScreen option_menu(int row, int choice){
    static const std::vector<std::pair<size_t, const char*>> CHOICES[3] = {
        {{120, "SLOW"}, {155, "MID"}, {184, "FAST"}}, {{120, "ON"}, {0, ""}, {190, "OFF"}}, {{120, "SHIFT"}, {0, ""}, {190, "SET"}},
    };
    BattleScreen ret(combine_rgb(0, 0, 0));
    ret.rect(0, 0, 240, 160, combine_rgb(0, 0, 0));
    ret.rect(24, 40, 192, 112, combine_rgb(143, 143, 143));
    ret.rect(24, 40 + 16 * (size_t)row, 192, 16, WHITE);
    for (int c = 0; c < 3; c++){
        const size_t y = 40 + 16 * (size_t)c;
        ret.text(32, y, "BATTLE SCENE", LETTER, LETTER_SHADOW);
        for (int k = 0; k < 3; k++){
            const auto& item = CHOICES[c][(size_t)k];
            const bool chosen = k == (c == row ? choice : 0);
            const int part = c == row ? 16 : 9;
            auto color = [&](int r, int g, int b){
                return combine_rgb((uint8_t)(r * part / 16), (uint8_t)(g * part / 16), (uint8_t)(b * part / 16));
            };
            ret.text(
                item.first, y, item.second,
                chosen ? color(255, 139, 131) : color(255, 180, 82), chosen ? color(255, 49, 24) : color(205, 118, 0)
            );
        }
    }
    return ret;
}


class Test_StoryBattleScreens : public UnitTest{
public:
    Test_StoryBattleScreens()
        : UnitTest("PokemonRSE::StoryBattleScreen - drawn screens")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string error;
        auto check = [&](const std::string& what, const BattleScreen& game, Screen expected, int cursor, bool arrow){
            for (size_t height : {480u, 720u, 1080u}){
                const Picture seen = read_picture(game.screen(height), StoryGame::EMERALD);
                if (error.empty() && (seen.screen != expected || seen.cursor != cursor || seen.arrow != arrow)){
                    error = what + " at " + std::to_string(height) + "p was read as " + screen_name(seen.screen) +
                        ", cursor " + std::to_string(seen.cursor) + (seen.arrow ? ", with" : ", without") + " the arrow.";
                }
            }
        };
        BattleScreen text = battle();
        text.text_box("Wild FOE", "appeared", true);
        check("a text that waits", text, Screen::TEXT, -1, true);
        //  The arrow moves: the text is the same one all the same.
        for (size_t height : {480u, 720u, 1080u}){
            text.text_box("Wild FOE", "appeared", false);
            const std::vector<uint8_t> look = letters_look(text.screen(height), Letters::BATTLE_TEXT, StoryGame::EMERALD);
            for (size_t bob = 0; bob <= 2; bob++){
                text.text_box("Wild FOE", "appeared", true, bob);
                if (error.empty() && letters_look(text.screen(height), Letters::BATTLE_TEXT, StoryGame::EMERALD) != look){
                    error = "The arrow counts as a letter at " + std::to_string(height) + "p.";
                }
            }
        }
        text.text_box("OWN used", "TACKLE", false);
        check("a text that goes on by itself", text, Screen::TEXT, -1, false);
        text.text_box("", "", false);
        check("an empty text box", text, Screen::TEXT, -1, false);
        //  The frame that the player chose, up to the inside of the window.
        frame_edge = 8;
        for (int c = 0; c < 4; c++){
            check("the menu in a wide frame on " + std::to_string(c), action_menu(c), Screen::ACTION_MENU, c, false);
            check("the FIGHT menu in a wide frame on " + std::to_string(c), fight_menu(c, LETTER), Screen::FIGHT_MENU, c, false);
            check("YES/NO in a wide frame on " + std::to_string(c / 2), yes_no(c / 2), Screen::YES_NO, c / 2, false);
        }
        check("the stats in a wide frame", stats(), Screen::STATS, -1, false);
        frame_edge = 6;
        for (int c = 0; c < 4; c++){
            check("the menu on " + std::to_string(c), action_menu(c), Screen::ACTION_MENU, c, false);
            check("the FIGHT menu on " + std::to_string(c), fight_menu(c, LETTER), Screen::FIGHT_MENU, c, false);
            check("the FIGHT menu without PP on " + std::to_string(c), fight_menu(c, combine_rgb(230, 24, 0)), Screen::FIGHT_MENU, c, false);
        }
        for (int c = 0; c < 2; c++){
            check("YES/NO on " + std::to_string(c), yes_no(c), Screen::YES_NO, c, false);
            check("YES/NO in the white box on " + std::to_string(c), white_box(c, false), Screen::WHITE_YES_NO, c, false);
        }
        check("the stats", stats(), Screen::STATS, -1, false);
        for (int c = -1; c < 5; c++){
            check("the list on " + std::to_string(c), move_list(c), Screen::MOVE_LIST, c, false);
        }
        check("the white box", white_box(-2, true), Screen::WHITE_TEXT, -1, true);
        check("a battle without its text box", battle(), Screen::OTHER, -1, false);
        //  src/evolution_scene.c: the text box stays, the rest gets black, and
        //  white for a moment at the end. No health box, no question.
        for (uint32_t color : {combine_rgb(0, 0, 0), combine_rgb(255, 255, 255), FIELD}){
            BattleScreen evolution(color);
            evolution.rect(0, 0, 240, 112, color);
            evolution.text_box("What", "OWN is evolving", false);
            check("an evolution", evolution, Screen::TEXT, -1, false);
            for (size_t height : {480u, 720u, 1080u}){
                const ImageRGB32 screen = evolution.screen(height);
                if (error.empty() && (read_own_hp(screen) >= 0 || read_foe_hp(screen) >= 0 || read_own_level(screen, StoryGame::EMERALD) != 0)){
                    error = "An evolution at " + std::to_string(height) + "p has a health box.";
                }
            }
        }
        BattleScreen black(combine_rgb(0, 0, 0));
        black.rect(0, 0, 240, 160, combine_rgb(8, 8, 8));
        check("black", black, Screen::BLACK, -1, false);
        //  The pictures on the way to and from black and white are no battle.
        for (int grey : {70, 110, 150, 190, 230, 255}){
            BattleScreen fade(combine_rgb((uint8_t)grey, (uint8_t)grey, (uint8_t)grey));
            fade.rect(0, 0, 240, 160, combine_rgb((uint8_t)grey, (uint8_t)grey, (uint8_t)grey));
            check("a grey picture", fade, Screen::OTHER, -1, false);
        }
        BattleScreen white(WHITE);
        white.rect(0, 0, 240, 160, WHITE);
        if (error.empty() && read_picture(white.screen(1080), StoryGame::EMERALD).screen == Screen::FIGHT_MENU){
            error = "A white screen was read as the FIGHT menu.";
        }
        if (!error.empty()){
            return error;
        }
        return true;
    }
};


class Test_StoryBattleBars : public UnitTest{
public:
    Test_StoryBattleBars()
        : UnitTest("PokemonRSE::StoryBattleScreen - HP bars and PP")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (size_t height : {720u, 1080u}){
            for (int filled = 0; filled <= 48; filled++){
                //  MoveBattleBarGraphically(): green over 24 pixels, red up to 9.
                const uint32_t color =
                    filled > 24 ? combine_rgb(102, 234, 152) : filled > 9 ? combine_rgb(230, 202, 32) : combine_rgb(214, 78, 66);
                BattleScreen game(FIELD);
                game.health_boxes(0);
                game.hp_bar(52, 33, filled, color);
                game.hp_bar(174, 91, 48 - filled, combine_rgb(102, 234, 152));
                const ImageRGB32 screen = game.screen(height);
                const double foe = read_foe_hp(screen);
                const double own = read_own_hp(screen);
                if (std::fabs(foe - filled / 48.) > 0.011 || std::fabs(own - (48 - filled) / 48.) > 0.011){
                    return "A foe with " + std::to_string(filled) + " of 48 was read as " + std::to_string(foe * 48) +
                        ", the lead as " + std::to_string(own * 48) + ".";
                }
            }
            for (size_t bounce = 0; bounce <= 2; bounce++){
                BattleScreen game(FIELD);
                game.health_boxes(bounce);
                if (std::fabs(read_own_hp(game.screen(height)) - 0.5) > 0.011){
                    return "The lead's bar " + std::to_string(bounce) + " pixels lower was not read.";
                }
            }
            for (int level = 1; level <= 100; level++){
                BattleScreen game(FIELD);
                game.health_boxes((size_t)level % 3);
                game.level(76, 21, level);
                game.level(198, 79 + (size_t)level % 3, 101 - level);
                const ImageRGB32 screen = game.screen(height);
                if (read_foe_level(screen, StoryGame::EMERALD) != level || read_own_level(screen, StoryGame::EMERALD) != 101 - level){
                    return "The levels " + std::to_string(level) + " and " + std::to_string(101 - level) + " were read as " +
                        std::to_string(read_foe_level(screen, StoryGame::EMERALD)) + " and " + std::to_string(read_own_level(screen, StoryGame::EMERALD)) + ".";
                }
            }
            if (read_foe_hp(BattleScreen(FIELD).screen(height)) >= 0){
                return "An HP bar was read where there is none.";
            }
            const std::pair<uint32_t, PpColor> COLORS[] = {
                {LETTER, PpColor::PLENTY}, {combine_rgb(214, 198, 0), PpColor::HALF},
                {combine_rgb(255, 132, 0), PpColor::QUARTER}, {combine_rgb(230, 24, 0), PpColor::EMPTY},
            };
            for (const auto& item : COLORS){
                if (read_pp_color(fight_menu(1, item.first).screen(height)) != item.second){
                    return "The color of the PP was not read: " + std::to_string((int)item.second) + ".";
                }
            }
        }

        //  The color never makes a right count wrong, and puts a wrong one in its
        //  range. GetCurrentPPToMaxPPState() of the game:
        auto state = [](int left, int max){
            if (max == left){
                return PpColor::PLENTY;
            }
            if (max <= 7){
                return left > (max <= 2 ? 1 : 2) ? PpColor::PLENTY : left == 0 ? PpColor::EMPTY : left == 1 ? PpColor::QUARTER : PpColor::HALF;
            }
            return left == 0 ? PpColor::EMPTY : left <= max / 4 ? PpColor::QUARTER : left > max / 2 ? PpColor::PLENTY : PpColor::HALF;
        };
        for (int max : {5, 10, 15, 20, 25, 30, 35, 40}){
            for (int left = 0; left <= max; left++){
                const PpColor color = state(left, max);
                if (pp_from_color(color, max, left) != left){
                    return std::to_string(left) + " of " + std::to_string(max) + " PP was changed.";
                }
                for (int counted = 0; counted <= max; counted++){
                    if (state(pp_from_color(color, max, counted), max) != color){
                        return std::to_string(counted) + " of " + std::to_string(max) + " PP was not put right.";
                    }
                }
            }
        }

        StoryBattleMemory memory;
        memory.moves[0] = "WATER GUN";      //  25
        memory.moves[1] = "GROWL";
        memory.moves[2] = "TACKLE";         //  35
        if (low_on_damage_pp(memory)){
            return std::string("Few PP left, before the moves were read.");
        }
        memory.moves_read = true;
        memory.pp_used[0] = 25;
        memory.pp_used[2] = 19;
        int left = 0;
        int total = 0;
        if (low_on_damage_pp(memory, &left, &total) || left != 16 || total != 60){
            return "16 of 60 PP were counted as " + std::to_string(left) + " of " + std::to_string(total) + ".";
        }
        memory.pp_used[2] = 20;
        if (!low_on_damage_pp(memory)){
            return std::string("15 of 60 PP are few.");
        }
        memory.healed();
        if (low_on_damage_pp(memory) || memory.pp_left(0) != 25){
            return std::string("The PP were not back after the heal.");
        }
        return true;
    }
};


class Test_StoryBattleRuby : public UnitTest{
public:
    Test_StoryBattleRuby()
        : UnitTest("PokemonRSE::StoryBattleScreen - drawn screens of Ruby and Sapphire")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const StoryGame GAME = StoryGame::RUBY_SAPPHIRE;
        std::string error;
        auto fail = [&](const std::string& what){
            if (error.empty()){
                error = what;
            }
        };
        auto check = [&](const std::string& what, const BattleScreen& game, Screen expected, int cursor, bool arrow){
            for (size_t height : {480u, 720u, 1080u}){
                const ImageRGB32 screen = game.screen(height);
                const std::string at = " at " + std::to_string(height) + "p";
                const Picture seen = read_picture(screen, GAME);
                if (seen.screen != expected || seen.cursor != cursor || seen.arrow != arrow){
                    fail(
                        what + at + " was read as " + screen_name(seen.screen) + ", cursor " +
                        std::to_string(seen.cursor) + (seen.arrow ? ", with" : ", without") + " the arrow."
                    );
                }
                //  What the walks look for.
                const bool field = expected == Screen::WHITE_TEXT || expected == Screen::WHITE_YES_NO;
                const bool in_battle =
                    expected == Screen::TEXT || expected == Screen::ACTION_MENU || expected == Screen::YES_NO || expected == Screen::STATS;
                if (words_shown(screen, GAME) != field || question_shown(screen, GAME) != (expected == Screen::WHITE_YES_NO) ||
                    battle_shown(screen, GAME) != in_battle || start_menu_shown(screen, GAME)
                ){
                    fail(what + at + " counts as something else on the walks.");
                }
            }
        };

        BattleScreen text = battle();
        text.text_box("Wild FOE", "appeared", true);
        check("a text that waits", text, Screen::TEXT, -1, true);
        text.text_box("OWN used", "TACKLE", false);
        check("a text that goes on by itself", text, Screen::TEXT, -1, false);
        for (int c = 0; c < 4; c++){
            check("the menu on " + std::to_string(c), ruby_action_menu(c), Screen::ACTION_MENU, c, false);
            check("the FIGHT menu on " + std::to_string(c), ruby_fight_menu(c, 8, 35), Screen::FIGHT_MENU, c, false);
        }
        for (int c = 0; c < 2; c++){
            check("YES/NO on " + std::to_string(c), ruby_yes_no(c), Screen::YES_NO, c, false);
            check("YES/NO in the field on " + std::to_string(c), ruby_white_box(c, false), Screen::WHITE_YES_NO, c, false);
        }
        check("the stats", ruby_stats(), Screen::STATS, -1, false);
        for (int c = -1; c < 5; c++){
            check("the list on " + std::to_string(c), ruby_move_list(c), Screen::MOVE_LIST, c, false);
        }
        check("the white box", ruby_white_box(-2, true), Screen::WHITE_TEXT, -1, true);
        check("a battle without its text box", battle(), Screen::OTHER, -1, false);
        for (uint32_t color : {combine_rgb(0, 0, 0), combine_rgb(255, 255, 255), FIELD}){
            BattleScreen evolution(color);
            evolution.rect(0, 0, 240, 112, color);
            evolution.text_box("What", "OWN is evolving", false);
            check("an evolution", evolution, Screen::TEXT, -1, false);
        }
        for (int grey : {8, 70, 110, 150, 190, 230, 255}){
            BattleScreen fade(combine_rgb((uint8_t)grey, (uint8_t)grey, (uint8_t)grey));
            fade.rect(0, 0, 240, 160, combine_rgb((uint8_t)grey, (uint8_t)grey, (uint8_t)grey));
            check("a grey picture", fade, grey == 8 ? Screen::BLACK : Screen::OTHER, -1, false);
        }

        for (size_t height : {720u, 1080u}){
            const std::string at = " at " + std::to_string(height) + "p";
            //  The outline of the cursor is no letter: the names do not change with it.
            for (Letters what : {Letters::MOVE_1, Letters::MOVE_2, Letters::MOVE_3, Letters::MOVE_4}){
                const std::vector<uint8_t> look = letters_look(ruby_fight_menu(0, 8, 35).screen(height), what, GAME);
                for (int c = 1; c < 4; c++){
                    if (look != letters_look(ruby_fight_menu(c, 8, 35).screen(height), what, GAME)){
                        fail("The outline counts as a letter" + at + ".");
                    }
                }
            }
            for (int level = 1; level <= 100; level++){
                const size_t bounce = (size_t)level % 3;
                BattleScreen game(FIELD);
                game.health_boxes(bounce);
                game.ruby_level(85, 22, level);
                game.ruby_level(207, 80 + bounce, 101 - level);
                const ImageRGB32 screen = game.screen(height);
                if (read_foe_level(screen, GAME) != level || read_own_level(screen, GAME) != 101 - level){
                    fail(
                        "The levels " + std::to_string(level) + " and " + std::to_string(101 - level) + " were read as " +
                        std::to_string(read_foe_level(screen, GAME)) + " and " + std::to_string(read_own_level(screen, GAME)) + at + "."
                    );
                }
            }
            if (read_foe_level(battle().screen(height), GAME) != 0 || read_own_level(battle().screen(height), GAME) != 0){
                fail("A level was read where there is none" + at + ".");
            }
            for (int max : {5, 10, 15, 20, 25, 30, 35, 40}){
                for (int left = 0; left <= max; left++){
                    int seen = -1;
                    int seen_max = -1;
                    if (!read_pp_numbers(ruby_fight_menu(left % 4, left, max).screen(height), seen, seen_max) || seen != left || seen_max != max){
                        fail(
                            std::to_string(left) + " of " + std::to_string(max) + " PP were read as " +
                            std::to_string(seen) + " of " + std::to_string(seen_max) + at + "."
                        );
                    }
                }
            }
            for (size_t lines = 5; lines <= 8; lines++){
                for (size_t row = 0; row < lines; row++){
                    const ImageRGB32 screen = ruby_start_menu(lines, (int)row).screen(height);
                    if (!start_menu_shown(screen, GAME) || read_start_menu_row(screen) != (int)row || read_start_menu_lines(screen) != (int)lines){
                        fail(
                            "Line " + std::to_string(row) + " of a start menu with " + std::to_string(lines) + " was read as " +
                            std::to_string(read_start_menu_row(screen)) + " of " + std::to_string(read_start_menu_lines(screen)) + at + "."
                        );
                    }
                }
            }
            const ImageRGB32 none = battle().screen(height);
            if (read_start_menu_row(none) >= 0 || read_start_menu_lines(none) != 0){
                fail("A start menu was read where there is none" + at + ".");
            }
        }

        if (!error.empty()){
            return error;
        }
        return true;
    }
};


class Test_StoryRubyMenus : public UnitTest{
public:
    Test_StoryRubyMenus()
        : UnitTest("PokemonRSE::RubyMenus - drawn menus of Ruby and Sapphire")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (size_t edge : {6u, 7u}){
            for (size_t height : {480u, 720u, 1080u}){
                frame_edge = edge;
                const std::string error = failure(height);
                frame_edge = 6;
                if (!error.empty()){
                    return error + " (At " + std::to_string(height) + "p, " + std::to_string(edge) + " pixels of frame.)";
                }
            }
        }
        return true;
    }

private:
    static std::string failure(size_t height){
        using namespace RubyMenus;
        const StoryGame GAME = StoryGame::RUBY_SAPPHIRE;

        //  PROF. BIRCH.
        auto birch = [&](const BattleScreen& game, BirchScreen expected, int expected_line){
            int line = -1;
            const ImageRGB32 screen = game.screen(height);
            return read_birch(screen, line) == expected && line == expected_line && !words_shown(screen, GAME) &&
                !battle_shown(screen, GAME) && !start_menu_shown(screen, GAME);
        };
        if (!birch(ruby_birch(false), BirchScreen::WORDS, -1) || !birch(ruby_birch(true), BirchScreen::WORDS_WAIT, -1)){
            return "The words of PROF. BIRCH were not read.";
        }
        for (int c = 0; c < 5; c++){
            if (c < 2 && !birch(ruby_birch_list(4, 40, 2, c), BirchScreen::BOY_GIRL, c)){
                return "Line " + std::to_string(c) + " of BOY / GIRL was not read.";
            }
            if (c < 2 && !birch(ruby_birch_list(1, 40, 2, c), BirchScreen::YES_NO, c)){
                return "Line " + std::to_string(c) + " of his YES / NO was not read.";
            }
            if (!birch(ruby_birch_list(1, 72, 5, c), BirchScreen::NAMES, c)){
                return "Line " + std::to_string(c) + " of the names was not read.";
            }
        }

        //  The party menu.
        auto party = [&](const BattleScreen& game, Screen expected, int cursor, bool arrow){
            const ImageRGB32 screen = game.screen(height);
            const Picture seen = read_picture(screen, GAME);
            return seen.screen == expected && seen.cursor == cursor && seen.arrow == arrow && seen.party &&
                !words_shown(screen, GAME) && !battle_shown(screen, GAME) && !teach_whom_shown(screen);
        };
        if (!party(ruby_party(-2, true), Screen::WHITE_TEXT, -1, true) || !party(ruby_party(-2, false), Screen::WHITE_TEXT, -1, false)){
            return "The words of the party menu were not read.";
        }
        for (int c = 0; c < 2; c++){
            if (!party(ruby_party(c, false), Screen::WHITE_YES_NO, c, false)){
                return "Line " + std::to_string(c) + " of the party menu's YES / NO was not read.";
            }
        }
        if (!teach_whom_shown(ruby_party_prompt().screen(height))){
            return "The question for the Pokemon was not seen.";
        }

        //  The bag.
        for (bool girl : {false, true}){
            for (int c = 0; c < 8; c++){
                const ImageRGB32 screen = ruby_bag(c % 5, c, girl).screen(height);
                if (read_bag_pocket(screen) != c % 5 || read_bag_line(screen) != c){
                    return "Pocket " + std::to_string(c % 5) + ", line " + std::to_string(c) + " of the " +
                        (girl ? "girl's" : "boy's") + " bag were read as " +
                        std::to_string(read_bag_pocket(screen)) + " and " + std::to_string(read_bag_line(screen)) + ".";
                }
                if (dark_part(screen, bag_machine_name(c)) < 0.05 || read_teach_question(screen) >= 0 || teach_whom_shown(screen)){
                    return "The bag was read as something else too.";
                }
            }
        }
        for (int c = 0; c < 2; c++){
            const ImageRGB32 screen = ruby_teach_question(c).screen(height);
            if (read_teach_question(screen) != c || teach_whom_shown(screen) || !words_shown(screen, GAME)){
                return "Line " + std::to_string(c) + " of the question to teach a move was read as " +
                    std::to_string(read_teach_question(screen)) + ".";
            }
        }

        //  No menu at all.
        int line = -1;
        const std::pair<const char*, BattleScreen> OTHERS[] = {
            {"a battle", battle()}, {"the FIGHT menu", ruby_fight_menu(1, 8, 35)}, {"words of the field", ruby_white_box(0, false)},
            {"the start menu", ruby_start_menu(8, 2)}, {"a list of moves", ruby_move_list(1)},
        };
        for (const auto& item : OTHERS){
            const ImageRGB32 screen = item.second.screen(height);
            if (read_birch(screen, line) != BirchScreen::NONE || read_bag_pocket(screen) >= 0 || read_bag_line(screen) >= 0 ||
                read_teach_question(screen) >= 0 || read_picture(screen, GAME).party
            ){
                return std::string("A menu was seen in ") + item.first + ".";
            }
        }
        for (int grey : {0, 8, 110, 190, 255}){
            BattleScreen plain(combine_rgb(0, 0, 0));
            plain.rect(0, 0, 240, 160, combine_rgb((uint8_t)grey, (uint8_t)grey, (uint8_t)grey));
            const ImageRGB32 screen = plain.screen(height);
            if (read_birch(screen, line) != BirchScreen::NONE || read_bag_pocket(screen) >= 0 || read_teach_question(screen) >= 0 ||
                teach_whom_shown(screen) || read_picture(screen, GAME).party
            ){
                return "A menu was seen in one color: " + std::to_string(grey) + ".";
            }
        }
        return "";
    }
};


class Test_StoryOptionMenu : public UnitTest{
public:
    Test_StoryOptionMenu()
        : UnitTest("PokemonRSE::AutoStory - the choices of the OPTION menu")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (size_t height : {480u, 720u, 1080u}){
            for (int row = 0; row < 3; row++){
                for (int choice = 0; choice < 3; choice++){
                    if (row > 0 && choice == 1){
                        continue;       //  Only TEXT SPEED has three.
                    }
                    const int seen = read_option_choice(option_menu(row, choice).screen(height), row);
                    if (seen != choice){
                        return "Choice " + std::to_string(choice) + " of row " + std::to_string(row) + " was read as " +
                            std::to_string(seen) + " at " + std::to_string(height) + "p.";
                    }
                }
                if (read_option_choice(battle().screen(height), row) >= 0){
                    return std::string("A choice was read where there is no OPTION menu.");
                }
            }
        }
        return true;
    }
};


//  The options "Start at segment" and "End after segment" of a game have one list
//  for its three starters, and the settings name a part by its id.
class Test_StorySegments : public UnitTest{
public:
    Test_StorySegments()
        : UnitTest("PokemonRSE::AutoStory - the parts of each game")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Game = AutoStory::Game;
        using Starter = AutoStory::Starter;
        for (Game game : {Game::EMERALD, Game::RUBY, Game::SAPPHIRE}){
            const PokemonFRLG::StoryScript& first = autostory_routes(game, Starter::TREECKO);
            std::set<std::string> ids;
            for (size_t c = 0; c < first.segment_count; c++){
                ids.insert(first.segments[c].id);
            }
            if (ids.size() != first.segment_count){
                return std::string("Two parts have the same id.");
            }
            for (Starter starter : {Starter::TORCHIC, Starter::MUDKIP}){
                const PokemonFRLG::StoryScript& script = autostory_routes(game, starter);
                if (script.segment_count != first.segment_count){
                    return "A story has " + std::to_string(script.segment_count) + " parts, not " +
                        std::to_string(first.segment_count) + ".";
                }
                for (size_t c = 0; c < script.segment_count; c++){
                    if (std::string(script.segments[c].id) != first.segments[c].id){
                        return std::string("Part ") + script.segments[c].id + " is " + first.segments[c].id +
                            " with another starter.";
                    }
                    if (std::string(script.segments[c].title) != first.segments[c].title){
                        return std::string("Part ") + script.segments[c].id + " has another title with another starter.";
                    }
                }
            }
        }
        return true;
    }
};


//  Each game has its own place to go on from, and only the options of the chosen
//  game are shown. A file of before Ruby and Sapphire is Emerald's.
class Test_StorySettings : public UnitTest{
public:
    Test_StorySettings()
        : UnitTest("PokemonRSE::AutoStory - the settings of each game")
    {}

    //  As a build with only Emerald wrote it.
    static constexpr const char* OLDER = R"json({
        "BATTLE_TRIES": 7,
        "END_SEGMENT": "c3_05_wattson",
        "EXTRA_LEVELS": 2,
        "GO_HOME_WHEN_DONE": true,
        "NEW_GAME": true,
        "NOTIFICATIONS": {
            "Enabled": true,
            "m_table": [
                {
                    "Enabled": true,
                    "Ping": false,
                    "RateLimitSeconds": 3600,
                    "Tags": "Notifs",
                    "slug": "Status Update"
                },
                {
                    "Enabled": true,
                    "Ping": true,
                    "RateLimitSeconds": 0,
                    "Screenshot0": "jpg",
                    "Tags": "Notifs",
                    "slug": "Program Finished"
                },
                {
                    "Enabled": true,
                    "Ping": true,
                    "RateLimitSeconds": 0,
                    "Screenshot0": "png",
                    "Tags": "Notifs",
                    "slug": "Program Error (Fatal)"
                }
            ]
        },
        "RESTART_AFTER_ERROR": true,
        "RETRIES": 4,
        "STARTER": "torchic",
        "STARTER_LEVEL": 23,
        "START_SEGMENT": "c2_06_brawly",
        "START_STEP": 5
    })json";

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Game = AutoStory::Game;
        using Starter = AutoStory::Starter;
        const JsonValue older = parse_json(OLDER);

        AutoStory program;
        std::string wrong = shown(program, Game::EMERALD);
        if (!wrong.empty()){
            return "Before the settings are loaded: " + wrong;
        }
        program.load_json(older);
        wrong = shown(program, Game::EMERALD);
        if (!wrong.empty()){
            return "With an older file: " + wrong;
        }
        const AutoStory::Place& emerald = program.place(Game::EMERALD);
        if ((Starter)emerald.STARTER != Starter::TORCHIC || !emerald.NEW_GAME ||
            at(Game::EMERALD, emerald.START_SEGMENT) != "C2_06_BRAWLY" || emerald.START_STEP != 5 ||
            at(Game::EMERALD, emerald.END_SEGMENT) != "C3_05_WATTSON" || emerald.STARTER_LEVEL != 23
        ){
            return std::string("The place in an older file is not Emerald's place.");
        }
        for (Game game : {Game::RUBY, Game::SAPPHIRE}){
            const AutoStory::Place& other = program.place(game);
            if ((Starter)other.STARTER != Starter::MUDKIP || other.NEW_GAME || other.START_SEGMENT.current_value() != 0 ||
                other.START_STEP != 1 || other.STARTER_LEVEL != 5 ||
                other.END_SEGMENT.current_value() + 1 != autostory_routes(game, Starter::MUDKIP).segment_count
            ){
                return std::string("An older file changed the place of another game.");
            }
        }

        //  Every option of the older file is written under the same name.
        JsonValue now = program.to_json();
        for (const auto& item : older.to_object_throw()){
            const JsonValue* value = now.to_object_throw().get_value(item.first);
            if (value == nullptr || value->dump() != item.second.dump()){
                return "The setting " + item.first + " of an older file is not written back.";
            }
        }

        //  Ruby's place, and then Emerald's again.
        JsonObject& settings = now.to_object_throw();
        settings["GAME"] = "ruby";
        settings["RUBY_STARTER"] = "treecko";
        settings["RUBY_START_SEGMENT"] = "c1_06_roxanne";
        settings["RUBY_START_STEP"] = 3;
        settings["RUBY_STARTER_LEVEL"] = 14;
        AutoStory again;
        again.load_json(now);
        wrong = shown(again, Game::RUBY);
        if (!wrong.empty()){
            return "With Ruby in the file: " + wrong;
        }
        const AutoStory::Place& ruby = again.place(Game::RUBY);
        if ((Starter)ruby.STARTER != Starter::TREECKO || at(Game::RUBY, ruby.START_SEGMENT) != "C1_06_ROXANNE" ||
            ruby.START_STEP != 3 || ruby.STARTER_LEVEL != 14
        ){
            return std::string("Ruby's place is not read.");
        }
        if (at(Game::EMERALD, again.place(Game::EMERALD).START_SEGMENT) != "C2_06_BRAWLY" ||
            again.place(Game::SAPPHIRE).START_SEGMENT.current_value() != 0
        ){
            return std::string("Ruby's place changed the one of another game.");
        }
        settings["GAME"] = "sapphire";
        again.load_json(now);
        wrong = shown(again, Game::SAPPHIRE);
        if (!wrong.empty()){
            return "With Sapphire chosen after Ruby: " + wrong;
        }
        again.restore_defaults();
        wrong = shown(again, Game::EMERALD);
        if (!wrong.empty()){
            return "With the defaults restored: " + wrong;
        }

        //  A story that got longer.
        const PokemonFRLG::StoryScript& script = autostory_routes(Game::EMERALD, Starter::MUDKIP);
        const size_t last = script.segment_count - 1;
        const std::string before = script.segments[last - 2].id;
        if (end_in_longer_story(script, last - 2, before) != last || end_in_longer_story(script, last - 3, before) != last - 3 ||
            end_in_longer_story(script, last - 2, script.segments[last].id) != last - 2 ||
            end_in_longer_story(script, last, before) != last
        ){
            return std::string("The end of a story that got longer.");
        }
        return true;
    }

private:
    static std::string at(AutoStory::Game game, const IntegerEnumDropdownOption& segment){
        return autostory_routes(game, AutoStory::Starter::TREECKO).segments[segment.current_value()].id;
    }
    //  What is wrong with the options on the page, "" if nothing is.
    static std::string shown(const AutoStory& program, AutoStory::Game chosen){
        using Game = AutoStory::Game;
        for (Game game : {Game::EMERALD, Game::RUBY, Game::SAPPHIRE}){
            const AutoStory::Place& place = program.place(game);
            const ConfigOptionState expected = game == chosen ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN;
            for (const ConfigOption* option : std::initializer_list<const ConfigOption*>{
                &place.STARTER, &place.NEW_GAME, &place.START_SEGMENT, &place.START_STEP, &place.END_SEGMENT, &place.STARTER_LEVEL
            }){
                if (option->visibility() != expected){
                    return game == chosen
                        ? "an option of the chosen game is hidden."
                        : "an option of a game that is not chosen is shown.";
                }
            }
            if (place.STORY_END.visibility() != ConfigOptionState::HIDDEN){
                return "the end of the story is shown.";
            }
        }
        return "";
    }
};


class Test_StoryBattleText : public UnitTest{
public:
    Test_StoryBattleText()
        : UnitTest("PokemonRSE::StoryBattleText - what the texts say")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using namespace StoryBattleText;
        struct Case{
            const char* text;
            Kind kind;
            Who who;
            const char* name;
            int number;
        };
        const std::vector<std::string> own{"MUDKIP", "MARSHTOMP", "SWAMPERT"};
        //  src/battle_message.c, src/party_menu.c, with the letters that a text
        //  recognition takes for others.
        const Case CASES[] = {
            {"wild zigzagoon appeared!", Kind::WILD_APPEARED, Who::FOE, "ZIGZAGOON", 0},
            {"wiid poochyena appeared !", Kind::WILD_APPEARED, Who::FOE, "POOCHYENA", 0},
            {"wild mudkip appeared!", Kind::WILD_APPEARED, Who::FOE, "MUDKIP", 0},
            {"lass tiana would like to battle!", Kind::TRAINER, Who::UNKNOWN, "", 0},
            {"lass tiana sent out shroomish!", Kind::SENT_OUT, Who::UNKNOWN, "SHROOMISH", 0},
            {"leader roxanne sent out n0sepass!", Kind::SENT_OUT, Who::UNKNOWN, "NOSEPASS", 0},
            {"go! mudkip!", Kind::OTHER, Who::UNKNOWN, "", 0},
            {"mudkip used mud-slap!", Kind::USED, Who::OWN, "MUD-SLAP", 0},
            {"foe geodude used tackle!", Kind::USED, Who::FOE, "TACKLE", 0},
            {"wild geodude used defense curl!", Kind::USED, Who::FOE, "DEFENSE CURL", 0},
            {"it doesn't affect foe geodude...", Kind::NO_EFFECT, Who::FOE, "", 0},
            {"it doesnt affect mudkip...", Kind::NO_EFFECT, Who::OWN, "", 0},
            {"but it had no effect!", Kind::FAILED, Who::UNKNOWN, "", 0},
            {"but it failed!", Kind::FAILED, Who::UNKNOWN, "", 0},
            {"there's no pp left for this move!", Kind::NO_PP, Who::UNKNOWN, "", 0},
            {"mudkip has no moves left!", Kind::NO_MOVES, Who::OWN, "", 0},
            {"mudkip's tackle is disabled!", Kind::REFUSED, Who::OWN, "", 0},
            {"mudkip can't use growl after the taunt!", Kind::REFUSED, Who::OWN, "", 0},
            {"mudkip can't use the same move in a row due to the torment!", Kind::REFUSED_ONCE, Who::OWN, "", 0},
            {"can't escape!", Kind::CANNOT_ESCAPE, Who::UNKNOWN, "", 0},
            {"wild trapinch prevents escape with arena trap!", Kind::TRAPPED, Who::FOE, "", 0},
            {"mudkip can't escape!", Kind::TRAPPED, Who::OWN, "", 0},
            {"prof. birch: don't leave me like this!", Kind::TRAPPED, Who::UNKNOWN, "", 0},
            {"prof. birch: d-don't leave me here like this!", Kind::TRAPPED, Who::UNKNOWN, "", 0},
            {"prof. birch: d-dont leave me here iike thls!", Kind::TRAPPED, Who::UNKNOWN, "", 0},
            {"no! there's no running from a trainer battle!", Kind::TRAINER_NO_RUN, Who::UNKNOWN, "", 0},
            {"got away safely!", Kind::ESCAPED, Who::UNKNOWN, "", 0},
            {"wild abra fled!", Kind::ESCAPED, Who::FOE, "", 0},
            {"foe mightyena identified mudkip!", Kind::OTHER, Who::FOE, "", 0},
            {"mudkip identified foe zigzagoon!", Kind::OTHER, Who::OWN, "", 0},
            {"foe shroomish fainted!", Kind::FAINTED, Who::FOE, "", 0},
            {"wild shroomish fainted!", Kind::FAINTED, Who::FOE, "", 0},
            {"mudk1p fainted!", Kind::FAINTED, Who::OWN, "", 0},
            {"brendan is out of usable pokemon!", Kind::OUT_OF_POKEMON, Who::UNKNOWN, "", 0},
            {"brendan whited out!", Kind::OUT_OF_POKEMON, Who::UNKNOWN, "", 0},
            {"mudkip grew to lv. 12!", Kind::LEVEL_UP, Who::OWN, "", 12},
            {"mudkip grew to lv. 9!", Kind::LEVEL_UP, Who::OWN, "", 9},
            {"mudkip grew to lv. 1o!", Kind::LEVEL_UP, Who::OWN, "", 10},
            {"mudkip grew to lv. 181", Kind::LEVEL_UP, Who::OWN, "", 18},
            {"mudkip is trying to learn mud shot.", Kind::OFFERED, Who::OWN, "MUD SHOT", 0},
            {"mudkip wants to learn the move rock smash.", Kind::OFFERED, Who::OWN, "ROCK SMASH", 0},
            {"but, mudkip can't learn more than four moves.", Kind::OTHER, Who::UNKNOWN, "", 0},
            {"however, mudkip already knows four moves.", Kind::OTHER, Who::UNKNOWN, "", 0},
            {"delete a move to make room for mud sh0t?", Kind::DELETE_QUESTION, Who::UNKNOWN, "MUD SHOT", 0},
            {
                "should a move be deleted and replaced with rock smash?", Kind::DELETE_QUESTION, Who::UNKNOWN,
                "ROCK SMASH", 0
            },
            {"stop learning foresight?", Kind::STOP_QUESTION, Who::UNKNOWN, "", 0},
            {"stop trying to teach torment?", Kind::STOP_QUESTION, Who::UNKNOWN, "", 0},
            {"which move should be forgotten?", Kind::WHICH_MOVE, Who::UNKNOWN, "", 0},
            {"mudkip learned mud shot!", Kind::LEARNED, Who::OWN, "MUD SHOT", 0},
            {"mudkip did not learn foresight.", Kind::NOT_LEARNED, Who::OWN, "", 0},
            {"mudkip did not learn the move torment.", Kind::NOT_LEARNED, Who::OWN, "", 0},
            {"mudkip already knows tackle.", Kind::NOT_POSSIBLE, Who::OWN, "", 0},
            {"mudkip and fly are not compatible.", Kind::NOT_POSSIBLE, Who::OWN, "", 0},
            {"hm moves can't be forgotten now.", Kind::HM_KEPT, Who::UNKNOWN, "", 0},
            {"what? mudkip is evolving!", Kind::EVOLVING, Who::UNKNOWN, "", 0},
            {"congratulations! your mudkip evolved into marshtomp!", Kind::EVOLVED, Who::UNKNOWN, "MARSHTOMP", 0},
            {"will brendan change pokemon?", Kind::CHANGE_QUESTION, Who::UNKNOWN, "", 0},
            {"player defeated lass tiana!", Kind::TRAINER_BEATEN, Who::UNKNOWN, "", 0},
            {"brendan got $160 for winning!", Kind::TRAINER_BEATEN, Who::UNKNOWN, "", 0},
            {"mudkip became confused!", Kind::OTHER, Who::OWN, "", 0},
            {"mudkip gained 52 exp. points!", Kind::OTHER, Who::OWN, "", 0},
            {"it's super effective!", Kind::OTHER, Who::UNKNOWN, "", 0},
            {"foe shroomish's attack missed!", Kind::MISSED, Who::FOE, "", 0},
            {"mudkip's attack missed!", Kind::MISSED, Who::OWN, "", 0},
            {"foe shroomish avoided the attack!", Kind::MISSED, Who::FOE, "", 0},
            {"foe shroomish protected itself!", Kind::MISSED, Who::FOE, "", 0},
            {"foe baltoy makes ground moves miss with levitate!", Kind::NO_EFFECT, Who::FOE, "", 0},
            {"mudkip is fast asleep.", Kind::HELD_BACK, Who::OWN, "", 0},
            {"mudkip is paralyzed! it can't move!", Kind::HELD_BACK, Who::OWN, "", 0},
            {"mudkip is immobilized by love!", Kind::HELD_BACK, Who::OWN, "", 0},
            {"foe shroomish flinched!", Kind::HELD_BACK, Who::FOE, "", 0},
            {"mudkip grew to lv.", Kind::LEVEL_UP, Who::OWN, "", 0},
            {"", Kind::OTHER, Who::UNKNOWN, "", 0},
        };
        for (const Case& item : CASES){
            const Message seen = understand(item.text, own);
            if (seen.kind != item.kind || seen.who != item.who || seen.name != item.name || seen.number != item.number){
                return std::string("\"") + item.text + "\" was understood as " + std::to_string((int)seen.kind) + ", who " +
                    std::to_string((int)seen.who) + ", \"" + seen.name + "\", " + std::to_string(seen.number) + ".";
            }
        }

        //  Every name of the game is itself, also in lower case, and the longer
        //  ones with a letter wrong.
        auto wrong = [](const std::string& name){
            std::string ret;
            for (char c : name){
                ret += (char)std::tolower((unsigned char)c);
            }
            ret[ret.size() / 2] = 'x';
            return ret;
        };
        for (const Dex::MoveInfo& move : Dex::moves()){
            const std::string name = move.name;
            if (closest_move(name) != name || (name.size() >= 8 && closest_move(wrong(name)) != name)){
                return "The move " + name + " is not found by its name: " + closest_move(name) + ", " + closest_move(wrong(name)) + ".";
            }
        }
        for (const Dex::SpeciesInfo& species : Dex::species()){
            const std::string name = species.name;
            if (name.find("NIDORAN") != std::string::npos){
                continue;       //  Two of them, with a sign that is not read.
            }
            if (closest_species(name) != name || (name.size() >= 8 && closest_species(wrong(name)) != name)){
                return "The species " + name + " is not found by its name: " + closest_species(name) + ".";
            }
        }
        for (const char* text : {"", "-", "xx", "what will mudkip do?"}){
            if (!closest_move(text).empty() || !closest_species(text).empty()){
                return std::string("\"") + text + "\" was taken for a name.";
            }
        }
        //  As read from the drawn health box, by both text recognitions.
        static const std::pair<const char*, const char*> STARTERS[] = {
            {"torchic", "TORCHIC"}, {"treeckd", "TREECKO"}, {"grouvle", "GROVYLE"}, {"=sceftile", "SCEPTILE"},
            {"cohbusken", "COMBUSKEN"}, {"elaziken", "BLAZIKEN"}, {"hudeif", "MUDKIP"}, {"audkip", "MUDKIP"},
            {"harshtohp", "MARSHTOMP"}, {"shanpert", "SWAMPERT"},
            {"", ""}, {"poochyena", ""}, {"zigzagoon", ""}, {"brendan", ""}, {"graveler", ""}, {"muddy", ""},
        };
        for (const auto& item : STARTERS){
            if (sure_starter(item.first) != item.second){
                return std::string("\"") + item.first + "\" was taken for the starter \"" + sure_starter(item.first) + "\".";
            }
        }
        for (const Dex::SpeciesInfo& species : Dex::species()){
            const std::string name = sure_starter(species.name);
            if (!name.empty() && name != species.name){
                return std::string("The species ") + species.name + " was taken for the starter " + name + ".";
            }
        }
        if (closest_move("sorrtch", {"SCRATCH"}) != "SCRATCH"){
            return std::string("The likely moves are not tried.");
        }
        for (int level = 1; level <= 100; level++){
            if (read_level("lv" + std::to_string(level)) != level || read_level("Lv " + std::to_string(level)) != level){
                return "Level " + std::to_string(level) + " was not read.";
            }
        }
        if (read_level("lvl5") != 15 || read_level("lv l2") != 12 || read_level("?") != 0){
            return std::string("A level with letters for digits was not read.");
        }
        return true;
    }
};


}


void add_tests_auto_story_battle(UnitTestDatabase& database){
    database.add<Test_StoryBattleScreens>();
    database.add<Test_StoryBattleBars>();
    database.add<Test_StoryBattleRuby>();
    database.add<Test_StoryRubyMenus>();
    database.add<Test_StoryOptionMenu>();
    database.add<Test_StorySegments>();
    database.add<Test_StorySettings>();
    database.add<Test_StoryBattleText>();
}


}
}
}
