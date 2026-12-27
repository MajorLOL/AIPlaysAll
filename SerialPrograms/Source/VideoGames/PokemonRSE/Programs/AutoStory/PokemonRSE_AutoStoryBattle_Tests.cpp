/*  Pokemon RSE Autostory Battles Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cctype>
#include <cmath>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDex.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_AutoStoryBattle.h"
#include "PokemonRSE_AutoStoryBattle_Tests.h"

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
    //  A window of tiles with the frame of the option FRAME TYPE 1.
    void window(size_t x0, size_t y0, size_t x1, size_t y1){
        rect(x0 * 8, y0 * 8, (x1 - x0 + 1) * 8, (y1 - y0 + 1) * 8, combine_rgb(41, 49, 49));
        rect(x0 * 8 + 2, y0 * 8 + 2, (x1 - x0 + 1) * 8 - 4, (y1 - y0 + 1) * 8 - 4, WINDOW_FRAME);
        rect(x0 * 8 + 6, y0 * 8 + 6, (x1 - x0 + 1) * 8 - 12, (y1 - y0 + 1) * 8 - 12, WHITE);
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


class Test_StoryBattleScreens : public UnitTest{
public:
    Test_StoryBattleScreens()
        : UnitTest("PokemonRSE::StoryBattleScreen - drawn screens")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string error;
        auto check = [&](const std::string& what, const BattleScreen& game, Screen expected, int cursor, bool arrow){
            for (size_t height : {480u, 720u, 1080u}){
                const Picture seen = read_picture(game.screen(height));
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
            const std::vector<uint8_t> look = letters_look(text.screen(height), Letters::BATTLE_TEXT);
            for (size_t bob = 0; bob <= 2; bob++){
                text.text_box("Wild FOE", "appeared", true, bob);
                if (error.empty() && letters_look(text.screen(height), Letters::BATTLE_TEXT) != look){
                    error = "The arrow counts as a letter at " + std::to_string(height) + "p.";
                }
            }
        }
        text.text_box("OWN used", "TACKLE", false);
        check("a text that goes on by itself", text, Screen::TEXT, -1, false);
        text.text_box("", "", false);
        check("an empty text box", text, Screen::TEXT, -1, false);
        for (int c = 0; c < 4; c++){
            check("the menu on " + std::to_string(c), action_menu(c), Screen::ACTION_MENU, c, false);
            check("the FIGHT menu on " + std::to_string(c), fight_menu(c, LETTER), Screen::FIGHT_MENU, c, false);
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
                if (error.empty() && (read_own_hp(screen) >= 0 || read_foe_hp(screen) >= 0 || read_own_level(screen) != 0)){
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
        if (error.empty() && read_picture(white.screen(1080)).screen == Screen::FIGHT_MENU){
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
                if (read_foe_level(screen) != level || read_own_level(screen) != 101 - level){
                    return "The levels " + std::to_string(level) + " and " + std::to_string(101 - level) + " were read as " +
                        std::to_string(read_foe_level(screen)) + " and " + std::to_string(read_own_level(screen)) + ".";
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
    database.add<Test_StoryBattleText>();
}


}
}
}
