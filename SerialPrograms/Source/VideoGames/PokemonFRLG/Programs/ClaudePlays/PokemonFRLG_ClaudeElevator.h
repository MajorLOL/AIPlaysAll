/*  Pokemon FRLG AI Plays: the elevators
 *
 *  AIPlaysAll's own (experimental: made from the game's data and checked on
 *  pictures drawn after it, not on a console yet). The self-test checks it
 *  (claude_routines_test_failures()).
 *
 *  FireRed and LeafGreen have four elevators (Silph Co., the Rocket Hideout,
 *  the Celadon Department Store, the Trainer Tower), and all four are the same
 *  room: 5 tiles wide and black around it. The floor is the tiles (0,3) to
 *  (4,5), the panel hangs on the back wall above (0,3), and the mat under
 *  (2,5) is the way out. So where the player stands is read off the picture:
 *  from where the black begins.
 *
 *  The panel opens a list of floors in the top left corner (pret's
 *  pokefirered: SilphCo_Elevator/scripts.inc and the others, script_menu.c,
 *  field_specials.c). The program does not read the names of the floors, but
 *  how many rows the list has, which is another number in each building, and
 *  the row the cursor is on. That works in every language of the game.
 *
 *  This part has no dependencies on the rest of the program so it can be
 *  tested on its own.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_ClaudeElevator_H
#define PokemonAutomation_PokemonFRLG_ClaudeElevator_H

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{
namespace ClaudeElevator{


//  The tiles of the room that matter.
constexpr int PANEL_X = 0;      //  In front of the panel (facing up).
constexpr int PANEL_Y = 3;
constexpr int EXIT_X = 2;       //  On the mat: a step down leaves.
constexpr int EXIT_Y = 5;


//  The game's picture, one color for each of its own 240 x 160 pixels.
class Picture{
public:
    static constexpr int WIDTH = 240;
    static constexpr int HEIGHT = 160;

    Picture() : m_pixels((size_t)WIDTH * HEIGHT, 0) {}
    //  "pixels": the game's picture (the game box of a frame), 0xAARRGGBB,
    //  "width" by "height", its rows "bytes_per_row" apart.
    Picture(const uint32_t* pixels, size_t width, size_t height, size_t bytes_per_row)
        : Picture()
    {
        if (pixels == nullptr || width < (size_t)WIDTH / 2 || height < (size_t)HEIGHT / 2){
            return;
        }
        for (int y = 0; y < HEIGHT; y++){
            const size_t from_y = (2 * (size_t)y + 1) * height / (2 * HEIGHT);
            const uint32_t* row = (const uint32_t*)((const char*)pixels + from_y * bytes_per_row);
            for (int x = 0; x < WIDTH; x++){
                set(x, y, row[(2 * (size_t)x + 1) * width / (2 * WIDTH)]);
            }
        }
    }

    void set(int x, int y, uint32_t color){
        m_pixels[(size_t)y * WIDTH + (size_t)x] = color;
    }
    int red(int x, int y) const{
        return (int)((at(x, y) >> 16) & 0xff);
    }
    int green(int x, int y) const{
        return (int)((at(x, y) >> 8) & 0xff);
    }
    int blue(int x, int y) const{
        return (int)(at(x, y) & 0xff);
    }
    int light(int x, int y) const{
        return red(x, y) + green(x, y) + blue(x, y);
    }
    bool is_black(int x, int y) const{
        return red(x, y) < 40 && green(x, y) < 40 && blue(x, y) < 40;
    }

private:
    uint32_t at(int x, int y) const{
        return m_pixels[(size_t)y * WIDTH + (size_t)x];
    }

    std::vector<uint32_t> m_pixels;
};


struct Spot{
    int x = 0;
    int y = 0;
};

//  The share of a part of the picture, "x0" to "x1" and "y0" to "y1" (not
//  included), that "is" says yes to. What lies outside the picture is left
//  out. -1: all of it does.
template <typename Test>
double share(int x0, int x1, int y0, int y1, Test&& is){
    int all = 0;
    int yes = 0;
    for (int y = std::max(0, y0); y < std::min(Picture::HEIGHT, y1); y++){
        for (int x = std::max(0, x0); x < std::min(Picture::WIDTH, x1); x++){
            all++;
            yes += is(x, y) ? 1 : 0;
        }
    }
    return all == 0 ? -1 : (double)yes / all;
}

//  The tile of the room the player stands on. Nothing: this is no elevator.
inline std::optional<Spot> read_spot(const Picture& picture){
    constexpr int TILE = 16;
    //  The tile of the player is in the middle of the picture.
    constexpr int PLAYER_X = 112;
    constexpr int PLAYER_Y = 72;
    const auto black = [&](int x, int y){ return picture.is_black(x, y); };
    //  The floor is orange.
    const auto orange = [&](int x, int y){
        return picture.red(x, y) > picture.blue(x, y) + 40 && picture.red(x, y) > picture.green(x, y);
    };
    std::optional<Spot> found;
    for (int y = 3; y <= 5; y++){
        for (int x = 0; x <= 4; x++){
            const int left = PLAYER_X - TILE * x;
            const int right = left + 5 * TILE;
            const int top = PLAYER_Y + TILE * (3 - y);
            const int bottom = top + 3 * TILE;
            if (share(left - TILE, left - 1, top, bottom, black) < 0.95 ||
                share(right + 1, right + TILE, top, bottom, black) < 0.95 ||
                //  (The mat hangs a few pixels over the lower edge.)
                share(left, right, bottom + 8, bottom + TILE + 8, black) < 0.95 ||
                share(left, left + 14, top, bottom, black) > 0.30 ||
                share(right - 14, right, top, bottom, black) > 0.30 ||
                share(left, right, top, bottom, orange) < 0.55
            ){
                continue;
            }
            if (found){
                return std::nullopt;
            }
            found = Spot{x, y};
        }
    }
    return found;
}


//  The list of floors, as it is on the screen.
struct FloorList{
    //  Rows shown (Silph Co. shows 7 of its 12).
    int rows = 0;
    //  The row the cursor is on, from 0.
    int cursor = 0;
    //  The names of the rows, as light and dark: to see that the list moved.
    std::vector<uint8_t> names;

    bool same_as(const FloorList& other) const{
        if (rows != other.rows || cursor != other.cursor || names.size() != other.names.size()){
            return false;
        }
        size_t changed = 0;
        for (size_t index = 0; index < names.size(); index++){
            changed += std::abs((int)names[index] - (int)other.names[index]) > 90 ? 1 : 0;
        }
        //  (Every row changes when the list moves by one.)
        return changed * 50 < names.size();
    }
};

//  The list in the top left corner. Nothing: it is not there.
inline std::optional<FloorList> read_list(const Picture& picture){
    constexpr int ROW = 14;
    //  Inside the window's frame. (The rows of Silph Co.'s list start at y 8,
    //  those of the others at y 10.)
    constexpr int TOP = 8;
    constexpr int CURSOR_X = 8;
    constexpr int CURSOR_WIDTH = 6;
    constexpr int NAME_X = 16;
    constexpr int NAME_WIDTH = 13;
    //  Between the cursor and the names the window is white from its top to
    //  its bottom. Its white is what the text is compared with.
    constexpr int GAP_X = CURSOR_X + CURSOR_WIDTH;
    int white = 0;
    for (int y = TOP + 4; y < TOP + 40; y++){
        white += picture.light(GAP_X, y) + picture.light(GAP_X + 1, y);
    }
    white /= 2 * 36;
    if (white < 480){
        return std::nullopt;
    }
    int bottom = TOP + 4;
    while (bottom < Picture::HEIGHT &&
        (picture.light(GAP_X, bottom) + picture.light(GAP_X + 1, bottom)) * 5 > white * 2 * 4
    ){
        bottom++;
    }
    //  The windows are 6, 7, 11 and 12 tiles high, and the inner edge of the
    //  player's frame can be white as well (up to 5 pixels, of its ten).
    const int height = bottom - TOP;
    FloorList list;
    list.rows =
        height >= 46 && height <= 53 ? 3 :
        height >= 54 && height <= 61 ? 4 :
        height >= 86 && height <= 93 ? 6 :
        height >= 94 && height <= 101 ? 7 : 0;
    if (list.rows == 0){
        return std::nullopt;
    }
    const auto dark = [&](int x, int y){ return picture.light(x, y) * 10 < white * 6; };
    int cursors = 0;
    for (int row = 0; row < list.rows; row++){
        const int y0 = TOP + ROW * row + 2;
        const int y1 = y0 + ROW - 4;
        const double name = share(NAME_X, NAME_X + NAME_WIDTH, y0, y1, dark);
        if (name < 0.08 || name > 0.55){
            return std::nullopt;
        }
        //  The cursor: a dark triangle.
        if (share(CURSOR_X, GAP_X, y0, y1, dark) > 0.15){
            list.cursor = row;
            cursors++;
        }
    }
    if (cursors != 1){
        return std::nullopt;
    }
    for (int y = TOP; y < TOP + ROW * list.rows - 2; y++){
        for (int x = NAME_X; x < NAME_X + NAME_WIDTH; x++){
            list.names.push_back((uint8_t)std::min(255, picture.light(x, y) * 200 / white));
        }
    }
    return list;
}


struct Building{
    const char* name;
    //  Rows the list shows at once.
    int rows;
    //  From the top of the list; EXIT comes after them.
    std::vector<std::string> floors;
};

inline const std::vector<Building>& buildings(){
    static const std::vector<Building> all{
        {"the Trainer Tower", 3, {"ROOFTOP", "B1F"}},
        {"the Rocket Hideout", 4, {"B1F", "B2F", "B4F"}},
        {"the Celadon Department Store", 6, {"5F", "4F", "3F", "2F", "1F"}},
        {"Silph Co.", 7, {"11F", "10F", "9F", "8F", "7F", "6F", "5F", "4F", "3F", "2F", "1F"}},
    };
    return all;
}

//  The building whose list has this many rows. Null: none.
inline const Building* building_of(const FloorList& list){
    for (const Building& building : buildings()){
        if (building.rows == list.rows){
            return &building;
        }
    }
    return nullptr;
}

//  "11f", " 5 F", "5", "b1f", "roof" as the list writes it.
inline std::string floor_name(const std::string& said){
    std::string name;
    for (char ch : said){
        if (ch >= 'a' && ch <= 'z'){
            ch = (char)(ch - 'a' + 'A');
        }
        if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9')){
            name += ch;
        }
    }
    if (name == "ROOF"){
        return "ROOFTOP";
    }
    if (!name.empty() && name.back() >= '0' && name.back() <= '9'){
        name += 'F';
    }
    return name;
}

//  Its place in the building's list, from 0. -1: the elevator does not go
//  there.
inline int floor_index(const Building& building, const std::string& floor){
    for (size_t index = 0; index < building.floors.size(); index++){
        if (building.floors[index] == floor){
            return (int)index;
        }
    }
    return -1;
}

//  "11F, 10F, ... 1F"
inline std::string floor_words(const Building& building){
    std::string words;
    for (const std::string& floor : building.floors){
        words += (words.empty() ? "" : ", ") + floor;
    }
    return words;
}

//  The row the cursor is on with "index" chosen, coming down from the top of
//  the list (list_menu.c: a list that is longer than its window keeps the
//  cursor in the middle and moves under it, but at its two ends).
inline int row_from_the_top(const Building& building, int index){
    const int all = (int)building.floors.size() + 1;
    if (all <= building.rows){
        return index;
    }
    const int middle = building.rows / 2 + building.rows % 2;
    const int most_moved = all - building.rows;
    return index <= middle ? index : index - std::min(index - middle, most_moved);
}


}
}
}
}
#endif
