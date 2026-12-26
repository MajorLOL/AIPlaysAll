/*  Pokemon FRLG Trade Screen Reader
 *
 *  AIPlaysAll's own reader.
 *
 */

#include <algorithm>
#include <array>
#include <set>
#include <string>
#include <vector>
#include <opencv2/imgproc.hpp>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_OpenCV.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "Pokemon/Resources/Pokemon_PokemonSlugs.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_OcrPreprocessing.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_SelectionArrowDetector.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "PokemonFRLG_TradeScreenReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


namespace{

//  A box in game pixels.
ImageFloatBox pixels(double x, double y, double w, double h){
    return ImageFloatBox(x / 240, y / 160, w / 240, h / 160);
}

//  The game's colors on this screen (graphics/trade/menu.pal).
const FloatPixel PLATE_ORANGE(0.624, 0.376, 0.000);     //  246, 148,   0
const FloatPixel PANEL_BLUE(0.199, 0.199, 0.602);       //   57,  57, 172
const FloatPixel MOVES_GREY(0.300, 0.316, 0.384);       //  148, 156, 189

//  The left edge and the row (in tiles of 8 pixels) of each slot's box; its
//  purple bar is in this row, and the nickname starts 4 pixels lower.
const int SLOT_COLUMN[4] = {1, 8, 16, 23};
const int SLOT_ROW[3] = {5, 10, 15};
//  The left edge of the 64 pixels its nickname is centered in.
const int NAME_COLUMN[4] = {0, 7, 15, 22};

int column_of(int slot){
    return slot % 2 + (slot >= TRADE_PARTY_SIZE ? 2 : 0);
}
int row_of(int slot){
    return slot % TRADE_PARTY_SIZE / 2;
}
void check_slot(int slot){
    if (slot < 0 || slot >= TRADE_SLOTS){
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Invalid trade slot: " + std::to_string(slot));
    }
}


//  The names are white on blue, or on the cursor's orange: of the three
//  colors, the darkest one is high in white only.
using NameLevels = std::array<std::array<int, TradeNameLook::WIDTH>, TradeNameLook::HEIGHT>;

//  How white each dot is, looked at in its middle. "(shift_x, shift_y)": in
//  pixels of the picture.
NameLevels name_levels(const ImageViewRGB32& game, double left, double top, int shift_x, int shift_y){
    const double sx = (double)game.width() / 240;
    const double sy = (double)game.height() / 160;
    //  Three pixels wide where a dot is that large (4.3 at 720p, 6.5 at
    //  1080p): next to its middle that is a mix with the dot beside it.
    const int reach = sx >= 4 ? 1 : 0;

    NameLevels levels;
    for (int y = 0; y < TradeNameLook::HEIGHT; y++){
        for (int x = 0; x < TradeNameLook::WIDTH; x++){
            const int cx = (int)((left + x + 0.5) * sx) + shift_x;
            const int cy = (int)((top + y + 0.5) * sy) + shift_y;
            int r = 0, g = 0, b = 0, count = 0;
            for (int dy = -reach; dy <= reach; dy++){
                for (int dx = -reach; dx <= reach; dx++){
                    const int px = cx + dx;
                    const int py = cy + dy;
                    if (px < 0 || py < 0 || px >= (int)game.width() || py >= (int)game.height()){
                        continue;
                    }
                    const uint32_t p = game.pixel((size_t)px, (size_t)py);
                    r += (int)((p >> 16) & 0xff);
                    g += (int)((p >> 8) & 0xff);
                    b += (int)(p & 0xff);
                    count++;
                }
            }
            levels[(size_t)y][(size_t)x] = count == 0 ? 0 : std::min({r, g, b}) / count;
        }
    }
    return levels;
}

TradeNameLook name_look(const ImageViewRGB32& game, double left, double top){
    //  The game's box can be off by a few pixels, half a dot at most: more is
    //  a dot further. Between two dots everything is a mix of both: the
    //  dots are where the differences are the largest.
    const int range = (int)(game.width() / 240 / 2);
    NameLevels levels{};
    double most = -1;
    for (int shift_y = -range; shift_y <= range; shift_y++){
        for (int shift_x = -range; shift_x <= range; shift_x++){
            const NameLevels at = name_levels(game, left, top, shift_x, shift_y);
            double sum = 0;
            double squares = 0;
            for (const auto& row : at){
                for (int level : row){
                    sum += level;
                    squares += (double)level * level;
                }
            }
            const double spread = squares - sum * sum / (TradeNameLook::WIDTH * TradeNameLook::HEIGHT);
            if (spread > most){
                most = spread;
                levels = at;
            }
        }
    }

    //  The panel's white edge is in the first or the last of the 64 pixels:
    //  2 and 3, or 60 and 61. The widest names lose a dot or two there, on
    //  every screen the same ones.
    const int FIRST = 5;
    const int LAST = TradeNameLook::WIDTH - 1 - FIRST;
    int brightest = 0;
    for (const auto& row : levels){
        for (int x = FIRST; x <= LAST; x++){
            brightest = std::max(brightest, row[(size_t)x]);
        }
    }
    TradeNameLook look;
    //  No white at all: nothing is written there (the text's shadow is 98).
    if (brightest < 130){
        return look;
    }
    const int threshold = brightest * 2 / 3;
    for (int y = 0; y < TradeNameLook::HEIGHT; y++){
        for (int x = FIRST; x <= LAST; x++){
            if (levels[(size_t)y][(size_t)x] >= threshold){
                look.set(x, y);
            }
        }
    }
    return look;
}

int arrow_at(const ImageViewRGB32& screen, double x, double y, double line){
    for (int entry = 0; entry < 2; entry++){
        SelectionArrowDetector arrow(COLOR_RED, nullptr, pixels(x - 0.7, y + entry * line, 8.9, 12.5));
        if (arrow.detect(screen)){
            return entry;
        }
    }
    return -1;
}

}



bool TradeNameLook::dot(int x, int y) const{
    if (x < 0 || y < 0 || x >= WIDTH || y >= HEIGHT){
        return false;
    }
    return m_dots.test((size_t)(y * WIDTH + x));
}
double TradeNameLook::difference(const TradeNameLook& other) const{
    if (empty() && other.empty()){
        return 0;
    }
    double best = 1;
    for (int dy = -1; dy <= 1; dy++){
        for (int dx = -1; dx <= 1; dx++){
            size_t either = 0;
            size_t one = 0;
            for (int y = -1; y <= HEIGHT; y++){
                for (int x = -1; x <= WIDTH; x++){
                    const bool a = dot(x, y);
                    const bool b = other.dot(x + dx, y + dy);
                    either += a || b;
                    one += a != b;
                }
            }
            if (either != 0){
                best = std::min(best, (double)one / (double)either);
            }
        }
    }
    return best;
}
bool TradeNameLook::same_as(const TradeNameLook& other) const{
    //  The looks of a name on two capture cards hardly differ by a dot. The
    //  names that look the most like each other are NIDORINA and NIDORINO
    //  (0.05), and of two that evolve into each other MACHOKE and MACHAMP
    //  (0.18).
    return difference(other) < 0.04;
}


std::string TradeScreen::to_str() const{
    std::string str = parties ? "the parties" : confirm ? "the two chosen ones" : "not the trade screen";
    if (action_menu){
        str += ", SUMMARY / TRADE";
    }
    if (yes_no){
        str += ", YES / NO";
    }
    if (message){
        str += ", a message";
    }
    return str;
}

TradeScreen read_trade_screen(const ImageViewRGB32& screen){
    TradeScreen ret;
    ImageViewRGB32 game = extract_box_reference(screen, GameSettings::instance().GAME_BOX);
    if (game.width() < 240 || game.height() < 160){
        return ret;
    }

    auto solid = [&](double x, double y, double w, double h, const FloatPixel& color, double distance){
        return is_solid(extract_box_reference(game, pixels(x, y, w, h)), color, distance, 40);
    };
    auto white = [&](double x, double y, double w, double h){
        return is_white(extract_box_reference(game, pixels(x, y, w, h)), 500, 40);
    };

    //  The two plates, left and right of the trainers' names.
    for (double x : {28.8, 89.2, 148.8, 209.2}){
        if (!solid(x, 5.5, 1.8, 9, PLATE_ORANGE, 0.18)){
            return ret;
        }
    }

    //  Between the two columns of a panel nothing is drawn, until each
    //  shows the chosen Pokemon alone in its middle. Not where the nicknames
    //  are: a long one reaches into it.
    ret.parties =
        solid(59, 20, 2, 22, PANEL_BLUE, 0.12) &&
        solid(59, 100, 2, 22, PANEL_BLUE, 0.12) &&
        solid(179, 20, 2, 22, PANEL_BLUE, 0.12);
    //  The boxes with the moves, below the place of a message.
    ret.confirm = !ret.parties &&
        solid(17.5, 98, 5, 24, MOVES_GREY, 0.08) &&
        solid(137.5, 98, 5, 24, MOVES_GREY, 0.08);
    if (!ret){
        return ret;
    }

    //  The windows, at places where they have no text.
    ret.message = white(34, 56.3, 172, 1.2) && white(34, 86.5, 172, 1.2);
    ret.action_menu = white(225, 122, 5, 27) && white(138, 150.3, 90, 1.2);
    ret.yes_no = !ret.action_menu && white(210, 106, 5, 28) && white(170, 104.3, 44, 1.2);
    return ret;
}


std::array<bool, TRADE_SLOTS> read_trade_slots(const ImageViewRGB32& screen){
    std::array<bool, TRADE_SLOTS> ret{};
    ImageViewRGB32 game = extract_box_reference(screen, GameSettings::instance().GAME_BOX);
    for (int slot = 0; slot < TRADE_SLOTS; slot++){
        //  The right half of the purple bar (131, 115, 230): the icon can
        //  stand on its left half. An empty slot has the panel's blue
        //  (57, 57, 172) there, which is much darker in red and green.
        const FloatPixel color = image_average(extract_box_reference(game, pixels(
            SLOT_COLUMN[column_of(slot)] * 8 + 31, SLOT_ROW[row_of(slot)] * 8 + 1, 14, 5
        )));
        const FloatPixel panel = image_average(extract_box_reference(game, pixels(
            slot < TRADE_PARTY_SIZE ? 59 : 179, 20, 2, 22
        )));
        ret[(size_t)slot] = color.r + color.g > (panel.r + panel.g) * 1.5 + 10;
    }
    return ret;
}


int read_trade_cursor(const ImageViewRGB32& screen){
    ImageViewRGB32 game = extract_box_reference(screen, GameSettings::instance().GAME_BOX);
    int found = TRADE_CANCEL;
    for (int slot = 0; slot < TRADE_SLOTS; slot++){
        //  White letters and their grey shadow have as much red as blue:
        //  what is left is the ground, blue or the cursor's orange.
        const FloatPixel color = image_average(extract_box_reference(game, pixels(
            SLOT_COLUMN[column_of(slot)] * 8 + 2, SLOT_ROW[row_of(slot)] * 8 + 9, 44, 6
        )));
        if (color.r - color.b < 20){
            continue;
        }
        if (found != TRADE_CANCEL){
            return -1;
        }
        found = slot;
    }
    return found;
}


TradeNameLook read_trade_name_look(const ImageViewRGB32& screen, int slot){
    check_slot(slot);
    ImageViewRGB32 game = extract_box_reference(screen, GameSettings::instance().GAME_BOX);
    return name_look(game, NAME_COLUMN[column_of(slot)] * 8, SLOT_ROW[row_of(slot)] * 8 + 4);
}
TradeNameLook read_trade_confirm_look(const ImageViewRGB32& screen, int side){
    //  Centered in 80 pixels from 16 (136): the same as in 64 from 24.
    ImageViewRGB32 game = extract_box_reference(screen, GameSettings::instance().GAME_BOX);
    return name_look(game, side == 0 ? 24 : 144, SLOT_ROW[0] * 8 + 4);
}


namespace{

//  The species that these games have.
const Pokemon::PokemonNameReader& species_reader(){
    static const Pokemon::PokemonNameReader reader([]{
        const size_t LAST_SPECIES = 386;
        const std::vector<std::string>& slugs = Pokemon::NATIONAL_DEX_SLUGS();
        return std::set<std::string>(slugs.begin(), slugs.begin() + std::min(LAST_SPECIES, slugs.size()));
    }());
    return reader;
}

//  The name for the text reader: its dots in black on white, without the
//  ground, the shadow, and what the capture card made of them.
ImageRGB32 name_picture(const TradeNameLook& look){
    const int DOT = 6;
    const int MARGIN = 3;
    int left = TradeNameLook::WIDTH;
    int right = -1;
    int top = TradeNameLook::HEIGHT;
    int bottom = -1;
    for (int y = 0; y < TradeNameLook::HEIGHT; y++){
        for (int x = 0; x < TradeNameLook::WIDTH; x++){
            if (look.dot(x, y)){
                left = std::min(left, x);
                right = std::max(right, x);
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            }
        }
    }
    if (right < 0){
        return ImageRGB32();
    }
    ImageRGB32 image(
        (size_t)((right - left + 1 + 2 * MARGIN) * DOT),
        (size_t)((bottom - top + 1 + 2 * MARGIN) * DOT)
    );
    for (size_t y = 0; y < image.height(); y++){
        for (size_t x = 0; x < image.width(); x++){
            const bool dot = look.dot(left - MARGIN + (int)x / DOT, top - MARGIN + (int)y / DOT);
            image.pixel(x, y) = dot ? 0xff000000 : 0xffffffff;
        }
    }
    //  Smoothed: the letters of this font have gaps between their dots. Of
    //  the ways that were tried, this one read the most of the 386 names.
    cv::Mat mat = to_OpenCV_ref(image);
    for (int pass = 0; pass < 2; pass++){
        cv::GaussianBlur(mat, mat, cv::Size(7, 7), 1.5);
    }
    return image;
}

}


std::string read_trade_species(
    Logger& logger, Language language,
    const ImageViewRGB32& screen, int slot
){
    const TradeNameLook look = read_trade_name_look(screen, slot);
    if (look.empty()){
        return "";
    }
    OCR::StringMatchResult result = species_reader().read_substring(
        logger, language, name_picture(look), DARK_TEXT_FILTERS()
    );
    return result.results.empty() ? "" : result.results.begin()->second.token;
}


int read_trade_action_arrow(const ImageViewRGB32& screen){
    return arrow_at(screen, 136, 120, 16);
}
int read_trade_yes_no_arrow(const ImageViewRGB32& screen){
    return arrow_at(screen, 168, 106, 14);
}



//  ---------------------------------------------------------------------
//  Tests, on screens drawn here: the places and the colors of the game's
//  trade screen, with letters of our own.
//  ---------------------------------------------------------------------

namespace{

struct Drawing{
    //  240 x 160 game pixels.
    std::vector<uint32_t> dots = std::vector<uint32_t>(240 * 160, 0xff0062ac);

    void fill(int x, int y, int w, int h, uint32_t color){
        for (int r = std::max(y, 0); r < std::min(y + h, 160); r++){
            for (int c = std::max(x, 0); c < std::min(x + w, 240); c++){
                dots[(size_t)(r * 240 + c)] = 0xff000000 | color;
            }
        }
    }
    //  Letters of 5 x 9 dots made from the letter's number, with a grey
    //  shadow, centered in "width" pixels: the way the game writes names.
    void name(int left, int top, int width, const std::string& text){
        int x = left + (width - (int)text.size() * 6) / 2;
        for (char ch : text){
            uint32_t bits = (uint32_t)(unsigned char)ch * 2654435761u;
            for (int r = 0; r < 9; r++){
                for (int c = 0; c < 4; c++){
                    bits = bits * 1103515245u + 12345u;
                    if ((bits >> 16) % 5 < 3){
                        fill(x + c + 1, top + r + 3, 1, 1, 0x626262);
                        fill(x + c, top + r + 2, 1, 1, 0xffffff);
                    }
                }
            }
            x += 6;
        }
    }
    void window(int x, int y, int w, int h){
        fill(x - 8, y - 8, w + 16, h + 16, 0x626262);
        fill(x - 6, y - 6, w + 12, h + 12, 0xffffff);
    }

    //  The picture of a capture card: the game's box of the settings, or
    //  one that is a little off, darker and with noise.
    ImageRGB32 picture(size_t height, double shift, double light, int noise) const{
        const size_t width = height * 16 / 9;
        const ImageFloatBox box = GameSettings::instance().GAME_BOX;
        ImageRGB32 image(width, height);
        uint32_t random = 1;
        for (size_t y = 0; y < height; y++){
            for (size_t x = 0; x < width; x++){
                const double gx = (((double)x + 0.5) / (double)width - box.x) / box.width * 240 + shift;
                const double gy = (((double)y + 0.5) / (double)height - box.y) / box.height * 160 + shift;
                uint32_t color = 0xff000000;
                if (gx >= 0 && gy >= 0 && gx < 240 && gy < 160){
                    color = dots[(size_t)gy * 240 + (size_t)gx];
                }
                uint32_t out = 0xff;
                for (int bit = 16; bit >= 0; bit -= 8){
                    random = random * 1103515245u + 12345u;
                    const int add = noise == 0 ? 0 : (int)((random >> 16) % (uint32_t)(2 * noise + 1)) - noise;
                    const int level = (int)((double)((color >> bit) & 0xff) * light) + add;
                    out = out << 8 | (uint32_t)std::clamp(level, 0, 255);
                }
                image.pixel(x, y) = out;
            }
        }
        return image;
    }
};

void draw_panels(Drawing& screen){
    for (int side : {0, 120}){
        //  Its white edge is where the first and the last letters of the
        //  longest nicknames are.
        screen.fill(side + 2, 12, 116, 129, 0xffffff);
        screen.fill(side + 4, 14, 112, 125, 0x3939ac);
        screen.fill(side + 26, 2, 68, 16, 0xf69400);
        screen.name(side + 32, 2, 56, "RED");
    }
}
void draw_mon(Drawing& screen, int x, int row, uint32_t icon){
    screen.fill(x, row * 8 - 16, 48, 16, 0x5252d5);
    screen.fill(x, row * 8, 48, 8, 0x8373e6);
    screen.fill(x + 4, row * 8 - 24, 22, 26, icon);
}

//  "names": of the 12 slots, "" for an empty one.
Drawing draw_parties(const std::vector<std::string>& names, int cursor){
    Drawing screen;
    draw_panels(screen);
    for (int slot = 0; slot < TRADE_SLOTS; slot++){
        const int x = SLOT_COLUMN[column_of(slot)] * 8;
        const int row = SLOT_ROW[row_of(slot)];
        const std::string& name = names[(size_t)slot];
        if (name.empty()){
            continue;
        }
        draw_mon(screen, x, row, 0xf6c541);
        if (slot == cursor){
            screen.fill(x, row * 8 + 8, 48, 8, 0xff6220);
        }
        screen.name(NAME_COLUMN[column_of(slot)] * 8, row * 8 + 4, 64, name);
    }
    if (cursor == TRADE_CANCEL){
        screen.fill(200, 146, 40, 14, 0xffbd31);
    }
    return screen;
}
Drawing draw_confirm(const std::string& own, const std::string& other){
    Drawing screen;
    draw_panels(screen);
    for (int side : {0, 1}){
        draw_mon(screen, side * 120 + 32, SLOT_ROW[0], 0xc56a29);
        screen.fill(side * 120 + 16, 58, 88, 70, 0x949cbd);
        for (int move = 0; move < 4; move++){
            screen.name(side * 120 + 24, 64 + move * 14, 72, "TACKLE");
        }
        screen.name(side * 120 + 16, SLOT_ROW[0] * 8 + 4, 80, side == 0 ? own : other);
    }
    return screen;
}


class Test_TradeScreenReader : public UnitTest{
public:
    Test_TradeScreenReader()
        : UnitTest("PokemonFRLG::TradeScreenReader")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::vector<std::string> own{"KADABRA", "MACHOKE", "REX", "HAUNTER", "GOLBAT", "PIDGEOTTO"};
        const std::vector<std::string> friends{"VULPIX", "SPARKY", "SANDSHREW", "", "", ""};

        std::vector<std::string> on_1 = own;
        on_1.insert(on_1.end(), friends.begin(), friends.end());
        std::vector<std::string> on_2 = friends;
        on_2.insert(on_2.end(), own.begin(), own.end());

        struct Card{
            size_t height;
            double shift;
            double light;
            int noise;
        };
        for (const Card& card : {Card{1080, 0, 1, 0}, Card{1080, 0.4, 0.85, 12}, Card{720, -0.3, 1, 8}}){
            const std::string where =
                " (" + std::to_string(card.height) + "p, light " + std::to_string(card.light) + ")";
            auto picture = [&](const Drawing& drawing){
                return drawing.picture(card.height, card.shift, card.light, card.noise);
            };

            //  The cursor on each slot, and on CANCEL.
            for (int cursor = 0; cursor <= TRADE_CANCEL; cursor++){
                if (cursor < TRADE_SLOTS && on_1[(size_t)cursor].empty()){
                    continue;
                }
                const ImageRGB32 image = picture(draw_parties(on_1, cursor));
                const TradeScreen look = read_trade_screen(image);
                if (!look.free()){
                    return "The party screen was read as: " + look.to_str() + where;
                }
                const int read = read_trade_cursor(image);
                if (read != cursor){
                    return "The cursor at " + std::to_string(cursor) + " was read at " + std::to_string(read) + where;
                }
                const std::array<bool, TRADE_SLOTS> slots = read_trade_slots(image);
                for (int slot = 0; slot < TRADE_SLOTS; slot++){
                    if (slots[(size_t)slot] == on_1[(size_t)slot].empty()){
                        return "Slot " + std::to_string(slot) + " was read wrong" + where;
                    }
                    if (read_trade_name_look(image, slot).empty() != on_1[(size_t)slot].empty()){
                        return "The name of slot " + std::to_string(slot) + " was read wrong" + where;
                    }
                }
            }

            //  The same names on the other Switch, on another capture card.
            const ImageRGB32 screen_1 = picture(draw_parties(on_1, 0));
            const ImageRGB32 screen_2 = draw_parties(on_2, 2).picture(1080, 0, 1, 0);
            for (int a = 0; a < TRADE_SLOTS; a++){
                for (int b = 0; b < TRADE_SLOTS; b++){
                    const TradeNameLook look_a = read_trade_name_look(screen_1, a);
                    const TradeNameLook look_b = read_trade_name_look(screen_2, b);
                    const bool same = on_1[(size_t)a] == on_2[(size_t)b];
                    if (look_a.same_as(look_b) != same){
                        return "The names \"" + on_1[(size_t)a] + "\" and \"" + on_2[(size_t)b] + "\" differ by " +
                            std::to_string(look_a.difference(look_b)) + where;
                    }
                }
            }

            //  "Is this trade okay?", without and with YES / NO.
            Drawing confirm = draw_confirm("KADABRA", "SPARKY");
            ImageRGB32 image = picture(confirm);
            TradeScreen look = read_trade_screen(image);
            if (!look.confirm || look.yes_no || look.message || look.action_menu){
                return "The two chosen ones were read as: " + look.to_str() + where;
            }
            if (!read_trade_confirm_look(image, 0).same_as(read_trade_name_look(screen_1, 0)) ||
                !read_trade_confirm_look(image, 1).same_as(read_trade_name_look(screen_1, 7)) ||
                read_trade_confirm_look(image, 0).same_as(read_trade_name_look(screen_1, 1))
            ){
                return "The names of the two chosen ones were read wrong" + where;
            }
            //  After YES: "Communication standby", or why there is no trade.
            Drawing answered = confirm;
            answered.window(32, 56, 176, 32);
            look = read_trade_screen(picture(answered));
            if (!look.confirm || !look.message || look.yes_no || look.action_menu){
                return "A message over the two chosen ones was read as: " + look.to_str() + where;
            }
            confirm.window(168, 104, 48, 32);
            look = read_trade_screen(picture(confirm));
            if (!look.confirm || !look.yes_no || look.message || look.action_menu){
                return "YES / NO was read as: " + look.to_str() + where;
            }

            //  SUMMARY / TRADE, a message, and YES / NO over the parties.
            Drawing action = draw_parties(on_1, 0);
            action.window(136, 120, 96, 32);
            look = read_trade_screen(picture(action));
            if (!look.parties || !look.action_menu || look.yes_no || look.message){
                return "SUMMARY / TRADE was read as: " + look.to_str() + where;
            }
            //  After TRADE the menu stays on the screen, with the message above it.
            action.window(32, 56, 176, 32);
            look = read_trade_screen(picture(action));
            if (!look.parties || !look.action_menu || !look.message){
                return "A message with SUMMARY / TRADE was read as: " + look.to_str() + where;
            }
            Drawing message = draw_parties(on_1, 0);
            message.window(32, 56, 176, 32);
            look = read_trade_screen(picture(message));
            if (!look.parties || !look.message || look.yes_no || look.action_menu){
                return "A message was read as: " + look.to_str() + where;
            }
            Drawing cancel = draw_parties(on_1, TRADE_CANCEL);
            cancel.window(168, 104, 48, 32);
            look = read_trade_screen(picture(cancel));
            if (!look.parties || !look.yes_no || look.message || look.action_menu){
                return "YES / NO over the parties was read as: " + look.to_str() + where;
            }

            //  Not the trade screen.
            Drawing other;
            other.fill(0, 0, 240, 160, 0x3939ac);
            if (read_trade_screen(picture(other))){
                return "A blue screen was read as the trade screen" + where;
            }
            other.fill(0, 0, 240, 160, 0xffffff);
            if (read_trade_screen(picture(other))){
                return "A white screen was read as the trade screen" + where;
            }
        }
        return true;
    }
};

}

void add_tests_TradeScreenReader(UnitTestDatabase& database){
    database.add<Test_TradeScreenReader>();
}


}
}
}
