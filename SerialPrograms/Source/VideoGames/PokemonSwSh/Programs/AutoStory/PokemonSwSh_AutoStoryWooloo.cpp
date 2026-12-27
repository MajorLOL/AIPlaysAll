/*  PokemonSwSh AutoStory: herding the Wooloo of Turffield's Gym
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <deque>
#include <format>
#include <iterator>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Time.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryMotion.h"
#include "PokemonSwSh_AutoStoryWooloo.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


//  Not in the header: the tests herd smaller pens with it, and give up sooner.
//  "lanes": of a sweep. "stall_steps": steps after a Wooloo without progress
//  before the sweep walks on. "max_sweeps": in a row without progress.
StoryResult herd_story_wooloo_within(
    SwShStoryBackend& backend, const StoryHerdEyes& eyes, bool east_side,
    size_t lanes, size_t stall_steps, size_t max_sweeps, size_t max_steps
);


namespace{


constexpr size_t LANES = 4;
constexpr size_t STALL_STEPS = 15;
constexpr size_t MAX_SWEEPS = 3;
constexpr size_t MAX_STEPS = 600;
constexpr Milliseconds TIME_LIMIT = 10min;

//  The ways to go, clockwise from up on the screen. Up is north, where the mat
//  is, and the camera keeps looking that way.
constexpr double NORTH = 0;
constexpr double EAST = 90;
constexpr double SOUTH = 180;
constexpr double WEST = 270;

//  A pixel of distance on the screen is this long of the stick.
constexpr double MS_PER_PX = 2.5;

double radians_of(double degrees){
    return degrees * std::numbers::pi / 180;
}
double turned(double degrees, double by){
    const double ret = std::fmod(degrees + by, 360);
    return ret < 0 ? ret + 360 : ret;
}
double milliseconds_of(WallDuration duration){
    return std::chrono::duration<double, std::milli>(duration).count();
}

StoryPoint middle_of(const StoryWool& wool){
    return StoryPoint{wool.x, wool.y};
}
double distance_between(const StoryPoint& a, const StoryPoint& b){
    return std::hypot(b.x - a.x, b.y - a.y);
}
//  Both ways at most this many pixels apart.
bool within(double px, const StoryPoint& a, const StoryPoint& b){
    return std::abs(a.x - b.x) <= px && std::abs(a.y - b.y) <= px;
}


//
//  The next move to push one Wooloo
//

//  Where the camera keeps the shirt of the player, for a frame on which it is
//  not found.
constexpr StoryPoint USUAL_PLAYER{960, 575};

//  Wool that the bottom edge of the frame cuts is a flock from this on. One
//  Wooloo there has a radius of about 75 px.
constexpr double FLOCK_RADIUS_PX = 150;

//  How far behind the edge of a Wooloo the player pushes it from.
constexpr double CLEARANCE_PX = 90;
//  Close enough to that spot, and close enough in line with it.
constexpr double BEHIND_SLACK_PX = 40;
constexpr double ALIGNED_PX = 45;
//  Further off than this, the player first walks straight to that spot: a
//  Yamper scatters the wool that is left alone.
constexpr double FAR_PX = 250;

//  A move by distance is not shorter or longer than this.
constexpr Milliseconds SHORTEST_HOLD = 250ms;
constexpr Milliseconds LONGEST_HOLD = 1200ms;
constexpr Milliseconds SIDESTEP_HOLD = 500ms;

//  Before the next look. Short after a push north too, so that the player is
//  still right behind the flock then.
constexpr Milliseconds MOVE_SETTLE = 150ms;
constexpr Milliseconds PUSH_SETTLE = 300ms;

//  How to push one way.
struct PushWay{
    double degrees;
    //  That way and to the right of it, on the screen.
    StoryPoint forward;
    StoryPoint right;
    //  Within the radius of the Wooloo and this behind its middle, and within
    //  its radius and this beside it, the player is in its way.
    double in_way_behind_px;
    double in_way_beside_px;
    //  Whether the player who is just that far behind it is out of its way.
    bool edge_is_clear;
    //  Where the player steps out of its way. None: away from it.
    std::optional<double> sidestep;
    Milliseconds hold;
};
constexpr PushWay PUSH_NORTH{
    .degrees = NORTH,
    .forward = {0, -1},
    .right = {1, 0},
    .in_way_behind_px = 30,
    .in_way_beside_px = CLEARANCE_PX,
    .edge_is_clear = false,
    .sidestep = std::nullopt,
    .hold = LONGEST_HOLD,
};
//  The player steps south out of the row of the Wooloo, and looks again soon.
constexpr PushWay PUSH_EAST{
    .degrees = EAST,
    .forward = {1, 0},
    .right = {0, 1},
    .in_way_behind_px = CLEARANCE_PX - BEHIND_SLACK_PX,
    .in_way_beside_px = 30,
    .edge_is_clear = true,
    .sidestep = SOUTH,
    .hold = SIDESTEP_HOLD,
};

struct HerdMove{
    const char* name = "";
    double degrees = 0;
    Milliseconds hold = 0ms;
    Milliseconds settle = MOVE_SETTLE;
    bool push = false;
};

Milliseconds hold_for(double px){
    return std::clamp(Milliseconds((int64_t)(px * MS_PER_PX)), SHORTEST_HOLD, LONGEST_HOLD);
}

HerdMove next_move(const PushWay& way, const StoryPoint& player, const StoryWool& wool){
    const double dx = wool.x - player.x;
    const double dy = wool.y - player.y;
    //  How far the player is behind its middle, and how far it is to the right
    //  of the player, as seen along the push.
    const double behind = dx * way.forward.x + dy * way.forward.y;
    const double beside = dx * way.right.x + dy * way.right.y;
    const double reach = wool.radius + CLEARANCE_PX;

    const double clear = wool.radius + way.in_way_behind_px;
    if (behind < clear && std::abs(beside) < wool.radius + way.in_way_beside_px){
        const double away = turned(way.degrees, beside <= 0 ? 90 : -90);
        return HerdMove{.name = "sidestep", .degrees = way.sidestep.value_or(away), .hold = SIDESTEP_HOLD};
    }

    if (way.edge_is_clear ? behind >= clear : behind > clear){
        const double spot_dx = dx - way.forward.x * reach;
        const double spot_dy = dy - way.forward.y * reach;
        const double distance = std::hypot(spot_dx, spot_dy);
        if (distance > FAR_PX){
            const double degrees = std::atan2(spot_dx, -spot_dy) * 180 / std::numbers::pi;
            return HerdMove{
                .name = "approach",
                .degrees = std::round(degrees < 0 ? degrees + 360 : degrees),
                .hold = hold_for(distance),
            };
        }
    }

    if (behind < reach - BEHIND_SLACK_PX){
        return HerdMove{.name = "get behind", .degrees = turned(way.degrees, 180), .hold = hold_for(reach - behind)};
    }
    if (std::abs(beside) > ALIGNED_PX){
        return HerdMove{
            .name = "line up",
            .degrees = turned(way.degrees, beside > 0 ? 90 : -90),
            .hold = hold_for(std::abs(beside)),
        };
    }
    return HerdMove{.name = "push", .degrees = way.degrees, .hold = way.hold, .settle = PUSH_SETTLE, .push = true};
}

//  The first of the nearest ones.
const StoryWool* nearest_wool(const StoryPoint& player, const std::vector<StoryWool>& wool){
    const auto nearest = std::min_element(wool.begin(), wool.end(), [&](const StoryWool& a, const StoryWool& b){
        return distance_between(player, middle_of(a)) < distance_between(player, middle_of(b));
    });
    return nearest == wool.end() ? nullptr : &*nearest;
}

//  The middle of wool that the frame cuts is not where the sheep is. Only a
//  flock south of the player is wide enough to go to all the same.
bool whole_enough(const StoryWool& wool){
    return !wool.cut || (wool.cut_below && wool.radius >= FLOCK_RADIUS_PX);
}


//
//  What the herd has achieved
//

//  Wool within this of the last step's is the same one, and has not moved: the
//  camera follows the player.
constexpr double STILL_PX = 40;
//  After so many steps without a move, that spot is left alone for a while,
//  and what is this near to it. It is the bucket, or a flower.
constexpr size_t STILL_STEPS = 4;
constexpr size_t AVOID_STEPS = 15;
constexpr double AVOID_PX = 120;

//  A look shows progress when the Wooloo that was pushed is gone from its spot,
//  or when fewer are in view than ever.
class HerdProgress{
public:
    //  Looks since the last progress, and sweeps that started since.
    size_t since_progress() const{
        return m_since_progress;
    }
    size_t sweeps_since_progress() const{
        return m_sweeps_since_progress;
    }
    //  Whether this sweep has seen wool that can be herded.
    bool seen_wool() const{
        return m_seen > 0;
    }
    //  Steps in a row that the wool has not moved.
    size_t still_steps() const{
        return m_still;
    }

    void note_look(const std::vector<StoryWool>& wool){
        const bool progress = rolled_away(wool) || (m_fewest && !wool.empty() && wool.size() < *m_fewest);
        if (!wool.empty()){
            m_fewest = m_fewest ? std::min(*m_fewest, wool.size()) : wool.size();
        }
        m_pushed.reset();
        if (progress){
            m_since_progress = 0;
            m_sweeps_since_progress = 0;
        }else{
            m_since_progress++;
        }
    }

    void sweep_started(){
        lost_sight();
        m_sweeps_since_progress++;
        m_pushed.reset();
        m_seen = 0;
    }
    //  A step of the sweep: the herd may go after wool again.
    void sweep_step(){
        m_since_progress = 0;
    }
    //  A step of the sweep with wool in view that it does not go after.
    void saw_wool(){
        m_seen++;
    }

    //  This step goes after the wool here. Returns false when it has not moved
    //  for too long.
    bool go_after(const StoryPoint& spot){
        m_still = m_last && within(STILL_PX, *m_last, spot) ? m_still + 1 : 0;
        m_on_target = m_still > 0 ? m_on_target + 1 : 1;
        m_seen++;
        return m_still < STILL_STEPS;
    }
    void moved(const StoryPoint& spot, bool push){
        m_last = spot;
        m_pushed = push ? std::optional<StoryPoint>(spot) : std::nullopt;
    }

    //  It was no wool, so the steps on it do not count as seen.
    void avoid(const StoryPoint& spot, size_t step){
        m_avoided.push_back(Avoided{spot, step + AVOID_STEPS});
        m_seen -= std::min(m_seen, m_on_target);
        lost_sight();
    }
    void forget_avoided(size_t step){
        std::erase_if(m_avoided, [=](const Avoided& avoided){ return avoided.until_step <= step; });
    }
    bool avoids(const StoryWool& wool) const{
        return std::any_of(m_avoided.begin(), m_avoided.end(), [&](const Avoided& avoided){
            return within(AVOID_PX, avoided.spot, middle_of(wool));
        });
    }

private:
    struct Avoided{
        StoryPoint spot;
        size_t until_step;
    };

    bool rolled_away(const std::vector<StoryWool>& wool) const{
        return m_pushed && std::none_of(wool.begin(), wool.end(), [&](const StoryWool& item){
            return within(STILL_PX, *m_pushed, middle_of(item));
        });
    }
    void lost_sight(){
        m_last.reset();
        m_still = 0;
        m_on_target = 0;
    }

    size_t m_since_progress = 0;
    size_t m_sweeps_since_progress = 0;
    //  Of the looks that showed some.
    std::optional<size_t> m_fewest;
    //  Where the last step pushed, until the next look.
    std::optional<StoryPoint> m_pushed;
    //  Where the last step went.
    std::optional<StoryPoint> m_last;
    size_t m_still = 0;
    size_t m_on_target = 0;
    std::vector<Avoided> m_avoided;
    size_t m_seen = 0;
};


//
//  Up and down the lanes of the pen
//

constexpr double LANE_MS = 1000;
constexpr double SWEEP_STEP_MS = 500;
//  This near to a row or a column is there.
constexpr double REACHED_MS = 100;
//  A step that moved less than this did not move, and two of those in a row are
//  a wall, or a hedge across a lane.
constexpr double MOVING_MS = 100;
constexpr size_t STALLS_TO_END = 2;
//  A walk in a lane gives up sooner than the way to the corner: the next lane
//  covers what it missed.
constexpr size_t LANE_WALK_STEPS = 20;
constexpr size_t CORNER_WALK_STEPS = 60;

//  In milliseconds of the stick.
struct PenPlace{
    //  East of the wall that the lanes count from, so less than 0 with the
    //  east side.
    double east_ms = 0;
    //  North of the start row.
    double north_ms = 0;
    //  That wall has been reached, so "east_ms" says something.
    bool walled = false;

    void move(double degrees, double ms){
        //  Exact along the pen, so that no rest adds up.
        if (degrees == NORTH){
            north_ms += ms;
        }else if (degrees == SOUTH){
            north_ms -= ms;
        }else if (degrees == EAST){
            east_ms += ms;
        }else if (degrees == WEST){
            east_ms -= ms;
        }else{
            east_ms += ms * std::sin(radians_of(degrees));
            north_ms += ms * std::cos(radians_of(degrees));
        }
    }
};

//  A walk north in a lane pushes the wool in it to the mat. A sweep goes back to
//  the south end, to the corner's wall there, and then up and down the lanes from
//  that wall on. Where the player is comes from how long each hold moved them:
//  the wall and the mat of the last pen put that right again.
class PenSweep{
public:
    struct Step{
        double degrees = 0;
        Milliseconds hold = 0ms;
    };

    //  Before the first sweep.
    explicit PenSweep(bool east_side)
        : m_east_side(east_side)
    {}

    //  From where the player is. The lanes of every other sweep are half a lane
    //  further from the wall.
    void start(size_t lanes){
        m_number++;
        m_band_ms = (double)lanes * LANE_MS;
        m_goals = {{Goal::START_ROW}, {Goal::WALL}};
        for (size_t lane = 0; lane < lanes; lane++){
            m_goals.push_back({Goal::COLUMN, lane});
            m_goals.push_back({Goal::FAR_WALL, lane});
            m_goals.push_back({Goal::START_ROW, lane});
        }
        m_stalls = 0;
        m_steps = 0;
    }

    size_t goals_left() const{
        return m_goals.size();
    }
    bool to_start_row() const{
        return !m_goals.empty() && m_goals.front().kind == Goal::START_ROW;
    }

    //  Leaves out what has been reached. "mat_behind": the mat of the last pen
    //  shows south of the player, so they are at the south end. Without it, that
    //  is as far south as they have gone north.
    void leave_reached(bool mat_behind){
        while (!m_goals.empty() && reached(m_goals.front(), mat_behind)){
            if (m_goals.front().kind == Goal::START_ROW){
                m_place.north_ms = 0;
            }
            next_goal();
        }
    }

    //  None: the sweep is done.
    std::optional<Step> next_step() const{
        if (m_goals.empty()){
            return std::nullopt;
        }
        switch (m_goals.front().kind){
        case Goal::START_ROW:
            return step_of(SOUTH, m_place.north_ms);
        case Goal::WALL:
            return step_of(m_east_side ? EAST : WEST, SWEEP_STEP_MS);
        case Goal::COLUMN:{
            const double distance = to_column(m_goals.front());
            return step_of(distance > 0 ? EAST : WEST, distance);
        }
        case Goal::FAR_WALL:
            break;
        }
        return step_of(NORTH, SWEEP_STEP_MS);
    }
    //  Returns the name of the goal that it ended, or "".
    std::string after_step(const Step& step, double moved_ms, bool stalled){
        m_place.move(step.degrees, moved_ms);
        m_stalls = stalled || moved_ms < MOVING_MS ? m_stalls + 1 : 0;
        m_steps++;
        if (m_goals.empty()){
            return "";
        }
        const Goal goal = m_goals.front();
        if (m_stalls < STALLS_TO_END && m_steps < (goal.lane ? LANE_WALK_STEPS : CORNER_WALK_STEPS)){
            return "";
        }
        if (goal.kind == Goal::WALL){
            m_place.east_ms = 0;
            m_place.walled = true;
        }
        next_goal();
        return name_of(goal);
    }
    //  A move after a Wooloo.
    void moved(double degrees, double ms){
        m_place.move(degrees, ms);
    }

    //  With the east side, the herd only walks until it is at the wall there:
    //  before that nobody knows where the east side is.
    bool herds_yet() const{
        return !m_east_side || m_place.walled;
    }
    //  Wool west of the lanes of the east side.
    bool outside(const StoryPoint& player, const StoryWool& wool) const{
        const double from_wall_ms = -m_place.east_ms - (wool.x - player.x) * MS_PER_PX;
        return m_east_side && from_wall_ms > m_band_ms;
    }
    //  Wool close ahead on the way north: the walk itself pushes it.
    bool ahead_in_lane(const StoryPoint& player, const StoryWool& wool) const{
        return !m_goals.empty() && m_goals.front().kind == Goal::FAR_WALL &&
            std::abs(wool.x - player.x) < wool.radius + CLEARANCE_PX &&
            wool.y < player.y &&
            distance_between(player, middle_of(wool)) <= FAR_PX &&
            !outside(player, wool);
    }

    //  For the log.
    std::string name() const{
        return std::format("sweep {}{}", m_number, m_east_side ? " of the east side" : "");
    }
    std::string describe() const{
        return std::format(
            "{}, {}, {:.1f} s E {:.1f} s N",
            name(), m_goals.empty() ? "done" : name_of(m_goals.front()),
            m_place.east_ms / 1000, m_place.north_ms / 1000
        );
    }

private:
    struct Goal{
        enum Kind{
            //  South.
            START_ROW,
            //  West, or east with the east side.
            WALL,
            //  Of a lane.
            COLUMN,
            //  North until a wall: the far end, or a hedge.
            FAR_WALL,
        };
        Kind kind;
        //  From the wall on. None: on the way to the corner.
        std::optional<size_t> lane = std::nullopt;
    };

    double to_column(const Goal& goal) const{
        const double from_wall_ms = (double)goal.lane.value_or(0) * LANE_MS + (m_number % 2 == 0 ? LANE_MS / 2 : 0);
        return (m_east_side ? -from_wall_ms : from_wall_ms) - m_place.east_ms;
    }
    bool reached(const Goal& goal, bool mat_behind) const{
        switch (goal.kind){
        case Goal::START_ROW:
            return mat_behind || m_place.north_ms <= REACHED_MS;
        case Goal::COLUMN:
            return std::abs(to_column(goal)) <= REACHED_MS;
        case Goal::WALL:
        case Goal::FAR_WALL:
            break;
        }
        return false;
    }
    void next_goal(){
        m_goals.pop_front();
        m_stalls = 0;
        m_steps = 0;
    }
    static Step step_of(double degrees, double distance_ms){
        return Step{degrees, Milliseconds((int64_t)std::min(SWEEP_STEP_MS, std::abs(distance_ms)))};
    }

    std::string name_of(const Goal& goal) const{
        const char* name = "";
        switch (goal.kind){
        case Goal::START_ROW:   name = "start row"; break;
        case Goal::WALL:        name = m_east_side ? "east wall" : "west wall"; break;
        case Goal::COLUMN:      name = "column"; break;
        case Goal::FAR_WALL:    name = "far wall"; break;
        }
        return goal.lane ? std::format("lane {} {}", *goal.lane + 1, name) : std::string(name);
    }

    const bool m_east_side;
    size_t m_number = 0;
    //  How far from the wall the lanes reach.
    double m_band_ms = 0;
    std::deque<Goal> m_goals;
    PenPlace m_place;
    //  On the way to the first goal: steps in a row that did not move, and all
    //  steps.
    size_t m_stalls = 0;
    size_t m_steps = 0;
};


//
//  The board, and the search for what it says is left
//

//  Looks between two reads, unless the mat is in view.
constexpr size_t BOARD_EVERY = 4;
//  Looks without more on the board before the herd searches: it can be after
//  one Wooloo while the rest is out of view.
constexpr size_t STALE_LOOKS = 60;

class WoolooSearch{
public:
    enum class Change{
        NONE,
        //  A sweep saw no wool.
        NOTHING_SEEN,
        //  The count has not gone up for long.
        STALE,
        //  There is wool again.
        FOUND,
    };

    //  Back to the south end, and not after any wool on the way there.
    bool searching() const{
        return m_searching;
    }
    //  By the last count that holds. None: the board has not been read.
    std::optional<size_t> left() const{
        return m_count ? std::optional<size_t>(left_of(*m_count)) : std::nullopt;
    }
    bool some_left() const{
        return m_count && left_of(*m_count) > 0;
    }
    const std::optional<StoryWoolooCount>& count() const{
        return m_count;
    }

    bool due(bool mat_in_view) const{
        return mat_in_view || m_unsure || m_since_read + 1 >= BOARD_EVERY;
    }
    //  Returns whether the count holds. In normal play it only goes up, so one
    //  that is lower (a Yamper drove some off the mat) has to be read twice.
    bool add(const std::optional<StoryWoolooCount>& count){
        m_since_read = 0;
        if (!count){
            return false;
        }
        const bool lower = m_count && count->herded < m_count->herded;
        if (lower && m_unsure != count){
            m_unsure = count;
            return false;
        }
        if (!m_count || count->herded > m_count->herded){
            m_since_gain = 0;
        }
        m_count = count;
        m_unsure.reset();
        return true;
    }

    Change after_look(bool wool_in_view, bool to_start_row){
        m_since_read++;
        m_since_gain = m_count ? m_since_gain + 1 : 0;
        if (!m_searching && some_left() && m_since_gain >= STALE_LOOKS){
            m_searching = true;
            m_since_gain = 0;
            return Change::STALE;
        }
        if (m_searching && wool_in_view && !to_start_row){
            m_searching = false;
            //  The search itself can take longer than that. What it found is not
            //  to be left at the next look.
            m_since_gain = 0;
            return Change::FOUND;
        }
        return Change::NONE;
    }
    Change after_sweep(bool saw_wool){
        if (saw_wool || !some_left()){
            return Change::NONE;
        }
        m_searching = true;
        return Change::NOTHING_SEEN;
    }

private:
    static size_t left_of(const StoryWoolooCount& count){
        return count.herded < count.total ? count.total - count.herded : 0;
    }

    std::optional<StoryWoolooCount> m_count;
    //  A lower one, read once.
    std::optional<StoryWoolooCount> m_unsure;
    size_t m_since_read = 0;
    //  Looks since the count went up, or since the search started or ended.
    size_t m_since_gain = 0;
    bool m_searching = false;
};


//
//  The end of a pen, seen from its bales
//

constexpr size_t GONE_LOOKS = 2;
constexpr size_t UNSEEN_LOOKS_NORTH = 24;

//  The bales behind the mat fall when the last Wooloo is on it. That scene ends
//  the pen at once. Bales that were there and are missing now end it too, for a
//  pen whose board cannot be read, but not while the board says that some are
//  left.
class PenEnd{
public:
    //  The bales have shown well.
    bool seen() const{
        return m_seen;
    }

    void moved(double degrees, double ms){
        m_facing_north = degrees == NORTH && ms >= MOVING_MS;
    }
    void add(const StoryPenLook& look){
        const bool any = look.bales || look.bales_far;
        m_seen = m_seen || look.bales;
        m_seen_far = m_seen_far || any;
        m_fell = m_fell || look.falling;
        m_gone_looks = !look.bales && look.mat_near ? m_gone_looks + 1 : 0;
        if (any){
            m_unseen_north = 0;
        }else if (m_seen_far && m_facing_north){
            m_unseen_north++;
        }
    }
    //  Why the pen is done. None: it is not.
    std::optional<std::string> ended(bool some_left) const{
        if (m_fell){
            return "the bales fell";
        }
        if (some_left){
            return std::nullopt;
        }
        if (m_seen && m_gone_looks >= GONE_LOOKS){
            return "the bales behind the mat are gone";
        }
        if (m_seen_far && m_unseen_north >= UNSEEN_LOOKS_NORTH){
            return std::format("the bales have not shown in {} looks north", m_unseen_north);
        }
        return std::nullopt;
    }

private:
    bool m_seen = false;
    //  Also far away, in the top strip of the frame.
    bool m_seen_far = false;
    bool m_fell = false;
    //  In a row, with the mat near.
    size_t m_gone_looks = 0;
    //  Since the bales last showed.
    size_t m_unseen_north = 0;
    //  The last hold moved the player north.
    bool m_facing_north = false;
};


//
//  The herd
//

//  The X menu fades out over the first frames after a save or a battle that was
//  cleared, and is not the field.
constexpr Milliseconds FIELD_TIMEOUT = 5s;
//  And it reads as a white fade at the start of a hold.
constexpr double MENU_FADE_OUT_MS = 600;

const StoryMash CLEAR_SCREEN{.flee = true, .timeout = 300s};

class WoolooHerd{
public:
    WoolooHerd(
        SwShStoryBackend& backend, const StoryHerdEyes& eyes, bool east_side,
        size_t lanes, size_t stall_steps, size_t max_sweeps, size_t max_steps
    )
        : m_backend(backend)
        , m_eyes(eyes)
        , m_lanes(lanes)
        , m_stall_steps(stall_steps)
        , m_max_sweeps(max_sweeps)
        , m_max_steps(max_steps)
        , m_started(backend.now())
        , m_sweep(east_side)
        , m_sweep_started(m_started)
    {}

    StoryResult run(){
        m_backend.log("Wooloo: herding them onto the mat.");
        wait_for_field();
        while (!m_done){
            if (m_backend.now() - m_started >= TIME_LIMIT){
                fail("herd_timeout", std::format(
                    "the pen was not done in {} s", std::chrono::duration_cast<std::chrono::seconds>(TIME_LIMIT).count()
                ));
            }else if (m_step >= m_max_steps){
                fail("herd_out_of_steps", "the pen was not done");
            }else{
                look_and_act();
            }
        }
        return m_failure;
    }

private:
    struct Held{
        //  How long the player went.
        double moved_ms = 0;
        bool stalled = false;
        double took_ms = 0;
    };


    //
    //  Its end
    //

    std::string tally(){
        return std::format(
            "{} sweeps, {} steps ({} pushes), {} times off the field, in {:.1f} s",
            m_sweeps, m_step, m_pushes, m_cleared, milliseconds_of(m_backend.now() - m_started) / 1000
        );
    }
    void finish(const std::string& reason){
        m_backend.log(std::format("Wooloo: the pen is done, {}.", reason));
        m_backend.log_detail(std::format("Herd: {} after {}.", reason, tally()));
        m_done = true;
    }
    void fail(std::string code, const std::string& what){
        m_failure = StoryFailure{.code = std::move(code), .detail = std::format("{}; {}", what, tally())};
        m_done = true;
    }


    //
    //  Moves
    //

    //  Lets the stick go when the player stands still, or is not on the field
    //  any more.
    Held hold(double degrees, Milliseconds duration, Milliseconds settle){
        const WallClock start = m_backend.now();
        WalkMonitor monitor(degrees, true, true);
        Held ret;
        std::optional<double> first;
        const bool stopped = m_backend.hold_stick(degrees, duration, [&](const StoryWalkFrame& frame){
            if (!first){
                first = frame.at_ms;
            }
            ret.stalled = monitor.add(frame.at_ms, frame.motion);
            return ret.stalled || (frame.left_overworld && frame.at_ms - *first >= MENU_FADE_OUT_MS);
        });
        if (!stopped){
            ret.stalled = monitor.finish((double)duration.count());
        }
        //  Without a frame, nobody knows better.
        ret.moved_ms = first ? std::trunc(monitor.progress_ms()) : (double)duration.count();
        if (settle > 0ms){
            m_backend.wait(settle);
        }
        ret.took_ms = milliseconds_of(m_backend.now() - start);
        return ret;
    }

    void log_step(const std::string& where, const std::string& what, const Held& held){
        const StoryWool* nearest = nearest_wool(m_player, m_look.wool);
        m_backend.log_detail(std::format(
            "Herd {} ({}): {} in the pen, {} on the mat, nearest {}; {}; look {:.0f} ms, move {:.0f} ms, moved {:.0f} ms{}.",
            m_step, where, m_look.wool.size(), m_look.landed,
            nearest == nullptr ? "none" : std::format("{:.0f} px", distance_between(m_player, middle_of(*nearest))),
            what, m_look_ms, held.took_ms, held.moved_ms, held.stalled ? ", stalled" : ""
        ));
    }


    //
    //  The sweep
    //

    void start_sweep(){
        if (m_progress.sweeps_since_progress() >= m_max_sweeps){
            fail("herd_stalled", std::format("no progress in {} sweeps", m_max_sweeps));
            return;
        }
        m_sweeps++;
        m_sweep.start(m_lanes);
        m_progress.sweep_started();
        m_goals_when_quiet.reset();
        m_sweep_started = m_backend.now();
        m_sweep_wool = m_look.wool.size();
    }

    void sweep_step(){
        const std::optional<PenSweep::Step> step = m_sweep.next_step();
        if (!step){
            sweep_done();
            return;
        }
        const std::string where = m_sweep.describe();
        const Held held = hold(step->degrees, step->hold, 0ms);
        const std::string ended = m_sweep.after_step(*step, held.moved_ms, held.stalled);
        log_step(
            where,
            std::format(
                "walk {:.0f} deg {} ms{}",
                step->degrees, step->hold.count(), ended.empty() ? "" : std::format(", {} reached", ended)
            ),
            held
        );
        m_end.moved(step->degrees, held.moved_ms);
        m_progress.sweep_step();
    }

    void sweep_done(){
        m_backend.log_detail(std::format(
            "Herd {}: {:.1f} s, wool in view {} -> {}.",
            m_sweep.name(), milliseconds_of(m_backend.now() - m_sweep_started) / 1000, m_sweep_wool, m_look.wool.size()
        ));
        const WoolooSearch::Change change = m_search.after_sweep(m_progress.seen_wool());
        log_change(change);
        if (!m_progress.seen_wool() && !m_end.seen() && change == WoolooSearch::Change::NONE){
            finish("the pen is empty");
        }else{
            start_sweep();
        }
    }


    //
    //  After a Wooloo
    //

    void go_after(const StoryWool& target){
        const StoryPoint spot = middle_of(target);
        if (!m_progress.go_after(spot)){
            m_backend.log_detail(std::format(
                "Herd {}: what is at ({:.0f}, {:.0f}) has not moved in {} steps. Leaving it alone for {} steps.",
                m_step, spot.x, spot.y, m_progress.still_steps(), AVOID_STEPS
            ));
            m_progress.avoid(spot, m_step);
            return;
        }
        const HerdMove move = next_move(m_sweep.outside(m_player, target) ? PUSH_EAST : PUSH_NORTH, m_player, target);
        const std::string where = m_sweep.describe();
        const Held held = hold(move.degrees, move.hold, move.settle);
        log_step(
            where,
            std::format(
                "{} ({:.0f}, {:.0f}) r {:.0f}: {:.0f} deg {} ms, settle {} ms",
                move.name, target.x, target.y, target.radius, move.degrees, move.hold.count(), move.settle.count()
            ),
            held
        );
        m_sweep.moved(move.degrees, held.moved_ms);
        m_end.moved(move.degrees, held.moved_ms);
        m_progress.moved(spot, move.push);
        m_pushes += move.push;
    }


    //
    //  One step
    //

    void look_and_act(){
        const WallClock start = m_backend.now();
        StoryPenLook look = m_eyes.pen();
        if (!look.on_field && !look.falling){
            clear_screen();
            return;
        }
        m_look = std::move(look);
        m_look_ms = milliseconds_of(m_backend.now() - start);
        m_player = m_look.player.value_or(USUAL_PLAYER);
        observe();
    }

    //  A trainer, a text or a scene.
    void clear_screen(){
        m_backend.log("Wooloo: a battle or a text. Clearing it and herding on.");
        if (StoryResult failure = mash_story(m_backend, CLEAR_SCREEN)){
            m_failure = std::move(failure);
            m_done = true;
            return;
        }
        m_cleared++;
        wait_for_field();
    }
    void wait_for_field(){
        if (m_backend.wait_for(FIELD_TIMEOUT, [&]{ return m_eyes.pen().on_field; })){
            start_sweep();
        }else{
            fail("herd_no_field", "the field did not show");
        }
    }

    //  Whether the pen is done, and otherwise the next move.
    void observe(){
        m_progress.note_look(m_look.wool);
        m_end.add(m_look);
        if (m_search.due(m_look.mat_near || m_look.landed > 0)){
            read_board();
        }
        if (const std::optional<std::string> reason = m_end.ended(m_search.some_left())){
            finish(*reason);
        }else if (m_search.left() == (size_t)0){
            finish("the board counts them all");
        }else{
            decide();
        }
    }

    void read_board(){
        const std::optional<StoryWoolooCount> before = m_search.count();
        std::optional<StoryWoolooCount> count = m_eyes.board();
        if (count && count->herded > count->total){
            //  Misread. It would end the pen.
            count.reset();
        }
        const bool holds = m_search.add(count);
        if (!count){
            return;
        }
        if (!holds){
            m_backend.log_detail(std::format(
                "Herd: the board says {} of {}, less than before. Waiting for a second read.", count->herded, count->total
            ));
            return;
        }
        const std::string line = std::format("Wooloo: {} of {} are on the mat.", count->herded, count->total);
        if (count == before){
            m_backend.log_detail(line);
        }else{
            m_backend.log(line);
        }
    }

    void log_change(WoolooSearch::Change change){
        const size_t left = m_search.left().value_or(0);
        switch (change){
        case WoolooSearch::Change::NONE:
            break;
        case WoolooSearch::Change::NOTHING_SEEN:
            m_backend.log(std::format("Wooloo: {} left, but none seen. Searching again from the south end.", left));
            break;
        case WoolooSearch::Change::STALE:
            m_backend.log(std::format(
                "Wooloo: {} left, and none more on the mat in {} steps. Searching again from the south end.", left, STALE_LOOKS
            ));
            break;
        case WoolooSearch::Change::FOUND:
            m_backend.log(std::format("Wooloo: found some again, {} left.", left));
            break;
        }
    }

    //  After the nearest wool that the walk north does not push by itself, or on
    //  with the sweep.
    void decide(){
        m_step++;
        m_sweep.leave_reached(m_look.mat_behind);
        m_progress.forget_avoided(m_step);

        std::vector<StoryWool> targets;
        std::copy_if(m_look.wool.begin(), m_look.wool.end(), std::back_inserter(targets), [&](const StoryWool& wool){
            return whole_enough(wool) && !m_progress.avoids(wool);
        });
        const bool to_start_row = m_sweep.to_start_row();
        const WoolooSearch::Change change = m_search.after_look(!targets.empty(), to_start_row);
        log_change(change);
        if (change == WoolooSearch::Change::STALE){
            start_sweep();
            return;
        }
        if ((m_search.searching() && to_start_row) || !m_sweep.herds_yet()){
            targets.clear();
        }

        std::vector<StoryWool> off_lane;
        std::copy_if(targets.begin(), targets.end(), std::back_inserter(off_lane), [&](const StoryWool& wool){
            return !m_sweep.ahead_in_lane(m_player, wool);
        });
        const StoryWool* target = nearest_wool(m_player, off_lane);
        const bool quiet = m_goals_when_quiet == m_sweep.goals_left();
        if (target != nullptr && !quiet){
            if (m_progress.since_progress() <= m_stall_steps){
                go_after(*target);
                return;
            }
            //  Not after wool any more until the next goal of the sweep.
            m_backend.log_detail(std::format(
                "Herd {}: no progress in {} steps. Walking on ({}).", m_step, m_stall_steps, m_sweep.describe()
            ));
            m_goals_when_quiet = m_sweep.goals_left();
        }else if (!targets.empty()){
            m_progress.saw_wool();
        }
        sweep_step();
    }


    SwShStoryBackend& m_backend;
    const StoryHerdEyes& m_eyes;
    const size_t m_lanes;
    const size_t m_stall_steps;
    const size_t m_max_sweeps;
    const size_t m_max_steps;
    const WallClock m_started;

    HerdProgress m_progress;
    PenSweep m_sweep;
    WoolooSearch m_search;
    PenEnd m_end;

    //  The last look at the field, and what it took.
    StoryPenLook m_look;
    StoryPoint m_player = USUAL_PLAYER;
    double m_look_ms = 0;

    size_t m_step = 0;
    size_t m_pushes = 0;
    size_t m_sweeps = 0;
    //  Times off the field.
    size_t m_cleared = 0;
    WallClock m_sweep_started;
    //  In view when the sweep started.
    size_t m_sweep_wool = 0;
    //  The goals that were left when the herd stopped going after wool.
    std::optional<size_t> m_goals_when_quiet;

    bool m_done = false;
    StoryResult m_failure;
};


}   //  namespace


StoryResult herd_story_wooloo_within(
    SwShStoryBackend& backend, const StoryHerdEyes& eyes, bool east_side,
    size_t lanes, size_t stall_steps, size_t max_sweeps, size_t max_steps
){
    return WoolooHerd(backend, eyes, east_side, lanes, stall_steps, max_sweeps, max_steps).run();
}

StoryResult herd_story_wooloo(SwShStoryBackend& backend, const StoryHerdEyes& eyes, bool east_side){
    return herd_story_wooloo_within(backend, eyes, east_side, LANES, STALL_STEPS, MAX_SWEEPS, MAX_STEPS);
}



}
}
}
