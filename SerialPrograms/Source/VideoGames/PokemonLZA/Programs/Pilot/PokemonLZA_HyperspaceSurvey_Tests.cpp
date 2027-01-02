/*  PokemonLZA - Hyperspace survey Tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  The survey in a made-up Hyperspace: a clock, walls, things to break, wild
 *  Pokemon that walk about and hit back, and a screen that does not always read.
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <format>
#include <functional>
#include <numbers>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "PokemonLZA_HyperspaceConsole.h"
#include "PokemonLZA_HyperspaceSurvey.h"
#include "PokemonLZA_HyperspaceSurvey_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace std::chrono_literals;


namespace{

class HyperspaceTest : public UnitTest{
public:
    using Check = UnitTestResult (*)();
    HyperspaceTest(const std::string& name, Check check)
        : UnitTest("PokemonLZA::Hyperspace - " + name)
        , m_check(check)
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        return m_check();
    }
private:
    Check m_check;
};


enum class Thing{
    WILD,       //  A wild Pokemon, or the one that a Trainer has out.
    BALL,       //  Breaks by any move.
    SLUDGE,     //  Breaks by the third move only.
    BOULDER,    //  By the second.
    ITEM,
    TALKER,     //  Has an A button and gives nothing.
};

enum class Job{
    CATCH,
    BEAT,
    BREAK_BALLS,
    BREAK_SLUDGE,
    BREAK_BOULDERS,
    PICK_UP,
    IMPOSSIBLE,
};

struct GameTask{
    Job job;
    int need;
    int points;
};

struct HyperspaceGameOptions{
    uint32_t seed = 1;
    double calories = 300;
    double rate = 1;
    std::vector<GameTask> tasks = {{Job::BREAK_BALLS, 5, 1200}, {Job::CATCH, 5, 1200}, {Job::BREAK_SLUDGE, 3, 900}};
    int have = 1000;
    int need = 70000;

    size_t wild = 25;
    size_t balls = 15;
    size_t sludge = 8;
    size_t items = 10;
    size_t talkers = 2;
    size_t walls = 25;
    //  Nothing nearer to the portal.
    double empty_to = 0;
    //  A closed ring of walls so far out; 0 for none.
    double ring = 0;
    //  This part of the wild Pokemon goes for the player.
    double angry = 0.3;
    size_t hits_to_down = 2;
    bool trainers = false;
    //  Hits that the player takes before it is over.
    double health = 40;

    //  In parts of the looks.
    double dial_unread = 0;
    double dial_misread = 0;
    double panel_unread = 0;
    double panel_misread = 0;
    //  A wrong answer of a run.
    double run_misread = 0;
    bool map_opens = true;
    bool can_leave = true;
    bool done_tasks_leave = false;
    bool places = false;
    //  The screen after the clock: black, a text, and then this for ever.
    HyperspaceScreen after = HyperspaceScreen::CITY;
    bool time_stands_still = false;
    //  The screen seems to show this all the time: a text, or a menu.
    HyperspaceScreen seems = HyperspaceScreen::HYPERSPACE;
    //  The panel counts a catch so much later.
    Milliseconds catch_counts_after = 0ms;
    //  After so long something covers the game that the look does not know, until
    //  two presses take it away. 0 for never.
    Milliseconds unknown_text_after = 0ms;
    bool battle_hides_dial = false;
    //  The last row of the panel never reads.
    bool last_row_unread = false;
};

class HyperspaceGame{
public:
    explicit HyperspaceGame(const HyperspaceGameOptions& options)
        : m_options(options)
        , m_dice(options.seed)
        , m_calories(options.calories)
        , m_have(options.have)
    {
        for (const GameTask& task : options.tasks){
            m_tasks.emplace_back(HyperspaceTask{.done = 0, .need = task.need, .points = task.points});
        }
        for (size_t c = 0; c < options.walls; c++){
            const Spot spot = somewhere(8, 120);
            m_walls.emplace_back(Wall{spot, std::min(roll(2, 9), std::hypot(spot.x, spot.y) - 5)});
        }
        if (options.ring > 0){
            const double steps = std::numbers::pi * 2 * options.ring / 4;
            for (double c = 0; c < steps; c++){
                const double radians = c / steps * 2 * std::numbers::pi;
                m_walls.emplace_back(Wall{{options.ring * std::sin(radians), options.ring * std::cos(radians)}, 3});
            }
        }
        put(Thing::WILD, options.wild);
        put(Thing::BALL, options.balls);
        put(Thing::SLUDGE, options.sludge);
        put(Thing::ITEM, options.items);
        put(Thing::TALKER, options.talkers);
    }

    HyperspaceHooks hooks(){
        HyperspaceHooks hooks{
            .now = [this]{ return m_now; },
            .wait = [this](Milliseconds duration){ pass(duration); },
            .look = [this]{ return look(); },
            .panel = [this]{ return panel(); },
            .run = [this](double degrees, Milliseconds duration, bool stop_at_prompt){ return run(degrees, duration, stop_at_prompt); },
            .look_ahead = [this]{ pass(300ms); m_camera = m_facing; },
            .look_around = [this]{ return look_around(); },
            .attack = [this]{ return attack(); },
            .throw_ball = [this]{ throw_ball(); },
            .strike = [this](size_t move){ strike(move); },
            .pick_up = [this]{ pick_up(); },
            .to_portal = [this]{ return to_portal(); },
            .dismiss = [this]{ dismiss(); },
            .send_out = [this]{ pass(500ms); m_sent_out = true; },
        };
        if (m_options.can_leave){
            hooks.leave = [this]{
                if (!to_portal()){
                    return false;
                }
                pass(3s);
                m_out_for = 3s;
                m_left = true;
                return true;
            };
        }
        if (m_options.places){
            hooks.place = [this]() -> std::optional<HyperspaceSpot>{
                pass(1500ms);
                return HyperspaceSpot{m_player.x, -m_player.y};
            };
        }
        hooks.log = [this](const std::string& line){ lines.emplace_back(line); };
        return hooks;
    }

    double minutes() const{
        return std::chrono::duration<double>(m_now - m_start).count() / 60;
    }
    bool knocked_out() const{
        return m_health_lost >= m_options.health;
    }
    bool is_out() const{
        return m_out_for.has_value();
    }
    int points() const{
        return m_have - m_options.have;
    }
    const std::vector<HyperspaceTask>& tasks() const{
        return m_tasks;
    }

    std::vector<std::string> lines;
    size_t actions = 0;
    size_t balls_at_trainers = 0;

private:
    struct Spot{
        double x = 0;
        double y = 0;
    };
    struct Wall{
        Spot middle;
        double radius;
    };
    struct Body{
        Thing thing;
        Spot spot;
        bool angry = false;
        size_t hits = 0;
        size_t left = 1;    //  Pokemon of a Trainer.
        std::optional<WallClock> down;
        double heading = 0;
    };

    double roll(double low, double high){
        return low + (high - low) * (double)m_dice() / (double)std::mt19937::max();
    }
    bool chance(double part){
        return roll(0, 1) < part;
    }
    static double apart(const Spot& a, const Spot& b){
        return std::hypot(a.x - b.x, a.y - b.y);
    }
    Spot somewhere(double from, double to){
        const double radians = roll(0, 2 * std::numbers::pi);
        const double away = roll(from, to);
        return {away * std::sin(radians), away * std::cos(radians)};
    }
    bool is_free(const Spot& spot) const{
        return std::hypot(spot.x, spot.y) < 130 && std::none_of(m_walls.begin(), m_walls.end(), [&](const Wall& wall){
            return apart(spot, wall.middle) < wall.radius;
        });
    }
    void put(Thing thing, size_t count){
        for (size_t c = 0; c < count; c++){
            Spot spot;
            size_t tries = 0;
            do{
                spot = somewhere(std::max(10.0, m_options.empty_to), 110);
            }while (!is_free(spot) && ++tries < 50);
            m_bodies.emplace_back(Body{
                .thing = thing, .spot = spot, .angry = thing == Thing::WILD && chance(m_options.angry),
                .left = m_options.trainers ? 2u : 1u, .heading = roll(0, 360),
            });
        }
    }

    void pass(Milliseconds duration, double part_of_clock = 1){
        if (!m_options.time_stands_still){
            m_now += duration;
        }
        if (is_out()){
            *m_out_for += duration;
            return;
        }
        const double seconds = std::chrono::duration<double>(duration).count();
        m_calories -= seconds * m_options.rate * part_of_clock;
        m_health_lost = std::max(0.0, m_health_lost - 0.3 * seconds);
        for (Body& body : m_bodies){
            if (body.thing != Thing::WILD || body.down){
                continue;
            }
            const double away = apart(body.spot, m_player);
            const bool hunts = body.angry && away < 14;
            if (hunts){
                body.heading = std::atan2(m_player.x - body.spot.x, m_player.y - body.spot.y) * 180 / std::numbers::pi;
                m_health_lost += away < 6 ? seconds : 0;
            }else if (chance(seconds)){
                body.heading = roll(0, 360);
            }
            const double metres = (hunts ? (away > 4 ? 5.0 : 0.0) : 1.5) * seconds;
            const double radians = body.heading * std::numbers::pi / 180;
            const Spot next{body.spot.x + metres * std::sin(radians), body.spot.y + metres * std::cos(radians)};
            if (is_free(next)){
                body.spot = next;
            }
        }
        while (!m_catches.empty() && m_catches.front() <= m_now){
            m_catches.pop_front();
            progress(Job::CATCH);
        }
        //  Whoever went down is gone after some seconds.
        std::erase_if(m_bodies, [&](const Body& body){ return body.down && m_now - *body.down > 7s; });
        if (m_calories <= 0 || knocked_out()){
            m_out_for = 0ms;
        }
    }

    HyperspaceLook look(){
        pass(100ms);
        if (is_out()){
            if (*m_out_for < 5s){
                return {HyperspaceScreen::OTHER};
            }
            return {!m_left && !m_text_read ? HyperspaceScreen::DIALOG : m_options.after};
        }
        if (unknown_text_shows()){
            return {HyperspaceScreen::OTHER};
        }
        if (m_in_battle && m_options.battle_hides_dial){
            return {HyperspaceScreen::SOMEWHERE};
        }
        const double number = m_calories + 0.999;
        HyperspaceLook look{.screen = m_options.seems, .calories = (int)number, .dial = true};
        if (chance(m_options.dial_misread)){
            look.calories = chance(0.5) ? *look.calories / 10 : *look.calories + (chance(0.5) ? 300 : -300);
        }
        if (chance(m_options.dial_unread)){
            look.calories.reset();
            look.dial = false;
            look.screen = chance(m_options.panel_unread) ? HyperspaceScreen::SOMEWHERE : look.screen;
        }
        return look;
    }

    std::optional<HyperspacePanel> panel(){
        pass(100ms);
        if (is_out() || unknown_text_shows() || (m_in_battle && m_options.battle_hides_dial) || chance(m_options.panel_unread)){
            return std::nullopt;
        }
        HyperspacePanel panel{.have = m_have, .need = m_options.need, .share = (double)m_have / m_options.need};
        if (m_have >= m_options.need){
            panel = HyperspacePanel{.share = 1, .full = true};
        }
        for (const HyperspaceTask& task : m_tasks){
            if (!m_options.done_tasks_leave || task.done < task.need){
                panel.tasks.emplace_back(task);
                panel.tasks.back().row = panel.tasks.size() - 1;
            }
        }
        panel.rows = panel.tasks.size();
        if (m_options.last_row_unread && !panel.tasks.empty()){
            panel.tasks.pop_back();
        }
        if (chance(m_options.panel_misread)){
            switch ((int)roll(0, 5.99)){
            case 0:  panel.have = m_have + 70000; panel.full = false; break;
            case 1:  panel.have.reset(); panel.share.reset(); panel.full = false; break;
            case 2:  if (!panel.tasks.empty()) panel.tasks.pop_back(); break;
            case 3:  if (!panel.tasks.empty()) panel.tasks.front().done = (int)roll(0, 9); break;
            case 4:  if (!panel.tasks.empty()) panel.tasks.erase(panel.tasks.begin()); break;
            default: panel.need = m_options.need / 10; break;
            }
        }
        return panel;
    }

    //  The nearest one in front.
    Body* in_front(double reach, double to_the_side, const std::function<bool(const Body&)>& wanted){
        Body* best = nullptr;
        for (Body& body : m_bodies){
            const double away = apart(body.spot, m_player);
            const double degrees = std::atan2(body.spot.x - m_player.x, body.spot.y - m_player.y) * 180 / std::numbers::pi;
            if (away > reach || std::abs(std::remainder(degrees - m_camera, 360.0)) > to_the_side || !wanted(body) || !sees(body.spot)){
                continue;
            }
            if (!best || away < apart(best->spot, m_player)){
                best = &body;
            }
        }
        return best;
    }
    bool sees(const Spot& spot) const{
        for (double part = 0.1; part < 1; part += 0.1){
            if (!is_free({m_player.x + (spot.x - m_player.x) * part, m_player.y + (spot.y - m_player.y) * part})){
                return false;
            }
        }
        return true;
    }
    Body* target(){
        if (is_out() || !m_sent_out){
            return nullptr;
        }
        return in_front(18, 55, [](const Body& body){ return body.thing == Thing::WILD && !body.down; });
    }
    const Body* button() const{
        for (const Body& body : m_bodies){
            if ((body.thing == Thing::ITEM || body.thing == Thing::TALKER) && apart(body.spot, m_player) < 2.5){
                return &body;
            }
        }
        return nullptr;
    }

    HyperspaceRun run(double degrees, Milliseconds duration, bool stop_at_prompt){
        constexpr Milliseconds SLICE = 50ms;
        actions++;
        m_facing = m_camera + degrees;
        size_t stuck = 0;
        for (Milliseconds ran = 0ms; ran < duration && !is_out(); ran += SLICE){
            if (stop_at_prompt && (button() || std::hypot(m_player.x, m_player.y) < 3)){
                return HyperspaceRun::PROMPT;
            }
            const double radians = m_facing * std::numbers::pi / 180;
            const Spot next{m_player.x + 0.375 * std::sin(radians), m_player.y + 0.375 * std::cos(radians)};
            pass(SLICE);
            stuck = is_free(next) ? 0 : stuck + 1;
            if (stuck == 0){
                m_player = next;
            }else if (stuck >= 12){
                return wrong(HyperspaceRun::STUCK);
            }
            m_camera += std::remainder(m_facing - m_camera, 360.0) * 0.005;
        }
        pass(500ms);
        return wrong(target() ? HyperspaceRun::TARGET : HyperspaceRun::DONE);
    }
    HyperspaceRun wrong(HyperspaceRun right){
        constexpr HyperspaceRun ANY[] = {HyperspaceRun::DONE, HyperspaceRun::STUCK, HyperspaceRun::TARGET, HyperspaceRun::PROMPT};
        return chance(m_options.run_misread) ? ANY[(size_t)roll(0, 3.99)] : right;
    }

    bool look_around(){
        actions++;
        for (size_t c = 0; c < 4; c++){
            m_camera += 90;
            pass(2500ms);
            if (target()){
                return true;
            }
        }
        return false;
    }

    void progress(Job job){
        for (size_t c = 0; c < m_tasks.size(); c++){
            HyperspaceTask& task = m_tasks[c];
            if (m_options.tasks[c].job == job && task.done < task.need && ++task.done == task.need){
                m_have += task.points;
            }
        }
    }
    void hit(Body& body){
        if (++body.hits < m_options.hits_to_down){
            return;
        }
        if (--body.left > 0){
            body.hits = 0;
            return;
        }
        body.down = m_now;
        progress(Job::BEAT);
    }

    bool attack(){
        actions++;
        Body* const body = target();
        m_in_battle = body != nullptr;
        pass(body ? 2600ms : 1300ms);
        Body* const still = body ? target() : nullptr;
        if (still){
            m_camera = std::atan2(still->spot.x - m_player.x, still->spot.y - m_player.y) * 180 / std::numbers::pi;
            m_facing = m_camera;
            hit(*still);
        }
        return body != nullptr;
    }

    void throw_ball(){
        actions++;
        Body* body = in_front(18, 55, [](const Body& one){ return one.thing == Thing::WILD; });
        if (body && !is_out()){
            balls_at_trainers += m_options.trainers;
            if (chance(body->down ? 0.6 : 0.2)){
                m_bodies.erase(m_bodies.begin() + (body - m_bodies.data()));
                m_catches.emplace_back(m_now + m_options.catch_counts_after);
            }
        }
        pass(4s);
    }

    void strike(size_t move){
        actions++;
        pass(1700ms);
        Body* const body = in_front(14, 40, [](const Body& one){ return one.thing != Thing::ITEM && one.thing != Thing::TALKER && !one.down; });
        if (!body || is_out() || !m_sent_out){
            return;
        }
        if (body->thing == Thing::WILD){
            hit(*body);
            return;
        }
        const bool breaks = body->thing == Thing::BALL || move == (body->thing == Thing::SLUDGE ? 2u : 1u);
        if (!breaks){
            return;
        }
        const Thing thing = body->thing;
        m_bodies.erase(m_bodies.begin() + (body - m_bodies.data()));
        progress(thing == Thing::BALL ? Job::BREAK_BALLS : thing == Thing::SLUDGE ? Job::BREAK_SLUDGE : Job::BREAK_BOULDERS);
    }

    void pick_up(){
        actions++;
        pass(1500ms);
        const Body* const body = button();
        if (body && body->thing == Thing::ITEM && !is_out()){
            m_bodies.erase(m_bodies.begin() + (body - m_bodies.data()));
            progress(Job::PICK_UP);
        }
    }

    bool to_portal(){
        actions++;
        const bool hunted = std::any_of(m_bodies.begin(), m_bodies.end(), [&](const Body& body){
            return body.angry && !body.down && apart(body.spot, m_player) < 14;
        });
        if (is_out() || !m_options.map_opens || hunted){
            pass(4s);
            return false;
        }
        pass(3s, 0.3);
        m_player = {0, 2};
        m_camera = 0;
        m_facing = 0;
        //  The Pokemon near it are back.
        if (m_options.wild > 0 && m_options.empty_to < 40){
            const size_t close_by = (size_t)std::count_if(m_bodies.begin(), m_bodies.end(), [](const Body& body){
                return body.thing == Thing::WILD && std::hypot(body.spot.x, body.spot.y) < 40;
            });
            for (size_t c = close_by; c < 4; c++){
                m_bodies.emplace_back(Body{.thing = Thing::WILD, .spot = somewhere(15, 40), .left = m_options.trainers ? 2u : 1u});
            }
        }
        return true;
    }

    void dismiss(){
        pass(300ms);
        m_text_read = m_text_read || is_out();
        m_unknown_text_left -= unknown_text_shows();
    }
    bool unknown_text_shows() const{
        return m_unknown_text_left > 0 && m_options.unknown_text_after > 0ms && m_now - m_start > m_options.unknown_text_after;
    }

private:
    const HyperspaceGameOptions m_options;
    std::mt19937 m_dice;
    const WallClock m_start = WallClock() + 1000h;
    WallClock m_now = m_start;
    double m_calories;
    int m_have;
    std::vector<HyperspaceTask> m_tasks;
    std::vector<Wall> m_walls;
    std::vector<Body> m_bodies;
    std::deque<WallClock> m_catches;

    Spot m_player{0, 2};
    double m_camera = 0;
    double m_facing = 0;
    bool m_sent_out = false;
    double m_health_lost = 0;
    //  Since when the player is not in Hyperspace.
    std::optional<Milliseconds> m_out_for;
    bool m_left = false;
    bool m_text_read = false;
    size_t m_unknown_text_left = 2;
    bool m_in_battle = false;
};


struct Visited{
    HyperspaceVisit visit;
    //  What really happened.
    int points = 0;
    size_t tasks_done = 0;
    bool knocked_out = false;
    bool is_out = false;
    double minutes = 0;
    size_t actions = 0;
    size_t balls_at_trainers = 0;
    std::vector<std::string> lines;
};

Visited visit(const HyperspaceGameOptions& game_options, const HyperspaceOptions& options = {}){
    HyperspaceGame game(game_options);
    Visited visited;
    visited.visit = survey_hyperspace(game.hooks(), options);
    visited.points = game.points();
    visited.tasks_done = (size_t)std::count_if(game.tasks().begin(), game.tasks().end(), [](const HyperspaceTask& task){
        return task.done == task.need;
    });
    visited.knocked_out = game.knocked_out();
    visited.is_out = game.is_out();
    visited.minutes = game.minutes();
    visited.actions = game.actions;
    visited.balls_at_trainers = game.balls_at_trainers;
    visited.lines = std::move(game.lines);
    return visited;
}

std::string told(const Visited& visited){
    return std::format(
        "{}: {} points of {}, {} tasks of {}, {} walks, {} balls, {} caught, {:.1f} minutes, {} actions",
        to_string(visited.visit.outcome), visited.visit.points, visited.points, visited.visit.tasks_done, visited.tasks_done,
        visited.visit.walks, visited.visit.balls_thrown, visited.visit.caught, visited.minutes, visited.actions
    );
}

//  Many of them, each another Hyperspace. What was seen must be what happened,
//  and nothing may go on for ever.
struct Visits{
    size_t count = 0;
    size_t with_points = 0;
    int points = 0;
    size_t balls = 0;
    //  The task that was finished in the last seconds may go unseen.
    size_t points_unseen = 0;
};

using Expected = std::function<bool(const Visited& visited)>;

UnitTestResult visit_many(
    HyperspaceGameOptions game, const HyperspaceOptions& options, size_t count,
    const Expected& expected, const std::function<bool(const Visits& visits)>& enough = nullptr
){
    Visits visits;
    //  The clock stands still on the map.
    const double longest = game.calories / game.rate / 60 * 1.3 + 1.5;
    for (uint32_t seed = 1; seed <= count; seed++){
        game.seed = seed;
        const Visited visited = visit(game, options);
        visits.count++;
        visits.points += visited.points;
        visits.with_points += visited.points > 0;
        visits.balls += visited.visit.balls_thrown;
        visits.points_unseen += visited.points != visited.visit.points;
        if (!game.time_stands_still && visited.minutes > longest){
            return std::format("seed {}: too long. {}", seed, told(visited));
        }
        if (visited.visit.points > visited.points){
            return std::format("seed {}: points that were not there. {}", seed, told(visited));
        }
        if (!expected(visited)){
            return std::format("seed {}: {}", seed, told(visited));
        }
    }
    if (enough && !enough(visits)){
        return std::format(
            "{} visits: {} with points, {} points in all, {} times not seen, {} balls",
            visits.count, visits.with_points, visits.points, visits.points_unseen, visits.balls
        );
    }
    return true;
}

bool over_by_the_clock(const Visited& visited){
    return visited.visit.in_city && visited.is_out && visited.visit.outcome == HyperspaceOutcome::CLOCK_RAN_OUT && !visited.knocked_out;
}
//  A knock-out in the last seconds looks like the end of the clock.
bool over_in_the_city(const Visited& visited){
    const bool told_right = visited.visit.outcome == HyperspaceOutcome::KNOCKED_OUT
        ? visited.knocked_out
        : visited.visit.outcome == HyperspaceOutcome::CLOCK_RAN_OUT;
    return visited.visit.in_city && told_right;
}


UnitTestResult visit_until_the_clock(){
    return visit_many({.calories = 600, .health = 1e9}, {}, 15, over_by_the_clock, [](const Visits& visits){
        return visits.with_points >= 9 && visits.points_unseen <= 2;
    });
}
UnitTestResult visit_fast_clock(){
    return visit_many({.calories = 1400, .rate = 7.5, .health = 1e9}, {}, 10, over_by_the_clock);
}
UnitTestResult visit_battle_zone(){
    return visit_many({
        .tasks = {{Job::BEAT, 3, 1500}, {Job::BEAT, 5, 2500}, {Job::BREAK_BALLS, 5, 1200}},
        .trainers = true, .health = 1e9,
    }, {.battle_zone = true}, 15, [](const Visited& visited){
        return over_by_the_clock(visited) && visited.visit.balls_thrown == 0 && visited.balls_at_trainers == 0;
    }, [](const Visits& visits){
        return visits.with_points >= 12;
    });
}

//  A battle lasts a minute and a half here.
UnitTestResult visit_hidden_dial(){
    return visit_many({
        .calories = 900, .tasks = {{Job::BEAT, 3, 1500}}, .hits_to_down = 20, .trainers = true, .health = 1e9,
        .battle_hides_dial = true,
    }, {.battle_zone = true}, 15, [](const Visited& visited){
        return over_by_the_clock(visited) || (visited.is_out && visited.visit.outcome == HyperspaceOutcome::LEFT && visited.visit.tasks_done == 1);
    });
}
//  "You are challenged by ..." has no box around it, and waits for a button.
UnitTestResult visit_unknown_text(){
    return visit_many({.health = 1e9, .unknown_text_after = 30s}, {}, 10, [](const Visited& visited){
        return over_by_the_clock(visited) && visited.visit.walks >= 3;
    });
}

UnitTestResult visit_nothing_there(){
    return visit_many({.wild = 0, .balls = 0, .sludge = 0, .items = 0, .talkers = 0}, {}, 5, [](const Visited& visited){
        return over_by_the_clock(visited) && visited.visit.points == 0 && visited.visit.balls_thrown == 0 && visited.actions < 400;
    });
}
UnitTestResult visit_far_from_the_portal(){
    return visit_many({.calories = 900, .empty_to = 50, .health = 1e9}, {}, 15, over_by_the_clock, [](const Visits& visits){
        return visits.with_points >= 3;
    });
}
//  Behind walls on all sides, and with walls everywhere.
UnitTestResult visit_walls(){
    const UnitTestResult closed = visit_many({.ring = 20, .health = 1e9}, {}, 5, over_by_the_clock);
    if (closed.result != UnitTestResult::PASSED){
        return closed;
    }
    return visit_many({.calories = 600, .walls = 90, .health = 1e9}, {}, 10, over_by_the_clock);
}

UnitTestResult visit_impossible_tasks(){
    return visit_many({
        .tasks = {{Job::IMPOSSIBLE, 5, 1200}, {Job::IMPOSSIBLE, 5, 1200}, {Job::IMPOSSIBLE, 3, 900}},
        .health = 1e9,
    }, {.most_balls = 12}, 10, [](const Visited& visited){
        return over_by_the_clock(visited) && visited.visit.points == 0 && visited.visit.tasks_done == 0 &&
            visited.visit.caught == 0 && visited.visit.balls_thrown <= 12;
    });
}
//  The count goes up while the next attack looks for somebody.
UnitTestResult visit_late_counts(){
    return visit_many({
        .calories = 900, .tasks = {{Job::CATCH, 5, 1200}, {Job::IMPOSSIBLE, 5, 1200}}, .health = 1e9, .catch_counts_after = 5200ms,
    }, {}, 10, over_by_the_clock, [](const Visits& visits){
        return visits.with_points >= 7;
    });
}
//  Once the way to the only tasks is known, no balls for nothing.
UnitTestResult visit_only_beat(){
    return visit_many({
        .calories = 900, .tasks = {{Job::BEAT, 40, 1200}}, .health = 1e9,
    }, {}, 10, over_by_the_clock, [](const Visits& visits){
        return visits.balls <= 10 * visits.count;
    });
}

UnitTestResult visit_knocked_out(){
    return visit_many({.calories = 3000, .wild = 60, .angry = 1, .hits_to_down = 30, .health = 6}, {}, 10, [](const Visited& visited){
        return visited.knocked_out && visited.visit.outcome == HyperspaceOutcome::KNOCKED_OUT && visited.visit.in_city &&
            visited.visit.calories_left.value_or(0) > 1000;
    });
}

UnitTestResult visit_full(){
    //  The first task that is done fills the bar.
    const Expected expected = [](const Visited& visited){
        return visited.visit.in_city && (visited.points > 0
            ? visited.visit.outcome == HyperspaceOutcome::SURVEY_FULL || visited.visit.points == 0
            : visited.visit.outcome == HyperspaceOutcome::CLOCK_RAN_OUT);
    };
    HyperspaceGameOptions game{.calories = 1500, .have = 69500, .health = 1e9};
    const UnitTestResult by_portal = visit_many(game, {}, 10, [&](const Visited& visited){
        return expected(visited) && (visited.visit.outcome != HyperspaceOutcome::SURVEY_FULL || visited.minutes < 24);
    }, [](const Visits& visits){
        return visits.with_points >= 8;
    });
    if (by_portal.result != UnitTestResult::PASSED){
        return by_portal;
    }
    game.can_leave = false;
    return visit_many(game, {}, 5, expected);
}

UnitTestResult visit_all_tasks_done(){
    for (const bool tasks_leave : {false, true}){
        const UnitTestResult result = visit_many({
            .calories = 2000, .tasks = {{Job::CATCH, 2, 900}, {Job::BEAT, 2, 900}},
            .wild = 60, .health = 1e9, .done_tasks_leave = tasks_leave,
        }, {}, 10, [](const Visited& visited){
            return visited.visit.outcome == HyperspaceOutcome::LEFT && visited.visit.in_city &&
                visited.visit.tasks_done == 2 && visited.visit.points == 1800 && visited.minutes < 30;
        });
        if (result.result != UnitTestResult::PASSED){
            return std::format("done tasks {}: {}", tasks_leave ? "gone from the panel" : "on the panel", result.message);
        }
    }
    //  There is one more task than those that read.
    return visit_many({
        .calories = 900, .tasks = {{Job::CATCH, 2, 900}, {Job::IMPOSSIBLE, 3, 900}},
        .wild = 60, .health = 1e9, .last_row_unread = true,
    }, {}, 5, [](const Visited& visited){
        return over_by_the_clock(visited) && visited.visit.tasks_done == 1;
    });
}

UnitTestResult visit_bad_reads(){
    return visit_many({
        .calories = 600, .dial_unread = 0.3, .dial_misread = 0.1, .panel_unread = 0.3, .panel_misread = 0.15, .run_misread = 0.15,
    }, {}, 25, over_in_the_city, [](const Visits& visits){
        return visits.with_points >= 5;
    });
}
UnitTestResult visit_no_reads(){
    //  Without the dial the end of the clock and a knock-out look the same.
    const UnitTestResult no_dial = visit_many({.health = 1e9, .dial_unread = 1}, {}, 5, [](const Visited& visited){
        return visited.visit.in_city && visited.visit.outcome == HyperspaceOutcome::CLOCK_RAN_OUT && !visited.visit.calories_left;
    });
    if (no_dial.result != UnitTestResult::PASSED){
        return no_dial;
    }
    const UnitTestResult no_panel = visit_many({.health = 1e9, .panel_unread = 1}, {}, 5, [](const Visited& visited){
        return over_by_the_clock(visited) && visited.visit.points == 0 && visited.visit.fights > 0;
    });
    if (no_panel.result != UnitTestResult::PASSED){
        return no_panel;
    }
    //  Neither: not for the whole of a big donut.
    return visit_many({.calories = 3000, .health = 1e9, .dial_unread = 1, .panel_unread = 1}, {}, 3, [](const Visited& visited){
        return visited.visit.outcome == HyperspaceOutcome::LOST_TRACK && !visited.visit.in_city && visited.minutes < 8;
    });
}

UnitTestResult visit_without_the_map(){
    return visit_many({.calories = 600, .health = 1e9, .map_opens = false}, {}, 10, over_by_the_clock, [](const Visits& visits){
        return visits.balls >= 20;
    });
}
UnitTestResult visit_with_places(){
    return visit_many({.calories = 600, .health = 1e9, .places = true}, {}, 10, over_by_the_clock, [](const Visits& visits){
        return visits.with_points >= 5;
    });
}

UnitTestResult visit_strange_ends(){
    //  Nothing known after the clock.
    const Visited lost = visit({.health = 1e9, .after = HyperspaceScreen::OTHER});
    if (lost.visit.outcome != HyperspaceOutcome::LOST_TRACK || lost.visit.in_city || lost.minutes > 9){
        return "a black screen: " + told(lost);
    }
    //  A room in the city has no minimap.
    const Visited room = visit({.health = 1e9, .after = HyperspaceScreen::SOMEWHERE});
    if (room.visit.outcome != HyperspaceOutcome::CLOCK_RAN_OUT || !room.visit.in_city){
        return "a room: " + told(room);
    }
    const Visited text = visit({.health = 1e9, .after = HyperspaceScreen::DIALOG});
    if (text.visit.outcome != HyperspaceOutcome::LOST_TRACK || text.minutes > 9){
        return "a text that stays: " + told(text);
    }
    //  A donut that lasts longer than there is time.
    const Visited time = visit({.calories = 9000, .health = 1e9}, {.time_limit = 10min});
    if (time.visit.outcome != HyperspaceOutcome::LOST_TRACK || time.visit.in_city || time.minutes < 10 || time.minutes > 12){
        return "out of time: " + told(time);
    }
    //  A white street that looks like a text box.
    for (const HyperspaceScreen seems : {HyperspaceScreen::DIALOG, HyperspaceScreen::OPENING}){
        const Visited white = visit({.health = 1e9, .seems = seems});
        if (!over_by_the_clock(white) || white.visit.walks < 2){
            return std::format("{} that is none: {}", seems == HyperspaceScreen::DIALOG ? "a text" : "a menu", told(white));
        }
    }
    const Visited still = visit({.health = 1e9, .time_stands_still = true});
    if (still.visit.in_city && still.visit.outcome == HyperspaceOutcome::KNOCKED_OUT){
        return "a clock that stands still: " + told(still);
    }
    return true;
}


//
//  The dial and the panel
//

UnitTestResult clock_reads(){
    const WallClock start = WallClock() + 1000h;
    CalorieClock clock;
    clock.read(87, start);          //  874 without its last digit.
    clock.read(873, start + 1s);
    if (clock.known()){
        return "believes two numbers that do not fit";
    }
    clock.read(872, start + 2s);
    for (int c = 0; c < 20; c++){
        clock.read(c % 4 == 3 ? 400 : 871 - c, start + 3s + std::chrono::seconds(c));
    }
    if (const double rate = clock.rate(); rate < 0.9 || rate > 1.1){
        return std::format("{:.2f} calories a second, not 1", rate);
    }
    const std::optional<double> left = clock.left(start + 52s);
    if (!left || std::abs(*left - 822) > 3){
        return std::format("{:.0f} left, not 822", left.value_or(-1));
    }
    if (clock.ran_out(start + 800s) || !clock.ran_out(start + 865s)){
        return "ran out at another time";
    }
    //  Another number that stays is right after all.
    for (int c = 0; c < 4; c++){
        clock.read(500 - c, start + 60s + std::chrono::seconds(c));
    }
    const std::optional<double> after = clock.left(start + 63s);
    return after && std::abs(*after - 497) < 3;
}

HyperspacePanel panel_of(int have, const std::vector<int>& done){
    constexpr int NEED[] = {5, 5, 3};
    constexpr int POINTS[] = {1200, 1200, 900};
    HyperspacePanel panel{.have = have, .need = 70000, .share = have / 70000.0};
    for (size_t c = 0; c < done.size(); c++){
        panel.tasks.emplace_back(HyperspaceTask{.done = done[c], .need = NEED[c], .points = POINTS[c], .row = c});
    }
    return panel;
}

UnitTestResult panel_counts(){
    SurveyCount count;
    (void)count.add(panel_of(8250, {0, 0, 0}), std::nullopt);
    if (count.is_news(panel_of(8250, {0, 0, 0})) || !count.is_news(panel_of(8250, {0, 1, 0}))){
        return "the same panel is news, or another one is not";
    }
    if (std::abs(count.add(panel_of(8250, {0, 1, 0}), SurveyWay::BALL) - 240) > 1 || count.tasks()[1].way() != SurveyWay::BALL){
        return "a catch is not counted";
    }
    //  A row that did not read: what shows is still the second and the third.
    HyperspacePanel part = panel_of(8250, {0, 1, 1});
    part.tasks.erase(part.tasks.begin());
    if (!count.is_news(part)){
        return "a new count beside a missing row is no news";
    }
    (void)count.add(part, SurveyWay::STRIKE);
    if (count.tasks().size() != 3 || count.tasks()[2].way() != SurveyWay::STRIKE || count.tasks()[0].task.done != 0){
        return "a missing row moves the others";
    }
    //  Less than before, and more than the tasks can give: misread.
    (void)count.add(panel_of(8250, {0, 0, 1}), SurveyWay::STRIKE);
    (void)count.add(panel_of(78250, {0, 1, 1}), SurveyWay::STRIKE);
    if (count.full() || count.points() != 0){
        return "believes a number that cannot be";
    }
    //  The second task is done and leaves the panel.
    part = panel_of(9450, {0, 5, 1});
    part.tasks.erase(part.tasks.begin() + 1);
    (void)count.add(part, SurveyWay::BALL);
    if (count.tasks_done() != 1 || count.points() != 1200 || count.tasks()[1].open()){
        return std::format("{} tasks done, {} points", count.tasks_done(), count.points());
    }
    //  One task is done while the row of another does not read.
    part = panel_of(10650, {5, 5, 1});
    part.tasks.pop_back();
    (void)count.add(part, SurveyWay::STRIKE);
    if (count.tasks_done() != 2 || !count.tasks()[2].open()){
        return "a row that does not read is taken for a task that is done";
    }
    //  "7,000" for "70,000": the bar is not full.
    part = panel_of(10650, {5, 5, 1});
    part.need = 7000;
    (void)count.add(part, std::nullopt);
    if (count.full()){
        return "full by a misread number";
    }
    //  A fourth row that did not read yet.
    part = panel_of(11550, {5, 5, 3});
    part.rows = 4;
    (void)count.add(part, SurveyWay::STRIKE);
    if (count.all_done()){
        return "all done, with a row that did not read";
    }
    (void)count.add(panel_of(11550, {5, 5, 3}), SurveyWay::STRIKE);
    if (!count.all_done() || count.tasks_done() != 3 || count.points() != 3300 || count.full()){
        return "the three tasks";
    }
    //  A full bar has no numbers. Nobody read how many points there were before.
    SurveyCount last;
    HyperspacePanel full{.share = 1, .full = true};
    if (!last.is_news(full) || (last.add(full, std::nullopt), !last.full()) || last.is_news(full)){
        return "a full bar";
    }
    (void)count.add(panel_of(69450, {5, 5, 3}), std::nullopt);
    (void)count.add(panel_of(69450, {5, 5, 3}), std::nullopt);
    (void)count.add(panel_of(69450, {5, 5, 3}), std::nullopt);
    if (count.full() || !count.is_news(full)){
        return "nearly full";
    }
    (void)count.add(full, std::nullopt);
    if (!count.full() || count.have() != 70000 || count.points() != 3850){
        return std::format("full, with {} points", count.points());
    }
    return true;
}


//
//  The arena
//

struct ArenaGame{
    //  Attacks until it is down, and balls after that.
    size_t strength = 12;
    size_t balls_to_catch = 2;
    //  It gets up after a ball that failed.
    bool gets_up = false;
    //  The game shows what was caught, until it is told to go on.
    bool shows_catch = true;
    HyperspaceScreen catch_screen = HyperspaceScreen::DIALOG;
    //  After the catch the golden ball has to be hit, which takes the player out.
    //  Turns until the moves get to it; 0: there is none.
    size_t turns_to_bonus_ball = 0;
    bool bonus_ball_locks_on = false;
    size_t steps_to_it = 3;
    double calories = 400;
    double rate = 1;
    //  Attacks that the team survives.
    size_t team_lasts = 1000;
    HyperspaceScreen after_loss = HyperspaceScreen::TRY_AGAIN;
    size_t rows_after_loss = 0;
    //  So many looks of a film, and then of a menu that is still opening.
    size_t film_of_loss = 0;
    size_t menu_opens_for = 0;
    bool nobody_there = false;
    //  At the arrival the game asks whether to leave.
    bool asks_to_leave = false;
    //  The ball only brought its next form, which beats the team.
    bool has_second_form = false;

    size_t presses = 0;
    size_t turns = 0;
    bool bonus_ball_hit = false;
    //  A press took the first row of the menu that was opening.
    bool pressed_too_early = false;
    //  "No" at the menu after a loss: the donut is gone.
    bool gave_up = false;

    ArenaVisit play(const ArenaOptions& options = {}){
        WallClock now = WallClock() + 1000h;
        size_t steps = 0;
        size_t hits = 0;
        size_t balls = 0;
        size_t film = 0;
        size_t looks_at_loss = 0;
        bool is_caught = false;
        bool asks = asks_to_leave;
        bool left_arena = false;
        bool second_form = false;
        double left = calories;
        const auto pass = [&](Milliseconds duration){
            now += duration;
            left -= rate * std::chrono::duration<double>(duration).count();
        };
        const auto is_over = [&]{ return left <= 0 || hits >= team_lasts; };
        return fight_in_arena(ArenaHooks{
            .now = [&]{ return now; },
            .wait = pass,
            .look = [&]() -> HyperspaceLook{
                pass(100ms);
                if (film > 0){
                    return {catch_screen};
                }
                if (bonus_ball_hit || left_arena || gave_up){
                    return {HyperspaceScreen::CITY};
                }
                if (asks){
                    return {HyperspaceScreen::DIALOG, std::nullopt, 2};
                }
                if (is_over()){
                    if (looks_at_loss++ < film_of_loss + menu_opens_for){
                        return {looks_at_loss <= film_of_loss ? HyperspaceScreen::OTHER : HyperspaceScreen::OPENING};
                    }
                    return {after_loss, std::nullopt, rows_after_loss};
                }
                return {HyperspaceScreen::HYPERSPACE, (int)left + 1};
            },
            .step_closer = [&]{
                pass(2s);
                return !nobody_there && ++steps >= steps_to_it && !is_over();
            },
            .attack = [&]{
                const bool stands = !nobody_there && hits < strength && !is_caught && !is_over() && !second_form;
                pass(stands ? 2600ms : 1300ms);
                hits += stands;
                if (is_caught && bonus_ball_locks_on && !bonus_ball_hit){
                    bonus_ball_hit = true;
                    film = 4;
                    return true;
                }
                return stands;
            },
            .circle = [&](size_t){ pass(700ms); },
            .throw_ball = [&]{
                pass(5s);
                if (hits < strength || is_caught || is_over()){
                    return;
                }
                if (has_second_form){
                    second_form = true;
                    film = 8;
                    return;
                }
                if (++balls >= balls_to_catch){
                    is_caught = true;
                    film = shows_catch ? 8 : 0;
                }else if (gets_up){
                    hits = strength - 1;
                }
            },
            .press_on = [&]{
                presses++;
                pass(200ms);
                film -= film > 0;
                left_arena |= asks;
                pressed_too_early |= looks_at_loss > film_of_loss && looks_at_loss <= film_of_loss + menu_opens_for;
            },
            .say_no = [&]{
                pass(200ms);
                gave_up |= !asks && is_over() && looks_at_loss > film_of_loss + menu_opens_for;
                asks = false;
            },
            .strike_around = [&](size_t){
                pass(15s);
                turns++;
                if (second_form){
                    hits = team_lasts;
                }
                if (is_caught && turns == turns_to_bonus_ball && !is_over()){
                    bonus_ball_hit = true;
                    film = 4;
                }
            },
        }, options);
    }
};

UnitTestResult arena_ends(){
    const auto told_as = [](const ArenaVisit& seen){
        return std::format("{}, {} attacks, {} balls", to_string(seen.outcome), seen.attacks, seen.balls_thrown);
    };
    ArenaGame plain;
    if (const ArenaVisit seen = plain.play();
        seen.outcome != ArenaOutcome::CAUGHT || !seen.saw_catch || seen.attacks != 12 || seen.balls_thrown != 2
    ){
        return "a catch: " + told_as(seen);
    }
    ArenaGame tough{.balls_to_catch = 6, .gets_up = true};
    if (const ArenaVisit seen = tough.play(); seen.outcome != ArenaOutcome::CAUGHT || seen.balls_thrown != 6){
        return "one that gets up again: " + told_as(seen);
    }
    //  Nothing shows a catch: after some balls more at nothing it is over.
    ArenaGame quiet{.shows_catch = false, .calories = 4000};
    if (const ArenaVisit seen = quiet.play(); seen.outcome != ArenaOutcome::CAUGHT || seen.saw_catch || seen.balls_thrown > 27){
        return "a catch that does not show: " + told_as(seen);
    }
    //  The screen of the catch is not known, and waits for a button.
    ArenaGame hard{.balls_to_catch = 20, .catch_screen = HyperspaceScreen::OTHER, .calories = 1500};
    if (const ArenaVisit seen = hard.play(); seen.outcome != ArenaOutcome::CAUGHT || !seen.saw_catch || seen.balls_thrown != 20){
        return "one that is hard to catch: " + told_as(seen);
    }
    ArenaGame mission{.turns_to_bonus_ball = 3};
    if (const ArenaVisit seen = mission.play();
        seen.outcome != ArenaOutcome::CAUGHT || !seen.bonus_ball || !seen.in_city || !mission.bonus_ball_hit || mission.turns != 3
    ){
        return "the golden ball: " + told_as(seen);
    }
    ArenaGame locks{.bonus_ball_locks_on = true};
    if (const ArenaVisit seen = locks.play(); seen.outcome != ArenaOutcome::CAUGHT || !seen.in_city){
        return "a golden ball that can be locked on to: " + told_as(seen);
    }
    ArenaGame no_ball{.calories = 300};
    if (const ArenaVisit seen = no_ball.play(); seen.outcome != ArenaOutcome::CAUGHT || seen.bonus_ball || no_ball.turns > 6){
        return "no golden ball: " + told_as(seen);
    }
    //  It never was hit: balls at nothing are no catch.
    ArenaGame out_of_reach{.strength = 0, .balls_to_catch = 1000, .calories = 4000};
    if (const ArenaVisit seen = out_of_reach.play(); seen.outcome != ArenaOutcome::TIME_UP){
        return "nothing hit: " + told_as(seen);
    }
    for (const HyperspaceScreen after : {HyperspaceScreen::TRY_AGAIN, HyperspaceScreen::CITY}){
        ArenaGame slow{.strength = 1000, .rate = 10, .after_loss = after};
        const ArenaVisit seen = slow.play();
        if (seen.outcome != ArenaOutcome::CLOCK_RAN_OUT ||
            seen.try_again_shows != (after == HyperspaceScreen::TRY_AGAIN) || seen.in_city == seen.try_again_shows
        ){
            return "the clock: " + told_as(seen);
        }
    }
    ArenaGame weak{.team_lasts = 5};
    if (const ArenaVisit seen = weak.play(); seen.outcome != ArenaOutcome::LOST || !seen.try_again_shows || seen.attacks != 5){
        return "a loss: " + told_as(seen);
    }
    ArenaGame at_once{.team_lasts = 0};
    if (const ArenaVisit seen = at_once.play(); seen.outcome != ArenaOutcome::LOST || !seen.try_again_shows){
        return "a loss before the first attack: " + told_as(seen);
    }
    //  The menu without "Keep HP", as Mega Rayquaza's.
    ArenaGame two_rows{.team_lasts = 5, .after_loss = HyperspaceScreen::DIALOG, .rows_after_loss = 2};
    if (const ArenaVisit seen = two_rows.play(); seen.outcome != ArenaOutcome::LOST || !seen.try_again_shows){
        return "a loss with two rows in the menu: " + told_as(seen);
    }
    //  The dial never showed: then it may be the question at the portal, and only
    //  "no" can tell.
    ArenaGame two_rows_at_once{.team_lasts = 0, .after_loss = HyperspaceScreen::DIALOG, .rows_after_loss = 2};
    if (const ArenaVisit seen = two_rows_at_once.play(); seen.outcome != ArenaOutcome::LOST || !(seen.try_again_shows || seen.in_city)){
        return "a loss before the first attack, with two rows: " + told_as(seen);
    }
    //  Out while it still walks there, and a short film.
    for (size_t film = 0; film < 9; film++){
        ArenaGame on_the_way{
            .steps_to_it = 100, .calories = 7, .after_loss = HyperspaceScreen::DIALOG, .rows_after_loss = 2, .film_of_loss = film
        };
        if (const ArenaVisit seen = on_the_way.play(); !seen.try_again_shows || on_the_way.gave_up){
            return std::format("a loss on the way to it, after {} looks of a film: {}", film, told_as(seen));
        }
    }
    for (const size_t rows : {2, 3}){
        ArenaGame slow_menu{
            .team_lasts = 5, .after_loss = rows == 3 ? HyperspaceScreen::TRY_AGAIN : HyperspaceScreen::DIALOG,
            .rows_after_loss = rows, .film_of_loss = 12, .menu_opens_for = 3
        };
        if (const ArenaVisit seen = slow_menu.play();
            seen.outcome != ArenaOutcome::LOST || !seen.try_again_shows || slow_menu.pressed_too_early
        ){
            return std::format("a menu of {} rows that opens slowly: {}", rows, told_as(seen));
        }
    }
    ArenaGame asked{.asks_to_leave = true};
    if (const ArenaVisit seen = asked.play(); seen.outcome != ArenaOutcome::CAUGHT){
        return "the question whether to leave: " + told_as(seen);
    }
    for (const size_t rows : {2, 3}){
        ArenaGame two_forms{
            .team_lasts = 20, .after_loss = rows == 3 ? HyperspaceScreen::TRY_AGAIN : HyperspaceScreen::DIALOG,
            .rows_after_loss = rows, .film_of_loss = 4, .has_second_form = true
        };
        if (const ArenaVisit seen = two_forms.play(); seen.outcome != ArenaOutcome::LOST || !seen.try_again_shows){
            return std::format("a second form, and a menu of {} rows: {}", rows, told_as(seen));
        }
    }
    ArenaGame empty{.calories = 4000, .nobody_there = true};
    if (const ArenaVisit seen = empty.play(); seen.outcome != ArenaOutcome::NEVER_BEGAN){
        return "nobody there: " + told_as(seen);
    }
    ArenaGame black{.team_lasts = 5, .after_loss = HyperspaceScreen::OTHER};
    if (const ArenaVisit seen = black.play(); seen.outcome != ArenaOutcome::STUCK){
        return "a black screen: " + told_as(seen);
    }
    ArenaGame endless{.strength = 100000, .calories = 1e9};
    if (const ArenaVisit seen = endless.play({.time_limit = 10min}); seen.outcome != ArenaOutcome::TIME_UP){
        return "without an end: " + told_as(seen);
    }
    return true;
}

//  Paving from the camera of a player who ran `metres`. `time` moves what also
//  moves when the player stands still.
ImageRGB32 picture_of_paving(double metres, int time){
    constexpr int WIDTH = 1920;
    constexpr int HEIGHT = 1080;
    ImageRGB32 picture(WIDTH, HEIGHT);
    for (int y = 0; y < HEIGHT; y++){
        for (int x = 0; x < WIDTH; x++){
            int light = 40;
            if (y > 380){
                const double depth = 1800.0 / (y - 360);
                const double across = (x - 960) * depth / 1000;
                light = ((int)std::floor((depth + metres) / 1.5) + (int)std::floor(across / 1.5)) % 2 == 0 ? 90 : 150;
            }
            const bool player = x > 830 && x < 1090 && y > 470;
            const bool dial = x < 320 && y < 320;
            const bool sparks = (x + 7 * time) % 400 < 6 && y % 200 < 6;
            if (sparks || ((player || dial) && (x / 20 + y / 20 + time) % 2 == 0)){
                light = 255;
            }
            picture.pixel((size_t)x, (size_t)y) = (uint32_t)Color((uint8_t)light, (uint8_t)light, (uint8_t)light);
        }
    }
    return picture;
}

UnitTestResult stands_still(){
    const std::vector<uint8_t> before = coarse_view(picture_of_paving(0, 0));
    const double same_place = changed_part(before, coarse_view(picture_of_paving(0, 1)));
    const double half_a_metre = changed_part(before, coarse_view(picture_of_paving(0.5, 1)));
    if (same_place > 0.05 || half_a_metre < 0.25){
        return std::format("standing still changes {:.3f}, half a metre {:.3f}", same_place, half_a_metre);
    }
    if (changed_part(before, {}) < 1 || changed_part({}, {}) < 1 || !coarse_view(ImageRGB32(100, 50)).empty()){
        return "without a picture the player does not stand still";
    }
    return true;
}

} // namespace


void add_tests_HyperspaceSurvey(UnitTestDatabase& database){
    database.add<HyperspaceTest>("until the clock runs out", visit_until_the_clock);
    database.add<HyperspaceTest>("with a fast clock", visit_fast_clock);
    database.add<HyperspaceTest>("a battle zone, without balls", visit_battle_zone);
    database.add<HyperspaceTest>("battles that hide the dial", visit_hidden_dial);
    database.add<HyperspaceTest>("a text that is not known", visit_unknown_text);
    database.add<HyperspaceTest>("nothing around the portal", visit_nothing_there);
    database.add<HyperspaceTest>("nothing near the portal", visit_far_from_the_portal);
    database.add<HyperspaceTest>("walls", visit_walls);
    database.add<HyperspaceTest>("tasks that cannot be done", visit_impossible_tasks);
    database.add<HyperspaceTest>("a panel that counts late", visit_late_counts);
    database.add<HyperspaceTest>("no balls for a task without catches", visit_only_beat);
    database.add<HyperspaceTest>("knocked out", visit_knocked_out);
    database.add<HyperspaceTest>("the bar gets full", visit_full);
    database.add<HyperspaceTest>("all tasks done", visit_all_tasks_done);
    database.add<HyperspaceTest>("reads that fail", visit_bad_reads);
    database.add<HyperspaceTest>("nothing reads", visit_no_reads);
    database.add<HyperspaceTest>("the map does not open", visit_without_the_map);
    database.add<HyperspaceTest>("with places from the map", visit_with_places);
    database.add<HyperspaceTest>("strange ends", visit_strange_ends);
    database.add<HyperspaceTest>("the clock, with misread numbers", clock_reads);
    database.add<HyperspaceTest>("the panel, with misread rows", panel_counts);
    database.add<HyperspaceTest>("the arena of a Rogue Mega Pokemon", arena_ends);
    database.add<HyperspaceTest>("whether the picture stands still", stands_still);
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
