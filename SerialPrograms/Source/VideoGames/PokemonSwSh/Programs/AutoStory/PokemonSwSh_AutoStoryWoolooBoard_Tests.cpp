/*  PokemonSwSh AutoStory: tests: the board that counts the Wooloo
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "PokemonSwSh_AutoStoryWoolooScreens.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace StoryTests;


namespace{


std::string count_text(const std::optional<StoryWoolooCount>& count){
    return count ? std::format("{:02}/{:02}", count->herded, count->total) : "none";
}


//
//  A drawn board
//

constexpr uint32_t rgb(uint32_t red, uint32_t green, uint32_t blue){
    return 0xff000000 | (red << 16) | (green << 8) | blue;
}
constexpr uint32_t GRASS = rgb(110, 160, 60);
constexpr uint32_t WOOD = rgb(200, 160, 130);
constexpr uint32_t PANEL = rgb(20, 5, 0);
constexpr uint32_t AMBER = rgb(250, 180, 60);

//  All sizes are in pixels.
struct DrawnBoard{
    //  Digits, slashes, or "?" for something that is no digit.
    std::string text = "17/20";
    //  The top left corner of the text.
    double x = 700;
    double y = 300;
    //  A digit, and its lines that go up and to the side.
    double width = 20;
    double height = 60;
    double stroke = 5;
    double bar = 7;
    //  To the side for each pixel up.
    double lean = 0.1;
    double slash_lean = 0.4;
    //  Up for each pixel to the right: the board is seen at an angle.
    double slope = 0.1;
    //  From one lamp to the next, and what is dark between them. 0: they touch.
    double lamp = 0;
    double lamp_gap = 0;
    uint32_t lit = AMBER;

    //  From one digit to the next.
    double step() const{
        return width + (slash_lean - lean) * height / 2 + 8;
    }
};

//  The segments a to g of a digit, as they are on a clock. A 7 also has the
//  upper left one.
const char* segments_of(char digit){
    switch (digit){
    case '0': return "abcdef";
    case '1': return "bc";
    case '2': return "abdeg";
    case '3': return "abcdg";
    case '4': return "bcfg";
    case '5': return "acdfg";
    case '6': return "acdefg";
    case '7': return "abcf";
    case '8': return "abcdefg";
    case '9': return "abcdfg";
    default: return "abcdeg";
    }
}

//  Whether a place in a digit is lit, once it is set upright.
bool digit_lit(const DrawnBoard& board, char digit, double u, double v){
    if (u < 0 || u >= board.width || v < 0 || v >= board.height){
        return false;
    }
    const bool upper = v < board.height / 2;
    for (const char* segment = segments_of(digit); *segment != 0; segment++){
        bool lit = false;
        switch (*segment){
        case 'a': lit = v < board.bar; break;
        case 'b': lit = upper && u >= board.width - board.stroke; break;
        case 'c': lit = !upper && u >= board.width - board.stroke; break;
        case 'd': lit = v >= board.height - board.bar; break;
        case 'e': lit = !upper && u < board.stroke; break;
        case 'f': lit = upper && u < board.stroke; break;
        case 'g': lit = std::abs(v - board.height / 2) < board.bar / 2; break;
        default: break;
        }
        if (lit){
            return true;
        }
    }
    return false;
}

void draw(ImageRGB32& frame, const DrawnBoard& board){
    const double length = board.step() * (double)board.text.size();
    //  The panel around the text, and the wood around the panel.
    const double panel = board.height / 4;
    const double wood = board.height / 2;
    auto within = [&](double u, double v, double margin){
        return -margin <= u && u < length + margin && -margin <= v && v < board.height + margin;
    };
    for (size_t row = 0; row < frame.height(); row++){
        for (size_t column = 0; column < frame.width(); column++){
            const double u = (double)column - board.x;
            const double v = (double)row - board.y + board.slope * u;
            if (!within(u, v, wood)){
                continue;
            }
            uint32_t color = within(u, v, panel) ? PANEL : WOOD;
            //  The rows of lamps lean like the digits.
            const double upright = u - board.lean * (board.height / 2 - v);
            const bool between_lamps = board.lamp > 0 && (
                std::fmod(upright + 10 * board.lamp, board.lamp) < board.lamp_gap ||
                std::fmod(v + 10 * board.lamp, board.lamp) < board.lamp_gap
            );
            for (size_t c = 0; c < board.text.size() && !between_lamps; c++){
                const bool slash = board.text[c] == '/';
                const double x = u - (double)c * board.step()
                    - (slash ? board.slash_lean : board.lean) * (board.height / 2 - v);
                const bool lit = slash
                    ? 0 <= v && v < board.height && std::abs(x - board.width / 2) < board.stroke / 2
                    : digit_lit(board, board.text[c], x, v);
                if (lit){
                    color = board.lit;
                }
            }
            frame.pixel(column, row) = color;
        }
    }
}
ImageRGB32 drawn(const std::vector<DrawnBoard>& boards){
    ImageRGB32 frame(1920, 1080);
    frame.fill(GRASS);
    for (const DrawnBoard& board : boards){
        draw(frame, board);
    }
    return frame;
}

UnitTestResult check_counts(CancellableScope&){
    for (size_t herded = 0; herded <= 20; herded++){
        const std::string text = std::format("{:02}/20", herded);
        const std::string read = count_text(read_wooloo_board(drawn({{.text = text}})));
        if (read != text){
            return std::format("{} is read as {}", text, read);
        }
    }
    return true;
}

struct DrawnCase{
    const char* name;
    std::vector<DrawnBoard> boards;
    const char* expected;
};

const std::vector<DrawnCase>& drawn_cases(){
    static const std::vector<DrawnCase> cases{
        {"no board", {}, "none"},
        {"far away", {{.text = "03/20", .width = 10, .height = 30, .stroke = 2, .bar = 3}}, "03/20"},
        {"too far away", {{.text = "03/20", .width = 5, .height = 11, .stroke = 1, .bar = 1}}, "none"},
        {"upright", {{.lean = 0, .slash_lean = 0.3, .slope = 0}}, "17/20"},
        {"leans to the left", {{.lean = -0.2, .slash_lean = 0.1}}, "17/20"},
        //  Every digit is as narrow as a 1 there.
        {"from the side", {{.text = "03/20", .width = 14, .height = 80, .stroke = 4, .bar = 9}}, "03/20"},
        {"from the side, with a 1", {{.text = "18/20", .width = 14, .height = 80, .stroke = 4, .bar = 9}}, "18/20"},
        {
            "lamps with 2 pixels between them",
            {{.text = "16/20", .width = 30, .height = 96, .stroke = 6, .bar = 12, .lamp = 6, .lamp_gap = 2}}, "16/20"
        },
        {
            "lamps with 7 pixels between them",
            {{.text = "16/20", .width = 60, .height = 180, .stroke = 20, .bar = 30, .lamp = 10, .lamp_gap = 7}}, "16/20"
        },
        {
            "lamps with 9 pixels between them",
            {{.text = "16/20", .width = 60, .height = 180, .stroke = 20, .bar = 30, .lamp = 12, .lamp_gap = 9}}, "none"
        },

        {"another total", {{.text = "17/21"}}, "none"},
        {"more than the total", {{.text = "21/20"}}, "none"},
        {"a digit is missing", {{.text = "7/20"}}, "none"},
        {"a digit too many", {{.text = "117/20"}}, "none"},
        {"no digit", {{.text = "1?/20"}}, "none"},
        {"no slash", {{.text = "17120"}}, "none"},
        {"a slash that leans like the digits", {{.slash_lean = 0.12}}, "none"},
        {"nothing on it", {{.text = "     ", .lit = PANEL}}, "none"},
        {"too dim", {{.lit = rgb(60, 50, 20)}}, "none"},
        {"cut off at the top", {{.y = -10, .slope = 0}}, "none"},
        {"cut off at the left", {{.x = -17}}, "none"},
        {"cut off at the right", {{.x = 1760}}, "none"},
        {"cut off at the bottom", {{.y = 1040, .slope = 0}}, "none"},

        {"two that agree", {{.x = 300}, {.x = 1100, .y = 600}}, "17/20"},
        {"two that do not", {{.x = 300}, {.text = "16/20", .x = 1100, .y = 600}}, "none"},
        {"another one that cannot be read", {{.x = 300}, {.text = "1?/20", .x = 1100, .y = 600}}, "17/20"},
    };
    return cases;
}

UnitTestResult check_drawn(CancellableScope&){
    std::string wrong;
    for (const DrawnCase& test : drawn_cases()){
        const std::string read = count_text(read_wooloo_board(drawn(test.boards)));
        if (read != test.expected){
            wrong += std::format("{}: expected {}, got {}\n", test.name, test.expected, read);
        }
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}

UnitTestResult check_frame_sizes(CancellableScope&){
    if (read_wooloo_board(ImageRGB32())){
        return "read a count without a frame";
    }
    const ImageRGB32 frame = drawn({{.text = "16/20", .width = 32, .height = 96, .stroke = 8, .bar = 11}});
    struct Size{ size_t width; size_t height; };
    for (const Size& size : {Size{640, 360}, Size{1280, 720}, Size{2560, 1440}, Size{3840, 2160}}){
        const std::string read = count_text(read_wooloo_board(frame.scale_to(size.width, size.height)));
        if (read != "16/20"){
            return std::format("{} x {}: got {}", size.width, size.height, read);
        }
    }
    return true;
}


//
//  dayfine's frames
//

UnitTestResult no_frames(){
    return UnitTestResult(UnitTestResult::SKIPPED, "dayfine's frames are not in CommandLineTests");
}

const std::map<std::string, std::string>& board_frames(){
    static const std::map<std::string, std::string> expected{
        {"count-00", "00/20"},
        {"count-16", "16/20"},
        {"cut-at-top", "none"},
        {"east-00", "00/20"},
        {"far-south", "17/20"},
        {"far", "17/20"},
        {"none-east-of-mat", "none"},
        //  Every digit is narrow there: once these were read as 1 and 11.
        {"slant-03-far", "03/20"},
        {"slant-03-mid", "03/20"},
        {"slant-03-near", "03/20"},
    };
    return expected;
}

UnitTestResult check_frames(CancellableScope&){
    const std::optional<std::string> folder = frames_folder("board");
    if (!folder){
        return no_frames();
    }
    std::string wrong;
    for (const auto& [name, count] : board_frames()){
        const ImageRGB32 frame = load_test_image(*folder + name + ".jpg");
        if (!frame){
            return name + ".jpg cannot be read";
        }
        const std::string read = count_text(read_wooloo_board(frame));
        if (read != count){
            wrong += std::format("{}: expected {}, got {}\n", name, count, read);
        }
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


//  The colors of other capture cards.
struct ColorShift{
    std::string name;
    //  Of red, green and blue.
    std::array<std::function<double(double value)>, 3> shift;
};

std::vector<ColorShift> color_shifts(){
    auto all = [](std::function<double(double)> shift){
        return std::array<std::function<double(double)>, 3>{shift, shift, shift};
    };
    std::vector<ColorShift> ret{
        {"x0.9", all([](double value){ return value * 0.9; })},
        {"x1.1", all([](double value){ return value * 1.1; })},
        {"closer to grey", all([](double value){ return value + 0.1 * (128 - value); })},
        {"+12", all([](double value){ return value + 12; })},
        {"-12", all([](double value){ return value - 12; })},
    };
    const char* const channels[] = {"red", "green", "blue"};
    for (size_t c = 0; c < 3; c++){
        for (const int change : {12, -12}){
            ColorShift& shift = ret.emplace_back(ColorShift{
                std::format("{} {:+}", channels[c], change), all([](double value){ return value; })
            });
            shift.shift[c] = [change](double value){ return value + change; };
        }
    }
    return ret;
}

ImageRGB32 shifted(const ImageViewRGB32& frame, const ColorShift& shift){
    std::array<std::array<uint32_t, 256>, 3> table{};
    for (size_t c = 0; c < 3; c++){
        for (size_t value = 0; value < 256; value++){
            table[c][value] = (uint32_t)std::clamp(std::round(shift.shift[c]((double)value)), 0., 255.);
        }
    }
    ImageRGB32 ret(frame.width(), frame.height());
    for (size_t y = 0; y < frame.height(); y++){
        for (size_t x = 0; x < frame.width(); x++){
            const uint32_t pixel = frame.pixel(x, y);
            ret.pixel(x, y) = rgb(
                table[0][(pixel >> 16) & 0xff], table[1][(pixel >> 8) & 0xff], table[2][pixel & 0xff]
            );
        }
    }
    return ret;
}

UnitTestResult check_shifted_frames(CancellableScope& scope){
    const std::optional<std::string> folder = frames_folder("board");
    if (!folder){
        return no_frames();
    }
    const std::vector<ColorShift> shifts = color_shifts();
    std::string wrong;
    for (const auto& [name, count] : board_frames()){
        const ImageRGB32 frame(UNIT_TEST_RESOURCE_PATH() + *folder + name + ".jpg");
        if (!frame){
            return name + ".jpg cannot be read";
        }
        for (const ColorShift& shift : shifts){
            scope.throw_if_cancelled();
            const std::string read = count_text(read_wooloo_board(shifted(frame, shift)));
            if (read != count){
                wrong += std::format("{}, {}: expected {}, got {}\n", name, shift.name, count, read);
            }
        }
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}

UnitTestResult check_other_frames(CancellableScope& scope){
    //  The board shows on more of them, but it is cut off, covered or too far
    //  away there.
    const std::map<std::string, std::string> boards{
        {"wooloo/flock-left-edge", "00/20"},
        {"wooloo/mat-16-board-far", "16/20"},
        {"pens/cutscene-bales-low-angle", "20/20"},
    };
    //  Read in the colors of some capture cards and not in those of others.
    const std::map<std::string, std::string> hard_boards{
        {"pens/walking-north-to-mat", "00/20"},
    };
    std::string wrong;
    size_t frames = 0;
    size_t read_boards = 0;
    for (const char* scene : {"wooloo", "pens", "menus", "cup_lane", "area_banner", "y_comm"}){
        const std::optional<std::string> folder = frames_folder(scene);
        if (!folder){
            return no_frames();
        }
        for (const std::string& file : files_in(*folder)){
            scope.throw_if_cancelled();
            const ImageRGB32 frame = load_test_image(*folder + file);
            if (!frame){
                continue;
            }
            frames++;
            const std::string name = std::string(scene) + "/" + file.substr(0, file.rfind('.'));
            const auto board = boards.find(name);
            const std::string expected = board == boards.end() ? "none" : board->second;
            const std::string read = count_text(read_wooloo_board(frame));
            const auto hard = hard_boards.find(name);
            if (read != expected && (hard == hard_boards.end() || read != hard->second)){
                wrong += std::format("{}: expected {}, got {}\n", name, expected, read);
            }
            read_boards += board == boards.end() ? 0 : 1;
        }
    }
    if (frames < 100 || read_boards != boards.size()){
        return std::format("only {} frames, {} with a board", frames, read_boards);
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


}   //  namespace


void add_tests_AutoStoryWoolooBoard(UnitTestDatabase& database){
    database.add<Test>("Wooloo board: every count", check_counts);
    database.add<Test>("Wooloo board: drawn boards", check_drawn);
    database.add<Test>("Wooloo board: sizes of the frame", check_frame_sizes);
    database.add<Test>("Wooloo board: frames", check_frames);
    database.add<Test>("Wooloo board: frames in other colors", check_shifted_frames);
    database.add<Test>("Wooloo board: frames of other scenes", check_other_frames);
}



}
}
}
