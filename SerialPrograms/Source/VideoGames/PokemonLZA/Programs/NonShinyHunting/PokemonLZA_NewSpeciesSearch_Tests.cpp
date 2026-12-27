/*  PokemonLZA - New species search Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Name plates, drawn and on the test pictures, and the search in a made-up
 *  zone.
 *
 */

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "Tests/ImageUnitTest.h"
#include "VideoGames/PokemonLZA/Inference/PokemonLZA_LockTargetPlate.h"
#include "PokemonLZA_NewSpeciesSearch.h"
#include "PokemonLZA_NewSpeciesSearch_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

class SpeciesTest : public UnitTest{
public:
    using Check = UnitTestResult (*)();
    SpeciesTest(const std::string& name, Check check)
        : UnitTest("PokemonLZA::NewSpeciesSearch - " + name)
        , m_check(check)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        return m_check();
    }
private:
    Check m_check;
};


//  --- The plate ---

constexpr uint32_t WHITE = 0xffffffff;
constexpr uint32_t BAR_GREEN = 0xff2dc673;
constexpr uint32_t BAR_YELLOW = 0xffe6c832;
constexpr uint32_t BALL_RED = 0xffff6b6e;
constexpr uint32_t PALE_RED = 0xffb47078;
constexpr uint32_t GENDER_ORANGE = 0xffff7644;

struct Drawing{
    size_t height = 720;
    uint32_t ground = 0xff303a30;
    uint32_t bar = BAR_GREEN;
    //  In parts of the screen's width.
    double bar_width = 0.0557;
    double x = 0.48;
    double y = 0.39;
    bool level = true;
    bool name = true;
    bool gender = true;
    uint32_t ball = 0;
};

ImageRGB32 draw(const Drawing& drawing){
    const size_t width = drawing.height * 16 / 9;
    ImageRGB32 image(width, drawing.height);
    image.fill(drawing.ground);
    const double side = drawing.bar_width * (double)width;
    const double left = drawing.x * (double)width;
    const double top = drawing.y * (double)drawing.height;
    //  In widths of the bar from its top left corner, up is negative.
    const auto fill = [&](double x0, double y0, double x1, double y1, uint32_t colour){
        const auto column = [&](double part){ return (size_t)std::clamp(left + part * side, 0.0, (double)width); };
        const auto row = [&](double part){ return (size_t)std::clamp(top + part * side, 0.0, (double)drawing.height); };
        for (size_t y = row(y0); y < row(y1); y++){
            for (size_t x = column(x0); x < column(x1); x++){
                image.pixel(x, y) = colour;
            }
        }
    };
    //  Letters: strokes with ground in between.
    const auto letters = [&](double x0, double y0, double x1, double y1){
        for (double x = x0; x < x1; x += 0.09){
            fill(x, y0, x + 0.03, y1, WHITE);
        }
    };
    fill(0, 0, 1, 0.1, drawing.bar);
    if (drawing.level){
        letters(0, -0.74, 0.42, -0.57);
    }
    if (drawing.name){
        letters(0, -0.40, 0.95, -0.14);
    }
    if (drawing.gender){
        fill(0.62, -0.74, 0.74, -0.58, GENDER_ORANGE);
        fill(0.66, -0.70, 0.70, -0.62, WHITE);
    }
    if (drawing.ball != 0){
        fill(0.88, -0.75, 1.06, -0.66, drawing.ball);
        fill(0.88, -0.66, 1.06, -0.57, WHITE);
    }
    return image;
}

std::string name_of(PlateReading reading){
    switch (reading){
    case PlateReading::NO_PLATE:    return "no plate";
    case PlateReading::CAUGHT:      return "caught";
    case PlateReading::NOT_CAUGHT:  return "not caught";
    case PlateReading::UNSURE:      return "unsure";
    }
    return "?";
}

UnitTestResult plates(){
    struct Case{
        const char* what;
        Drawing drawing;
        PlateReading expected;
    };
    const Case CASES[] = {
        {"a caught one", {.ball = BALL_RED}, PlateReading::CAUGHT},
        {"a new one", {}, PlateReading::NOT_CAUGHT},
        {"a new one without a gender", {.gender = false}, PlateReading::NOT_CAUGHT},
        {"a new one at the bottom left", {.x = 0.05, .y = 0.60}, PlateReading::NOT_CAUGHT},
        {"a ball that is too pale", {.ball = PALE_RED}, PlateReading::UNSURE},
        {"a green bar on the map", {.level = false, .name = false, .gender = false}, PlateReading::NO_PLATE},
        {"a name without a level", {.level = false}, PlateReading::NO_PLATE},
        {"a level without a name", {.name = false}, PlateReading::NO_PLATE},
        {"a white page behind a green bar", {.ground = 0xffffffff}, PlateReading::NO_PLATE},
        {"the wide bar of a menu", {.bar_width = 0.068}, PlateReading::NO_PLATE},
        {"the bar of the player's own Pokemon", {.bar_width = 0.033}, PlateReading::NO_PLATE},
        {"a damaged one", {.bar = BAR_YELLOW}, PlateReading::NO_PLATE},
        {"a plate at the top edge", {.y = 0.05}, PlateReading::NO_PLATE},
        {"a plate at the right edge", {.x = 0.93}, PlateReading::NO_PLATE},
    };
    for (const size_t height : {720, 1080, 1440, 2160}){
        for (const Case& test : CASES){
            Drawing drawing = test.drawing;
            drawing.height = height;
            const PlateReading read = read_lock_target_plate(draw(drawing)).reading;
            if (read != test.expected){
                return std::format("{}, {} high: read {}, not {}", test.what, height, name_of(read), name_of(test.expected));
            }
        }
    }
    if (read_lock_target_plate(ImageRGB32()).reading != PlateReading::NO_PLATE){
        return "a plate in an empty picture";
    }
    return true;
}


struct PlatePicture{
    const char* file;
    PlateReading expected;
    //  Without the Poke Ball, as if it was not caught.
    bool hide_ball = false;
};
const PlatePicture PLATE_PICTURES[] = {
    //  Mareep, Lv. 3, caught before.
    {"PartyBarDetector/party5_slot0_selected.png", PlateReading::CAUGHT},
    {"PartyBarDetector/party5_slot0_selected.png", PlateReading::NOT_CAUGHT, true},
    //  Green bars that are no plate.
    {"MainMenuDetector/french_main_menu_True.png", PlateReading::NO_PLATE},
    {"MainMenuDetector/mac_main_menu_True.png", PlateReading::NO_PLATE},
    {"WeatherDetector/clear_dark_2_True.png", PlateReading::NO_PLATE},
    {"WeatherDetector/clear_wild_zone_1_2_True.png", PlateReading::NO_PLATE},
    {"WeatherDetector/clear_wild_zone_20_1_True.png", PlateReading::NO_PLATE},
    {"WeatherDetector/sunny_wild_zone_8_True.png", PlateReading::NO_PLATE},
};

class PlatePictureTest : public ImageUnitTest{
public:
    explicit PlatePictureTest(const PlatePicture& test)
        : ImageUnitTest(
            std::format("PokemonLZA::NewSpeciesSearch - {}{}", test.file, test.hide_ball ? " without the ball" : ""),
            {std::string("PokemonLZA/") + test.file}
        )
        , m_test(test)
    {}

protected:
    virtual UnitTestResult run_on_images(Logger&, CancellableScope&, const std::vector<ImageRGB32>& images) const override{
        ImageRGB32 image = images[0].copy();
        if (m_test.hide_ball){
            //  The wall beside the ball over it.
            const size_t width = image.width();
            const size_t height = image.height();
            const uint32_t wall = image.pixel(width * 5685 / 10000, height * 320 / 1000);
            for (size_t y = height * 300 / 1000; y < height * 346 / 1000; y++){
                for (size_t x = width * 551 / 1000; x < width * 567 / 1000; x++){
                    image.pixel(x, y) = wall;
                }
            }
        }
        const PlateReading read = read_lock_target_plate(image).reading;
        if (read != m_test.expected){
            return std::format("read {}, not {}", name_of(read), name_of(m_test.expected));
        }
        return true;
    }

private:
    PlatePicture m_test;
};


//  --- What a lock showed ---

UnitTestResult lock_verdicts(){
    using enum PlateReading;
    struct Case{
        const char* what;
        std::vector<PlateReading> looks;
        bool moves;
        TargetVerdict expected;
    };
    const Case CASES[] = {
        {"all new", {NOT_CAUGHT, NOT_CAUGHT, NOT_CAUGHT, NOT_CAUGHT}, true, TargetVerdict::NOT_CAUGHT},
        {"new, with looks between that saw no plate", {NOT_CAUGHT, NO_PLATE, NOT_CAUGHT, NOT_CAUGHT, NO_PLATE, NOT_CAUGHT}, true, TargetVerdict::NOT_CAUGHT},
        {"too few looks", {NOT_CAUGHT, NOT_CAUGHT, NOT_CAUGHT}, true, TargetVerdict::UNSURE},
        {"no moves on the screen", {NOT_CAUGHT, NOT_CAUGHT, NOT_CAUGHT, NOT_CAUGHT, NOT_CAUGHT}, false, TargetVerdict::UNSURE},
        {"one look with the ball", {NOT_CAUGHT, NOT_CAUGHT, NOT_CAUGHT, NOT_CAUGHT, CAUGHT}, true, TargetVerdict::UNSURE},
        {"one look with some red", {NOT_CAUGHT, NOT_CAUGHT, NOT_CAUGHT, NOT_CAUGHT, UNSURE}, true, TargetVerdict::UNSURE},
        {"caught", {CAUGHT, CAUGHT, NOT_CAUGHT}, true, TargetVerdict::CAUGHT},
        {"one plate, caught", {NO_PLATE, CAUGHT}, true, TargetVerdict::CAUGHT},
        {"nothing", {}, true, TargetVerdict::UNSURE},
    };
    for (const Case& test : CASES){
        PlateLooks looks;
        for (size_t c = 0; c < test.looks.size(); c++){
            looks.add(test.looks[c], test.moves && c == 0);
        }
        if (looks.verdict() != test.expected){
            return std::format("{}: verdict {}", test.what, (int)looks.verdict());
        }
    }
    return true;
}


//  --- The search ---

constexpr char OLD = 'o';       //  Caught before.
constexpr char NEW = 'n';
constexpr char HIDDEN = 'h';    //  Caught, but its ball is hidden at the first lock.
constexpr char DOUBT = 'd';

//  A zone whose Pokemon are other ones after each flight.
class Zone{
public:
    explicit Zone(std::vector<std::string> spots) : m_spots(std::move(spots)) {}

    std::vector<SpotRefresh> refreshes;     //  What the first ones do; then DONE.
    size_t flights = 0;
    size_t locks = 0;
    SearchProgress progress;

    SearchHooks hooks(){
        return SearchHooks{
            .lock_on = [this]{
                locks++;
                m_locks_here++;
                m_target = 0;
                return target();
            },
            .next = [this]() -> std::optional<SearchTarget>{
                m_target++;
                //  The last one stays when there is no other to the right.
                m_target = std::min(m_target, spot().size() - 1);
                return target();
            },
            .refresh = [this]{
                const SpotRefresh what = flights < refreshes.size() ? refreshes[flights] : SpotRefresh::DONE;
                flights++;
                if (what == SpotRefresh::DONE){
                    m_spot++;
                    m_locks_here = 0;
                }
                return what;
            },
            .on_progress = [this](const SearchProgress& now){ progress = now; },
        };
    }

private:
    const std::string& spot() const{
        return m_spots[std::min(m_spot, m_spots.size() - 1)];
    }
    std::optional<SearchTarget> target() const{
        const std::string& here = spot();
        if (here.empty()){
            return std::nullopt;
        }
        TargetVerdict verdict = TargetVerdict::CAUGHT;
        switch (here[m_target]){
        case NEW:
            verdict = TargetVerdict::NOT_CAUGHT;
            break;
        case HIDDEN:
            verdict = m_locks_here == 1 ? TargetVerdict::NOT_CAUGHT : TargetVerdict::CAUGHT;
            break;
        case DOUBT:
            verdict = TargetVerdict::UNSURE;
            break;
        default:
            break;
        }
        return SearchTarget{.verdict = verdict, .x = 0.2 + 0.1 * (double)m_target, .y = 0.4};
    }

    std::vector<std::string> m_spots;
    size_t m_spot = 0;
    size_t m_locks_here = 0;
    size_t m_target = 0;
};

std::string tell(SearchEnd end, const Zone& zone){
    return std::format(
        "end {} after {} flights and {} locks, {} resets, {} caught, {} unsure, {} empty",
        (int)end, zone.flights, zone.locks,
        zone.progress.refreshes, zone.progress.caught, zone.progress.unsure, zone.progress.empty
    );
}

UnitTestResult search_finds(){
    Zone zone({"oo", "", "ooo", "oon", "o"});
    const SearchEnd end = search_new_species(zone.hooks(), {});
    //  Two locks at the last spot, one at the others.
    if (end != SearchEnd::FOUND || zone.flights != 3 || zone.locks != 5 || zone.progress.caught != 7 || zone.progress.empty != 1){
        return tell(end, zone);
    }
    return true;
}

UnitTestResult search_first_spot(){
    Zone zone({"n"});
    const SearchEnd end = search_new_species(zone.hooks(), {});
    if (end != SearchEnd::FOUND || zone.flights != 0 || zone.locks != 2){
        return tell(end, zone);
    }
    return true;
}

//  A plate that reads as new once, and one that is never clear.
UnitTestResult search_not_fooled(){
    Zone zone({"h", "oh", "d", "od", "o"});
    const SearchEnd end = search_new_species(zone.hooks(), {.refreshes = 6});
    if (end != SearchEnd::REFRESHES_DONE || zone.progress.refreshes != 6 || zone.progress.unsure != 4){
        return tell(end, zone);
    }
    return true;
}

UnitTestResult search_ends(){
    {
        Zone zone({"o", ""});
        const SearchEnd end = search_new_species(zone.hooks(), {});
        if (end != SearchEnd::NOTHING_HERE || zone.progress.empty != 12){
            return tell(end, zone);
        }
    }
    {
        Zone zone({"o"});
        zone.refreshes.assign(100, SpotRefresh::FAILED);
        const SearchEnd end = search_new_species(zone.hooks(), {});
        if (end != SearchEnd::CANNOT_REFRESH || zone.flights != 5){
            return tell(end, zone);
        }
    }
    {
        //  Chased twice, then on.
        Zone zone({"o", "o", "n"});
        zone.refreshes = {SpotRefresh::FAILED, SpotRefresh::FAILED, SpotRefresh::DONE, SpotRefresh::FAILED};
        const SearchEnd end = search_new_species(zone.hooks(), {});
        if (end != SearchEnd::FOUND || zone.flights != 5){
            return tell(end, zone);
        }
    }
    {
        Zone zone({"o"});
        zone.refreshes = {SpotRefresh::DONE, SpotRefresh::OUT_OF_CALORIES};
        const SearchEnd end = search_new_species(zone.hooks(), {});
        if (end != SearchEnd::OUT_OF_CALORIES || zone.flights != 2){
            return tell(end, zone);
        }
    }
    return true;
}

UnitTestResult calories(){
    struct Case{
        const char* what;
        std::vector<std::optional<uint16_t>> readings;
        //  The reading that stops it, from 1; 0: none.
        size_t stops_at;
    };
    const Case CASES[] = {
        {"enough", {5000, 4990, 4980}, 0},
        {"low twice", {1010, 990, 980, 970}, 3},
        {"one misread number", {5000, 49, 4980, 4970}, 0},
        {"some that do not read", {5000, std::nullopt, std::nullopt, 4970, std::nullopt}, 0},
        {"none that read", {5000, std::nullopt, std::nullopt, std::nullopt, std::nullopt, std::nullopt}, 6},
        {"low, unread, low", {900, std::nullopt, 890}, 3},
    };
    for (const Case& test : CASES){
        CalorieGuard guard(1000);
        size_t stopped = 0;
        for (size_t c = 0; c < test.readings.size() && stopped == 0; c++){
            stopped = guard.add(test.readings[c]) ? c + 1 : 0;
        }
        if (stopped != test.stops_at){
            return std::format("{}: stopped at {}, not {}", test.what, stopped, test.stops_at);
        }
    }
    return true;
}

} // namespace


void add_tests_NewSpeciesSearch(UnitTestDatabase& database){
    database.add<SpeciesTest>("name plates", plates);
    for (const PlatePicture& picture : PLATE_PICTURES){
        database.add<PlatePictureTest>(picture);
    }
    database.add<SpeciesTest>("what a lock showed", lock_verdicts);
    database.add<SpeciesTest>("finds a new species", search_finds);
    database.add<SpeciesTest>("a new species at the first spot", search_first_spot);
    database.add<SpeciesTest>("not fooled by one lock", search_not_fooled);
    database.add<SpeciesTest>("knows when to end", search_ends);
    database.add<SpeciesTest>("Calories", calories);
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
