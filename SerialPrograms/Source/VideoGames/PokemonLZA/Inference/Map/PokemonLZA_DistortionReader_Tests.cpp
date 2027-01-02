/*  PokemonLZA - Distortion reader tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Every picture with a map in CommandLineTests/PokemonLZA/, as it is and as
 *  other capture cards show it. What is on them was looked up by eye.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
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
#include "PokemonLZA_DistortionReader.h"
#include "PokemonLZA_DistortionReader_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

//  All places are in pixels of a 1080p screen.
struct Icon{
    DistortionKind kind;
    int stars;
    double x;
    double y;
    //  The cursor or another icon lies over a third of it: found on the picture as it is, but not
    //  through every card.
    bool hidden = false;
};
struct Arrow{
    double x;
    double y;
    double heading;
    double camera;
};
struct Place{
    double x;
    double y;
};
struct MapCase{
    std::string path;
    std::optional<MapZoom> zoom = std::nullopt;
    std::optional<Arrow> arrow = std::nullopt;
    //  "Show Distortions Only".
    std::optional<bool> only = std::nullopt;
    std::vector<Icon> icons = {};
    //  Of these too little shows; they may be missing.
    std::vector<Place> covered = {};
};

const std::vector<MapCase> MAP_CASES{
    {
        .path = "WeatherDetector/clear_overview_True.png",
        .zoom = MapZoom::WIDE,
        .arrow = Arrow{960, 540, 240, 237},
        .only = false,
        .icons = {
            {DistortionKind::WILD, 2, 372, 316},
            {DistortionKind::WILD, 0, 346, 390},
            {DistortionKind::WILD, 4, 1011, 567, true},
            {DistortionKind::WILD, 2, 492, 642},
            {DistortionKind::WILD, 1, 502, 741, true},
            {DistortionKind::WILD, 4, 1032, 791},
            {DistortionKind::WILD, 1, 158, 822},
        },
        .covered = {{957, 725}, {0, 445}, {370, 1075}},
    },
    {
        .path = "WeatherDetector/cloudy_hyperspace_rogue_mega_arena_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{413, 692, 344, 339},
        .only = false,
        .icons = {
            {DistortionKind::WILD, 2, 350, 601},
            {DistortionKind::WILD, 2, 167, 922},
            {DistortionKind::BATTLE, 3, 51, 931},
            {DistortionKind::ARENA, 0, 960, 540},
        },
        .covered = {{1300, 475}, {1910, 662}, {290, 1020}, {672, 1075}},
    },
    {
        .path = "WeatherDetector/fog_wild_zone_1_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{1051, 508, 166, 351},
    },
    {
        .path = "WeatherDetector/clear_wild_zone_1_2_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{1050, 507, 346, 351},
    },
    {
        .path = "WeatherDetector/sunny_wild_zone_1_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{1050, 507, 346, 351},
    },
    {
        .path = "WeatherDetector/rain_wild_zone_1_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{1051, 508, 166, 351},
    },
    {
        .path = "WeatherDetector/cloudy_zoomed_1_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{960, 540, 323, 330},
    },
    {
        .path = "BlueDialogDetector/mac_cannotFastTravel_True.png",
        .zoom = MapZoom::WIDE,
        .arrow = Arrow{980, 523, 30, 45},
    },
    {
        .path = "WeatherDetector/clear_wild_zone_20_1_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{1125, 580, 281, 279},
    },
    {
        .path = "WeatherDetector/sunny_wild_zone_8_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{1028, 516, 248, 249},
    },
    {
        .path = "BlueDialogDetector/mac_canFastTravel_False.png",
        .zoom = MapZoom::MIDDLE,
    },
    {
        .path = "WeatherDetector/cloudy_zoomed_2_True.png",
        .zoom = MapZoom::WIDE,
        .arrow = Arrow{960, 540, 238, 240},
    },
    {
        .path = "WeatherDetector/rain_wild_zone_6_True.png",
        .zoom = MapZoom::WIDE,
        .arrow = Arrow{1011, 440, 267, 264},
    },
    {
        .path = "WeatherDetector/fog_wild_zone_20_True.png",
        .zoom = MapZoom::WIDE,
        .arrow = Arrow{956, 490, 34, 351},
    },
    {
        .path = "WeatherDetector/sunny_zoomed_2_True.jpg",
        .zoom = MapZoom::CLOSE,
        .arrow = Arrow{959, 544, 15, 201},
    },
    {
        .path = "WeatherDetector/japanese_clear_2_True.jpg",
        .zoom = MapZoom::WIDE,
        .arrow = Arrow{960, 540, 33, 24},
    },
    {
        .path = "WeatherDetector/japanese_clear_1_True.jpg",
        .zoom = MapZoom::WIDE,
        .arrow = Arrow{960, 540, 354, 354},
    },
    {
        .path = "WeatherDetector/sunny_zoomed_1_True.jpg",
        .zoom = MapZoom::CLOSE,
        .arrow = Arrow{960, 540, 49, 327},
    },
    {
        .path = "WeatherDetector/japanese_sunny_True.png",
        .zoom = MapZoom::WIDE,
    },
    {
        .path = "WeatherDetector/rainbow_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{960, 540, 29, 252},
    },
    {
        .path = "WeatherDetector/japanese_sunny_wild_zone_17_True.png",
        .zoom = MapZoom::WIDE,
    },
    {
        .path = "WeatherDetector/rain_hyperspace_wild_zone_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{896, 474, 111, 105},
        .only = false,
        .icons = {
            {DistortionKind::WILD, 3, 511, 208},
            {DistortionKind::WILD, 4, 288, 416},
            {DistortionKind::WILD, 4, 961, 542},
            {DistortionKind::WILD, 3, 1124, 556},
        },
        .covered = {{1310, 258}, {1915, 710}},
    },
    {
        .path = "WeatherDetector/clear_dark_map_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{960, 540, 286, 285},
    },
    {
        .path = "WeatherDetector/sunny_3_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{960, 540, 292, 291},
        .only = false,
        .icons = {
            {DistortionKind::WILD, 4, 1866, 887},
        },
    },
    {
        .path = "WeatherDetector/rainbow_1_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{960, 540, 111, 291},
        .only = false,
        .icons = {
            {DistortionKind::WILD, 2, 1381, 387},
        },
    },
    {
        .path = "WeatherDetector/rain_1_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{960, 540, 111, 291},
        .only = false,
        .icons = {
            {DistortionKind::WILD, 1, 1218, 181},
        },
    },
    {
        .path = "WeatherDetector/fog_1_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{960, 540, 111, 291},
        .only = false,
        .icons = {
            {DistortionKind::WILD, 2, 1218, 181},
            {DistortionKind::WILD, 1, 1892, 306},
            {DistortionKind::BATTLE, 3, 1215, 890},
        },
        .covered = {{1908, 1065}},
    },
    {
        .path = "WeatherDetector/cloudy_1_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{960, 540, 111, 291},
        .only = false,
        .icons = {
            {DistortionKind::WILD, 4, 1049, 260},
            {DistortionKind::WILD, 3, 1291, 715},
        },
        .covered = {{1352, 1070}},
    },
    {
        .path = "WeatherDetector/clear_1_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{960, 540, 111, 291},
        .only = false,
    },
    {
        .path = "WeatherDetector/clear_2_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{960, 540, 147, 147},
        .only = false,
        .icons = {
            {DistortionKind::BATTLE, 2, 666, 422},
            {DistortionKind::WILD, 2, 446, 551},
            {DistortionKind::WILD, 4, 503, 678},
            {DistortionKind::WILD, 4, 1540, 839},
            {DistortionKind::BATTLE, 5, 1170, 909},
            {DistortionKind::WILD, 1, 1277, 1014},
        },
    },
    {
        .path = "AutoStoryDetectors/Zone1Map/at_north_fence.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{858, 545, 280, 276},
    },
    {
        .path = "AutoStoryDetectors/Zone1Map/after_try6.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{999, 558, 160, 249},
    },
    {
        .path = "WeatherDetector/clear_dark_2_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{960, 540, 183, 186},
        .only = false,
        .icons = {
            {DistortionKind::WILD, 4, 562, 263},
            {DistortionKind::WILD, 3, 1013, 596},
            {DistortionKind::WILD, 4, 1336, 640},
            {DistortionKind::BATTLE, 2, 1749, 671},
            {DistortionKind::UNKNOWN, 5, 1370, 940},
        },
    },
    {
        .path = "WeatherDetector/clear_dark_1_True.png",
        .zoom = MapZoom::CLOSE,
        .arrow = Arrow{960, 540, 184, 186},
        .only = false,
        .icons = {
            {DistortionKind::WILD, 3, 1078, 665},
            {DistortionKind::WILD, 4, 1792, 759},
        },
    },
    {
        .path = "WeatherDetector/french_sunny_wild_zone_20_1_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{1130, 581, 281, 279},
    },
    {
        .path = "WeatherDetector/french_rain_wild_zone_20_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{1131, 581, 100, 279},
    },
    {
        .path = "WeatherDetector/french_clear_wild_zone_20_2_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{1130, 581, 281, 279},
    },
    {
        .path = "WeatherDetector/french_rainbow_wild_zone_20_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{1131, 583, 101, 282},
    },
    {
        .path = "WeatherDetector/french_cloudy_wild_zone_20_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{1130, 581, 280, 279},
    },
    {
        .path = "WeatherDetector/french_clear_place_centrale_True.png",
        .zoom = MapZoom::MIDDLE,
        .arrow = Arrow{1179, 418, 122, 114},
    },
    {
        .path = "MapDetector/hyperspace_2_True.png",
        .arrow = Arrow{841, 422, 96, 96},
        .icons = {
            {DistortionKind::WILD, 1, 961, 541},
        },
    },
    {
        .path = "MapDetector/hyperspace_True.png",
        .arrow = Arrow{841, 420, 95, 96},
        .icons = {
            {DistortionKind::WILD, 3, 959, 539},
        },
    },
};


//  As another capture card shows the picture, or a smaller one. Pokemon
//  Automation measured these cards (CommandLineTests, CaptureCardCalibration).
struct Card{
    const char* name;
    double shown[3][4];
    size_t height = 1080;
};
constexpr Card CARDS[] = {
    {"at 720p", {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}, 720},
    {"at 1440p", {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}, 1440},
    {"a cheap card", {{1.4122, -0.21622, -0.04304, -12.67694}, {0.07505, 1.0146, 0.05472, -9.0462}, {-0.0788, -0.15477, 1.38583, -12.73906}}},
    {"MYPIN", {{0.98086, -0.05106, -0.00127, -4.94545}, {0.03679, 0.89118, -0.00783, -3.77839}, {-0.00877, -0.06012, 0.99703, -7.10424}}},
    {"Mirabox with a high contrast", {{1.51067, -0.15809, -0.0213, -32.00621}, {-0.06806, 1.42838, -0.01734, -31.61054}, {-0.06685, -0.1788, 1.55569, -30.84256}}},
    {"Mirabox with a green shift", {{1.16851, -0.16505, -0.01268, 4.13036}, {-0.04841, 1.0481, -0.0126, 6.95238}, {-0.05374, -0.16332, 1.20848, 3.91503}}},
    {"MYPIN at 720p", {{0.98086, -0.05106, -0.00127, -4.94545}, {0.03679, 0.89118, -0.00783, -3.77839}, {-0.00877, -0.06012, 0.99703, -7.10424}}, 720},
};

ImageRGB32 through(const Card& card, const ImageRGB32& screen){
    ImageRGB32 result = screen.copy();
    for (size_t y = 0; y < result.height(); y++){
        for (size_t x = 0; x < result.width(); x++){
            const Color color(result.pixel(x, y));
            uint8_t shown[3];
            for (int c = 0; c < 3; c++){
                const double* of = card.shown[c];
                shown[c] = (uint8_t)std::clamp(of[0] * color.red() + of[1] * color.green() + of[2] * color.blue() + of[3] + 0.5, 0.0, 255.0);
            }
            result.pixel(x, y) = combine_rgb(shown[0], shown[1], shown[2]);
        }
    }
    return card.height == 1080 ? std::move(result) : result.scale_to(card.height * 16 / 9, card.height);
}


double between(double from, double to){
    return std::abs(std::remainder(to - from, 360.0));
}
const char* name_of(DistortionKind kind){
    switch (kind){
    case DistortionKind::WILD:
        return "wild";
    case DistortionKind::BATTLE:
        return "battle";
    case DistortionKind::ARENA:
        return "arena";
    case DistortionKind::UNKNOWN:
        break;
    }
    return "unknown";
}


//  A test on one picture. Passed over when the picture is not there.
class PictureTest : public UnitTest{
public:
    PictureTest(const std::string& what, std::string path, bool through_cards)
        : UnitTest("PokemonLZA::" + what + " - " + path)
        , m_path("PokemonLZA/" + std::move(path))
        , m_through_cards(through_cards)
    {
        m_memory = 3 * MAX_TEST_IMAGE_RGB32_BYTES;
    }
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override final{
        if (!Filesystem::exists(Filesystem::Path(UNIT_TEST_RESOURCE_PATH() + m_path))){
            return UnitTestResult(UnitTestResult::SKIPPED, m_path + " is not in the test images.");
        }
        const ImageRGB32 screen = load_test_image(m_path);
        UnitTestResult result = check(logger, screen, true);
        if (result.result != UnitTestResult::PASSED || !m_through_cards){
            return result;
        }
        std::string failures;
        for (const Card& card : CARDS){
            result = check(logger, through(card, screen), false);
            if (result.result != UnitTestResult::PASSED){
                failures += std::format("{}: {}. ", card.name, result.message);
            }
        }
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(std::move(failures));
    }

protected:
    virtual UnitTestResult check(Logger& logger, const ImageRGB32& screen, bool as_it_is) const = 0;

private:
    std::string m_path;
    bool m_through_cards;
};


class MapTest : public PictureTest{
public:
    explicit MapTest(const MapCase& test)
        : PictureTest("DistortionMap", test.path, true)
        , m_test(test)
    {}

protected:
    virtual UnitTestResult check(Logger&, const ImageRGB32& screen, bool as_it_is) const override{
        if (read_map_zoom(screen) != m_test.zoom){
            return "wrong zoom";
        }
        if (read_distortions_only(screen) != m_test.only){
            return "wrong switch";
        }
        if (UnitTestResult result = check_arrow(read_map_arrow(screen)); result.result != UnitTestResult::PASSED){
            return result;
        }
        return check_icons(read_distortions(screen), as_it_is);
    }

private:
    UnitTestResult check_arrow(const std::optional<MapArrow>& arrow) const{
        if (arrow.has_value() != m_test.arrow.has_value()){
            return arrow ? std::format("an arrow at ({:.0f}, {:.0f}) where there is none", arrow->x * 1920, arrow->y * 1080) : std::string("no arrow");
        }
        if (!arrow){
            return true;
        }
        const double x = arrow->x * 1920;
        const double y = arrow->y * 1080;
        if (std::hypot(x - m_test.arrow->x, y - m_test.arrow->y) > 2.5){
            return std::format("the arrow is at ({:.1f}, {:.1f})", x, y);
        }
        if (between(m_test.arrow->heading, arrow->heading) > 5){
            return std::format("the player looks to {:.0f}, not {:.0f}", arrow->heading, m_test.arrow->heading);
        }
        if (!arrow->camera){
            return "no camera";
        }
        if (between(m_test.arrow->camera, *arrow->camera) > 9){
            return std::format("the camera looks to {:.0f}, not {:.0f}", *arrow->camera, m_test.arrow->camera);
        }
        return true;
    }

    UnitTestResult check_icons(const std::vector<Distortion>& distortions, bool as_it_is) const{
        std::vector<Icon> missing = m_test.icons;
        for (const Distortion& distortion : distortions){
            const double x = distortion.x * 1920;
            const double y = distortion.y * 1080;
            const auto here = [&](const auto& place){ return std::hypot(x - place.x, y - place.y) < 5; };
            if (std::any_of(m_test.covered.begin(), m_test.covered.end(), here)){
                continue;
            }
            const auto icon = std::find_if(missing.begin(), missing.end(), here);
            if (icon == missing.end()){
                return std::format("{} with {} stars at ({:.0f}, {:.0f}) where there is none", name_of(distortion.kind), distortion.stars, x, y);
            }
            if (distortion.kind != icon->kind || distortion.stars != icon->stars){
                return std::format(
                    "{} with {} stars at ({:.0f}, {:.0f}), not {} with {}",
                    name_of(distortion.kind), distortion.stars, x, y, name_of(icon->kind), icon->stars
                );
            }
            missing.erase(icon);
        }
        for (const Icon& icon : missing){
            if (!icon.hidden || as_it_is){
                return std::format("none at ({:.0f}, {:.0f})", icon.x, icon.y);
            }
        }
        return true;
    }

    MapCase m_test;
};


struct PanelCase{
    std::string path;
    std::optional<DistortionKind> kind;
    int stars = 0;
    int level = 0;
};

const std::vector<PanelCase> PANEL_CASES{
    {"WeatherDetector/rain_hyperspace_wild_zone_True.png", DistortionKind::WILD, 4, 170},
    //  The player may not enter it yet.
    {"WeatherDetector/cloudy_hyperspace_rogue_mega_arena_True.png", DistortionKind::ARENA, 0, 0},
    {"WeatherDetector/clear_overview_True.png", std::nullopt},
    //  Panels of other places.
    {"WeatherDetector/rain_wild_zone_6_True.png", std::nullopt},
    {"WeatherDetector/cloudy_zoomed_1_True.png", std::nullopt},
    {"MapDetector/hyperspace_True.png", std::nullopt},
};

class PanelTest : public PictureTest{
public:
    explicit PanelTest(const PanelCase& test)
        : PictureTest("DistortionPanel", test.path, true)
        , m_test(test)
    {}

protected:
    virtual UnitTestResult check(Logger& logger, const ImageRGB32& screen, bool) const override{
        const std::optional<DistortionPanel> panel = read_distortion_panel(logger, screen);
        if (panel.has_value() != m_test.kind.has_value()){
            return panel ? "a panel where there is none" : "no panel";
        }
        if (panel && (panel->kind != *m_test.kind || panel->stars != m_test.stars || panel->level != m_test.level)){
            return std::format("{} with {} stars, level {}", name_of(panel->kind), panel->stars, panel->level);
        }
        return true;
    }

private:
    PanelCase m_test;
};


//  Some distortions come back at the same spot. So pictures from different days,
//  and of different zooms, have to give the same place in the city. Where the
//  player stands comes from laying the map of the picture over the city's plan.
struct SpotCase{
    std::string path;
    Place player;
    //  In metres, as the player's.
    std::vector<Place> spots;
};

constexpr Place SPOT_A{149.9, 209.8};
constexpr Place SPOT_B{200.9, 274.1};
constexpr Place SPOT_C{219.9, 144.8};
constexpr Place SPOT_D{352.6, 430.5};
constexpr Place SPOT_E{360.6, 249.0};

const std::vector<SpotCase> SPOT_CASES{
    {"WeatherDetector/rain_1_True.png", {69.1, 321.8}, {SPOT_A}},
    {"WeatherDetector/fog_1_True.png", {69.1, 321.8}, {SPOT_A, SPOT_E}},
    {"WeatherDetector/rainbow_1_True.png", {69.1, 321.8}, {SPOT_B}},
    {"WeatherDetector/sunny_3_True.png", {68.9, 321.7}, {SPOT_D}},
    {"WeatherDetector/clear_overview_True.png", {854.4, 254.1}, {SPOT_D}},
    {"WeatherDetector/clear_2_True.png", {343.7, 230.8}, {SPOT_B}},
    {"WeatherDetector/clear_dark_2_True.png", {344.1, 231.3}, {SPOT_C, SPOT_E}},
    {"WeatherDetector/clear_dark_1_True.png", {343.9, 231.2}, {SPOT_E}},
    {"WeatherDetector/rain_hyperspace_wild_zone_True.png", {340.0, 227.6}, {SPOT_A, SPOT_C, SPOT_E}},
};

class SpotTest : public PictureTest{
public:
    explicit SpotTest(const SpotCase& test)
        : PictureTest("DistortionSpot", test.path, false)
        , m_test(test)
    {}

protected:
    virtual UnitTestResult check(Logger& logger, const ImageRGB32& screen, bool) const override{
        const std::optional<MapArrow> arrow = read_map_arrow(screen);
        const std::optional<MapZoom> zoom = read_map_zoom(screen);
        if (!arrow || !zoom){
            return "no arrow or no zoom";
        }
        std::vector<Place> places;
        for (const Distortion& distortion : read_distortions(screen)){
            const MapDistance distance = distance_on_map(*arrow, distortion.x, distortion.y, *zoom);
            places.push_back({m_test.player.x + distance.right, m_test.player.y + distance.down});
        }
        for (const Place& spot : m_test.spots){
            double away = 1000;
            for (const Place& place : places){
                away = std::min(away, std::hypot(place.x - spot.x, place.y - spot.y));
            }
            logger.log(std::format("{:.2f} m from ({:.1f}, {:.1f})", away, spot.x, spot.y));
            if (away > 1.5){
                return std::format("nothing within {:.1f} m of ({:.1f}, {:.1f})", away, spot.x, spot.y);
            }
        }
        return true;
    }

private:
    SpotCase m_test;
};


class DistanceTest : public UnitTest{
public:
    DistanceTest()
        : UnitTest("PokemonLZA::MapDistance")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        MapArrow arrow;
        arrow.x = 0.5;
        arrow.y = 0.5;
        //  320 pixels to the right and as many up.
        const MapDistance distance = distance_on_map(arrow, 1280. / 1920, 220. / 1080, MapZoom::MIDDLE);
        if (std::abs(distance.right - 100) > 0.01 || std::abs(distance.down + 100) > 0.01){
            return std::format("({:.2f}, {:.2f})", distance.right, distance.down);
        }
        if (between(distance.bearing(), 45) > 0.01 || std::abs(distance.metres() - 141.42) > 0.01){
            return std::format("{:.2f} degrees, {:.2f} m", distance.bearing(), distance.metres());
        }
        return std::abs(distance_on_map(arrow, 1, 0.5, MapZoom::WIDE).right - 600) < 0.01;
    }
};


class HyperspacePlaceTest : public PictureTest{
public:
    explicit HyperspacePlaceTest(std::string path)
        : PictureTest("HyperspacePlace", std::move(path), true)
    {}

protected:
    virtual UnitTestResult check(Logger&, const ImageRGB32& screen, bool) const override{
        const std::optional<HyperspacePlace> place = read_hyperspace_place(screen);
        if (!place){
            return "no place";
        }
        if (!place->portal_seen){
            return "no portal";
        }
        if (std::hypot(place->from_portal.right + 37.3, place->from_portal.down + 37.3) > 1.5){
            return std::format("({:.1f}, {:.1f}) m from the portal", place->from_portal.right, place->from_portal.down);
        }
        return true;
    }
};


class CityIsNotHyperspaceTest : public PictureTest{
public:
    CityIsNotHyperspaceTest()
        : PictureTest("HyperspacePlace", "WeatherDetector/rain_1_True.png", true)
    {}

protected:
    virtual UnitTestResult check(Logger&, const ImageRGB32& screen, bool) const override{
        return read_hyperspace_place(screen) ? UnitTestResult("a place in Hyperspace on the map of the city") : UnitTestResult(true);
    }
};


//  While the map zooms, the green part of the bar is between two stops.
class MovingZoomTest : public PictureTest{
public:
    MovingZoomTest()
        : PictureTest("MovingZoom", "WeatherDetector/rain_1_True.png", false)
    {}

protected:
    virtual UnitTestResult check(Logger&, const ImageRGB32& screen, bool) const override{
        ImageRGB32 moving = screen.copy();
        for (size_t x = 1844; x < 1862; x++){
            for (size_t y = 36; y < 78; y++){
                moving.pixel(x, y) = screen.pixel(x, y < 46 ? 30 : y - 9);
            }
        }
        if (read_map_zoom(moving)){
            return "a zoom";
        }
        return read_hyperspace_place(moving) ? UnitTestResult("a place in Hyperspace on the map of the city") : UnitTestResult(true);
    }
};


//  The icon of a cafe, black inside, over a part of the four stars of a
//  distortion. They are read as four or not at all.
class CoveredStarsTest : public PictureTest{
public:
    CoveredStarsTest()
        : PictureTest("DistortionCoveredStars", "WeatherDetector/clear_overview_True.png", false)
    {}

protected:
    virtual UnitTestResult check(Logger&, const ImageRGB32& screen, bool) const override{
        constexpr int CAFE_X = 97;
        constexpr int CAFE_Y = 601;
        constexpr int ICON_X = 1032;
        constexpr int ICON_Y = 791;
        constexpr int RADIUS = 32;
        int found = 0;
        for (int down = 14; down <= 63; down += 7){
            for (int right = -42; right <= 42; right += 14){
                ImageRGB32 covered = screen.copy();
                for (int y = -RADIUS; y <= RADIUS; y++){
                    for (int x = -RADIUS; x <= RADIUS; x++){
                        if (x * x + y * y <= RADIUS * RADIUS){
                            covered.pixel((size_t)(ICON_X + right + x), (size_t)(ICON_Y + down + y)) =
                                screen.pixel((size_t)(CAFE_X + x), (size_t)(CAFE_Y + y));
                        }
                    }
                }
                for (const Distortion& distortion : read_distortions(covered)){
                    if (std::hypot(distortion.x * 1920 - ICON_X, distortion.y * 1080 - ICON_Y) > 5){
                        continue;
                    }
                    found++;
                    if (distortion.stars != 0 && distortion.stars != 4){
                        return std::format("{} stars with a cafe at ({}, {}) over them", distortion.stars, right, down);
                    }
                }
            }
        }
        return found >= 10 ? UnitTestResult(true) : UnitTestResult(std::format("found only {} times", found));
    }
};


//  The ring of the cursor, moved over the arrow.
class ArrowUnderCursorTest : public PictureTest{
public:
    ArrowUnderCursorTest()
        : PictureTest("MapArrowUnderCursor", "MapDetector/hyperspace_True.png", false)
    {}

protected:
    virtual UnitTestResult check(Logger&, const ImageRGB32& screen, bool) const override{
        constexpr int RING_X = 960;
        constexpr int RING_Y = 540;
        constexpr int ARROW_X = 841;
        constexpr int ARROW_Y = 420;
        std::vector<std::pair<int, int>> ring;
        for (int y = -66; y <= 66; y++){
            for (int x = -66; x <= 66; x++){
                const Color color(screen.pixel((size_t)(RING_X + x), (size_t)(RING_Y + y)));
                if (std::hypot(x, y) > 48 && std::min({color.red(), color.green(), color.blue()}) < 150 && color.red() > color.green() + 70){
                    ring.emplace_back(x, y);
                }
            }
        }
        //  Where the arrow is from the middle of the ring.
        for (const auto& [right, down] : std::vector<std::pair<int, int>>{
            {40, 0}, {38, 14}, {20, 35}, {0, 40}, {-20, 35}, {-38, 14}, {-40, 0}, {-38, -14}, {-31, -26}, {-20, -35}, {-7, -39}, {20, -35},
        }){
            ImageRGB32 covered = screen.copy();
            for (const auto& [x, y] : ring){
                covered.pixel((size_t)(ARROW_X - right + x), (size_t)(ARROW_Y - down + y)) = screen.pixel((size_t)(RING_X + x), (size_t)(RING_Y + y));
            }
            const std::optional<MapArrow> arrow = read_map_arrow(covered);
            if (!arrow){
                return std::format("no arrow at ({}, {})", right, down);
            }
            if (between(95, arrow->heading) > 8 || std::hypot(arrow->x * 1920 - ARROW_X, arrow->y * 1080 - ARROW_Y) > 4){
                return std::format(
                    "({:.1f}, {:.1f}) and {:.0f} degrees at ({}, {})",
                    arrow->x * 1920, arrow->y * 1080, arrow->heading, right, down
                );
            }
        }
        return true;
    }
};


//  No picture shows the switch turned on, so its knob is painted at the other end.
class SwitchTest : public PictureTest{
public:
    SwitchTest()
        : PictureTest("DistortionsOnly", "WeatherDetector/rain_1_True.png", false)
    {}

protected:
    virtual UnitTestResult check(Logger&, const ImageRGB32& screen, bool) const override{
        ImageRGB32 on = screen.copy();
        for (size_t y = 1027; y <= 1048; y++){
            for (size_t x = 163; x <= 184; x++){
                on.pixel(x + 24, y) = screen.pixel(x, y);
                on.pixel(x, y) = screen.pixel(x + 20, y);
            }
        }
        for (const Card& card : CARDS){
            if (read_distortions_only(through(card, on)) != std::optional<bool>(true)){
                return std::format("{}: not on", card.name);
            }
        }
        //  The Minus button is not there.
        for (size_t y = 1020; y <= 1056; y++){
            for (size_t x = 44; x <= 82; x++){
                on.pixel(x, y) = screen.pixel(x + 1000, y);
            }
        }
        return read_distortions_only(on) ? UnitTestResult("a switch without its button") : UnitTestResult(true);
    }
};


//  Other screens, and the map dimmed behind a card.
class NoMapTest : public PictureTest{
public:
    explicit NoMapTest(std::string path)
        : PictureTest("DistortionNoMap", std::move(path), true)
    {}

protected:
    virtual UnitTestResult check(Logger& logger, const ImageRGB32& screen, bool) const override{
        if (!read_distortions(screen).empty()){
            return "a distortion";
        }
        if (read_map_arrow(screen)){
            return "an arrow";
        }
        if (read_distortion_panel(logger, screen)){
            return "a panel";
        }
        if (read_distortions_only(screen)){
            return "a switch";
        }
        return true;
    }
};


} // namespace


void add_tests_DistortionReader(UnitTestDatabase& database){
    for (const MapCase& test : MAP_CASES){
        database.add<MapTest>(test);
    }
    for (const PanelCase& test : PANEL_CASES){
        database.add<PanelTest>(test);
    }
    for (const SpotCase& test : SPOT_CASES){
        database.add<SpotTest>(test);
    }
    database.add<DistanceTest>();
    database.add<HyperspacePlaceTest>("MapDetector/hyperspace_True.png");
    database.add<HyperspacePlaceTest>("MapDetector/hyperspace_2_True.png");
    database.add<SwitchTest>();
    database.add<CityIsNotHyperspaceTest>();
    database.add<MovingZoomTest>();
    database.add<CoveredStarsTest>();
    database.add<ArrowUnderCursorTest>();
    for (const char* path : {
        "AutoStoryScreenEvents/it_0302b_map_missions_card.png",
        "AutoStoryScreenEvents/it_0308_zone1_road_no_battle.png",
        "AlertEyeDetector/zone_17_chespin_alert_True.png",
        "MainMenuDetector/mac_main_menu_True.png",
    }){
        database.add<NoMapTest>(path);
    }
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
