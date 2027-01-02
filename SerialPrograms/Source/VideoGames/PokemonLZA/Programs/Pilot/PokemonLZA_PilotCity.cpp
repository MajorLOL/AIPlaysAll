/*  PokemonLZA - A made-up city, for the pilot's tests
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cmath>
#include <deque>
#include <string>
#include <utility>
#include "CommonTools/ScreenEvents/ScreenEventTypes.h"
#include "VideoGames/PokemonLZA/Programs/AutoStory/PokemonLZA_AutoStoryTypes.h"
#include "PokemonLZA_PilotCity.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


PilotCity::PilotCity(uint32_t seed, double clutter, int zones)
    : m_ground((size_t)SIDE * SIDE, MinimapGround::BUILDING)
    , m_hidden((size_t)SIDE * SIDE, false)
{
    PilotDice dice(seed);

    //  Avenues across the whole city, 50 to 90 metres apart.
    std::vector<int> avenues_east;
    std::vector<int> avenues_south;
    for (int at = dice.roll(15, 30); at < SIDE - 30; at += dice.roll(50, 90)){
        avenues_east.push_back(at);
        fill(at, 10, dice.roll(8, 15), SIDE - 20, MinimapGround::STREET);
    }
    for (int at = dice.roll(15, 30); at < SIDE - 30; at += dice.roll(50, 90)){
        avenues_south.push_back(at);
        fill(10, at, SIDE - 20, dice.roll(8, 15), MinimapGround::STREET);
    }
    //  Avenues that are built over: detours and dead ends.
    for (int c = 0; c < 14; c++){
        if (dice.chance(0.5)){
            fill(avenues_east[(size_t)dice.roll(0, (int)avenues_east.size() - 1)], dice.roll(20, SIDE - 60), 18, dice.roll(8, 25), MinimapGround::BUILDING);
        }else{
            fill(dice.roll(20, SIDE - 60), avenues_south[(size_t)dice.roll(0, (int)avenues_south.size() - 1)], dice.roll(8, 25), 18, MinimapGround::BUILDING);
        }
    }
    //  Lanes and courtyards.
    for (int c = 0; c < 60; c++){
        const bool across = dice.chance(0.5);
        const int length = dice.roll(20, 80);
        const int width = dice.roll(3, 6);
        fill(dice.roll(12, SIDE - 100), dice.roll(12, SIDE - 100), across ? length : width, across ? width : length, MinimapGround::STREET);
    }
    //  Parks and squares.
    for (int c = 0; c < 10; c++){
        fill(dice.roll(12, SIDE - 80), dice.roll(12, SIDE - 80), dice.roll(15, 45), dice.roll(15, 45), dice.chance(0.6) ? MinimapGround::GRASS : MinimapGround::STREET);
    }
    //  Ponds.
    for (int c = 0; c < 5; c++){
        fill(dice.roll(12, SIDE - 60), dice.roll(12, SIDE - 60), dice.roll(6, 14), dice.roll(6, 14), MinimapGround::WATER);
    }

    //  Cars, stalls, lampposts, and hedges as long as a truck.
    const int things = (int)(clutter * 900);
    for (int c = 0; c < things; c++){
        const int left = dice.roll(10, SIDE - 30);
        const int top = dice.roll(10, SIDE - 30);
        if (dice.chance(0.2)){
            const bool across = dice.chance(0.5);
            hide(left, top, across ? dice.roll(5, 12) : 1, across ? 1 : dice.roll(5, 12));
        }else{
            hide(left, top, dice.roll(1, 3), dice.roll(1, 3));
        }
    }

    fill_closed_squares();

    for (int c = 0; c < zones; c++){
        add_zone(m_ground, m_gates, dice, dice.roll(60, 90), MinimapGround::ZONE);
    }
    m_ground_at_night = m_ground;
    m_gates_at_night = m_gates;
    add_zone(m_ground_at_night, m_gates_at_night, dice, 130, MinimapGround::BATTLE);
}

void PilotCity::add_zone(std::vector<MinimapGround>& ground, std::vector<CityPoint>& gates, PilotDice& dice, int size, MinimapGround inside){
    const auto open = [&](int east, int south){
        const MinimapGround here = ground[index(east, south)];
        return (here == MinimapGround::STREET || here == MinimapGround::GRASS) && !m_hidden[index(east, south)];
    };
    //  Where it has two gates or more on streets.
    for (int c = 0; c < 200; c++){
        const int left = dice.roll(20, SIDE - size - 20);
        const int top = dice.roll(20, SIDE - size - 20);
        std::vector<CityPoint> here;
        bool overlaps = false;
        for (int south = top - 6; south <= top + size + 6 && !overlaps; south++){
            for (int east = left - 6; east <= left + size + 6 && !overlaps; east++){
                const MinimapGround known = ground[index(east, south)];
                overlaps = known == MinimapGround::FENCE || known == MinimapGround::ZONE;
            }
        }
        if (overlaps){
            continue;
        }
        const auto add_gate = [&](int east, int south, bool across){
            //  Room to stand on both sides.
            for (int away = -5; away <= 5; away++){
                for (int beside = -2; beside <= 2; beside++){
                    if (!open(across ? east + away : east + beside, across ? south + beside : south + away)){
                        return;
                    }
                }
            }
            const CityPoint gate{(double)east, (double)south};
            if (std::all_of(here.begin(), here.end(), [&](const CityPoint& other){ return distance(other, gate) > 35; })){
                here.push_back(gate);
            }
        };
        for (int at = 6; at < size - 6; at++){
            add_gate(left + at, top, false);
            add_gate(left + at, top + size, false);
            add_gate(left, top + at, true);
            add_gate(left + size, top + at, true);
        }
        if (here.size() < 2){
            continue;
        }
        for (int south = top; south <= top + size; south++){
            for (int east = left; east <= left + size; east++){
                MinimapGround& known = ground[index(east, south)];
                if (known != MinimapGround::STREET && known != MinimapGround::GRASS){
                    continue;
                }
                const bool border = south == top || south == top + size || east == left || east == left + size;
                known = border ? MinimapGround::FENCE : inside;
            }
        }
        gates.insert(gates.end(), here.begin(), here.end());
        return;
    }
}

CityPoint PilotCity::at_battle_zone() const{
    if (m_gates_at_night.size() == m_gates.size()){
        return {-1, -1};
    }
    const CityPoint& gate = m_gates_at_night[m_gates.size()];
    for (double degrees : {0, 90, 180, 270}){
        const CityPoint place = moved(gate, degrees, 4);
        const MinimapGround here = m_ground_at_night[index((int)place.east, (int)place.south)];
        if (here == MinimapGround::STREET || here == MinimapGround::GRASS){
            return place;
        }
    }
    return {-1, -1};
}

std::optional<CityPoint> PilotCity::through_gate(const CityPoint& player) const{
    for (const CityPoint& gate : gates()){
        if (distance(gate, player) > 3){
            continue;
        }
        const bool across = ground((int)gate.east, (int)gate.south + 1) == MinimapGround::FENCE;
        CityPoint place = gate;
        if (across){
            place.east += player.east < gate.east ? 3 : -3;
        }else{
            place.south += player.south < gate.south ? 3 : -3;
        }
        return place;
    }
    return std::nullopt;
}

void PilotCity::fill(int left, int top, int width, int height, MinimapGround ground){
    for (int south = std::max(top, 0); south < std::min(top + height, SIDE); south++){
        for (int east = std::max(left, 0); east < std::min(left + width, SIDE); east++){
            m_ground[(size_t)south * SIDE + (size_t)east] = ground;
        }
    }
}

void PilotCity::hide(int left, int top, int width, int height){
    for (int south = top; south < std::min(top + height, SIDE); south++){
        for (int east = left; east < std::min(left + width, SIDE); east++){
            m_hidden[(size_t)south * SIDE + (size_t)east] = true;
        }
    }
}

void PilotCity::fill_closed_squares(){
    const auto free = [&](size_t cell){
        return m_ground[cell] == MinimapGround::STREET || m_ground[cell] == MinimapGround::GRASS;
    };
    //  The largest part of the city stays.
    std::vector<int> parts((size_t)SIDE * SIDE, 0);
    int last_part = 0;
    int largest_part = 0;
    size_t largest = 0;
    for (size_t start = 0; start < parts.size(); start++){
        if (parts[start] != 0 || !free(start)){
            continue;
        }
        parts[start] = ++last_part;
        std::deque<size_t> open{start};
        size_t cells = 0;
        while (!open.empty()){
            const size_t here = open.front();
            open.pop_front();
            cells++;
            //  Nothing is filled up to the edge of the city.
            for (const size_t next : {here - 1, here + 1, here - SIDE, here + SIDE}){
                if (next < parts.size() && parts[next] == 0 && free(next)){
                    parts[next] = last_part;
                    open.push_back(next);
                }
            }
        }
        if (cells > largest){
            largest = cells;
            largest_part = last_part;
        }
    }
    for (size_t cell = 0; cell < parts.size(); cell++){
        if (parts[cell] != 0 && parts[cell] != largest_part){
            m_ground[cell] = MinimapGround::BUILDING;
        }
    }
}

MinimapGround PilotCity::ground(int east, int south) const{
    if (east < 0 || east >= SIDE || south < 0 || south >= SIDE){
        return MinimapGround::OUTSIDE;
    }
    return (m_night ? m_ground_at_night : m_ground)[index(east, south)];
}

bool PilotCity::solid(double east, double south) const{
    const int x = (int)std::lround(east);
    const int y = (int)std::lround(south);
    switch (ground(x, y)){
    case MinimapGround::STREET:
    case MinimapGround::GRASS:
    case MinimapGround::ZONE:
    case MinimapGround::BATTLE:
        return m_hidden[(size_t)y * SIDE + (size_t)x];
    default:
        return true;
    }
}

CityPoint PilotCity::open_place(PilotDice& dice) const{
    while (true){
        const int east = dice.roll(12, SIDE - 12);
        const int south = dice.roll(12, SIDE - 12);
        bool open = true;
        for (int down = -2; down <= 2 && open; down++){
            for (int right = -2; right <= 2 && open; right++){
                open = !solid(east + right, south + down);
            }
        }
        if (open){
            return {(double)east, (double)south};
        }
    }
}

CityPoint PilotCity::reachable_place(PilotDice& dice, const CityPoint& from, int least) const{
    //  A flood of the city, with a metre free on every side of the player.
    std::vector<int> steps((size_t)SIDE * SIDE, -1);
    std::deque<std::pair<int, int>> open;
    const auto free = [&](int east, int south){
        return !solid(east, south) && !solid(east + 1, south) && !solid(east - 1, south) && !solid(east, south + 1) && !solid(east, south - 1);
    };
    open.emplace_back((int)std::lround(from.east), (int)std::lround(from.south));
    steps[(size_t)open.front().second * SIDE + (size_t)open.front().first] = 0;
    std::vector<CityPoint> places;
    while (!open.empty()){
        const auto [east, south] = open.front();
        open.pop_front();
        const int here = steps[(size_t)south * SIDE + (size_t)east];
        if (here >= least){
            places.push_back({(double)east, (double)south});
        }
        for (const auto& [right, down] : {std::pair(1, 0), std::pair(-1, 0), std::pair(0, 1), std::pair(0, -1)}){
            const int x = east + right;
            const int y = south + down;
            if (x < 1 || x >= SIDE - 1 || y < 1 || y >= SIDE - 1 || steps[(size_t)y * SIDE + (size_t)x] >= 0 || !free(x, y)){
                continue;
            }
            steps[(size_t)y * SIDE + (size_t)x] = here + 1;
            open.emplace_back(x, y);
        }
        if (const std::optional<CityPoint> beyond = through_gate({(double)east, (double)south})){
            const int x = (int)beyond->east;
            const int y = (int)beyond->south;
            if (steps[index(x, y)] < 0 && free(x, y)){
                steps[index(x, y)] = here + 1;
                open.emplace_back(x, y);
            }
        }
    }
    return places.empty() ? from : places[(size_t)dice.roll(0, (int)places.size() - 1)];
}


PilotCityGame::PilotCityGame(const PilotCityOptions& options, CancellableScope& scope)
    : FakeStoryBackend({}, scope)
    , m_options(options)
    , m_dice(options.seed + 1000)
    , m_city(options.seed, options.clutter, options.zones)
{
    //  A start in a closed courtyard is no test.
    do{
        m_player = m_city.open_place(m_dice);
        m_mission = m_city.reachable_place(m_dice, m_player, m_options.far);
    }while (m_mission == m_player);
    m_facing = m_dice.roll(0, 359);
    m_camera = m_dice.roll(0, 359);
}

bool PilotCityGame::night() const{
    return !m_options.always_day && m_time % std::chrono::minutes(24) >= std::chrono::minutes(16);
}

bool PilotCityGame::at_gate() const{
    return m_scenes.empty() && m_city.through_gate(m_player);
}

bool PilotCityGame::fly_to_battle_zone(){
    time_passes(Milliseconds(8000));
    const CityPoint place = m_city.at_battle_zone();
    if (!m_scenes.empty() || !night() || place.east < 0){
        return false;
    }
    m_player = place;
    return true;
}

bool PilotCityGame::at_mission() const{
    return !m_options.out_of_reach && m_ticket == 0 && m_done < m_options.missions && m_scenes.empty() && distance(m_player, m_mission) < 2.5;
}

bool PilotCityGame::at_seller() const{
    return m_options.seller && m_scenes.empty() && m_done < m_options.missions && !at_mission() && distance(m_player, m_mission) < 6;
}

bool PilotCityGame::fly_to_center(){
    time_passes(Milliseconds(8000));
    if (!m_scenes.empty()){
        return false;
    }
    m_player = m_city.reachable_place(m_dice, m_player, 30);
    return true;
}

bool PilotCityGame::at_talker() const{
    return !m_scenes.empty() && m_scenes.front().kind == PilotScene::ROOM && distance(m_in_room, m_talker) < 1.8;
}

bool PilotCityGame::at_other_guest() const{
    return m_options.seller && !m_scenes.empty() && m_scenes.front().kind == PilotScene::ROOM && !at_talker() && distance(m_in_room, m_other_guest) < 1.8;
}

void PilotCityGame::start_scene(){
    m_scene_start = m_time;
    m_last_press = m_time;
    m_row = 0;
    if (m_scenes.empty()){
        return;
    }
    if (m_scenes.front().kind == PilotScene::ROOM && !m_room_open){
        m_room_open = true;
        m_in_room = {0, 0};
        m_talker = {(double)m_dice.roll(-6, 6), -(double)m_scenes.front().count};
        m_other_guest = {m_talker.east * 0.6, m_talker.south * 0.6};
    }
    if (m_scenes.front().kind == PilotScene::LOSE_GUIDE){
        m_guided = false;
        next_scene();
    }else if (m_scenes.front().kind == PilotScene::TICKET){
        m_ticket = m_scenes.front().count;
        next_scene();
    }
}

void PilotCityGame::next_scene(){
    if (m_scenes.front().kind == PilotScene::ROOM){
        m_longest_room = std::max(m_longest_room, m_time - m_scene_start);
    }
    m_scenes.pop_front();
    m_selling = m_selling && !m_scenes.empty();
    start_scene();
}

void PilotCityGame::time_passes(Milliseconds duration){
    m_time += duration;
    if (night() != m_was_night){
        m_was_night = night();
        m_city.set_night(m_was_night);
        //  The border may come up where the player stands.
        if (m_scenes.empty() && m_city.solid(m_player.east, m_player.south)){
            if (const std::optional<CityPoint> beyond = m_city.through_gate(m_player)){
                m_player = *beyond;
            }else{
                for (int c = 0; c < 64 && m_city.solid(m_player.east, m_player.south); c++){
                    const CityPoint beside = moved(m_player, c * 45, 1.5 + c / 8);
                    if (!m_city.solid(beside.east, beside.south)){
                        m_player = beside;
                    }
                }
            }
        }
    }
    if (m_scenes.empty()){
        return;
    }
    const PilotScene& scene = m_scenes.front();
    const Milliseconds shown = m_time - m_scene_start;
    if ((scene.kind == PilotScene::FILM && shown >= Milliseconds(1000) * scene.count) || (scene.kind == PilotScene::FADE && shown >= Milliseconds(100) * scene.count)){
        next_scene();
    }else if (scene.kind == PilotScene::BATTLE && scene.right > 0 && shown >= Milliseconds(1000) * scene.right){
        //  Lost: "Restart battle / Continue with previous progress / Give up".
        m_lost++;
        const PilotScene again = scene;
        m_scenes.pop_front();
        m_scenes.push_front(again);
        m_scenes.push_front({PilotScene::MENU, 3, 1});
        m_scenes.push_front({PilotScene::FADE, 15});
        start_scene();
    }
}

bool PilotCityGame::attack(){
    time_passes(Milliseconds(1000));
    if (m_scenes.empty() || m_scenes.front().kind != PilotScene::BATTLE || m_dice.chance(0.2)){
        return false;
    }
    if (--m_scenes.front().count <= 0){
        if (m_ticket_battle){
            m_ticket_battle = false;
            m_ticket = std::max(m_ticket - 1, 0);
        }
        next_scene();
    }
    return true;
}

void PilotCityGame::press(Button button, Milliseconds hold, Milliseconds release){
    if (button == BUTTON_L){
        m_camera = m_facing;
    }
    const bool goes_on = button == BUTTON_A || button == BUTTON_B;
    if (m_scenes.empty()){
        if (button == BUTTON_A && at_mission()){
            const std::vector<std::vector<PilotScene>>& scenes = m_options.scenes;
            const std::vector<PilotScene> here = scenes.empty()
                ? std::vector<PilotScene>{{PilotScene::TEXT, 3}}
                : scenes[std::min(m_done, scenes.size() - 1)];
            m_scenes.assign(here.begin(), here.end());
            m_done++;
            m_mission = m_city.reachable_place(m_dice, m_player, m_options.far);
            start_scene();
        }else if (button == BUTTON_A && at_seller()){
            m_selling = true;
            m_scenes = {{PilotScene::TEXT, 1}, {PilotScene::MENU, 3, 2}, {PilotScene::TEXT, 1}};
            start_scene();
        }else if (button == BUTTON_A && at_gate()){
            m_player = *m_city.through_gate(m_player);
            m_scenes.push_back({PilotScene::FADE, 8});
            start_scene();
        }
    }else{
        PilotScene& scene = m_scenes.front();
        switch (scene.kind){
        case PilotScene::TEXT:
        case PilotScene::CARD:
        case PilotScene::COMPLETE:
            if (scene.kind == PilotScene::TEXT ? goes_on : button == BUTTON_A){
                m_last_press = m_time;
                if (--scene.count <= 0){
                    next_scene();
                }
            }
            break;
        case PilotScene::MENU:
            if (button == BUTTON_DOWN || button == BUTTON_UP){
                m_row = (m_row + (button == BUTTON_DOWN ? 1 : scene.count - 1)) % scene.count;
            }else if (goes_on){
                if (button == BUTTON_B){
                    m_row = scene.count - 1;
                }
                if (m_row != scene.right){
                    const bool shop = m_selling && m_row == 1;
                    m_scenes.push_front({shop ? PilotScene::SHOP : PilotScene::TEXT, 1});
                    start_scene();
                }else{
                    next_scene();
                }
            }
            break;
        case PilotScene::FILM:
            if (button == BUTTON_PLUS && hold >= Milliseconds(1500)){
                next_scene();
            }
            break;
        case PilotScene::ROOM:
            if (button == BUTTON_A && at_talker()){
                m_room_open = false;
                next_scene();
            }else if (button == BUTTON_A && at_other_guest()){
                m_guest_talks++;
                m_scenes.push_front({PilotScene::TEXT, 4});
                start_scene();
            }
            break;
        case PilotScene::SHOP:
            m_bought += button == BUTTON_A;
            if (button == BUTTON_B){
                next_scene();
            }
            break;
        case PilotScene::LIST:
        case PilotScene::FADE:
        case PilotScene::BATTLE:
        case PilotScene::LOSE_GUIDE:
        case PilotScene::TICKET:
            break;
        }
    }
    time_passes(hold + release);
    FakeStoryBackend::press(button, hold, release);
}

void PilotCityGame::wait(Milliseconds duration){
    time_passes(duration);
    FakeStoryBackend::wait(duration);
}

void PilotCityGame::stick(double degrees, Milliseconds duration, Milliseconds release, Pokemon::StoryPace pace){
    constexpr double RUN_SPEEDUP = 1.65;
    const bool running = pace == Pokemon::StoryPace::RUN;
    const double seconds = (double)duration.count() / 1000 / (running ? RUN_SPEEDUP : 1);
    const double speed = m_options.speed / (running ? 1 : RUN_SPEEDUP);
    m_facing = std::fmod(m_camera + degrees + 720, 360);
    constexpr double STEP = 0.2;
    bool camera_follows = true;
    if (m_scenes.empty()){
        for (double gone = 0; gone < seconds * speed; gone += STEP){
            const CityPoint next = moved(m_player, m_facing, STEP);
            if (!m_city.solid(next.east, next.south)){
                m_player = next;
            }else if (!m_city.solid(next.east, m_player.south)){
                m_player.east = next.east;      //  Along the wall.
            }else if (!m_city.solid(m_player.east, next.south)){
                m_player.south = next.south;
            }
        }
        if (m_dice.chance(m_options.wild)){
            m_scenes.push_back({PilotScene::BATTLE, 3});
            start_scene();
        }else if (m_city.ground((int)std::lround(m_player.east), (int)std::lround(m_player.south)) == MinimapGround::BATTLE && m_dice.chance(0.04)){
            m_ticket_battle = true;
            m_scenes.push_back({PilotScene::BATTLE, 6});
            m_scenes.push_back({PilotScene::TEXT, 2});
            start_scene();
        }
    }else if (m_scenes.front().kind == PilotScene::ROOM){
        const CityPoint before = m_in_room;
        const double depth = m_scenes.front().count + 2;
        for (double gone = 0; gone < seconds * speed; gone += STEP){
            const CityPoint next = moved(m_in_room, m_facing, STEP);
            const CityPoint to{std::clamp(next.east, -8.0, 8.0), std::clamp(next.south, -depth, 1.0)};
            const bool free = !m_options.desk || to.east > 5.5 || std::abs(to.south + 0.5 * (depth - 2)) > 1;
            m_in_room = free ? to : CityPoint{to.east, m_in_room.south};    //  Along the desk.
        }
        m_still = distance(before, m_in_room) < 0.2;
        camera_follows = !m_still || !m_options.desk;
    }
    //  The camera slowly turns after the player.
    m_camera = !camera_follows ? m_camera : std::fmod(m_camera + std::remainder(m_facing - m_camera, 360.0) * 0.1 + 720, 360);
    time_passes(Milliseconds((int64_t)(seconds * 1000)) + release);
    FakeStoryBackend::stick(degrees, duration, release, pace);
}

ScreenObservation PilotCityGame::observe(){
    time_passes(Milliseconds(60));
    ScreenObservation look;
    look.when = WallClock(m_time);
    if (m_scenes.empty()){
        look.events.set(ScreenEvent::PLAYER_CAN_MOVE, true);
        look.events.set(ScreenEvent::INTERACT_PROMPT, at_mission() || at_gate() || at_seller());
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
    case PilotScene::CARD:
        look.readings[std::string(TUTORIAL_CARD_READING)] = 1;
        break;
    case PilotScene::COMPLETE:
        look.readings[std::string(MISSION_COMPLETE_READING)] = 1;
        break;
    case PilotScene::FADE:
        look.events.set(ScreenEvent::FADE_BLACK, true);
        break;
    case PilotScene::BATTLE:
        look.events.set(ScreenEvent::PLAYER_CAN_MOVE, true);
        look.events.set(ScreenEvent::BATTLE_STARTED, !m_dice.chance(0.1));
        break;
    case PilotScene::ROOM:
        look.events.set(ScreenEvent::PLAYER_CAN_MOVE, true);
        look.events.set(ScreenEvent::INTERACT_PROMPT, at_talker() || at_other_guest());
        look.events.set(ScreenEvent::SCREEN_STILL, m_still && !m_options.desk);
        break;
    case PilotScene::FILM:
    case PilotScene::LIST:
    case PilotScene::SHOP:
    case PilotScene::LOSE_GUIDE:
    case PilotScene::TICKET:
        break;
    }
    return look;
}

std::optional<double> PilotCityGame::marker(){
    if (m_scenes.empty() || m_scenes.front().kind != PilotScene::ROOM || !m_dice.chance(m_options.room_marker)){
        return std::nullopt;
    }
    return std::remainder(bearing(m_in_room, m_talker) - m_camera, 360.0);
}

std::optional<MinimapView> PilotCityGame::minimap(){
    if (!m_scenes.empty() && m_scenes.front().kind != PilotScene::BATTLE){
        return std::nullopt;
    }
    std::optional<MinimapView> view(std::in_place);
    const bool strange = m_options.strange_looks > 0 && m_dice.chance(m_options.strange_looks);
    const int east = (int)std::lround(m_player.east);
    const int south = (int)std::lround(m_player.south);
    for (int down = -MinimapView::RADIUS; down <= MinimapView::RADIUS; down++){
        for (int right = -MinimapView::RADIUS; right <= MinimapView::RADIUS; right++){
            const double radius = std::hypot(right, down);
            MinimapGround ground = MinimapGround::UNKNOWN;
            if (radius <= MinimapView::RADIUS && radius >= 9 && !m_dice.chance(0.03)){
                ground = m_city.ground(east + right, south + down);
            }
            if (ground == MinimapGround::FENCE && m_options.border_missed > 0 && m_dice.chance(m_options.border_missed)){
                ground = MinimapGround::ZONE;
            }
            //  The border has an opening of three metres at a gate.
            if (ground == MinimapGround::FENCE && std::any_of(m_city.gates().begin(), m_city.gates().end(), [&](const CityPoint& gate){
                return distance(gate, {(double)(east + right), (double)(south + down)}) < 1.5;
            })){
                ground = MinimapGround::ZONE;
            }
            if (ground != MinimapGround::UNKNOWN && ground != MinimapGround::FENCE && m_options.edges_off > 0 && m_dice.chance(m_options.edges_off)){
                const MinimapGround beside = m_city.ground(east + right + m_dice.roll(-1, 1), south + down + m_dice.roll(-1, 1));
                ground = beside == MinimapGround::FENCE ? ground : beside;
            }
            if (strange){
                ground = ground == MinimapGround::STREET ? MinimapGround::GRASS : MinimapGround::UNKNOWN;
            }
            view->ground[(size_t)(down + MinimapView::RADIUS) * MinimapView::SIDE + (size_t)(right + MinimapView::RADIUS)] = ground;
        }
    }
    for (const CityPoint& gate : m_city.gates()){
        if (distance(gate, m_player) < MinimapView::RADIUS - 5){
            view->gates.push_back({gate.east - m_player.east, gate.south - m_player.south});
        }
    }
    view->night = night();
    view->player = m_facing;
    if (m_dice.chance(m_options.camera_reads)){
        view->camera = std::fmod(m_camera + m_dice.roll(-3, 3) + 360, 360);
    }
    if (m_done < m_options.missions && m_guided && m_ticket == 0){
        const double metres = distance(m_player, m_mission);
        MinimapMission mission;
        mission.on_map = metres < 59;
        const double scale = mission.on_map ? 1 : 59.75 / metres;
        mission.east = std::round((m_mission.east - m_player.east) * scale * 2) / 2;
        mission.south = std::round((m_mission.south - m_player.south) * scale * 2) / 2;
        view->mission = mission;
    }
    return view;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
