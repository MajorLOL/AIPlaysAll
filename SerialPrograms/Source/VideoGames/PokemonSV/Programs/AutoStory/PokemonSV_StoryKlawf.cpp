/*  Story Klawf
 *
 *  AIPlaysAll's own.
 *
 */

#include <algorithm>
#include <cmath>
#include <string>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Exceptions/UnexpectedBattleException.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonSV/Inference/Battles/PokemonSV_NormalBattleMenus.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_DialogDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_DirectionDetector.h"
#include "VideoGames/PokemonSV/Programs/Battles/PokemonSV_Battles.h"
#include "PokemonSV_AutoStoryTools.h"
#include "PokemonSV_PaldeaMap.h"
#include "PokemonSV_StoryKlawf.h"
#include "PokemonSV_StoryRide.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


const std::vector<MapPlace>& route_to_klawf(){
    static const std::vector<MapPlace> ROUTE{
        paldea_place(2999, 3761),   //  The Pokemon Center.
        paldea_place(2998, 3743),
        paldea_place(3022, 3728),   //  The road, with cliffs on both sides of it.
        paldea_place(3048, 3706),
        paldea_place(3073, 3693),
        paldea_place(3088, 3672),
        paldea_place(3104, 3654),
        paldea_place(3142, 3650),
        paldea_place(3166, 3635),
        paldea_place(3210, 3628),
        paldea_place(3240, 3632),
        paldea_place(3262, 3645),
        paldea_place(3278, 3653),
        paldea_place(3304, 3651),
        paldea_place(3318, 3640),
        paldea_place(3334, 3626),
        paldea_place(3352, 3618),   //  Off the road, into the valley north of it.
        paldea_place(3364, 3598),
        paldea_place(3365, 3578),
        paldea_place(3372, 3565),   //  The foot of the wall.
    };
    return ROUTE;
}
const std::vector<MapPlace>& path_up_to_klawf(){
    static const std::vector<MapPlace> PATH{
        paldea_place(3372, 3565),
        paldea_place(3387, 3565),
        paldea_place(3401, 3563),   //  From here on the wall is on the left.
        paldea_place(3411, 3555.5), //  Seen on a Switch: from (3408, 3556) the wall is straight to the north.
        paldea_place(3412, 3547.5), //  Around the corner of it, and left of a dead tree at about (3415, 3548).
        paldea_place(3412.5, 3541),
        paldea_place(3412, 3537),
        paldea_place(3407.3, 3525),
        paldea_place(3406, 3519.5), //  From here on the left is the edge above the valley.
        paldea_place(3401.5, 3514),
        paldea_place(3397, 3509),   //  The higher ground.
    };
    return PATH;
}
const std::vector<MapPlace>& route_from_klawf_to_artazon(){
    static const std::vector<MapPlace> ROUTE{
        paldea_place(3372, 3565),
        paldea_place(3365, 3578),
        paldea_place(3364, 3598),
        paldea_place(3375, 3628),   //  Back on the road.
        paldea_place(3390, 3645),
        paldea_place(3405, 3660),
        paldea_place(3425, 3672),
        paldea_place(3450, 3681),
        paldea_place(3480, 3684),
        paldea_place(3505, 3681),
        paldea_place(3522, 3670),
        paldea_place(3535, 3657),
        paldea_place(3550, 3653),
        paldea_place(3563, 3660),
        paldea_place(3573, 3673),
        paldea_place(3581, 3690),
        paldea_place(3588, 3706),
        paldea_place(3597, 3717),
        paldea_place(3602, 3732),   //  West of the Pokemon Center.
    };
    return ROUTE;
}


namespace{

const MapPlace& foot_of_the_wall(){ return path_up_to_klawf().front(); }

//  What the walk is aimed at, in meters ahead on the path.
const double LOOK_AHEAD = 7;
//  The end of the path is reached this close to it.
const double END_REACHED = 3;
//  Further away than this from the path, the player has fallen off it.
const double FALLEN = 12;
const size_t MAX_STUCK = 8;
//  So much further back on the path than before, the player has fallen down into the valley.
const double FELL_BACK = 15;
const size_t MAX_FALLS = 2;
//  In meters.
const double WALK_SPEED = 6;

double direction_to(const MapPlace& from, const MapPlace& to){
    return std::atan2(from.x - to.x, to.y - from.y);
}
Milliseconds time_to(const MapPlace& from, const MapPlace& to){
    return Milliseconds((int64_t)(paldea_distance(from, to) / WALK_SPEED * 1000));
}

//  The part of the way from `a` to `b` where `place` is closest to it.
double part_of(const MapPlace& place, const MapPlace& a, const MapPlace& b){
    const double x = b.x - a.x, y = b.y - a.y;
    return std::clamp(((place.x - a.x) * x + (place.y - a.y) * y) / (x * x + y * y), 0.0, 1.0);
}
MapPlace between(const MapPlace& a, const MapPlace& b, double part){
    return {a.x + part * (b.x - a.x), a.y + part * (b.y - a.y)};
}

void turn_to(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context, double direction){
    try{
        DirectionDetector().change_direction(info, stream, context, direction);
    }catch (UnexpectedBattleException&){
        throw;
    }catch (OperationFailedException&){
        //  Something covers the N on the minimap. The next look at the map tells where that led.
        stream.log("The minimap does not show where north is. Walking straight ahead.", COLOR_ORANGE);
    }
}

}


NarrowPath::NarrowPath(std::vector<MapPlace> path)
    : m_path(std::move(path))
{
    for (size_t c = 1; c < m_path.size(); c++){
        m_length += paldea_distance(m_path[c - 1], m_path[c]);
    }
}

bool NarrowPath::gave_up() const{
    return m_stuck > MAX_STUCK || m_falls > MAX_FALLS;
}

double NarrowPath::along(const MapPlace& place) const{
    double best = 0;
    double best_away = -1;
    double start = 0;
    for (size_t c = 1; c < m_path.size(); c++){
        const double part = part_of(place, m_path[c - 1], m_path[c]);
        const double away = paldea_distance(place, between(m_path[c - 1], m_path[c], part));
        const double length = paldea_distance(m_path[c - 1], m_path[c]);
        if (best_away < 0 || away < best_away){
            best_away = away;
            best = start + part * length;
        }
        start += length;
    }
    return best;
}
MapPlace NarrowPath::at(double along, double aside) const{
    for (size_t c = 1; c < m_path.size(); c++){
        const MapPlace& a = m_path[c - 1];
        const MapPlace& b = m_path[c];
        const double length = paldea_distance(a, b);
        if (along <= length || c + 1 == m_path.size()){
            MapPlace ret = between(a, b, std::min(along / length, 1.0));
            //  To the right of the way from a to b.
            ret.x += (b.y - a.y) / length * aside;
            ret.y -= (b.x - a.x) / length * aside;
            return ret;
        }
        along -= length;
    }
    return m_path.back();
}
double NarrowPath::away_from(const MapPlace& place) const{
    return paldea_distance(place, at(along(place)));
}

std::optional<NarrowPath::Step> NarrowPath::next(const MapPlace& place){
    const double here = along(place);
    if (here > m_length - END_REACHED && paldea_distance(place, m_path.back()) < 2 * END_REACHED){
        return std::nullopt;
    }
    if (here < m_farthest - FELL_BACK){
        m_falls++;
        m_fell_at = m_farthest;
        m_farthest = here;
        m_stuck = 0;
    }else if (here > m_farthest + 2){
        m_stuck = 0;
    }else if (m_stepped){
        m_stuck++;
    }
    m_farthest = std::max(m_farthest, here);

    //  Something is in the way: to the middle of the path first. If that does not help, the map is a few
    //  meters off there, or a tree stands on the path: around it on the right, where there is no wall, and
    //  then on the left. Straight to the side first, as the player does not slide along a round thing.
    static const struct{ double ahead, aside; } TRIES[] = {
        {LOOK_AHEAD, 0}, {2, 0}, {4, 1.5}, {0, 3}, {LOOK_AHEAD, 3}, {0, -2.5}, {5, -2.5}, {LOOK_AHEAD, 2}, {4, 0},
    };
    const auto& plan = TRIES[std::min<size_t>(m_stuck, std::size(TRIES) - 1)];
    //  The valley is on the left. Where the player fell down into it, further to the right.
    const double away = m_falls > 0 && here > m_fell_at - FELL_BACK ? 1.5 * m_falls : 0;
    const MapPlace to = at(std::min(here + plan.ahead, m_length), plan.aside + away);

    m_stepped = true;
    return Step{direction_to(place, to), std::max(time_to(place, to), Milliseconds(300)), to};
}


bool is_titan_battle(VideoStream& stream, ProControllerContext& context){
    //  The bar can come up a little later than the menu.
    for (size_t c = 0; c < 4; c++){
        context.wait_for_all_requests();
        const VideoSnapshot screen = stream.video().snapshot();
        if (screen && sees_titan_hp_bar(screen)){
            stream.log("This is the battle with the Titan.", COLOR_BLUE);
            return true;
        }
        context.wait_for(std::chrono::milliseconds(1000));
    }
    stream.log("This is not the battle with the Titan, but a wild one.");
    return false;
}


namespace{

//  In the valley below the wall, or on the path up from it.
bool is_near_path(const MapPlace& place){
    static const NarrowPath PATH(path_up_to_klawf());
    static const NarrowPath VALLEY({paldea_place(3352, 3618), paldea_place(3366, 3596), paldea_place(3366, 3566)});
    return PATH.away_from(place) <= FALLEN || VALLEY.away_from(place) <= 20;
}

enum class Climb{
    TITAN,      //  In the battle with it.
    OFF,        //  Not on the path any more.
};

//  The higher ground is the top of the wall. South and west of it is the valley.
bool is_on_higher_ground(const MapPlace& place){
    const MapPlace north_west = paldea_place(3376, 3495);
    const MapPlace south_east = paldea_place(3404, 3548);
    return place.x > north_west.x && place.x < south_east.x && place.y < north_west.y && place.y > south_east.y;
}

//  From somewhere on the path up to the higher ground, and there to Klawf.
Climb climb_once(
    const ProgramInfo& info, VideoStream& stream, ProControllerContext& context,
    MapPlace& here
){
    //  Where the minimap of a Switch shows the Titan first, and then around it.
    const std::vector<MapPlace> TO_KLAWF{
        paldea_place(3389, 3527), paldea_place(3383, 3535), paldea_place(3395, 3538), paldea_place(3382, 3522),
        paldea_place(3389, 3527), paldea_place(3389, 3543),
    };
    const size_t MAX_NOT_SEEN = 3;

    NarrowPath path(path_up_to_klawf());
    bool on_top = is_on_higher_ground(here);
    bool off = false;
    size_t looked = 0;
    size_t not_seen = 0;
    const bool titan = ride_with_battles(
        info, stream, context,
        [&]{ return off; },
        [&]{ return here; },
        [&](ProControllerContext& context){
            path.forget_step();
            while (!off){
                const std::optional<MapPlace> place = locate_player_closely(info, stream, context, {here, 90});
                not_seen = place ? 0 : not_seen + 1;
                here = place.value_or(here);
                const bool lost = !is_near_path(here) && !is_on_higher_ground(here);
                if (not_seen > MAX_NOT_SEEN || path.gave_up() || lost){
                    stream.log("The player is not on the path to Klawf, or does not get ahead on it.", COLOR_ORANGE);
                    off = true;
                    return;
                }
                if (on_top && !is_on_higher_ground(here)){
                    path.restart();
                    on_top = false;
                }
                const std::optional<NarrowPath::Step> step = on_top ? std::nullopt : path.next(here);
                on_top = !step;
                if (!on_top){
                    turn_to(info, stream, context, step->direction);
                    ride_to(stream, context, {0, +1}, step->duration);
                    context.wait_for_all_requests();
                    here = step->expected;
                    continue;
                }
                if (looked >= TO_KLAWF.size()){
                    off = true;
                    return;
                }
                stream.log("On the higher ground. Walking to Klawf.", COLOR_BLUE);
                const MapPlace& klawf = TO_KLAWF[looked];
                looked++;
                turn_to(info, stream, context, direction_to(here, klawf));
                ride_to(stream, context, {0, +1}, time_to(here, klawf) + Milliseconds(500));
                context.wait_for_all_requests();
                here = klawf;
            }
        },
        nullptr,
        [&](ProControllerContext& context){ return is_titan_battle(stream, context); }
    );
    return titan ? Climb::TITAN : Climb::OFF;
}

}


void climb_to_klawf(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
    const size_t MAX_CLIMBS = 4;
    const auto is_klawf = [&](ProControllerContext& context){ return is_titan_battle(stream, context); };

    MapPlace here = foot_of_the_wall();
    for (size_t climbs = 0; climbs < MAX_CLIMBS; climbs++){
        bool found = false;
        bool titan = ride_with_battles(
            info, stream, context,
            [&]{ return found; },
            [&]{ return here; },
            [&](ProControllerContext& context){
                here = locate_player(info, stream, context, {here, 200}).value_or(here);
                found = true;
            },
            nullptr, is_klawf
        );
        if (titan){
            return;
        }
        const bool on_top = is_on_higher_ground(here);
        if (!is_near_path(here) && !on_top){
            //  Behind the cliffs around it. From the last save there is a way.
            break;
        }

        const NarrowPath path(path_up_to_klawf());
        if (!on_top && (path.away_from(here) > FALLEN || paldea_distance(here, foot_of_the_wall()) < FALLEN)){
            stream.log("To the foot of the wall with Klawf.", COLOR_BLUE);
            if (ride_by_map(
                info, stream, context,
                {paldea_place(3352, 3618), paldea_place(3364, 3598), paldea_place(3365, 3578), foot_of_the_wall()},
                nullptr, MAP_WALK_SPEED, is_klawf
            )){
                return;
            }
            //  Up to the wall, so that Klawf runs up to the higher ground.
            bool at_the_wall = false;
            titan = ride_with_battles(
                info, stream, context,
                [&]{ return at_the_wall; },
                []{ return foot_of_the_wall(); },
                [&](ProControllerContext& context){
                    turn_to(info, stream, context, 0);
                    ride_to(stream, context, {0, +1}, Milliseconds(4000));
                    context.wait_for_all_requests();
                    at_the_wall = true;
                },
                nullptr, is_klawf
            );
            if (titan){
                return;
            }
            here = foot_of_the_wall();
        }

        stream.log("Up the path to Klawf.", COLOR_BLUE);
        if (climb_once(info, stream, context, here) == Climb::TITAN){
            return;
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "climb_to_klawf(): The player did not get up to Klawf.",
        stream
    );
}

void walk_to_klawf(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
    ride_by_map(info, stream, context, route_to_klawf(), nullptr, MAP_WALK_SPEED);
    climb_to_klawf(info, stream, context);
}


void walk_down_to_klawf(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
    //  Pokemon Automation's way first: straight down to the valley. Then around in the valley.
    const double DOWN = 2.83;
    const std::vector<MapPlace> SEARCH{
        paldea_place(3377, 3564), paldea_place(3365, 3558), paldea_place(3364, 3598), paldea_place(3388, 3564),
    };
    const size_t MAX_BATTLES = 10;

    size_t leg = 0;
    size_t battles = 0;
    MapPlace here = path_up_to_klawf().back();
    while (leg <= SEARCH.size() && battles <= MAX_BATTLES){
        NormalBattleMenuWatcher battle(COLOR_BLUE);
        AdvanceDialogWatcher dialog(COLOR_RED);
        context.wait_for_all_requests();
        int ret = 0;
        try{
            ret = run_until<ProControllerContext>(
                stream, context,
                [&](ProControllerContext& context){
                    if (leg == 0){
                        turn_to(info, stream, context, DOWN);
                        ride_to(stream, context, {0, +1}, Milliseconds(35000));
                        return;
                    }
                    const MapPlace& to = SEARCH[leg - 1];
                    here = locate_player(info, stream, context, {here, 200}).value_or(here);
                    turn_to(info, stream, context, direction_to(here, to));
                    //  A little further, against the wall too.
                    ride_to(stream, context, {0, +1}, time_to(here, to) + Milliseconds(1500));
                    context.wait_for_all_requests();
                    here = to;
                },
                {battle, dialog}
            );
        }catch (UnexpectedBattleException&){}
        context.wait_for(std::chrono::milliseconds(100));

        if (ret == 1){
            stream.log("Klawf again.", COLOR_BLUE);
            return;
        }
        if (ret == 0){
            if (is_titan_battle(stream, context)){
                return;
            }
            battles++;
            run_wild_battle_press_A(stream, context, BattleStopCondition::STOP_OVERWORLD);
            continue;
        }
        leg++;
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "walk_down_to_klawf(): Klawf is not found again after the first part of the battle.",
        stream
    );
}


void walk_from_klawf_to_artazon(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context){
    const std::vector<MapPlace>& route = route_from_klawf_to_artazon();
    ride_by_map(info, stream, context, route, nullptr, MAP_WALK_SPEED);
    ride_up_to_pokecenter(info, stream, context, route.back(), artazon_west_pokecenter(), {
        {paldea_place(3602, 3740), paldea_place(3616, 3740)},
        {paldea_place(3602, 3734), paldea_place(3616, 3738)},
        {paldea_place(3602, 3747), paldea_place(3616, 3742)},
        {paldea_place(3602, 3722), paldea_place(3616, 3722), paldea_place(3616, 3738)},
    }, MAP_WALK_SPEED);
}


namespace{

class Test_RoutesAroundKlawf : public UnitTest{
public:
    Test_RoutesAroundKlawf() : UnitTest("PokemonSV::StoryKlawf - the routes to Klawf and to Artazon") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        const std::vector<MapPlace>& there = route_to_klawf();
        const std::vector<MapPlace>& on = route_from_klawf_to_artazon();
        const MapPlace foot = path_up_to_klawf().front();
        if (paldea_distance(there.front(), south_province_area_three_pokecenter()) > 1){
            return "It does not start at the Pokecenter.";
        }
        if (paldea_distance(there.back(), foot) > 1 || paldea_distance(on.front(), foot) > 1){
            return "A route does not meet the path at the foot of the wall.";
        }
        if (paldea_distance(on.back(), artazon_west_pokecenter()) > 20){
            return "It does not end next to the Pokecenter of Artazon.";
        }
        for (const MapPlace& pokecenter : {south_province_area_three_pokecenter(), artazon_west_pokecenter()}){
            if (paldea_distance(pokecenter, closest_pokecenter(pokecenter)) > 1){
                return "Not a Pokecenter.";
            }
        }

        //  In meters, as circles: cliffs next to the road, and where the old way got stuck.
        struct Obstacle{
            std::string name;
            double x, z, radius;
        };
        const std::vector<Obstacle> OBSTACLES{
            {"the cliff at (3044, 3728)", 3052, 3732, 12},
            {"the cliff south of the road", 3095, 3700, 15},
            {"the cliff north of the road", 3060, 3670, 14},
            {"the cliff at (3181, 3653)", 3190, 3645, 8},
            {"the hill in the valley", 3320, 3580, 22},
            {"the cliff east of the valley", 3391, 3592, 9},
            {"the cliffs north of the road", 3450, 3640, 20},
            {"the cliffs south of the road", 3450, 3700, 10},
            {"the cliff at the bend", 3550, 3685, 20},
        };
        for (const std::vector<MapPlace>* route : {&there, &on}){
            for (size_t c = 1; c < route->size(); c++){
                const MapPlace& a = (*route)[c - 1];
                const MapPlace& b = (*route)[c];
                if (paldea_distance(a, b) > 50){
                    return "Leg " + std::to_string(c) + " is too long.";
                }
                for (int step = 0; step <= 20; step++){
                    for (const Obstacle& obstacle : OBSTACLES){
                        if (paldea_distance(between(a, b, step / 20.0), paldea_place(obstacle.x, obstacle.z)) < obstacle.radius){
                            return "Leg " + std::to_string(c) + " leads through " + obstacle.name + ".";
                        }
                    }
                }
            }
        }
        return true;
    }
};

//  Up the path, with a wall 3 meters to the left of it and a slope 6 meters to the right. The map shows
//  the player a few meters off.
class Test_PathUpToKlawf : public UnitTest{
public:
    Test_PathUpToKlawf() : UnitTest("PokemonSV::StoryKlawf - up the narrow path") {}

    //  How far to the right of the path the place is, in meters. In the valley, which is wide, 0.
    static double side_of(const MapPlace& place){
        if (place.x < paldea_place(3393, 0).x && place.y < paldea_place(0, 3555).y){
            return 0;
        }
        const std::vector<MapPlace>& path = path_up_to_klawf();
        double closest = -1;
        double side = 0;
        for (size_t leg = 1; leg < path.size(); leg++){
            const MapPlace& a = path[leg - 1];
            const MapPlace& b = path[leg];
            const double away = paldea_distance(place, between(a, b, part_of(place, a, b)));
            if (closest < 0 || away < closest){
                closest = away;
                side = (b.y - a.y) * (place.x - a.x) - (b.x - a.x) * (place.y - a.y);
            }
        }
        return side < 0 ? -closest : closest;
    }

    //  How many steps it took, or 0 if the player fell off or gave up.
    //  `wall`: how far to the left of the path it is, in meters.
    //  `tree`: the player stops against it, and does not slide along it.
    static size_t climb(const MapPlace& start, double off_x, double off_z, double wall, const MapPlace* tree = nullptr){
        NarrowPath climb(path_up_to_klawf());
        MapPlace player = start;
        for (size_t steps = 1; steps < 60; steps++){
            //  Half a meter more or less each time.
            const double wobble = steps % 2 == 0 ? 0.5 : -0.5;
            const MapPlace off = paldea_place(off_x + wobble, off_z - wobble);
            const MapPlace seen{player.x + off.x, player.y + off.y};
            const std::optional<NarrowPath::Step> step = climb.next(seen);
            if (!step){
                return steps;
            }
            if (climb.gave_up()){
                return 0;
            }
            //  20 cm at a time. Along the wall the player slides.
            const int count = (int)(WALK_SPEED * (double)step->duration.count() / 1000 / 0.2);
            for (int c = 0; c < count; c++){
                const MapPlace ahead = paldea_place(-std::sin(step->direction) * 0.2, -std::cos(step->direction) * 0.2);
                const double side = side_of(player);
                for (const MapPlace& next : {
                    MapPlace{player.x + ahead.x, player.y + ahead.y},
                    MapPlace{player.x + ahead.x, player.y},
                    MapPlace{player.x, player.y + ahead.y},
                }){
                    const double next_side = side_of(next);
                    if (tree && paldea_distance(next, *tree) < 0.9){
                        break;
                    }
                    if (next_side > 6){
                        return 0;
                    }
                    if (next_side >= -wall || next_side > side){
                        player = next;
                        break;
                    }
                }
            }
        }
        return 0;
    }

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        //  Where the player stood after the walk to the wall, in the tries on a Switch.
        const std::vector<MapPlace> STARTS{
            paldea_place(3377, 3567), paldea_place(3375, 3561), paldea_place(3385, 3558), paldea_place(3372, 3565),
        };
        const std::vector<std::pair<double, double>> OFF{
            {0, 0}, {2, 0}, {-2, 0}, {0, 2}, {0, -2}, {1.5, 1.5}, {-1.5, -1.5},
        };
        for (const MapPlace& start : STARTS){
            for (const std::pair<double, double>& off : OFF){
                for (double wall : {3.0, 1.5}){
                    const size_t steps = climb(start, off.first, off.second, wall);
                    if (steps == 0 || steps > 30){
                        return "With a map that is off by " + std::to_string(off.first) + ", " + std::to_string(off.second) +
                            " and the wall at " + std::to_string(wall) + ": " +
                            (steps == 0 ? std::string("did not get up.") : std::to_string(steps) + " steps.");
                    }
                }
            }
        }
        const NarrowPath path(path_up_to_klawf());
        //  Measured in a recording of a Switch: the edge of the rock next to the path, and a dead tree.
        for (const MapPlace& place : {
            paldea_place(3400, 3559), paldea_place(3405, 3556), paldea_place(3408, 3551), paldea_place(3410, 3540),
            paldea_place(3415, 3548),
        }){
            if (path.away_from(place) < 2){
                return "The path is too close to the rock or to the tree.";
            }
        }
        //  A tree on the path, and a meter next to it.
        for (size_t leg = 3; leg < path_up_to_klawf().size() - 1; leg++){
            const MapPlace& a = path_up_to_klawf()[leg - 1];
            const MapPlace& b = path_up_to_klawf()[leg];
            const double length = paldea_distance(a, b);
            for (double aside : {-1.0, 0.0, 1.0}){
                for (const std::pair<double, double>& off : OFF){
                    const MapPlace middle = between(a, b, 0.5);
                    const MapPlace tree{middle.x + (b.y - a.y) / length * aside, middle.y - (b.x - a.x) / length * aside};
                    const size_t steps = climb(STARTS[0], off.first, off.second, 3, &tree);
                    if (steps == 0 || steps > 30){
                        return "With a tree on leg " + std::to_string(leg) + ", " + std::to_string(aside) +
                            " and a map that is off by " + std::to_string(off.first) + ", " + std::to_string(off.second) + ": " +
                            (steps == 0 ? std::string("did not get up.") : std::to_string(steps) + " steps.");
                    }
                }
            }
        }
        //  Where the fifth try ended after it had fallen off, and where the fourth one did.
        if (path.away_from(paldea_place(3414, 3571)) < FALLEN || path.away_from(paldea_place(3343, 3605)) < FALLEN){
            return "It does not notice that the player fell off.";
        }
        {
            //  From the top down into the valley: up again, but not endlessly.
            NarrowPath again(path_up_to_klawf());
            for (size_t c = 0; c < 3; c++){
                if (again.gave_up() || !again.next(paldea_place(3406, 3521)) || !again.next(paldea_place(3377, 3556))){
                    return "It does not go up again after a fall.";
                }
            }
            if (!again.gave_up()){
                return "It goes up again endlessly.";
            }
        }
        if (
            !is_on_higher_ground(path_up_to_klawf().back()) ||
            is_on_higher_ground(paldea_place(3385, 3557)) || is_on_higher_ground(paldea_place(3373, 3549))
        ){
            return "It does not know where the higher ground is.";
        }
        //  At the wall, 4 seconds to the north of its foot.
        if (!is_near_path(paldea_place(3373, 3549))){
            return "It does not get away from the wall.";
        }
        if (is_near_path(paldea_place(3414, 3571)) || !is_near_path(paldea_place(3350, 3600))){
            return "It does not know from where there is a way back.";
        }
        return true;
    }
};

}

void add_tests_StoryKlawf(UnitTestDatabase& database){
    database.add<Test_RoutesAroundKlawf>();
    database.add<Test_PathUpToKlawf>();
}


}
}
}
