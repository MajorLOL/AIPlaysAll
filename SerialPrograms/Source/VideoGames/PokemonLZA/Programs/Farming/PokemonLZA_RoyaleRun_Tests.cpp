/*  PokemonLZA - Royale run Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Whole nights in the made-up cities of the story pilot
 *  (Pilot/PokemonLZA_PilotCity): a Battle Zone by night, trainers in it, and a
 *  mission that has to stay alone.
 *
 */

#include <chrono>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonTools/ScreenEvents/ScreenEventTypes.h"
#include "VideoGames/PokemonLZA/Programs/Pilot/PokemonLZA_PilotCity.h"
#include "PokemonLZA_RoyaleRun.h"
#include "PokemonLZA_RoyaleRun_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;


namespace{

class RoyaleTest : public UnitTest{
public:
    using Check = UnitTestResult (*)(CancellableScope& scope);
    RoyaleTest(const std::string& name, Check check)
        : UnitTest("PokemonLZA::RoyaleRun - " + name)
        , m_check(check)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope& scope) const override{
        return m_check(scope);
    }
private:
    Check m_check;
};


//  A day of 24 minutes, of which the last 8 are the night.
constexpr Milliseconds WHOLE_DAY = 24min;
constexpr Milliseconds DUSK = 16min;

class RoyaleCity : public PilotCityGame{
public:
    using PilotCityGame::PilotCityGame;

    //  Every battle ends in a fade: the team lost.
    bool loses = false;
    //  The HOME menu of the Switch from this time on.
    std::optional<Milliseconds> home_at;

    virtual ScreenObservation observe() override{
        ScreenObservation look = PilotCityGame::observe();
        if (home_at && time() >= *home_at){
            look.events = {ScreenEvent::SWITCH_HOME_MENU};
            return look;
        }
        const bool battle = look.events.has(ScreenEvent::BATTLE_STARTED);
        const bool text = look.events.has(ScreenEvent::DIALOG_BOX);
        if (loses && m_battle && text){
            m_battle = false;
            look.events = {ScreenEvent::FADE_BLACK};
            look.readings.clear();
        }
        m_battle = m_battle || battle;
        return look;
    }

private:
    bool m_battle = false;
};

struct Setup{
    PilotCityOptions city;
    RoyaleLimits limits;
    enum Bench{ NONE, WORKS, DOES_NOTHING, FAILS } bench = NONE;
    bool loses = false;
    //  The attacks do nothing: a battle without an end, until so many loads.
    size_t attacks_after_loads = 0;
    bool can_load = true;
    bool battle_zone = true;
    std::optional<Milliseconds> home_at = std::nullopt;
};

struct Played{
    RoyaleResult result;
    RoyaleProgress told;
    size_t missions = 0;
    size_t benches = 0;
    size_t loads = 0;
    size_t flights = 0;
    Milliseconds time = 0ms;
    //  The last look of the game itself.
    bool free = false;
    bool night = false;
};

Played play(const Setup& setup, CancellableScope& scope){
    Played played;
    RoyaleCity game(setup.city, scope);
    game.loses = setup.loses;
    game.home_at = setup.home_at;
    RoyaleHooks hooks{
        .pilot = {
            .minimap = [&](const ScreenObservation&){
                std::optional<MinimapView> view = game.minimap();
                if (view && !setup.battle_zone){
                    for (MinimapGround& ground : view->ground){
                        ground = ground == MinimapGround::BATTLE ? MinimapGround::STREET : ground;
                    }
                }
                return view;
            },
            .marker = [&](const ScreenObservation&){ return game.marker(); },
            .attack = [&]{
                if (played.loads < setup.attacks_after_loads){
                    game.wait(1s);
                    return false;
                }
                return game.attack();
            },
            .fly_to_center = [&](bool){ return game.fly_to_center(); },
            .fly_to_battle_zone = [&]{
                played.flights++;
                return setup.battle_zone && game.fly_to_battle_zone();
            },
            .lead_hp = [&](const ScreenObservation&){ return std::optional<double>(setup.loses ? 0.05 : 0.9); },
        },
        .on_progress = [&](const RoyaleProgress& now){ played.told = now; },
    };
    if (setup.bench != Setup::NONE){
        hooks.pass_day = [&]{
            played.benches++;
            const Milliseconds hour = game.time() % WHOLE_DAY;
            if (setup.bench == Setup::WORKS && hour < DUSK){
                game.wait(DUSK - hour + 1s);
            }
            return setup.bench != Setup::FAILS;
        };
    }
    if (setup.can_load){
        hooks.reload = [&](const Pokemon::StoryFailure&){
            played.loads++;
            return true;
        };
    }
    played.result = run_royale(game, hooks, setup.limits);
    played.missions = game.missions_done();
    played.time = game.time();
    const ScreenObservation look = game.observe();
    played.free = look.events.has(ScreenEvent::PLAYER_CAN_MOVE) && !look.events.has(ScreenEvent::BATTLE_STARTED);
    played.night = game.time() % WHOLE_DAY >= DUSK;
    return played;
}

std::string tell(const Played& played){
    const RoyaleProgress& done = played.result.done;
    return std::format(
        "end {} ({}), {} nights, {} battles, {} lost, {} heals, {} loads, {} benches, {} flights, {} missions, {} min, {}",
        (int)played.result.end, played.result.failure, done.nights, done.battles, done.losses, done.heals,
        played.loads, played.benches, played.flights, played.missions,
        std::chrono::duration_cast<std::chrono::minutes>(played.time).count(),
        played.free ? "free" : "busy"
    );
}

UnitTestResult nights(CancellableScope& scope){
    for (uint32_t seed = 1; seed <= 2; seed++){
        const Played played = play({
            .city = {.seed = seed, .clutter = 0.3, .zones = seed % 2 == 0 ? 2 : 0, .wild = 0.1, .far = 40, .camera_reads = 0.95},
            .limits = {.nights = 2},
        }, scope);
        const RoyaleProgress& done = played.result.done;
        if (played.result.end != RoyaleEnd::NIGHTS_DONE || done.nights != 2 || done.battles < 4){
            return std::format("seed {}: {}", seed, tell(played));
        }
        //  By day, on its feet, and the mission was left alone.
        if (!played.free || played.night || played.missions != 0 || played.told.battles != done.battles || played.told.nights != 2){
            return std::format("seed {}, at the end: {}", seed, tell(played));
        }
    }
    return true;
}

UnitTestResult battles(CancellableScope& scope){
    for (uint32_t seed = 11; seed <= 13; seed++){
        const Played played = play({
            .city = {.seed = seed, .clutter = 0.3, .wild = 0.3},
            .limits = {.battles = 3},
        }, scope);
        //  Another trainer may come before it is quiet.
        const size_t done = played.result.done.battles;
        if (played.result.end != RoyaleEnd::BATTLES_DONE || done < 3 || done > 6 || !played.free || played.missions != 0){
            return std::format("seed {}: {}", seed, tell(played));
        }
    }
    return true;
}

UnitTestResult bench(CancellableScope& scope){
    const Played played = play({
        .city = {.seed = 5, .clutter = 0.3, .wild = 0.3}, .limits = {.nights = 2}, .bench = Setup::WORKS,
    }, scope);
    //  Two days of 16 minutes that it did not wait for.
    if (played.result.end != RoyaleEnd::NIGHTS_DONE || played.result.done.nights != 2 || played.benches != 2 || played.time > 50min){
        return tell(played);
    }
    return true;
}

//  Three tries, then it waits as if there was no bench.
UnitTestResult bench_in_vain(CancellableScope& scope){
    for (const Setup::Bench bench : {Setup::DOES_NOTHING, Setup::FAILS}){
        const Played played = play({
            .city = {.seed = 6, .clutter = 0.3, .wild = 0.3}, .limits = {.nights = 1}, .bench = bench,
        }, scope);
        if (played.result.end != RoyaleEnd::NIGHTS_DONE || played.benches != 3){
            return tell(played);
        }
    }
    return true;
}

UnitTestResult never_night(CancellableScope& scope){
    for (const Setup::Bench bench : {Setup::NONE, Setup::DOES_NOTHING}){
        const Played played = play({
            .city = {.seed = 7, .clutter = 0.3, .wild = 0.3, .always_day = true}, .limits = {.nights = 2}, .bench = bench,
        }, scope);
        if (played.result.end != RoyaleEnd::NO_NIGHT || played.result.done.battles != 0 || played.time > 40min || played.missions != 0){
            return tell(played);
        }
    }
    return true;
}

UnitTestResult nobody_to_battle(CancellableScope& scope){
    const Played played = play({
        .city = {.seed = 8, .clutter = 0.3, .wild = 0.3}, .limits = {.nights = 9}, .battle_zone = false,
    }, scope);
    if (played.result.end != RoyaleEnd::NO_BATTLES || played.result.done.nights != 2 || played.flights == 0){
        return tell(played);
    }
    return true;
}

UnitTestResult losing(CancellableScope& scope){
    const Played played = play({
        .city = {.seed = 9, .clutter = 0.3}, .limits = {.nights = 9}, .loses = true,
    }, scope);
    if (played.result.end != RoyaleEnd::LOSING || played.result.done.losses != 5){
        return tell(played);
    }
    return true;
}

UnitTestResult loads(CancellableScope& scope){
    //  The load helps.
    const Played helped = play({
        .city = {.seed = 10, .clutter = 0.3, .wild = 0.3}, .limits = {.battles = 4, .reloads = 1}, .attacks_after_loads = 1,
    }, scope);
    if (helped.result.end != RoyaleEnd::BATTLES_DONE || helped.loads != 1 || helped.result.done.reloads != 1){
        return tell(helped);
    }
    //  It cannot load.
    const Played stuck = play({
        .city = {.seed = 10, .clutter = 0.3, .wild = 0.3}, .limits = {.battles = 4, .reloads = 3}, .attacks_after_loads = 1, .can_load = false,
    }, scope);
    if (stuck.result.end != RoyaleEnd::STUCK || stuck.result.failure.code != "battle_too_long"){
        return tell(stuck);
    }
    //  It may not.
    const Played not_allowed = play({
        .city = {.seed = 10, .clutter = 0.3, .wild = 0.3}, .limits = {.battles = 4, .reloads = 0}, .attacks_after_loads = 1,
    }, scope);
    if (not_allowed.result.end != RoyaleEnd::STUCK || not_allowed.loads != 0){
        return tell(not_allowed);
    }
    return true;
}

UnitTestResult home_menu(CancellableScope& scope){
    const Played played = play({
        .city = {.seed = 12, .clutter = 0.3, .wild = 0.3}, .limits = {.nights = 5}, .home_at = 18min,
    }, scope);
    if (played.result.end != RoyaleEnd::NOT_RUNNING || played.loads != 0 || played.time > 19min){
        return tell(played);
    }
    return true;
}

} // namespace


void add_tests_RoyaleRun(UnitTestDatabase& database){
    database.add<RoyaleTest>("stops after the nights", nights);
    database.add<RoyaleTest>("stops after the battles", battles);
    database.add<RoyaleTest>("sleeps through the day", bench);
    database.add<RoyaleTest>("a bench that does not work", bench_in_vain);
    database.add<RoyaleTest>("the night does not come", never_night);
    database.add<RoyaleTest>("nobody to battle", nobody_to_battle);
    database.add<RoyaleTest>("loses every battle", losing);
    database.add<RoyaleTest>("loads the save", loads);
    database.add<RoyaleTest>("the HOME menu shows", home_menu);
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
