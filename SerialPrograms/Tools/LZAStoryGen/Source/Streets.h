/*  Legends: Z-A Story Generator: the ways through the streets
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Finds the cheapest way over the squares of the city that a player can stand
 *  on, as the program does while it plays.
 *
 */

#ifndef PokemonAutomation_LZAStoryGen_Streets_H
#define PokemonAutomation_LZAStoryGen_Streets_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
#include "City.h"

namespace PokemonAutomation{
namespace LZAStoryGen{


class Streets{
public:
    struct Route{
        double metres = 0;
        //  Of those, along a wall or through a gap of a metre.
        double narrow_metres = 0;
    };

    explicit Streets(const City& city);

    //  The first place to fly to that lies on open ground: every way through
    //  the city begins there.
    const Place& start() const{
        return m_start;
    }

    //  Open ground within so many metres.
    bool open_ground(const Place& place, double reach) const;

    //  To the first open square within `reach` of `to`. `from` counts as on the
    //  streets when open ground is within `BESIDE` of it.
    std::optional<Route> way(const Place& from, const Place& to, double reach) const;

    static constexpr double BESIDE = 2.5;

private:
    //  How a square was reached. Costs are in tenths of a metre of street.
    struct Reached{
        int32_t cost = -1;
        int32_t metres = 0;
        int32_t narrow = 0;
    };

    std::optional<size_t> nearest_square(const Place& place, double reach) const;
    //  Everywhere, or up to `to`.
    std::vector<Reached> search(size_t from, const Place* to, double reach) const;
    //  The cheapest that was reached within `reach` of `to`.
    std::optional<Route> route_to(const std::vector<Reached>& reached, const Place& to, double reach) const;

    //  What a metre of a square costs; 0 = closed.
    std::vector<uint8_t> m_costs;
    std::vector<uint8_t> m_narrow;
    Place m_start;
    size_t m_start_square = 0;
    std::vector<Reached> m_from_start;
};



}
}
#endif
