/*  BDSP AutoStory - Planned Route
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <format>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "Pokemon/Navigation/Grid/Trace/Pokemon_RouteLog.h"
#include "Pokemon/Navigation/Grid/Planning/Pokemon_WanderRecovery.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryWalkRules.h"
#include "PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryWallRecovery.h"
#include "PokemonBDSP_AutoStoryLegBattle.h"
#include "PokemonBDSP_AutoStoryLocation.h"
#include "PokemonBDSP_AutoStoryRouteChoice.h"
#include "PokemonBDSP_AutoStoryPlannedRoute.h"
#include "PokemonBDSP_AutoStoryRouteSteps.h"
#include "PokemonBDSP_AutoStoryWalkDpad.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace std::chrono_literals;
using namespace Pokemon;


namespace{

//  World tiles as tiles of the named maps, for the shared route log
//  (Pokemon_RouteLog.h); a tile no map holds is a "world" tile.
std::vector<RouteTile> route_tiles(const StoryWorld& maps, const std::vector<TilePos>& tiles){
    std::vector<RouteTile> out;
    for (const TilePos& pos : tiles){
        const std::optional<MapTile> local = maps.to_local(pos);
        out.push_back(local ? RouteTile{local->map, local->pos} : RouteTile{"world", pos});
    }
    return out;
}

std::string describe(const StoryWorld& maps, const std::vector<TilePos>& tiles){
    return describe(route_tiles(maps, tiles));
}

RouteLogLeg route_log_leg(const TileLeg& leg){
    return {.action = RouteLegAction::WALK, .direction = leg.direction, .tiles = leg.tiles,
        .end = leg.ends_at_wall ? RouteLegEnd::WALL : RouteLegEnd::OPEN};
}

PlannedRouteLeg planned_route_leg(const StoryWorld& maps, const PlannedLeg& leg){
    return {.leg = route_log_leg(leg.leg), .after = route_tiles(maps, leg.after)};
}

void log_plan(RouteIO& io, const StoryWorld& maps, const std::string& label, const std::vector<TilePos>& from, const std::vector<PlannedLeg>& legs){
    std::vector<PlannedRouteLeg> logged;
    for (const PlannedLeg& leg : legs){
        logged.push_back(planned_route_leg(maps, leg));
    }
    io.note(std::format("{}{}", ROUTE_LOG_TAG, route_plan_line(label, route_tiles(maps, from), logged)), RouteNote::LOG);
}

//  Logs a leg that ended on its planned tiles, and how that is known: an
//  open leg counts its taps through a wild battle, so its end is assumed; a
//  leg to a wall is walked again to its wall.
void log_leg_done(RouteIO& io, const StoryWorld& maps, const std::string& label, const PlannedLeg& planned, size_t wild_battles){
    const bool assumed = !planned.leg.ends_at_wall && wild_battles > 0;
    io.note(std::format("{}{}", ROUTE_LOG_TAG, route_leg_end_line(label, route_log_leg(planned.leg), route_tiles(maps, planned.after),
        assumed ? EndBasis::ASSUMED : EndBasis::WALKED, assumed ? std::to_string(wild_battles) + " wild battle(s) on the way" : "")), RouteNote::LOG);
}

//  The map all of `tiles` are on, or empty if they are on several or none.
std::string map_of(const StoryWorld& maps, const std::vector<TilePos>& tiles){
    std::string name;
    for (const TilePos& pos : tiles){
        const std::optional<MapTile> tile = maps.to_local(pos);
        if (!tile || (!name.empty() && tile->map != name)){
            return "";
        }
        name = tile->map;
    }
    return name;
}

} // namespace

namespace{

std::vector<TilePos> sorted_unique(std::vector<TilePos> tiles){ return detail::sorted_unique_tiles(std::move(tiles)); }

std::string quoted_list(const std::vector<std::string>& reads){
    std::string text;
    for (const std::string& read : reads){
        text += (text.empty() ? "\"" : ", \"") + read + "\"";
    }
    return text;
}

//  Whether a walk to the wall never moved: no chunk changed and its time
//  counts no tile. It stopped where it began, so whoever stopped it stands
//  on the next tile, however short the leg. On lab-B (2026-11-08 16:50,
//  01.08) Route 204's youngster, who wanders (12, 2) to (14, 2), stood a
//  tile ahead of the leg "west 2 (to wall)" from (13, 2). The wait for the
//  way needed a stop three tiles short of the wall, so he was talked to at
//  once, and the replan from both (12, 2) and (13, 2) found no plan: an
//  uncertain start needs a wall both tiles reach, and no wall is anchored
//  from a tile someone wanders on.
bool never_moved(const WalkResult& walk, size_t walked_tiles){
    return walk.stop == WalkStop::BLOCKED && walk.moved_chunks == 0 && walked_tiles == 0;
}

//  Legs to a wall this many tiles or shorter must walk every tile: a tile
//  short is someone in the way, not the time count's slack. On lab-B
//  (2026-11-08, 01.08) Route 204's youngster stopped "west 2 (to wall)"
//  after 1 tile; a tile short passed as at the wall, the route logged
//  arriving at (11, 2) from (13, 2), and the taps north hit the cliff.
constexpr size_t EXACT_WALL_LEG_TILES = 3;

//  The fewest tiles a leg to a wall `expected_tiles` away must have walked
//  to count as at its wall.
size_t min_tiles_at_wall(size_t expected_tiles){
    return expected_tiles > EXACT_WALL_LEG_TILES ? expected_tiles * 7 / 10 : expected_tiles;
}

//  Whether a leg's walk goes on to the next leg or the route plans again.
enum class LegNext{
    NEXT_LEG,
    REPLAN,
    ARRIVED_EARLY,  //  through a warp at the leg's end (walk_route_to_warp())
    SCENE,          //  the next step's scene started (RouteWalkPlan::scene_next)
};
//  How far past a leg's end a walk that ran on may have gone.
constexpr size_t WARP_SLIDE_TILES = 2;

//  What stopped a walk when we tried to talk to it: a person answers A; a
//  wall or object does not.
enum class Blocker{
    THING,
    PERSON,
};

//  One planned leg as it is walked: where it goes, and the location
//  banners read on the way.
struct LegWalk{
    const PlannedLeg& planned;
    std::string label;
    std::string map_before;
    std::string map_after;
    std::vector<std::string> banners = {};
    WalkResult result{WalkStop::LIMIT, 0ms, 0};
    //  Tiles the first tap of an open leg moved (see open_leg()).
    size_t turn_moved = 0;
    //  Taps through a corner (unstick_wall_leg()): each may have moved a tile
    //  that the count of the walk does not have.
    size_t uncounted_taps = 0;
};

bool banner_ok(const LegWalk& walk){
    return std::any_of(walk.banners.begin(), walk.banners.end(), [&](const std::string& read){
        return location_banner_matches(read, walk.map_after);
    });
}

//  Notes the location banners the walk passes, to check map changes. A wild
//  battle or a second walk to the wall may follow the banner: any banner
//  seen during the leg counts.
bool watch_banner(LegWalk& walk, const ImageViewRGB32& screen){
    if (walk.banners.empty() || (!walk.map_after.empty() && !banner_ok(walk) && walk.banners.size() < 8)){
        const std::string read = read_location_banner(screen);
        if (!read.empty() && (walk.banners.empty() || walk.banners.back() != read)){
            walk.banners.push_back(read);
        }
    }
    return false;
}

//  Running on the D-pad, reading the banners on the way.
DpadWalkOptions run_watching(LegWalk& walk){
    return {.arrived = [&walk](const ImageViewRGB32& screen){ return watch_banner(walk, screen); }, .pace = DpadPace::RUN};
}

//  walk_route(): plans, walks each leg, and plans again from where the walk
//  turned out to be when something stopped it.
class RouteWalker{
public:
    RouteWalker(RouteIO& io, const StoryWorld& maps, RouteTrainers& trainers, const RouteWalkPlan& plan)
        : m_io(io)
        , m_maps(maps)
        , m_grid(maps)
        , m_trainers(trainers)
        , m_plan(plan)
    {}

    RouteEnd run(std::vector<TilePos> from);

private:
    std::vector<PlannedLeg> plan_legs(bool first);
    std::optional<std::vector<PlannedLeg>> find_legs(bool first) const;
    LegNext walk_leg(const PlannedLeg& planned, size_t number, size_t count);
    std::vector<TilePos> arrive() const;

    //  Legs to a wall.
    LegNext wall_leg(LegWalk& walk);
    size_t nearest_wall_tiles(Direction direction) const;
    bool finish_interrupted_wall(LegWalk& walk, Milliseconds limit);
    std::optional<LegNext> wall_or_wanderer(LegWalk& walk, size_t walked_tiles, size_t nearest);
    std::optional<LegNext> wait_for_wanderer(LegWalk& walk, const std::vector<TilePos>& zone);
    size_t unstick_wall_leg(LegWalk& walk, size_t walked_tiles, size_t nearest);
    LegNext stopped_short_of_wall(LegWalk& walk, size_t walked_tiles);
    LegNext stopped_near_count(size_t walked_tiles, Blocker blocker, LegWalk& walk);
    LegNext stopped_well_short(size_t walked_tiles, bool first_moved, LegWalk& walk);
    void check_at_wall(LegWalk& walk, size_t walked_tiles = SIZE_MAX, size_t expected_tiles = SIZE_MAX);
    LegNext on_to_wall(LegWalk& walk);
    LegNext handle_wall_transition(const LegWalk& walk);

    //  Open legs, tapped.
    LegNext open_leg(LegWalk& walk);
    LegNext interrupted_open_leg(LegWalk& walk);
    void turn_tap(LegWalk& walk);
    LegNext blocked_open_leg(LegWalk& walk, size_t moved);

    //  After each leg.
    void check_banners(LegWalk& walk);
    LegNext after_leg(LegWalk& walk);
    std::vector<size_t> watching_trainers(const std::vector<std::vector<TilePos>>& paths) const;
    LegNext unknown_trainer(LegWalk& walk, const std::vector<std::vector<TilePos>>& paths);
    LegNext known_trainer(LegWalk& walk, const std::vector<std::vector<TilePos>>& paths, const std::vector<size_t>& watching);

    Blocker talk_to_blocker(const std::string& leg_label);
    LegNext replan_from(const LegWalk& walk, std::vector<TilePos> stopped, const std::string& why);
    bool forget_wanderers();
    void mark_blocker(const LegWalk& walk, const std::vector<TilePos>& stopped, Blocker blocker);
    void mark_tiles_past(const LegWalk& walk, const std::vector<TilePos>& stopped);

    RouteIO& m_io;
    const StoryWorld& m_maps;
    //  Our own copy, so things found in the way can be added to it.
    StoryWorld m_grid;
    //  Those things: a wall, or a tile to keep off.
    struct Mark{
        TilePos pos;
        bool wall;
        bool wanderer;      //  It may be someone who wanders, who will not stay there.
    };
    void mark(const Mark& seen);
    void put(const Mark& seen);
    bool wanders_ahead(const std::vector<TilePos>& stopped, Direction direction) const;
    std::vector<Mark> m_marks;
    RouteTrainers& m_trainers;
    const RouteWalkPlan& m_plan;
    std::vector<TilePos> m_from;
    //  Which way the player faces, once a leg has set it.
    std::optional<Direction> m_facing;
    //  Every banner read on the way, to check the map we arrive on against.
    std::vector<std::string> m_all_banners;
    std::string m_map_start;
    WarpSeen m_warp;
    //  Dialogue the map does not explain, so far on this route.
    size_t m_unexplained_talks = 0;
};

RouteEnd RouteWalker::run(std::vector<TilePos> from){
    //  Tiles to avoid are ground the game lets us walk on (a trainer's line
    //  of sight), so they are off the map, not walls: a leg must not end
    //  "at" one, or the walk would run on through it.
    for (const TilePos& pos : m_plan.avoid){
        if (std::find(from.begin(), from.end(), pos) == from.end()){
            m_grid.uncover(pos);
        }
    }
    m_from = std::move(from);
    m_facing = m_plan.start_facing;
    m_map_start = map_of(m_maps, m_from);
    for (size_t plans = 0; plans < 8; plans++){
        const std::vector<PlannedLeg> legs = plan_legs(plans == 0);
        m_io.note(m_plan.label + ": " + std::to_string(legs.size()) + " legs planned", RouteNote::STATUS);
        log_plan(m_io, m_maps, m_plan.label, m_from, legs);
        LegNext next = LegNext::NEXT_LEG;
        for (size_t number = 1; number <= legs.size() && next == LegNext::NEXT_LEG; number++){
            next = walk_leg(legs[number - 1], number, legs.size());
        }
        if (next != LegNext::REPLAN){
            return {next == LegNext::NEXT_LEG ? arrive() : m_from, m_warp, next == LegNext::SCENE, m_facing};
        }
    }
    detail::fail(m_io, m_plan.label + ": too many plans.");
}

std::vector<PlannedLeg> RouteWalker::plan_legs(bool first){
    std::optional<std::vector<PlannedLeg>> legs = find_legs(first);
    if (!legs && forget_wanderers()){
        m_io.note("[Route] " + m_plan.label + ": no way round those who wander where we met them; waiting for the way to clear.", RouteNote::WARNING);
        m_io.press(detail::WAIT_FOR_THE_WAY);
        legs = find_legs(false);
    }
    if (!legs){
        detail::fail(m_io, m_plan.label + ": no plan from " + describe(m_maps, m_from) + ".");
    }
    return std::move(*legs);
}

std::optional<std::vector<PlannedLeg>> RouteWalker::find_legs(bool first) const{
    std::optional<std::vector<PlannedLeg>> legs = plan_walk({m_grid, m_from, m_plan.goal, m_plan.costs, m_plan.speed, {}, m_plan.goal_is_trigger}, first);
    if (!legs){
        //  From a few possible tiles the exact-open-leg costs found no
        //  plan where the default ones did (r240a, three tiles on Route
        //  204's row 27); the default plan is longer but sound.
        m_io.note("[Route] " + m_plan.label + ": no plan with the route costs from " + describe(m_maps, m_from) +
            "; trying the default costs.", RouteNote::WARNING);
        legs = plan_recovered_route(m_grid, m_from, m_plan.goal, RobustPlanCosts());
    }
    if (!legs){
        //  Some joggers and strollers of Sinnoh have half a route to themselves:
        //  there is no way that does not go along with them (Route 209).
        m_io.note("[Route] " + m_plan.label + ": no plan clear of those who wander; trying among them.", RouteNote::WARNING);
        RobustPlanCosts among = m_plan.costs;
        among.forbid_along_wander = false;
        legs = plan_recovered_route(m_grid, m_from, m_plan.goal, among);
    }
    if (!legs && !m_plan.avoid.empty()){
        m_io.note("[Route] " + m_plan.label + ": no plan avoiding hazard tiles; trying without hazard avoidance.", RouteNote::WARNING);
        legs = plan_recovered_route(m_maps, m_from, m_plan.goal, m_plan.costs);
        if (!legs){
            legs = plan_recovered_route(m_maps, m_from, m_plan.goal, RobustPlanCosts());
        }
    }
    return legs;
}

LegNext RouteWalker::walk_leg(const PlannedLeg& planned, size_t number, size_t count){
    m_io.note(route_leg_line(number, count, planned_route_leg(m_maps, planned)), RouteNote::STATUS);
    LegWalk walk{
        .planned = planned,
        .label = m_plan.label + ": " + to_string(planned.leg),
        .map_before = map_of(m_maps, m_from),
        .map_after = map_of(m_maps, planned.after),
    };
    const LegNext next = planned.leg.ends_at_wall ? wall_leg(walk) : open_leg(walk);
    if (next == LegNext::REPLAN){
        return next;
    }
    m_facing = planned.leg.direction;
    if (walk.result.stop == WalkStop::TRANSITION){
        if (!warp_within(m_grid, m_from, planned.leg.direction, planned.leg.tiles + WARP_SLIDE_TILES)){
            detail::fail(m_io, walk.label + ": unexpected transition.");
        }
        m_io.note("[Route] " + walk.label + ": through the warp at its end (" + describe(walk.result.warp) + "); handing over.", RouteNote::WARNING);
        m_warp = walk.result.warp;
        return LegNext::ARRIVED_EARLY;
    }
    check_banners(walk);
    return after_leg(walk);
}

//  Legs whose ends span two maps skip the per-leg check; the walk as a
//  whole must still have seen the banner of the map it ends on.
std::vector<TilePos> RouteWalker::arrive() const{
    const std::string map_end = map_of(m_maps, m_from);
    const bool changed_map = !m_map_start.empty() && !map_end.empty() && map_end != m_map_start;
    bool seen = std::any_of(m_all_banners.begin(), m_all_banners.end(), [&](const std::string& read){
        return location_banner_matches(read, map_end);
    });
    //  The banner can come up after the last leg ends: Sandgem's showed about
    //  a second later (r35). Watch for it a while (3 s) before judging. Counted in
    //  pauses, not by the clock: a simulated game has nothing to wait for.
    for (size_t pause = 0; changed_map && !seen && pause < 12; pause++){
        m_io.look([&](const ImageViewRGB32& screen){
            seen = location_banner_matches(read_location_banner(screen), map_end);
        });
        if (!seen){
            m_io.press({.kind = RouteInputKind::PAUSE, .direction = Direction::NORTH, .hold = 250ms, .release = 0ms,
                .count = 1, .end = RouteInputEnd::QUEUED});
        }
    }
    //  No banner read at all is only a warning (r20-r22: none we could read on
    //  the Lakefront-to-Route 201 crossing); the next step checks where we are.
    if (changed_map && !seen && m_all_banners.empty()){
        m_io.note("[Route] " + m_plan.label + ": no banner read for " + map_end + "; going on.", RouteNote::WARNING);
    }else if (changed_map && !seen){
        const std::string reads = quoted_list(m_all_banners);
        detail::fail(m_io, m_plan.label + ": arrived at " + describe(m_maps, m_from) + " on the map, but " + map_end +
            "'s location banner never showed (read " + (reads.empty() ? "nothing" : reads) + ").");
    }
    m_io.note(std::format("{}{}", ROUTE_LOG_TAG, route_arrived_line(m_plan.label, route_tiles(m_maps, m_from))), RouteNote::LOG);
    return m_from;
}


size_t RouteWalker::nearest_wall_tiles(Direction direction) const{
    size_t nearest = SIZE_MAX;
    for (const TilePos& pos : m_from){
        nearest = std::min(nearest, slide_to_wall(m_grid, pos, direction).tiles);
    }
    return nearest;
}

//  Run (B held) on the D-pad: a leg to a wall ends at the wall however fast
//  we get there, and the D-pad keeps to the row.
LegNext RouteWalker::wall_leg(LegWalk& walk){
    const TileLeg& leg = walk.planned.leg;
    const Milliseconds limit = detail::wall_limit(leg);
    walk.result = m_io.walk_to_wall({.direction = walk.planned.leg.direction, .limit = limit, .label = walk.label, .options = run_watching(walk)});
    const size_t nearest = nearest_wall_tiles(leg.direction);
    const Milliseconds per_tile = route_ms_per_tile(leg.direction, m_plan.speed);
    const size_t before_tiles = walk.result.moved_chunks == 0 ? 0 : detail::tiles_moved(walk.result, per_tile);
    if (finish_interrupted_wall(walk, limit)){
        if (const std::optional<LegNext> next = wall_or_wanderer(walk, nearest, nearest)){
            return *next;
        }
        const size_t after = walk.result.moved_chunks == 0 ? 0 : detail::tiles_moved(walk.result, per_tile);
        return never_moved(walk.result, after) && nearest != SIZE_MAX && before_tiles < min_tiles_at_wall(nearest)
            ? stopped_short_of_wall(walk, before_tiles) : LegNext::NEXT_LEG;
    }
    size_t walked_tiles = detail::tiles_moved(walk.result, per_tile);
    if (walk.result.stop == WalkStop::BLOCKED && nearest != SIZE_MAX && walked_tiles >= nearest){
        m_io.note(std::format("[Speed] {} {}: {} tiles in {} ms to the wall.",
            m_plan.speed == MoveSpeed::RUN ? "run" : "walk", direction_name(leg.direction), nearest, walk.result.walked.count()), RouteNote::LOG);
    }
    if (const std::optional<LegNext> next = wall_or_wanderer(walk, walked_tiles, nearest)){
        return *next;
    }
    const bool well_short = walked_tiles + 2 < nearest && !never_moved(walk.result, walked_tiles);
    const bool first_moved = walk.result.moved_chunks > 0;
    walked_tiles = unstick_wall_leg(walk, walked_tiles, nearest);
    if (walk.result.stop == WalkStop::BLOCKED && walked_tiles < nearest){
        return well_short ? stopped_well_short(walked_tiles, first_moved, walk) : stopped_short_of_wall(walk, walked_tiles);
    }
    if (walk.result.stop == WalkStop::LIMIT && route_wall_readable(m_grid, walk.planned.after)){
        if (nearest <= EXACT_WALL_LEG_TILES && walked_tiles < nearest){
            return stopped_short_of_wall(walk, walked_tiles);
        }
        check_at_wall(walk, walked_tiles, nearest);
    }
    return LegNext::NEXT_LEG;
}

bool RouteWalker::finish_interrupted_wall(LegWalk& walk, Milliseconds limit){
    if (walk.result.wild_battles == 0){
        return false;
    }
    for (size_t again = 0; again < 3 && walk.result.wild_battles > 0; again++){
        if (walk.result.stop == WalkStop::DIALOG || walk.result.stop == WalkStop::TRANSITION){
            return false;
        }
        if (walk.result.stop != WalkStop::LIMIT && walk.result.stop != WalkStop::BLOCKED){
            detail::fail(m_io, std::format("unconfirmed transition/dialogue during wall recovery: {}", walk.label));
        }
        m_io.note(std::format("[Route] {}: a wild battle on the way; walking to the wall again.", walk.label), RouteNote::LOG);
        walk.result = m_io.walk_to_wall({.direction = walk.planned.leg.direction, .limit = limit,
            .label = walk.label, .options = run_watching(walk)});
    }
    if (walk.result.wild_battles > 0){
        detail::fail(m_io, std::format("recovery budget exhausted: {}", walk.label));
    }
    if (walk.result.stop == WalkStop::DIALOG || walk.result.stop == WalkStop::TRANSITION){
        return false;
    }
    if (walk.result.stop != WalkStop::BLOCKED){
        check_at_wall(walk);
    }
    return true;
}

//  A walk to the wall that stopped well short of it: tap through a corner,
//  then wait for someone in the way. Returns the tiles walked by then.
size_t RouteWalker::unstick_wall_leg(LegWalk& walk, size_t walked_tiles, size_t nearest){
    const Milliseconds per_tile = route_ms_per_tile(walk.planned.leg.direction, m_plan.speed);
    const Milliseconds limit = detail::wall_limit(walk.planned.leg);
    //  A stick walk can catch a corner when we stand part of a tile off
    //  centre, where a D-pad tap, which moves whole tiles, gets through: on
    //  Route 203's stairs the walk west stopped nine times in a row and two
    //  taps crossed (r225a, 2026-10-31). Tap twice, then walk on to the wall.
    if (walk.result.stop == WalkStop::BLOCKED && walked_tiles + 2 < nearest){
        m_io.note("[Route] " + walk.label + ": stopped after about " + std::to_string(walked_tiles) +
            " tiles, short of the wall; two D-pad taps, then on to the wall.", RouteNote::WARNING);
        m_io.press({.kind = RouteInputKind::DPAD, .direction = walk.planned.leg.direction, .hold = BDSP_MOVE_MECHANICS.walk.tap.hold, .release = BDSP_MOVE_MECHANICS.walk.tap.release,
            .count = 2, .end = RouteInputEnd::DONE});
        walk.uncounted_taps = 2;
        walk.result = m_io.walk_to_wall({.direction = walk.planned.leg.direction, .limit = limit, .label = walk.label, .options = run_watching(walk)});
        walked_tiles += detail::tiles_moved(walk.result, per_tile);
    }
    //  Someone walking about may stand in the way for a moment: wait and
    //  walk to the wall again before calling it an obstacle. A walk that
    //  never moved waits on a short leg too (never_moved()).
    const auto in_the_way = [&]{
        return walk.result.stop == WalkStop::BLOCKED &&
            (walked_tiles + 2 < nearest || (nearest > 0 && never_moved(walk.result, walked_tiles)));
    };
    for (size_t again = 0; again < 2 && in_the_way(); again++){
        m_io.note("[Route] " + walk.label + ": stopped after about " + std::to_string(walked_tiles) +
            " tiles, short of the wall; waiting for the way to clear.", RouteNote::WARNING);
        m_io.press(detail::WAIT_FOR_THE_WAY);
        walk.result = m_io.walk_to_wall({.direction = walk.planned.leg.direction, .limit = limit, .label = walk.label, .options = run_watching(walk)});
        walked_tiles += detail::tiles_moved(walk.result, per_tile);
    }
    return walked_tiles;
}

//  A stop at or within two tiles of the wall (`walked_tiles` of `nearest`) on a
//  leg by ground where someone wanders may be them: wait_for_wanderer().
std::optional<LegNext> RouteWalker::wall_or_wanderer(LegWalk& walk, size_t walked_tiles, size_t nearest){
    if (walk.result.stop != WalkStop::BLOCKED || nearest == SIZE_MAX || walked_tiles + 2 < nearest){
        return std::nullopt;
    }
    const std::vector<TilePos> zone = detail::wanderers_along_wall_leg(m_grid, m_from, walk.planned.leg.direction);
    //  (A sign answers to A as a person does: past the full count it is the sign.)
    if (zone.empty() || (walked_tiles >= nearest && detail::wall_answers(m_grid, m_from, walk.planned.leg.direction))){
        return std::nullopt;
    }
    return wait_for_wanderer(walk, zone);
}

//  At a wall stop on a wanderer's zone, probe with A and delegate wait/replan
//  decisions to Pokemon::decide_wall_wander(). Returns nullopt if the initial
//  stop is a wall, or NEXT_LEG once waiting cleared the wanderer to the wall.
std::optional<LegNext> RouteWalker::wait_for_wanderer(LegWalk& walk, const std::vector<TilePos>& zone){
    constexpr Pokemon::WanderWaitPolicy policy{.max_waits = 2, .wait_duration = detail::WAIT_FOR_THE_WAY.hold, .probe_with_a = true};
    const Direction ahead = walk.planned.leg.direction;
    Pokemon::WanderWaitState wait_state;
    while (true){
        const Pokemon::WallWanderInput input{!zone.empty(), talk_to_blocker(walk.label) == Blocker::PERSON};
        const Pokemon::WallWanderDecision decision = Pokemon::decide_wall_wander(policy, wait_state, input);
        if (decision == Pokemon::WallWanderDecision::NONE){
            return wait_state.waits_used > 0 ? std::optional<LegNext>(LegNext::NEXT_LEG) : std::nullopt;
        }
        if (decision == Pokemon::WallWanderDecision::REPLAN_BEFORE_ZONE){
            std::vector<TilePos> before = detail::tiles_before_wander_zone(m_grid, zone, ahead);
            if (before.empty()){
                detail::fail(m_io, std::format("{}: someone who wanders stays in the way, and no tile before their zone fits.", walk.label));
            }
            return replan_from(walk, std::move(before), "someone who wanders by the way stands in it");
        }
        m_io.note(std::format("[Route] {}: stopped against someone who wanders by the way, not the wall; waiting for the way to clear.", walk.label), RouteNote::WARNING);
        m_io.press(detail::WAIT_FOR_THE_WAY);
        walk.result = m_io.walk_to_wall({.direction = ahead, .limit = detail::wall_limit(walk.planned.leg), .label = walk.label, .options = run_watching(walk)});
        if (finish_interrupted_wall(walk, detail::wall_limit(walk.planned.leg)) ||
            walk.result.stop == WalkStop::DIALOG || walk.result.stop == WalkStop::TRANSITION
        ){
            return LegNext::NEXT_LEG;
        }
        if (walk.result.stop != WalkStop::BLOCKED){
            check_at_wall(walk);
            return LegNext::NEXT_LEG;
        }
    }
}

LegNext RouteWalker::stopped_short_of_wall(LegWalk& walk, size_t walked_tiles){
    return stopped_near_count(walked_tiles, talk_to_blocker(walk.label), walk);
}

LegNext RouteWalker::stopped_near_count(size_t walked_tiles, Blocker blocker, LegWalk& walk){
    const size_t last = never_moved(walk.result, walked_tiles) ? 0 : walked_tiles + 1 + walk.uncounted_taps;
    std::vector<TilePos> stopped;
    for (const TilePos& pos : m_from){
        const std::vector<TilePos> path = leg_path(m_grid, pos, walk.planned.leg.direction, SIZE_MAX);
        for (size_t k = walked_tiles == 0 ? 0 : walked_tiles - 1; k <= last && k <= path.size(); k++){
            stopped.push_back(k == 0 ? pos : path[k - 1]);
        }
    }
    stopped = sorted_unique(std::move(stopped));
    if (stopped.empty()){
        detail::fail(m_io, std::format("{}: stopped early, and no tile fits.", walk.label));
    }
    mark_blocker(walk, stopped, blocker);
    if (never_moved(walk.result, walked_tiles)){
        mark_tiles_past(walk, stopped);
    }
    return replan_from(walk, std::move(stopped), std::format("stopped early after about {} tiles", walked_tiles));
}

LegNext RouteWalker::stopped_well_short(size_t walked_tiles, bool first_moved, LegWalk& walk){
    const Blocker blocker = talk_to_blocker(walk.label);
    std::vector<TilePos> stopped;
    for (const TilePos& pos : m_from){
        if (!first_moved){
            stopped.push_back(pos);
        }
        const std::vector<TilePos> path = leg_path(m_grid, pos, walk.planned.leg.direction, walked_tiles + 1 + walk.uncounted_taps);
        stopped.insert(stopped.end(), path.begin(), path.end());
    }
    stopped = sorted_unique(std::move(stopped));
    if (stopped.empty()){
        detail::fail(m_io, std::format("{}: stopped well short of the wall, and no tile fits.", walk.label));
    }
    if (stopped.size() == 1){
        mark_blocker(walk, stopped, blocker);
        return replan_from(walk, std::move(stopped), "stopped well short of the wall");
    }
    detail::BackToWallResult back = detail::tap_back_to_wall(m_grid, stopped, walk.planned.leg.direction, walk.label, m_io);
    if (back.tiles.empty()){
        return stopped_near_count(walked_tiles, blocker, walk);
    }
    if (!back.identified_stop.empty()){
        mark_blocker(walk, back.identified_stop, blocker);
    }
    const LegNext next = replan_from(walk, std::move(back.tiles), "back at the wall behind the stop");
    m_facing = Direction(((int)walk.planned.leg.direction + 2) % 4);
    return next;
}

void RouteWalker::check_at_wall(LegWalk& walk, size_t walked_tiles, size_t expected_tiles){
    if (expected_tiles != SIZE_MAX && expected_tiles > 0 && walked_tiles != SIZE_MAX){
        if (walked_tiles < min_tiles_at_wall(expected_tiles)){
            detail::fail(m_io, walk.label + ": ran out of time well short of the wall (" +
                std::to_string(walked_tiles) + " of " + std::to_string(expected_tiles) + " tiles): not where the plan has us.");
        }
    }
    WalkResult check = m_io.walk_to_wall({.direction = walk.planned.leg.direction, .limit = 2000ms,
        .label = walk.label + ": at the wall?", .options = {.arrived = nullptr, .pace = DpadPace::RUN}});
    if (check.stop == WalkStop::DIALOG){
        //  A trainer who saw us froze the walk (the "!") until its time ran
        //  out, then walked over (r241a: Aroma Lady Taylor's line crosses
        //  Route 204's corridor). Battle, then walk on to the wall: where
        //  they saw us from is not reliable (BDSP's trainers stand a few
        //  tiles from Platinum's, r242a), and a leg to a wall ends at its
        //  wall however far it got.
        m_io.note(walk.label + ": a trainer stopped us on the way; battling.", RouteNote::STATUS);
        m_trainers.fight("a trainer on the way");
        m_io.note("[Route] " + walk.label + ": on to the wall after the battle.", RouteNote::WARNING);
        walk.result = m_io.walk_to_wall({.direction = walk.planned.leg.direction, .limit = detail::wall_limit(walk.planned.leg),
            .label = walk.label + ": on to the wall", .options = run_watching(walk)});
        //  Where the walk on stopped is what counts now, not the line that
        //  stopped the check (r54: at the wall after Route 202's second
        //  trainer, and failed on the "dialog").
        check = walk.result;
    }
    if (check.stop != WalkStop::BLOCKED &&
        !(check.stop == WalkStop::LIMIT && m_io.holding_against_wall(walk.planned.leg.direction, walk.label + ": at the wall?"))
    ){
        detail::fail(m_io, walk.label + ": ran out of time short of the wall, and walking on gets " +
            walk_stop_name(check.stop) + ": not where the plan has us.");
    }
}

LegNext RouteWalker::handle_wall_transition(const LegWalk& walk){
    if (!warp_within(m_grid, m_from, walk.planned.leg.direction, walk.planned.leg.tiles + WARP_SLIDE_TILES)){
        detail::fail(m_io, std::format("{}: unexpected transition.", walk.label));
    }
    m_io.note(std::format("[Route] {}: through the warp at its end ({}); handing over.", walk.label, describe(walk.result.warp)), RouteNote::WARNING);
    m_warp = walk.result.warp;
    return LegNext::ARRIVED_EARLY;
}

//  After a battle on a leg to a wall: walk on to the wall, unless the beaten
//  trainer now blocks the corridor immediately ahead well short of the wall.
LegNext RouteWalker::on_to_wall(LegWalk& walk){
    const Milliseconds per_tile = route_ms_per_tile(walk.planned.leg.direction, m_plan.speed);
    const size_t before_tiles = walk.result.moved_chunks == 0 ? 0 : detail::tiles_moved(walk.result, per_tile);
    const size_t nearest = nearest_wall_tiles(walk.planned.leg.direction);
    m_io.note(std::format("[Route] {}: on to the wall after the battle.", walk.label), RouteNote::WARNING);
    const Milliseconds limit = detail::wall_limit(walk.planned.leg);
    walk.result = m_io.walk_to_wall({.direction = walk.planned.leg.direction, .limit = limit,
        .label = std::format("{}: on to the wall", walk.label), .options = run_watching(walk)});
    if (!finish_interrupted_wall(walk, limit)){
        if (walk.result.stop == WalkStop::DIALOG){
            return after_leg(walk);
        }
        if (walk.result.stop == WalkStop::TRANSITION){
            return handle_wall_transition(walk);
        }
        const size_t after_tiles = walk.result.moved_chunks == 0 ? 0 : detail::tiles_moved(walk.result, per_tile);
        if (never_moved(walk.result, after_tiles) && nearest != SIZE_MAX && before_tiles < min_tiles_at_wall(nearest)){
            return stopped_short_of_wall(walk, before_tiles);
        }
        if (walk.result.stop != WalkStop::BLOCKED){
            check_at_wall(walk);
        }
    }
    m_from = walk.planned.after;
    log_leg_done(m_io, m_maps, m_plan.label, walk.planned, 0);
    return LegNext::NEXT_LEG;
}

//  Whole tiles on the D-pad, a tap each: a tap moves exactly one tile, while
//  a stick hold timed for three moved one in the Ravaged Path (r235b) and the
//  belief drifted four rows.
LegNext RouteWalker::open_leg(LegWalk& walk){
    const TileLeg& leg = walk.planned.leg;
    if (m_facing && *m_facing != leg.direction){
        turn_tap(walk);
    }
    if (leg.tiles > walk.turn_moved){
        walk.result = m_io.walk_taps(leg.direction, leg.tiles - walk.turn_moved, walk.label);
    }
    if (walk.result.wild_battles > 0){
        return interrupted_open_leg(walk);
    }
    //  Unknown facing can turn in place on tap 1 (LIMIT with moved < tiles);
    //  finish the missing tiles or fall through to the blocked wait below.
    size_t moved = std::min(leg.tiles, walk.result.moved_chunks + walk.turn_moved);
    if (walk.result.stop == WalkStop::LIMIT && moved < leg.tiles){
        const WalkResult finish = m_io.walk_taps(leg.direction, leg.tiles - moved, std::format("{}: finish", walk.label));
        moved = std::min(leg.tiles, moved + finish.moved_chunks);
        walk.result.stop = finish.stop == WalkStop::LIMIT && moved < leg.tiles ? WalkStop::BLOCKED : finish.stop;
        walk.result.walked += finish.walked;
        walk.result.wild_battles += finish.wild_battles;
        walk.result.moved_chunks += finish.moved_chunks;
        if (finish.wild_battles > 0){
            walk.result.events.clear();
            return interrupted_open_leg(walk);
        }
    }
    if (walk.result.stop == WalkStop::BLOCKED && moved < leg.tiles){
        m_io.note("[Route] " + walk.label + ": blocked after " + std::to_string(moved) + " of " +
            std::to_string(leg.tiles) + " tiles; waiting for the way to clear.", RouteNote::WARNING);
        m_io.press(detail::WAIT_FOR_THE_WAY);
        const WalkResult rest = m_io.walk_taps(leg.direction, leg.tiles - moved, walk.label + ": the rest");
        moved = std::min(leg.tiles, moved + rest.moved_chunks);
        walk.result.stop = rest.stop == WalkStop::LIMIT && moved < leg.tiles ? WalkStop::BLOCKED : rest.stop;
        walk.result.walked += rest.walked;
        walk.result.wild_battles += rest.wild_battles;
        if (rest.origin == WalkOrigin::MAY_PRECEDE_LEG){
            walk.result.origin = rest.origin;
        }
    }
    if (walk.result.wild_battles > 0){
        return interrupted_open_leg(walk);
    }
    if (walk.result.stop == WalkStop::BLOCKED && moved < leg.tiles){
        return blocked_open_leg(walk, moved);
    }
    return LegNext::NEXT_LEG;
}

//  Where an open leg's battle left us: where its screen events place it
//  (place_leg_battle()), a tile or so from where the taps left us; else
//  any tile of the leg from where it began, none moved to all. A battle that may have begun before the leg
//  (WalkOrigin::MAY_PRECEDE_LEG) found us on the tile the leg before ended
//  on, since a battle starts on a tile stepped onto, so the same tiles
//  hold. Planning again from them is bounded by run()'s plans.
LegNext RouteWalker::interrupted_open_leg(LegWalk& walk){
    if (walk.result.stop == WalkStop::DIALOG || walk.result.stop == WalkStop::TRANSITION){
        return LegNext::NEXT_LEG;
    }
    if (walk.result.stop != WalkStop::LIMIT && walk.result.stop != WalkStop::BLOCKED){
        detail::fail(m_io, std::format("interrupted open leg has an unconfirmed dialogue/transition: {}", walk.label));
    }
    const TileLeg& leg = walk.planned.leg;
    const LegBattlePlace place = place_leg_battle(walk.result, leg.tiles);
    m_io.note(std::format("{}{}", ROUTE_LOG_TAG, leg_battle_line(walk.label, walk.result, place)), RouteNote::LOG);
    auto possible = place.moved
        ? tiles_moved(m_grid, m_from, leg.direction, *place.moved)
        : interrupted_leg_positions(m_grid, m_from, leg.direction, leg.tiles);
    const auto next = replan_from(walk, std::move(possible), place.moved
        ? "encounter: placed by its screen events" : "encounter: credited taps do not establish pose");
    m_facing.reset();
    return next;
}

//  Turns to the leg's way with a tap too short to step (50 ms: on the
//  console 40 to 80 ms taps only turned). The leg's taps then each move a
//  tile. The old 160 ms "turn" tap stepped whichever way we faced, and
//  guessing from the screen whether it had was wrong both ways (r248a
//  stepped; r60 only turned but counted a tile, a column off below
//  Jubilife's Center).
void RouteWalker::turn_tap(LegWalk& walk){
    detail::turn(m_io, walk.planned.leg.direction);
    walk.turn_moved = 0;
}

LegNext RouteWalker::blocked_open_leg(LegWalk& walk, size_t moved){
    const Blocker blocker = talk_to_blocker(walk.label);
    std::vector<TilePos> stopped;
    for (const TilePos& pos : m_from){
        const std::vector<TilePos> path = leg_path(m_grid, pos, walk.planned.leg.direction, moved);
        stopped.push_back(moved == 0 || path.empty() ? pos : path[std::min(moved, path.size()) - 1]);
    }
    stopped = sorted_unique(std::move(stopped));
    mark_blocker(walk, stopped, blocker);
    if (moved == 0){
        mark_tiles_past(walk, stopped);
    }
    stopped = blocked_stop_tiles(m_grid, stopped, walk.planned.leg.direction);
    return replan_from(walk, std::move(stopped),
        "blocked after " + std::to_string(moved) + " of " + std::to_string(walk.planned.leg.tiles) + " tiles");
}

//  Entering another map shows its name; a missing or wrong name means the
//  walk did not end where the plan says. From tiles on several maps (a leg
//  not confirmed) the banner may already have shown.
void RouteWalker::check_banners(LegWalk& walk){
    m_io.look([&walk](const ImageViewRGB32& screen){
        watch_banner(walk, screen);
    });
    const std::string banner_text = quoted_list(walk.banners);
    m_all_banners.insert(m_all_banners.end(), walk.banners.begin(), walk.banners.end());
    if (!walk.map_before.empty() && !walk.map_after.empty() && walk.map_after != walk.map_before && !banner_ok(walk)){
        //  No banner read at all is weak evidence: a scene can cover it (r19), and
        //  the Lakefront-to-Route 201 crossing showed none we could read (r20, r21).
        //  Go on and let the next step check where we are; a banner for another
        //  map still fails.
        if (banner_text.empty()){
            m_io.note("[Route] " + walk.label + ": no banner read for " + walk.map_after + "; going on.", RouteNote::WARNING);
            return;
        }
        detail::fail(m_io, walk.label + ": expected to enter " + walk.map_after + ", but the location banner read " +
            (banner_text.empty() ? "nothing" : banner_text) + ".");
    }
    if (!banner_text.empty()){
        m_io.note("[Route] " + walk.label + ": location banner " + banner_text + ".", RouteNote::LOG);
    }
    //  Where each leg ended, to compare with the plan after a run.
    m_io.look([&walk](const ImageViewRGB32& screen){
        const std::string folder = SCREENSHOTS_PATH() + "AutoStory/route/";
        Filesystem::create_directories(Filesystem::Path(folder));
        screen.save(folder + now_to_filestring() + "-" + normalize_location_name(walk.label) + ".png");
    });
}

//  A trainer who sees us freezes the player and walks over; the dialogue
//  may open after the walk has ended.
LegNext RouteWalker::after_leg(LegWalk& walk){
    const TileLeg& leg = walk.planned.leg;
    std::vector<std::vector<TilePos>> paths;
    for (const TilePos& pos : m_from){
        paths.push_back(leg_path(m_grid, pos, leg.direction, leg.ends_at_wall ? SIZE_MAX : leg.tiles + 1));
    }
    const std::vector<size_t> watching = watching_trainers(paths);
    bool talking = walk.result.stop == WalkStop::DIALOG;
    if (!talking){
        const Milliseconds wait = watching.empty() ? 500ms : 4000ms;
        talking = m_io.dialog_within(wait, COLOR_YELLOW);
    }
    if (!talking){
        m_from = walk.planned.after;
        log_leg_done(m_io, m_maps, m_plan.label, walk.planned, walk.result.wild_battles);
        return LegNext::NEXT_LEG;
    }
    if (watching.empty()){
        return unknown_trainer(walk, paths);
    }
    return known_trainer(walk, paths, watching);
}

//  The trainers whose sight one of the leg's possible paths enters.
std::vector<size_t> RouteWalker::watching_trainers(const std::vector<std::vector<TilePos>>& paths) const{
    std::vector<size_t> watching;
    for (size_t t = 0; t < m_trainers.sights.size(); t++){
        const std::vector<TilePos> sight = sight_tiles(m_grid, m_trainers.sights[t]);
        const bool seen = std::any_of(paths.begin(), paths.end(), [&](const std::vector<TilePos>& path){
            return std::any_of(path.begin(), path.end(), [&](const TilePos& pos){
                return std::find(sight.begin(), sight.end(), pos) != sight.end();
            });
        });
        if (seen){
            watching.push_back(t);
        }
    }
    return watching;
}

//  A trainer the map does not have. Fight, then plan again from anywhere
//  the leg could have stopped. The next step's scene (RouteWalkPlan::scene_next)
//  is not fought: the walk ends there, its dialogue open, for that step.
LegNext RouteWalker::unknown_trainer(LegWalk& walk, const std::vector<std::vector<TilePos>>& paths){
    std::vector<TilePos> anywhere;
    const size_t moved = std::min(walk.planned.leg.tiles, walk.result.moved_chunks + walk.turn_moved);
    if (walk.result.stop == WalkStop::DIALOG && moved > 0){
        for (const TilePos& pos : m_from){
            const std::vector<TilePos> path = leg_path(m_grid, pos, walk.planned.leg.direction, moved);
            if (!path.empty()){
                anywhere.push_back(path.back());
            }
        }
    }
    if (anywhere.empty()){
        anywhere = m_from;
        for (const std::vector<TilePos>& path : paths){
            anywhere.insert(anywhere.end(), path.begin(), path.end());
        }
    }
    anywhere = sorted_unique(std::move(anywhere));
    if (m_plan.scene_next){
        m_from = std::move(anywhere);
        m_io.note(walk.label + ": the next step's scene started on the way; handing it over.", RouteNote::WARNING);
        return LegNext::SCENE;
    }
    //  A scene the map lacks (r14: Barry's Route 201 warning, then the row that
    //  pulls us back) would replan into it forever: give up after the second.
    if (++m_unexplained_talks > 2){
        detail::fail(m_io, walk.label + ": dialogue the map does not explain stopped us 3 times.");
    }
    m_io.note(m_plan.label + ": a trainer the map lacks stopped us; fighting.", RouteNote::STATUS);
    m_trainers.fight("unknown trainer");
    if (walk.planned.leg.ends_at_wall){
        return on_to_wall(walk);
    }
    m_from = std::move(anywhere);
    m_facing.reset();
    return LegNext::REPLAN;
}

LegNext RouteWalker::known_trainer(LegWalk& walk, const std::vector<std::vector<TilePos>>& paths, const std::vector<size_t>& watching){
    //  Each possible start tile was stopped on the first tile of its path
    //  inside a watching trainer's sight.
    const TrainerSight trainer = m_trainers.sights[watching[0]];
    std::vector<TilePos> stopped;
    for (const std::vector<TilePos>& path : paths){
        const auto first_seen = std::find_if(path.begin(), path.end(), [&](const TilePos& pos){
            return std::any_of(watching.begin(), watching.end(), [&](size_t t){
                const std::vector<TilePos> sight = sight_tiles(m_grid, m_trainers.sights[t]);
                return std::find(sight.begin(), sight.end(), pos) != sight.end();
            });
        });
        if (first_seen != path.end()){
            stopped.push_back(*first_seen);
        }
    }
    if (stopped.empty()){
        detail::fail(m_io, walk.label + ": " + trainer.name + " talked, but no path enters their sight.");
    }
    m_io.note(std::format("{}{}", ROUTE_LOG_TAG, route_trainer_line(m_plan.label, trainer.name, route_tiles(m_maps, stopped))), RouteNote::LOG);
    m_io.note("Fighting " + trainer.name + ".", RouteNote::STATUS);
    m_trainers.fight(trainer.name);
    //  (One who looks about is there once for each way that they look.)
    std::erase_if(m_trainers.sights, [&](const TrainerSight& sight){ return sight.name == trainer.name; });
    //  Their sight line only says roughly where: BDSP's trainers stand a few
    //  tiles from Platinum's (r242a). A leg to a wall walks on to its wall.
    if (walk.planned.leg.ends_at_wall){
        return on_to_wall(walk);
    }
    //  An open leg counts only the taps that moved: the trainer freezes the
    //  player on the tile they saw, and the taps pressed while they walk
    //  over move nobody (r248a: "4 taps" were 2 steps; the belief of two
    //  tiles then cost a 12-tile run to a wall and 5 back).
    const size_t taps = std::min(walk.planned.leg.tiles, walk.result.moved_chunks + walk.turn_moved);
    std::vector<TilePos> by_taps;
    for (const TilePos& pos : m_from){
        const std::vector<TilePos> path = leg_path(m_grid, pos, walk.planned.leg.direction, walk.planned.leg.tiles);
        const size_t k = std::min(taps, path.size());
        by_taps.push_back(k == 0 ? pos : path[k - 1]);
    }
    //  The taps can be a tile off too (r55: "5 taps" were 4, under Logan's
    //  nose at Route 202 (26, 5), and the replan walked into him and then
    //  along the wrong row). Plan from both: where the taps say and where his
    //  sight line crosses the leg.
    by_taps.insert(by_taps.end(), stopped.begin(), stopped.end());
    const LegNext next = replan_from(walk, sorted_unique(std::move(by_taps)), std::to_string(taps) + " taps before the battle, or where they saw us");
    m_facing.reset();
    return next;
}

//  Presses A at whoever stopped the walk; a trainer we walked up to from
//  the side starts the battle this way. Whoever talks is a person.
Blocker RouteWalker::talk_to_blocker(const std::string& leg_label){
    m_io.press(detail::press_a(RouteInputEnd::QUEUED));
    if (m_io.dialog_within(2000ms, COLOR_YELLOW)){
        m_io.note(leg_label + ": someone is in the way; talking to them.", RouteNote::STATUS);
        m_trainers.fight("someone in the way");
        return Blocker::PERSON;
    }
    return Blocker::THING;
}

//  Something in the way that the map lacks.
void RouteWalker::put(const Mark& seen){
    if (seen.wall){
        m_grid.block(seen.pos);
    }else{
        m_grid.uncover(seen.pos);
    }
}
void RouteWalker::mark(const Mark& seen){
    m_marks.push_back(seen);
    put(seen);
}

//  Whether someone wanders on a tile after one of `stopped`.
bool RouteWalker::wanders_ahead(const std::vector<TilePos>& stopped, Direction direction) const{
    return std::any_of(stopped.begin(), stopped.end(), [&](const TilePos& pos){
        return wandering_hazard(m_maps, pos.next(direction));
    });
}

//  Takes the marks of those who wander off the map again. Returns whether
//  there were any.
bool RouteWalker::forget_wanderers(){
    const size_t forgotten = std::erase_if(m_marks, [](const Mark& one){ return one.wanderer; });
    if (forgotten == 0){
        return false;
    }
    m_grid = m_maps;
    for (const TilePos& pos : m_plan.avoid){
        if (std::find(m_from.begin(), m_from.end(), pos) == m_from.end()){
            m_grid.uncover(pos);
        }
    }
    for (const Mark& one : m_marks){
        put(one);
    }
    return true;
}

//  What stopped us on one tile is on the next; uncover it rather than blocking
//  it so the replanner routes around it without treating an unverified runtime
//  blocker (person or overcounted stop) as a wall to localize against.
void RouteWalker::mark_blocker(const LegWalk& walk, const std::vector<TilePos>& stopped, Blocker blocker){
    if (stopped.size() != 1){
        return;
    }
    const TilePos pos = stopped[0].next(walk.planned.leg.direction);
    mark({.pos = pos, .wall = false, .wanderer = wanders_ahead(stopped, walk.planned.leg.direction)});
    m_io.note(std::format("[Route] {}: {} the map lacks is at {}; marked it (no wall to stop against).",
        walk.label, blocker == Blocker::PERSON ? "someone" : "something", describe(m_maps, pos)), RouteNote::WARNING);
}

//  A walk that never moved from several possible tiles: whatever stopped it
//  stands just past one of them, so mark the tiles just past them all
//  (but the goal and the tiles we may stand on), or the next plan takes the
//  same leg into it again. On lab-B (2026-11-11, 00.05) "east 7 (to wall)"
//  from 15 possible tiles below Jubilife's Center walked 0 tiles in five
//  plans in a row, and the route gave up on "too many plans".
void RouteWalker::mark_tiles_past(const LegWalk& walk, const std::vector<TilePos>& stopped){
    if (stopped.size() < 2){
        return;
    }
    //  Someone who wanders may be before any of them: no wall to stop against.
    const bool wanderer = wanders_ahead(stopped, walk.planned.leg.direction);
    std::vector<TilePos> marked;
    for (const TilePos& pos : stopped){
        const std::optional<TilePos> next = step(m_grid, pos, walk.planned.leg.direction);
        if (!next || m_plan.goal(*next) || std::find(stopped.begin(), stopped.end(), *next) != stopped.end()){
            continue;
        }
        mark({.pos = *next, .wall = !wanderer, .wanderer = wanderer});
        marked.push_back(*next);
    }
    if (!marked.empty()){
        m_io.note("[Route] " + walk.label + ": nothing moved from " + std::to_string(stopped.size()) +
            " possible tiles; marked the tiles past them: " + describe(m_maps, sorted_unique(std::move(marked))) + ".", RouteNote::WARNING);
    }
}

LegNext RouteWalker::replan_from(const LegWalk& walk, std::vector<TilePos> stopped, const std::string& why){
    m_io.note(std::format("{}{}", ROUTE_LOG_TAG, route_replan_line(m_plan.label, route_log_leg(walk.planned.leg), why, route_tiles(m_maps, stopped))), RouteNote::WARNING);
    m_facing = walk.planned.leg.direction;
    m_from = std::move(stopped);
    return LegNext::REPLAN;
}

} // namespace


std::vector<TilePos> walk_route(
    VideoStream& stream, ProControllerContext& context, const WildBattleEscape& escape,
    const StoryWorld& maps, std::vector<TilePos> from,
    RouteTrainers& trainers, const RouteWalkPlan& plan
){
    ConsoleRouteIO io(stream, context, escape);
    return walk_route(io, maps, std::move(from), trainers, plan);
}

std::vector<TilePos> walk_route(
    RouteIO& io, const StoryWorld& maps, std::vector<TilePos> from,
    RouteTrainers& trainers, const RouteWalkPlan& plan
){
    RouteEnd end = walk_route_to_warp(io, maps, std::move(from), trainers, plan);
    if (end.warp.any()){
        detail::fail(io, plan.label + ": unexpected transition.");
    }
    return std::move(end.tiles);
}

RouteEnd walk_route_to_warp(
    RouteIO& io, const StoryWorld& maps, std::vector<TilePos> from,
    RouteTrainers& trainers, const RouteWalkPlan& plan
){
    return RouteWalker(io, maps, trainers, plan).run(std::move(from));
}

} // namespace PokemonBDSP
} // namespace NintendoSwitch
} // namespace PokemonAutomation
