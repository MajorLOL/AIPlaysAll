/*  Pokemon FRLG Direct Corner Reader
 *
 *  AIPlaysAll's own.
 *
 */

#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_TradeScreenReader.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_SelectionArrowDetector.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "PokemonFRLG_DirectCornerReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using TradePlan::CornerLook;


namespace{

//  A box in game pixels (240 x 160).
ImageFloatBox pixels(double x, double y, double w, double h){
    return ImageFloatBox(x / 240, y / 160, w / 240, h / 160);
}

//  A menu's arrow is written at the left edge of its window, 2 pixels under
//  the top, one line of 14 pixels for each entry. (x, y): the window.
bool arrow_in_window(const ImageViewRGB32& screen, int x, int y, int row){
    return SelectionArrowDetector(COLOR_RED, nullptr, pixels(x - 0.7, y + 2 + 14 * row, 8.9, 12.5)).detect(screen);
}
//  The top edge of that window over the arrow, where there is never text.
bool window_at(const ImageViewRGB32& game, int x, int y){
    return is_white(extract_box_reference(game, pixels(x + 0.5, y + 0.3, 30, 1.2)), 500, 40);
}

//  The menu JOIN GROUP / BECOME LEADER / EXIT is asked for at tile 13, and
//  moves left when its words do not fit there (script_menu.c): its window
//  starts one tile further.
const int ROLE_WINDOW_Y = 56;
const int ROLE_WINDOW_FIRST_X = 56;
const int ROLE_WINDOW_LAST_X = 112;
const int ROLE_ROWS = 3;

}


int read_corner_role_row(const ImageViewRGB32& screen){
    ImageViewRGB32 game = extract_box_reference(screen, GameSettings::instance().GAME_BOX);
    if (game.width() < 240 || game.height() < 160){
        return -1;
    }
    for (int x = ROLE_WINDOW_FIRST_X; x <= ROLE_WINDOW_LAST_X; x += 8){
        if (!window_at(game, x, ROLE_WINDOW_Y)){
            continue;
        }
        for (int row = 0; row < ROLE_ROWS; row++){
            if (arrow_in_window(screen, x, ROLE_WINDOW_Y, row)){
                return row;
            }
        }
    }
    return -1;
}

CornerLook read_corner_look(const ImageViewRGB32& screen){
    ImageViewRGB32 game = extract_box_reference(screen, GameSettings::instance().GAME_BOX);
    if (game.width() < 240 || game.height() < 160){
        return CornerLook::NOTHING;
    }
    if (read_trade_screen(screen)){
        return CornerLook::TRADE_SCREEN;
    }
    if (read_corner_role_row(screen) >= 0){
        return CornerLook::ROLE_MENU;
    }
    //  The rooms: a window in the top left corner.
    if (window_at(game, 8, 8) && arrow_in_window(screen, 8, 8, 0)){
        return CornerLook::ROOM_MENU;
    }
    //  YES / NO: the same place for each question outside the trade screen,
    //  also for a move to learn after an evolution.
    if (window_at(game, 168, 72)){
        if (arrow_in_window(screen, 168, 72, 0)){
            return CornerLook::YES;
        }
        if (arrow_in_window(screen, 168, 72, 1)){
            return CornerLook::NO;
        }
    }
    if (AdvanceWhiteDialogDetector(COLOR_RED).detect(screen)){
        return CornerLook::TEXT_ARROW;
    }
    if (WhiteDialogDetector(COLOR_RED).detect(screen)){
        return CornerLook::TEXT;
    }
    return CornerLook::NOTHING;
}

bool read_corner_fade(const ImageViewRGB32& screen){
    ImageViewRGB32 game = extract_box_reference(screen, GameSettings::instance().GAME_BOX);
    const ImageStats stats = image_stats(extract_box_reference(game, pixels(4, 4, 232, 152)));
    return is_black(stats, 100, 15) || is_white(stats, 600, 15);
}



//  ---------------------------------------------------------------------
//  Tests, on screens drawn here: the game's places of the windows, with a
//  text of our own.
//  ---------------------------------------------------------------------

namespace{

struct Drawing{
    std::vector<uint32_t> dots = std::vector<uint32_t>(240 * 160, 0xff70a878);

    void fill(int x, int y, int w, int h, uint32_t color){
        for (int r = y; r < y + h; r++){
            for (int c = x; c < x + w; c++){
                if (r >= 0 && c >= 0 && r < 160 && c < 240){
                    dots[(size_t)(r * 240 + c)] = 0xff000000 | color;
                }
            }
        }
    }
    void window(int x, int y, int w, int h){
        fill(x - 6, y - 6, w + 12, h + 12, 0x7088a8);
        fill(x - 4, y - 4, w + 8, h + 8, 0xffffff);
    }
    //  Lines that look like words: strokes with gaps, no arrow among them.
    void words(int x, int y, int letters){
        for (int c = 0; c < letters; c++){
            fill(x + c * 6, y + 2, 1, 9, 0x606060);
            fill(x + c * 6 + 1, y + 6, 3, 1, 0x606060);
        }
    }
    //  The arrow of the menus: a triangle that points to the right.
    void arrow(int x, int y){
        for (int r = 0; r < 9; r++){
            const int width = r < 5 ? r + 1 : 9 - r;
            fill(x + 1, y + 2 + r, width, 1, 0x606060);
        }
    }
    void text_box(){
        fill(4, 114, 232, 44, 0x7088a8);
        fill(10, 116, 220, 40, 0xffffff);
        words(16, 122, 30);
    }
    ImageRGB32 picture(size_t height) const{
        const size_t width = height * 16 / 9;
        const ImageFloatBox box = GameSettings::instance().GAME_BOX;
        ImageRGB32 image(width, height);
        for (size_t y = 0; y < height; y++){
            for (size_t x = 0; x < width; x++){
                const double gx = (((double)x + 0.5) / (double)width - box.x) / box.width * 240;
                const double gy = (((double)y + 0.5) / (double)height - box.y) / box.height * 160;
                image.pixel(x, y) = gx >= 0 && gy >= 0 && gx < 240 && gy < 160
                    ? dots[(size_t)gy * 240 + (size_t)gx]
                    : 0xff000000;
            }
        }
        return image;
    }
};

class Test_DirectCornerReader : public UnitTest{
public:
    Test_DirectCornerReader()
        : UnitTest("PokemonFRLG::DirectCornerReader")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        for (size_t height : {(size_t)1080, (size_t)720}){
            const std::string where = " (" + std::to_string(height) + "p)";

            Drawing screen;
            if (read_corner_look(screen.picture(height)) != CornerLook::NOTHING){
                return "The Pokemon Center was read as a talk" + where;
            }
            screen.text_box();
            if (read_corner_look(screen.picture(height)) != CornerLook::TEXT){
                return "Her text box was not seen" + where;
            }

            Drawing rooms = screen;
            rooms.window(8, 8, 96, 56);
            for (int row = 0; row < 4; row++){
                rooms.words(16, 10 + 14 * row, 10);
            }
            rooms.arrow(8, 10);
            if (read_corner_look(rooms.picture(height)) != CornerLook::ROOM_MENU){
                return "The menu of the rooms was not seen" + where;
            }

            for (int row : {0, 1}){
                Drawing question = screen;
                question.window(168, 72, 48, 32);
                question.words(176, 74, 3);
                question.words(176, 88, 2);
                question.arrow(168, 74 + 14 * row);
                if (read_corner_look(question.picture(height)) != (row == 0 ? CornerLook::YES : CornerLook::NO)){
                    return "YES / NO was read wrong, on row " + std::to_string(row) + where;
                }
            }

            //  Every place the menu can have, and every row.
            for (int x = ROLE_WINDOW_FIRST_X; x <= ROLE_WINDOW_LAST_X; x += 8){
                for (int row = 0; row < ROLE_ROWS; row++){
                    Drawing roles = screen;
                    roles.window(x, ROLE_WINDOW_Y, 224 - x, 48);
                    for (int c = 0; c < ROLE_ROWS; c++){
                        roles.words(x + 8, ROLE_WINDOW_Y + 2 + 14 * c, (216 - x) / 6);
                    }
                    roles.arrow(x, ROLE_WINDOW_Y + 2 + 14 * row);
                    const ImageRGB32 image = roles.picture(height);
                    if (read_corner_look(image) != CornerLook::ROLE_MENU || read_corner_role_row(image) != row){
                        return "JOIN GROUP / BECOME LEADER at " + std::to_string(x) + " was read wrong, on row " +
                            std::to_string(row) + where;
                    }
                }
            }

            Drawing fade;
            if (read_corner_fade(fade.picture(height))){
                return "The Pokemon Center was read as a fade" + where;
            }
            fade.fill(0, 0, 240, 160, 0);
            if (!read_corner_fade(fade.picture(height))){
                return "A black screen was not seen as a fade" + where;
            }
        }
        return true;
    }
};

}

void add_tests_DirectCornerReader(UnitTestDatabase& database){
    database.add<Test_DirectCornerReader>();
}


}
}
}
