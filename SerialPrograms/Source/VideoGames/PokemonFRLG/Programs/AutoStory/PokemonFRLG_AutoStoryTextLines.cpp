/*  Pokemon FRLG Autostory Text Lines
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include "PokemonFRLG_AutoStoryTextLines.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{
namespace AutoStoryTextLines{


namespace{

//  In game pixels.
const double HIGHEST_LINE = 14.0;       //  13, and the blur of a capture
const double LOWEST_LINE = 3.5;         //  the lowest letter is 5 high; dots and dashes are not read on their own
const double DOT_OF_AN_I = 2.7;         //  the row without ink between the dot of an "i" and its body, with the blur
const double WORDS = 40.0;              //  wider than this it is not one thick letter or the arrow of a menu
const double SHORTEST_TEXT = 20.0;      //  three letters; less is the edge of the arrow under a text in another color
const size_t LEAST_OF_WORDS = 25;       //  words fill more than a 25th of their line (1/8 or more), the dark edges of letters in another color less (1/50)
const double ROOM = 1.25;               //  around the ink of a line
const size_t MOST_LINES = 8;

//  Rows with ink, one below the other.
struct Band{
    size_t top;
    size_t bottom;      //  not included
    size_t left;
    size_t right;       //  not included
    size_t ink;
    size_t height() const{ return bottom - top; }
};

Band join(const Band& a, const Band& b){
    return Band{
        std::min(a.top, b.top), std::max(a.bottom, b.bottom),
        std::min(a.left, b.left), std::max(a.right, b.right),
        a.ink + b.ink
    };
}

}


Lines find_lines(
    const uint32_t* pixels, size_t width, size_t height, size_t bytes_per_row,
    double game_pixel
){
    Lines ret;
    if (pixels == nullptr || width == 0 || height == 0 || game_pixel < 1.0){
        return ret;
    }

    //  A stroke is one game pixel wide: a row with less ink than half of
    //  that has a speck of the capture in it.
    const size_t least_ink = std::max((size_t)1, (size_t)(game_pixel * 0.5));
    //  Rows without ink that part two bands.
    const size_t least_gap = std::max((size_t)1, (size_t)(game_pixel * 0.5));

    std::vector<Band> bands;
    bool open = false;
    size_t empty_rows = 0;
    for (size_t y = 0; y < height; y++){
        const uint32_t* row = (const uint32_t*)((const char*)pixels + y * bytes_per_row);
        size_t ink = 0;
        size_t left = width;
        size_t right = 0;
        for (size_t x = 0; x < width; x++){
            if ((row[x] & 0x00ffffff) != 0){
                continue;
            }
            ink++;
            left = std::min(left, x);
            right = x + 1;
        }
        if (ink < least_ink){
            empty_rows++;
            open = open && empty_rows < least_gap;
            continue;
        }
        empty_rows = 0;
        const Band band{y, y + 1, left, right, ink};
        if (open){
            bands.back() = join(bands.back(), band);
        }else{
            bands.emplace_back(band);
            open = true;
        }
    }

    //  The dots of the "i"s of a line without higher letters ("in a vase")
    //  are a band of their own, right above it.
    for (size_t i = 0; i + 1 < bands.size();){
        const Band both = join(bands[i], bands[i + 1]);
        if ((double)bands[i].height() < LOWEST_LINE * game_pixel &&
            (double)(bands[i + 1].top - bands[i].bottom) <= DOT_OF_AN_I * game_pixel &&
            (double)both.height() <= HIGHEST_LINE * game_pixel
        ){
            bands[i] = both;
            bands.erase(bands.begin() + (ptrdiff_t)i + 1);
        }else{
            i++;
        }
    }

    size_t widest = 0;
    for (size_t i = 0; i < bands.size(); i++){
        const Band& band = bands[i];
        if ((double)band.height() > HIGHEST_LINE * game_pixel){
            return Lines();
        }
        if ((double)band.height() < LOWEST_LINE * game_pixel){
            continue;
        }
        //  Words leave more than half of their line empty, but not all of it.
        const size_t band_width = band.right - band.left;
        const size_t area = band.height() * band_width;
        if ((double)band_width > WORDS * game_pixel && (band.ink * 2 > area || band.ink * LEAST_OF_WORDS < area)){
            return Lines();
        }
        widest = std::max(widest, band_width);
        //  Room around it, but not up to the ink of the next band.
        const size_t room = std::max((size_t)1, (size_t)(ROOM * game_pixel));
        const size_t above = i == 0 ? band.top : (band.top - bands[i - 1].bottom) / 2;
        const size_t below = i + 1 == bands.size() ? height - band.bottom : (bands[i + 1].top - band.bottom) / 2;
        Line line;
        line.min_x = band.left - std::min(band.left, room);
        line.max_x = std::min(width, band.right + room);
        line.min_y = band.top - std::min(above, room);
        line.max_y = band.bottom + std::min(below, room);
        ret.lines.emplace_back(line);
    }
    if (ret.lines.size() > MOST_LINES || (!ret.lines.empty() && (double)widest < SHORTEST_TEXT * game_pixel)){
        return Lines();
    }
    ret.is_text = true;
    return ret;
}



//
//  The check
//

namespace{

//  A text box, drawn in game pixels: 197 by 42, as the bag's description.
class DrawnBox{
public:
    static constexpr int WIDTH = 197;
    static constexpr int HEIGHT = 42;

    DrawnBox()
        : m_ink(WIDTH * HEIGHT, false)
    {}

    void dot(int x, int y){
        if (x >= 0 && x < WIDTH && y >= 0 && y < HEIGHT){
            m_ink[(size_t)(y * WIDTH + x)] = true;
        }
    }
    void bar(int x, int y, int width, int height){
        for (int r = 0; r < height; r++){
            for (int c = 0; c < width; c++){
                dot(x + c, y + r);
            }
        }
    }
    //  A line of text whose first row is "y": letters of two strokes and a
    //  bar, five wide, their tops and tails as in the game's font (a high
    //  letter: rows 3 to 10, a low one: 6 to 10, a tail: to row 12).
    void text(int x, int y, const char* letters){
        for (; *letters != 0; letters++, x += 6){
            switch (*letters){
            case ' ':   break;
            case 'H':   letter(x, y + 3, 8);                                break;      //  high
            case 'o':   letter(x, y + 6, 5);                                break;      //  low
            case 'g':   letter(x, y + 6, 7);                                break;      //  a tail
            case 'E':   letter(x, y + 0, 11);                               break;      //  an accent on a high letter
            case 'i':   bar(x + 2, y + 3, 1, 1); bar(x + 2, y + 6, 1, 5);   break;
            case '.':   bar(x, y + 9, 2, 2);                                break;
            default:    break;
            }
        }
    }

    //  How the capture shows it: "scale" pixels for each of the game.
    Lines lines(double scale) const{
        const size_t width = (size_t)(WIDTH * scale);
        const size_t height = (size_t)(HEIGHT * scale);
        std::vector<uint32_t> pixels(width * height, 0xffffffff);
        for (size_t y = 0; y < height; y++){
            for (size_t x = 0; x < width; x++){
                const size_t column = std::min((size_t)WIDTH - 1, (size_t)((double)x / scale));
                const size_t row = std::min((size_t)HEIGHT - 1, (size_t)((double)y / scale));
                if (m_ink[row * WIDTH + column]){
                    pixels[y * width + x] = 0xff000000;
                }
            }
        }
        return find_lines(pixels.data(), width, height, width * sizeof(uint32_t), scale);
    }

private:
    void letter(int x, int y, int height){
        bar(x, y, 1, height);
        bar(x + 4, y, 1, height);
        bar(x, y + height / 2, 5, 1);
    }

private:
    std::vector<bool> m_ink;
};

}


int check_lines(int& checks, std::string& failures){
    int wrong = 0;
    for (const double scale : {6.5, 1040.0 / 240.0}){
        const auto check = [&](bool fine, const char* what){
            checks++;
            if (!fine){
                wrong++;
                failures += std::string(what) + " (" + std::to_string(scale) + " pixels for each of the game)\n";
            }
        };
        //  That "line" has the rows "top" to "bottom" of the game (not
        //  included) and not more than two more on either side.
        const auto rows = [&](const Line& line, double top, double bottom){
            return
                (double)line.min_y <= top * scale + 1 && (double)line.min_y >= (top - 2) * scale - 1 &&
                (double)line.max_y >= bottom * scale - 1 && (double)line.max_y <= (bottom + 2) * scale + 1;
        };
        {
            DrawnBox box;
            box.text(1, 0, "H ooo. Hgoo oHoooig iooHHo gHo");
            box.text(1, 14, "Hoo oH Hg ogg HHog Ho ogHoo Ho");
            box.text(1, 28, "Hooo HHEHHH.");
            const Lines found = box.lines(scale);
            check(found.is_text && found.lines.size() == 3, "a description of three lines is cut into three");
            check(
                found.lines.size() == 3 && rows(found.lines[0], 3, 13) && rows(found.lines[1], 17, 27) && rows(found.lines[2], 28, 39),
                "each line has its own rows, with the accent of the third"
            );
            check(
                found.lines.size() == 3 && found.lines[0].max_x > found.lines[2].max_x &&
                (double)found.lines[2].max_x < 80 * scale && (double)found.lines[2].min_x < 2 * scale,
                "a line ends where its last letter does"
            );
        }
        {
            //  Tails above an accent: one empty row between the lines.
            DrawnBox box;
            box.text(1, 0, "gogoggogg goggo");
            box.text(1, 14, "HoEHo EoooHE");
            const Lines found = box.lines(scale);
            check(
                found.is_text && found.lines.size() == 2 && found.lines[0].max_y <= found.lines[1].min_y,
                "a tail above an accent does not make one line of two"
            );
        }
        {
            DrawnBox box;
            box.text(1, 0, "oo i ooio ooio");
            const Lines found = box.lines(scale);
            check(found.is_text && found.lines.size() == 1 && rows(found.lines[0], 3, 11), "the dots of the \"i\"s belong to their line");
        }
        {
            DrawnBox box;
            check(box.lines(scale).is_text && box.lines(scale).lines.empty(), "an empty box is a text without lines");
            box.dot(30, 20);
            box.bar(90, 30, 3, 1);
            check(box.lines(scale).is_text && box.lines(scale).lines.empty(), "specks are no line");
            box.text(1, 0, "Hooo oHo");
            check(box.lines(scale).lines.size() == 1, "nor are they next to one");
        }
        {
            DrawnBox box;
            box.text(1, 14, "Hooo oHo. . .");
            box.text(1, 28, ". . . .");
            check(box.lines(scale).is_text && box.lines(scale).lines.size() == 1, "dots alone are not read");
        }
        {
            DrawnBox box;
            box.text(8, 0, "Hoo Hogo");
            box.text(8, 14, "Hoog HH");
            box.bar(1, 0, 1, DrawnBox::HEIGHT);
            check(!box.lines(scale).is_text, "a menu with its frame is not cut");
        }
        {
            DrawnBox box;
            box.bar(20, 10, 120, 9);
            check(!box.lines(scale).is_text, "nor is a box that is filled");
        }
        {
            //  The arrow under a text in another color: its edge is all
            //  the ink there is.
            DrawnBox box;
            box.bar(100, 20, 9, 1);
            for (int i = 0; i < 5; i++){
                box.dot(100 + i, 20 + i);
                box.dot(108 - i, 20 + i);
            }
            check(!box.lines(scale).is_text, "the edge of an arrow is not a text");
        }
        {
            //  Of a text in another color only the darkest edges are ink.
            DrawnBox box;
            for (int i = 0; i < 12; i++){
                box.dot(2 + i * 14, 14 + (i * 5) % 8);
            }
            check(!box.lines(scale).is_text, "nor are the edges of letters in another color");
        }
        {
            DrawnBox box;
            box.text(3, 2, "HHHH");
            const Lines found = box.lines(scale);
            check(found.is_text && found.lines.size() == 1, "a short word is a line");
        }
    }
    return wrong;
}


}
}
}
}
