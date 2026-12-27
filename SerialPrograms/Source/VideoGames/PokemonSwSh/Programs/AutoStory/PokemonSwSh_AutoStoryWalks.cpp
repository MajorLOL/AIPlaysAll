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
//  A leg that a wall ends is held this much longer than it takes to get there:
//  a player who stands still is only seen after a while.
constexpr Milliseconds AT_WALL = 1000ms;
//  The X menu that confirm_story_control() closed fades out over the start of
//  the walk, and reads as a white fade.
constexpr double MENU_FADE_OUT_MS = 600;

//  A full turn of the camera takes 3.9 seconds.
constexpr double CAMERA_MS_PER_DEGREE = 10.8;
constexpr Milliseconds CAMERA_SETTLE = 300ms;


//  What takes the player off the overworld, by the kind of end of a walk.
enum class Seen{
    OVERWORLD,
    BATTLE,
    DIALOG,
    FADE_BLACK,
    FADE_WHITE,
};

Seen seen_on(const StoryScreen& screen){
    if (screen.battle_slot){
        return Seen::BATTLE;
    }
    switch (screen.fade){
    case StoryFade::BLACK:
        return Seen::FADE_BLACK;
    case StoryFade::WHITE:
        return Seen::FADE_WHITE;
    case StoryFade::NONE:
        break;
    }
    return screen.dialog == StoryDialog::NONE ? Seen::OVERWORLD : Seen::DIALOG;
}
const char* name_of(Seen seen){
    switch (seen){
    case Seen::OVERWORLD:   return "the overworld";
    case Seen::BATTLE:      return "a battle";
    case Seen::DIALOG:      return "a dialog";
    case Seen::FADE_BLACK:  return "a black fade";
    case Seen::FADE_WHITE:  return "a white fade";
    }
    return "";
}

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


//  The banners that show on the way of a walk.
class AreaWatch{
public:
    AreaWatch(SwShStoryBackend& backend, const std::string& expected)
        : m_backend(backend)
        , m_expected(expected)
        , m_knows_names(backend.knows_area_names())
    {}

    void add(const std::optional<StoryAreaBanner>& banner){
        if (m_expected.empty() || !banner){
            return;
        }
        //  Without the names of this language, a banner is all there is to see.
        //  A loaded save can show the one of the area that the walk starts in.
        if (!m_knows_names && m_at_start){
            m_start = banner;
        }
        if (!m_knows_names && m_start && same_area_name(*banner, *m_start)){
            return;
        }
        std::optional<std::string> name = m_knows_names ? area_on_banner(*banner) : m_expected;
        if (name && name != m_name){
            m_name = std::move(name);
            m_backend.log_detail(std::format("Walk: the banner of an area showed ({}).", m_knows_names ? *m_name : "its name is not read"));
        }
    }
    bool reached() const{
        return !m_expected.empty() && m_name == m_expected;
    }

    //  For a walk that ends as soon as the area shows: which banner is not the
    //  one that it is looking for.
    void look_at_start(){
        if (m_expected.empty() || m_knows_names){
            return;
        }
        m_at_start = true;
        m_backend.wait_for(5s, [&]{
            add(m_backend.read_area_banner());
            return m_start.has_value();
        });
    }
    //  The first leg is behind the player.
    void left_start(){
        m_at_start = false;
    }

    //  The banner slides in a moment after the player came into the area.
    void wait_for_late_banner(){
        m_backend.wait_for(5s, [&]{
            add(m_backend.read_area_banner());
            return reached();
        });
    }
    //  Another area than the expected one.
    StoryResult wrong_area() const{
        if (m_expected.empty() || !m_name || reached()){
            return std::nullopt;
        }
        return StoryFailure{
            .code = "wrong_area",
            .detail = std::format("the walk led into {} instead of {}", *m_name, m_expected)
        };
    }
    StoryFailure no_banner() const{
        return StoryFailure{
            .code = "no_area_banner",
            .detail = std::format(
                "the name of {} did not show{}", m_expected,
                m_knows_names ? " (is Game Language the language of the game?)" : ""
            )
        };
    }

private:
    SwShStoryBackend& m_backend;
    const std::string m_expected;
    const bool m_knows_names;
    //  The last one that showed.
    std::optional<std::string> m_name;

    bool m_at_start = false;
    std::optional<StoryAreaBanner> m_start;
};


//  What is left of a walk.
struct Rest{
    std::vector<StoryWalkLeg> legs = {};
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
    WalkAttempt(SwShStoryBackend& backend, const StoryWalk& walk, AreaWatch& area)
        : m_backend(backend)
        , m_walk(walk)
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
        const size_t before_end = m_walk.legs.size() - (m_end ? 1 : 0);
        while (m_leg < before_end){
            if (std::optional<Interruption> stop = walk_leg()){
                return stop;
            }
            if (m_in_area){
                return std::nullopt;
            }
        }
        if (m_end){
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
        Rest ret{.earliest_end = m_walk.earliest_end};
        if (m_leg >= m_walk.legs.size()){
            return ret;
        }
        ret.legs.assign(m_walk.legs.begin() + (std::ptrdiff_t)m_leg, m_walk.legs.end());
        if (ret.legs.size() == 1){
            ret.earliest_end = std::max(ret.earliest_end - walked, 0ms);
        }
        StoryWalkLeg& leg = ret.legs.front();
        leg.duration -= walked;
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
        const StoryWalkLeg& leg = m_walk.legs[m_leg];
        std::string detail = std::format(
            "the player stood still {:.0f} ms into leg {} ({:.0f} degrees, {} ms)",
            monitor.elapsed_ms(), m_leg + 1, leg.degrees, leg.duration.count()
        );
        m_backend.log_detail("Walk: " + detail + ".");
        Interruption ret = interrupted(Interruption::Kind::STALLED, StoryFailure{.code = "walk_stalled", .detail = std::move(detail)});
        ret.too_early = m_walk.earliest_end > 0ms && (
            m_leg + 1 < m_walk.legs.size() ||
            monitor.elapsed_ms() < (double)m_walk.earliest_end.count()
        );
        return ret;
    }

    //  Holds the stick for the current leg. Returns whether it was stopped.
    //  "earliest_stop": of what takes over from the player. None: it does not
    //  stop the walk.
    bool hold(WalkMonitor& monitor, std::optional<double> earliest_stop){
        const StoryWalkLeg& leg = m_walk.legs[m_leg];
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
        return m_walk.end == StoryWalkEnd::WALL && m_leg + 1 == m_walk.legs.size();
    }

    WalkMonitor monitor_of_leg() const{
        return WalkMonitor(m_walk.legs[m_leg].degrees, m_walk.stall_check, m_walk.free_camera);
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
        m_leg++;
        m_walked = 0ms;
        m_ridden = 0ms;
        m_slide_heading.reset();

        const Seen seen = seen_on(m_backend.read_screen());
        switch (seen){
        case Seen::OVERWORLD:
            return std::nullopt;
        case Seen::BATTLE:
            return interrupted(Interruption::Kind::BATTLE, battle());
        default:
            //  The opening fade of a battle, or a note on an item.
            return interrupted(Interruption::Kind::BATTLE, StoryFailure{
                .code = "walk_early_end", .detail = std::format("{} showed before the last leg", name_of(seen))
            });
        }
    }

    //  The last leg: one hold until its end shows, so that the player does
    //  not stop on the way.
    std::optional<Interruption> walk_to_end(){
        const StoryWalkLeg& leg = m_walk.legs[m_leg];
        WalkMonitor monitor = monitor_of_leg();
        const bool stopped = hold(monitor, std::max(MENU_FADE_OUT_MS, (double)m_walk.earliest_end.count()));
        if (!stopped){
            m_walked = leg.duration;
            m_ridden = leg.duration;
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
                .detail = std::format("{} did not show in the last leg ({} ms)", name_of(*m_end), leg.duration.count())
            });
        default:
            return interrupted(
                seen == Seen::FADE_BLACK ? Interruption::Kind::FAILED : Interruption::Kind::BATTLE,
                StoryFailure{
                    .code = "walk_wrong_end",
                    .detail = std::format("{} showed instead of {}", name_of(seen), name_of(*m_end))
                }
            );
        }
    }

    static StoryFailure battle(){
        return StoryFailure{.code = "battle_on_screen", .detail = "a battle started on the way"};
    }

    SwShStoryBackend& m_backend;
    const StoryWalk& m_walk;
    AreaWatch& m_area;
    const std::optional<Seen> m_end;

    size_t m_leg = 0;
    //  Of the current leg: how far the player got, and for how long.
    Milliseconds m_walked = 0ms;
    Milliseconds m_ridden = 0ms;
    std::optional<double> m_slide_heading;
    std::optional<double> m_facing;
    //  The banner that the walk ends on shows.
    bool m_in_area = false;
};


//  A walk with all that can happen on the way.
class Walker{
public:
    Walker(SwShStoryBackend& backend, StoryWalk walk)
        : m_backend(backend)
        , m_walk(std::move(walk))
        , m_area(backend, m_walk.area)
        , m_battles_left(m_walk.clear_battles ? MAX_BATTLES : 0)
    {}

    StoryResult run(){
        if (m_walk.end == StoryWalkEnd::AREA){
            m_area.look_at_start();
            if (m_walk.legs.size() == 1){
                m_area.left_start();
            }
        }
        while (true){
            std::optional<Interruption> stop = WalkAttempt(m_backend, m_walk, m_area).run();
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
            if (m_walk.legs.empty()){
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
        m_walk.legs = rest.legs;
        m_walk.earliest_end = rest.earliest_end;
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
        if (m_walk.free_camera && !m_walk.legs.empty() && m_facing){
            turn_camera_back(*m_facing);
        }
        return std::nullopt;
    }

    //  The player went that way, and the battle put the camera behind them.
    void turn_camera_back(double degrees){
        const double turned = std::fmod(degrees + 180 + 360, 360) - 180;
        const Milliseconds hold((int64_t)std::llround(std::abs(turned) * CAMERA_MS_PER_DEGREE));
        if (hold <= 0ms){
            return;
        }
        m_backend.log_detail(std::format("Walk: turning the camera back by {:.0f} degrees.", turned));
        m_backend.turn_camera(turned > 0 ? -1 : 1, hold, CAMERA_SETTLE);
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

        const bool control = !confirm_story_control(m_backend);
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
        if (m_walk.legs.empty()){
            return std::nullopt;
        }
        if (m_sidesteps >= MAX_SIDESTEPS){
            return stop.failure;
        }
        const double ahead = m_walk.legs.front().degrees;
        double degrees = m_sidesteps == 0
            ? stop.slide_heading.value_or(ahead + SIDESTEP_ANGLE)
            : ahead - SIDESTEP_ANGLE;
        degrees = std::fmod(degrees + 360, 360);
        m_sidesteps++;
        m_backend.log(std::format("Walk: something is in the way. Around it, to {:.0f} degrees.", degrees));
        m_walk.legs.insert(m_walk.legs.begin(), StoryWalkLeg{.degrees = degrees, .duration = SIDESTEP});
        return std::nullopt;
    }

    SwShStoryBackend& m_backend;
    //  What is left of it.
    StoryWalk m_walk;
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
    const Milliseconds hold((int64_t)std::llround(std::abs(degrees) * CAMERA_MS_PER_DEGREE));
    for (size_t battles = 0;; battles++){
        backend.turn_camera(degrees > 0 ? 1 : -1, hold, CAMERA_SETTLE);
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
