/*  Video Source (mGBA over MgbaLink) Tests
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <format>
#include <optional>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "VideoSource_MgbaLink.h"
#include "VideoSource_MgbaLink_Tests.h"

namespace PokemonAutomation{

namespace{


//  A 240x160 frame whose pixels name their own coordinates.
ImageRGB32 make_gba_frame(){
    ImageRGB32 frame(240, 160);
    for (size_t y = 0; y < 160; y++){
        for (size_t x = 0; x < 240; x++){
            frame.pixel(x, y) = 0xff000000 | (uint32_t)(x << 8) | (uint32_t)y;
        }
    }
    return frame;
}

struct Point{
    size_t x;
    size_t y;
};


//  Which GBA pixel lands on a canvas pixel of the composed 1920x1080 frame.
struct ComposeInput{
    Point canvas;
};
struct ComposeExpectation{
    std::optional<Point> gba_pixel;     //  nullopt: black border.
};
struct ComposeCase{
    std::string name;
    ComposeInput input;
    ComposeExpectation expectation;
};

class Test_Compose : public UnitTest{
public:
    Test_Compose(ComposeCase test_case)
        : UnitTest(std::format("CommonFramework::VideoSource_MgbaLink - compose - {}", test_case.name))
        , m_case(std::move(test_case))
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        ImageRGB32 canvas = compose_mgba_frame(make_gba_frame());
        if (canvas.width() != 1920 || canvas.height() != 1080){
            return std::format("canvas is {}x{}, expected 1920x1080", canvas.width(), canvas.height());
        }
        const std::optional<Point>& gba = m_case.expectation.gba_pixel;
        uint32_t expected = gba ? 0xff000000 | (uint32_t)(gba->x << 8) | (uint32_t)gba->y : 0xff000000;
        uint32_t actual = canvas.pixel(m_case.input.canvas.x, m_case.input.canvas.y);
        if (actual != expected){
            return std::format("pixel {:08x}, expected {:08x}", actual, expected);
        }
        return true;
    }

private:
    ComposeCase m_case;
};


//  Every pixel of the composed picture, by the rule in the header; twice, so
//  that the second picture is in the memory of the first.
struct WholeInput{
    size_t width;
    size_t height;
    MgbaComposeGeometry geometry;
};
struct WholeCase{
    std::string name;
    WholeInput input;
};

class Test_ComposeWhole : public UnitTest{
public:
    Test_ComposeWhole(WholeCase test_case)
        : UnitTest(std::format("CommonFramework::VideoSource_MgbaLink - every pixel - {}", test_case.name))
        , m_case(std::move(test_case))
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const MgbaComposeGeometry& box = m_case.input.geometry;
        for (uint32_t color : {0xff804020u, 0xff10c0f0u}){
            ImageRGB32 frame(m_case.input.width, m_case.input.height);
            for (size_t y = 0; y < frame.height(); y++){
                for (size_t x = 0; x < frame.width(); x++){
                    frame.pixel(x, y) = color ^ (uint32_t)(x << 8) ^ (uint32_t)y;
                }
            }
            const ImageRGB32 canvas = compose_mgba_frame(frame, box);
            if (canvas.width() != box.canvas_width || canvas.height() != box.canvas_height){
                return std::format("canvas is {}x{}, expected {}x{}", canvas.width(), canvas.height(), box.canvas_width, box.canvas_height);
            }
            for (size_t y = 0; y < canvas.height(); y++){
                for (size_t x = 0; x < canvas.width(); x++){
                    uint32_t expected = 0xff000000;
                    if (box.box_x <= x && x < box.box_x + box.box_width && box.box_y <= y && y < box.box_y + box.box_height && frame.width() > 0){
                        expected = frame.pixel(
                            (2 * (x - box.box_x) + 1) * frame.width() / (2 * box.box_width),
                            (2 * (y - box.box_y) + 1) * frame.height() / (2 * box.box_height)
                        );
                    }
                    if (canvas.pixel(x, y) != expected){
                        return std::format("({}, {}) is {:08x}, expected {:08x}", x, y, canvas.pixel(x, y), expected);
                    }
                }
            }
        }
        return true;
    }

private:
    WholeCase m_case;
};


//  "host:port" parsing for the descriptor.
struct AddressInput{
    std::string address;
};
struct AddressExpectation{
    std::optional<std::pair<std::string, uint16_t>> host_and_port;
};
struct AddressCase{
    std::string name;
    AddressInput input;
    AddressExpectation expectation;
};

class Test_Address : public UnitTest{
public:
    Test_Address(AddressCase test_case)
        : UnitTest(std::format("CommonFramework::VideoSource_MgbaLink - address - {}", test_case.name))
        , m_case(std::move(test_case))
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::optional<std::pair<std::string, uint16_t>> parsed = parse_mgba_address(m_case.input.address);
        if (parsed != m_case.expectation.host_and_port){
            return std::format(
                "parsed {}, expected {}",
                describe(parsed), describe(m_case.expectation.host_and_port)
            );
        }
        return true;
    }

private:
    static std::string describe(const std::optional<std::pair<std::string, uint16_t>>& host_and_port){
        return host_and_port
            ? std::format("<{}> port {}", host_and_port->first, host_and_port->second)
            : std::string("nothing");
    }

    AddressCase m_case;
};


//  compose_mgba_frame() refuses a box that does not fit the canvas.
struct GeometryInput{
    MgbaComposeGeometry geometry;
};
struct GeometryExpectation{
    bool accepted = false;
};
struct GeometryCase{
    std::string name;
    GeometryInput input;
    GeometryExpectation expectation;
};

class Test_Geometry : public UnitTest{
public:
    Test_Geometry(GeometryCase test_case)
        : UnitTest(std::format("CommonFramework::VideoSource_MgbaLink - geometry - {}", test_case.name))
        , m_case(std::move(test_case))
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        bool accepted = true;
        try{
            compose_mgba_frame(make_gba_frame(), m_case.input.geometry);
        }catch (InternalProgramError&){
            accepted = false;
        }
        if (accepted != m_case.expectation.accepted){
            return std::format("accepted={}, expected {}", accepted, m_case.expectation.accepted);
        }
        return true;
    }

private:
    GeometryCase m_case;
};


//  AIPlaysAll: where a picture of another size goes (mgba_compose_geometry()).
struct FitCase{
    std::string name;
    size_t width;
    size_t height;
    size_t box_x;
    size_t box_y;
    size_t box_width;
    size_t box_height;
};

class Test_Fit : public UnitTest{
public:
    Test_Fit(FitCase test_case)
        : UnitTest(std::format("CommonFramework::VideoSource_MgbaLink - fit - {}", test_case.name))
        , m_case(std::move(test_case))
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const MgbaComposeGeometry box = mgba_compose_geometry(m_case.width, m_case.height);
        if (box.box_x != m_case.box_x || box.box_y != m_case.box_y ||
            box.box_width != m_case.box_width || box.box_height != m_case.box_height
        ){
            return std::format("{}x{} at ({}, {})", box.box_width, box.box_height, box.box_x, box.box_y);
        }
        //  Its first and last pixel land in the corners of that box, with
        //  nothing outside it.
        ImageRGB32 frame(m_case.width, m_case.height);
        frame.fill(0xff808080);
        frame.pixel(0, 0) = 0xffff0000;
        frame.pixel(m_case.width - 1, m_case.height - 1) = 0xff0000ff;
        const ImageRGB32 canvas = compose_mgba_frame(frame, box);
        const size_t right = box.box_x + box.box_width - 1;
        const size_t bottom = box.box_y + box.box_height - 1;
        if (canvas.pixel(box.box_x, box.box_y) != 0xffff0000 || canvas.pixel(right, bottom) != 0xff0000ff){
            return "the corners of the picture are not in the corners of the box";
        }
        if ((box.box_x > 0 && canvas.pixel(box.box_x - 1, 500) != 0xff000000) ||
            (right + 1 < canvas.width() && canvas.pixel(right + 1, 500) != 0xff000000)
        ){
            return "something is drawn beside the box";
        }
        return true;
    }

private:
    FitCase m_case;
};

}  // namespace


void add_tests_VideoSource_MgbaLink(UnitTestDatabase& database){
    //  GAME_BOX at 1080p is x = 180..1739, y = 5..1044; 6.5x, so source
    //  columns alternate 6 and 7 canvas pixels.
    const ComposeCase COMPOSE_CASES[] = {
        {.name = "box top-left", .input = {{180, 5}}, .expectation = {Point{0, 0}}},
        {.name = "box bottom-right", .input = {{1739, 1044}}, .expectation = {Point{239, 159}}},
        {.name = "left of the box", .input = {{179, 500}}, .expectation = {std::nullopt}},
        {.name = "right of the box", .input = {{1740, 500}}, .expectation = {std::nullopt}},
        {.name = "above the box", .input = {{960, 4}}, .expectation = {std::nullopt}},
        {.name = "below the box", .input = {{960, 1045}}, .expectation = {std::nullopt}},
        {.name = "last pixel of column 0", .input = {{185, 5}}, .expectation = {Point{0, 0}}},
        {.name = "first pixel of column 1", .input = {{186, 5}}, .expectation = {Point{1, 0}}},
        {.name = "last pixel of column 1", .input = {{192, 5}}, .expectation = {Point{1, 0}}},
        {.name = "first pixel of column 2", .input = {{193, 5}}, .expectation = {Point{2, 0}}},
        {.name = "first pixel of row 1", .input = {{180, 11}}, .expectation = {Point{0, 1}}},
        {.name = "centre", .input = {{960, 525}}, .expectation = {Point{120, 80}}},
    };
    for (const ComposeCase& test_case : COMPOSE_CASES){
        database.add<Test_Compose>(test_case);
    }

    const WholeCase WHOLE_CASES[] = {
        {.name = "a GBA game at 1080p", .input = {240, 160, {}}},
        {.name = "a picture of another size", .input = {160, 144, {.box_x = 360, .box_y = 0, .box_width = 1200, .box_height = 1080}}},
        {.name = "the size of the game", .input = {240, 160, {.canvas_width = 240, .canvas_height = 160, .box_x = 0, .box_y = 0, .box_width = 240, .box_height = 160}}},
        {.name = "smaller than the game", .input = {240, 160, {.canvas_width = 101, .canvas_height = 67, .box_x = 1, .box_y = 2, .box_width = 97, .box_height = 61}}},
        {.name = "one pixel", .input = {1, 1, {.canvas_width = 64, .canvas_height = 48, .box_x = 8, .box_y = 8, .box_width = 32, .box_height = 16}}},
        {.name = "no picture", .input = {0, 0, {.canvas_width = 64, .canvas_height = 48, .box_x = 8, .box_y = 8, .box_width = 32, .box_height = 16}}},
    };
    for (const WholeCase& test_case : WHOLE_CASES){
        database.add<Test_ComposeWhole>(test_case);
    }

    const AddressCase ADDRESS_CASES[] = {
        {.name = "default bridge", .input = {"127.0.0.1:47801"}, .expectation = {std::make_pair(std::string("127.0.0.1"), uint16_t(47801))}},
        {.name = "host name", .input = {"localhost:47802"}, .expectation = {std::make_pair(std::string("localhost"), uint16_t(47802))}},
        {.name = "no port", .input = {"127.0.0.1"}, .expectation = {std::nullopt}},
        {.name = "empty port", .input = {"127.0.0.1:"}, .expectation = {std::nullopt}},
        {.name = "port 0", .input = {"127.0.0.1:0"}, .expectation = {std::nullopt}},
        {.name = "port too large", .input = {"127.0.0.1:70000"}, .expectation = {std::nullopt}},
        {.name = "no host", .input = {":47801"}, .expectation = {std::nullopt}},
        {.name = "remote host refused", .input = {"192.168.1.20:47801"}, .expectation = {std::nullopt}},
    };
    for (const AddressCase& test_case : ADDRESS_CASES){
        database.add<Test_Address>(test_case);
    }

    const GeometryCase GEOMETRY_CASES[] = {
        {.name = "GAME_BOX at 1080p fits", .input = {MgbaComposeGeometry()}, .expectation = {true}},
        {.name = "box fills the canvas", .input = {{.canvas_width = 240, .canvas_height = 160, .box_x = 0, .box_y = 0, .box_width = 240, .box_height = 160}}, .expectation = {true}},
        {.name = "box past the right edge", .input = {{.box_x = 400}}, .expectation = {false}},
        {.name = "box past the bottom edge", .input = {{.box_y = 50}}, .expectation = {false}},
    };
    for (const GeometryCase& test_case : GEOMETRY_CASES){
        database.add<Test_Geometry>(test_case);
    }

    const FitCase FIT_CASES[] = {
        {"Game Boy Advance: where the Switch shows it", 240, 160, 180, 5, 1560, 1040},
        {"Game Boy: the whole height", 160, 144, 360, 0, 1200, 1080},
        {"Super Game Boy with its border", 256, 224, 343, 0, 1234, 1080},
        {"a wide picture: the whole width", 400, 100, 0, 300, 1920, 480},
    };
    for (const FitCase& test_case : FIT_CASES){
        database.add<Test_Fit>(test_case);
    }
}



}  // namespace PokemonAutomation
