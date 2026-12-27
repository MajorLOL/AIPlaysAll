/*  PokemonLZA - Royale run
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <format>
#include <optional>
#include <string_view>
#include <utility>
#include "Common/Cpp/CancellableScope.h"
#include "CommonTools/ScreenEvents/ScreenEventTypes.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryScreenPredicates.h"
#include "PokemonLZA_RoyaleRun.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


namespace{

//  Free to move for this long: the results of the night are over.
constexpr Milliseconds FREE_TO_STOP = 6s;
//  And a battle with its texts. Not longer: the next trainer comes soon.
constexpr Milliseconds FREE_AFTER_BATTLE = 1s;
//  The pilot goes to a nurse first, when the team needs one.
constexpr Milliseconds FREE_BY_DAY = 30s;
//  A change of the light has to stay this long: a fade reads as anything.
constexpr Milliseconds LIGHT_STAYS = 2s;
constexpr size_t LIGHT_LOOKS = 3;
//  A night without a battle counts from this length on: the first may be nearly
//  over at the start.
constexpr Milliseconds NIGHT_COUNTS = 4min;
//  A day is 16 minutes. The pilot itself gives in after 25.
constexpr Milliseconds DAY_LIMIT = 24min;
constexpr size_t MOST_NIGHTS_IN_VAIN = 2;
constexpr size_t MOST_LOSSES_IN_A_ROW = 5;
//  Tries on one day.
constexpr size_t MOST_BENCHES = 3;


//  Between the pilot and the game. The pilot only knows the story, so it has no
//  way to be told to stop. It does stop at once, wherever it is, when the HOME
//  menu shows: when it is enough, this shows it one.
class RoyaleWatch : public PlzaBackend{
public:
    enum class Reason{
        NONE,
        NIGHTS,
        BATTLES,
        DAY,
        IN_VAIN,
        NO_NIGHT,
        LOSING,
    };

    RoyaleWatch(PlzaBackend& game, const MinimapLook& minimap, const RoyaleLimits& limits, RoyaleProgress& done, bool bench)
        : m_game(game)
        , m_minimap(minimap)
        , m_limits(limits)
        , m_done(done)
        , m_bench(bench)
    {}

    Reason reason() const{
        return m_reason;
    }
    void new_pilot(){
        m_reason = Reason::NONE;
        m_in_battle = false;
        m_free_since.reset();
    }
    //  The time passed another way than by waiting.
    void time_passed(){
        m_night.reset();
        m_day_told = false;
        m_day_since.reset();
    }
    void ask_again(){
        m_day_told = false;
    }
    void no_bench(){
        m_bench = false;
    }
    //  This day is dealt with. True when a night was before it.
    bool day_told(){
        m_day_told = true;
        return std::exchange(m_after_night, false);
    }
    //  The game is another one: it may be day or night.
    void loaded(){
        time_passed();
        m_losses_in_a_row = 0;
    }

    //  The pilot tells at the start of a battle and at its end.
    void battle_started(){
        m_in_battle = true;
        m_battles_tonight++;
    }
    void battle_ended(bool lost){
        m_in_battle = false;
        m_free_since.reset();
        m_losses_in_a_row = lost ? m_losses_in_a_row + 1 : 0;
    }
    bool in_battle() const{
        return m_in_battle;
    }

    virtual void press(Button button, Milliseconds hold, Milliseconds release) override{
        m_game.press(button, hold, release);
    }
    virtual void stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace pace) override{
        m_game.stick(degrees, duration, release, pace);
    }
    virtual void wait(Milliseconds duration) override{
        m_game.wait(duration);
    }
    virtual ScreenObservation observe() override{
        ScreenObservation look = m_game.observe();
        if (look.events.has(ScreenEvent::SWITCH_HOME_MENU)){
            return look;    //  The real one.
        }
        const std::optional<MinimapView> view = m_minimap(look);
        if (view){
            watch_light(view->night, look.when);
        }
        const bool free =
            !m_in_battle && !look.events.has(ScreenEvent::BATTLE_STARTED) && !look.events.has(ScreenEvent::CHOICE_BOX) &&
            !TEXT_SHOWS.matches(look) && !CARD_SHOWS.matches(look) && !FADE_SHOWS.matches(look) &&
            (view || CONTROL_SHOWS.matches(look));
        if (!free){
            m_free_since.reset();
            return look;
        }
        m_free_since = m_free_since.value_or(look.when);
        m_reason = why_stop(look.when, look.when - *m_free_since);
        if (m_reason != Reason::NONE){
            look.events.set(ScreenEvent::SWITCH_HOME_MENU, true);
        }
        return look;
    }
    virtual void log(std::string_view line) override{
        //  Its story waits for nothing here.
        if (line.find("the story may wait for points of the Z-A Royale") == std::string_view::npos){
            m_game.log(line);
        }
    }
    virtual void log_detail(std::string_view line) override{
        m_game.log_detail(line);
    }
    virtual CancellableScope& scope() override{
        return m_game.scope();
    }

private:
    void watch_light(bool night, WallClock now){
        if (night != m_other_light){
            m_other_light = night;
            m_other_since = now;
            m_other_looks = 0;
        }
        m_other_looks++;
        if (m_night == night || m_other_looks < LIGHT_LOOKS || now - m_other_since < LIGHT_STAYS){
            return;
        }
        const bool was_night = m_night == true;
        m_night = night;
        m_free_since.reset();
        if (night){
            m_night_since = now;
            m_battles_tonight = 0;
            m_day_told = false;
            m_day_since.reset();
            return;
        }
        m_day_since = now;
        if (!was_night){
            return;
        }
        if (m_battles_tonight > 0){
            m_nights_in_vain = 0;
            m_done.nights++;
        }else if (now - m_night_since >= NIGHT_COUNTS){
            m_nights_in_vain++;
            m_done.nights++;
        }
        m_game.log(std::format(
            "[Royale] Dawn: {} battles this night, {} in {} nights.",
            m_battles_tonight, m_done.battles, m_done.nights
        ));
        m_after_night = true;
    }

    Reason why_stop(WallClock now, WallDuration free) const{
        if (free < FREE_AFTER_BATTLE){
            return Reason::NONE;
        }
        if (m_limits.battles != 0 && m_done.battles >= m_limits.battles){
            return Reason::BATTLES;
        }
        if (m_losses_in_a_row >= MOST_LOSSES_IN_A_ROW){
            return Reason::LOSING;
        }
        if (free < FREE_TO_STOP){
            return Reason::NONE;
        }
        if (m_limits.nights != 0 && m_done.nights >= m_limits.nights){
            return Reason::NIGHTS;
        }
        if (m_nights_in_vain >= MOST_NIGHTS_IN_VAIN){
            return Reason::IN_VAIN;
        }
        if (m_night != false){
            return Reason::NONE;
        }
        if (m_day_since && now - *m_day_since > DAY_LIMIT){
            return Reason::NO_NIGHT;
        }
        //  Without a bench only after a night: a new pilot for the next one,
        //  since a pilot does not count on more than some nights.
        if (free >= FREE_BY_DAY && !m_day_told && (m_bench || m_after_night)){
            return Reason::DAY;
        }
        return Reason::NONE;
    }

private:
    PlzaBackend& m_game;
    const MinimapLook& m_minimap;
    const RoyaleLimits& m_limits;
    RoyaleProgress& m_done;
    bool m_bench;

    Reason m_reason = Reason::NONE;
    bool m_in_battle = false;
    std::optional<WallClock> m_free_since;

    //  None before the first clear look.
    std::optional<bool> m_night;
    std::optional<bool> m_other_light;
    WallClock m_other_since;
    size_t m_other_looks = 0;
    WallClock m_night_since;
    std::optional<WallClock> m_day_since;
    bool m_day_told = false;
    bool m_after_night = false;

    size_t m_battles_tonight = 0;
    size_t m_nights_in_vain = 0;
    size_t m_losses_in_a_row = 0;
};

} // namespace


RoyaleResult run_royale(PlzaBackend& backend, const RoyaleHooks& hooks, const RoyaleLimits& limits){
    using Reason = RoyaleWatch::Reason;
    RoyaleProgress done;
    const auto changed = [&]{
        if (hooks.on_progress){
            hooks.on_progress(done);
        }
    };

    //  Without a mission on the minimap, and without the mission list to turn
    //  one on, the pilot goes straight to the Z-A Royale.
    PilotHooks pilot_hooks = hooks.pilot;
    pilot_hooks.minimap = [&hooks](const ScreenObservation& look){
        std::optional<MinimapView> view = hooks.pilot.minimap(look);
        if (view){
            view->mission.reset();
        }
        return view;
    };
    pilot_hooks.marker = [](const ScreenObservation&){ return std::nullopt; };
    pilot_hooks.turn_on_guidance = nullptr;

    RoyaleWatch watch(backend, hooks.pilot.minimap, limits, done, hooks.pass_day != nullptr);
    bool bench = hooks.pass_day != nullptr;
    size_t benches = 0;     //  Since the last night.
    size_t reloads_in_vain = 0;
    while (true){
        backend.scope().throw_if_cancelled();
        watch.new_pilot();
        StoryPilot pilot(pilot_hooks);
        PilotProgress told;
        pilot.on_progress([&](const PilotProgress& now){
            if (now.battles != told.battles){
                done.battles++;
                watch.battle_started();
                reloads_in_vain = 0;
            }else if (watch.in_battle()){
                watch.battle_ended(now.losses != told.losses);
            }
            done.losses += now.losses - told.losses;
            done.heals += now.heals - told.heals;
            told = now;
            changed();
        });
        const StoryFailure failure = pilot.play(watch);
        changed();

        switch (watch.reason()){
        case Reason::NIGHTS:
            return {.end = RoyaleEnd::NIGHTS_DONE, .done = done};
        case Reason::BATTLES:
            return {.end = RoyaleEnd::BATTLES_DONE, .done = done};
        case Reason::IN_VAIN:
            return {.end = RoyaleEnd::NO_BATTLES, .done = done};
        case Reason::NO_NIGHT:
            return {.end = RoyaleEnd::NO_NIGHT, .done = done};
        case Reason::LOSING:
            return {.end = RoyaleEnd::LOSING, .done = done};
        case Reason::DAY:
            if (watch.day_told()){
                benches = 0;
            }
            if (!bench){
                continue;
            }
            benches++;
            if (hooks.pass_day()){
                watch.time_passed();
            }else if (benches < MOST_BENCHES){
                watch.ask_again();
            }
            if (benches >= MOST_BENCHES){
                //  Still, the last one may have worked.
                backend.log("[Royale] No bench after this one: from now on the program waits for the night.");
                watch.no_bench();
                bench = false;
            }
            continue;
        case Reason::NONE:
            break;
        }

        if (failure.code == Pokemon::GAME_NOT_RUNNING){
            return {.end = RoyaleEnd::NOT_RUNNING, .done = done, .failure = failure};
        }
        if (failure.code == "battle_lost"){
            return {.end = RoyaleEnd::LOSING, .done = done, .failure = failure};
        }
        backend.log(std::format("[Royale] {}.", failure));
        if (hooks.reload && reloads_in_vain < limits.reloads){
            reloads_in_vain++;
            if (hooks.reload(failure)){
                done.reloads++;
                changed();
                watch.loaded();
                continue;
            }
        }
        return {.end = RoyaleEnd::STUCK, .done = done, .failure = failure};
    }
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
