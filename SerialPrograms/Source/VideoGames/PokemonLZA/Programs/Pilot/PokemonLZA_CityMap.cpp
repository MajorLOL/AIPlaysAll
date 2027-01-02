/*  PokemonLZA - City map
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <queue>
#include <utility>
#include "PokemonLZA_CityMap.h"
#include "PokemonLZA_LumioseMap.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


namespace{

constexpr uint8_t GROUND_BITS = 0x0f;
//  How often the ground was seen again, less the looks that saw another one.
constexpr uint8_t ONCE_MORE = 0x10;
constexpr uint8_t SURE_BITS = 0x70;
constexpr uint8_t MOST_SURE = 4 * ONCE_MORE;
//  In SURE_BITS: from the known map of the city, not seen on the minimap yet.
constexpr uint8_t AS_DRAWN = SURE_BITS;
constexpr uint8_t BLOCKED = 0x80;
constexpr uint8_t NOT_BLOCKED = 0x7f;

//  Along an edge a look reads now the one and then the other: the ground that
//  most looks see stays.
uint8_t seen_again(uint8_t known, MinimapGround seen){
    const uint8_t sure = known & SURE_BITS;
    if (sure == AS_DRAWN){
        return (uint8_t)((known & BLOCKED) | (uint8_t)seen);
    }
    if ((known & GROUND_BITS) == (uint8_t)seen){
        return sure < MOST_SURE ? (uint8_t)(known + ONCE_MORE) : known;
    }
    if (sure > 0 && (known & GROUND_BITS) != (uint8_t)MinimapGround::UNKNOWN){
        return (uint8_t)(known - ONCE_MORE);
    }
    return (uint8_t)((known & BLOCKED) | (uint8_t)seen);
}

//  Ground whose place on the map is certain enough to find the player by.
bool is_landmark(MinimapGround ground){
    switch (ground){
    case MinimapGround::STREET:
    case MinimapGround::GRASS:
    case MinimapGround::ZONE:
    case MinimapGround::BATTLE:
    case MinimapGround::BUILDING:
    case MinimapGround::OUTSIDE:
    case MinimapGround::WATER:
        return true;
    case MinimapGround::UNKNOWN:
    case MinimapGround::LINE:
    case MinimapGround::FENCE:
        return false;
    }
    return false;
}

bool is_open(MinimapGround ground){
    return ground == MinimapGround::STREET || ground == MinimapGround::GRASS || ground == MinimapGround::ZONE || ground == MinimapGround::BATTLE;
}

//  A lawn, a zone or a battle zone need not be there as it is drawn.
bool fits_as_drawn(MinimapGround drawn, MinimapGround seen){
    return drawn == seen || (is_open(drawn) && is_open(seen));
}

bool is_closed(MinimapGround ground){
    return ground == MinimapGround::BUILDING || ground == MinimapGround::OUTSIDE || ground == MinimapGround::WATER;
}

//  For every value of a cell of the map the grounds of a look that fit it, a bit
//  for each. None for a cell that the player is not found by.
const std::array<uint16_t, 256>& grounds_that_fit(){
    static const std::array<uint16_t, 256> FITTING = []{
        std::array<uint16_t, 256> ret{};
        for (size_t here = 0; here < ret.size(); here++){
            const MinimapGround known = (MinimapGround)(here & GROUND_BITS);
            for (uint8_t c = 0; c <= GROUND_BITS && is_landmark(known); c++){
                const MinimapGround seen = (MinimapGround)c;
                const bool fits = (here & SURE_BITS) == AS_DRAWN ? fits_as_drawn(known, seen) : seen == known;
                ret[here] |= (uint16_t)((fits ? 1 : 0) << c);
            }
        }
        return ret;
    }();
    return FITTING;
}

int cell(double metres){
    return (int)std::lround(metres);
}

//  The border of a zone this near to a gate opens with it.
constexpr double GATE_REACH = 4;

//  How far `place` is from a border that runs through `gate`, on one side of it
//  above 0 and on the other below.
double metres_beside(const CityPoint& gate, double border, const CityPoint& place){
    return (place.south - gate.south) * std::cos(border) - (place.east - gate.east) * std::sin(border);
}

//  A metre through a wall, or through the border elsewhere: dearer than any way
//  around in the city, so only taken when no open way is known.
constexpr double WALL_COST = 4000;
constexpr double FENCE_COST = 4000;

} // namespace


double distance(const CityPoint& from, const CityPoint& to){
    return std::hypot(to.east - from.east, to.south - from.south);
}

double bearing(const CityPoint& from, const CityPoint& to){
    const double degrees = std::atan2(to.east - from.east, from.south - to.south) * 180 / std::numbers::pi;
    return degrees < 0 ? degrees + 360 : degrees;
}

CityPoint moved(const CityPoint& from, double degrees, double metres){
    const double radians = degrees * std::numbers::pi / 180;
    return {from.east + metres * std::sin(radians), from.south - metres * std::cos(radians)};
}


CityMap::CityMap()
    : m_cells(SIDE * SIDE, (uint8_t)MinimapGround::UNKNOWN)
{}

void CityMap::clear(){
    std::fill(m_cells.begin(), m_cells.end(), (uint8_t)MinimapGround::UNKNOWN);
    m_gates.clear();
    m_started = false;
    m_city = nullptr;
    m_player = {};
}

void CityMap::start_in_city(const LumioseMap& city, const CityPoint& player){
    clear();
    for (int south = -REACH; south <= REACH; south++){
        for (int east = -REACH; east <= REACH; east++){
            m_cells[index(east, south)] = (uint8_t)((uint8_t)city.ground(east, south) | AS_DRAWN);
        }
    }
    m_player = player;
    m_started = true;
    m_city = &city;
}

void CityMap::set_player(const CityPoint& player){
    m_player = player;
}

double CityMap::building_around(int reach) const{
    if (!m_city){
        return 0;
    }
    int building = 0;
    for (int down = -reach; down <= reach; down++){
        for (int right = -reach; right <= reach; right++){
            const int east = cell(m_player.east) + right;
            const int south = cell(m_player.south) + down;
            building += m_city->ground(east, south) == MinimapGround::BUILDING && !m_city->passage(east, south);
        }
    }
    const int side = 2 * reach + 1;
    return (double)building / (side * side);
}

bool CityMap::passage(int east, int south) const{
    return m_city && m_city->passage(east, south);
}

bool CityMap::inside(int east, int south){
    return east >= -REACH && east <= REACH && south >= -REACH && south <= REACH;
}

size_t CityMap::index(int east, int south){
    return (size_t)(south + REACH) * SIDE + (size_t)(east + REACH);
}


//  What the player can be found by of every `stride`th metre of a look. A search
//  compares it with hundreds of places.
struct CityMap::Landmarks{
    struct Landmark{
        int right;
        int down;
        //  From the player's cell of the map to this one.
        std::ptrdiff_t cells;
        uint8_t ground;
    };
    std::vector<Landmark> landmarks;
    //  A quarter of the minimap.
    double least;

    Landmarks(const MinimapView& view, int stride)
        : least(std::numbers::pi * MinimapView::RADIUS * MinimapView::RADIUS / 4 / (stride * stride))
    {
        for (int down = -MinimapView::RADIUS; down <= MinimapView::RADIUS; down += stride){
            for (int right = -MinimapView::RADIUS; right <= MinimapView::RADIUS; right += stride){
                const MinimapGround seen = view.at(right, down);
                if (is_landmark(seen)){
                    landmarks.push_back({right, down, (std::ptrdiff_t)down * (std::ptrdiff_t)SIDE + right, (uint8_t)seen});
                }
            }
        }
    }
};

double CityMap::fit(const Landmarks& seen, int east, int south) const{
    const std::array<uint16_t, 256>& fitting = grounds_that_fit();
    int compared = 0;
    int same = 0;
    const auto compare = [&](uint8_t here, uint8_t ground){
        const uint16_t grounds = fitting[here];
        compared += grounds != 0 ? 1 : 0;
        same += (grounds >> ground) & 1;
    };
    constexpr int RADIUS = MinimapView::RADIUS;
    if (inside(east - RADIUS, south - RADIUS) && inside(east + RADIUS, south + RADIUS)){
        const uint8_t* const player = m_cells.data() + index(east, south);
        for (const Landmarks::Landmark& landmark : seen.landmarks){
            compare(player[landmark.cells], landmark.ground);
        }
    }else{
        for (const Landmarks::Landmark& landmark : seen.landmarks){
            if (inside(east + landmark.right, south + landmark.down)){
                compare(m_cells[index(east + landmark.right, south + landmark.down)], landmark.ground);
            }
        }
    }
    return compared < seen.least ? -1 : (double)same / compared;
}

std::optional<CityPoint> CityMap::find_player(const MinimapView& view, const CityPoint& expected) const{
    //  The best place, and the one nearest to `expected` of those as good.
    const auto search = [&](CityPoint around, int reach, int step, int stride){
        const Landmarks landmarks(view, stride);
        CityPoint best = around;
        double best_fit = -1;
        for (int down = -reach; down <= reach; down += step){
            for (int right = -reach; right <= reach; right += step){
                const int east = cell(around.east) + right;
                const int south = cell(around.south) + down;
                const double fits = fit(landmarks, east, south) - 0.0005 * distance({(double)east, (double)south}, expected);
                if (fits > best_fit){
                    best_fit = fits;
                    best = {(double)east, (double)south};
                }
            }
        }
        return std::pair<CityPoint, double>(best, best_fit);
    };

    constexpr double GOOD_FIT = 0.85;
    //  Every third metre tells the place to a metre or so. That is not enough:
    //  an error of a metre a look adds up along a street.
    const auto exact = [&](const CityPoint& place){
        return search(place, 2, 1, 1).first;
    };
    //  The player runs less than 10 metres between two looks.
    auto [near, near_fit] = search(m_player, 10, 1, 3);
    if (near_fit >= GOOD_FIT){
        return exact(near);
    }
    //  A look was late, or the player slid or fell.
    auto [far, far_fit] = search(m_player, 48, 3, 5);
    auto [refined, refined_fit] = search(far, 3, 1, 3);
    if (refined_fit >= GOOD_FIT){
        return exact(refined);
    }
    //  Part of the ground looks different now: a zone that opened, a glow.
    constexpr double FAIR_FIT = 0.70;
    if (near_fit >= FAIR_FIT && near_fit >= refined_fit - 0.02){
        return exact(near);
    }
    return std::nullopt;
}

bool CityMap::add(const MinimapView& view, const CityPoint& moved){
    if (m_started){
        const std::optional<CityPoint> place = find_player(view, {m_player.east + moved.east, m_player.south + moved.south});
        if (!place){
            return false;
        }
        m_player = *place;
    }
    m_started = true;

    const int east = cell(m_player.east);
    const int south = cell(m_player.south);
    for (int down = -MinimapView::RADIUS; down <= MinimapView::RADIUS; down++){
        for (int right = -MinimapView::RADIUS; right <= MinimapView::RADIUS; right++){
            const MinimapGround seen = view.at(right, down);
            if (seen == MinimapGround::UNKNOWN || !inside(east + right, south + down)){
                continue;
            }
            //  A border is as thin as a cell, and where it runs aslant its cells
            //  touch at their corners only: no way through between them.
            const bool beside_fence = !is_closed(seen) && right * right + down * down > 4 && (
                view.at(right - 1, down) == MinimapGround::FENCE || view.at(right + 1, down) == MinimapGround::FENCE ||
                view.at(right, down - 1) == MinimapGround::FENCE || view.at(right, down + 1) == MinimapGround::FENCE
            );
            uint8_t& known = m_cells[index(east + right, south + down)];
            known = seen_again(known, beside_fence ? MinimapGround::FENCE : seen);
        }
    }
    for (const MinimapIcon& icon : view.gates){
        const CityPoint place{m_player.east + icon.east, m_player.south + icon.south};
        if (!gate_near(place.east, place.south, /*reach=*/5)){
            m_gates.push_back(Gate{place});
        }
    }
    if (building_around(1) == 1){
        return true;    //  On a roof: it is no street for that.
    }
    //  Where the player stands is open, whatever the arrow covers.
    for (int down = -1; down <= 1; down++){
        for (int right = -1; right <= 1; right++){
            if (!inside(east + right, south + down)){
                continue;
            }
            uint8_t& known = m_cells[index(east + right, south + down)];
            if (is_closed((MinimapGround)(known & GROUND_BITS)) || (known & GROUND_BITS) == (uint8_t)MinimapGround::UNKNOWN){
                known = (uint8_t)MinimapGround::STREET;
            }else if (down == 0 && right == 0){
                known &= NOT_BLOCKED;
            }
        }
    }
    return true;
}

MinimapGround CityMap::ground(const CityPoint& point) const{
    const int east = cell(point.east);
    const int south = cell(point.south);
    return inside(east, south) ? (MinimapGround)(m_cells[index(east, south)] & GROUND_BITS) : MinimapGround::OUTSIDE;
}

void CityMap::block(const CityPoint& from, double degrees, double half_width){
    //  A bar across the way: hedges, fences and walls are wider than deep.
    constexpr double NEAR_SIDE = 0.7;
    constexpr double FAR_SIDE = 2.3;
    const CityPoint ahead = moved({0, 0}, degrees, 1);
    const int reach = (int)std::ceil(std::hypot(half_width, FAR_SIDE));
    for (int down = -reach; down <= reach; down++){
        for (int right = -reach; right <= reach; right++){
            const int east = cell(from.east) + right;
            const int south = cell(from.south) + down;
            const double along = right * ahead.east + down * ahead.south;
            const double across = right * ahead.south - down * ahead.east;
            if (along >= NEAR_SIDE && along <= FAR_SIDE && std::abs(across) <= half_width && inside(east, south)){
                m_cells[index(east, south)] |= BLOCKED;
            }
        }
    }
}

void CityMap::unblock_all(){
    for (uint8_t& known : m_cells){
        known &= NOT_BLOCKED;
    }
}

bool CityMap::blocked(const CityPoint& point) const{
    const int east = cell(point.east);
    const int south = cell(point.south);
    return !inside(east, south) || (m_cells[index(east, south)] & BLOCKED) != 0;
}


std::optional<size_t> CityMap::gate_near(double east, double south, double reach) const{
    std::optional<size_t> best;
    double best_distance = reach;
    for (size_t c = 0; c < m_gates.size(); c++){
        const double away = distance(m_gates[c].place, {east, south});
        if (away <= best_distance){
            best_distance = away;
            best = c;
        }
    }
    return best;
}

std::optional<CityPoint> CityMap::gate_on(const CityRoute& route, double reach) const{
    //  Metre by metre: the points of a long route are farther apart than a
    //  border is thick. The border itself has an opening at the gate.
    double along = 0;
    std::optional<size_t> gate;
    CityPoint before;   //  Where the route came near it.
    for (size_t c = 1; c < route.points.size(); c++){
        const CityPoint& from = route.points[c - 1];
        const CityPoint& to = route.points[c];
        const double length = distance(from, to);
        const int parts = std::max(1, (int)std::ceil(length));
        for (int d = c == 1 ? 0 : 1; d <= parts; d++){
            const double part = (double)d / parts;
            const CityPoint point{from.east + (to.east - from.east) * part, from.south + (to.south - from.south) * part};
            const std::optional<size_t> near = gate_near(point.east, point.south, GATE_REACH);
            if (near != gate){
                gate = near;
                before = point;
            }
            if (!gate && along + length * part > reach){
                return std::nullopt;
            }
            if (gate && across_gate(m_gates[*gate].place, before, point)){
                return m_gates[*gate].place;
            }
        }
        along += length;
    }
    return std::nullopt;
}

double CityMap::border_at(const CityPoint& gate) const{
    //  By the metres of it around the gate.
    constexpr int AROUND = 5;
    double xx = 0;
    double xy = 0;
    double yy = 0;
    for (int down = -AROUND; down <= AROUND; down++){
        for (int right = -AROUND; right <= AROUND; right++){
            if (ground({gate.east + right, gate.south + down}) == MinimapGround::FENCE){
                xx += right * right;
                xy += right * down;
                yy += down * down;
            }
        }
    }
    return std::atan2(2 * xy, xx - yy) / 2;
}

bool CityMap::across_gate(const CityPoint& gate, const CityPoint& from, const CityPoint& to) const{
    const double border = border_at(gate);
    return metres_beside(gate, border, from) * metres_beside(gate, border, to) < 0;
}

void CityMap::close_gate(const CityPoint& point){
    if (const std::optional<size_t> gate = gate_near(point.east, point.south, GATE_REACH)){
        m_gates[*gate].open = false;
        m_gates[*gate].border = border_at(m_gates[*gate].place);
    }
}

bool CityMap::in_closed_gate(int east, int south) const{
    const CityPoint point{(double)east, (double)south};
    return std::any_of(m_gates.begin(), m_gates.end(), [&](const Gate& gate){
        return !gate.open && distance(gate.place, point) <= GATE_REACH && std::abs(metres_beside(gate.place, gate.border, point)) <= 1;
    });
}

bool CityMap::stops_the_player(const CityPoint& point) const{
    return blocked(point) || ground(point) == MinimapGround::FENCE || in_closed_gate(cell(point.east), cell(point.south));
}

double CityMap::metres_to_open(const CityPoint& point) const{
    if (!stops_the_player(point)){
        return 0;
    }
    constexpr int BESIDE = 2;
    double nearest = BESIDE + 1;
    for (int down = -BESIDE; down <= BESIDE; down++){
        for (int right = -BESIDE; right <= BESIDE; right++){
            if (!stops_the_player({point.east + right, point.south + down})){
                nearest = std::min(nearest, std::hypot(right, down));
            }
        }
    }
    return nearest;
}

void CityMap::open_gates(){
    for (Gate& gate : m_gates){
        gate.open = true;
    }
}

std::vector<CityPoint> CityMap::places_on(MinimapGround wanted, double least, double apart) const{
    constexpr int REACH_ON_FOOT = 160;
    constexpr int WIDTH = 2 * REACH_ON_FOOT + 1;
    const int left = cell(m_player.east) - REACH_ON_FOOT;
    const int top = cell(m_player.south) - REACH_ON_FOOT;
    const auto index_here = [](int column, int row){
        return (size_t)row * WIDTH + (size_t)column;
    };

    std::vector<CityPoint> places;
    //  A metre farther from the player each time. Of the places as far, the
    //  westernmost first, and of those the northernmost.
    std::vector<bool> reached((size_t)WIDTH * WIDTH, false);
    std::vector<std::pair<int, int>> ring{{REACH_ON_FOOT, REACH_ON_FOOT}};
    std::vector<std::pair<int, int>> next_ring;
    reached[index_here(REACH_ON_FOOT, REACH_ON_FOOT)] = true;
    for (int metres = 0; !ring.empty(); metres++){
        std::sort(ring.begin(), ring.end());
        next_ring.clear();
        for (const auto& [column, row] : ring){
            const CityPoint point{(double)(left + column), (double)(top + row)};
            if (metres >= least && ground(point) == wanted && cost(left + column, top + row) < 4 &&
                std::none_of(places.begin(), places.end(), [&](const CityPoint& place){ return distance(place, point) < apart; })
            ){
                places.push_back(point);
            }
            for (const auto& [across, down] : {std::pair(1, 0), std::pair(-1, 0), std::pair(0, 1), std::pair(0, -1)}){
                const int next_column = column + across;
                const int next_row = row + down;
                if (next_column < 0 || next_column >= WIDTH || next_row < 0 || next_row >= WIDTH ||
                    reached[index_here(next_column, next_row)]
                ){
                    continue;
                }
                reached[index_here(next_column, next_row)] = true;
                if (cost(left + next_column, top + next_row) < FENCE_COST){
                    next_ring.emplace_back(next_column, next_row);
                }
            }
        }
        ring.swap(next_ring);
    }
    return places;
}


namespace{

//  The goal itself can stand in a border: somebody at a gate.
constexpr double GOAL_ITSELF = 1.5;

//  Metres around the player and the goal that a way may take.
constexpr int NEAR_MARGIN = 140;
constexpr int FAR_MARGIN = 450;

} // namespace

double CityMap::cost_on_way(const CityPoint& point, const CityPoint& goal, double wall_at_goal, double goal_radius) const{
    const double metre = cost(cell(point.east), cell(point.south));
    const double away = distance(point, goal);
    //  What the player ran into, or the border of a zone, stays closed: the way
    //  is on the other side of it.
    if (away > goal_radius || (away > GOAL_ITSELF && stops_the_player(point))){
        return metre;
    }
    return std::min(metre, wall_at_goal);
}

double CityMap::cost(int east, int south) const{
    if (!inside(east, south)){
        return WALL_COST;
    }
    const uint8_t* const here = m_cells.data() + index(east, south);
    const bool all_inside = inside(east - 2, south - 2) && inside(east + 2, south + 2);
    const auto closed_at = [&](int right, int down){
        if (!all_inside && !inside(east + right, south + down)){
            return true;
        }
        const uint8_t known = here[(std::ptrdiff_t)down * (std::ptrdiff_t)SIDE + right];
        return (known & BLOCKED) != 0 || (is_closed((MinimapGround)(known & GROUND_BITS)) && !passage(east + right, south + down));
    };
    if (closed_at(0, 0) || in_closed_gate(east, south)){
        return WALL_COST;
    }
    double metre = 1;
    switch ((MinimapGround)(*here & GROUND_BITS)){
    case MinimapGround::STREET:     metre = 1;      break;
    //  Lawns have hedges and fences that the minimap does not show.
    case MinimapGround::GRASS:      metre = 1.5;    break;
    //  Wild Pokemon.
    case MinimapGround::ZONE:       metre = 3;      break;
    //  Trainers of the Z-A Royale.
    case MinimapGround::BATTLE:     metre = 3;      break;
    //  Not over a railing, unless the way around is long: the map may be wrong.
    case MinimapGround::LINE:       metre = m_city && m_city->wall(east, south) ? 60 : 2;   break;
    //  A zone is entered at its gates.
    case MinimapGround::FENCE:{
        const std::optional<size_t> gate = gate_near(east, south, GATE_REACH);
        metre = gate && m_gates[*gate].open ? 2 : FENCE_COST;
        break;
    }
    case MinimapGround::UNKNOWN:    metre = 1.6;    break;
    //  Closed, unless it is a passage.
    case MinimapGround::BUILDING:
    case MinimapGround::OUTSIDE:
    case MinimapGround::WATER:      metre = 1.5;    break;
    }
    //  Not along a wall if it can be helped: signs, stairs and stalls stand there.
    if (closed_at(-1, 0) || closed_at(1, 0) || closed_at(0, -1) || closed_at(0, 1)){
        metre += 3;
    }else if (closed_at(-2, 0) || closed_at(2, 0) || closed_at(0, -2) || closed_at(0, 2)){
        metre += 1;
    }
    return metre;
}


CityRoute CityMap::route_to(const CityPoint& goal, double wall_at_goal, double goal_radius, RouteSearch search) const{
    CityRoute route = search_route(goal, wall_at_goal, goal_radius, search == RouteSearch::WIDE ? FAR_MARGIN : NEAR_MARGIN);
    if (search == RouteSearch::NARROW_THEN_WIDE && route.through_walls > 0){
        CityRoute around = search_route(goal, wall_at_goal, goal_radius, FAR_MARGIN);
        if (around.through_walls < route.through_walls){
            return around;
        }
    }
    return route;
}

CityRoute CityMap::search_route(const CityPoint& goal, double wall_at_goal, double goal_radius, int margin) const{
    //  A* over a grid of `step` metres, in the box around both ends. Between two
    //  points of it every metre counts: a border is a metre thick, and a lane
    //  of three metres has a line of points in it.
    const double straight = distance(m_player, goal);
    const int step = straight >= 600 ? 4 : straight >= 160 || margin > NEAR_MARGIN ? 2 : 1;
    //  The points stay where they are while the player moves: a lane that is
    //  open on one grid and closed on the next turns the player around.
    const auto on_grid = [&](double lowest){
        const int metre = std::max(0, (int)std::floor(lowest) - margin + REACH);
        return metre - metre % step - REACH;
    };
    const int left = on_grid(std::min(m_player.east, goal.east));
    const int top = on_grid(std::min(m_player.south, goal.south));
    const int right = std::min(REACH, (int)std::ceil(std::max(m_player.east, goal.east)) + margin);
    const int bottom = std::min(REACH, (int)std::ceil(std::max(m_player.south, goal.south)) + margin);
    const int width = right - left + 1;
    const int columns = (right - left) / step + 1;
    const int rows = (bottom - top) / step + 1;

    const auto node_of = [&](const CityPoint& point){
        const int column = std::clamp((cell(point.east) - left + step / 2) / step, 0, columns - 1);
        const int row = std::clamp((cell(point.south) - top + step / 2) / step, 0, rows - 1);
        return row * columns + column;
    };
    const auto point_of = [&](int node){
        return CityPoint{(double)(left + (node % columns) * step), (double)(top + (node / columns) * step)};
    };

    const int start = node_of(m_player);
    const int end = node_of(goal);
    //  In a straight line, for each of the many places that the search looks at.
    const auto metres_to_end = [&](int node){
        const double across = (node % columns - end % columns) * step;
        const double down = (node / columns - end / columns) * step;
        return (float)std::sqrt(across * across + down * down);
    };

    const size_t nodes = (size_t)rows * (size_t)columns;
    std::vector<float> spent(nodes, std::numeric_limits<float>::infinity());
    std::vector<int32_t> from(nodes, -1);
    std::vector<float> metre_cost((size_t)width * (size_t)(bottom - top + 1), -1.0f);
    //  Metres from the left top corner of the box.
    const auto cost_at = [&](int across, int down){
        float& known = metre_cost[(size_t)down * (size_t)width + (size_t)across];
        if (known < 0){
            const int east = left + across;
            const int south = top + down;
            const bool near_goal = std::abs(east - goal.east) <= goal_radius && std::abs(south - goal.south) <= goal_radius;
            known = (float)(near_goal
                ? cost_on_way({(double)east, (double)south}, goal, wall_at_goal, goal_radius)
                : cost(east, south)
            );
        }
        return known;
    };

    //  The least estimate first, and of those alike the first node. An estimate
    //  is not below 0: its bits are in the order of its value.
    struct Entry{
        uint64_t key;

        Entry(float estimate, int node) : key(((uint64_t)std::bit_cast<uint32_t>(estimate) << 32) | (uint32_t)node) {}
        float estimate() const{ return std::bit_cast<float>((uint32_t)(key >> 32)); }
        int node() const{ return (int)(uint32_t)key; }
        bool operator>(const Entry& other) const{ return key > other.key; }
    };
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    spent[(size_t)start] = 0;
    open.emplace(metres_to_end(start), start);
    const float cheapest = (float)std::min(1.0, wall_at_goal);
    constexpr std::pair<int, int> STEPS[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
    while (!open.empty()){
        const float estimate = open.top().estimate();
        const int node = open.top().node();
        open.pop();
        if (node == end){
            break;
        }
        const float here = spent[(size_t)node];
        if (estimate > here + metres_to_end(node) * 1.0001f + 0.01f){
            continue;   //  A better way to it was found since.
        }
        const int column = node % columns;
        const int row = node / columns;
        for (const auto& [across, down] : STEPS){
            const int next_column = column + across;
            const int next_row = row + down;
            if (next_column < 0 || next_column >= columns || next_row < 0 || next_row >= rows){
                continue;
            }
            const float metres = across != 0 && down != 0 ? std::numbers::sqrt2_v<float> : 1.0f;
            const int next = next_row * columns + next_column;
            //  Most places around were reached before, for less than open street
            //  from here would cost.
            float total = here;
            for (int metre = 1; metre <= step; metre++){
                total += metres * cheapest;
            }
            if (total >= spent[(size_t)next]){
                continue;
            }
            total = here;
            for (int metre = 1; metre <= step; metre++){
                total += metres * cost_at(column * step + across * metre, row * step + down * metre);
            }
            if (total < spent[(size_t)next]){
                spent[(size_t)next] = total;
                from[(size_t)next] = node;
                open.emplace(total + metres_to_end(next), next);
            }
        }
    }

    CityRoute route;
    route.wall_at_goal = wall_at_goal;
    route.goal_radius = goal_radius;
    route.wide = margin > NEAR_MARGIN;
    for (int node = end; node >= 0; node = from[(size_t)node]){
        route.points.push_back(point_of(node));
    }
    std::reverse(route.points.begin(), route.points.end());
    route.points.front() = m_player;
    if (route.points.size() > 1){
        route.points.back() = goal;
    }
    //  Nothing counts of a building that the player seems to stand on. Of what
    //  they run against, a metre of which may be on their side, only the way
    //  out of it does not.
    double in_border = 0;
    const double way_out = metres_to_open(m_player);
    for (size_t c = 1; c < route.points.size(); c++){
        const CityPoint& last = route.points[c - 1];
        const CityPoint& next = route.points[c];
        route.length += distance(last, next);
        for (int metre = 1; metre <= step; metre++){
            const double part = (double)metre / step;
            const CityPoint point{last.east + (next.east - last.east) * part, last.south + (next.south - last.south) * part};
            if (cost_on_way(point, goal, wall_at_goal, goal_radius) < WALL_COST / 2){
                continue;
            }
            if (distance(point, m_player) > 2){
                route.through_walls += distance(last, next) / step;
            }else if (stops_the_player(point)){
                in_border += distance(last, next) / step;
            }
        }
    }
    if (in_border > way_out + 0.5){
        route.through_walls += in_border - way_out;
    }
    return route;
}

CityPoint CityMap::next_on(const CityRoute& route, double reach) const{
    if (route.points.empty()){
        return m_player;
    }
    const CityPoint goal = route.points.back();
    const auto line_cost = [&](const CityPoint& from, const CityPoint& to){
        const double length = distance(from, to);
        const int parts = std::max(1, (int)std::ceil(length));
        double sum = 0;
        for (int c = 1; c <= parts; c++){
            const double part = (double)c / parts;
            sum += cost_on_way({
                from.east + (to.east - from.east) * part,
                from.south + (to.south - from.south) * part
            }, goal, route.wall_at_goal, route.goal_radius) * length / parts;
        }
        return sum;
    };

    //  Where the straight line costs no more than the route up to there.
    CityPoint best = route.points.size() > 1 ? route.points[1] : route.points[0];
    double along = 0;
    double route_cost = 0;
    for (size_t c = 1; c < route.points.size(); c++){
        const CityPoint& point = route.points[c];
        along += distance(route.points[c - 1], point);
        route_cost += line_cost(route.points[c - 1], point);
        if (along > reach){
            break;
        }
        if (line_cost(m_player, point) <= route_cost * 1.15 + 1){
            best = point;
        }
    }
    return best;
}



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
