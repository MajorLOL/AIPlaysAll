/*  PokemonLZA - Lumiose City, for testing the pilot
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <string>
#include <utility>
#include "CommonTools/ScreenEvents/ScreenEventTypes.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerButtons.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryTypes.h"
#include "PokemonLZA_PilotLumiose.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using Kind = PlanStep::Kind;


namespace{

constexpr double STEP = 0.2;
//  The width of what the plan calls a way where the map draws none.
constexpr double BESIDE_LINE = 1.8;

double distance_to(const CityPoint& place, const CityPoint& from, const CityPoint& to){
    const double east = to.east - from.east;
    const double south = to.south - from.south;
    const double length = east * east + south * south;
    const double part = length == 0 ? 0 : std::clamp(
        ((place.east - from.east) * east + (place.south - from.south) * south) / length, 0.0, 1.0
    );
    return distance(place, {from.east + east * part, from.south + south * part});
}

} // namespace


PilotLumioseGame::PilotLumioseGame(
    const LumioseMap& city, const StoryPlan& plan, const PilotLumioseOptions& options, CancellableScope& scope
)
    : FakeStoryBackend({}, scope)
    , m_city(city)
    , m_plan(plan)
    , m_options(options)
    , m_dice(options.seed)
    , m_berries(options.berries)
    , m_donuts(options.other_donuts, "one that opens no portal")
    , m_goal_misread(options.goal_misread)
{
    for (const size_t part : plan.order()){
        const PlanPart& there = plan.parts()[part];
        const bool left_out = there.kind == PlanPart::Kind::CATCH && !there.marker && !options.catches;
        if (part >= options.begin && part < options.end && !left_out){
            m_order.push_back(part);
        }
    }
    if (options.shuffled){
        shuffle_missions();
    }
    read_part();
    m_player = options.start ? *options.start : start_place();
    m_facing = m_dice.roll(0, 359);
    m_camera = m_dice.roll(0, 359);
}

void PilotLumioseGame::shuffle_missions(){
    for (const PlanPart& part : m_plan.parts()){
        std::vector<int> missions = part.after;
        for (size_t c = missions.size(); c > 1; c--){
            std::swap(missions[c - 1], missions[(size_t)m_dice.roll(0, (int)c - 1)]);
        }
        const auto one_of_them = [&](size_t number){
            return std::find(missions.begin(), missions.end(), m_plan.parts()[number].mission) != missions.end();
        };
        //  They stand together in the order of the plan.
        const auto first = std::find_if(m_order.begin(), m_order.end(), one_of_them);
        const auto last = std::find_if_not(first, m_order.end(), one_of_them);
        std::stable_sort(first, last, [&](size_t a, size_t b){
            const auto turn = [&](size_t number){
                return std::find(missions.begin(), missions.end(), m_plan.parts()[number].mission) - missions.begin();
            };
            return turn(a) < turn(b);
        });
    }
}

bool PilotLumioseGame::over() const{
    return (nothing_left() && !m_options.goes_on_after) || m_time > m_options.limit;
}

MinimapGround PilotLumioseGame::ground(const CityPoint& place) const{
    return m_city.ground((int)std::lround(place.east), (int)std::lround(place.south));
}

void PilotLumioseGame::read_part(){
    //  The street lines stay: a gate is there after its part too.
    m_roof_lines.clear();
    m_ladders.clear();
    m_roof_ladders.clear();
    m_lifts.clear();
    m_things.clear();
    m_marker.reset();
    m_part_on_roof = false;
    m_inside = false;
    m_part_since = m_time;
    m_donut_talk = false;
    m_points = 0;
    m_without_prompt = false;
    m_reach = 2.5;
    if (m_turn >= m_order.size()){
        return;
    }
    const PlanPart& part = part_now();
    for (const LumioseMap::Ladder& ladder : m_city.ladders()){
        if (ladder.degrees){
            m_ladders.push_back({ladder.place, *ladder.degrees});
        }
    }
    m_lifts = m_city.holovators();
    for (const PlanWay& way : part.ways){
        std::optional<CityPoint> from;
        m_part_on_roof = false;
        for (size_t c = 0; c < way.size(); c++){
            const PlanStep& step = way[c];
            switch (step.kind){
            case Kind::WALK:
                m_part_on_roof = false;
                break;
            case Kind::LINE:
                (m_part_on_roof ? m_roof_lines : m_street_lines).push_back({from.value_or(step.place), step.place});
                break;
            case Kind::ROOF:
                m_roof_lines.push_back({from.value_or(step.place), step.place});
                m_part_on_roof = true;
                break;
            case Kind::CLIMB:
                m_ladders.push_back({step.place, step.degrees});
                if (m_part_on_roof){
                    m_roof_ladders.push_back(m_ladders.back());
                }
                m_part_on_roof = true;
                break;
            case Kind::LIFT:
                m_lifts.push_back(step.place);
                m_part_on_roof = true;
                break;
            case Kind::DROP:
            case Kind::GLIDE:
                //  A scaffold is no building on the map: what comes after it tells.
                m_part_on_roof = roof(step.place);
                for (size_t next = c + 1; next < way.size() && !m_part_on_roof; next++){
                    if (way[next].kind != Kind::LINE){
                        m_part_on_roof = way[next].kind == Kind::ROOF;
                        break;
                    }
                }
                if (m_part_on_roof){
                    m_roof_lines.push_back({step.place, step.place});
                }
                break;
            case Kind::PRESS:
                m_without_prompt = true;
                break;
            case Kind::HIT:
                (m_part_on_roof ? m_roof_lines : m_street_lines).push_back({from.value_or(step.place), step.place});
                if (std::none_of(m_things.begin(), m_things.end(), [&](const CityPoint& thing){ return distance(thing, step.place) < 2; })){
                    m_things.push_back(step.place);
                }
                break;
            }
            from = step.kind == Kind::CLIMB ? moved(step.place, step.degrees, 3) : step.place;
        }
    }
    m_place = part.place;
    if (!part.place){
        return;
    }
    //  Not behind the door of the part before it.
    const size_t number = (size_t)(&part - m_plan.parts().data());
    const bool in_street = part.kind == PlanPart::Kind::ARENA && number > 0 && m_plan.parts()[number - 1].place != part.place;
    if (in_street && part.ways.empty() && m_options.arenas_off > 0){
        m_place = street_near(*part.place, m_options.arenas_off);
    }
    if (const PlanPart* const shown = part_of_marker()){
        const int degrees = m_dice.roll(0, 359);
        const double metres = m_options.marker_off * m_dice.roll(0, 100) / 100;
        m_marker = moved(shown == &part ? *m_place : *shown->place, degrees, metres);
        if (shown != &part){
            //  Nothing works there yet.
            for (const PlanWay& way : shown->ways){
                for (const PlanStep& step : way){
                    std::erase_if(m_lifts, [&](const CityPoint& lift){
                        return step.kind == Kind::LIFT && distance(lift, step.place) < 6;
                    });
                }
            }
        }
    }
    if (!m_part_on_roof && solid(*m_place)){
        //  Whoever is inside: the door is where the street comes nearest.
        double nearest = 60;
        for (int down = -40; down <= 40; down++){
            for (int right = -40; right <= 40; right++){
                const CityPoint beside{m_place->east + right, m_place->south + down};
                if (!solid(beside)){
                    nearest = std::min(nearest, distance(beside, *m_place));
                }
            }
        }
        m_reach = nearest + 1.5;
    }
}

const PlanPart* PilotLumioseGame::part_of_marker(){
    const PlanPart& part = part_now();
    if (part.marker){
        return part.kind == PlanPart::Kind::POINTS ? nullptr : &part;
    }
    //  What the first part of a mission is there for may have the marker already.
    const PlanMission& mission = *m_plan.mission(part.mission);
    if (!m_options.shuffled || m_order[m_turn] != mission.begin || m_dice.chance(0.5)){
        return nullptr;
    }
    const auto begin = m_plan.parts().begin();
    const auto later = std::find_if(begin + mission.begin, begin + mission.end, [](const PlanPart& other){
        return other.marker && other.place;
    });
    return later == begin + mission.end ? nullptr : &*later;
}

CityPoint PilotLumioseGame::start_place(){
    const PlanPart& part = part_now();
    if (!part.place && part.ways.empty()){
        return {666, 881};
    }
    const CityPoint goal = part.ways.empty() ? *part.place : part.ways[0][0].place;
    //  From the nearest place in a street, over the streets.
    std::optional<CityPoint> begin;
    for (int down = -30; down <= 30; down++){
        for (int right = -30; right <= 30; right++){
            const CityPoint beside{std::round(goal.east) + right, std::round(goal.south) + down};
            if (!solid(beside) && ground(beside) != MinimapGround::BUILDING && (!begin || distance(beside, goal) < distance(*begin, goal))){
                begin = beside;
            }
        }
    }
    if (!begin){
        return goal;
    }
    constexpr int METRES = 80;
    std::map<std::pair<int, int>, int> steps;
    std::deque<std::pair<int, int>> open{{(int)begin->east, (int)begin->south}};
    steps[open.front()] = 0;
    std::vector<CityPoint> places;
    CityPoint farthest = *begin;
    while (!open.empty()){
        const std::pair<int, int> here = open.front();
        open.pop_front();
        const int metres = steps[here];
        farthest = {(double)here.first, (double)here.second};
        if (metres >= METRES){
            places.push_back(farthest);
            continue;
        }
        for (const auto& [right, down] : {std::pair(1, 0), std::pair(-1, 0), std::pair(0, 1), std::pair(0, -1)}){
            const std::pair<int, int> next{here.first + right, here.second + down};
            if (!steps.contains(next) && !solid({(double)next.first, (double)next.second})){
                steps[next] = metres + 1;
                open.push_back(next);
            }
        }
    }
    return places.empty() ? farthest : places[(size_t)m_dice.roll(0, (int)places.size() - 1)];
}

void PilotLumioseGame::part_done(){
    const PlanPart& part = part_now();
    for (const PlanRow& row : part.rows){
        m_scenes.push_back({PilotScene::TEXT, 1});
        m_scenes.push_back({PilotScene::MENU, row.of != 0 ? row.of : row.row + 2, row.row});
    }
    m_scenes.push_back({PilotScene::TEXT, 2});
    if (m_order[m_turn] + 1 == m_plan.mission(part.mission)->end && part.mission != m_options.without_card){
        m_scenes.push_back({PilotScene::COMPLETE, 1});
    }
    m_turn++;
    m_scene_start = m_time;
    m_last_press = m_time;
    m_row = 0;
    read_part();
}


bool PilotLumioseGame::roof(const CityPoint& place) const{
    const int east = (int)std::lround(place.east);
    const int south = (int)std::lround(place.south);
    const MinimapGround here = m_city.ground(east, south);
    if (here == MinimapGround::BUILDING){
        return true;
    }
    if (here == MinimapGround::LINE){
        for (int down = -1; down <= 1; down++){
            for (int right = -1; right <= 1; right++){
                if (m_city.ground(east + right, south + down) == MinimapGround::BUILDING){
                    return true;
                }
            }
        }
    }
    return std::any_of(m_roof_lines.begin(), m_roof_lines.end(), [&](const Line& line){
        return distance_to(place, line.from, line.to) <= BESIDE_LINE;
    });
}

bool PilotLumioseGame::solid(const CityPoint& place) const{
    if (std::any_of(m_things.begin(), m_things.end(), [&](const CityPoint& thing){ return distance(thing, place) < 1; })){
        return true;
    }
    if (m_on_roof){
        constexpr double WALL = 0.9;
        constexpr double BESIDE_LADDER = 5;
        return std::any_of(m_roof_ladders.begin(), m_roof_ladders.end(), [&](const Ladder& ladder){
            const CityPoint ahead = moved({0, 0}, ladder.degrees, 1);
            const auto depth = [&](const CityPoint& at){
                return (at.east - ladder.foot.east) * ahead.east + (at.south - ladder.foot.south) * ahead.south;
            };
            return depth(m_player) <= WALL && depth(place) > WALL && distance(place, ladder.foot) <= BESIDE_LADDER;
        });
    }
    const MinimapGround here = ground(place);
    if (here != MinimapGround::WATER && here != MinimapGround::OUTSIDE && here != MinimapGround::BUILDING){
        return false;
    }
    return !m_city.passage((int)std::lround(place.east), (int)std::lround(place.south)) &&
        std::none_of(m_street_lines.begin(), m_street_lines.end(), [&](const Line& line){
            return distance_to(place, line.from, line.to) <= BESIDE_LINE;
        });
}

void PilotLumioseGame::fall(){
    m_falls++;
    m_on_roof = false;
    to_street();    //  From the canal, too.
}

void PilotLumioseGame::to_street(){
    const CityPoint middle = m_player;
    for (int c = 0; c < 400 && solid(m_player); c++){
        const CityPoint beside = moved(middle, c * 45, 0.5 + c / 8);
        if (!solid(beside)){
            m_player = beside;
        }
    }
}

void PilotLumioseGame::move(double degrees, double metres, bool in_the_air){
    for (double gone = 0; gone < metres; gone += STEP){
        const CityPoint next = moved(m_player, degrees, STEP);
        if (in_the_air || !solid(next)){
            m_player = next;
        }else if (!solid({next.east, m_player.south})){
            m_player.east = next.east;
        }else if (!solid({m_player.east, next.south})){
            m_player.south = next.south;
        }
        if (!in_the_air && m_on_roof && !roof(m_player)){
            fall();
        }
    }
    if (in_the_air){
        m_on_roof = roof(m_player);
        if (!m_on_roof && solid(m_player)){
            fall();
        }
    }
}


const PilotLumioseGame::Ladder* PilotLumioseGame::ladder_here() const{
    const auto at = [&](const Ladder& ladder){
        return distance(m_player, ladder.foot) < 1.5 && std::abs(std::remainder(m_facing - ladder.degrees, 360.0)) < 60;
    };
    if (m_platform){
        return at(*m_platform) ? &*m_platform : nullptr;
    }
    for (const Ladder& ladder : m_ladders){
        if (at(ladder)){
            return &ladder;
        }
    }
    return nullptr;
}

const CityPoint* PilotLumioseGame::lift_here() const{
    for (const CityPoint& lift : m_lifts){
        if (!m_on_roof && distance(m_player, lift) < 2){
            return &lift;
        }
    }
    return nullptr;
}

bool PilotLumioseGame::at_part() const{
    if (m_turn >= m_order.size()){
        return false;
    }
    const PlanPart& part = part_now();
    const bool there = part.kind == PlanPart::Kind::TALK || part.kind == PlanPart::Kind::ARENA ||
        (part.kind == PlanPart::Kind::DONUTS && m_donut_talk) ||
        (part.kind == PlanPart::Kind::CATCH && (!part.wild || (part.marker && !m_inside)));
    return there && m_place && m_on_roof == m_part_on_roof && distance(m_player, *m_place) < m_reach;
}


void PilotLumioseGame::time_passes(Milliseconds duration){
    m_time += duration;
    if (m_lift_until && m_time >= *m_lift_until){
        m_lift_until.reset();
        //  To the edge of the roof beside it.
        for (int c = 0; c < 30 * 16; c++){
            const CityPoint beside = moved(m_lift, (c % 16) * 22.5, 1 + 0.5 * (c / 16));
            if (roof(beside) && roof(moved(beside, bearing(m_lift, beside), 1))){
                m_player = moved(beside, bearing(m_lift, beside), 1);
                m_on_roof = true;
                break;
            }
        }
    }
    //  The nights of the Royale are in other tests.
    constexpr Milliseconds POINTS_TAKE = std::chrono::minutes(4);
    if (m_scenes.empty() && !over() && !nothing_left() && part_now().kind == PlanPart::Kind::POINTS && m_time - m_part_since > POINTS_TAKE){
        part_done();
    }
    if (m_scenes.empty()){
        return;
    }
    const PilotScene& scene = m_scenes.front();
    if (scene.kind == PilotScene::FADE && m_time - m_scene_start >= Milliseconds(100) * scene.count){
        m_scenes.pop_front();
    }
}

void PilotLumioseGame::press(Button button, Milliseconds hold, Milliseconds release){
    if (button == BUTTON_L){
        m_camera = m_climb ? m_climb->ladder.degrees : m_facing;
    }
    if (!m_scenes.empty()){
        PilotScene& scene = m_scenes.front();
        const bool goes_on = button == BUTTON_A || button == BUTTON_B;
        bool next = false;
        switch (scene.kind){
        case PilotScene::TEXT:
            next = goes_on && --scene.count <= 0;
            break;
        case PilotScene::COMPLETE:
            next = button == BUTTON_A && --scene.count <= 0;
            break;
        case PilotScene::LIST:{
            //  The donut, and then yes: DOWN goes to "no".
            constexpr int CHOOSE_AND_YES = 2;
            const bool fits = m_donuts[(size_t)m_row] == donut_wanted();
            if (button == BUTTON_B || (button == BUTTON_A && !fits && m_options.list_closes)){
                m_scenes.clear();
                m_hyperspace = false;
                m_row = 0;
            }else if (button == BUTTON_A && fits){
                next = --scene.count <= 0;
            }else if (button == BUTTON_DOWN && scene.count < CHOOSE_AND_YES){
                scene.count = CHOOSE_AND_YES;
            }else if (button == BUTTON_DOWN){
                m_row = (m_row + 1) % (int)m_donuts.size();
            }
            break;
        }
        case PilotScene::MENU:
            if (button == BUTTON_DOWN || button == BUTTON_UP){
                m_row = (m_row + (button == BUTTON_DOWN ? 1 : scene.count - 1)) % scene.count;
            }else if (goes_on){
                next = button == BUTTON_A && m_row == scene.right;
                m_row = 0;
            }
            break;
        default:
            break;
        }
        if (goes_on){
            m_last_press = m_time;
        }
        if (next){
            m_scenes.pop_front();
            m_scene_start = m_time;
            m_row = 0;
        }
    }else if (button == BUTTON_A && !m_climb && !m_lift_until && !m_hyperspace && !over()){
        if (at_part() && part_now().wild){
            m_inside = true;
            m_scenes.push_back({PilotScene::TEXT, 1});
        }else if (at_part() && part_now().kind == PlanPart::Kind::CATCH){
            m_with_legend = true;
            m_scenes.push_back({PilotScene::TEXT, 1});
            m_scenes.push_back({PilotScene::BATTLE, 5});
        }else if (at_part() && part_now().kind == PlanPart::Kind::ARENA){
            into_portal();
        }else if (at_part()){
            part_done();
        }else if (distortion_here() != nullptr){
            into_portal();
        }else if (const Ladder* const ladder = ladder_here()){
            m_climb = Climb{.ladder = *ladder};
            m_player = ladder->foot;
            m_facing = ladder->degrees;
            m_camera = ladder->degrees;
        }else if (const CityPoint* const lift = lift_here()){
            m_lift = *lift;
            m_lift_until = m_time + Milliseconds(6000);
        }
    }
    time_passes(hold + release);
    FakeStoryBackend::press(button, hold, release);
}

void PilotLumioseGame::wait(Milliseconds duration){
    time_passes(duration);
    FakeStoryBackend::wait(duration);
}

void PilotLumioseGame::stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace pace){
    constexpr double RUN_SPEEDUP = 1.65;
    constexpr double RUN_SPEED = 7.5;
    constexpr double LADDER_SECONDS = 4;
    const bool running = pace == Pokemon::StoryPace::RUN;
    const double seconds = (double)duration.count() / 1000 / (running ? RUN_SPEEDUP : 1);
    if (m_climb){
        const double turn = std::abs(std::remainder(degrees, 360.0));
        m_climb->seconds += turn < 60 ? seconds : turn > 120 ? -seconds : 0;
        if (m_climb->seconds < 0){
            m_climb.reset();
        }else if (m_climb->seconds >= LADDER_SECONDS){
            const Ladder& ladder = m_climb->ladder;
            const bool platform = m_options.scaffolds && !ladder.from_platform;
            m_player = moved(ladder.foot, ladder.degrees, platform ? 1.6 : 3.2);
            m_platform.reset();
            if (platform){
                m_platform = Ladder{moved(m_player, ladder.degrees + 90, 2), ladder.degrees, /*from_platform=*/true};
            }
            m_climb.reset();
            m_on_roof = true;
            if (!roof(m_player)){
                fall();
            }
        }
    }else if (m_scenes.empty() && m_inside){
        if (m_dice.chance(0.05)){
            m_scenes.push_back({PilotScene::BATTLE, 3});
        }
    }else if (m_scenes.empty() && !m_lift_until && !m_hyperspace){
        m_facing = std::fmod(m_camera + degrees + 720, 360);
        double metres = seconds * RUN_SPEED / (running ? 1 : RUN_SPEEDUP);
        if (m_platform){
            //  Only along the wall, up to a railing on both sides.
            const double along = std::sin((m_facing - m_platform->degrees) * std::numbers::pi / 180) * metres;
            const CityPoint next = moved(m_player, m_platform->degrees + 90, along);
            metres = 0;
            if (distance(next, m_platform->foot) <= 4){
                m_player = next;
            }
        }
        move(m_facing, metres, /*in_the_air=*/false);
        if (m_dice.chance(m_options.wild)){
            m_scenes.push_back({PilotScene::BATTLE, 3});
        }
        m_camera = std::fmod(m_camera + std::remainder(m_facing - m_camera, 360.0) * 0.1 + 720, 360);
    }
    time_passes(Milliseconds((int64_t)(seconds * 1000)) + release);
    FakeStoryBackend::stick(degrees, duration, release, pace);
}

void PilotLumioseGame::glide(double degrees, Milliseconds duration){
    if (m_scenes.empty() && !m_climb && !m_lift_until){
        m_facing = std::fmod(m_camera + degrees + 720, 360);
        //  Up to the edge the player runs, and then flies as far as it takes.
        constexpr double SPEED = 6.5;
        move(m_facing, SPEED * (double)duration.count() / 1000, /*in_the_air=*/m_on_roof);
    }
    time_passes(duration);
}

void PilotLumioseGame::strike(){
    time_passes(Milliseconds(12000));
    std::erase_if(m_things, [&](const CityPoint& thing){
        return distance(thing, m_player) < 6 && std::abs(std::remainder(bearing(m_player, thing) - m_facing, 360.0)) < 45;
    });
}

bool PilotLumioseGame::attack(){
    time_passes(Milliseconds(1000));
    if (m_scenes.empty() && !m_climb && !m_lift_until && !over() && !nothing_left()){
        const PlanPart& part = part_now();
        constexpr double LOCKS_ON = 8;
        m_with_part = part.kind == PlanPart::Kind::BEAT &&
            m_on_roof == m_part_on_roof && distance(m_player, *part.place) < LOCKS_ON;
        if (m_with_part){
            m_scenes.push_back({PilotScene::BATTLE, 5});
        }
        return m_with_part;
    }
    if (m_scenes.empty() || m_scenes.front().kind != PilotScene::BATTLE){
        return false;
    }
    if (--m_scenes.front().count <= 0){
        m_scenes.pop_front();
        m_with_legend = false;
        if (std::exchange(m_with_part, false)){
            part_done();
        }
    }
    return true;
}

CatchEnd PilotLumioseGame::catch_pokemon(bool wild){
    time_passes(std::chrono::minutes(2));
    if (over() || nothing_left()){
        return wild ? CatchEnd::MISSED : CatchEnd::NEVER_BEGAN;
    }
    if (!wild){
        //  In a battle with something else, or with nobody.
        if (!m_with_legend && !at_part()){
            return m_scenes.empty() ? CatchEnd::NEVER_BEGAN : CatchEnd::MISSED;
        }
        m_with_legend = false;
        m_scenes.clear();
        if (m_losses < m_options.losses){
            //  The picture does not always tell a loss.
            constexpr CatchEnd LOOKS_LIKE[] = {CatchEnd::LOST, CatchEnd::CAUGHT, CatchEnd::MISSED};
            fly_to_center();
            return LOOKS_LIKE[m_losses++ % std::size(LOOKS_LIKE)];
        }
        if (m_options.balls){
            part_done();
        }
        return CatchEnd::CAUGHT;
    }
    const PlanPart& part = part_now();
    if (!part.wild || m_inside != part.marker || m_on_roof != m_part_on_roof || distance(m_player, *part.place) > m_reach + 6){
        return CatchEnd::MISSED;
    }
    m_scenes.clear();
    if (part.marker && m_false_catches < m_options.false_catches){
        m_false_catches++;
        return CatchEnd::CAUGHT;
    }
    part_done();
    return CatchEnd::CAUGHT;
}

bool PilotLumioseGame::fly_to_center(){
    time_passes(Milliseconds(8000));
    if (!m_scenes.empty() || m_climb || m_lift_until){
        return false;
    }
    const LumioseMap::FlyPoint* nearest = nullptr;
    for (const LumioseMap::FlyPoint& point : m_city.fly_points()){
        if (point.pokemon_center && (!nearest || distance(point.place, m_player) < distance(nearest->place, m_player))){
            nearest = &point;
        }
    }
    m_on_roof = false;
    m_inside = false;
    m_platform.reset();
    m_player = nearest->place;
    to_street();
    return true;
}

bool PilotLumioseGame::fly_to_battle_zone(){
    time_passes(Milliseconds(8000));
    if (over() || nothing_left() || part_now().kind != PlanPart::Kind::POINTS){
        return false;
    }
    time_passes(std::chrono::minutes(5));
    part_done();
    return true;
}


ScreenObservation PilotLumioseGame::observe(){
    time_passes(Milliseconds(60));
    ScreenObservation look;
    look.when = WallClock(m_time);
    if (m_scenes.empty()){
        if (over()){
            look.events.set(ScreenEvent::SWITCH_HOME_MENU, true);
        }else if (!m_lift_until){
            look.events.set(ScreenEvent::PLAYER_CAN_MOVE, true);
            look.events.set(ScreenEvent::INTERACT_PROMPT, !m_climb && !m_hyperspace && (
                (at_part() && !m_without_prompt) || ladder_here() || lift_here() || distortion_here()
            ));
        }
        return look;
    }
    const PilotScene& scene = m_scenes.front();
    switch (scene.kind){
    case PilotScene::TEXT:
        look.events.set(ScreenEvent::DIALOG_BOX, true);
        if (m_time - m_last_press >= Milliseconds(400)){
            look.readings[std::string(ADVANCE_ARROW_READING)] = 1;
        }
        break;
    case PilotScene::MENU:
        look.events.set(ScreenEvent::DIALOG_BOX, true);
        look.events.set(ScreenEvent::CHOICE_BOX, true);
        look.readings[std::string(CHOICE_ROWS_READING)] = scene.count;
        look.readings[std::string(CHOICE_SELECTED_READING)] = m_row;
        break;
    case PilotScene::COMPLETE:
        look.readings[std::string(MISSION_COMPLETE_READING)] = 1;
        break;
    case PilotScene::BATTLE:
        look.events.set(ScreenEvent::PLAYER_CAN_MOVE, true);
        look.events.set(ScreenEvent::BATTLE_STARTED, true);
        break;
    default:
        break;
    }
    return look;
}

std::optional<MinimapView> PilotLumioseGame::minimap(){
    if ((!m_scenes.empty() && m_scenes.front().kind != PilotScene::BATTLE) || m_lift_until || m_inside || m_hyperspace || over()){
        return std::nullopt;
    }
    std::optional<MinimapView> view(std::in_place);
    view->night = night();
    const int east = (int)std::lround(m_player.east);
    const int south = (int)std::lround(m_player.south);
    for (int down = -MinimapView::RADIUS; down <= MinimapView::RADIUS; down++){
        for (int right = -MinimapView::RADIUS; right <= MinimapView::RADIUS; right++){
            const double radius = std::hypot(right, down);
            MinimapGround here = MinimapGround::UNKNOWN;
            if (radius <= MinimapView::RADIUS && radius >= 9 && !m_dice.chance(0.03)){
                here = m_city.ground(east + right, south + down);
            }
            view->ground[(size_t)(down + MinimapView::RADIUS) * MinimapView::SIDE + (size_t)(right + MinimapView::RADIUS)] = here;
        }
    }
    view->player = m_facing;
    if (m_dice.chance(m_options.camera_reads)){
        view->camera = std::fmod(m_camera + m_dice.roll(-3, 3) + 360, 360);
    }
    if (m_marker){
        const double metres = distance(m_player, *m_marker);
        MinimapMission mission;
        mission.on_map = metres < 59;
        const double scale = mission.on_map ? 1 : 59.75 / metres;
        mission.east = std::round((m_marker->east - m_player.east) * scale * 2) / 2;
        mission.south = std::round((m_marker->south - m_player.south) * scale * 2) / 2;
        view->mission = mission;
    }
    return view;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
