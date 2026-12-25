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
//  The X menu that confirm_story_control() closed fades out over the start of
//  the walk, and reads as a white fade.
constexpr double MENU_FADE_OUT_MS = 600;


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
        break;
    }
    return std::nullopt;
}


//  Why a walk stopped before its end, and what is left of it.
struct Interruption{
    enum class Kind{
        STALLED,
        //  A battle, or what can be the start of one.
        BATTLE,
        FAILED,
    };
    Kind kind = Kind::FAILED;
    StoryFailure failure = {};
    std::vector<StoryWalkLeg> remaining = {};
    std::optional<double> slide_heading = std::nullopt;
};


//  One try at the legs of a walk.
class WalkAttempt{
public:
    WalkAttempt(SwShStoryBackend& backend, const StoryWalk& walk)
        : m_backend(backend)
        , m_walk(walk)
        , m_end(end_seen(walk))
    {}

    //  None: the walk is done.
    std::optional<Interruption> run(){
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
        }
        if (m_end){
            return walk_to_end();
        }
        if (m_walk.end == StoryWalkEnd::WALL){
            return interrupted(Interruption::Kind::FAILED, StoryFailure{
                .code = "walk_no_wall", .detail = "the walk ended before a wall"
            });
        }
        return std::nullopt;
    }

private:
    Interruption interrupted(Interruption::Kind kind, StoryFailure failure) const{
        Interruption ret{.kind = kind, .failure = std::move(failure), .slide_heading = m_slide_heading};
        if (m_leg >= m_walk.legs.size()){
            return ret;
        }
        ret.remaining.assign(m_walk.legs.begin() + (std::ptrdiff_t)m_leg, m_walk.legs.end());
        StoryWalkLeg& leg = ret.remaining.front();
        leg.duration -= m_walked;
        if (m_end && ret.remaining.size() == 1){
            //  Its end has not shown yet, so there is always some of it left.
            leg.duration = std::max(leg.duration, MIN_LEG);
        }else if (leg.duration < MIN_LEG){
            ret.remaining.erase(ret.remaining.begin());
        }
        return ret;
    }

    Interruption stalled(const WalkMonitor& monitor) const{
        const StoryWalkLeg& leg = m_walk.legs[m_leg];
        std::string detail = std::format(
            "the player stood still {:.0f} ms into leg {} ({:.0f} degrees, {} ms)",
            monitor.elapsed_ms(), m_leg + 1, leg.degrees, leg.duration.count()
        );
        m_backend.log_detail("Walk: " + detail + ".");
        return interrupted(Interruption::Kind::STALLED, StoryFailure{.code = "walk_stalled", .detail = std::move(detail)});
    }

    //  Holds the stick for the current leg. Returns whether it was stopped.
    bool hold(WalkMonitor& monitor, bool stop_off_overworld){
        const StoryWalkLeg& leg = m_walk.legs[m_leg];
        std::optional<double> first;
        const bool stopped = m_backend.hold_stick(leg.degrees, leg.duration, [&](const StoryWalkFrame& frame){
            if (!first){
                first = frame.at_ms;
            }
            if (monitor.add(frame.at_ms, frame.motion)){
                return true;
            }
            return stop_off_overworld && frame.left_overworld && frame.at_ms - *first >= MENU_FADE_OUT_MS;
        });
        m_walked = Milliseconds((int64_t)monitor.progress_ms());
        if (monitor.slide_heading()){
            m_slide_heading = monitor.slide_heading();
            m_backend.log_detail(std::format(
                "Walk: slid along something to {:.0f} degrees in leg {} ({:.0f} degrees).",
                *m_slide_heading, m_leg + 1, leg.degrees
            ));
        }
        return stopped;
    }

    //  A leg before the one that the walk ends in.
    std::optional<Interruption> walk_leg(){
        WalkMonitor monitor(m_walk.legs[m_leg].degrees, m_walk.stall_check);
        if (hold(monitor, false)){
            return stalled(monitor);
        }
        m_leg++;
        m_walked = 0ms;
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
        WalkMonitor monitor(leg.degrees, m_walk.stall_check);
        const bool stopped = hold(monitor, true);
        if (!stopped){
            m_walked = leg.duration;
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
    const std::optional<Seen> m_end;

    size_t m_leg = 0;
    //  Of the current leg.
    Milliseconds m_walked = 0ms;
    std::optional<double> m_slide_heading;
};


//  A walk with all that can happen on the way.
class Walker{
public:
    Walker(SwShStoryBackend& backend, StoryWalk walk)
        : m_backend(backend)
        , m_walk(std::move(walk))
        , m_battles_left(m_walk.clear_battles ? MAX_BATTLES : 0)
    {}

    StoryResult run(){
        while (true){
            std::optional<Interruption> stop = WalkAttempt(m_backend, m_walk).run();
            if (!stop){
                return std::nullopt;
            }
            m_walk.legs = std::move(stop->remaining);
            m_done = false;
            StoryResult failure = stop->kind == Interruption::Kind::STALLED
                ? after_stall(*stop)
                : after_interruption(*stop);
            if (failure || m_done){
                return failure;
            }
            if (m_walk.legs.empty()){
                if (m_walk.end == StoryWalkEnd::WALL){
                    return StoryFailure{.code = "walk_no_wall", .detail = "the walk ended before a wall"};
                }
                return std::nullopt;
            }
        }
    }

private:
    StoryResult after_interruption(const Interruption& stop){
        if (stop.kind == Interruption::Kind::BATTLE && m_battles_left > 0){
            return clear_battle();
        }
        return stop.failure;
    }

    //  Clears it, and the walk goes on.
    StoryResult clear_battle(){
        m_backend.log("Walk: a battle or a text on the way. Clearing it and walking on.");
        m_battles_left--;
        //  The player can be somewhere else after it.
        m_sidesteps = 0;
        return mash_story(m_backend, StoryMash{.flee = true});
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
            return m_battles_left > 0 ? clear_battle() : StoryResult(stop.failure);
        }

        if (m_walk.end == StoryWalkEnd::WALL){
            //  A trainer who sees the player also makes them stand still for a
            //  moment first.
            if (m_battles_left > 0){
                m_backend.wait(1500ms);
                if (confirm_story_control(m_backend)){
                    return clear_battle();
                }
            }
            m_backend.log_detail("Walk: at the wall.");
            m_done = true;
            return std::nullopt;
        }
        return sidestep(stop);
    }

    //  First the way the player slid, or to the right; then to the left.
    StoryResult sidestep(const Interruption& stop){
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
    size_t m_battles_left;
    size_t m_sidesteps = 0;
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



}
}
}
