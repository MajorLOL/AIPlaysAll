/*  PokemonLZA - Tests of what the story pilot reads
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The minimap, the marker of the mission and the bar of the full map, on
 *  console pictures from CommandLineTests/PokemonLZA/.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_Inference_Tests.h"
#include "PokemonLZA_MinimapReader.h"
#include "PokemonLZA_MissionMarkerReader.h"
#include "PokemonLZA_TrackedMissionReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

ImageRGB32 picture(const std::string& path){
    return load_test_image("PokemonLZA/" + path);
}

double between(double from, double to){
    return std::abs(std::remainder(to - from, 360.0));
}


struct MinimapCase{
    std::string path;
    bool shows = true;
    bool night = false;
    //  Degrees; none = not looked at.
    std::optional<double> camera = std::nullopt;
    std::optional<double> player = std::nullopt;
    //  Degrees, and whether it is on the map; none = no mission.
    std::optional<double> mission = std::nullopt;
    bool mission_on_map = false;
    size_t gates = 0;
    size_t lifts = 0;
    struct Ground{
        int east;
        int south;
        MinimapGround ground;
    };
    std::vector<Ground> ground = {};
};

const std::vector<MinimapCase> MINIMAP_CASES{
    {
        .path = "AutoStoryScreenEvents/it_0308_zone1_road_no_battle.png",
        .camera = 293.4, .player = 299.4, .mission = 250.8, .mission_on_map = true, .gates = 1,
    },
    {
        .path = "AutoStoryStarts/Spanish_0306_start.png",
        .camera = 324.2, .player = 324.8, .mission = 226.7,
    },
    //  The marker of the mission lies over a part of the view.
    {
        .path = "AutoStoryStarts/Spanish_0307_start.png",
        .camera = 248.5, .mission = 249, .mission_on_map = true,
    },
    {
        .path = "PartyBarDetector/party5_slot0_selected.png",
        .camera = 274.8, .player = 277.0, .mission = 246.1, .mission_on_map = true, .gates = 1,
    },
    {
        .path = "OverworldPartySelectionDetector/mac_zone_10_0_5.png",
        .camera = 64.0, .player = 243.0,
    },
    {
        .path = "AlertEyeDetector/zone_6_houndour_5_True.png",
        .camera = 18.2, .player = 198.6, .gates = 1, .lifts = 1,
        .ground = {{0, -20, MinimapGround::ZONE}, {30, 20, MinimapGround::BUILDING}, {54, 5, MinimapGround::OUTSIDE}},
    },
    //  A wild Pokemon sees the player: the rim glows, and colors what is near it.
    {
        .path = "AlertEyeDetector/zone_6_alpha_houndour_1_True.png",
        .camera = 17.4, .player = 15.0, .gates = 1, .lifts = 1,
        .ground = {{-20, 20, MinimapGround::ZONE}, {20, 5, MinimapGround::BUILDING}, {45, 5, MinimapGround::UNKNOWN}, {0, 48, MinimapGround::UNKNOWN}},
    },
    {
        .path = "AlertEyeDetector/zone_17_chespin_alert_True.png",
        .night = true, .camera = 31.7, .player = 22.1, .gates = 2,
        .ground = {
            {5, 10, MinimapGround::ZONE}, {-20, -30, MinimapGround::BUILDING}, {-37, 10, MinimapGround::BUILDING}, {-38, 19, MinimapGround::BATTLE},
            {-20, 2, MinimapGround::STREET}, {30, 25, MinimapGround::BUILDING},
        },
    },
    {
        .path = "AlertEyeDetector/zone_15_pumpkaboo_alpha_alert_True.png",
        .night = true, .camera = 315.1, .player = 332.9, .gates = 1,
    },
    {
        .path = "AlertEyeDetector/InitialFrames/zone_6_1_False.png",
        .night = true, .camera = 14.2, .player = 12.7, .gates = 1, .lifts = 1,
        .ground = {{-30, 10, MinimapGround::ZONE}, {20, 0, MinimapGround::BUILDING}, {50, 0, MinimapGround::OUTSIDE}},
    },
    {.path = "AutoStoryDialogChoices/elevator_3rows_row0.png", .shows = false},
    {.path = "AutoStoryDetectors/Zone1Map/at_north_fence.png", .shows = false},
    {.path = "MapDetector/hyperspace_True.png", .shows = false},
};

UnitTestResult check_direction(const char* name, const std::optional<double>& expected, const std::optional<double>& read){
    constexpr double MOST = 4;
    if (!expected){
        return true;
    }
    if (!read){
        return std::format("no direction for the {}", name);
    }
    if (between(*expected, *read) > MOST){
        return std::format("the {} looks to {:.1f}, not {:.1f}", name, *read, *expected);
    }
    return true;
}

class MinimapTest : public ImageUnitTest{
public:
    explicit MinimapTest(const MinimapCase& test)
        : ImageUnitTest("PokemonLZA::Minimap - " + test.path, {"PokemonLZA/" + test.path})
        , m_test(test)
    {}
    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        const std::optional<MinimapView> view = read_minimap(images[0]);
        if (view.has_value() != m_test.shows){
            return view ? "a minimap where there is none" : "no minimap";
        }
        if (!view){
            return true;
        }
        if (view->night != m_test.night){
            return view->night ? "night, but it is day" : "day, but it is night";
        }
        if (UnitTestResult result = check_direction("camera", m_test.camera, view->camera); result.result != UnitTestResult::PASSED){
            return result;
        }
        if (UnitTestResult result = check_direction("player", m_test.player, view->player); result.result != UnitTestResult::PASSED){
            return result;
        }
        if (view->mission.has_value() != m_test.mission.has_value()){
            return view->mission ? "a mission where there is none" : "no mission";
        }
        if (view->mission){
            if (UnitTestResult result = check_direction("mission", m_test.mission, view->mission->bearing()); result.result != UnitTestResult::PASSED){
                return result;
            }
            if (view->mission->on_map != m_test.mission_on_map){
                return view->mission->on_map ? "the mission is on the map, not on the rim" : "the mission is on the rim, not on the map";
            }
        }
        if (view->gates.size() != m_test.gates){
            return std::format("{} gates, not {}", view->gates.size(), m_test.gates);
        }
        if (view->lifts.size() != m_test.lifts){
            return std::format("{} lifts, not {}", view->lifts.size(), m_test.lifts);
        }
        for (const MinimapCase::Ground& expected : m_test.ground){
            const MinimapGround ground = view->at(expected.east, expected.south);
            if (ground != expected.ground){
                return std::format("ground {} at ({}, {}), not {}", (int)ground, expected.east, expected.south, (int)expected.ground);
            }
        }
        return true;
    }
private:
    MinimapCase m_test;
};


struct MarkerCase{
    std::string path;
    bool with_minimap;
    //  Degrees to the right; none = no marker.
    std::optional<double> turn;
    bool at_edge = false;
};

const std::vector<MarkerCase> MARKER_CASES{
    {"AutoStoryScreenEvents/it_0308b_zone_pillar_no_battle.png", true, -23},
    {"AutoStoryScreenEvents/it_0308_zone1_road_no_battle.png", true, -42, true},
    {"AutoStoryStarts/Spanish_0305_start.png", true, -5},
    {"AutoStoryStarts/Spanish_0306_start.png", true, -98, true},
    {"AutoStoryStarts/Italian_zone1_rocks.png", true, -16},
    {"PartyBarDetector/party5_slot0_sent_out.png", true, -5},
    {"OverworldPartySelectionDetector/mac_zone_10_0_5.png", true, std::nullopt},
    {"AlertEyeDetector/zone_6_houndour_5_True.png", true, std::nullopt},
    {"AutoStoryDialogChoices/elevator_3rows_row0.png", false, std::nullopt},
};

class MarkerTest : public ImageUnitTest{
public:
    explicit MarkerTest(const MarkerCase& test)
        : ImageUnitTest("PokemonLZA::MissionMarker - " + test.path, {"PokemonLZA/" + test.path})
        , m_test(test)
    {}
    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        const std::optional<MissionMarker> marker = read_mission_marker(images[0], m_test.with_minimap);
        if (marker.has_value() != m_test.turn.has_value()){
            return marker ? std::format("a marker at ({:.0f}, {:.0f}) where there is none", marker->x, marker->y) : std::string("no marker");
        }
        if (!marker){
            return true;
        }
        if (between(marker->turn, *m_test.turn) > 4){
            return std::format("{:.1f} degrees to turn, not {:.1f}", marker->turn, *m_test.turn);
        }
        if (marker->at_edge != m_test.at_edge){
            return marker->at_edge ? "at the edge" : "not at the edge";
        }
        return true;
    }
private:
    MarkerCase m_test;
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
    return card.height == result.height() ? std::move(result) : result.scale_to(card.height * 16 / 9, card.height);
}

//  A test on a picture with something painted on it: also through every card.
UnitTestResult check_through_cards(const ImageRGB32& screen, UnitTestResult (*check)(const ImageViewRGB32&)){
    UnitTestResult result = check(screen);
    if (result.result != UnitTestResult::PASSED){
        return result;
    }
    for (const Card& card : CARDS){
        result = check(through(card, screen));
        if (result.result != UnitTestResult::PASSED){
            return std::format("{}: {}", card.name, result.message);
        }
    }
    return true;
}


//  No picture of the city has shown a followed mission of Mega Dimension yet,
//  so its marker is painted on one, with the shape and the colors of the large
//  map: a diamond, purple at the top and blue at the bottom.
void paint_hyperspace_marker(ImageRGB32& image, int middle_x, int middle_y, int flag_left, int flag_top){
    const auto paint = [&](int x, int y, int r, int g, int b){
        image.pixel((size_t)(middle_x + x), (size_t)(middle_y + y)) = (uint32_t)Color((uint8_t)r, (uint8_t)g, (uint8_t)b);
    };
    for (int y = -23; y <= 23; y++){
        for (int x = -23; x <= 23; x++){
            const int away = std::abs(x) + std::abs(y);
            const bool bang = std::abs(x) <= 2 && ((y >= -11 && y <= 3) || (y >= 7 && y <= 12));
            if (bang || (away > 20 && away <= 23)){
                paint(x, y, 255, 255, 255);
            }else if (away <= 20){
                paint(x, y, 158 - 4 * y, 165 + y, 255);
            }
        }
    }
    for (int y = 0; y < 26; y++){
        for (int x = 0; x < 18; x++){
            paint(flag_left + x, flag_top + y, 190, 227, 45);
        }
    }
}

class HyperspaceMarkerTest : public UnitTest{
public:
    HyperspaceMarkerTest()
        : UnitTest("PokemonLZA::MissionMarker - a mission of Mega Dimension, painted")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        ImageRGB32 screen = picture("OverworldPartySelectionDetector/mac_zone_10_0_5.png");
        paint_hyperspace_marker(screen, 140, 230, 12, -26);
        paint_hyperspace_marker(screen, 1200, 500, 8, -24);
        return check_through_cards(screen, check);
    }
private:
    static UnitTestResult check(const ImageViewRGB32& screen){
        const std::optional<MinimapView> view = read_minimap(screen);
        if (!view || !view->mission){
            return "no mission on the minimap";
        }
        if (!view->mission->hyperspace || !view->mission->on_map){
            return view->mission->on_map ? "read as a mission of the main story" : "the mission is on the rim, not on the map";
        }
        //  Its tail ends 38 pixels lower; 2 pixels are a metre.
        if (std::hypot(view->mission->east + 20, view->mission->south - 43.5) > 2){
            return std::format("the mission is at ({:.1f}, {:.1f})", view->mission->east, view->mission->south);
        }
        const std::optional<MissionMarker> marker = read_mission_marker(screen, true);
        if (!marker || !marker->hyperspace){
            return marker ? "the marker is one of the main story" : "no marker";
        }
        if (std::hypot(marker->x - 1200, marker->y - 500) > 3){
            return std::format("the marker is at ({:.1f}, {:.1f})", marker->x, marker->y);
        }
        return true;
    }
};


//  The minimap reads the same through every card.
class CardTest : public UnitTest{
public:
    CardTest(const Card& card, const std::string& path)
        : UnitTest(std::format("PokemonLZA::Minimap - {}, {}", card.name, path))
        , m_card(card)
        , m_path(path)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const ImageRGB32 screen = picture(m_path);
        const std::optional<MinimapView> plain = read_minimap(screen);
        const std::optional<MinimapView> other = read_minimap(through(m_card, screen));
        if (!plain || !other){
            return "no minimap";
        }
        if (plain->night != other->night){
            return "day and night differ";
        }
        if (!plain->camera || !other->camera || std::abs(std::remainder(*plain->camera - *other->camera, 360.0)) > 8){
            return std::format("the camera: {:.0f}, not {:.0f}", other->camera.value_or(-1), plain->camera.value_or(-1));
        }
        if (plain->mission.has_value() != other->mission.has_value()){
            return "only one of them has a mission";
        }
        if (plain->mission && std::abs(std::remainder(plain->mission->bearing() - other->mission->bearing(), 360.0)) > 4){
            return std::format("the mission: {:.0f}, not {:.0f}", other->mission->bearing(), plain->mission->bearing());
        }
        //  Where a street turns into a wall or a wall into a street, there is no way.
        //  (Not grass: a card with a high contrast makes it the color of a building.)
        const auto walkable = [](MinimapGround ground){
            return ground == MinimapGround::STREET || ground == MinimapGround::ZONE || ground == MinimapGround::BATTLE;
        };
        const auto solid = [](MinimapGround ground){
            return ground == MinimapGround::BUILDING || ground == MinimapGround::OUTSIDE;
        };
        size_t known = 0;
        size_t wrong = 0;
        size_t lost = 0;
        for (size_t c = 0; c < plain->ground.size(); c++){
            const MinimapGround was = plain->ground[c];
            const MinimapGround is = other->ground[c];
            if (walkable(was) || solid(was)){
                known++;
                wrong += walkable(was) ? solid(is) : walkable(is);
                lost += is == MinimapGround::UNKNOWN;
            }
        }
        if (wrong * 20 > known || lost * 5 > known){
            return std::format("of {} cells {} read the wrong way round and {} not at all", known, wrong, lost);
        }
        return true;
    }
private:
    Card m_card;
    std::string m_path;
};

//  Blue windows where the map has its arrow and its "N" are no map, through any card.
class NoMinimapTest : public UnitTest{
public:
    explicit NoMinimapTest(const std::string& path)
        : UnitTest("PokemonLZA::Minimap - none, " + path)
        , m_path(path)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const ImageRGB32 screen = picture(m_path);
        MinimapDetector detector;
        for (const Card& card : CARDS){
            const ImageRGB32 shown = through(card, screen);
            if (read_minimap(shown) || detector.detect(shown)){
                return std::format("a minimap, {}", card.name);
            }
        }
        return true;
    }
private:
    std::string m_path;
};

//  A marker by day, painted on another picture with its middle at (`to_x`, `to_y`).
//  `shown` makes of its color there what the picture shows.
template <typename Shown>
void paint_marker(ImageRGB32& screen, int to_x, int to_y, Shown&& shown){
    const ImageRGB32 marker = picture("AutoStoryScreenEvents/it_0308_zone1_road_no_battle.png");
    for (int y = -26; y <= 38; y++){
        for (int x = -22; x <= 26; x++){
            const bool hexagon = std::abs(x) <= 22 && std::abs(y) <= 25 - std::abs(x) * 0.55;
            const bool flag = x >= 6 && y <= 4;
            const bool tail = y > 10 && std::abs(x) <= (39 - y) * 0.75;
            if (hexagon || flag || tail){
                uint32_t& pixel = screen.pixel((size_t)(to_x + x), (size_t)(to_y + y));
                pixel = shown(to_x + x, to_y + y, Color(marker.pixel((size_t)(74 + x), (size_t)(180 + y))), Color(pixel));
            }
        }
    }
}

//  `view` (0 to 1) of the view's blue over a color.
uint32_t under_blue(Color color, double view, int red, int green, int blue){
    const auto mixed = [&](int from, int to){
        return (uint8_t)std::clamp(from + view * (to - from), 0.0, 255.0);
    };
    return combine_rgb(mixed(color.red(), red), mixed(color.green(), green), mixed(color.blue(), blue));
}

//  At night the view of the camera colors the marker of a mission ahead much more
//  than by day. No picture has shown that yet: a marker by day is painted on
//  one, with half of the view's blue over it.
class NightMarkerTest : public UnitTest{
public:
    NightMarkerTest()
        : UnitTest("PokemonLZA::Minimap - a mission ahead at night, painted")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        ImageRGB32 screen = picture("AlertEyeDetector/InitialFrames/zone_6_1_False.png");
        paint_marker(screen, 190, 105, [](int, int, Color marker, Color){
            return under_blue(marker, 0.5, 115, 210, 255);
        });
        return check_through_cards(screen, check);
    }
private:
    static UnitTestResult check(const ImageViewRGB32& screen){
        const std::optional<MinimapView> view = read_minimap(screen);
        if (!view || !view->mission){
            return view ? "no mission" : "no minimap";
        }
        if (!view->night || !view->mission->on_map || std::hypot(view->mission->east - 5, view->mission->south + 19) > 3){
            return std::format("the mission is at ({:.1f}, {:.1f})", view->mission->east, view->mission->south);
        }
        return true;
    }
};

//  By day the view is as strong as that beside the player, and their arrow lies
//  over the marker. The program stood 33 m from the mission once and saw no
//  marker (a tester's log of 31 December 2026). This is that picture, painted.
class BesidePlayerTest : public UnitTest{
public:
    BesidePlayerTest()
        : UnitTest("PokemonLZA::Minimap - a mission under the player's arrow, painted")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        ImageRGB32 screen = picture("AlertEyeDetector/zone_17_burrow_alert_True.png");
        //  The view goes to 33 degrees there.
        paint_marker(screen, 199, 161, [](int x, int y, Color marker, Color was){
            const double east = x - 180;
            const double north = 181 - y;
            if (std::hypot(east, north) < 22 && was.red() < 110 && was.blue() > 200){
                return (uint32_t)was;
            }
            const double aside = std::atan2(east, north) * 180 / std::numbers::pi - 33;
            return std::abs(aside) > 30 ? (uint32_t)marker : under_blue(marker, 0.47, 75, 210, 320);
        });
        return check_through_cards(screen, check);
    }
private:
    static UnitTestResult check(const ImageViewRGB32& screen){
        const std::optional<MinimapView> view = read_minimap(screen);
        if (!view || !view->mission){
            return view ? "no mission" : "no minimap";
        }
        if (view->night || !view->mission->on_map || std::hypot(view->mission->east - 9.5, view->mission->south - 9) > 3){
            return std::format("the mission is at ({:.1f}, {:.1f})", view->mission->east, view->mission->south);
        }
        return true;
    }
};

//  A mission in the north has its marker over the "N", by which the map is known.
class NorthTest : public UnitTest{
public:
    explicit NorthTest(const std::string& path)
        : UnitTest("PokemonLZA::Minimap - a mission in the north, " + path)
        , m_path(path)
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        return run_with_test_image_distortions(logger, scope, name(), [this]{ return check(); });
    }
private:
    UnitTestResult check() const{
        const ImageRGB32 marker = picture("AutoStoryStarts/Spanish_0306_start.png");
        const ImageRGB32 screen = picture(m_path);
        const std::optional<MinimapView> plain = read_minimap(screen);
        for (const int degrees : {-10, -4, 0, 4, 10}){
            ImageRGB32 with = screen.copy();
            const double radians = degrees * std::numbers::pi / 180;
            const int to_x = (int)std::lround(180 + 119.5 * std::sin(radians));
            const int to_y = (int)std::lround(181 - 119.5 * std::cos(radians));
            for (int y = -25; y <= 23; y++){
                for (int x = -20; x <= 24; x++){
                    const bool hexagon = std::abs(x) <= 20 && std::abs(y) <= 22 - std::abs(x) * 0.55;
                    const bool flag = x >= 6 && y <= 4;
                    if (hexagon || flag){
                        with.pixel((size_t)(to_x + x), (size_t)(to_y + y)) = marker.pixel((size_t)(93 + x), (size_t)(263 + y));
                    }
                }
            }
            const std::optional<MinimapView> view = read_minimap(with);
            if (!view || !view->mission){
                return std::format("{} at {} degrees", view ? "no mission" : "no minimap", degrees);
            }
            if (std::abs(std::remainder(view->mission->bearing() - degrees, 360.0)) > 3 || view->night != plain->night){
                return std::format("{:.0f} instead of {} degrees{}", view->mission->bearing(), degrees, view->night != plain->night ? ", and day for night" : "");
            }
        }
        return true;
    }

    std::string m_path;
};


struct TrackedCase{
    std::string path;
    TrackedMission tracked;
};

const std::vector<TrackedCase> TRACKED_CASES{
    {"AutoStoryDetectors/Zone1Map/at_north_fence.png", TrackedMission::MAIN},
    {"WeatherDetector/clear_dark_map_True.png", TrackedMission::MAIN},
    {"WeatherDetector/japanese_clear_2_True.jpg", TrackedMission::MAIN},
    {"WeatherDetector/clear_dark_1_True.png", TrackedMission::SIDE},
    {"MapDetector/hyperspace_True.png", TrackedMission::HYPERSPACE},
    {"WeatherDetector/clear_overview_True.png", TrackedMission::HYPERSPACE},
    {"WeatherDetector/sunny_wild_zone_8_True.png", TrackedMission::NONE},
    {"WeatherDetector/french_clear_place_centrale_True.png", TrackedMission::NONE},
    {"MapDetector/hyperspace_2_True.png", TrackedMission::NONE},
};

class TrackedTest : public ImageUnitTest{
public:
    explicit TrackedTest(const TrackedCase& test)
        : ImageUnitTest("PokemonLZA::TrackedMission - " + test.path, {"PokemonLZA/" + test.path})
        , m_test(test)
    {}
    virtual UnitTestResult run_on_images(
        Logger&, CancellableScope&, const std::vector<ImageRGB32>& images
    ) const override{
        const ImageRGB32& screen = images[0];
        if (!map_header_shows(screen)){
            return "the map does not read as open";
        }
        const TrackedMission tracked = read_tracked_mission(screen);
        if (tracked != m_test.tracked){
            return std::format("read as {}, not {}", (int)tracked, (int)m_test.tracked);
        }
        return true;
    }
private:
    TrackedCase m_test;
};

} // namespace


void add_tests_PilotReaders(UnitTestDatabase& database){
    for (const MinimapCase& test : MINIMAP_CASES){
        database.add<MinimapTest>(test);
    }
    for (const Card& card : CARDS){
        for (const std::string path : {
            "AutoStoryStarts/Spanish_0306_start.png",
            "AlertEyeDetector/InitialFrames/Zone_6_2_False.png",
            "AlertEyeDetector/InitialFrames/zone_6_1_False.png",
            "AlertEyeDetector/zone_17_chespin_alert_True.png",
            //  A zone so green that a cheap card cuts it off.
            "AlertEyeDetector/zone_20_carbink_barbaracle_alert_True.png",
            //  The rim glows.
            "AlertEyeDetector/zone_6_alpha_houndour_1_True.png",
        }){
            database.add<CardTest>(card, path);
        }
    }
    for (const std::string path : {
        "AutoStoryScreenEvents/it_0302b_battle_no_lock_on.png",
        "AutoStoryScreenEvents/de_0302b_battle_frame1_no_hint.png",
        "AutoStoryScreenEvents/it_0102_parla_talk_prompt.png",
    }){
        database.add<NoMinimapTest>(path);
    }
    database.add<NightMarkerTest>();
    database.add<BesidePlayerTest>();
    database.add<NorthTest>("AlertEyeDetector/zone_17_burrow_alert_True.png");
    database.add<NorthTest>("AlertEyeDetector/zone_17_chespin_alert_True.png");
    for (const MarkerCase& test : MARKER_CASES){
        database.add<MarkerTest>(test);
    }
    database.add<HyperspaceMarkerTest>();
    for (const TrackedCase& test : TRACKED_CASES){
        database.add<TrackedTest>(test);
    }
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
