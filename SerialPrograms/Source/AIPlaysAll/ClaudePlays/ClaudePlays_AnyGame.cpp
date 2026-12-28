/*  AIPlaysAll AI Plays: any game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <utility>
#include <vector>
#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "ClaudePlays_Expert.h"
#include "ClaudePlays_Rounds.h"
#include "ClaudePlays_Tries.h"
#include "ClaudePlays_AnyGame.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

using std::chrono::milliseconds;



bool PadLayout::has_button(const std::string& button) const{
    return std::find(buttons.begin(), buttons.end(), button) != buttons.end();
}

const PadLayout& pro_controller_layout(){
    static const PadLayout layout{
        "a Nintendo Switch Pro Controller",
        {
            "A", "B", "X", "Y", "L", "R", "ZL", "ZR", "PLUS", "MINUS", "LSTICK", "RSTICK",
            "UP", "DOWN", "LEFT", "RIGHT",
        },
        {"left_stick", "right_stick"},
        false,
    };
    return layout;
}
const PadLayout& right_joycon_layout(){
    static const PadLayout layout{
        "a single right Joy-Con",
        {
            "A", "B", "X", "Y", "R", "ZR", "PLUS", "STICK",
            "UP", "DOWN", "LEFT", "RIGHT",
        },
        {"stick"},
        true,
    };
    return layout;
}
const PadLayout& ps3_controller_layout(){
    static const PadLayout layout{
        "a PlayStation 3 controller",
        {
            "CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "L1", "R1", "L2", "R2", "START", "SELECT", "L3", "R3",
            "UP", "DOWN", "LEFT", "RIGHT",
        },
        {"left_stick", "right_stick"},
        false,
        "a real PlayStation 3",
        "On a PlayStation 3, CROSS is usually yes and CIRCLE usually no or back.",
    };
    return layout;
}
const PadLayout& xbox_controller_layout(){
    static const PadLayout layout{
        "an original Xbox controller",
        {
            "A", "B", "X", "Y", "WHITE", "BLACK", "LT", "RT", "START", "BACK", "LSTICK", "RSTICK",
            "UP", "DOWN", "LEFT", "RIGHT",
        },
        {"left_stick", "right_stick"},
        false,
        "a real original Xbox",
        "On an Xbox, A is usually yes and B usually no or back.",
        false,
    };
    return layout;
}
//  The pads of the retro consoles (through a BlueRetro adapter). None has a
//  button for the console's menu.
const PadLayout& ps1_controller_layout(){
    static const PadLayout layout{
        "a PlayStation controller (a DualShock)",
        {
            "CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "L1", "R1", "L2", "R2", "START", "SELECT", "L3", "R3",
            "UP", "DOWN", "LEFT", "RIGHT",
        },
        {"left_stick", "right_stick"},
        false,
        "a real PlayStation (the first one)",
        "On a PlayStation, CROSS is usually yes and CIRCLE usually no or back.",
        false,
    };
    return layout;
}
const PadLayout& ps2_controller_layout(){
    static const PadLayout layout{
        "a PlayStation 2 controller (a DualShock 2)",
        {
            "CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "L1", "R1", "L2", "R2", "START", "SELECT", "L3", "R3",
            "UP", "DOWN", "LEFT", "RIGHT",
        },
        {"left_stick", "right_stick"},
        false,
        "a real PlayStation 2",
        "On a PlayStation 2, CROSS is usually yes and CIRCLE usually no or back.",
        false,
    };
    return layout;
}
const PadLayout& gamecube_controller_layout(){
    static const PadLayout layout{
        "a Nintendo GameCube controller",
        {
            "A", "B", "X", "Y", "Z", "L", "R", "START",
            "UP", "DOWN", "LEFT", "RIGHT",
        },
        {"stick", "c_stick"},
        false,
        "a real Nintendo GameCube",
        "On a GameCube, A is usually yes and B usually no or back.",
        false,
    };
    return layout;
}
const PadLayout& n64_controller_layout(){
    static const PadLayout layout{
        "a Nintendo 64 controller",
        {
            "A", "B", "Z", "L", "R", "START", "C_UP", "C_DOWN", "C_LEFT", "C_RIGHT",
            "UP", "DOWN", "LEFT", "RIGHT",
        },
        {"stick"},
        false,
        "a real Nintendo 64",
        "On a Nintendo 64, A is usually yes and B usually no or back.",
        false,
    };
    return layout;
}
const PadLayout& dreamcast_controller_layout(){
    static const PadLayout layout{
        "a Sega Dreamcast controller",
        {
            "A", "B", "X", "Y", "L", "R", "START",
            "UP", "DOWN", "LEFT", "RIGHT",
        },
        {"stick"},
        false,
        "a real Sega Dreamcast",
        "On a Dreamcast, A is usually yes and B usually no or back.",
        false,
    };
    return layout;
}
const PadLayout& xbox360_controller_layout(){
    static const PadLayout layout{
        "an Xbox 360 controller",
        {
            "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "START", "BACK", "LSTICK", "RSTICK",
            "UP", "DOWN", "LEFT", "RIGHT",
        },
        {"left_stick", "right_stick"},
        false,
        "a real Xbox 360",
        "On an Xbox, A is usually yes and B usually no or back.",
    };
    return layout;
}
const PadLayout& ps4_controller_layout(){
    static const PadLayout layout{
        "a PlayStation 4 or 5 controller (without its touchpad)",
        {
            "CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "L1", "R1", "L2", "R2", "OPTIONS", "SHARE", "L3", "R3",
            "UP", "DOWN", "LEFT", "RIGHT",
        },
        {"left_stick", "right_stick"},
        false,
        "a real PlayStation 4 or 5, through Remote Play",
        "On a PlayStation, CROSS is usually yes and CIRCLE usually no or back.",
    };
    return layout;
}
const PadLayout& xboxone_controller_layout(){
    static const PadLayout layout{
        "an Xbox One or Series controller",
        {
            "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "MENU", "VIEW", "LSTICK", "RSTICK",
            "UP", "DOWN", "LEFT", "RIGHT",
        },
        {"left_stick", "right_stick"},
        false,
        "a real Xbox One or Series, through Remote Play",
        "On an Xbox, A is usually yes and B usually no or back.",
        false,
    };
    return layout;
}
const PadLayout& iphone_keyboard_layout(){
    static const PadLayout layout{
        "a keyboard plugged into an iPhone (Full Keyboard Access)",
        {
            "TAB", "SHIFT_TAB", "SPACE", "ENTER", "ESCAPE", "BACKSPACE",
            "UP", "DOWN", "LEFT", "RIGHT",
        },
        {},
        false,
        "a real iPhone, worked with a keyboard",
        "On an iPhone with Full Keyboard Access, SPACE taps the item that has the focus and ESCAPE goes back; "
        "TAB and the arrow keys move the focus.",
    };
    return layout;
}
//  The PlayStation Classic's pad: the first PlayStation's, without sticks
//  (L3 and R3 too) and without a button for the console's menu.
const PadLayout& psclassic_controller_layout(){
    static const PadLayout layout{
        "a PlayStation Classic controller",
        {
            "CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "L1", "R1", "L2", "R2", "START", "SELECT",
            "UP", "DOWN", "LEFT", "RIGHT",
        },
        {},
        false,
        "a real PlayStation Classic",
        "On a PlayStation Classic, CROSS is usually yes and CIRCLE usually no or back.",
        false,
    };
    return layout;
}
const PadLayout& game_boy_layout(){
    static const PadLayout layout{
        "the buttons of its Game Boy",
        {
            "A", "B", "START", "SELECT",
            "UP", "DOWN", "LEFT", "RIGHT",
        },
        {},
        false,
        "a Game Boy in an emulator on the user's computer",
        "On a Game Boy, A is yes and B is no or back.",
        false,
        "sees the emulator's screen",
    };
    return layout;
}
const PadLayout& game_boy_advance_layout(){
    static const PadLayout layout{
        "the buttons of its Game Boy Advance",
        {
            "A", "B", "L", "R", "START", "SELECT",
            "UP", "DOWN", "LEFT", "RIGHT",
        },
        {},
        false,
        "a Game Boy Advance in an emulator on the user's computer",
        "On a Game Boy Advance, A is yes and B is no or back.",
        false,
        "sees the emulator's screen",
    };
    return layout;
}
const PadLayout& nintendo_ds_layout(){
    static const PadLayout layout{
        "the buttons of its Nintendo DS",
        {
            "A", "B", "X", "Y", "L", "R", "START", "SELECT",
            "UP", "DOWN", "LEFT", "RIGHT",
        },
        {},
        false,
        "a Nintendo DS in an emulator on the user's computer",
        "On a Nintendo DS, A is yes and B is no or back.",
        false,
        "sees the emulator's window",
    };
    return layout;
}
const PadLayout& pad_layout(PadKind pad){
    switch (pad){
    case PadKind::NINTENDO_DS:
        return nintendo_ds_layout();
    case PadKind::GAME_BOY:
        return game_boy_layout();
    case PadKind::GAME_BOY_ADVANCE:
        return game_boy_advance_layout();
    case PadKind::PSCLASSIC_CONTROLLER:
        return psclassic_controller_layout();
    case PadKind::XBOX360_CONTROLLER:
        return xbox360_controller_layout();
    case PadKind::PS4_CONTROLLER:
        return ps4_controller_layout();
    case PadKind::XBOXONE_CONTROLLER:
        return xboxone_controller_layout();
    case PadKind::IPHONE_KEYBOARD:
        return iphone_keyboard_layout();
    case PadKind::PS1_CONTROLLER:
        return ps1_controller_layout();
    case PadKind::PS2_CONTROLLER:
        return ps2_controller_layout();
    case PadKind::GAMECUBE_CONTROLLER:
        return gamecube_controller_layout();
    case PadKind::N64_CONTROLLER:
        return n64_controller_layout();
    case PadKind::DREAMCAST_CONTROLLER:
        return dreamcast_controller_layout();
    case PadKind::XBOX_CONTROLLER:
        return xbox_controller_layout();
    case PadKind::RIGHT_JOYCON:
        return right_joycon_layout();
    case PadKind::PS3_CONTROLLER:
        return ps3_controller_layout();
    case PadKind::PRO_CONTROLLER:
        break;
    }
    return pro_controller_layout();
}

int picture_tokens(int width, int height){
    if (width <= 0 || height <= 0){
        return 0;
    }
    return ((width + 27) / 28) * ((height + 27) / 28);
}



//  The screen in small.

ScreenThumb screen_thumb(const ImageViewRGB32& picture){
    ScreenThumb thumb;
    const size_t width = picture.width();
    const size_t height = picture.height();
    if (!picture || width < (size_t)ScreenThumb::WIDTH || height < (size_t)ScreenThumb::HEIGHT){
        return thumb;
    }
    thumb.cells.resize((size_t)ScreenThumb::WIDTH * ScreenThumb::HEIGHT * 3);
    size_t at = 0;
    for (int row = 0; row < ScreenThumb::HEIGHT; row++){
        const size_t y0 = height * (size_t)row / ScreenThumb::HEIGHT;
        const size_t y1 = height * (size_t)(row + 1) / ScreenThumb::HEIGHT;
        for (int column = 0; column < ScreenThumb::WIDTH; column++){
            const size_t x0 = width * (size_t)column / ScreenThumb::WIDTH;
            const size_t x1 = width * (size_t)(column + 1) / ScreenThumb::WIDTH;
            //  Every third pixel each way: plenty for an average.
            uint64_t red = 0;
            uint64_t green = 0;
            uint64_t blue = 0;
            uint64_t count = 0;
            for (size_t y = y0; y < y1; y += 3){
                for (size_t x = x0; x < x1; x += 3){
                    const uint32_t pixel = picture.pixel(x, y);
                    red += (pixel >> 16) & 0xff;
                    green += (pixel >> 8) & 0xff;
                    blue += pixel & 0xff;
                    count++;
                }
            }
            if (count == 0){
                count = 1;
            }
            thumb.cells[at++] = (uint8_t)(red / count);
            thumb.cells[at++] = (uint8_t)(green / count);
            thumb.cells[at++] = (uint8_t)(blue / count);
        }
    }
    return thumb;
}

namespace{
//  Whether a cell shows something else. The average of a cell moves by a few
//  steps of 255 from the noise of the video alone, and by far more when what
//  it shows changes.
bool cell_differs(const ScreenThumb& first, const ScreenThumb& second, size_t cell){
    const int TOLERANCE = 14;
    for (size_t channel = 0; channel < 3; channel++){
        const int a = first.cells[cell * 3 + channel];
        const int b = second.cells[cell * 3 + channel];
        if (std::abs(a - b) > TOLERANCE){
            return true;
        }
    }
    return false;
}
}

double thumb_difference(const ScreenThumb& first, const ScreenThumb& second){
    if (!first.valid() || !second.valid() || first.cells.size() != second.cells.size()){
        return 1.0;
    }
    size_t differ = 0;
    const size_t cells = first.cells.size() / 3;
    for (size_t cell = 0; cell < cells; cell++){
        differ += cell_differs(first, second, cell) ? 1 : 0;
    }
    return (double)differ / (double)cells;
}

bool is_recent(WallClock taken){
    //  (The built-in mGBA's frames are up to half a second behind.)
    return taken + std::chrono::seconds(1) >= current_time();
}

ScreenSight screen_sight(const ImageViewRGB32& picture){
    ScreenSight sight;
    sight.thumb = screen_thumb(picture);
    if (!sight.thumb.valid()){
        return sight;
    }
    const size_t width = picture.width();
    const size_t height = picture.height();
    const size_t columns = std::min(width, (size_t)ScreenSight::WIDTH);
    const size_t rows = std::min(height, (size_t)ScreenSight::HEIGHT);
    sight.cells.resize(columns * rows);
    size_t at = 0;
    for (size_t row = 0; row < rows; row++){
        const size_t y0 = height * row / rows;
        const size_t y1 = height * (row + 1) / rows;
        for (size_t column = 0; column < columns; column++){
            const size_t x0 = width * column / columns;
            const size_t x1 = width * (column + 1) / columns;
            //  Every other pixel each way.
            uint32_t sum = 0;
            uint32_t count = 0;
            for (size_t y = y0; y < y1; y += 2){
                for (size_t x = x0; x < x1; x += 2){
                    const uint32_t pixel = picture.pixel(x, y);
                    sum += ((pixel >> 16) & 0xff) + 2 * ((pixel >> 8) & 0xff) + (pixel & 0xff);
                    count++;
                }
            }
            sight.cells[at++] = (uint8_t)(sum / (4 * std::max<uint32_t>(count, 1)));
        }
    }
    return sight;
}

bool same_sight(const ScreenSight& first, const ScreenSight& second){
    if (!first.valid() || !second.valid() || first.cells.size() != second.cells.size()){
        return false;
    }
    //  The noise of a capture card's JPEG moves a cell by up to 13 steps.
    const int TOLERANCE = 24;
    for (size_t cell = 0; cell < first.cells.size(); cell++){
        if (std::abs((int)first.cells[cell] - (int)second.cells[cell]) > TOLERANCE){
            return false;
        }
    }
    return thumb_difference(first.thumb, second.thumb) == 0;
}

bool screen_stayed(const ScreenSight& before, const ScreenSight& after, const ScreenSight& later){
    return !thumb_is_black(later.thumb) && same_sight(before, after) && same_sight(before, later);
}

bool thumb_is_black(const ScreenThumb& thumb){
    if (!thumb.valid()){
        return false;
    }
    const size_t cells = thumb.cells.size() / 3;
    size_t dark = 0;
    for (size_t cell = 0; cell < cells; cell++){
        const int brightest = std::max(
            {thumb.cells[cell * 3], thumb.cells[cell * 3 + 1], thumb.cells[cell * 3 + 2]}
        );
        dark += brightest < 24 ? 1 : 0;
    }
    return dark * 100 >= cells * 98;
}



namespace{


const char* const DIRECTIONS[] = {"UP", "DOWN", "LEFT", "RIGHT"};

bool is_direction(const std::string& button){
    for (const char* direction : DIRECTIONS){
        if (button == direction){
            return true;
        }
    }
    return false;
}

//  A button as Claude may write it, by its name here.
std::string button_name(const std::string& given, const PadLayout& layout){
    std::string name;
    for (char ch : trimmed(given)){
        name += (char)std::toupper((unsigned char)ch);
    }
    for (const char* prefix : {"DPAD_", "DPAD ", "D-PAD ", "BUTTON_"}){
        const std::string start = prefix;
        if (name.size() > start.size() && name.compare(0, start.size(), start) == 0){
            name = name.substr(start.size());
        }
    }
    if (layout.has_button("CROSS")){
        //  A PlayStation controller: the other names of its buttons, and those
        //  of a Switch where they are not another button of it.
        struct Alias{
            const char* given;
            const char* button;
        };
        static const Alias ALIASES[] = {
            {"+", "START"}, {"PLUS", "START"}, {"-", "SELECT"}, {"MINUS", "SELECT"},
            {"LS", "L3"}, {"LSTICK", "L3"}, {"LCLICK", "L3"}, {"RS", "R3"}, {"RSTICK", "R3"}, {"RCLICK", "R3"},
            {"L", "L1"}, {"R", "R1"}, {"ZL", "L2"}, {"ZR", "R2"}, {"PS", "HOME"},
            {"CROSS_BUTTON", "CROSS"}, {"SQUARE_BUTTON", "SQUARE"}, {"CIRCLE_BUTTON", "CIRCLE"}, {"TRIANGLE_BUTTON", "TRIANGLE"},
        };
        for (const Alias& alias : ALIASES){
            if (name == alias.given){
                name = alias.button;
                break;
            }
        }
        if (layout.has_button("OPTIONS")){
            //  A PlayStation 4 or 5 controller: OPTIONS and SHARE (CREATE on
            //  a PlayStation 5) where the older ones have START and SELECT.
            if (name == "START"){
                return "OPTIONS";
            }
            if (name == "SELECT" || name == "CREATE"){
                return "SHARE";
            }
        }
        return name;
    }
    if (layout.has_button("TAB")){
        //  A keyboard: the other names of its keys.
        if (name == "ESC" || name == "BACK"){
            return "ESCAPE";
        }
        if (name == "RETURN"){
            return "ENTER";
        }
        if (name == "SHIFT+TAB" || name == "SHIFT-TAB" || name == "SHIFT TAB" || name == "BACKTAB"){
            return "SHIFT_TAB";
        }
        if (name == " " || name == "SPACEBAR"){
            return "SPACE";
        }
        for (const char* direction : DIRECTIONS){
            const std::string d = direction;
            if (name == "ARROW_" + d || name == "ARROW " + d || name == d + "_ARROW"){
                return d;
            }
        }
        return name;
    }
    if (layout.has_button("LB")){
        //  An Xbox 360, One or Series controller: the other names of its
        //  buttons. MENU and VIEW are START and BACK on the newer ones.
        struct Alias{
            const char* given;
            const char* button;
        };
        static const Alias ALIASES[] = {
            {"+", "START"}, {"PLUS", "START"}, {"-", "BACK"}, {"MINUS", "BACK"}, {"SELECT", "BACK"},
            {"LS", "LSTICK"}, {"L3", "LSTICK"}, {"LCLICK", "LSTICK"}, {"RS", "RSTICK"}, {"R3", "RSTICK"}, {"RCLICK", "RSTICK"},
            {"L", "LB"}, {"R", "RB"}, {"L1", "LB"}, {"R1", "RB"}, {"ZL", "LT"}, {"ZR", "RT"}, {"L2", "LT"}, {"R2", "RT"},
            {"LEFT_BUMPER", "LB"}, {"RIGHT_BUMPER", "RB"}, {"LEFT_TRIGGER", "LT"}, {"RIGHT_TRIGGER", "RT"},
            {"GUIDE", "HOME"}, {"XBOX", "HOME"},
        };
        for (const Alias& alias : ALIASES){
            if (name == alias.given){
                name = alias.button;
                break;
            }
        }
        if (layout.has_button("MENU")){
            if (name == "START"){
                return "MENU";
            }
            if (name == "BACK"){
                return "VIEW";
            }
        }
        return name;
    }
    if (layout.has_button("BLACK")){
        //  An original Xbox controller: the other names of its buttons.
        struct Alias{
            const char* given;
            const char* button;
        };
        static const Alias ALIASES[] = {
            {"+", "START"}, {"PLUS", "START"}, {"-", "BACK"}, {"MINUS", "BACK"}, {"SELECT", "BACK"},
            {"LS", "LSTICK"}, {"L3", "LSTICK"}, {"LCLICK", "LSTICK"}, {"RS", "RSTICK"}, {"R3", "RSTICK"}, {"RCLICK", "RSTICK"},
            {"L", "LT"}, {"R", "RT"}, {"ZL", "LT"}, {"ZR", "RT"}, {"L2", "LT"}, {"R2", "RT"},
            {"LEFT_TRIGGER", "LT"}, {"RIGHT_TRIGGER", "RT"},
        };
        for (const Alias& alias : ALIASES){
            if (name == alias.given){
                return alias.button;
            }
        }
        return name;
    }
    if (layout.has_button("START")){
        //  A GameCube, Nintendo 64 or Dreamcast controller: START for PLUS,
        //  their triggers for those of a Switch.
        if (name == "+" || name == "PLUS"){
            return "START";
        }
        if (layout.has_button("C_UP")){
            //  The Nintendo 64: Z is its trigger, its C buttons may be
            //  written C-UP, C UP or CUP.
            if (name == "ZL" || name == "ZR" || name == "Z_TRIGGER"){
                return "Z";
            }
            for (const char* direction : DIRECTIONS){
                const std::string d = direction;
                if (name == "C-" + d || name == "C " + d || name == "C" + d){
                    return "C_" + d;
                }
            }
            return name;
        }
        if (name == "ZL" || name == "LT" || name == "L2" || name == "LEFT_TRIGGER"){
            return "L";
        }
        if (name == "ZR" || name == "RT" || name == "R2" || name == "RIGHT_TRIGGER"){
            return "R";
        }
        return name;
    }
    if (name == "+" || name == "START"){
        return "PLUS";
    }
    if (name == "-" || name == "SELECT"){
        return "MINUS";
    }
    const bool one_stick = layout.has_button("STICK");
    if (name == "LS" || name == "L3" || name == "LCLICK"){
        return one_stick ? "STICK" : "LSTICK";
    }
    if (name == "RS" || name == "R3" || name == "RCLICK"){
        return one_stick ? "STICK" : "RSTICK";
    }
    if (one_stick && (name == "LSTICK" || name == "RSTICK")){
        return "STICK";
    }
    return name;
}

//  The parts of the screen that can be looked at or read on their own.
struct Area{
    const char* name;
    double x;
    double y;
    double width;
    double height;
};
const Area AREAS[] = {
    {"full",            0.00, 0.00, 1.00, 1.00},
    {"top",             0.00, 0.00, 1.00, 0.50},
    {"bottom",          0.00, 0.50, 1.00, 0.50},
    {"left",            0.00, 0.00, 0.50, 1.00},
    {"right",           0.50, 0.00, 0.50, 1.00},
    {"center",          0.25, 0.25, 0.50, 0.50},
    {"top-left",        0.00, 0.00, 0.50, 0.50},
    {"top-right",       0.50, 0.00, 0.50, 0.50},
    {"bottom-left",     0.00, 0.50, 0.50, 0.50},
    {"bottom-right",    0.50, 0.50, 0.50, 0.50},
};

const Area* find_area(const std::string& name){
    for (const Area& area : AREAS){
        if (name == area.name){
            return &area;
        }
    }
    return nullptr;
}

//  ["a","b"]
std::string json_list(const std::vector<std::string>& names){
    std::string list = "[";
    for (const std::string& name : names){
        list += (list.size() > 1 ? ",\"" : "\"") + name + "\"";
    }
    return list + "]";
}

std::string area_list(){
    std::vector<std::string> names;
    for (const Area& area : AREAS){
        names.emplace_back(area.name);
    }
    return json_list(names);
}

std::vector<std::string> button_names(const PadLayout& layout, bool home, bool directions){
    std::vector<std::string> names;
    for (const std::string& button : layout.buttons){
        if (directions || !is_direction(button)){
            names.push_back(button);
        }
    }
    if (home && layout.has_home){
        names.emplace_back("HOME");
    }
    return names;
}

std::string spoken_list(const std::vector<std::string>& names){
    std::string list;
    for (const std::string& name : names){
        list += (list.empty() ? "" : ", ") + name;
    }
    return list;
}

//  What every tool that acts takes on top of its own.
std::string with_result_parameters(){
    return
        R"("look":{"type":"string","enum":)" + area_list() +
        R"(,"description":"A picture of this part of the screen comes back with the result (\"full\": all of it)."},)"
        R"("read":{"type":"string","enum":)" + area_list() +
        R"(,"description":"The text the program reads in this part of the screen comes back with the result."})";
}

const char* const STICK_DIRECTIONS =
    R"(["up","up-right","right","down-right","down","down-left","left","up-left"])";

//  The way a stick is pushed, by its name. Also by the names Claude may
//  give it instead ("up_right", "forward", "north-east").
bool stick_vector(const std::string& given, double& x, double& y){
    std::string direction;
    for (char ch : given){
        direction += ch == '_' || ch == ' ' ? '-' : ch;
    }
    struct Other{
        const char* name;
        const char* direction;
    };
    const Other OTHERS[] = {
        {"forward", "up"}, {"forwards", "up"}, {"north", "up"},
        {"back", "down"}, {"backward", "down"}, {"backwards", "down"}, {"south", "down"},
        {"west", "left"}, {"east", "right"},
        {"north-east", "up-right"}, {"north-west", "up-left"},
        {"south-east", "down-right"}, {"south-west", "down-left"},
        {"right-up", "up-right"}, {"left-up", "up-left"},
        {"right-down", "down-right"}, {"left-down", "down-left"},
    };
    for (const Other& other : OTHERS){
        if (direction == other.name){
            direction = other.direction;
        }
    }
    const double diagonal = 0.7071;
    struct Entry{
        const char* name;
        double x;
        double y;
    };
    const Entry ENTRIES[] = {
        {"up",          0, 1},
        {"up-right",    diagonal, diagonal},
        {"right",       1, 0},
        {"down-right",  diagonal, -diagonal},
        {"down",        0, -1},
        {"down-left",   -diagonal, -diagonal},
        {"left",        -1, 0},
        {"up-left",     -diagonal, diagonal},
    };
    for (const Entry& entry : ENTRIES){
        if (direction == entry.name){
            x = entry.x;
            y = entry.y;
            return true;
        }
    }
    return false;
}

std::string lower(const std::string& text){
    std::string out;
    for (char ch : text){
        out += (char)std::tolower((unsigned char)ch);
    }
    return out;
}

//  "under 1%", "34%"
std::string percent(double part){
    const int value = (int)(part * 100.0 + 0.5);
    return value < 1 ? "under 1%" : std::to_string(value) + "%";
}

//  "0.8 s", "12 s"
std::string seconds_text(double seconds){
    if (seconds >= 10){
        return std::to_string((int)(seconds + 0.5)) + " s";
    }
    const int tenths = (int)(seconds * 10.0 + 0.5);
    return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " s";
}

int64_t integer_between(const QJsonObject& input, const char* name, int64_t fallback, int64_t low, int64_t high){
    const QJsonValue value = input.value(QLatin1String(name));
    if (!value.isDouble()){
        return fallback;
    }
    return std::clamp((int64_t)value.toDouble((double)fallback), low, high);
}

std::string string_of(const QJsonObject& input, const char* name){
    return trimmed(input.value(QLatin1String(name)).toString().toStdString());
}


//  A tool's own part of its result: what it did. An error if it could not
//  be done as asked.
struct Outcome{
    std::string text;
    bool is_error = false;
    //  Something was done on the console (the picture is compared with the
    //  one before).
    bool acted = true;
    //  A game that stands still between two actions (AnyGameOptions::stand_still):
    //  how long it still goes on after this one, with nothing pressed. The one
    //  who runs the action lets it, and watches the end of it.
    milliseconds rest{0};
    //  The game had the time to show what the action does: when the screen is
    //  the same, it did nothing.
    bool shows = true;

    static Outcome error(std::string why){
        Outcome outcome;
        outcome.text = std::move(why);
        outcome.is_error = true;
        outcome.acted = false;
        return outcome;
    }
};


//  How the picture changes while nothing is pressed is looked at over this
//  long.
const milliseconds MOTION_WINDOW(200);
//  A game that stood still shows what a button does within this time.
const milliseconds SHOWS_AFTER(300);
//  The part of the cells that differs, below which two pictures are taken
//  for the same one.
const double SAME_PICTURE = 0.01;
const double STILL_PICTURE = 0.005;
//  ... and from which "wait until change" takes the picture for changed.
const double CHANGED_PICTURE = 0.03;


//  The game's part of a frame.
ImageViewRGB32 boxed(const ImageViewRGB32& frame, const PictureBox& box){
    if (box.whole()){
        return frame;
    }
    const size_t x = (size_t)((double)frame.width() * box.x);
    const size_t y = (size_t)((double)frame.height() * box.y);
    const size_t width = std::max<size_t>(1, std::min(frame.width() - x, (size_t)((double)frame.width() * box.width + 0.5)));
    const size_t height = std::max<size_t>(1, std::min(frame.height() - y, (size_t)((double)frame.height() * box.height + 0.5)));
    return frame.sub_image(x, y, width, height);
}

PictureBox find_box(const ImageViewRGB32& frame, const AnyGameOptions& options, const PictureBox& current){
    if (options.picture_aspects.empty() || !frame){
        return PictureBox();
    }
    return content_box(
        frame.width(), frame.height(),
        [&](size_t x, size_t y){ return frame.pixel(x, y); },
        options.picture_aspects, current
    );
}

ScreenThumb see(PlayConsole& console, const PictureBox& box = PictureBox()){
    ScreenThumb thumb;
    console.screen([&](const ImageViewRGB32& frame){
        thumb = screen_thumb(boxed(frame, box));
    });
    return thumb;
}

ScreenSight see_well(PlayConsole& console, const PictureBox& box){
    ScreenSight sight;
    console.screen([&](const ImageViewRGB32& frame){
        sight = screen_sight(boxed(frame, box));
    });
    return sight;
}

//  The picture of an area as it goes to Claude.
std::string area_picture(const ImageViewRGB32& frame, const Area& area, const AnyGameOptions& options){
    const size_t x = (size_t)((double)frame.width() * area.x);
    const size_t y = (size_t)((double)frame.height() * area.y);
    const size_t width = std::max<size_t>(1, std::min(frame.width() - x, (size_t)((double)frame.width() * area.width + 0.5)));
    const size_t height = std::max<size_t>(1, std::min(frame.height() - y, (size_t)((double)frame.height() * area.height + 0.5)));
    const ImageViewRGB32 part = frame.sub_image(x, y, width, height);
    //  The whole screen at the size asked for; a part of it at twice the
    //  detail. Never larger than the video itself.
    const bool whole = area.width >= 1.0 && area.height >= 1.0;
    if (whole){
        //  As many pixels as a picture of the size asked for (what it costs),
        //  in the shape of the game's part of the capture.
        int fit_width = 0;
        int fit_height = 0;
        fit_picture((double)width, (double)height, options.picture_width, options.picture_height, fit_width, fit_height);
        return Assistant::play_picture(part, fit_width, fit_height, 1, Assistant::PlayPictureFormat::JPEG);
    }
    double out_width = (double)options.picture_width * area.width * (whole ? 1.0 : 2.0);
    out_width = std::min(out_width, (double)width);
    out_width = std::max(out_width, 16.0);
    const double out_height = std::max(16.0, out_width * (double)height / (double)width);
    return Assistant::play_picture(
        part, (int)(out_width + 0.5), (int)(out_height + 0.5), 1,
        Assistant::PlayPictureFormat::JPEG
    );
}

//  What the program reads in an area: its lines, tidied up.
std::string area_text(PlayConsole& console, const ImageViewRGB32& frame, const Area& area){
    const size_t x = (size_t)((double)frame.width() * area.x);
    const size_t y = (size_t)((double)frame.height() * area.y);
    const size_t width = std::max<size_t>(1, std::min(frame.width() - x, (size_t)((double)frame.width() * area.width + 0.5)));
    const size_t height = std::max<size_t>(1, std::min(frame.height() - y, (size_t)((double)frame.height() * area.height + 0.5)));
    const std::string raw = console.read_text(frame.sub_image(x, y, width, height));
    std::string text;
    size_t lines = 0;
    size_t start = 0;
    while (start <= raw.size()){
        size_t end = raw.find('\n', start);
        if (end == std::string::npos){
            end = raw.size();
        }
        const std::string line = one_line(raw.substr(start, end - start), 200);
        if (!line.empty() && lines < 40 && text.size() < 1500){
            text += (text.empty() ? "" : "\n") + line;
            lines++;
        }
        start = end + 1;
    }
    return text;
}

//  Where the few cells are that an action changed: "near the top right", or
//  "in more than one place". Empty: none. Only the cells that differ in both
//  pictures after the action: what flickers in one of them is the video, or
//  something that moves by itself.
std::string small_change(const ScreenThumb& before, const ScreenThumb& after, const ScreenThumb& later){
    const bool two = after.valid() && after.cells.size() == before.cells.size();
    int left = ScreenThumb::WIDTH;
    int right = -1;
    int top = ScreenThumb::HEIGHT;
    int bottom = -1;
    for (int row = 0; row < ScreenThumb::HEIGHT; row++){
        for (int column = 0; column < ScreenThumb::WIDTH; column++){
            const size_t cell = (size_t)row * ScreenThumb::WIDTH + (size_t)column;
            if (!cell_differs(before, later, cell) || (two && !cell_differs(before, after, cell))){
                continue;
            }
            left = std::min(left, column);
            right = std::max(right, column);
            top = std::min(top, row);
            bottom = std::max(bottom, row);
        }
    }
    if (right < 0){
        return "";
    }
    if (right - left > ScreenThumb::WIDTH / 2 || bottom - top > ScreenThumb::HEIGHT / 2){
        return "in more than one place";
    }
    const int across = 3 * (left + right) / (2 * ScreenThumb::WIDTH);
    const int down = 3 * (top + bottom) / (2 * ScreenThumb::HEIGHT);
    if (across == 1 && down == 1){
        return "near the middle";
    }
    return std::string("near the ") +
        (down == 0 ? "top" : down == 2 ? "bottom" : "") +
        (down == 1 || across == 1 ? "" : " ") +
        (across == 0 ? "left" : across == 2 ? "right" : "") +
        (down == 1 || across == 1 ? " edge" : "");
}

}   //  namespace

std::string screen_line(
    const ScreenThumb& before, const ScreenThumb& after, const ScreenThumb& later, bool acted, bool stopped
){
    if (!later.valid()){
        return "Screen: no video comes in.";
    }
    if (thumb_is_black(later)){
        return "Screen: black (a fade, or a scene loading).";
    }
    std::string line = "Screen: ";
    if (acted && before.valid()){
        const double changed = thumb_difference(before, later);
        if (changed >= SAME_PICTURE){
            line += percent(changed) + " of the picture differs from before the action; ";
        }else{
            const std::string where = small_change(before, after, later);
            line += where.empty()
                ? "the same as before the action; "
                : "only a small spot changed, " + where + " (a cursor or a number, say); ";
        }
    }
    const double motion = after.valid() ? thumb_difference(after, later) : 0;
    if (stopped){
        line += motion < STILL_PICTURE
            ? "the game stands still now."
            : "the game stands still now, in the middle of something (" + percent(motion) + " of the picture changed in "
              "its last 0.2 s).";
        return line;
    }
    line += motion < STILL_PICTURE
        ? "still now."
        : "still changing (" + percent(motion) + " of it within 0.2 s).";
    return line;
}

namespace{


//  The buttons of a call as a list: also when Claude gave one button as a
//  string, or several in one string ("A, B").
QJsonArray button_list(const QJsonValue& given){
    if (!given.isString()){
        return given.toArray();
    }
    QJsonArray list;
    for (const QString& part : given.toString().split(QLatin1Char(','), Qt::SkipEmptyParts)){
        if (!part.trimmed().isEmpty()){
            list.append(part.trimmed());
        }
    }
    return list;
}

//  The buttons of a call, checked.
bool read_buttons(
    const QJsonArray& given, const PadLayout& layout, const AnyGameOptions& options,
    std::vector<std::string>& buttons, std::string& error
){
    for (const QJsonValue& value : given){
        const std::string name = button_name(value.toString().toStdString(), layout);
        if (name == "HOME" && !layout.has_home){
            error = "This controller has no HOME button: the console has no menu to leave the game for. Nothing was pressed.";
            return false;
        }
        if (name == "HOME" && !options.allow_home){
            error =
                "HOME leaves the game for the console's menu, and the user has not allowed it in this "
                "session. Nothing was pressed.";
            return false;
        }
        if (name != "HOME" && !layout.has_button(name)){
            error =
                "There is no button \"" + one_line(name, 20) + "\" on this controller. The buttons are " +
                spoken_list(button_names(layout, options.allow_home, true)) + ". Nothing was pressed.";
            return false;
        }
        buttons.push_back(name);
    }
    return true;
}

//  A direction as the controller takes it: on a controller without a
//  d-pad, a push of the stick.
bool direction_to_stick(const std::string& button, PadInput& input){
    double x = 0;
    double y = 0;
    if (!stick_vector(lower(button), x, y)){
        return false;
    }
    input.stick_x = x;
    input.stick_y = y;
    return true;
}

//  Why the console may not press "button" on the screen as it is now
//  (PlayConsole::why_not()), as an error for the AI. "done": what was done
//  before it in the same call. Empty: it may be pressed.
std::string refusal(PlayConsole& console, const AnyGameOptions& options, const std::string& button, const std::string& done){
    if (!console.checks_button(button)){
        return "";
    }
    if (options.timing.video_delay_ms > 0){
        console.wait(milliseconds(options.timing.video_delay_ms));
    }
    const std::string why = console.why_not(button);
    if (why.empty()){
        return "";
    }
    return "Not pressed: " + button + ", because " + why + ". " +
        (done.empty() ? std::string("Nothing was pressed.") : done) + " Press B to back out of this screen.";
}

Outcome press_buttons(PlayConsole& console, const AnyGameOptions& options, const QJsonObject& input){
    const PadLayout& layout = console.layout();
    const QJsonArray given = button_list(input.value("buttons"));
    if (given.isEmpty()){
        return Outcome::error("\"buttons\" has to be a list with at least one button.");
    }
    if (given.size() > 20){
        return Outcome::error("At most 20 buttons in one call.");
    }
    std::vector<std::string> buttons;
    std::string error;
    if (!read_buttons(given, layout, options, buttons, error)){
        return Outcome::error(error);
    }
    const bool hold_given = input.value("hold_ms").isDouble();
    const milliseconds hold_asked(integer_between(input, "hold_ms", 150, 60, 5000));
    const InputTiming& timing = options.timing;
    const milliseconds gap(integer_between(input, "gap_ms", timing.gap_ms, 100, 5000));
    Outcome outcome;
    size_t left = buttons.size();
    std::vector<std::string> pressed;
    for (const std::string& button : buttons){
        const std::string why = refusal(
            console, options, button,
            pressed.empty() ? std::string() : "Pressed before it: " + spoken_list(pressed) + "."
        );
        if (!why.empty()){
            outcome = Outcome::error(why);
            outcome.acted = !pressed.empty();
            return outcome;
        }
        pressed.push_back(button);
        left--;
        PadInput pad;
        if (is_direction(button) && layout.directions_are_stick){
            direction_to_stick(button, pad);
        }else{
            pad.buttons.push_back(button);
        }
        //  A direction is pressed shorter than a button: in many games a
        //  longer press moves the cursor twice. How long each: by the console.
        const milliseconds hold = hold_given
            ? hold_asked
            : milliseconds(is_direction(button) ? timing.direction_ms : timing.press_ms);
        console.hold(pad, hold);
        if (options.stand_still && left == 0){
            outcome.rest = gap;
        }else{
            console.wait(gap);
        }
    }
    outcome.text = "Pressed " + spoken_list(buttons) + ".";
    return outcome;
}

Outcome hold_inputs(PlayConsole& console, const AnyGameOptions& options, const QJsonObject& input){
    const PadLayout& layout = console.layout();
    std::vector<std::string> buttons;
    std::string error;
    if (!read_buttons(button_list(input.value("buttons")), layout, options, buttons, error)){
        return Outcome::error(error);
    }
    const double tilt = input.value("tilt").isDouble()
        ? std::clamp(input.value("tilt").toDouble(1.0), 0.2, 1.0)
        : 1.0;
    PadInput pad;
    std::string held;
    //  The sticks.
    for (size_t index = 0; index < layout.sticks.size(); index++){
        const std::string& stick = layout.sticks[index];
        const QJsonValue value = input.value(QString::fromStdString(stick));
        if (value.isUndefined() || value.isNull()){
            continue;
        }
        const std::string direction = lower(trimmed(value.toString().toStdString()));
        double x = 0;
        double y = 0;
        if (!stick_vector(direction, x, y)){
            return Outcome::error(
                "\"" + stick + "\" has to be one of up, up-right, right, down-right, down, down-left, left, "
                "up-left. Nothing was held."
            );
        }
        if (index == 0){
            pad.stick_x = x * tilt;
            pad.stick_y = y * tilt;
        }else{
            pad.stick2_x = x * tilt;
            pad.stick2_y = y * tilt;
        }
        std::string spoken = stick;
        std::replace(spoken.begin(), spoken.end(), '_', ' ');
        held += (held.empty() ? "" : " + ") + spoken + " " + direction;
    }
    //  The buttons. Directions: the d-pad, or the stick where there is none.
    std::vector<std::string> directions;
    for (const std::string& button : buttons){
        if (is_direction(button)){
            directions.push_back(button);
            continue;
        }
        pad.buttons.push_back(button);
        held = held + (held.empty() ? "" : " + ") + button;
    }
    if (!directions.empty()){
        if (layout.directions_are_stick){
            if (pad.stick_x != 0 || pad.stick_y != 0 || directions.size() > 1){
                return Outcome::error(
                    "This controller has no d-pad: a direction is a push of its stick. Give the stick's "
                    "direction instead. Nothing was held."
                );
            }
            direction_to_stick(directions[0], pad);
            pad.stick_x *= tilt;
            pad.stick_y *= tilt;
            held += (held.empty() ? "" : " + ") + std::string("stick ") + lower(directions[0]);
        }else{
            const bool up = std::count(directions.begin(), directions.end(), "UP") > 0;
            const bool down = std::count(directions.begin(), directions.end(), "DOWN") > 0;
            const bool left = std::count(directions.begin(), directions.end(), "LEFT") > 0;
            const bool right = std::count(directions.begin(), directions.end(), "RIGHT") > 0;
            if ((up && down) || (left && right) || directions.size() > 2){
                return Outcome::error(
                    "The d-pad holds one direction, or two next to each other (UP and RIGHT). Nothing was "
                    "held."
                );
            }
            for (const std::string& direction : directions){
                pad.buttons.push_back(direction);
                held += (held.empty() ? "" : " + ") + direction;
            }
        }
    }
    if (held.empty()){
        return Outcome::error("Nothing to hold: give buttons, a stick's direction, or both.");
    }
    for (const std::string& button : buttons){
        const std::string why = refusal(console, options, button, "");
        if (!why.empty()){
            return Outcome::error(why);
        }
    }
    //  (A game that stands still: exactly that long, down to one frame, and
    //  nothing after it.)
    const milliseconds duration(integer_between(input, "ms", 500, options.stand_still ? 17 : 50, 10000));
    console.hold(pad, duration);
    Outcome outcome;
    if (options.stand_still){
        outcome.shows = duration >= SHOWS_AFTER;
    }else{
        console.wait(milliseconds(options.timing.settle_ms));
    }
    outcome.text = "Held " + held + " for " + std::to_string(duration.count()) + " ms.";
    return outcome;
}

Outcome mash_button(PlayConsole& console, const AnyGameOptions& options, const QJsonObject& input){
    const PadLayout& layout = console.layout();
    std::vector<std::string> buttons;
    std::string error;
    QJsonArray one;
    one.append(input.value("button"));
    if (!read_buttons(one, layout, options, buttons, error)){
        return Outcome::error(error);
    }
    if (is_direction(buttons[0]) || buttons[0] == "HOME"){
        return Outcome::error("mash is for a button like A or B. Nothing was pressed.");
    }
    const int64_t seconds = integer_between(input, "seconds", 3, 1, 60);
    Outcome outcome;
    if (console.checks_button(buttons[0])){
        //  One press at a time, each after a look at the screen: a question can
        //  come up in between.
        const milliseconds press(options.timing.press_ms);
        const milliseconds gap(options.timing.gap_ms);
        const int64_t presses = std::max<int64_t>(seconds * 1000 / std::max<int64_t>((press + gap).count(), 1), 1);
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
        for (int64_t c = 0; c < presses && (c == 0 || std::chrono::steady_clock::now() < end); c++){
            const std::string why = refusal(
                console, options, buttons[0],
                c == 0 ? std::string() : "Pressed " + buttons[0] + " " + std::to_string(c) + " times before that."
            );
            if (!why.empty()){
                outcome = Outcome::error(why);
                outcome.acted = c > 0;
                return outcome;
            }
            PadInput pad;
            pad.buttons.push_back(buttons[0]);
            console.hold(pad, press);
            console.wait(gap);
        }
    }else{
        console.mash(buttons[0], milliseconds(seconds * 1000));
    }
    if (options.stand_still){
        outcome.rest = milliseconds(options.timing.settle_ms + 50);
    }else{
        console.wait(milliseconds(options.timing.settle_ms + 50));
    }
    outcome.text = "Mashed " + buttons[0] + " for " + std::to_string(seconds) + " s.";
    return outcome;
}

Outcome wait_for(PlayConsole& console, const AnyGameOptions& options, const QJsonObject& input){
    const std::string until = lower(string_of(input, "until"));
    if (until.empty()){
        const milliseconds duration(integer_between(input, "ms", 1000, options.stand_still ? 17 : 100, 10000));
        Outcome outcome;
        if (options.stand_still){
            outcome.rest = duration;
        }else{
            console.wait(duration);
        }
        outcome.text = "Waited " + std::to_string(duration.count()) + " ms.";
        return outcome;
    }
    if (until != "still" && until != "change"){
        return Outcome::error("\"until\" has to be still or change.");
    }
    const double limit = (double)integer_between(input, "max_seconds", 20, 1, 120);
    //  The picture is looked at this often: a change is seen at most this
    //  long after it came. (A small picture of a few cells: a look costs
    //  next to nothing.)
    const milliseconds every(50);
    //  Whether it is still is asked of two looks this far apart (slow motion
    //  over a shorter step would look still), at every look: still once
    //  that held over three such steps in a row, so the end of the motion
    //  is seen within one look of it.
    const size_t still_step = 5;
    const int still_looks = 2 * (int)still_step + 1;
    const ScreenThumb first = see(console);
    if (!first.valid()){
        return Outcome::error("No video comes in from the capture card: there is nothing to wait for.");
    }
    //  The looks of the last step, oldest first.
    std::deque<ScreenThumb> recent{first};
    int still_in_row = 0;
    double waited = 0;
    double last_motion = 0;
    Outcome outcome;
    while (waited < limit){
        console.wait(every);
        waited += (double)every.count() / 1000.0;
        ScreenThumb now = see(console);
        if (!now.valid()){
            return Outcome::error("The video stopped coming in while waiting.");
        }
        if (until == "change"){
            const double changed = thumb_difference(first, now);
            if (changed >= CHANGED_PICTURE){
                outcome.text = "The picture changed after " + seconds_text(waited) + " (" + percent(changed) +
                    " of it).";
                return outcome;
            }
            continue;
        }
        if (recent.size() >= still_step){
            last_motion = thumb_difference(recent.front(), now);
            recent.pop_front();
            still_in_row = last_motion < STILL_PICTURE ? still_in_row + 1 : 0;
            if (still_in_row >= still_looks){
                outcome.text = "The picture is still, " + seconds_text(waited) + " after the wait began.";
                return outcome;
            }
        }
        recent.push_back(std::move(now));
    }
    outcome.text = until == "change"
        ? "Nothing changed in " + seconds_text(waited) + "."
        : "The picture still changes after " + seconds_text(waited) + " (" + percent(last_motion) +
          " of it between two looks): something on it keeps moving.";
    return outcome;
}


}   //  namespace



namespace{

//  In front of what the expert of a game says after each action.
const std::string FROM_MEMORY = "The game, from its memory: ";

//  The notes of a game without the sentences that say that it goes on while the
//  AI thinks: this one stands still then.
std::string without_haste(const std::string& notes){
    std::string text = notes;
    for (const char* words : {"goes on while the AI thinks", "goes on while you think"}){
        for (size_t at = text.find(words); at != std::string::npos; at = text.find(words)){
            const size_t before = text.rfind(". ", at);
            const size_t start = before == std::string::npos ? 0 : before + 2;
            const size_t stop = text.find(". ", at);
            text.erase(start, stop == std::string::npos ? std::string::npos : stop + 2 - start);
        }
    }
    return text;
}

}   //  namespace

std::vector<PlayTool> any_game_tools(
    const PadLayout& layout, const AnyGameOptions& options, bool save_routine
){
    const std::string result_parameters = with_result_parameters();
    const std::string all_buttons = json_list(button_names(layout, options.allow_home, true));
    const std::string area_parameter =
        R"({"type":"object","properties":{"area":{"type":"string","enum":)" + area_list() +
        R"(,"description":"The part of the screen. \"full\" if left out."}}})";

    std::vector<PlayTool> tools;
    tools.push_back(PlayTool{
        "look",
        "A picture of the screen as it is now, or of a part of it at twice the detail. A picture costs far "
        "more tokens than text: use it to see what is where, and read_text to read.",
        area_parameter,
        true
    });
    tools.push_back(PlayTool{
        "read_text",
        "The text on the screen, or in a part of it, as the program reads it, line by line from the top: "
        "dialogs, menus, names, numbers. Cheaper and more exact than a picture where there is text. It can "
        "miss stylized text, and it does not say where on the screen a line is.",
        area_parameter,
        true
    });
    tools.push_back(PlayTool{
        "press",
        "Presses buttons one after the other: " + spoken_list(button_names(layout, options.allow_home, true)) +
        ". For menus, choices, talking and whatever a single press does. " +
        (layout.directions_are_stick
            ? "UP, DOWN, LEFT and RIGHT are a short push of the stick. "
            : "UP, DOWN, LEFT and RIGHT are the d-pad. ") +
        "Several in one call when you are sure of them.",
        R"({"type":"object","properties":{"buttons":{"type":"array","items":{"type":"string","enum":)" +
        all_buttons + R"(},"description":"1 to 20 buttons, pressed in this order."},)"
        R"("hold_ms":{"type":"integer","description":"How long each is held: 60 to 5000. Leave out for a normal press."},)"
        R"("gap_ms":{"type":"integer","description":"The wait after each press: 100 to 5000. 300 if left out."},)" +
        result_parameters + R"(},"required":["buttons"]})"
    });
    {
        std::string sticks;
        for (const std::string& stick : layout.sticks){
            sticks += "\"" + stick + R"(":{"type":"string","enum":)" + STICK_DIRECTIONS + "},";
        }
        tools.push_back(PlayTool{
            "hold",
            std::string("Holds buttons and sticks together for a time, then lets go: walking and turning the camera in "
            "a 3D game (the sticks), running or charging (a button held), two buttons at once.") +
            (options.stand_still
                ? " The time is exact, in frames of 17 ms, and the game stands still again right after it: what was "
                  "begun (a jump, a fall, a text) goes on with your next action, or with wait."
                : ""),
            R"({"type":"object","properties":{"buttons":{"type":"array","items":{"type":"string","enum":)" +
            all_buttons + R"(},"description":"Held together. May be left out."},)" + sticks +
            R"("tilt":{"type":"number","description":"How far the sticks are pushed: 0.2 to 1. 1 if left out."},)"
            R"("ms":{"type":"integer","description":"How long: )" + (options.stand_still ? "17" : "50") + R"( to 10000."},)" +
            result_parameters + R"(},"required":["ms"]})"
        });
    }
    tools.push_back(PlayTool{
        "mash",
        "Presses one button again and again for some seconds: long texts, and scenes that only want A or B.",
        R"({"type":"object","properties":{"button":{"type":"string","enum":)" +
        json_list(button_names(layout, false, false)) +
        R"(},"seconds":{"type":"integer","description":"1 to 60."},)" +
        result_parameters + R"(},"required":["button","seconds"]})"
    });
    tools.push_back(PlayTool{
        "wait",
        "Waits without pressing anything. \"ms\": for that long. \"until\": \"still\" until the picture stops "
        "changing (a loading screen, an animation, a scene that plays by itself), \"change\" until it "
        "changes (something that is about to happen).",
        std::string(R"({"type":"object","properties":{"ms":{"type":"integer","description":")") +
        (options.stand_still ? "17" : "100") + R"( to 10000."},)"
        R"("until":{"type":"string","enum":["still","change"]},)"
        R"("max_seconds":{"type":"integer","description":"With \"until\": give up after this long, 1 to 120. 20 if left out."},)" +
        result_parameters + "}}"
    });
    if (options.allow_save && save_routine){
        tools.push_back(PlayTool{
            "save_game",
            "Saves the game with the routine of this game's other programs, starting where the player can "
            "move freely. Only when the goal asks for it, or before something that could go wrong.",
            R"({"type":"object","properties":{)" + result_parameters + "}}"
        });
    }
    if (options.go_back){
        const std::string most = std::to_string(PlayConsole::PLACES - 1);
        tools.push_back(PlayTool{
            "go_back",
            "Puts the game back to how it was before your last action, or before the last few: everything since then "
            "is undone. For something that went wrong and can be learned from (a jump that fell short, a fight that "
            "was lost): go back and do it another way. What works needs no going back, and doing the same again "
            "gives the same.",
            R"({"type":"object","properties":{"actions":{"type":"integer","description":"How many of your last actions )"
            R"(are undone: 1 to )" + most + R"(. 1 if left out. Looking is no action."},)" + result_parameters + "}}"
        });
    }
    return tools;
}

std::string any_game_instructions(
    const PadLayout& layout, const AnyGameOptions& options, const GameFacts& facts, bool save_routine
){
    std::string text = options.external
        ? "You are the AI that plays a game on " + layout.console + " through the tools of the program " + PROGRAM_NAME +
          ". Look before you act, and call done when the goal is reached or cannot be. A call can take minutes: "
          "wait for its result before you make the next one. The program " + layout.seen_by + " and works " + layout.name +
          " for you. The user who runs it gave you the goal in this conversation and reads along in the "
          "program's log.\n"
          "\n"
          "The game\n"
        : "You are the AI that plays a game on " + layout.console + " through the program " + PROGRAM_NAME +
          ". The program " + layout.seen_by + " and works " + layout.name +
          " for you. The user who started it gave you a goal and reads along in the program's log.\n"
          "\n"
          "The game\n";
    if (facts.name.empty()){
        text +=
            "- The program does not know which game is on the screen. Find that out first (look), and say "
            "what you see before you act. The screen can also show a title screen, the console's HOME menu "
            "or no game at all: if the goal cannot be worked on from what is there, say so and call done.\n";
    }else{
        text += "- The game is " + facts.name + ".\n";
    }
    {
        const std::string notes = trimmed(options.stand_still ? without_haste(facts.notes) : facts.notes);
        if (!notes.empty()){
            text += "- " + notes + "\n";
        }
    }
    if (!trimmed(facts.user_notes).empty()){
        text += "- From the user, about the game: " + trimmed(facts.user_notes) + "\n";
    }
    if (!trimmed(facts.text_language).empty()){
        text +=
            "- The text on the screen is in " + trimmed(facts.text_language) + ", and read_text reads it as " +
            trimmed(facts.text_language) + ". Its reading is less sure than yours: a picture of the text is "
            "better when it matters (a name, a number, a choice with a price), and when what it read makes "
            "no sense, look.\n";
    }
    text +=
        "- The buttons the game shows on its screen are the ones to go by. " +
        (trimmed(facts.yes_no).empty() ? layout.yes_no : trimmed(facts.yes_no)) + "\n";
    if (!trimmed(facts.expert_notes).empty()){
        text += "\nWhat the program knows of this game\n" + trimmed(facts.expert_notes) + "\n";
        if (facts.expert_reads_memory){
            text +=
                "(A result ends with that: \"" + FROM_MEMORY + "...\". It is exact: believe it before a picture, and "
                "ask for a picture only for what it does not say.)\n";
        }
    }
    text +=
        "\n"
        "How to play\n"
        "- You act only through the tools. Each result ends with \"Screen:\": how much of the picture "
        "changed through the action and whether it still moves. That costs almost nothing, and tells "
        "whether a press did anything. \"Only a small spot changed\" is what a cursor looks like that moved "
        "one line, or a number that went up: the press may well have worked, so do not just press again. Something "
        "that moves by itself (a blinking arrow, a flower, a person) looks the same: when it matters, read_text "
        "or look.\n"
        + std::string(options.stand_still
            ? "- The game stands still while you think: nothing moves and nobody acts until your next action, so take "
              "the time you need, also in the middle of a jump or a fight. An action lasts exactly as long as you say, "
              "in frames of 17 ms, and then the game stands still again. After press it goes on for \"gap_ms\", after "
              "hold not at all.\n"
            : "")
        + std::string(options.go_back
            ? "- go_back undoes your last actions. Use it to learn from one that went wrong, not for what worked.\n"
            : "")
        + std::string(options.readers
            ? "- For this game the program's own picture readers may add \"The program sees: ...\" after "
              "that: a dialog box or a menu they recognize. It is a hint beside the picture, not the "
              "picture: a result without it does not say that nothing of the kind is on the screen, and a "
              "reader can be wrong.\n"
            : "") +
        "- To see what is where, ask for a picture: look, or \"look\" with a tool. To read a dialog, a menu "
        "or a number, read_text (or \"read\" with a tool) costs a fraction of a picture and reads small "
        "print better. A part of the screen (\"bottom\", \"top-left\") comes at twice the detail. The "
        "program's reading can be wrong: when it makes no sense, look.\n"
        + std::string(options.picture_aspects.empty()
            ? ""
            : "- Where the game does not fill the screen (a 4:3 game, a Game Boy, a phone held upright), the black "
              "around it is left out: the pictures, the text and the parts of the screen are those of the "
              "game's own picture.\n") +
        "- Ask for less: several buttons in one press when you are sure of them, mash for a long text, "
        "wait with \"until\" for a loading screen, \"look\" or \"read\" with the action instead of a call "
        "of its own.\n"
        + std::string(options.external
            ? ""
            : "- The program starts the conversation over now and then to save tokens. Only your notes and the "
              "last few actions come along (and what was tried in vain on the screen as it is then), so keep the "
              "notes up to date.\n") +
        "\n"
        "Rules\n"
        "- Work toward the goal in steps you can check. Before each tool call, say in one short sentence "
        "what you are about to do and why.\n";
    if (!options.allow_save){
        text +=
            "- Do not save the game: the user has not allowed it in this session. Many games save by "
            "themselves; that cannot be helped.\n";
    }else if (save_routine){
        text +=
            "- Save the game only with save_game, and only when the goal asks for it or before something "
            "that could go wrong.\n";
    }else{
        text +=
            "- Save the game only when the goal asks for it, or before something that could go wrong.\n";
    }
    text +=
        "- Never start a new game over a save, delete save data, or give away, release or sell what the "
        "user has in the game, unless the goal says so. Never buy anything for real money, and stay out of "
        "the console's settings and its shop.\n" + options.rules;
    if (options.allow_home && layout.has_home){
        text +=
            "- HOME leaves the game for the console's menu. Press it only when the goal needs that.\n";
    }
    text += options.external
        ? "- When the goal is reached, or you see that it cannot be reached from here, call done: the program "
          "stops listening for calls then, and the user starts it again for another goal.\n"
        : "- When the goal is reached, or you see that it cannot be reached from here, call done.\n";
    return text;
}



namespace{
//  The buttons of the controller, for what was not done yet.
std::vector<Rounds::Option> button_options(const PadLayout& layout){
    std::vector<Rounds::Option> options;
    for (const std::string& button : layout.buttons){
        options.push_back(Rounds::Option{button, {button}});
        if (is_direction(button) && layout.directions_are_stick){
            options.back().in_words.push_back("stick " + lower(button));
        }
    }
    return options;
}
//  What was done, as the program says it ("Pressed A, B."): the AI can write the
//  same press in many ways.
std::string done_words(const std::string& text){
    std::string words = text.substr(0, text.find_last_not_of('.') + 1);
    if (!words.empty()){
        words[0] = (char)std::tolower((unsigned char)words[0]);
    }
    return words;
}
}

PlayResult PlayConsole::run_routine(std::chrono::milliseconds, const std::function<PlayResult(RoutineTools&)>&){
    PlayResult result;
    result.is_error = true;
    result.text = "The program cannot run this on this console. Nothing was done.";
    return result;
}


AnyGame::AnyGame(
    PlayConsole& console, GameFacts facts, AnyGameOptions options, std::shared_ptr<GameExpert> expert
)
    : m_console(console)
    , m_facts(std::move(facts))
    , m_options(options)
    , m_tries(std::make_shared<Tries>())
    , m_rounds(std::make_shared<Rounds>(button_options(console.layout())))
    , m_expert(std::move(expert))
{
    if (m_expert){
        m_facts.expert_notes = m_expert->instructions();
        m_facts.expert_reads_memory = console.bus() != nullptr;
    }
}

std::string AnyGame::tried() const{
    if (m_tries->empty()){
        return "";
    }
    const ScreenSight now = see_well(m_console, m_box);
    return m_console.picture_is_new() ? m_tries->here(now) : std::string();
}
void AnyGame::done(const PlayCall& call){
    m_tries->done(
        action_words(call),
        std::chrono::steady_clock::now() + milliseconds(m_options.timing.video_delay_ms)
    );
    //  Nobody looked at the screen after it.
    m_rounds->forget();
}

std::vector<PlayTool> AnyGame::tools() const{
    std::vector<PlayTool> tools = any_game_tools(m_console.layout(), m_options, m_console.can_save());
    if (m_expert){
        for (PlayTool& tool : m_expert->tools()){
            tools.push_back(std::move(tool));
        }
    }
    return tools;
}
std::string AnyGame::instructions() const{
    return any_game_instructions(m_console.layout(), m_options, m_facts, m_console.can_save());
}

void AnyGame::player_played(){
    m_rounds->forget();
    //  (What the player did is not undone.)
    m_places.clear();
    if (m_expert){
        m_expert->player_played();
    }
}

void AnyGame::ai_thinks(){
    stand_still();
}
bool AnyGame::stand_still(){
    return m_options.stand_still && m_console.stand_still();
}

std::string AnyGame::knows(){
    if (!m_expert){
        return "";
    }
    try{
        const std::string line = trimmed(m_expert->sees());
        m_told_no_memory = false;
        return line.empty() ? std::string() : "\n" + FROM_MEMORY + line;
    }catch (ConnectionException&){
        if (m_told_no_memory){
            return "";
        }
        m_told_no_memory = true;
        return "\nThe program cannot read the game's memory now: go by the screen.";
    }
}
std::string AnyGame::advice() const{
    if (!m_expert){
        return "";
    }
    try{
        return trimmed(m_expert->advice());
    }catch (ConnectionException&){
        return "";
    }
}

void AnyGame::keep_place(const std::string& action){
    const size_t slot = m_next_place;
    if (!m_places.empty() && m_places.front().slot == slot){
        //  Its file is written over.
        m_places.pop_front();
    }
    if (!m_console.keep_place(slot)){
        //  Nobody can count past a place that is missing.
        m_places.clear();
        return;
    }
    m_places.push_back(Place{slot, action});
    m_next_place = (slot + 1) % PlayConsole::PLACES;
}
void AnyGame::drop_place(){
    if (!m_places.empty()){
        m_next_place = m_places.back().slot;
        m_places.pop_back();
    }
}
bool AnyGame::go_back(size_t actions, std::string& text){
    if (m_places.empty()){
        text = "There is no action to undo: nothing was done since the session began, since the last go_back that went "
            "all the way, or since the player had the controller.";
        return false;
    }
    const size_t back = std::min(std::max<size_t>(actions, 1), m_places.size());
    const size_t first = m_places.size() - back;
    const size_t slot = m_places[first].slot;
    if (!m_console.go_back(slot)){
        m_places.clear();
        text = "The game could not be put back: it goes on from where it is.";
        return false;
    }
    std::string undone;
    for (size_t index = first; index < m_places.size(); index++){
        undone += (undone.empty() ? "" : ", ") + one_line(m_places[index].action, 100);
    }
    m_places.erase(m_places.begin() + (ptrdiff_t)first, m_places.end());
    m_next_place = slot;
    text = "The game is back to how it was before " +
        (back == 1 ? std::string("your last action") : "your last " + std::to_string(back) + " actions") +
        (back < actions ? " (as far back as it goes)" : "") + ". Undone: " + undone + ".";
    m_rounds->forget();
    m_tries->not_seen();
    if (m_expert){
        m_expert->player_played();
    }
    return true;
}

ScreenThumb AnyGame::look_at_screen(){
    ScreenThumb thumb;
    m_console.screen([&](const ImageViewRGB32& frame){
        m_box = find_box(frame, m_options, m_box);
        thumb = screen_thumb(boxed(frame, m_box));
    });
    return thumb;
}

std::string AnyGame::screen(){
    const bool still = stand_still();
    const ScreenThumb first = look_at_screen();
    if (!first.valid()){
        return "no video comes in." + knows();
    }
    if (still){
        return (thumb_is_black(first)
            ? std::string("black (a fade, or a scene loading).")
            : std::string("the game stands still until you act. The program has not looked at what the picture shows: look or "
                "read_text first.")) + knows();
    }
    m_console.wait(MOTION_WINDOW);
    const ScreenThumb second = see(m_console, m_box);
    if (thumb_is_black(second)){
        return "black (a fade, or a scene loading)." + knows();
    }
    return std::string(thumb_difference(first, second) < STILL_PICTURE ? "a still picture" : "a picture that moves") +
        ". The program has not looked at what it shows: look or read_text first." + knows();
}

PlayResult AnyGame::run(const PlayCall& call){
    PlayResult result;
    const bool whole = m_console.interruptible([&]{
        result = run_on_console(call);
    });
    if (!whole){
        m_rounds->forget();
        result = PlayResult();
        result.is_error = true;
        result.text =
            "Stopped: the player took the controller while this ran, and what it held was let go. It may be "
            "half done.";
    }
    return result;
}

PlayResult AnyGame::run_on_console(const PlayCall& call){
    const QJsonObject input =
        QJsonDocument::fromJson(QByteArray(call.input.data(), (qsizetype)call.input.size())).object();

    //  What is asked for with the result.
    const bool looks = call.name == "look";
    const bool reads = call.name == "read_text";
    std::string look_name = looks ? string_of(input, "area") : string_of(input, "look");
    std::string read_name = reads ? string_of(input, "area") : string_of(input, "read");
    if (looks && look_name.empty()){
        look_name = "full";
    }
    if (reads && read_name.empty()){
        read_name = "full";
    }
    const Area* look_area = look_name.empty() ? nullptr : find_area(lower(look_name));
    const Area* read_area = read_name.empty() ? nullptr : find_area(lower(read_name));

    PlayResult result;
    //  A tool of the expert's. (It can mean something else by "look".)
    bool experts = false;
    if (m_expert){
        for (const PlayTool& tool : m_expert->tools()){
            if (tool.name != call.name){
                continue;
            }
            experts = true;
            if (tool.only_looks){
                stand_still();
                return ask_expert(call);
            }
        }
    }
    if (!experts && ((!look_name.empty() && look_area == nullptr) || (!read_name.empty() && read_area == nullptr))){
        result.is_error = true;
        result.text =
            "There is no part of the screen called \"" +
            one_line(look_area == nullptr && !look_name.empty() ? look_name : read_name, 30) +
            "\". The parts are full, top, bottom, left, right, center, top-left, top-right, bottom-left and "
            "bottom-right. Nothing was done.";
        return result;
    }

    //  What was tried and changed nothing (ClaudePlays_Tries.h).
    using Clock = std::chrono::steady_clock;
    if (looks || reads){
        //  A look right behind a touch is there to see what that did, which
        //  takes a moment.
        const Clock::time_point now = Clock::now();
        const Clock::time_point shows_at = m_tries->shows_at();
        if (shows_at > now){
            m_console.wait(std::chrono::duration_cast<milliseconds>(shows_at - now) + milliseconds(1));
        }
    }
    //  The game stands still in front of the action and after it, if it can.
    //  (It does already, unless the player had it.)
    const bool still = stand_still();
    AnyGameOptions options = m_options;
    options.stand_still = still;

    const Clock::time_point before_at = Clock::now();
    const ScreenSight before = see_well(m_console, m_box);
    bool sees_well = m_console.picture_is_new();
    if (!sees_well){
        m_tries->not_seen();
    }
    const bool goes_back = call.name == "go_back" && m_options.go_back;
    std::string told = m_tries->before(before, !looks && !reads && !goes_back && call.name != "wait", before_at);
    const bool keeps = m_options.go_back && !looks && !reads && !goes_back;
    if (keeps){
        keep_place(action_words(call));
    }

    Outcome outcome;
    //  An action that is meant to change the screen. (Not a wait, and not
    //  save_game: the screen is as before once the game is saved.)
    bool counts = false;
    if (looks || reads){
        outcome.acted = false;
    }else if (call.name == "press"){
        outcome = press_buttons(m_console, options, input);
        counts = true;
    }else if (call.name == "hold"){
        outcome = hold_inputs(m_console, options, input);
        counts = true;
    }else if (call.name == "mash"){
        outcome = mash_button(m_console, options, input);
        counts = true;
    }else if (call.name == "wait"){
        outcome = wait_for(m_console, options, input);
    }else if (goes_back){
        std::string text;
        const bool back = go_back((size_t)integer_between(input, "actions", 1, 1, (int64_t)PlayConsole::PLACES - 1), text);
        if (back){
            outcome.text = std::move(text);
        }else{
            outcome = Outcome::error(std::move(text));
        }
    }else if (experts){
        PlayResult done = ask_expert(call);
        outcome.text = std::move(done.text);
        outcome.is_error = done.is_error;
        result.image = std::move(done.image);
        counts = true;
    }else if (call.name == "save_game" && m_options.allow_save && m_console.can_save()){
        const PlayResult saved = m_console.save_game();
        outcome.text = saved.text;
        outcome.is_error = saved.is_error;
        m_rounds->news();
    }else{
        outcome = Outcome::error("There is no tool \"" + one_line(call.name, 40) + "\" in this session.");
    }
    if (keeps && outcome.is_error && !outcome.acted){
        //  (Nothing was done.)
        drop_place();
    }
    result.is_error = outcome.is_error;
    result.text = outcome.text;

    //  What the screen shows afterwards: two looks a moment apart, and with
    //  the second one the picture and the text that were asked for.
    //  The picture of the console comes a little late on some (a stream):
    //  what an action did is looked for once it can be there.
    ScreenSight after;
    if (still){
        //  The game goes on for the rest of the action, and is watched at the
        //  end of that. Then it stands still, also while its picture is looked
        //  at.
        if (outcome.rest > MOTION_WINDOW){
            m_console.wait(outcome.rest - MOTION_WINDOW);
        }
        if (outcome.rest >= MOTION_WINDOW){
            after = see_well(m_console, m_box);
            sees_well = sees_well && m_console.picture_is_new();
        }
        if (outcome.rest > milliseconds(0)){
            m_console.wait(std::min(outcome.rest, MOTION_WINDOW));
        }
        stand_still();
    }else{
        if (outcome.acted && m_options.timing.video_delay_ms > 0){
            m_console.wait(milliseconds(m_options.timing.video_delay_ms));
        }
        after = see_well(m_console, m_box);
        sees_well = sees_well && m_console.picture_is_new();
        m_console.wait(MOTION_WINDOW);
    }
    ScreenSight later;
    std::string words;
    std::string seen;
    const Clock::time_point later_at = Clock::now();
    const bool video = m_console.screen([&](const ImageViewRGB32& frame){
        //  The thumb in the box of before (the change is measured in it), the
        //  picture and the text in the box as it is now.
        later = screen_sight(boxed(frame, m_box));
        m_box = find_box(frame, m_options, m_box);
        const ImageViewRGB32 game = boxed(frame, m_box);
        seen = m_console.sees(frame);
        if (look_area != nullptr && result.image.empty()){
            result.image = area_picture(game, *look_area, m_options);
        }
        if (read_area != nullptr){
            words = area_text(m_console, game, *read_area);
        }
    });
    result.text += (result.text.empty() ? "" : " ") +
        screen_line(before.thumb, after.thumb, later.thumb, outcome.acted, still);
    if (!after.valid()){
        //  Nobody watched the end of it: one picture for the two.
        after = later;
    }
    sees_well = sees_well && m_console.picture_is_new();
    if (!sees_well){
        m_tries->not_seen();
        m_rounds->forget();
        told.clear();
    }else{
        told += m_tries->seen(later, later_at);
        const bool stayed = screen_stayed(before, after, later);
        if (!stayed){
            //  The screen changed in this very call, if only for a moment:
            //  nothing is said of what left it as it was before that.
            told.clear();
            m_tries->take_back();
        }
        //  (Black before and after: a scene loads, and nothing can be said.)
        if (
            counts && outcome.acted && (outcome.shows || !stayed) &&
            !(thumb_is_black(before.thumb) && thumb_is_black(later.thumb))
        ){
            const std::string more = m_tries->after(action_words(call), stayed, later_at);
            told = more.empty() ? told : more;
            //  It works every time, and is the same again and again.
            const std::string round = m_rounds->acted(done_words(outcome.text), false, before, later);
            told = told.empty() ? round : told;
        }
    }
    if (!video){
        result.text += knows();
        return result;
    }
    if (!seen.empty()){
        result.text += " The program sees: " + seen + ".";
    }
    if (look_area != nullptr){
        result.text += result.image.empty()
            ? " (No picture could be taken.)"
            : std::string(" [A picture of ") + (look_area == &AREAS[0] ? "the screen" : std::string("its ") + look_area->name + " part") + ".]";
    }
    if (read_area != nullptr){
        const std::string where = read_area == &AREAS[0] ? "on the screen" : std::string("in its ") + read_area->name + " part";
        result.text += words.empty()
            ? "\nThe program reads no text " + where + "."
            : "\nText " + where + ", as the program reads it:\n" + words;
    }
    result.text += knows();
    result.text += told;
    return result;
}

PlayResult AnyGame::ask_expert(const PlayCall& call){
    try{
        return m_expert->run(call, m_console);
    }catch (ConnectionException&){
        PlayResult result;
        result.is_error = true;
        result.text = "The program could not read the game's memory in the middle of this: see how the game stands before you "
            "go on.";
        return result;
    }
}



}
}
}
