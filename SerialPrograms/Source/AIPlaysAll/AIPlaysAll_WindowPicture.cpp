/*  AIPlaysAll Window Picture
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <format>
#include <functional>
#include <string>
#include <vector>
#include <opencv2/imgproc.hpp>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/VideoPipeline/Backends/VideoFrameBufferCache.h"
#include "AIPlaysAll_WindowPicture.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


QString window_title_key(const QString& title){
    QString key;
    key.reserve(title.size());
    for (const QChar c : title){
        if (!c.isDigit()){
            key += c.toLower();
        }
    }
    return key.simplified();
}

int find_window_title(const QStringList& titles, const QString& wanted){
    if (wanted.isEmpty()){
        return -1;
    }
    const int same = (int)titles.indexOf(wanted);
    if (same >= 0){
        return same;
    }
    const QString key = window_title_key(wanted);
    //  A title of only digits or a few signs says too little without them.
    if (std::none_of(key.begin(), key.end(), [](QChar c){ return c.isLetter(); })){
        return -1;
    }
    int found = -1;
    for (int c = 0; c < (int)titles.size(); c++){
        if (window_title_key(titles[c]) != key){
            continue;
        }
        if (found >= 0){
            return -1;
        }
        found = c;
    }
    return found;
}



namespace{

//  A pixel as it lies in memory (read as one little-endian number) to
//  0xffRRGGBB.
template <PixelBytes BYTES>
inline uint32_t to_rgb32(uint32_t pixel){
    if constexpr (BYTES == PixelBytes::BGRA){
        return 0xff000000 | pixel;
    }else if constexpr (BYTES == PixelBytes::RGBA){
        return 0xff000000 | ((pixel & 0xff) << 16) | (pixel & 0xff00) | ((pixel >> 16) & 0xff);
    }else if constexpr (BYTES == PixelBytes::ARGB){
        return 0xff000000 | ((pixel & 0xff00) << 8) | ((pixel >> 8) & 0xff00) | (pixel >> 24);
    }else{
        return 0xff000000 | (pixel >> 8);
    }
}
template <PixelBytes BYTES>
void convert_row(const uint8_t* from, uint32_t* to, size_t width){
    if (from == (const uint8_t*)to){
        //  In its own place (apart, so that the compiler can take several at once).
        for (size_t c = 0; c < width; c++){
            to[c] = to_rgb32<BYTES>(to[c]);
        }
        return;
    }
    for (size_t c = 0; c < width; c++){
        uint32_t pixel;
        std::memcpy(&pixel, from + 4 * c, 4);
        to[c] = to_rgb32<BYTES>(pixel);
    }
}

using ConvertRow = void (*)(const uint8_t* from, uint32_t* to, size_t width);
ConvertRow row_converter(PixelBytes bytes){
    switch (bytes){
    case PixelBytes::BGRA:  return convert_row<PixelBytes::BGRA>;
    case PixelBytes::RGBA:  return convert_row<PixelBytes::RGBA>;
    case PixelBytes::ARGB:  return convert_row<PixelBytes::ARGB>;
    case PixelBytes::ABGR:  return convert_row<PixelBytes::ABGR>;
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Unknown order of the bytes of a pixel.");
}

//  The part of "box" that lies inside a picture of this size.
PictureBox inside_picture(const PictureBox& box, int width, int height){
    const int min_x = std::clamp(box.x, 0, width);
    const int min_y = std::clamp(box.y, 0, height);
    const int max_x = std::clamp(box.x + box.width, min_x, width);
    const int max_y = std::clamp(box.y + box.height, min_y, height);
    return {min_x, min_y, max_x - min_x, max_y - min_y};
}

}


uint32_t RawPicture::pixel(int x, int y) const{
    uint32_t pixel;
    row_converter(bytes)(data + (size_t)y * bytes_per_row + (size_t)x * 4, &pixel, 1);
    return pixel;
}



bool is_16_9(int width, int height){
    if (width <= 0 || height <= 0){
        return false;
    }
    const double shape = (double)width * 9 / ((double)height * 16);
    return 0.985 <= shape && shape <= 1.015;
}
PictureBox middle_16_9(const PictureBox& box){
    if (box.empty()){
        return box;
    }
    PictureBox middle = box;
    if ((int64_t)box.width * 9 > (int64_t)box.height * 16){
        middle.width = std::max(1, (int)std::lround(box.height * 16 / 9.));
        middle.x += (box.width - middle.width) / 2;
    }else{
        middle.height = std::max(1, (int)std::lround(box.width * 9 / 16.));
        middle.y += (box.height - middle.height) / 2;
    }
    return middle;
}



namespace{

//  How many of the points of a grid of "columns" x "rows" in "box" are lighter
//  than "level" (the brightest of red, green and blue).
struct GridCount{
    size_t lighter = 0;
    size_t points = 0;
};
void count_lighter(
    GridCount& count, const RawPicture& picture, const PictureBox& box,
    int columns, int rows, int level
){
    if (box.empty()){
        return;
    }
    columns = std::min(columns, box.width);
    rows = std::min(rows, box.height);
    for (int r = 0; r < rows; r++){
        const int y = box.y + (int)(((int64_t)2 * r + 1) * box.height / (2 * rows));
        for (int c = 0; c < columns; c++){
            const int x = box.x + (int)(((int64_t)2 * c + 1) * box.width / (2 * columns));
            const uint32_t pixel = picture.pixel(x, y);
            const int brightest = (int)std::max({(pixel >> 16) & 0xff, (pixel >> 8) & 0xff, pixel & 0xff});
            if (brightest > level){
                count.lighter++;
            }
            count.points++;
        }
    }
}

}


std::optional<bool> BlackBars::has_bars(
    const RawPicture& picture, const PictureBox& window, const PictureBox& middle
){
    GridCount inside;
    count_lighter(inside, picture, middle, 48, 27, 48);
    if (inside.lighter * 50 < inside.points || inside.points == 0){
        //  (Nearly) nothing on it: a black screen between two pictures.
        return std::nullopt;
    }

    //  Not the pixels right next to the game: a picture that was made larger
    //  or smaller is a little soft at its edge.
    constexpr int SOFT_EDGE = 3;
    GridCount outside;
    if (middle.width < window.width){
        const int left = middle.x - window.x - SOFT_EDGE;
        const int right = window.x + window.width - (middle.x + middle.width) - SOFT_EDGE;
        count_lighter(outside, picture, {window.x, window.y, left, window.height}, 6, 48, 24);
        count_lighter(outside, picture, {window.x + window.width - right, window.y, right, window.height}, 6, 48, 24);
    }else{
        const int above = middle.y - window.y - SOFT_EDGE;
        const int below = window.y + window.height - (middle.y + middle.height) - SOFT_EDGE;
        count_lighter(outside, picture, {window.x, window.y, window.width, above}, 48, 6, 24);
        count_lighter(outside, picture, {window.x, window.y + window.height - below, window.width, below}, 48, 6, 24);
    }
    //  (The pointer of the mouse may be on a bar.)
    return outside.points > 0 && outside.lighter * 50 < outside.points;
}

PictureBox BlackBars::look(const RawPicture& picture, const PictureBox& window, WallClock now){
    if (window.empty() || is_16_9(window.width, window.height)){
        m_window = window;
        m_decided = false;
        m_bars = false;
        m_other_since.reset();
        return window;
    }
    if (window != m_window){
        //  Another size: look again.
        m_window = window;
        m_decided = false;
        m_bars = false;
        m_next_look = now;
        m_other_since.reset();
    }
    const PictureBox middle = middle_16_9(window);
    if (!m_decided || now >= m_next_look){
        m_next_look = now + LOOK_EVERY;
        const std::optional<bool> bars = has_bars(picture, window, middle);
        if (!bars){
            //  A black picture says nothing.
        }else if (!m_decided){
            m_decided = true;
            m_bars = *bars;
        }else if (*bars == m_bars){
            m_other_since.reset();
        }else if (!m_other_since){
            m_other_since = now;
        }else if (now - *m_other_since >= (*bars ? BARS_AFTER : NO_BARS_AFTER)){
            m_bars = *bars;
            m_other_since.reset();
        }
    }
    return m_bars ? middle : window;
}



void StillWindow::want_picture(){
    m_wanted = true;
    m_next.reset();
}
void StillWindow::picture_came(int width, int height){
    m_wanted = false;
    m_width = width;
    m_height = height;
}
bool StillWindow::look(int width, int height, WallClock now){
    const bool known = width > 0 && height > 0;
    if (!m_wanted && (!known || (width == m_width && height == m_height))){
        m_next.reset();
        return false;
    }
    if (!m_next || width != m_asked_width || height != m_asked_height){
        //  A window that moves gives its picture by itself: wait for that first.
        m_asked_width = width;
        m_asked_height = height;
        m_asked = 0;
        m_next = now + ASK_EVERY;
        return false;
    }
    if (now < *m_next || (!m_wanted && m_asked >= ASK_TIMES)){
        return false;
    }
    m_asked++;
    m_next = now + (m_asked < ASK_TIMES ? ASK_EVERY : ASK_LATER);
    return true;
}



PictureBox place_on_canvas(const PictureBox& part, int canvas_width, int canvas_height){
    PictureBox to{0, 0, canvas_width, canvas_height};
    if (part.empty()){
        return to;
    }
    const double shape = (double)part.width * canvas_height / ((double)part.height * canvas_width);
    if (shape < 0.985){
        to.width = std::max(1, (int)std::lround((double)part.width * canvas_height / part.height));
        to.x = (canvas_width - to.width) / 2;
    }else if (shape > 1.015){
        to.height = std::max(1, (int)std::lround((double)part.height * canvas_width / part.width));
        to.y = (canvas_height - to.height) / 2;
    }
    return to;
}

ImageRGB32 put_on_canvas(
    const RawPicture& picture, const PictureBox& part,
    size_t canvas_width, size_t canvas_height
){
    //  In the memory of an earlier picture: 8 MB of new memory for each of the
    //  60 pictures a second takes longer than the picture itself.
    ImageRGB32 canvas = VideoFrameBufferCache::instance().make(Resolution(canvas_width, canvas_height));
    const PictureBox box = inside_picture(part, picture.width, picture.height);
    if (picture.data == nullptr || box.empty()){
        canvas.fill(0xff000000);
        return canvas;
    }

    //  Where it goes.
    const int canvas_w = (int)canvas_width;
    const int canvas_h = (int)canvas_height;
    const PictureBox to = place_on_canvas(box, canvas_w, canvas_h);
    if (to.width < canvas_w || to.height < canvas_h){
        canvas.fill(0xff000000);
    }

    const ConvertRow convert = row_converter(picture.bytes);
    const uint8_t* from = picture.data + (size_t)box.y * picture.bytes_per_row + (size_t)box.x * 4;
    size_t from_bytes_per_row = picture.bytes_per_row;

    //  Made smaller or larger first, in the order of the bytes that it has:
    //  halved while it is twice as large or more (the fast case of OpenCV's
    //  average of an area), then bilinear, as AIPlaysAll_ImageShrink does. The
    //  last step goes straight to its place on the canvas.
    if (box.width != to.width || box.height != to.height){
        cv::Mat work(box.height, box.width, CV_8UC4, (void*)from, from_bytes_per_row);
        cv::Mat place(to.height, to.width, CV_8UC4, &canvas.pixel((size_t)to.x, (size_t)to.y), canvas.bytes_per_row());
        bool placed = false;
        while (!placed && work.cols >= 2 * to.width && work.rows >= 2 * to.height){
            const cv::Size size(work.cols / 2, work.rows / 2);
            placed = size == place.size();
            cv::Mat half = placed ? place : cv::Mat();
            cv::resize(work, half, size, 0, 0, cv::INTER_AREA);
            work = half;
        }
        if (!placed){
            cv::resize(work, place, place.size(), 0, 0, cv::INTER_LINEAR);
        }
        from = place.data;
        from_bytes_per_row = place.step;
    }
    for (int r = 0; r < to.height; r++){
        convert(from + (size_t)r * from_bytes_per_row, &canvas.pixel((size_t)to.x, (size_t)(to.y + r)), (size_t)to.width);
    }
    return canvas;
}



//  ---------------------------------------------------------------------
//  Tests
//  ---------------------------------------------------------------------

namespace{

//  A window to look at: grey, with a game in it that has a color of its own in
//  each corner.
constexpr uint32_t CORNER_TL = 0xffc81e28;
constexpr uint32_t CORNER_TR = 0xff28c83c;
constexpr uint32_t CORNER_BL = 0xff3250dc;
constexpr uint32_t CORNER_BR = 0xffe6d232;

struct TestWindow{
    std::vector<uint8_t> memory;
    RawPicture picture;

    TestWindow(int width, int height, PixelBytes bytes, uint32_t color)
        : memory(((size_t)width * 4 + 20) * height)
    {
        picture.data = memory.data();
        picture.bytes_per_row = (size_t)width * 4 + 20;
        picture.width = width;
        picture.height = height;
        picture.bytes = bytes;
        fill({0, 0, width, height}, color);
    }
    void fill(const PictureBox& box, uint32_t color){
        const uint8_t r = (uint8_t)(color >> 16);
        const uint8_t g = (uint8_t)(color >> 8);
        const uint8_t b = (uint8_t)color;
        //  The fourth byte is 0: nothing may look at it.
        uint8_t pixel[4] = {0, 0, 0, 0};
        switch (picture.bytes){
        case PixelBytes::BGRA:  pixel[0] = b; pixel[1] = g; pixel[2] = r; break;
        case PixelBytes::RGBA:  pixel[0] = r; pixel[1] = g; pixel[2] = b; break;
        case PixelBytes::ARGB:  pixel[1] = r; pixel[2] = g; pixel[3] = b; break;
        case PixelBytes::ABGR:  pixel[1] = b; pixel[2] = g; pixel[3] = r; break;
        }
        for (int y = box.y; y < box.y + box.height; y++){
            for (int x = box.x; x < box.x + box.width; x++){
                std::memcpy(memory.data() + (size_t)y * picture.bytes_per_row + (size_t)x * 4, pixel, 4);
            }
        }
    }
    void draw_game(const PictureBox& box){
        const int w = box.width / 2;
        const int h = box.height / 2;
        fill({box.x, box.y, w, h}, CORNER_TL);
        fill({box.x + w, box.y, box.width - w, h}, CORNER_TR);
        fill({box.x, box.y + h, w, box.height - h}, CORNER_BL);
        fill({box.x + w, box.y + h, box.width - w, box.height - h}, CORNER_BR);
    }
};

bool about(uint32_t x, uint32_t y){
    for (int shift : {0, 8, 16, 24}){
        if (std::abs((int)((x >> shift) & 0xff) - (int)((y >> shift) & 0xff)) > 2){
            return false;
        }
    }
    return true;
}
std::string to_string(const PictureBox& box){
    return std::format("{}x{} at ({}, {})", box.width, box.height, box.x, box.y);
}

//  The game with its four colors must fill exactly "box" of the canvas, with
//  black around it. Empty: it does.
std::string check_canvas(const ImageRGB32& canvas, size_t width, size_t height, const PictureBox& box){
    if (canvas.width() != width || canvas.height() != height){
        return std::format("the canvas is {}x{}, not {}x{}", canvas.width(), canvas.height(), width, height);
    }
    struct Point{
        int x;
        int y;
        uint32_t color;
    };
    const int right = box.x + box.width - 1;
    const int bottom = box.y + box.height - 1;
    std::vector<Point> points{
        {box.x, box.y, CORNER_TL},
        {right, box.y, CORNER_TR},
        {box.x, bottom, CORNER_BL},
        {right, bottom, CORNER_BR},
        {box.x + box.width / 2 - 4, box.y + box.height / 2 - 4, CORNER_TL},
        {box.x + box.width / 2 + 4, box.y + box.height / 2 + 4, CORNER_BR},
    };
    if (box.x > 0){
        points.push_back({box.x - 1, box.y + 5, 0xff000000});
        points.push_back({right + 1, box.y + 5, 0xff000000});
        points.push_back({0, 0, 0xff000000});
    }
    if (box.y > 0){
        points.push_back({box.x + 5, box.y - 1, 0xff000000});
        points.push_back({box.x + 5, bottom + 1, 0xff000000});
        points.push_back({0, 0, 0xff000000});
    }
    for (const Point& point : points){
        const uint32_t pixel = canvas.pixel((size_t)point.x, (size_t)point.y);
        if (!about(pixel, point.color)){
            return std::format("({}, {}) is {:08x}, not {:08x}", point.x, point.y, pixel, point.color);
        }
    }
    return std::string();
}


class Test_WindowTitle : public UnitTest{
public:
    Test_WindowTitle()
        : UnitTest("AIPlaysAll::WindowPicture - finding a window by its title")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{
            QStringList titles;
            QString wanted;
            int index;
        };
        const std::vector<Case> cases{
            {{"Mail", "PS Remote Play", "Notes"}, "PS Remote Play", 1},
            //  The first of two with the same title.
            {{"Notes", "PS Remote Play", "PS Remote Play"}, "PS Remote Play", 1},
            //  A counter in the title.
            {{"Mail", "FPS: 59.94 | Vulkan | Persona 5"}, "FPS: 60.00 | Vulkan | Persona 5", 1},
            {{"Mail", "Dolphin 2512 | FPS: 7"}, "dolphin 2512 |  FPS: 60", 1},
            //  Not there: no other window instead.
            {{"Mail", "Notes"}, "PS Remote Play", -1},
            {{"Mail - Google Chrome"}, "Xbox Play - Google Chrome", -1},
            {{}, "PS Remote Play", -1},
            {{"", "Mail"}, "", -1},
            //  Two that could be it: neither.
            {{"Game 1", "Game 2"}, "Game 3", -1},
            {{"Game 1", "Game 2"}, "Game 2", 1},
            //  Without its digits there is nothing left.
            {{"2048"}, "1024", -1},
            {{"2048"}, "2048", 0},
        };
        for (const Case& test : cases){
            const int index = find_window_title(test.titles, test.wanted);
            if (index != test.index){
                return std::format(
                    "\"{}\" in \"{}\": {}, not {}",
                    test.wanted.toStdString(), test.titles.join("\", \"").toStdString(), index, test.index
                );
            }
        }
        return true;
    }
};


struct CanvasCase{
    std::string name;
    int width;
    int height;
    PixelBytes bytes;
    //  Where the game is in the window, and where it must be on the canvas.
    PictureBox game;
    size_t canvas_width;
    size_t canvas_height;
    PictureBox expected;
};
class Test_Canvas : public UnitTest{
public:
    explicit Test_Canvas(CanvasCase test_case)
        : UnitTest("AIPlaysAll::WindowPicture - canvas - " + test_case.name)
        , m_case(std::move(test_case))
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        TestWindow window(m_case.width, m_case.height, m_case.bytes, 0xff808080);
        window.draw_game(m_case.game);
        const ImageRGB32 canvas = put_on_canvas(
            window.picture, m_case.game, m_case.canvas_width, m_case.canvas_height
        );
        const std::string error = check_canvas(canvas, m_case.canvas_width, m_case.canvas_height, m_case.expected);
        if (!error.empty()){
            return error;
        }
        return true;
    }

private:
    const CanvasCase m_case;
};

class Test_CanvasOutside : public UnitTest{
public:
    Test_CanvasOutside()
        : UnitTest("AIPlaysAll::WindowPicture - canvas - a part outside the picture")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  The window was made smaller between two looks at its size: no
        //  pixel may be read that is not there.
        TestWindow window(1280, 720, PixelBytes::RGBA, 0xff808080);
        const ImageRGB32 outside = put_on_canvas(window.picture, {1300, 0, 400, 300}, 1280, 720);
        if (outside.pixel(640, 360) != 0xff000000){
            return "a part next to the picture is not black";
        }
        const ImageRGB32 half = put_on_canvas(window.picture, {640, 360, 1280, 720}, 1280, 720);
        if (!about(half.pixel(640, 360), 0xff808080)){
            return "the part that is there is not shown";
        }
        const ImageRGB32 nothing = put_on_canvas(RawPicture(), {0, 0, 10, 10}, 1280, 720);
        if (nothing.pixel(5, 5) != 0xff000000){
            return "no picture is not black";
        }
        return true;
    }
};


class Test_BlackBars : public UnitTest{
public:
    Test_BlackBars()
        : UnitTest("AIPlaysAll::WindowPicture - black bars")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using std::chrono::milliseconds;
        const WallClock start = current_time();
        const uint32_t BLACK = 0xff050505;

        //  A 16:9 stream on a wide screen (21:9), on a 16:10 one, and one that
        //  is 16:9 itself.
        struct Shape{
            int width;
            int height;
            PictureBox middle;
        };
        for (const Shape& shape : std::vector<Shape>{
            {3440, 1440, {440, 0, 2560, 1440}},
            {1920, 1200, {0, 60, 1920, 1080}},
            {1366, 768, {0, 0, 1366, 768}},
        }){
            const PictureBox window{0, 0, shape.width, shape.height};
            TestWindow picture(shape.width, shape.height, PixelBytes::BGRA, BLACK);
            picture.draw_game(shape.middle);
            const PictureBox part = BlackBars().look(picture.picture, window, start);
            if (part != shape.middle){
                return std::format("{}x{}: {}, not {}", shape.width, shape.height, to_string(part), to_string(shape.middle));
            }
        }

        const PictureBox window{0, 0, 1920, 1200};
        const PictureBox middle{0, 60, 1920, 1080};
        TestWindow stream(1920, 1200, PixelBytes::RGBA, BLACK);
        stream.draw_game(middle);
        TestWindow full(1920, 1200, PixelBytes::RGBA, 0xff808080);
        TestWindow black(1920, 1200, PixelBytes::RGBA, BLACK);
        //  The mouse on a bar.
        TestWindow mouse(1920, 1200, PixelBytes::RGBA, BLACK);
        mouse.draw_game(middle);
        mouse.fill({900, 10, 16, 24}, 0xffffffff);

        //  First the page of the program over the whole window, then the
        //  stream: the bars go after a while, not at once.
        BlackBars bars;
        struct Step{
            const char* name;
            int at_ms;
            const TestWindow& picture;
            const PictureBox& part;
        };
        for (const Step& step : std::vector<Step>{
            {"a black screen at first", 0, black, window},
            {"a page over the whole window", 500, full, window},
            {"the stream begins", 1000, stream, window},
            {"2.5 s of the stream", 3500, stream, window},
            {"3 s of the stream", 4000, stream, middle},
            {"a black screen in between", 4500, black, middle},
            {"the mouse on a bar", 5000, mouse, middle},
            {"a message over the bars", 6000, full, middle},
            {"the stream again", 6500, stream, middle},
            {"a page over the whole window again", 7000, full, middle},
            {"0.8 s of that page", 7800, full, middle},
            {"1 s of that page", 8000, full, window},
        }){
            const PictureBox part = bars.look(step.picture.picture, window, start + milliseconds(step.at_ms));
            if (part != step.part){
                return std::format("{}: {}, not {}", step.name, to_string(part), to_string(step.part));
            }
        }
        return true;
    }
};


class Test_StillWindow : public UnitTest{
public:
    Test_StillWindow()
        : UnitTest("AIPlaysAll::WindowPicture - a window that stands still is asked to draw itself")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using std::chrono::milliseconds;
        const WallClock start = current_time();
        StillWindow window;
        //  Looks each 0.1 s, as the video input does; how often it was asked.
        const auto asked = [&](int from_ms, int to_ms, int width, int height){
            int times = 0;
            for (int ms = from_ms; ms < to_ms; ms += 100){
                times += window.look(width, height, start + milliseconds(ms)) ? 1 : 0;
            }
            return times;
        };
        const auto wrong = [](const char* what, int times, int expected){
            return std::format("{}: asked {} times, not {}", what, times, expected);
        };

        //  Nothing is wanted yet.
        if (const int times = asked(0, 1000, 0, 0); times != 0){
            return wrong("a window that is not looked at", times, 0);
        }
        //  Found, but no picture: after 0.5 s, each 0.5 s, and then each 5 s.
        window.want_picture();
        if (const int times = asked(1000, 1500, 1282, 752); times != 0){
            return wrong("the first half second", times, 0);
        }
        if (const int times = asked(1500, 2000, 1282, 752); times != 1){
            return wrong("the half second after it", times, 1);
        }
        if (const int times = asked(2000, 4500, 1282, 752); times != 5){
            return wrong("until 3.5 s", times, 5);
        }
        if (const int times = asked(4500, 19500, 1282, 752); times != 3){
            return wrong("15 s without any picture", times, 3);
        }
        //  The picture is there: never again while the window keeps its size.
        window.picture_came(1282, 752);
        if (const int times = asked(19500, 30000, 1282, 752); times != 0){
            return wrong("a picture of the right size", times, 0);
        }
        //  Another size, and the picture is still the old one.
        if (const int times = asked(30000, 31000, 1282, 832); times != 1){
            return wrong("1 s of another size", times, 1);
        }
        window.picture_came(1282, 832);
        if (const int times = asked(31000, 35000, 1282, 832); times != 0){
            return wrong("a picture of the new size", times, 0);
        }
        //  Somebody makes it larger with the mouse: not on the way.
        for (int c = 0; c < 30; c++){
            if (window.look(1282 + c, 832, start + milliseconds(35000 + 100 * c))){
                return "asked while its size was changing";
            }
        }
        window.picture_came(1311, 832);
        //  Windows and the window never agree about its size: it stops.
        if (const int times = asked(38000, 60000, 1300, 800); times != StillWindow::ASK_TIMES){
            return wrong("a size that never fits", times, StillWindow::ASK_TIMES);
        }
        //  It was minimized: a new picture, also of the same size.
        window.picture_came(1300, 800);
        window.want_picture();
        if (const int times = asked(60000, 61000, 1300, 800); times != 1){
            return wrong("after it was minimized", times, 1);
        }
        //  Its size is not known: only while there is no picture.
        if (const int times = asked(61000, 62000, 0, 0); times != 1){
            return wrong("no size and no picture", times, 1);
        }
        window.picture_came(1300, 800);
        if (const int times = asked(62000, 65000, 0, 0); times != 0){
            return wrong("no size, but a picture", times, 0);
        }
        return true;
    }
};


}


void add_tests_WindowPicture(UnitTestDatabase& database){
    database.add<Test_WindowTitle>();

    //  Every order of the bytes, at its own size.
    const PictureBox whole{0, 0, 1920, 1080};
    database.add<Test_Canvas>(CanvasCase{"BGRA", 1920, 1080, PixelBytes::BGRA, whole, 1920, 1080, whole});
    database.add<Test_Canvas>(CanvasCase{"RGBA", 1920, 1080, PixelBytes::RGBA, whole, 1920, 1080, whole});
    database.add<Test_Canvas>(CanvasCase{"ARGB", 1920, 1080, PixelBytes::ARGB, whole, 1920, 1080, whole});
    database.add<Test_Canvas>(CanvasCase{"ABGR", 1920, 1080, PixelBytes::ABGR, whole, 1920, 1080, whole});
    //  A window with a title bar and borders, one of 4K, a small one, and one
    //  that is a pixel off.
    database.add<Test_Canvas>(CanvasCase{
        "a title bar and borders", 1922, 1112, PixelBytes::RGBA, {1, 31, 1920, 1080}, 1920, 1080, whole
    });
    database.add<Test_Canvas>(CanvasCase{
        "4K", 3840, 2160, PixelBytes::RGBA, {0, 0, 3840, 2160}, 1920, 1080, whole
    });
    database.add<Test_Canvas>(CanvasCase{
        "1440p to 720p", 2560, 1440, PixelBytes::RGBA, {0, 0, 2560, 1440}, 1280, 720, {0, 0, 1280, 720}
    });
    database.add<Test_Canvas>(CanvasCase{
        "a small window", 960, 540, PixelBytes::BGRA, {0, 0, 960, 540}, 1920, 1080, whole
    });
    database.add<Test_Canvas>(CanvasCase{
        "about 16:9", 1366, 768, PixelBytes::RGBA, {0, 0, 1366, 768}, 1920, 1080, whole
    });
    //  Another shape: black next to it, or above and below it.
    database.add<Test_Canvas>(CanvasCase{
        "4:3", 640, 480, PixelBytes::RGBA, {0, 0, 640, 480}, 1920, 1080, {240, 0, 1440, 1080}
    });
    database.add<Test_Canvas>(CanvasCase{
        "wide", 2560, 1080, PixelBytes::BGRA, {0, 0, 2560, 1080}, 1920, 1080, {0, 135, 1920, 810}
    });
    database.add<Test_CanvasOutside>();
    database.add<Test_BlackBars>();
    database.add<Test_StillWindow>();
}


}
}
