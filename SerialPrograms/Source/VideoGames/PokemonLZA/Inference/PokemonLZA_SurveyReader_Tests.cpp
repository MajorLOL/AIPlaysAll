/*  PokemonLZA - Survey reader tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  On the console pictures of CommandLineTests/PokemonLZA/, and with something
 *  painted over one of them.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Filesystem/FilePath.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "Tests/ImageUnitTest.h"
#include "PokemonLZA_SurveyReader.h"
#include "PokemonLZA_SurveyReader_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

//
//  What the pictures show: all of them the same survey
//

constexpr int HAVE = 8250;
constexpr int NEED = 70000;
constexpr double SHARE = (double)HAVE / NEED;
constexpr double SHARE_MARGIN = 0.005;

const std::vector<SurveyTask>& TASKS(){
    static const std::vector<SurveyTask> tasks{
        {.done = 0, .need = 5, .points = 1200, .row = 0},
        {.done = 0, .need = 5, .points = 1200, .row = 1},
        {.done = 0, .need = 3, .points = 900, .row = 2},
    };
    return tasks;
}

bool same(const SurveyTask& x, const SurveyTask& y){
    return x.done == y.done && x.need == y.need && x.points == y.points && x.row == y.row;
}

std::string describe(const std::optional<SurveyStatus>& status){
    return status ? status->to_str() : "no survey";
}

//  Empty: all of it is read.
std::string missed(const std::optional<SurveyStatus>& status){
    if (!status || !status->bar || status->have != HAVE || status->need != NEED ||
        std::abs(status->share - SHARE) > SHARE_MARGIN || status->rows != 3 || status->tasks.size() != 3
    ){
        return describe(status);
    }
    for (size_t c = 0; c < status->tasks.size(); c++){
        if (!same(status->tasks[c], TASKS()[c]) || status->tasks[c].complete()){
            return describe(status);
        }
    }
    return "";
}

//  Empty: some of it may be missing, but nothing is wrong.
std::string misread(const std::optional<SurveyStatus>& status){
    if (!status){
        return "";
    }
    if ((status->bar && std::abs(status->share - SHARE) > SHARE_MARGIN) ||
        (status->have && *status->have != HAVE) || (status->need && *status->need != NEED) || status->rows > 3
    ){
        return describe(status);
    }
    for (const SurveyTask& task : status->tasks){
        SurveyTask truth = TASKS()[task.row];
        if (task.points == 0){
            truth.points = 0;
        }
        if (!same(task, truth)){
            return describe(status);
        }
    }
    return "";
}


//  A test on one picture. Skipped when it is not there.
class PictureTest : public UnitTest{
public:
    PictureTest(const std::string& name, std::string path)
        : UnitTest("PokemonLZA::SurveyReader - " + name)
        , m_path("PokemonLZA/" + std::move(path))
    {
        m_memory = 2 * MAX_TEST_IMAGE_RGB32_BYTES;
    }
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        if (!Filesystem::exists(Filesystem::Path(UNIT_TEST_RESOURCE_PATH() + m_path))){
            return UnitTestResult(UnitTestResult::SKIPPED, m_path + " is not in the test images.");
        }
        return run_with_test_image_distortions(logger, scope, name(), [&]{
            return check(logger, load_test_image(m_path));
        });
    }

protected:
    virtual UnitTestResult check(Logger& logger, ImageRGB32 screen) const = 0;

private:
    const std::string m_path;
};


class SurveyTest : public PictureTest{
public:
    SurveyTest(const std::string& file, int calories, size_t width)
        : PictureTest(std::format("{} at {} pixels", file, width), "HyperspaceCalorieDetector/" + file)
        , m_calories(calories)
        , m_width(width)
    {}

protected:
    virtual UnitTestResult check(Logger& logger, ImageRGB32 screen) const override{
        if (screen.width() != m_width){
            screen = screen.scale_to(m_width, m_width * 9 / 16);
        }
        if (!is_in_hyperspace(screen)){
            return "the dial is not seen";
        }
        const std::optional<int> calories = read_calories(screen);
        if (calories != m_calories){
            return std::format("calories {}, not {}", calories ? std::to_string(*calories) : "none", m_calories);
        }
        const std::string wrong = missed(read_survey(logger, screen));
        return wrong.empty() ? UnitTestResult(true) : UnitTestResult(wrong);
    }

private:
    const int m_calories;
    const size_t m_width;
};


class NoSurveyTest : public PictureTest{
public:
    explicit NoSurveyTest(const std::string& path)
        : PictureTest("nothing on " + path, path)
    {}

protected:
    virtual UnitTestResult check(Logger& logger, ImageRGB32 screen) const override{
        if (is_in_hyperspace(screen) || read_calories(screen)){
            return "a dial where there is none";
        }
        const std::optional<SurveyStatus> status = read_survey(logger, screen);
        return status ? UnitTestResult(describe(status)) : UnitTestResult(true);
    }
};


//
//  Painted pictures
//

struct Area{
    size_t left;
    size_t top;
    size_t right;
    size_t bottom;
};

void copy(ImageRGB32& screen, const Area& from, size_t left, size_t top){
    for (size_t y = from.top; y < from.bottom; y++){
        for (size_t x = from.left; x < from.right; x++){
            screen.pixel(left + x - from.left, top + y - from.top) = screen.pixel(x, y);
        }
    }
}

void fill(ImageRGB32& screen, const Area& area, uint32_t color){
    for (size_t y = area.top; y < area.bottom; y++){
        for (size_t x = area.left; x < area.right; x++){
            screen.pixel(x, y) = color;
        }
    }
}

constexpr uint32_t DARK = 0xff181818;

//  Stretches the colored part of the bar up to there.
void color_bar(ImageRGB32& screen, size_t right){
    for (size_t x = 1586; x < right; x++){
        copy(screen, {1570, 96, 1571, 132}, x, 96);
    }
}

uint32_t mixed(const Color& below, const Color& above, double share){
    const auto mix = [share](uint8_t x, uint8_t y){
        return (uint8_t)std::lround(x * (1 - share) + y * share);
    };
    return (uint32_t)Color(
        mix(below.red(), above.red()), mix(below.green(), above.green()), mix(below.blue(), above.blue())
    );
}

//  Between colors that stand in equal steps from 0 to 1.
Color color_at(const std::vector<Color>& colors, double place){
    const double at = std::clamp(place, 0.0, 1.0) * (double)(colors.size() - 1);
    const size_t index = std::min((size_t)at, colors.size() - 2);
    return Color(mixed(colors[index], colors[index + 1], at - (double)index));
}

//  0 = nothing, 1 = white text, where the text stands on something dark.
double text_at(const ImageRGB32& screen, size_t x, size_t y){
    const Color color(screen.pixel(x, y));
    return std::clamp((std::min({color.red(), color.green(), color.blue()}) - 60) / 180.0, 0.0, 1.0);
}

constexpr size_t BAR_LEFT = 1549;
constexpr size_t BAR_RIGHT = 1889;

//  The bar with its real colors up to there, and the numbers over them.
void paint_bar(ImageRGB32& screen, size_t right){
    const std::vector<Color> COLORS{
        Color(250, 255, 110), Color(130, 252, 180), Color(125, 245, 235), Color(200, 202, 240), Color(218, 157, 238),
    };
    for (size_t x = BAR_LEFT; x < right; x++){
        for (size_t y = 97; y < 132; y++){
            const bool text = x >= 1620 && x < 1820 && y >= 102 && y < 127;
            screen.pixel(x, y) = mixed(
                color_at(COLORS, (double)(x - BAR_LEFT) / (BAR_RIGHT - BAR_LEFT)), COLOR_WHITE,
                text ? text_at(screen, x, y) : 0
            );
        }
    }
}

//  The bar as it is in the end.
void paint_full_bar(ImageRGB32& screen){
    fill(screen, {1620, 101, 1820, 128}, DARK);
    paint_bar(screen, BAR_RIGHT);
    constexpr std::string_view LETTERS[] = {
        "#   #  ###  #   #",
        "## ## #   #  # # ",
        "# # # #####   #  ",
        "#   # #   #  # # ",
        "#   # #   # #   #",
    };
    for (size_t row = 0; row < 5; row++){
        for (size_t column = 0; column < LETTERS[row].size(); column++){
            if (LETTERS[row][column] == '#'){
                const size_t left = 1679 + column * 5;
                fill(screen, {left, 104 + row * 4, left + 7, 108 + row * 4}, 0xffffffff);
            }
        }
    }
}

//  The count of a row as it is once the task is complete.
void color_count(ImageRGB32& screen, size_t top){
    const std::vector<Color> COLORS{Color(205, 250, 165), Color(150, 215, 205), Color(185, 185, 210)};
    for (size_t x = 1180; x < 1238; x++){
        for (size_t y = top; y < top + 26; y++){
            screen.pixel(x, y) = mixed(Color(50, 70, 50), color_at(COLORS, (double)(x - 1180) / 58), text_at(screen, x, y));
        }
    }
}

ImageRGB32 veiled(const ImageViewRGB32& screen, Color veil, double strength){
    ImageRGB32 result = screen.copy();
    for (size_t y = 0; y < result.height(); y++){
        for (size_t x = 0; x < result.width(); x++){
            result.pixel(x, y) = mixed(Color(result.pixel(x, y)), veil, strength);
        }
    }
    return result;
}

struct PaintedCase{
    std::string name;
    void (*paint)(ImageRGB32& screen);
    //  Empty: as it should be.
    std::string (*wrong)(const std::optional<SurveyStatus>& status);
};

const std::vector<PaintedCase>& PAINTED_CASES(){
    static const std::vector<PaintedCase> cases{
        {
            .name = "5,250 on a bar for 8,250",
            .paint = [](ImageRGB32& screen){ copy(screen, {1671, 102, 1687, 127}, 1629, 102); },
            .wrong = [](const std::optional<SurveyStatus>& status) -> std::string{
                return status && !status->bar && !status->have && status->tasks.size() == 3 ? "" : describe(status);
            },
        },
        {
            .name = "the bar moves before its numbers",
            .paint = [](ImageRGB32& screen){ color_bar(screen, 1620); },
            .wrong = [](const std::optional<SurveyStatus>& status) -> std::string{
                return status && !status->bar && !status->have && status->tasks.size() == 3 ? "" : describe(status);
            },
        },
        {
            .name = "a digit of the bar is covered",
            .paint = [](ImageRGB32& screen){ fill(screen, {1629, 102, 1655, 128}, DARK); },
            .wrong = [](const std::optional<SurveyStatus>& status) -> std::string{
                return status && status->bar && !status->have && !status->need ? misread(status) : describe(status);
            },
        },
        {
            .name = "a longer bar without numbers",
            .paint = [](ImageRGB32& screen){
                fill(screen, {1620, 101, 1820, 128}, DARK);
                paint_bar(screen, 1700);
                fill(screen, {1700, 96, 1887, 132}, DARK);
            },
            .wrong = [](const std::optional<SurveyStatus>& status) -> std::string{
                return status && status->bar && !status->have && std::abs(status->share - 151.0 / 338) < 0.006
                    ? "" : describe(status);
            },
        },
        {
            .name = "a bar in all its colors",
            .paint = [](ImageRGB32& screen){
                fill(screen, {1620, 101, 1820, 128}, DARK);
                paint_bar(screen, 1820);
            },
            .wrong = [](const std::optional<SurveyStatus>& status) -> std::string{
                return status && status->bar && !status->full && !status->have && std::abs(status->share - 271.0 / 338) < 0.006
                    ? "" : describe(status);
            },
        },
        {
            .name = "a full bar",
            .paint = paint_full_bar,
            .wrong = [](const std::optional<SurveyStatus>& status) -> std::string{
                return status && status->bar && status->full && status->share == 1 && !status->have && status->tasks.size() == 3
                    ? "" : describe(status);
            },
        },
        {
            .name = "nearly a full bar",
            .paint = [](ImageRGB32& screen){ paint_bar(screen, BAR_RIGHT - 1); },
            .wrong = [](const std::optional<SurveyStatus>& status) -> std::string{
                return status && !status->full && status->share < 0.995 && !status->have ? "" : describe(status);
            },
        },
        {
            .name = "a yellow light on the dark part of the bar",
            .paint = [](ImageRGB32& screen){
                for (size_t x = 1600; x < 1920; x++){
                    for (size_t y = 60; y < 360; y++){
                        screen.pixel(x, y) = mixed(Color(screen.pixel(x, y)), Color(255, 255, 90), 0.8);
                    }
                }
            },
            .wrong = [](const std::optional<SurveyStatus>& status) -> std::string{
                return status && status->bar ? describe(status) : "";
            },
        },
        {
            .name = "numbers on the colors of the bar",
            .paint = [](ImageRGB32& screen){
                //  8,250/70,000 becomes 50,000/70,000.
                copy(screen, {1687, 102, 1705, 127}, 1655, 102);
                copy(screen, {1687, 102, 1705, 127}, 1671, 102);
                copy(screen, {1754, 102, 1762, 127}, 1647, 102);
                copy(screen, {1687, 102, 1704, 127}, 1630, 102);
                copy(screen, {1215, 158, 1232, 183}, 1613, 102);
                //  The text moves, to be in the middle again.
                for (size_t x = 1822; x > 1612; x--){
                    copy(screen, {x - 8, 102, x - 7, 127}, x, 102);
                }
                paint_bar(screen, 1790);
            },
            .wrong = [](const std::optional<SurveyStatus>& status) -> std::string{
                return status && status->have == 50000 && status->need == 70000 ? "" : describe(status);
            },
        },
        {
            .name = "an empty bar",
            .paint = [](ImageRGB32& screen){
                fill(screen, {1549, 97, 1887, 132}, DARK);
                //  The gray of its left end: on a dark capture card it is darker, like the icon next to it.
                const Color icon(screen.pixel(1509, 115));
                const double bright = std::max({icon.red(), icon.green(), icon.blue()}) / 250.0;
                fill(screen, {1549, 97, 1560, 132}, mixed(COLOR_BLACK, Color(127, 143, 125), std::min(bright, 1.0)));
            },
            .wrong = [](const std::optional<SurveyStatus>& status) -> std::string{
                return status && status->bar && status->share == 0 && !status->have ? "" : describe(status);
            },
        },
        {
            .name = "something bright behind the right end of the bar",
            .paint = [](ImageRGB32& screen){ fill(screen, {1846, 97, 1889, 132}, 0xffd2cddc); },
            .wrong = missed,
        },
        {
            .name = "the note of an autosave",
            .paint = [](ImageRGB32& screen){
                for (size_t x = 1700; x < 1860; x += 12){
                    fill(screen, {x, 75, x + 6, 101}, 0xffb4dcdc);
                }
            },
            .wrong = missed,
        },
        {
            .name = "points that end in 5",
            .paint = [](ImageRGB32& screen){
                copy(screen, {1671, 102, 1687, 127}, 1687, 102);
                copy(screen, {1215, 158, 1232, 183}, 1845, 158);
            },
            .wrong = [](const std::optional<SurveyStatus>& status) -> std::string{
                return status && status->have == 8255 && status->tasks.size() == 3 && status->tasks[0].points == 1205
                    ? "" : describe(status);
            },
        },
        {
            .name = "no icon, no bar",
            .paint = [](ImageRGB32& screen){ fill(screen, {1504, 94, 1538, 134}, DARK); },
            .wrong = [](const std::optional<SurveyStatus>& status) -> std::string{
                return status && !status->bar && !status->have && status->tasks.size() == 3 ? "" : describe(status);
            },
        },
        {
            .name = "a complete task",
            .paint = [](ImageRGB32& screen){ copy(screen, {1215, 157, 1232, 183}, 1184, 157); },
            .wrong = [](const std::optional<SurveyStatus>& status) -> std::string{
                return status && status->have && status->tasks.size() == 3 &&
                    status->tasks[0].complete() && status->tasks[0].done == 5 && !status->tasks[1].complete()
                    ? "" : describe(status);
            },
        },
        {
            .name = "a complete task in its colors",
            .paint = [](ImageRGB32& screen){
                copy(screen, {1215, 157, 1232, 183}, 1184, 157);
                color_count(screen, 157);
                color_count(screen, 207);
            },
            .wrong = [](const std::optional<SurveyStatus>& status) -> std::string{
                return status && status->have && status->tasks.size() == 3 &&
                    status->tasks[0].complete() && status->tasks[0].done == 5 && !status->tasks[1].complete()
                    ? "" : describe(status);
            },
        },
        {
            .name = "a task whose count is covered",
            .paint = [](ImageRGB32& screen){ fill(screen, {1210, 207, 1220, 233}, 0xffffffff); },
            .wrong = [](const std::optional<SurveyStatus>& status) -> std::string{
                return status && status->tasks.size() == 2 && status->tasks[1].row == 2 && status->rows == 3
                    ? misread(status) : describe(status);
            },
        },
        {
            .name = "a task whose points are covered",
            .paint = [](ImageRGB32& screen){ fill(screen, {1789, 157, 1800, 183}, DARK); },
            .wrong = [](const std::optional<SurveyStatus>& status) -> std::string{
                return status && status->tasks.size() == 3 && status->tasks[0].points == 0
                    ? misread(status) : describe(status);
            },
        },
        {
            .name = "points with a space and an unclear first digit",
            .paint = [](ImageRGB32& screen){
                fill(screen, {1801, 157, 1810, 190}, DARK);
                fill(screen, {1787, 160, 1793, 180}, 0xffffffff);
            },
            .wrong = [](const std::optional<SurveyStatus>& status) -> std::string{
                return status && status->tasks.size() == 3 && status->tasks[0].points == 0
                    ? misread(status) : describe(status);
            },
        },
    };
    return cases;
}

constexpr const char* PAINTED_PICTURE = "HyperspaceCalorieDetector/dhruv_874.jpg";
constexpr int PAINTED_CALORIES = 874;

class PaintedTest : public PictureTest{
public:
    explicit PaintedTest(const PaintedCase& test)
        : PictureTest(test.name, PAINTED_PICTURE)
        , m_test(test)
    {}

protected:
    virtual UnitTestResult check(Logger& logger, ImageRGB32 screen) const override{
        m_test.paint(screen);
        for (size_t width : {(size_t)1920, (size_t)1280}){
            const std::string wrong = m_test.wrong(read_survey(logger, screen.scale_to(width, width * 9 / 16)));
            if (!wrong.empty()){
                return std::format("at {} pixels: {}", width, wrong);
            }
        }
        return true;
    }

private:
    const PaintedCase& m_test;
};


//  Nothing may be read wrong while the whole screen turns into one color.
class VeilTest : public PictureTest{
public:
    VeilTest(const std::string& color_name, Color color)
        : PictureTest("a flash in " + color_name, PAINTED_PICTURE)
        , m_color(color)
    {}

protected:
    virtual UnitTestResult check(Logger& logger, ImageRGB32 screen) const override{
        constexpr int STEPS = 20;
        for (int step = 0; step <= STEPS; step++){
            const ImageRGB32 now = veiled(screen, m_color, (double)step / STEPS);
            const std::optional<SurveyStatus> status = read_survey(logger, now);
            const std::optional<int> calories = read_calories(now);
            const std::string wrong = misread(status);
            if (!wrong.empty() || (calories && *calories != PAINTED_CALORIES)){
                return std::format("step {}: {}, calories {}", step, wrong, calories.value_or(0));
            }
            if (step <= 2 && (!missed(status).empty() || !calories)){
                return std::format("step {}: {}, calories {}", step, describe(status), calories.value_or(0));
            }
            if (step == STEPS && (status || is_in_hyperspace(now))){
                return "something is read on a screen of one color";
            }
        }
        return true;
    }

private:
    const Color m_color;
};


}


void add_tests_SurveyReader(UnitTestDatabase& database){
    for (const auto& [file, calories] : std::vector<std::pair<std::string, int>>{
        {"dhruv_1000.jpg", 1000},
        {"dhruv_874.jpg", 874},
        {"dhruv_902.jpg", 902},
        {"dhruv_915.jpg", 915},
        {"dhruv_923.jpg", 923},
        {"dhruv_956.jpg", 956},
        {"dhruv_999.jpg", 999},
    }){
        for (size_t width : {(size_t)1920, (size_t)1280}){
            database.add<SurveyTest>(file, calories, width);
        }
    }
    for (const PaintedCase& test : PAINTED_CASES()){
        database.add<PaintedTest>(test);
    }
    database.add<VeilTest>("white", Color(255, 255, 255));
    database.add<VeilTest>("black", Color(0, 0, 0));
    database.add<VeilTest>("pink", Color(255, 120, 255));
    database.add<VeilTest>("yellow", Color(255, 255, 120));
    for (const std::string path : {
        //  The full map in Hyperspace hides the dial and the survey.
        "MapDetector/hyperspace_True.png",
        "MapDetector/hyperspace_2_True.png",
        "WeatherDetector/rain_hyperspace_wild_zone_True.png",
        "WeatherDetector/cloudy_hyperspace_rogue_mega_arena_True.png",
        //  The minimap has the place of the dial in the city.
        "AutoStoryStarts/Spanish_0306_start.png",
        "AlertEyeDetector/zone_6_alpha_houndour_1_True.png",
        "AlertEyeDetector/zone_17_chespin_alert_True.png",
        "PartyBarDetector/party5_slot0_selected.png",
        "AutoStoryScreenEvents/it_0302b_battle_no_lock_on.png",
        "FlavorPowerScreenDetector/gin_01_eng.jpg",
        "DonutBerriesReader/20260102_01_eng_6.jpg",
        "MysteryGift/gift-list-dimmed.png",
        //  Too small.
        "MysteryGift/gift-menu-ja-360p.png",
    }){
        database.add<NoSurveyTest>(path);
    }
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
