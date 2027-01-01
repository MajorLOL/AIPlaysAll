/*  Walk By Map
 *
 *  AIPlaysAll's own.
 *
 */

#include <algorithm>
#include <cmath>
#include <string>
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/UnexpectedBattleException.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonSV/Inference/Map/PokemonSV_MapDetector.h"
#include "VideoGames/PokemonSV/Inference/Map/PokemonSV_MapPokeCenterIconDetector.h"
#include "VideoGames/PokemonSV/Inference/Map/PokemonSV_OutbreakReader.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_DirectionDetector.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.h"
#include "PokemonSV_AutoStoryTools.h"
#include "PokemonSV_WalkByMap.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


namespace{

//  How long to walk before the next look at the map, and after a step aside.
const Milliseconds MAX_WALK(8000);
const Milliseconds MAX_WALK_AFTER_SIDESTEP(4000);
const Milliseconds MIN_WALK(1000);

//  A point of the route is reached this close to it.
const double POINT_REACHED = 15;

//  From here on, try to fly to the Pokecenter: zoomed out, its icon pulls the cursor in.
const double NEAR_POKECENTER = 75;

//  With less than this part of the way, something is in the way.
const double STUCK_BELOW = 0.4;

//  An icon this far from where it is expected is another Pokecenter.
const double MAX_ICON_OFFSET = 120;

const size_t MAX_LOOKS_AT_MAP = 30;
const size_t MAX_LOOKS_WITHOUT_PLACE = 5;


double distance(const MapPlace& a, const MapPlace& b){
    return std::hypot(a.x - b.x, a.y - b.y);
}
double seconds(Milliseconds duration){
    return (double)duration.count() / 1000;
}
MapPlace ahead(double direction){
    return {-std::sin(direction), std::cos(direction)};
}
MapPlace to_the_right(double direction){
    return {std::cos(direction), std::sin(direction)};
}
MapPlace moved(const MapPlace& from, const MapPlace& towards, double pixels){
    return {from.x + towards.x * pixels, from.y + towards.y * pixels};
}
double distance_to_line(const MapPlace& place, const MapPlace& start, const MapPlace& end){
    const double length = distance(start, end);
    if (length == 0){
        return distance(place, start);
    }
    double part = (place.x - start.x) * (end.x - start.x) + (place.y - start.y) * (end.y - start.y);
    part = std::clamp(part / (length * length), 0.0, 1.0);
    return distance(place, {start.x + part * (end.x - start.x), start.y + part * (end.y - start.y)});
}

//  Next to the way from this point to the next one already.
bool is_past(const MapPlace& place, const MapPlace& point, const MapPlace& next){
    return (place.x - point.x) * (next.x - point.x) + (place.y - point.y) * (next.y - point.y) > 0 &&
        distance_to_line(place, point, next) < 3 * POINT_REACHED;
}

std::string to_string(const MapPlace& place){
    return std::to_string((int)std::lround(place.x)) + " east, " +
        std::to_string((int)std::lround(place.y)) + " north of the Pokecenter";
}

}


double map_scale(int zoom_level){
    return zoom_level == 1 ? 2.32 : zoom_level == 3 ? 0.53 : 1;
}


std::vector<int> map_zoom_levels_to_look_at(const MapPlace& expected){
    if (std::hypot(expected.x, expected.y) < NEAR_POKECENTER){
        return {3, 2, 1};
    }
    //  At level 2, 325 pixels above the player is the edge of the map.
    if (std::abs(expected.y) < 280){
        return {2, 1};
    }
    return {1, 2};
}

std::optional<MapPlace> read_place_on_map(
    const std::vector<ImageFloatBox>& icons, int zoom_level, const MapPlace& expected
){
    std::optional<MapPlace> best;
    double best_offset = MAX_ICON_OFFSET;
    for (const ImageFloatBox& icon : icons){
        const double scale = map_scale(zoom_level);
        const MapPlace place{
            (0.5 - icon.x - icon.width / 2) * 1920 * scale,
            (icon.y + icon.height / 2 - 0.5) * 1080 * scale
        };
        const double offset = distance(place, expected);
        if (offset < best_offset){
            best_offset = offset;
            best = place;
        }
    }
    return best;
}


const std::vector<MapPlace>& route_from_los_platos_to_mesagoza(){
    static const std::vector<MapPlace> ROUTE{
        { 62, -365},    //  The Pokecenter of Los Platos.
        { 80, -180},    //  On the road out of the town, which goes around to the north
        { 97, -150},    //  from here.
        { 80,  -80},
        { 45,  -42},
        {  0,    0},
    };
    return ROUTE;
}


WalkByMapPlanner::WalkByMapPlanner(std::vector<MapPlace> route, double speed)
    : m_route(std::move(route))
    , m_speed(speed)
    , m_expected(m_route.front())
    , m_last(m_route.front())
{}

bool WalkByMapPlanner::is_near_pokecenter() const{
    return m_place_is_known && distance(m_expected, m_route.back()) < NEAR_POKECENTER;
}

void WalkByMapPlanner::forget_place(){
    m_walked = Milliseconds(0);
    m_place_is_known = false;
    m_next = 0;
}

MapPlace WalkByMapPlanner::next_point(const MapPlace& from){
    //  Somewhere else than on this part of the route: a lost battle brings the player back to the start.
    if (m_next == 0 || distance_to_line(from, m_route[m_next - 1], m_route[m_next]) > MAX_ICON_OFFSET){
        double closest = 0;
        m_next = 0;
        for (size_t c = 1; c < m_route.size(); c++){
            const double away = distance_to_line(from, m_route[c - 1], m_route[c]);
            if (m_next == 0 || away < closest){
                closest = away;
                m_next = c;
            }
        }
    }
    //  Around a rock, the player can pass a point without coming close to it.
    while (m_next + 1 < m_route.size() && (
        distance(from, m_route[m_next]) < POINT_REACHED || is_past(from, m_route[m_next], m_route[m_next + 1])
    )){
        m_next++;
    }
    return m_route[m_next];
}

WalkStep WalkByMapPlanner::next(const std::optional<MapPlace>& place){
    if (place){
        m_place_is_known = true;
    }else if (!is_near_pokecenter()){
        //  Near it, the icon of the player can be on top of the one of the Pokecenter.
        m_place_is_known = false;
    }
    MapPlace here = place ? *place : m_expected;
    WalkStep step;

    bool in_the_way = false;
    if (place && m_walked > Milliseconds(0)){
        const MapPlace way = ahead(m_direction);
        const double got_ahead = (here.x - m_last.x) * way.x + (here.y - m_last.y) * way.y;
        m_stuck = got_ahead < STUCK_BELOW * m_speed * seconds(m_walked) ? m_stuck + 1 : 0;
        in_the_way = m_stuck > 0;
    }
    m_last = here;
    //  Not after a battle: then it is not known if the last step would have got ahead.
    if (in_the_way){
        //  1 second to the left, then 2 to the right, 3 to the left: each time further around it.
        step.sidestep = m_stuck % 2 == 1 ? -1 : +1;
        step.sidestep_duration = Milliseconds(1000) * std::min<size_t>(m_stuck, 5);
        if (m_stuck % 3 == 0 && m_next + 1 < m_route.size()){
            m_next++;   //  The rock can be on this point of the route.
        }
        here = moved(here, to_the_right(m_direction), step.sidestep * m_speed * seconds(step.sidestep_duration));
    }

    const MapPlace point = next_point(here);
    //  After a step aside it goes past what is in the way first. Straight to the point again can lead
    //  against it once more, and something may have stopped the step aside too.
    step.direction = in_the_way ? m_direction : std::atan2(here.x - point.x, point.y - here.y);
    const Milliseconds needed((int64_t)(distance(here, point) / m_speed * 1000));
    step.duration = std::clamp(needed, MIN_WALK, step.sidestep == 0 ? MAX_WALK : MAX_WALK_AFTER_SIDESTEP);

    m_direction = step.direction;
    m_walked = place ? step.duration : Milliseconds(0);
    m_expected = moved(here, ahead(step.direction), m_speed * seconds(step.duration));
    return step;
}


bool zoom_map_to(VideoStream& stream, ProControllerContext& context, int zoom_level){
    for (size_t c = 0; c < 8; c++){
        context.wait_for_all_requests();
        const int level = read_map_zoom_level(stream.video().snapshot());
        if (level == zoom_level){
            return true;
        }
        if (level < 0){
            context.wait_for(Milliseconds(500));
            continue;
        }
        //  Seen on a Switch: it can miss presses of 160 ms six times in a row.
        pbf_press_button(context, level < zoom_level ? BUTTON_ZR : BUTTON_ZL, 320ms, 800ms);
    }
    return false;
}


namespace{

//  Opens the map, looks where the player is, and closes it again.
std::optional<MapPlace> look_at_map(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const std::vector<MapPlace>& expected
){
    open_map_from_overworld(info, stream, context, false);
    std::optional<MapPlace> found;
    for (size_t c = 0; !found && c < expected.size(); c++){
        for (int zoom_level : map_zoom_levels_to_look_at(expected[c])){
            if (!zoom_map_to(stream, context, zoom_level)){
                continue;
            }
            MapPokeCenterIconWatcher icons(COLOR_RED, stream.overlay(), MAP_READABLE_AREA);
            context.wait_for_all_requests();
            wait_until(stream, context, std::chrono::seconds(2), {icons});
            found = read_place_on_map(icons.found_locations(), zoom_level, expected[c]);
            if (found){
                stream.log("Map at zoom level " + std::to_string(zoom_level) + ": the player is " + to_string(*found) + ".");
                break;
            }
        }
    }
    if (!found){
        stream.log("The Pokecenter to walk to is not seen on the map.", COLOR_RED);
    }
    leave_phone_to_overworld(info, stream, context);
    return found;
}

void take_step(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    const WalkStep& step
){
    if (step.sidestep != 0){
        stream.log(
            std::string("The player did not get ahead. Stepping to the ") +
            (step.sidestep < 0 ? "left" : "right") + " for " + std::to_string(step.sidestep_duration.count()) + " ms.",
            COLOR_ORANGE
        );
        stream.overlay().add_log("Something in the way", COLOR_ORANGE);
        pbf_move_left_joystick(context, {0, -1}, 400ms, 240ms);
        pbf_move_left_joystick(context, {(double)step.sidestep, 0}, step.sidestep_duration, 240ms);
    }
    DirectionDetector direction;
    direction.change_direction(info, stream, context, step.direction);
    walk_forward_while_clear_front_path(info, stream, context, step.duration, +1, 1000ms, 1000ms);
}

}

void walk_to_pokecenter_by_map(
    const ProgramInfo& info,
    VideoStream& stream,
    ProControllerContext& context,
    const std::vector<MapPlace>& route
){
    WalkByMapPlanner planner(route);
    size_t looks_without_place = 0;
    for (size_t c = 0; c < MAX_LOOKS_AT_MAP && looks_without_place < MAX_LOOKS_WITHOUT_PLACE; c++){
        try{
            bool arrived = false;
            do_action_and_monitor_for_battles(info, stream, context,
            [&](const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
                if (planner.is_near_pokecenter()){
                    if (attempt_fly_to_overlapping_flypoint(info, stream, context)){
                        arrived = true;
                        return;
                    }
                    pbf_press_button(context, BUTTON_B, 160ms, 1000ms);
                    leave_phone_to_overworld(info, stream, context);
                }
                const std::optional<MapPlace> place = look_at_map(
                    info, stream, context, {planner.expected(), route.front()}
                );
                looks_without_place = place ? 0 : looks_without_place + 1;
                take_step(info, stream, context, planner.next(place));
            });
            if (arrived){
                return;
            }
        }catch (UnexpectedBattleException&){
            run_wild_battle_press_A(stream, context, BattleStopCondition::STOP_OVERWORLD);
            planner.forget_place();
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        std::string("walk_to_pokecenter_by_map(): Did not reach the Pokecenter") +
        (looks_without_place < MAX_LOOKS_WITHOUT_PLACE ? "" : ", and its icon is not seen on the map") +
        ". The player should be " + to_string(planner.expected()) + ".",
        stream
    );
}


namespace{

//  The numbers are from maps of the game: standing at the Pokecenter of Los Platos, with the ones
//  of Mesagoza South, South Province (Area Two) and the lighthouse in sight.
class Test_WalkByMapPlace : public UnitTest{
public:
    Test_WalkByMapPlace() : UnitTest("PokemonSV::WalkByMap - the place on the map") {}

    static ImageFloatBox icon(double x, double y){
        return ImageFloatBox((x - 17.5) / 1920, (y - 17.5) / 1080, 35. / 1920, 35. / 1080);
    }

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const MapPlace start = route_from_los_platos_to_mesagoza().front();
        const std::vector<ImageFloatBox> icons{icon(587.5, 274.5), icon(931, 382), icon(1538, 590.5)};
        const std::optional<MapPlace> place = read_place_on_map(icons, 1, start);
        if (!place || distance(*place, start) > 10){
            return "At the start of the route: " + (place ? to_string(*place) : std::string("not found."));
        }
        if (read_place_on_map(icons, 1, {0, 0})){
            return "Another Pokecenter counts as the one to walk to.";
        }
        //  The same place on the road at two zoom levels.
        const std::optional<MapPlace> zoomed_out = read_place_on_map({icon(926, 505)}, 1, {80, -80});
        const std::optional<MapPlace> normal = read_place_on_map({icon(880, 460)}, 2, {80, -80});
        if (!zoomed_out || !normal || distance(*zoomed_out, *normal) > 3){
            return "The place depends on the zoom level.";
        }
        return true;
    }
};

//  A player on a field with rocks. They run against one until the time is over, as in the game.
class Test_WalkByMapRocks : public UnitTest{
public:
    Test_WalkByMapRocks() : UnitTest("PokemonSV::WalkByMap - around the rocks") {}

    static const size_t NEVER = 1000;

    //  How many looks at the map it takes to get to the Pokecenter.
    static size_t walk(MapPlace player, const std::vector<MapPlace>& rocks, bool lose_a_battle = false){
        const MapPlace start = route_from_los_platos_to_mesagoza().front();
        const double ROCK = 4;  //  About 2 meters.
        const double PART_OF_SECOND = 0.05;
        auto go = [&](const MapPlace& towards, Milliseconds duration){
            for (double t = 0; t < seconds(duration); t += PART_OF_SECOND){
                const MapPlace to = moved(player, towards, MAP_WALK_SPEED * PART_OF_SECOND);
                for (const MapPlace& rock : rocks){
                    if (distance(to, rock) < ROCK && distance(to, rock) < distance(player, rock)){
                        return;
                    }
                }
                player = to;
            }
        };
        WalkByMapPlanner planner(route_from_los_platos_to_mesagoza());
        double camera = 0;
        for (size_t looks = 0; looks < MAX_LOOKS_AT_MAP; looks++){
            if (planner.is_near_pokecenter()){
                if (distance(player, {0, 0}) < NEAR_POKECENTER){
                    return looks;
                }
                if (distance(player, start) < NEAR_POKECENTER){
                    return NEVER;   //  This flies to the Pokecenter of Los Platos.
                }
            }
            if (lose_a_battle && looks == 5){
                player = start;
                planner.forget_place();
            }
            //  Read from a map that is zoomed out: whole pixels of zoom level 1.
            const MapPlace seen{std::round(player.x / 2.32) * 2.32, std::round(player.y / 2.32) * 2.32};
            const WalkStep step = planner.next(seen);
            if (step.sidestep != 0){
                const MapPlace back = ahead(camera);
                go({-back.x, -back.y}, Milliseconds(400));
                const MapPlace right = to_the_right(camera);
                go({right.x * step.sidestep, right.y * step.sidestep}, step.sidestep_duration);
            }
            camera = step.direction;
            go(ahead(camera), step.duration);
        }
        return NEVER;
    }

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const std::vector<MapPlace>& route = route_from_los_platos_to_mesagoza();
        size_t looks = walk(route.front(), {});
        if (looks > 12){
            return "Without rocks it takes " + std::to_string(looks) + " looks at the map.";
        }
        looks = walk(route.front(), {}, true);
        if (looks > 18){
            return "After a lost battle it takes " + std::to_string(looks) + " looks at the map.";
        }
        //  A rock anywhere on the route, in the middle of it or to one side, for some different starts.
        for (double start = -8; start <= 8; start += 4){
            for (size_t c = 1; c + 1 < route.size(); c++){
                for (double part = 0.1; part < 1; part += 0.2){
                    for (double side = -3; side <= 3; side += 1.5){
                        const MapPlace rock{
                            route[c - 1].x + part * (route[c].x - route[c - 1].x) + side,
                            route[c - 1].y + part * (route[c].y - route[c - 1].y)
                        };
                        looks = walk({route[0].x + start, route[0].y}, {rock});
                        if (looks > 20){
                            return "Does not get past a rock " + to_string(rock) + ": " + std::to_string(looks) + " looks.";
                        }
                    }
                }
            }
        }
        //  The two rocks that held the player on 28 December 2026.
        looks = walk({60, -363}, {{60, -276}, {35, -214}});
        if (looks > 20){
            return "Does not get past the two rocks after Los Platos.";
        }
        return true;
    }
};

class Test_WalkByMapStuck : public UnitTest{
public:
    Test_WalkByMapStuck() : UnitTest("PokemonSV::WalkByMap - stepping aside") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        WalkByMapPlanner planner({{0, -300}, {0, 0}});
        const MapPlace rock{0, -290};
        std::string sides;
        for (size_t c = 0; c < 5; c++){
            const WalkStep step = planner.next(rock);
            sides += std::to_string(step.sidestep * (int)(step.sidestep_duration.count() / 1000)) + " ";
        }
        sides += std::to_string(planner.next(MapPlace{8, -250}).sidestep);
        if (sides != "0 -1 2 -3 4 0"){
            return "Steps aside: " + sides;
        }
        if (planner.is_near_pokecenter()){
            return "Near the Pokecenter while it is far.";
        }
        planner.next(MapPlace{0, -100});
        if (!planner.is_near_pokecenter()){
            return "Not near the Pokecenter while it is.";
        }
        //  Its icon is under the one of the player: it is still near.
        planner.next(std::nullopt);
        if (!planner.is_near_pokecenter()){
            return "Not near the Pokecenter once its icon is hidden.";
        }
        planner.forget_place();
        planner.next(std::nullopt);
        if (planner.is_near_pokecenter()){
            return "Near the Pokecenter after a battle, without a look at the map.";
        }
        return true;
    }
};

}

void add_tests_WalkByMap(UnitTestDatabase& database){
    database.add<Test_WalkByMapPlace>();
    database.add<Test_WalkByMapRocks>();
    database.add<Test_WalkByMapStuck>();
}


}
}
}
