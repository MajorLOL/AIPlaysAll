/*  Paldea Map
 *
 *  AIPlaysAll's own.
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Exceptions/UnexpectedBattleException.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonSV/Inference/Map/PokemonSV_MapDetector.h"
#include "VideoGames/PokemonSV/Inference/Map/PokemonSV_MapPokeCenterIconDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_DirectionDetector.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.h"
#include "PokemonSV_PaldeaMap.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


namespace{

//  Pixels of MapPlace in a meter. Measured with 14 icons on two pictures of the map: at zoom level 1
//  0.598 pixels, and none of the icons is off by more than 6 meters.
const double PIXELS_PER_METER = 1.388;

//  An icon belongs to a Pokemon Center this close to it.
const double SAME_ICON = 22;

//  With so many icons it does not matter where the player was expected.
const size_t SURE_ICONS = 3;

double distance(const MapPlace& a, const MapPlace& b){
    return std::hypot(a.x - b.x, a.y - b.y);
}
std::string text_of(const MapPlace& place){
    return "x " + std::to_string((int)std::lround(place.x / PIXELS_PER_METER)) +
        ", z " + std::to_string((int)std::lround(-place.y / PIXELS_PER_METER));
}

}


MapPlace paldea_place(double x, double z){
    return {x * PIXELS_PER_METER, -z * PIXELS_PER_METER};
}
double paldea_distance(const MapPlace& a, const MapPlace& b){
    return distance(a, b) / PIXELS_PER_METER;
}

const std::vector<MapPlace>& paldea_pokecenters(){
    //  x and z of the 34 in Paldea, from north to south.
    static const std::vector<std::pair<int, int>> PLACES{
        {2256, 1041}, {2229, 1384}, {2720, 1397}, {3582, 1653}, {4077, 1700}, {2888, 1719},
        {2070, 2272}, {2623, 2313}, {1908, 2324}, {627, 2355}, {3432, 2360}, {1425, 2542},
        {3041, 2648}, {3215, 2664}, {4106, 2708}, {1402, 2710}, {1032, 3036}, {4042, 3049},
        {3597, 3249}, {1998, 3399}, {3951, 3481}, {807, 3509}, {3845, 3704}, {3616, 3740},
        {2999, 3761}, {2325, 3786}, {2619, 3821}, {1337, 3822}, {1520, 3839}, {1844, 3935},
        {2422, 4111}, {2458, 4379}, {777, 4407}, {3430, 4466},
    };
    static const std::vector<MapPlace> pokecenters = []{
        std::vector<MapPlace> ret;
        for (const auto& [x, z] : PLACES){
            ret.emplace_back(paldea_place(x, z));
        }
        return ret;
    }();
    return pokecenters;
}
MapPlace los_platos_pokecenter(){
    return paldea_place(2458, 4379);
}


std::optional<MapPlace> locate_on_map(
    const std::vector<ImageFloatBox>& icons, int zoom_level, const PaldeaGuess& guess
){
    const double scale = map_scale(zoom_level);
    std::vector<MapPlace> offsets;
    for (const ImageFloatBox& icon : icons){
        offsets.push_back({
            (icon.x + icon.width / 2 - 0.5) * 1920 * scale,
            (0.5 - icon.y - icon.height / 2) * 1080 * scale
        });
    }
    auto closest = [](const MapPlace& place){
        const std::vector<MapPlace>& all = paldea_pokecenters();
        return *std::min_element(all.begin(), all.end(), [&](const MapPlace& a, const MapPlace& b){
            return distance(a, place) < distance(b, place);
        });
    };

    struct Fit{
        MapPlace middle;
        size_t icons = 0;
        double away = 0;    //  From the guess.
    };
    std::vector<Fit> fits;
    for (const MapPlace& offset : offsets){
        for (const MapPlace& pokecenter : paldea_pokecenters()){
            //  If this icon is this Pokemon Center: which other icons fit?
            const MapPlace middle{pokecenter.x - offset.x, pokecenter.y - offset.y};
            Fit fit;
            for (const MapPlace& other : offsets){
                const MapPlace place{middle.x + other.x, middle.y + other.y};
                const MapPlace match = closest(place);
                if (distance(place, match) < SAME_ICON){
                    fit.icons++;
                    fit.middle.x += match.x - other.x;
                    fit.middle.y += match.y - other.y;
                }
            }
            fit.middle.x /= (double)fit.icons;
            fit.middle.y /= (double)fit.icons;
            fit.away = distance(fit.middle, guess.place ? *guess.place : closest(fit.middle));
            //  The player stands some meters from the icon.
            const double within = guess.place ? guess.within : 30;
            if (fit.icons >= SURE_ICONS || fit.away <= within){
                fits.push_back(fit);
            }
        }
    }
    if (fits.empty()){
        return std::nullopt;
    }
    std::sort(fits.begin(), fits.end(), [](const Fit& a, const Fit& b){
        return a.icons != b.icons ? a.icons > b.icons : a.away < b.away;
    });
    const Fit& best = fits.front();
    for (const Fit& fit : fits){
        if (fit.icons < best.icons){
            break;
        }
        if (distance(fit.middle, best.middle) < 2 * SAME_ICON){
            continue;
        }
        //  Two places look the same. The closer one, if there is no doubt.
        if (!guess.place || fit.away < 2 * best.away + SAME_ICON){
            return std::nullopt;
        }
    }
    //  One icon alone can be any of them.
    if (!guess.place && best.icons < 2){
        return std::nullopt;
    }
    return best.middle;
}


namespace{

//  On the open map. An icon can be late, or half under the cursor.
std::optional<MapPlace> locate_on_open_map(
    VideoStream& stream, ProControllerContext& context,
    int zoom_level, const PaldeaGuess& guess
){
    for (size_t c = 0; c < 3; c++){
        MapPokeCenterIconWatcher watcher(COLOR_RED, stream.overlay(), MAP_READABLE_AREA);
        context.wait_for_all_requests();
        wait_until(stream, context, std::chrono::seconds(2), {watcher});
        const std::optional<MapPlace> place = locate_on_map(watcher.found_locations(), zoom_level, guess);
        if (place){
            stream.log(
                "The middle of the map is at " + text_of(*place) + ", from " +
                std::to_string(watcher.found_locations().size()) + " Pokecenters on it."
            );
            return place;
        }
        context.wait_for(std::chrono::milliseconds(500));
    }
    stream.log("The Pokecenters on the map do not show where it is.", COLOR_RED);
    return std::nullopt;
}

//  Level 1 has the most Pokemon Centers in sight.
const int FAR_ZOOM = 1;

void open_far_map(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
    open_map_from_overworld(info, stream, context, false);
    if (!zoom_map_to(stream, context, FAR_ZOOM)){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "The map does not zoom out.",
            stream
        );
    }
}

}


std::optional<MapPlace> locate_player(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const PaldeaGuess& guess
){
    open_far_map(info, stream, context);
    const std::optional<MapPlace> place = locate_on_open_map(stream, context, FAR_ZOOM, guess);
    leave_phone_to_overworld(info, stream, context);
    return place;
}


void fly_to_pokecenter_at(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const MapPlace& pokecenter, const PaldeaGuess& from
){
    //  On the screen, in pixels of 1080p.
    const double ON_ICON = 10;
    //  A longer push ends too far from where it is expected.
    const double MAX_PUSH = 500;
    //  The stick at one half moves the cursor so long for a pixel, see
    //  detect_closest_flypoint_and_move_map_cursor_there().
    const double MILLISECONDS_PER_PIXEL = 2.32;
    const size_t MAX_PUSHES = 20;

    stream.log("Flying to the Pokecenter at " + text_of(pokecenter) + ".", COLOR_BLUE);
    open_far_map(info, stream, context);
    std::optional<MapPlace> here = locate_on_open_map(stream, context, FAR_ZOOM, from);
    if (!here){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "fly_to_pokecenter_at(): The map does not show where the player is.",
            stream
        );
    }
    size_t not_seen = 0;
    for (size_t pushes = 0;; pushes++){
        const double scale = map_scale(FAR_ZOOM);
        const double x = (pokecenter.x - here->x) / scale;
        const double y = (pokecenter.y - here->y) / scale;
        const double away = std::hypot(x, y);
        if (away <= ON_ICON && not_seen == 0){
            break;
        }
        if (pushes >= MAX_PUSHES || not_seen >= 4){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "fly_to_pokecenter_at(): Unable to move the cursor of the map to " + text_of(pokecenter) + ".",
                stream
            );
        }
        const double push = std::min(away, MAX_PUSH);
        const double tilt = away > 0 ? 0.5 / away : 0;
        const Milliseconds duration(std::max<int64_t>((int64_t)(push * MILLISECONDS_PER_PIXEL), 24));
        pbf_move_left_joystick(context, {x * tilt, y * tilt}, duration, 240ms);
        //  A fly point pulls the cursor in.
        pbf_wait(context, 500ms);
        context.wait_for_all_requests();

        const double part = away > 0 ? push / away : 0;
        const MapPlace expected{here->x + x * scale * part, here->y + y * scale * part};
        here = locate_on_open_map(stream, context, FAR_ZOOM, {expected, 60 + 0.35 * push * scale});
        not_seen = here ? 0 : not_seen + 1;
        if (!here){
            here = expected;
        }
    }
    if (!fly_to_overworld_from_map(info, stream, context, true)){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "fly_to_pokecenter_at(): The map does not let the player fly to " + text_of(pokecenter) + ".",
            stream
        );
    }

    //  Another one next to it would be a wrong place for all that comes after this.
    const std::optional<MapPlace> landed = locate_player(info, stream, context, {pokecenter, 700});
    if (!landed || paldea_distance(*landed, pokecenter) > 40){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "fly_to_pokecenter_at(): The player is not at " + text_of(pokecenter) + " after the flight" +
            (landed ? ", but at " + text_of(*landed) : std::string()) + ".",
            stream
        );
    }
}


PaldeaWalk::PaldeaWalk(std::vector<MapPlace> route, size_t careful_from)
    : m_route(std::move(route))
    , m_careful_from(careful_from)
    , m_planner(m_route)
{}

void PaldeaWalk::go_on(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const std::function<void(ProControllerContext& context, Milliseconds duration)>& careful
){
    const size_t MAX_LOOKS = 45;
    const size_t MAX_NOT_SEEN = 4;
    //  A point of the route takes one or two. Around a rock it takes some more.
    const size_t MAX_AT_ONE_POINT = 12;

    //  The last step was not walked to its end.
    m_planner.forget_place();
    while (!m_done){
        if (m_looks >= MAX_LOOKS || m_not_seen >= MAX_NOT_SEEN || m_at_one_point >= MAX_AT_ONE_POINT){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                std::string("The walk did not get to its end") +
                (m_not_seen < MAX_NOT_SEEN ? "" : ", and the map does not show where the player is") +
                ". The player should be at " + text_of(m_planner.expected()) + ".",
                stream
            );
        }
        m_looks++;
        const std::optional<MapPlace> place = locate_player(info, stream, context, {m_planner.expected(), 200});
        m_not_seen = place ? 0 : m_not_seen + 1;
        if (place && paldea_distance(*place, m_route.back()) < 12){
            m_done = true;
            return;
        }

        const WalkStep step = m_planner.next(place);
        m_at_one_point = m_planner.next_point_of_route() > m_farthest_point ? 0 : m_at_one_point + 1;
        m_farthest_point = std::max(m_farthest_point, m_planner.next_point_of_route());
        if (step.sidestep != 0){
            stream.log("The player did not get ahead. Stepping aside.", COLOR_ORANGE);
            pbf_move_left_joystick(context, {0, -1}, 400ms, 240ms);
            pbf_move_left_joystick(context, {(double)step.sidestep, 0}, step.sidestep_duration, 240ms);
        }
        try{
            DirectionDetector().change_direction(info, stream, context, step.direction);
        }catch (UnexpectedBattleException&){
            throw;
        }catch (OperationFailedException&){
            //  Something covers the N on the minimap. The next look at the map tells where that led.
            stream.log("The minimap does not show where north is. Walking straight ahead.", COLOR_ORANGE);
        }
        if (careful && m_planner.next_point_of_route() >= m_careful_from){
            careful(context, step.duration);
        }else{
            pbf_move_left_joystick(context, {0, +1}, step.duration, 160ms);
        }
        context.wait_for_all_requests();
    }
}



namespace{

ImageFloatBox icon_at(double x, double y){
    return ImageFloatBox(0.5 + (x - 17.5) / 1920, 0.5 + (y - 17.5) / 1080, 35. / 1920, 35. / 1080);
}

//  The icons are those that the program finds on pictures of the real game.
class Test_PaldeaMapLocate : public UnitTest{
public:
    Test_PaldeaMapLocate() : UnitTest("PokemonSV::PaldeaMap - the place on the map") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        //  At the south gate of Mesagoza, which has an icon in the middle here.
        const std::vector<ImageFloatBox> south_gate{
            icon_at(347.5, -211.5), icon_at(-55, -196), icon_at(-538.5, -165.5), icon_at(-344, -108),
            icon_at(0, 0), icon_at(27.5, 157.5), icon_at(608, 209.5),
        };
        const MapPlace mesagoza = paldea_place(2422, 4111);
        std::optional<MapPlace> place = locate_on_map(south_gate, 1, {});
        if (!place || paldea_distance(*place, mesagoza) > 8){
            return "Mesagoza: " + (place ? text_of(*place) : std::string("not found"));
        }
        //  A guess far away does not matter with so many icons.
        place = locate_on_map(south_gate, 1, {los_platos_pokecenter(), 100});
        if (!place || paldea_distance(*place, mesagoza) > 8){
            return "Mesagoza, with a wrong guess: " + (place ? text_of(*place) : std::string("not found"));
        }
        //  The cursor in the middle of the town, which is not a Pokemon Center.
        place = locate_on_map({
            icon_at(-245.5, -313), icon_at(-49.5, -79), icon_at(353, -94), icon_at(-533.5, -48),
            icon_at(126.5, -59.5), icon_at(-338.5, 9), icon_at(32.5, 275),
        }, 1, {});
        if (!place || paldea_distance(*place, paldea_place(2408, 3919)) > 8){
            return "The cursor on Mesagoza: " + (place ? text_of(*place) : std::string("not found"));
        }

        //  From Los Platos, two icons with what is known. Without that, they can be anywhere.
        const std::vector<ImageFloatBox> two{icon_at(-21, -160), icon_at(-367, -265)};
        place = locate_on_map(two, 1, {los_platos_pokecenter(), 200});
        if (!place || paldea_distance(*place, los_platos_pokecenter()) > 8){
            return "Los Platos: " + (place ? text_of(*place) : std::string("not found"));
        }
        //  One icon: the south gate or Los Platos? The closer one, if it is much closer.
        const std::vector<ImageFloatBox> one{icon_at(-100, -40)};
        place = locate_on_map(one, 1, {paldea_place(2600, 4440), 200});
        if (!place || paldea_distance(*place, paldea_place(2625, 4446)) > 8){
            return "One icon: " + (place ? text_of(*place) : std::string("not found"));
        }
        if (locate_on_map(one, 1, {})){
            return "One icon is enough without a guess.";
        }
        if (locate_on_map({}, 1, {los_platos_pokecenter(), 200})){
            return "A place without icons.";
        }
        return true;
    }
};

//  At each Pokemon Center the others around it tell which one it is, also if the player has not been
//  at some of them and their icons are not found.
class Test_PaldeaMapUnique : public UnitTest{
public:
    Test_PaldeaMapUnique() : UnitTest("PokemonSV::PaldeaMap - each Pokemon Center is recognized") {}

    //  What is in sight at zoom level 1, all but the one in the middle.
    static std::vector<ImageFloatBox> around(const MapPlace& middle){
        std::vector<ImageFloatBox> icons;
        for (const MapPlace& other : paldea_pokecenters()){
            const double x = (other.x - middle.x) / map_scale(1);
            const double y = -(other.y - middle.y) / map_scale(1);
            const ImageFloatBox icon = icon_at(std::round(x * 2) / 2, std::round(y * 2) / 2);
            const bool in_sight =
                icon.x >= MAP_READABLE_AREA.x && icon.x + icon.width <= MAP_READABLE_AREA.x + MAP_READABLE_AREA.width &&
                icon.y >= MAP_READABLE_AREA.y && icon.y + icon.height <= MAP_READABLE_AREA.y + MAP_READABLE_AREA.height;
            if (in_sight && std::hypot(x, y) > 20){
                icons.emplace_back(icon);
            }
        }
        return icons;
    }

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const std::vector<MapPlace>& all = paldea_pokecenters();
        if (all.size() != 34){
            return "Pokemon Centers: " + std::to_string(all.size());
        }
        size_t with_one_missing = 0;
        size_t found = 0;
        for (const MapPlace& pokecenter : all){
            const std::vector<ImageFloatBox> icons = around(pokecenter);
            const std::optional<MapPlace> place = locate_on_map(icons, 1, {});
            if (icons.size() >= 2 && !place){
                return "Not found: " + text_of(pokecenter);
            }
            if (place && paldea_distance(*place, pokecenter) > 5){
                return text_of(pokecenter) + " looks like " + text_of(*place);
            }
            for (size_t c = 0; c < icons.size(); c++){
                std::vector<ImageFloatBox> fewer = icons;
                fewer.erase(fewer.begin() + c);
                const std::optional<MapPlace> other = locate_on_map(fewer, 1, {});
                with_one_missing++;
                found += other.has_value();
                if (other && paldea_distance(*other, pokecenter) > 5){
                    return text_of(pokecenter) + " with an icon missing looks like " + text_of(*other);
                }
            }
        }
        if (found * 10 < with_one_missing * 8){
            return "With an icon missing: " + std::to_string(found) + " of " + std::to_string(with_one_missing);
        }
        return true;
    }
};

}

void add_tests_PaldeaMap(UnitTestDatabase& database){
    database.add<Test_PaldeaMapLocate>();
    database.add<Test_PaldeaMapUnique>();
}


}
}
}
