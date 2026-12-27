/*  PokemonSwSh AutoStory: tests: a pen of Turffield's Gym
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
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "PokemonSwSh_AutoStoryImage.h"
#include "PokemonSwSh_AutoStoryWoolooScreens.h"
#include "PokemonSwSh_AutoStory_MadeUpGame.h"
#include "PokemonSwSh_AutoStory_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace StoryTests;
using StoryImage::Box;


namespace{


std::string text_of_wool(const StoryWool& wool){
    return std::format(
        "({:.1f}, {:.1f}) area {:.0f} radius {:.1f}{}{}",
        wool.x, wool.y, wool.area, wool.radius,
        wool.cut ? " cut" : "", wool.cut_below ? " below" : ""
    );
}
std::string text_of_look(const StoryPenLook& look){
    std::string ret = look.on_field ? "field" : "no field";
    ret += look.player ? std::format(", player ({:.1f}, {:.1f})", look.player->x, look.player->y) : ", no player";
    ret += std::format(", landed {}", look.landed);
    ret += look.bales ? ", bales" : "";
    ret += look.bales_far ? ", far bales" : "";
    ret += look.falling ? ", falling" : "";
    ret += look.mat_near ? ", mat near" : "";
    ret += look.mat_behind ? ", mat behind" : "";
    for (const StoryWool& wool : look.wool){
        ret += ", wool " + text_of_wool(wool);
    }
    return ret;
}


//
//  Drawn pens
//

constexpr uint32_t GRASS = 0xff5aa03c;
constexpr uint32_t WOOL = 0xffefe0e5;
constexpr uint32_t MAT = 0xff4b6bbe;
constexpr uint32_t BALES = 0xffb97a18;

struct Drawn{
    Box box;
    uint32_t color;
};

ImageRGB32 draw(const std::vector<Drawn>& shapes, size_t height = 1080){
    ImageRGB32 ret(height * 16 / 9, height);
    ret.fill(GRASS);
    const double scale = (double)height / 1080;
    auto edge = [&](int place){
        return (size_t)std::lround(place * scale);
    };
    for (const Drawn& shape : shapes){
        for (size_t y = edge(shape.box.y); y < edge(shape.box.y + shape.box.h); y++){
            for (size_t x = edge(shape.box.x); x < edge(shape.box.x + shape.box.w); x++){
                ret.pixel(x, y) = shape.color;
            }
        }
    }
    return ret;
}

struct DrawnPen{
    const char* name;
    std::vector<Drawn> shapes;
    const char* look;
};

//  The player where the camera keeps them.
const Drawn PLAYER{{940, 550, 40, 60}, WOOL};

std::vector<DrawnPen> drawn_pens(){
    return {
        {"grass", {}, "field, no player, landed 0"},
        {"the player", {PLAYER}, "field, player (960.0, 580.0), landed 0"},

        //  A Wooloo is 55 wide in row 280.
        {"wool", {{{600, 267, 36, 26}, WOOL}}, "field, no player, landed 0, wool (618.0, 280.0) area 936 radius 18.0"},
        {"wool, too narrow", {{{600, 267, 35, 26}, WOOL}}, "field, no player, landed 0"},
        {"wool, too low", {{{600, 268, 36, 24}, WOOL}}, "field, no player, landed 0"},
        {
            "the darkest wool",
            {PLAYER, {{600, 267, 36, 26}, 0xffb1a7a7}},
            "field, player (960.0, 580.0), landed 0, wool (618.0, 280.0) area 936 radius 18.0"
        },
        {"too red for wool", {PLAYER, {{600, 267, 36, 26}, 0xffffa6a7}}, "field, player (960.0, 580.0), landed 0"},
        {"too grey for wool", {PLAYER, {{600, 267, 36, 26}, 0xffb0a7a7}}, "field, player (960.0, 580.0), landed 0"},
        {
            "the darkest wool with a dark card",
            {{PLAYER.box, 0xffd2c8cd}, {{600, 267, 36, 26}, 0xffa09696}},
            "field, player (960.0, 580.0), landed 0, wool (618.0, 280.0) area 936 radius 18.0"
        },
        {
            "too red for wool with a dark card",
            {{PLAYER.box, 0xffd2c8cd}, {{600, 267, 36, 26}, 0xffff9596}},
            "field, player (960.0, 580.0), landed 0"
        },
        {"wool in the top strip", {{{600, 10, 60, 40}, WOOL}}, "field, no player, landed 0"},

        //  87 wide in row 600, but more of it has to show beside the player.
        {"wool beside the player", {{{300, 570, 74, 60}, WOOL}}, "field, no player, landed 0, wool (337.0, 600.0) area 4440 radius 37.0"},
        {"too narrow beside the player", {{{300, 570, 73, 60}, WOOL}}, "field, player (336.5, 600.0), landed 0"},
        {"the player's first row", {{{300, 509, 60, 42}, WOOL}}, "field, player (330.0, 530.0), landed 0"},
        {"above the player's rows", {{{300, 508, 60, 42}, WOOL}}, "field, no player, landed 0, wool (330.0, 529.0) area 2520 radius 30.0"},
        {"the player's last row", {{{300, 619, 60, 42}, WOOL}}, "field, player (330.0, 640.0), landed 0"},
        {"below the player's rows", {{{300, 620, 60, 42}, WOOL}}, "field, no player, landed 0, wool (330.0, 641.0) area 2520 radius 30.0"},
        {
            "the bucket is not the player",
            {{{328, 942, 74, 40}, WOOL}, PLAYER},
            "field, player (960.0, 580.0), landed 0"
        },

        {
            "a flock with gaps",
            {{{600, 200, 300, 40}, WOOL}, {{600, 240, 40, 160}, WOOL}},
            "field, no player, landed 0, wool (750.0, 300.0) area 18400 radius 150.0"
        },
        {
            "a picture as thin as that flock",
            {{{600, 200, 105, 14}, WOOL}, {{600, 214, 14, 56}, WOOL}},
            "field, no player, landed 0"
        },

        {"cut at the left", {{{1, 400, 20, 60}, WOOL}}, "field, no player, landed 0, wool (11.0, 430.0) area 1200 radius 30.0 cut"},
        {"as narrow, and not cut", {{{2, 400, 20, 60}, WOOL}}, "field, no player, landed 0"},
        {"cut at the right", {{{1899, 400, 20, 60}, WOOL}}, "field, no player, landed 0, wool (1909.0, 430.0) area 1200 radius 30.0 cut"},
        {"as narrow at the right", {{{1898, 400, 20, 60}, WOOL}}, "field, no player, landed 0"},
        {"cut below", {{{800, 1059, 100, 20}, WOOL}}, "field, no player, landed 0, wool (850.0, 1069.0) area 2000 radius 50.0 cut below"},
        {"as low, and not cut", {{{800, 1058, 100, 20}, WOOL}}, "field, no player, landed 0"},
        {"cut at a corner", {{{0, 980, 90, 100}, WOOL}}, "field, no player, landed 0, wool (45.0, 1030.0) area 9000 radius 50.0 cut"},

        {
            "from the top to the bottom",
            {{{300, 200, 60, 200}, WOOL}, {{600, 220, 60, 60}, WOOL}},
            "field, no player, landed 0, wool (630.0, 250.0) area 3600 radius 30.0, wool (330.0, 300.0) area 12000 radius 100.0"
        },
        {
            "the player is near the middle",
            {{{680, 560, 40, 40}, WOOL}, {{1040, 570, 40, 40}, WOOL}, {{1400, 550, 40, 40}, WOOL}},
            "field, player (1060.0, 590.0), landed 0"
        },
        {
            "as near on both sides",
            {{{840, 560, 40, 40}, WOOL}, {{1040, 550, 40, 40}, WOOL}},
            "field, player (1060.0, 570.0), landed 0"
        },

        {
            "level with the mat, on it and beside it",
            {
                PLAYER, {{800, 300, 300, 100}, MAT},
                {{820, 330, 60, 40}, WOOL}, {{1400, 380, 60, 40}, WOOL}, {{400, 381, 60, 40}, WOOL},
            },
            "field, player (960.0, 580.0), landed 2, mat near, wool (430.0, 401.0) area 2400 radius 30.0"
        },
        {
            "a mat that is near",
            {PLAYER, {{800, 250, 300, 100}, MAT}},
            "field, player (960.0, 580.0), landed 0, mat near"
        },
        {
            "a mat that is far",
            {PLAYER, {{800, 249, 300, 100}, MAT}, {{1400, 200, 60, 40}, WOOL}},
            "field, player (960.0, 580.0), landed 1"
        },
        {
            "the last pen's mat",
            {PLAYER, {{800, 700, 300, 100}, MAT}, {{400, 730, 80, 60}, WOOL}},
            "field, player (960.0, 580.0), landed 0, mat behind, wool (440.0, 760.0) area 4800 radius 40.0"
        },
        {"too little blue for a mat", {{{800, 700, 50, 69}, MAT}}, "field, no player, landed 0"},
        {"enough blue for a mat", {{{800, 700, 50, 70}, MAT}}, "field, no player, landed 0, mat behind"},
        {
            //  Its picture has blue inside, which ends north of the player.
            "on the last pen's mat",
            {
                {{600, 500, 700, 250}, MAT}, {{820, 510, 120, 50}, WOOL}, {{830, 515, 100, 40}, MAT},
                {{960, 560, 40, 60}, WOOL}, {{1400, 430, 60, 40}, WOOL},
            },
            "field, player (980.0, 590.0), landed 0, mat near, wool (1430.0, 450.0) area 2400 radius 30.0"
        },
        {
            "a mat north of a player who is not found",
            {{{800, 474, 300, 100}, MAT}, {{1400, 300, 60, 40}, WOOL}},
            "field, no player, landed 1, mat near"
        },
        {
            "a mat under a player who is not found",
            {{{800, 475, 300, 100}, MAT}, {{1400, 300, 60, 40}, WOOL}},
            "field, no player, landed 0, mat near, wool (1430.0, 320.0) area 2400 radius 30.0"
        },
        {"a mat's top at that player", {{{800, 575, 300, 100}, MAT}}, "field, no player, landed 0"},
        {"a mat south of that player", {{{800, 576, 300, 100}, MAT}}, "field, no player, landed 0, mat behind"},

        {"bales", {PLAYER, {{300, 200, 100, 80}, BALES}}, "field, player (960.0, 580.0), landed 0, bales"},
        {"too small for bales", {{{300, 200, 100, 79}, BALES}}, "field, no player, landed 0"},
        {"dirt", {{{300, 200, 400, 300}, 0xffd4aa50}}, "field, no player, landed 0"},
        {"dirt in the sun", {{{300, 200, 400, 300}, 0xfffa9200}}, "field, no player, landed 0"},
        {"dirt in the shade", {{{300, 200, 400, 300}, 0xff966e3c}}, "field, no player, landed 0"},
        {"orange near the player", {{{300, 760, 400, 200}, BALES}}, "field, no player, landed 0"},
        {"far bales", {{{300, 0, 100, 40}, BALES}}, "field, no player, landed 0, far bales"},
        {"the next pen's bales", {{{300, 0, 100, 39}, BALES}}, "field, no player, landed 0"},
        {"bales at the edge of the strip", {{{300, 0, 200, 100}, BALES}}, "field, no player, landed 0, bales, far bales"},
        {"high bales that fall", {{{300, 200, 300, 381}, BALES}}, "field, no player, landed 0, bales, falling"},
        {"bales that are not that high", {{{300, 200, 300, 380}, BALES}}, "field, no player, landed 0, bales"},
        {"wide bales that fall", {{{300, 60, 624, 200}, BALES}}, "field, no player, landed 0, bales, falling"},
        {"bales that are not that wide", {{{300, 60, 623, 200}, BALES}}, "field, no player, landed 0, bales"},
        {"the fewest bales that fall", {{{300, 100, 640, 118}, BALES}}, "field, no player, landed 0, bales, falling"},
        {"too few bales that fall", {{{300, 100, 640, 117}, BALES}}, "field, no player, landed 0, bales"},
        {"bales that stand behind the mat", {{{540, 208, 835, 267}, BALES}}, "field, no player, landed 0, bales"},
        {
            "bales behind the player",
            {PLAYER, {{300, 200, 300, 381}, BALES}},
            "field, player (960.0, 580.0), landed 0, bales"
        },
        {
            "bales that fall behind a text",
            {{{300, 200, 300, 381}, BALES}, {{400, 1010, 1100, 60}, 0xff303030}},
            "no field, no player, landed 0, bales, falling"
        },
    };
}

UnitTestResult check_drawn_pens(CancellableScope&){
    std::string wrong;
    for (const DrawnPen& pen : drawn_pens()){
        const std::string look = text_of_look(read_story_pen(draw(pen.shapes)));
        if (look != pen.look){
            wrong += std::format("{}: {}\n", pen.name, look);
        }
    }
    const std::string nothing = text_of_look(read_story_pen(ImageRGB32()));
    if (nothing != "no field, no player, landed 0"){
        wrong += "no frame: " + nothing + "\n";
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}

//  The same places and sizes from a frame of another size.
UnitTestResult check_frame_sizes(CancellableScope&){
    const std::vector<Drawn> pen{
        PLAYER, {{810, 300, 300, 102}, MAT}, {{1500, 330, 60, 60}, WOOL},
        {{300, 420, 90, 60}, WOOL}, {{0, 660, 60, 90}, WOOL},
        {{600, 0, 600, 120}, BALES}, {{900, 900, 300, 60}, MAT},
    };
    const std::string expected =
        "field, player (960.0, 580.5), landed 1, bales, far bales, mat near, mat behind, "
        "wool (345.0, 450.0) area 5400 radius 45.0, wool (30.0, 705.0) area 5400 radius 45.0 cut";
    std::string wrong;
    for (const size_t height : std::array<size_t, 4>{360, 720, 1080, 2160}){
        StoryPenLook look = read_story_pen(draw(pen, height));
        //  Its edges are not at whole pixels of every size.
        if (look.player && std::abs(look.player->x - 960) <= 1.5 && std::abs(look.player->y - 580.5) <= 1.5){
            look.player = StoryPoint{960, 580.5};
        }
        if (text_of_look(look) != expected){
            wrong += std::format("{}: {}\n", height, text_of_look(look));
        }
    }
    //  243 pixels of 1920 x 1080 are too few. Of the 640 x 360 it is drawn in, 27
    //  are enough: the limit is 27.8.
    const std::vector<Drawn> shirt{{{954, 561, 9, 27}, WOOL}};
    if (read_story_pen(draw(shirt)).player || !read_story_pen(draw(shirt, 360)).player){
        wrong += "the smallest shirt\n";
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


//
//  dayfine's frames
//

struct PenFrame{
    //  The Wooloo were counted by eye. Those that touch are one, and parts of the
    //  board count too.
    size_t wool = 0;
    size_t landed = 0;
    std::optional<StoryPoint> player = std::nullopt;
    //  A player who shows too little white in this frame. With other capture cards
    //  it can be enough.
    std::optional<StoryPoint> unclear_player = std::nullopt;
    bool bales = false;
    bool bales_far = false;
    bool falling = false;
    bool mat_near = false;
    bool mat_behind = false;
};

//  The player stands on the mat in the two frames in which nothing has landed
//  although 16 Wooloo lie on it.
const std::map<std::string, PenFrame>& wooloo_frames(){
    static const std::map<std::string, PenFrame> frames{
        {"flock-at-mat",        {.wool = 1, .player = StoryPoint{888, 576}, .bales = true, .mat_near = true}},
        {"flock-left-edge",     {.wool = 2, .landed = 1, .player = StoryPoint{954, 565}, .bales = true}},
        {"flock-start",         {.wool = 12, .player = StoryPoint{960, 576}, .bales_far = true}},
        {"mat-16-board-far",    {.landed = 2, .player = StoryPoint{954, 565}, .bales = true, .bales_far = true, .mat_near = true}},
        {"mat-16-board-near",   {.wool = 3, .player = StoryPoint{950, 576}, .bales = true, .bales_far = true, .mat_near = true}},
        {"mat-16-zoomed",       {.wool = 2, .player = StoryPoint{953, 569}, .bales = true, .bales_far = true, .mat_near = true}},
        {"mat-close-board-cut", {.player = StoryPoint{960, 576}, .bales = true, .bales_far = true, .mat_near = true}},
        {"on-mat-bales-down",   {.player = StoryPoint{956, 576}, .bales = true, .bales_far = true, .mat_near = true}},
        {"one-by-wall",         {.wool = 2, .player = StoryPoint{562, 571}, .bales_far = true}},
        {"south-wall-bucket",   {.player = StoryPoint{954, 560}}},
        {"walk-through-1",      {.wool = 10, .player = StoryPoint{961, 532}, .bales_far = true}},
        {"walk-through-2",      {.wool = 9, .player = StoryPoint{961, 543}, .bales = true, .bales_far = true}},
        {"walk-through-3",      {.wool = 8, .landed = 1, .player = StoryPoint{955, 577}, .bales = true, .bales_far = true}},
        {"walk-through-4",      {.wool = 4, .landed = 1, .player = StoryPoint{955, 576}, .bales = true, .bales_far = true}},
    };
    return frames;
}
//  In "cutscene-bales-low-angle" the bales that fall are not nearer than they can
//  be behind a mat. Its board says 20 of 20.
const std::map<std::string, PenFrame>& pens_frames(){
    static const std::map<std::string, PenFrame> frames{
        {"bales-far-from-west-wall", {.landed = 1, .player = StoryPoint{768, 597}, .bales = true}},
        {"bales-far",                {.wool = 1, .landed = 3, .player = StoryPoint{574, 576}, .bales = true, .bales_far = true}},
        {"bales-in-top-strip",       {.wool = 3, .player = StoryPoint{939, 592}, .bales_far = true}},
        {"bales-near-mat",           {.wool = 1, .landed = 2, .unclear_player = StoryPoint{830, 600}, .bales = true, .mat_near = true}},
        {"cutscene-arrow-board",     {.wool = 1, .bales = true, .falling = true, .mat_near = true}},
        {"cutscene-bales-low-angle", {.landed = 3, .bales = true, .mat_near = true}},
        {"cutscene-bales-over-mat",  {.wool = 1, .bales = true, .falling = true, .mat_near = true}},
        {"lane-bright-dirt",         {.unclear_player = StoryPoint{1146, 600}}},
        {"next-pen-dirt",            {.wool = 2, .player = StoryPoint{950, 544}}},
        {"pen-done-at-mat",          {.wool = 1, .landed = 4, .player = StoryPoint{955, 567}, .mat_near = true}},
        {"pen-done-beside-mat",      {.wool = 4, .player = StoryPoint{961, 562}, .mat_near = true}},
        {"previous-mat-below",       {.player = StoryPoint{951, 580}, .mat_behind = true}},
        {"start-on-previous-mat",    {.wool = 4, .player = StoryPoint{1041, 606}, .mat_near = true}},
        {"walking-north-near-mat",   {.wool = 1, .player = StoryPoint{1000, 571}, .bales = true}},
        {"walking-north-to-mat",     {.wool = 1, .landed = 1, .player = StoryPoint{996, 576}, .bales = true, .bales_far = true}},
    };
    return frames;
}

//  White things that are not wool, besides the player: the bucket, the pictures
//  on the mat, and the board's Wooloo from nearby.
const std::map<std::string, std::vector<StoryPoint>>& not_wool(){
    static const std::map<std::string, std::vector<StoryPoint>> points{
        {"flock-start",         {{365, 978}}},
        {"south-wall-bucket",   {{1107, 804}}},
        {"mat-close-board-cut", {{740, 458}, {958, 458}, {1175, 458}}},
        {"on-mat-bales-down",   {{238, 596}, {508, 596}, {777, 596}}},
        {"flock-at-mat",        {{1090, 243}}},
    };
    return points;
}
//  Other things that may be read as wool: the board's Wooloo from afar, its light
//  wood, flowers beside the pen and the Gym's logo. They come and go with the
//  colors.
const std::map<std::string, std::vector<StoryPoint>>& scenery(){
    static const std::map<std::string, std::vector<StoryPoint>> points{
        {"flock-left-edge",     {{542, 96}}},
        {"flock-at-mat",        {{1203, 154}, {1064, 354}}},
        {"mat-close-board-cut", {{276, 310}}},
        {"mat-16-board-far",    {{632, 302}, {856, 185}}},
        {"mat-16-board-near",   {{156, 919}, {34, 929}, {758, 463}}},
        {"mat-16-zoomed",       {{687, 675}}},
        {"walk-through-3",      {{601, 67}}},
        {"walk-through-4",      {{601, 67}}},
        {"cutscene-arrow-board",    {{831, 183}, {1235, 378}}},
        {"pen-done-at-mat",         {{1690, 876}}},
        {"pen-done-beside-mat",     {{1435, 312}}},
        {"start-on-previous-mat",   {{106, 297}, {64, 307}, {1713, 357}, {106, 372}}},
    };
    return points;
}

bool covers(const StoryWool& wool, const StoryPoint& point){
    return std::hypot(point.x - wool.x, point.y - wool.y) <= wool.radius;
}
bool any_covers(const std::vector<StoryWool>& wool, const StoryPoint& point){
    return std::any_of(wool.begin(), wool.end(), [&](const StoryWool& one){ return covers(one, point); });
}

//  The shirt or the legs.
bool player_is_near(const std::optional<StoryPoint>& player, const StoryPoint& expected){
    return player && std::hypot(player->x - expected.x, player->y - expected.y) <= 40;
}

//  What of the white things in the frame is read as wool.
std::string false_wool(const std::string& name, const std::vector<StoryWool>& wool, const StoryPoint& player){
    std::vector<StoryPoint> points{player};
    const auto more = not_wool().find(name);
    if (more != not_wool().end()){
        points.insert(points.end(), more->second.begin(), more->second.end());
    }
    std::string ret;
    for (const StoryPoint& point : points){
        if (any_covers(wool, point)){
            ret += std::format("{}: ({:.0f}, {:.0f}) is not wool\n", name, point.x, point.y);
        }
    }
    return ret;
}

//  How another capture card may show the colors.
struct Shift{
    const char* name;
    double factor;
    std::array<double, 3> plus;
};
const std::vector<Shift>& shifts(){
    static const std::vector<Shift> ret{
        {"darker",      0.9, {0, 0, 0}},
        {"brighter",    1.1, {0, 0, 0}},
        {"greyer",      0.9, {12.8, 12.8, 12.8}},
        {"more red",    1, {12, 0, 0}},
        {"less red",    1, {-12, 0, 0}},
        {"more green",  1, {0, 12, 0}},
        {"less green",  1, {0, -12, 0}},
        {"more blue",   1, {0, 0, 12}},
        {"less blue",   1, {0, 0, -12}},
    };
    return ret;
}
ImageRGB32 shifted(const ImageRGB32& frame, const Shift& shift){
    std::array<std::array<uint32_t, 256>, 3> table;
    for (size_t channel = 0; channel < 3; channel++){
        for (size_t value = 0; value < 256; value++){
            const double wanted = (double)value * shift.factor + shift.plus[channel];
            table[channel][value] = (uint32_t)std::lround(std::clamp(wanted, 0., 255.));
        }
    }
    ImageRGB32 ret(frame.width(), frame.height());
    for (size_t y = 0; y < frame.height(); y++){
        for (size_t x = 0; x < frame.width(); x++){
            const Color pixel(frame.pixel(x, y));
            ret.pixel(x, y) = 0xff000000
                | table[0][pixel.red()] << 16
                | table[1][pixel.green()] << 8
                | table[2][pixel.blue()];
        }
    }
    return ret;
}

std::vector<StoryWool> without_scenery(const std::string& name, const std::vector<StoryWool>& wool){
    std::vector<StoryWool> ret = wool;
    const auto parts = scenery().find(name);
    if (parts != scenery().end()){
        for (const StoryPoint& part : parts->second){
            std::erase_if(ret, [&](const StoryWool& one){ return covers(one, part); });
        }
    }
    return ret;
}
//  Those of "wool" that touch nothing of "others". Wooloo that touch come apart
//  and get together as the colors change, so their places differ.
std::string alone(const std::vector<StoryWool>& wool, const std::vector<StoryWool>& others){
    std::string ret;
    for (const StoryWool& one : wool){
        const bool met = std::any_of(others.begin(), others.end(), [&](const StoryWool& other){
            return std::hypot(one.x - other.x, one.y - other.y) <= one.radius + other.radius;
        });
        if (!met){
            ret += " " + text_of_wool(one);
        }
    }
    return ret;
}

//  What has to be the same with every capture card. "clean" is the look at the
//  frame in its own colors.
std::string compare_looks(
    const std::string& name, const PenFrame& expected,
    const StoryPenLook& clean, const StoryPenLook& look
){
    std::string ret;
    const std::vector<StoryWool> clean_wool = without_scenery(name, clean.wool);
    const std::vector<StoryWool> wool = without_scenery(name, look.wool);
    const std::string lost = alone(clean_wool, wool);
    const std::string added = alone(wool, clean_wool);
    if (!lost.empty() || !added.empty()){
        ret += std::format("{}: lost{}, new{}\n", name, lost, added);
    }
    const std::optional<StoryPoint>& player = expected.player ? expected.player : expected.unclear_player;
    //  All that is level with the mat there is a part of the board.
    static const std::set<std::string> only_board{"mat-close-board-cut", "walk-through-3", "walk-through-4"};
    const bool unsure_landed = only_board.contains(name);
    //  Bales that show well may also reach into the top strip, or not.
    if (!look.on_field ||
        (!unsure_landed && (look.landed > 0) != (expected.landed > 0)) ||
        look.bales != expected.bales ||
        (!look.bales && look.bales_far != expected.bales_far) ||
        look.falling != expected.falling ||
        look.mat_near != expected.mat_near || look.mat_behind != expected.mat_behind ||
        (look.player || expected.player) != (player && player_is_near(look.player, *player))
    ){
        ret += name + ": " + text_of_look(look) + "\n";
    }
    if (player){
        ret += false_wool(name, wool, *player);
    }
    return ret;
}

UnitTestResult check_frames(const std::string& theme, const std::map<std::string, PenFrame>& frames){
    const std::optional<std::string> folder = frames_folder(theme);
    if (!folder){
        return UnitTestResult(UnitTestResult::SKIPPED, "dayfine's frames are not in CommandLineTests");
    }
    std::string wrong;
    for (const auto& [name, expected] : frames){
        const ImageRGB32 clean_frame(UNIT_TEST_RESOURCE_PATH() + *folder + name + ".jpg");
        const ImageRGB32 frame = load_test_image(*folder + name + ".jpg");
        if (!clean_frame || !frame){
            return name + ".jpg cannot be read";
        }
        const StoryPenLook clean = read_story_pen(clean_frame);
        if (clean.wool.size() != expected.wool || clean.landed != expected.landed ||
            clean.bales_far != expected.bales_far ||
            clean.player.has_value() != expected.player.has_value()
        ){
            wrong += name + ", its own colors: " + text_of_look(clean) + "\n";
        }
        if (!std::is_sorted(
            clean.wool.begin(), clean.wool.end(),
            [](const StoryWool& a, const StoryWool& b){ return a.y < b.y; }
        )){
            wrong += name + ": the wool is not from the top to the bottom\n";
        }
        wrong += compare_looks(name, expected, clean, clean);
        wrong += compare_looks(name, expected, clean, read_story_pen(frame));
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}
UnitTestResult check_wooloo_frames(CancellableScope&){
    return check_frames("wooloo", wooloo_frames());
}
UnitTestResult check_pens_frames(CancellableScope&){
    return check_frames("pens", pens_frames());
}

//  Two flocks at the left edge.
UnitTestResult check_cut_frame(CancellableScope&){
    const std::optional<std::string> folder = frames_folder("wooloo");
    if (!folder){
        return UnitTestResult(UnitTestResult::SKIPPED, "dayfine's frames are not in CommandLineTests");
    }
    const StoryPenLook left = read_story_pen(load_test_image(*folder + "flock-left-edge.jpg"));
    for (const StoryWool& wool : left.wool){
        if (!wool.cut || wool.cut_below){
            return "flock-left-edge: " + text_of_wool(wool);
        }
    }
    const StoryPenLook start = read_story_pen(load_test_image(*folder + "flock-start.jpg"));
    for (const StoryWool& wool : start.wool){
        if (wool.cut || wool.cut_below){
            return "flock-start: " + text_of_wool(wool);
        }
    }
    if (left.wool.empty() || start.wool.empty()){
        return text_of_look(left) + "\n" + text_of_look(start);
    }
    return true;
}

//  The same wool in every one of them.
UnitTestResult check_shifted_frames(CancellableScope& scope){
    const std::optional<std::string> folder = frames_folder("wooloo");
    if (!folder){
        return UnitTestResult(UnitTestResult::SKIPPED, "dayfine's frames are not in CommandLineTests");
    }
    std::string wrong;
    for (const auto& [name, expected] : wooloo_frames()){
        const ImageRGB32 frame(UNIT_TEST_RESOURCE_PATH() + *folder + name + ".jpg");
        if (!frame){
            return name + ".jpg cannot be read";
        }
        const StoryPenLook clean = read_story_pen(frame);
        for (const Shift& shift : shifts()){
            scope.throw_if_cancelled();
            const std::string differs =
                compare_looks(name, expected, clean, read_story_pen(shifted(frame, shift)));
            if (!differs.empty()){
                wrong += std::format("{}: {}", shift.name, differs);
            }
        }
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


//  A Wooloo in front of the player hides them. The bales that stand behind it do
//  not fall then.
UnitTestResult check_hidden_player(CancellableScope&){
    constexpr double WOOLOO_RADIUS = 60;
    size_t hidden = 0;
    std::string wrong;
    for (const char* theme : {"wooloo", "pens"}){
        const std::optional<std::string> folder = frames_folder(theme);
        if (!folder){
            return UnitTestResult(UnitTestResult::SKIPPED, "dayfine's frames are not in CommandLineTests");
        }
        for (const auto& [name, expected] : theme == std::string("wooloo") ? wooloo_frames() : pens_frames()){
            const std::optional<StoryPoint>& player = expected.player ? expected.player : expected.unclear_player;
            if (!player){
                continue;
            }
            ImageRGB32 frame = load_test_image(*folder + name + ".jpg");
            if (!frame){
                return name + ".jpg cannot be read";
            }
            const double scale = 1920. / (double)frame.width();
            for (size_t y = 0; y < frame.height(); y++){
                for (size_t x = 0; x < frame.width(); x++){
                    if (std::hypot((double)x * scale - player->x, (double)y * scale - player->y) <= WOOLOO_RADIUS){
                        frame.pixel(x, y) = WOOL;
                    }
                }
            }
            const StoryPenLook look = read_story_pen(frame);
            hidden += look.player ? 0 : 1;
            if (look.falling){
                wrong += name + ": " + text_of_look(look) + "\n";
            }
        }
    }
    //  In the other frames something white at the side is taken for the player.
    if (hidden < 20){
        wrong += std::format("the player is hidden in {} frames only", hidden);
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}

//  Bales that fall end a pen, so nothing else may look like it.
UnitTestResult check_other_scenes(CancellableScope&){
    //  These cover the field.
    const std::set<std::string> covered{
        "battle-menu",
        "door-iris-wipe",
        "uniform-number-dialog",
        "white-dialog",
        "not-battle-menu",
        "not-mission-cleared-dialog",
    };
    std::string wrong;
    size_t frames = 0;
    size_t covered_frames = 0;
    for (const char* theme : {"menus", "cup_lane", "area_banner", "y_comm", "board"}){
        const std::optional<std::string> folder = frames_folder(theme);
        if (!folder){
            return UnitTestResult(UnitTestResult::SKIPPED, "dayfine's frames are not in CommandLineTests");
        }
        for (const std::string& file : files_in(*folder)){
            const std::string name = file.substr(0, file.rfind('.'));
            const ImageRGB32 frame = load_test_image(*folder + file);
            if (!frame){
                continue;
            }
            frames++;
            const StoryPenLook look = read_story_pen(frame);
            if (look.falling){
                wrong += name + ": " + text_of_look(look) + "\n";
            }
            if (covered.contains(name)){
                covered_frames++;
                if (look.on_field){
                    wrong += name + " is not the field\n";
                }
            }
        }
    }
    if (frames < 90 || covered_frames != covered.size()){
        return std::format("only {} frames, {} without the field", frames, covered_frames);
    }
    return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
}


}   //  namespace


void add_tests_AutoStoryWoolooScreens(UnitTestDatabase& database){
    database.add<Test>("Wooloo: drawn pens", check_drawn_pens);
    database.add<Test>("Wooloo: sizes of the frame", check_frame_sizes);
    database.add<Test>("Wooloo: frames of the flock", check_wooloo_frames);
    database.add<Test>("Wooloo: frames of the pens", check_pens_frames);
    database.add<Test>("Wooloo: cut at the edge", check_cut_frame);
    database.add<Test>("Wooloo: other colors", check_shifted_frames);
    database.add<Test>("Wooloo: a hidden player", check_hidden_player);
    database.add<Test>("Wooloo: other scenes", check_other_scenes);
}



}
}
}
