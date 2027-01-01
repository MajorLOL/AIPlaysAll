/*  Legends: Z-A Story Generator: the ways through the streets
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 */

#include <algorithm>
#include <cmath>
#include <functional>
#include <queue>
#include <stdexcept>
#include <utility>
#include "Streets.h"

namespace PokemonAutomation{
namespace LZAStoryGen{


namespace{

constexpr int SIDE = City::SIDE;

Place middle_of(size_t square){
    return {City::LEFT + (int)(square % SIDE) + 0.5, City::TOP + (int)(square / SIDE) + 0.5};
}

bool is_ground(char letter){
    return letter == 's' || letter == 'g' || letter == 'z' || letter == 'p';
}

//  Calls `look` with every square of the map that has its middle within `reach`.
template <typename Look>
void squares_within(const Place& place, double reach, const Look& look){
    const auto clamped = [](double metres, int first){
        return (int)std::clamp(std::floor(metres) - first, 0.0, SIDE - 1.0);
    };
    const int left = clamped(place.east - reach, City::LEFT);
    const int right = clamped(place.east + reach, City::LEFT);
    const int top = clamped(place.south - reach, City::TOP);
    const int bottom = clamped(place.south + reach, City::TOP);
    for (int row = top; row <= bottom; row++){
        for (int column = left; column <= right; column++){
            const size_t square = (size_t)row * SIDE + (size_t)column;
            const double metres = metres_between(middle_of(square), place);
            if (metres <= reach){
                look(square, metres);
            }
        }
    }
}

} // namespace


Streets::Streets(const City& city)
    : m_costs((size_t)SIDE * SIDE, 0)
    , m_narrow((size_t)SIDE * SIDE, 0)
{
    const auto letter = [&](int column, int row){
        return column < 0 || column >= SIDE || row < 0 || row >= SIDE ? 'o' : city.rows[(size_t)row][(size_t)column];
    };
    const auto any_around = [&](int column, int row, const auto& is){
        for (int down = -1; down <= 1; down++){
            for (int right = -1; right <= 1; right++){
                if (is(letter(column + right, row + down))){
                    return true;
                }
            }
        }
        return false;
    };
    for (int row = 0; row < SIDE; row++){
        for (int column = 0; column < SIDE; column++){
            uint8_t cost = 0;
            switch (letter(column, row)){
            case 's': cost = 10; break;
            case 'g': cost = 15; break;     //  Hedges and fences stand there.
            case 'p': cost = 15; break;
            case 'z': cost = 30; break;     //  Wild Pokemon.
            case 'l':
                //  A curb. Between two buildings a line is only their seam.
                cost = (uint8_t)(any_around(column, row, is_ground) ? 20 : 0);
                break;
            default: break;
            }
            const size_t square = (size_t)row * SIDE + (size_t)column;
            m_costs[square] = cost;
            m_narrow[square] = any_around(column, row, [](char around){ return !is_ground(around) && around != 'l'; });
        }
    }

    for (const City::FlyPoint& point : city.fly_points){
        const std::optional<size_t> square = nearest_square(point.place, 0.8);
        if (square && !m_narrow[*square]){
            m_start = point.place;
            m_start_square = *square;
            m_from_start = search(*square, nullptr, 0);
            return;
        }
    }
    throw std::runtime_error("No place to fly to is on open ground.");
}


std::optional<size_t> Streets::nearest_square(const Place& place, double reach) const{
    std::optional<size_t> nearest;
    double least = 0;
    squares_within(place, reach, [&](size_t square, double metres){
        if (m_costs[square] > 0 && (!nearest || metres < least)){
            nearest = square;
            least = metres;
        }
    });
    return nearest;
}

bool Streets::open_ground(const Place& place, double reach) const{
    return nearest_square(place, reach).has_value();
}


std::vector<Streets::Reached> Streets::search(size_t from, const Place* to, double reach) const{
    //  Along a wall a player gets caught on signs, stairs and stalls.
    constexpr int NARROW_COST = 30;
    constexpr int32_t STRAIGHT = 10;
    constexpr int32_t DIAGONAL = 14;

    std::vector<Reached> reached(m_costs.size());
    std::vector<uint8_t> done(m_costs.size(), 0);
    using Entry = std::pair<int32_t, size_t>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;
    reached[from].cost = 0;
    queue.push({0, from});
    while (!queue.empty()){
        const size_t square = queue.top().second;
        queue.pop();
        if (done[square]){
            continue;
        }
        done[square] = 1;
        if (to != nullptr && metres_between(middle_of(square), *to) <= reach){
            break;
        }
        const int column = (int)(square % SIDE);
        const int row = (int)(square / SIDE);
        const auto open = [&](int at_column, int at_row){
            return at_column >= 0 && at_column < SIDE && at_row >= 0 && at_row < SIDE &&
                m_costs[(size_t)at_row * SIDE + (size_t)at_column] > 0;
        };
        for (int down = -1; down <= 1; down++){
            for (int right = -1; right <= 1; right++){
                //  Not through the gap between two corners.
                if (!open(column + right, row + down) || !open(column + right, row) || !open(column, row + down)){
                    continue;
                }
                const size_t next = (size_t)(row + down) * SIDE + (size_t)(column + right);
                if (done[next]){
                    continue;
                }
                const int32_t metres = down != 0 && right != 0 ? DIAGONAL : STRAIGHT;
                const int32_t cost = reached[square].cost + metres * (m_costs[next] + (m_narrow[next] ? NARROW_COST : 0)) / 10;
                if (reached[next].cost < 0 || cost < reached[next].cost){
                    reached[next].cost = cost;
                    reached[next].metres = reached[square].metres + metres;
                    reached[next].narrow = reached[square].narrow + (m_narrow[next] ? metres : 0);
                    queue.push({cost, next});
                }
            }
        }
    }
    return reached;
}

std::optional<Streets::Route> Streets::route_to(const std::vector<Reached>& reached, const Place& to, double reach) const{
    const Reached* best = nullptr;
    squares_within(to, reach, [&](size_t square, double){
        const Reached& there = reached[square];
        if (there.cost >= 0 && (best == nullptr || there.cost < best->cost)){
            best = &there;
        }
    });
    if (best == nullptr){
        return std::nullopt;
    }
    return Route{best->metres / 10.0, best->narrow / 10.0};
}

std::optional<Streets::Route> Streets::way(const Place& from, const Place& to, double reach) const{
    const std::optional<size_t> square = nearest_square(from, BESIDE);
    if (!square){
        return std::nullopt;
    }
    if (*square == m_start_square){
        return route_to(m_from_start, to, reach);
    }
    return route_to(search(*square, &to, reach), to, reach);
}



}
}
