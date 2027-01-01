/*  PokemonSwSh AutoStory: walks
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryWalks.h"
#include "PokemonSwSh_AutoStoryWatch.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


namespace{


constexpr size_t MAX_BATTLES = 8;
constexpr size_t MAX_SIDESTEPS = 2;
constexpr Milliseconds SIDESTEP = 600ms;
constexpr double SIDESTEP_ANGLE = 60;
//  A shorter rest of a leg is not walked.
constexpr Milliseconds MIN_LEG = 250ms;
//  A player who stands still is seen about this long after they stopped.
constexpr Milliseconds STALL_SEEN_AFTER = 500ms;
//  A leg that a wall ends is held this much longer than it takes to get there:
//  a player who stands still is only seen after a while.
constexpr Milliseconds AT_WALL = 1000ms;
//  The X menu that confirm_story_control() closed fades out over the start of
//  the walk, and reads as a white fade.
constexpr double MENU_FADE_OUT_MS = 600;

using Seen = StorySeen;
using AreaWatch = StoryAreaWatch;


//  What the walk ends on. None: on its own legs, or a wall.
std::optional<Seen> end_seen(const StoryWalk& walk){
    switch (walk.end){
    case StoryWalkEnd::DIALOG:
        return Seen::DIALOG;
    case StoryWalkEnd::FADE_BLACK:
        return Seen::FADE_BLACK;
    case StoryWalkEnd::FADE_WHITE:
        return Seen::FADE_WHITE;
    case StoryWalkEnd::DONE:
    case StoryWalkEnd::WALL:
    case StoryWalkEnd::AREA:
        break;
    }
    return std::nullopt;
}


//  One that is being walked.
struct Leg{
    double degrees = 0;
    //  What is left to walk of it: the time in which the player went the way of
    //  the stick is off.
    Milliseconds duration = 0ms;
    //  In the walk.
    Milliseconds planned = 0ms;
    //  What is left of it by the clock: all the time that it took is off, also
    //  of standing still and of the ways around something.
    Milliseconds by_clock = 0ms;
    //  Not one of the walk, but around something that is in the way.
    bool around = false;
};

//  What is left of a walk.
struct Rest{
    std::vector<Leg> legs = {};
    Milliseconds earliest_end = 0ms;
};

//  Why a walk stopped before its end.
struct Interruption{
    enum class Kind{
        STALLED,
        //  A battle, or what can be the start of one.
        BATTLE,
        FAILED,
    };
    Kind kind = Kind::FAILED;
    StoryFailure failure = {};
    //  What is left for a player who walks on from there.
    Rest rest = {};
    //  And after a battle.
    Rest after_battle = {};
    std::optional<double> slide_heading = std::nullopt;
    //  The way the player went last. None: they did not walk in this attempt.
    std::optional<double> facing = std::nullopt;
    //  A stall before the earliest end of the walk.
    bool too_early = false;
};


//  One try at the legs of a walk.
class WalkAttempt{
public:
    //  "walk" without its legs: these are in "rest".
    WalkAttempt(SwShStoryBackend& backend, const StoryWalk& walk, const Rest& rest, AreaWatch& area)
        : m_backend(backend)
        , m_walk(walk)
        , m_legs(rest.legs)
        , m_earliest_end(rest.earliest_end)
        , m_area(area)
        , m_end(end_seen(walk))
    {}

    //  None: the walk is done.
    std::optional<Interruption> run(){
        if (m_walk.wait_first > 0ms){
            m_backend.wait(m_walk.wait_first);
        }
        if (StoryResult failure = confirm_story_control(m_backend)){
            const Interruption::Kind kind = failure->code == "menu_not_open"
                ? Interruption::Kind::BATTLE
                : Interruption::Kind::FAILED;
            return interrupted(kind, std::move(*failure));
        }
        const size_t before_end = m_legs.size() - (m_end ? 1 : 0);
        while (m_leg < before_end && !m_end_seen){
            if (std::optional<Interruption> stop = walk_leg()){
                return stop;
            }
            if (m_in_area){
                return std::nullopt;
            }
        }
        if (m_end && !m_end_seen){
            if (std::optional<Interruption> stop = walk_to_end()){
                return stop;
            }
        }
        if (m_walk.end == StoryWalkEnd::WALL){
            return interrupted(Interruption::Kind::FAILED, StoryFailure{
                .code = "walk_no_wall", .detail = "the walk ended before a wall"
            });
        }
        if (StoryResult failure = check_area()){
            return interrupted(Interruption::Kind::FAILED, std::move(*failure));
        }
        return std::nullopt;
    }

private:
    StoryResult check_area(){
        if (m_walk.area.empty() || m_area.reached()){
            return std::nullopt;
        }
        if (m_walk.end != StoryWalkEnd::AREA){
            m_area.wait_for_late_banner();
            if (m_area.reached()){
                return std::nullopt;
            }
        }
        if (StoryResult failure = m_area.wrong_area()){
            return failure;
        }
        return m_area.no_banner();
    }

    //  What is left after "walked" of the current leg.
    Rest rest_after(Milliseconds walked) const{
        Rest ret{.earliest_end = m_earliest_end};
        if (m_leg >= m_legs.size()){
            return ret;
        }
        ret.legs.assign(m_legs.begin() + (std::ptrdiff_t)m_leg, m_legs.end());
        if (ret.legs.size() == 1){
            ret.earliest_end = std::max(ret.earliest_end - walked, 0ms);
        }
        Leg& leg = ret.legs.front();
        leg.duration -= walked;
        leg.by_clock -= m_held;
        if ((m_end || ends_at_wall()) && ret.legs.size() == 1){
            //  Its end has not shown yet, so there is always some of it left.
            leg.duration = std::max(leg.duration, MIN_LEG);
        }else if (leg.duration < MIN_LEG){
            ret.legs.erase(ret.legs.begin());
        }
        return ret;
    }

    Interruption interrupted(Interruption::Kind kind, StoryFailure failure) const{
        //  The way that a free camera sees the ground go is often too faint to
        //  tell how far the player got, so a leg that a battle broke off goes
        //  on by its time.
        return Interruption{
            .kind = kind,
            .failure = std::move(failure),
            .rest = rest_after(m_walked),
            .after_battle = rest_after(m_walk.free_camera ? m_ridden : m_walked),
            .slide_heading = m_slide_heading,
            .facing = m_facing,
        };
    }

    Interruption stalled(const WalkMonitor& monitor) const{
        const Leg& leg = m_legs[m_leg];
        std::string detail = std::format(
            "the player stood still {:.0f} ms into leg {} ({:.0f} degrees, {} ms)",
            monitor.elapsed_ms(), m_leg + 1, leg.degrees, leg.duration.count()
        );
        m_backend.log_detail("Walk: " + detail + ".");
        Interruption ret = interrupted(Interruption::Kind::STALLED, StoryFailure{.code = "walk_stalled", .detail = std::move(detail)});
        ret.too_early = m_earliest_end > 0ms && (
            m_leg + 1 < m_legs.size() ||
            monitor.elapsed_ms() < (double)m_earliest_end.count()
        );
        return ret;
    }

    //  Holds the stick for the current leg. Returns whether it was stopped.
    //  "earliest_stop": of what takes over from the player. None: it does not
    //  stop the walk.
    bool hold(WalkMonitor& monitor, std::optional<double> earliest_stop){
        const Leg& leg = m_legs[m_leg];
        m_facing = leg.degrees;
        std::optional<double> first;
        const Milliseconds duration = leg.duration + (ends_at_wall() ? AT_WALL : 0ms);
        bool stopped = m_backend.hold_stick(leg.degrees, duration, [&](const StoryWalkFrame& frame){
            if (!first){
                first = frame.at_ms;
            }
            m_area.add(frame.area);
            if (m_walk.end == StoryWalkEnd::AREA && m_area.reached()){
                m_in_area = true;
                return true;
            }
            if (monitor.add(frame.at_ms, frame.motion)){
                return true;
            }
            return earliest_stop && frame.left_overworld && frame.at_ms - *first >= *earliest_stop;
        });
        if (!stopped){
            stopped = monitor.finish((double)duration.count());
        }
        m_walked = Milliseconds((int64_t)monitor.progress_ms());
        m_ridden = Milliseconds((int64_t)monitor.ridden_ms());
        m_held = Milliseconds((int64_t)monitor.elapsed_ms());
        if (monitor.slide_heading()){
            m_slide_heading = monitor.slide_heading();
            m_backend.log_detail(std::format(
                "Walk: slid along something to {:.0f} degrees in leg {} ({:.0f} degrees).",
                *m_slide_heading, m_leg + 1, leg.degrees
            ));
        }
        return stopped;
    }

    //  The current leg is the one that a wall ends.
    bool ends_at_wall() const{
        return m_walk.end == StoryWalkEnd::WALL && m_leg + 1 == m_legs.size();
    }

    WalkMonitor monitor_of_leg() const{
        return WalkMonitor(m_legs[m_leg].degrees, m_walk.stall_check, m_walk.free_camera);
    }

    //  A leg before the one that the walk ends in.
    std::optional<Interruption> walk_leg(){
        WalkMonitor monitor = monitor_of_leg();
        const bool stopped = hold(monitor, std::nullopt);
        m_area.left_start();
        if (m_in_area){
            return std::nullopt;
        }
        if (stopped){
            return stalled(monitor);
        }
        const bool around = m_legs[m_leg].around;
        m_leg++;
        m_walked = 0ms;
        m_ridden = 0ms;
        m_held = 0ms;
        m_slide_heading.reset();

        const Seen seen = seen_on(m_backend.read_screen());
        if (around && m_leg + 1 == m_legs.size() && m_earliest_end == 0ms && seen == m_end){
            //  The way around what was beside the door led into the door.
            m_end_seen = true;
            return std::nullopt;
        }
        switch (seen){
        case Seen::OVERWORLD:
            return std::nullopt;
        case Seen::BATTLE:
            return interrupted(Interruption::Kind::BATTLE, battle());
        default:
            //  The opening fade of a battle, or a note on an item.
            return interrupted(Interruption::Kind::BATTLE, StoryFailure{
                .code = "walk_early_end", .detail = std::format("{} showed before the last leg", story_seen_name(seen))
            });
        }
    }

    //  The last leg: one hold until its end shows, so that the player does
    //  not stop on the way.
    std::optional<Interruption> walk_to_end(){
        const Leg& leg = m_legs[m_leg];
        WalkMonitor monitor = monitor_of_leg();
        const bool stopped = hold(monitor, std::max(MENU_FADE_OUT_MS, (double)m_earliest_end.count()));
        if (!stopped){
            m_walked = leg.duration;
            m_ridden = leg.duration;
            m_held = leg.duration;
        }

        //  The start of a fade can look like something else.
        Seen seen = seen_on(m_backend.read_screen());
        for (size_t c = 0; c < 5 && seen != Seen::OVERWORLD && seen != Seen::BATTLE && seen != *m_end; c++){
            m_backend.wait(200ms);
            seen = seen_on(m_backend.read_screen());
        }
        if (seen == *m_end){
            return std::nullopt;
        }
        switch (seen){
        case Seen::BATTLE:
            return interrupted(Interruption::Kind::BATTLE, battle());
        case Seen::OVERWORLD:
            if (stopped){
                return stalled(monitor);
            }
            return interrupted(Interruption::Kind::FAILED, StoryFailure{
                .code = "walk_no_end",
                .detail = std::format("{} did not show in the last leg ({} ms)", story_seen_name(*m_end), leg.duration.count())
            });
        default:
            return interrupted(
                seen == Seen::FADE_BLACK ? Interruption::Kind::FAILED : Interruption::Kind::BATTLE,
                StoryFailure{
                    .code = "walk_wrong_end",
                    .detail = std::format("{} showed instead of {}", story_seen_name(seen), story_seen_name(*m_end))
                }
            );
        }
    }

    static StoryFailure battle(){
        return StoryFailure{.code = "battle_on_screen", .detail = "a battle started on the way"};
    }

    SwShStoryBackend& m_backend;
    const StoryWalk& m_walk;
    const std::vector<Leg>& m_legs;
    const Milliseconds m_earliest_end;
    AreaWatch& m_area;
    const std::optional<Seen> m_end;

    size_t m_leg = 0;
    //  Of the current leg: how far the player got, for how long, and all the
    //  time of the stick.
    Milliseconds m_walked = 0ms;
    Milliseconds m_ridden = 0ms;
    Milliseconds m_held = 0ms;
    std::optional<double> m_slide_heading;
    std::optional<double> m_facing;
    //  The banner that the walk ends on shows.
    bool m_in_area = false;
    //  The end of the walk shows before its last leg.
    bool m_end_seen = false;
};


//  A walk with all that can happen on the way.
class Walker{
public:
    Walker(SwShStoryBackend& backend, StoryWalk walk)
        : m_backend(backend)
        , m_walk(std::move(walk))
        , m_area(backend, m_walk.area)
        , m_battles_left(m_walk.clear_battles ? MAX_BATTLES : 0)
    {
        for (const StoryWalkLeg& leg : m_walk.legs){
            m_rest.legs.emplace_back(Leg{
                .degrees = leg.degrees, .duration = leg.duration, .planned = leg.duration, .by_clock = leg.duration
            });
        }
        m_rest.earliest_end = m_walk.earliest_end;
    }

    StoryResult run(){
        if (m_walk.end == StoryWalkEnd::AREA){
            m_area.look_at_start();
            if (m_rest.legs.size() == 1){
                m_area.left_start();
            }
        }
        while (true){
            std::optional<Interruption> stop = WalkAttempt(m_backend, m_walk, m_rest, m_area).run();
            if (!stop){
                return std::nullopt;
            }
            m_walk.wait_first = 0ms;
            m_done = false;
            m_area.left_start();
            if (stop->facing){
                m_facing = stop->facing;
            }
            StoryResult failure = stop->kind == Interruption::Kind::STALLED
                ? after_stall(*stop)
                : after_interruption(*stop);
            if (failure || m_done){
                return failure;
            }
            if (m_rest.legs.empty()){
                switch (m_walk.end){
                case StoryWalkEnd::WALL:
                    return StoryFailure{.code = "walk_no_wall", .detail = "the walk ended before a wall"};
                case StoryWalkEnd::AREA:
                    return m_area.no_banner();
                default:
                    return std::nullopt;
                }
            }
        }
    }

private:
    void go_on_with(const Rest& rest){
        const size_t before = legs_of_walk();
        m_rest = rest;
        if (legs_of_walk() != before){
            m_sidesteps = 0;
        }
    }
    //  That are left of it.
    size_t legs_of_walk() const{
        return (size_t)std::count_if(m_rest.legs.begin(), m_rest.legs.end(), [](const Leg& leg){ return !leg.around; });
    }

    StoryResult after_interruption(const Interruption& stop){
        if (stop.kind == Interruption::Kind::BATTLE && m_battles_left > 0){
            return clear_battle(stop);
        }
        return stop.failure;
    }

    //  Clears it, and the walk goes on.
    StoryResult clear_battle(const Interruption& stop){
        m_backend.log("Walk: a battle or a text on the way. Clearing it and walking on.");
        m_battles_left--;
        //  The player can be somewhere else after it.
        m_sidesteps = 0;
        if (StoryResult failure = mash_story(m_backend, StoryMash{.flee = true})){
            return failure;
        }
        go_on_with(stop.after_battle);
        if (m_walk.free_camera && !m_rest.legs.empty() && m_facing){
            turn_free_camera_back(m_backend, *m_facing);
        }
        return std::nullopt;
    }

    bool end_shows(){
        const std::optional<Seen> end = end_seen(m_walk);
        return end && seen_on(m_backend.read_screen()) == *end;
    }

    StoryResult after_stall(const Interruption& stop){
        //  A door holds the player still for a moment before its fade.
        if (end_seen(m_walk)){
            for (size_t c = 0; c <= 5; c++){
                if (c > 0){
                    m_backend.wait(200ms);
                }
                if (end_shows()){
                    m_done = true;
                    return std::nullopt;
                }
            }
        }

        //  One X: a slow door or a scene does not take it, and a later one would open the
        //  menu in the next room.
        const bool control = !confirm_story_control(m_backend, 1);
        if (!control){
            if (end_seen(m_walk) && (!m_walk.clear_battles || end_shows())){
                m_backend.log("Walk: a scene took over, so the end is reached.");
                m_done = true;
                return std::nullopt;
            }
            return m_battles_left > 0 ? clear_battle(stop) : StoryResult(stop.failure);
        }

        if (m_walk.end == StoryWalkEnd::WALL){
            //  A trainer who sees the player also makes them stand still for a
            //  moment first.
            if (m_battles_left > 0){
                m_backend.wait(1500ms);
                if (confirm_story_control(m_backend)){
                    return clear_battle(stop);
                }
            }
            if (!stop.too_early){
                return at_wall();
            }
        }
        return sidestep(stop);
    }

    StoryResult at_wall(){
        m_done = true;
        if (m_area.wrong_area()){
            m_area.wait_for_late_banner();
        }
        if (StoryResult failure = m_area.wrong_area()){
            return failure;
        }
        if (!m_walk.area.empty() && !m_area.reached()){
            //  It can have shown while something else was on the screen, or
            //  before this walk.
            m_backend.log_detail(std::format("Walk: at the wall, but the name of {} did not show.", m_walk.area));
        }else{
            m_backend.log_detail("Walk: at the wall.");
        }
        return std::nullopt;
    }

    //  First the way the player slid, or to the right; then to the left.
    StoryResult sidestep(const Interruption& stop){
        go_on_with(stop.rest);
        //  Not on with a way around that ended against something itself.
        std::erase_if(m_rest.legs, [](const Leg& leg){ return leg.around; });
        if (m_rest.legs.empty()){
            return std::nullopt;
        }
        if (m_sidesteps >= MAX_SIDESTEPS){
            return leg_is_over() ? next_leg() : StoryResult(stop.failure);
        }
        const double ahead = m_rest.legs.front().degrees;
        double degrees = m_sidesteps == 0
            ? stop.slide_heading.value_or(ahead + SIDESTEP_ANGLE)
            : ahead - SIDESTEP_ANGLE;
        degrees = std::fmod(degrees + 360, 360);
        m_sidesteps++;
        m_backend.log(std::format("Walk: something is in the way. Around it, to {:.0f} degrees.", degrees));
        m_rest.legs.front().by_clock -= SIDESTEP;
        m_rest.legs.insert(m_rest.legs.begin(), Leg{
            .degrees = degrees, .duration = SIDESTEP, .planned = SIDESTEP, .by_clock = SIDESTEP, .around = true
        });
        return std::nullopt;
    }

    //  Some legs are longer than the way: they end in a corner, where the next
    //  one starts. The player slides into it, and stands there until the time of
    //  the leg is up.
    bool leg_is_over() const{
        const Leg& leg = m_rest.legs.front();
        const bool last = m_rest.legs.size() == 1;
        //  The end of the walk tells whether that was right.
        const bool sees_end = !last && (end_seen(m_walk) || m_walk.end == StoryWalkEnd::AREA);
        const bool by_clock = m_walk.by_clock && (!last || m_walk.end == StoryWalkEnd::DONE);
        return (sees_end || by_clock) && leg.by_clock <= STALL_SEEN_AFTER && leg.duration <= leg.planned / 2;
    }
    StoryResult next_leg(){
        m_backend.log(std::format(
            "Walk: the player stands against something, and the time of the leg to {:.0f} degrees is up. {}",
            m_rest.legs.front().degrees, m_rest.legs.size() > 1 ? "On with the next one." : "That was the last one."
        ));
        m_rest.legs.erase(m_rest.legs.begin());
        m_sidesteps = 0;
        return std::nullopt;
    }

    SwShStoryBackend& m_backend;
    StoryWalk m_walk;
    Rest m_rest;
    AreaWatch m_area;
    size_t m_battles_left;
    size_t m_sidesteps = 0;
    //  The way the player went last. None: they did not walk yet.
    std::optional<double> m_facing;
    //  The end was reached outside an attempt.
    bool m_done = false;
};


}   //  namespace


StoryResult walk_story(SwShStoryBackend& backend, StoryWalk walk){
    if (walk.legs.empty()){
        return StoryFailure{.code = "walk_no_legs", .detail = "the walk has no legs", .repeats = true};
    }
    return Walker(backend, std::move(walk)).run();
}

StoryResult turn_story_camera(SwShStoryBackend& backend, double degrees){
    for (size_t battles = 0;; battles++){
        turn_free_camera(backend, degrees);
        StoryResult failure = confirm_story_control(backend);
        if (!failure || battles >= MAX_BATTLES){
            return failure;
        }
        //  It undid the turn.
        backend.log("Camera: a battle or a text came between. Clearing it and turning again.");
        if (StoryResult lost = mash_story(backend, StoryMash{.flee = true})){
            return lost;
        }
    }
}

StoryResult toggle_story_bike(SwShStoryBackend& backend){
    //  Getting on takes about a second.
    backend.press(BUTTON_PLUS, 100ms, 1500ms);
    return std::nullopt;
}



}
}
}
