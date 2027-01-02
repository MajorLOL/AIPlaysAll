/*  PokemonLZA - City map
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Joins what the minimap shows while the player runs into one map of the city,
 *  tells where on it the player is, and finds a way through it.
 *
 *  It begins with the streets of PokemonLZA_LumioseMap once the player's place
 *  in the city is known. Before that it knows no streets: what the minimap has
 *  not shown yet counts as open until it turns out otherwise.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_CityMap_H
#define PokemonAutomation_PokemonLZA_CityMap_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
#include "VideoGames/PokemonLZA/Inference/Map/PokemonLZA_MinimapReader.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


class LumioseMap;


//  In metres: on the map of the city from its north west corner. As long as the
//  player's place in the city is not known, from where the map began: at their
//  first place, or at the first place after a jump (a fast travel, a door).
struct CityPoint{
    double east = 0;
    double south = 0;

    bool operator==(const CityPoint& other) const = default;
};

double distance(const CityPoint& from, const CityPoint& to);

//  Degrees from `from` to `to`: 0 = north, 90 = east.
double bearing(const CityPoint& from, const CityPoint& to);

//  The place `metres` away from `from` in the direction `degrees`.
CityPoint moved(const CityPoint& from, double degrees, double metres);


struct CityRoute{
    //  From the player to the goal, a point per metre or a few.
    std::vector<CityPoint> points;
    //  In metres.
    double length = 0;
    //  Metres that go through what the map shows as closed, away from the goal:
    //  with more than 0, no open way is known.
    double through_walls = 0;
    double wall_at_goal = 0;
    double goal_radius = 0;
    //  Looked for in the wide box around both ends, not only in the narrow one.
    bool wide = false;
};

//  Where to look for a way. Both boxes together take some 150 ms when there is
//  no open way in them.
enum class RouteSearch{
    NARROW,
    WIDE,
    NARROW_THEN_WIDE,   //  Wide only when the narrow box has no open way.
};


class CityMap{
public:
    //  Metres from the first place in every direction: more than the city.
    static constexpr int REACH = 1060;

    //  Most goals are a door or stand in front of one: up to so many metres
    //  from the goal a building may be the one with the goal in it.
    static constexpr double WALL_AT_GOAL = 6;
    static constexpr double GOAL_RADIUS = 10;

    CityMap();

    //  Forgets all of it.
    void clear();

    //  Begins again with the known streets of the city, the player at `player`.
    //  `city` has to outlive this map.
    void start_in_city(const LumioseMap& city, const CityPoint& player);
    bool in_city() const{
        return m_city != nullptr;
    }
    //  The player turned up at another place of the same map: a fast travel.
    void set_player(const CityPoint& player);

    //  How much of the square around the player, `reach` metres to each side,
    //  the known map draws as a building: all of it on a roof. 0 outside the city.
    double building_around(int reach) const;

    //  Adds what the minimap shows, and finds the player by it. False, and
    //  nothing is added, when the view fits nothing near the last place.
    //  `moved`: how far the player should have come since the last add(). It
    //  only decides between places that fit alike: along a street without a
    //  corner in sight every place does.
    bool add(const MinimapView& view, const CityPoint& moved = {});

    //  The player's place at the last add().
    const CityPoint& player() const{
        return m_player;
    }
    bool empty() const{
        return !m_started;
    }

    MinimapGround ground(const CityPoint& point) const;

    //  Something the minimap does not show stopped a run from `from` in the
    //  direction `degrees`: a hedge, a car.
    void block(const CityPoint& from, double degrees, double half_width);
    //  Forgets the places closed by block().
    void unblock_all();
    bool blocked(const CityPoint& point) const;

    //  The first gate of a zone's border that `route` goes through, at most
    //  `reach` metres along it.
    std::optional<CityPoint> gate_on(const CityRoute& route, double reach) const;
    //  The two places lie on different sides of the border at `gate`.
    bool across_gate(const CityPoint& gate, const CityPoint& from, const CityPoint& to) const;
    //  The gate at `point` does not open: its border is a wall from now on.
    void close_gate(const CityPoint& point);
    //  The story may have opened them since.
    void open_gates();

    //  Places on `ground` that can be reached from the player without a wall,
    //  at least `least` metres away on foot, the nearest first; one per square
    //  of `apart` metres.
    std::vector<CityPoint> places_on(MinimapGround ground, double least, double apart) const;

    //  The best known way from the player to `goal`. The end of it may lie in a
    //  building: many goals are doors.
    //  A metre of the building around it costs `wall_at_goal`.
    CityRoute route_to(
        const CityPoint& goal, double wall_at_goal = WALL_AT_GOAL, double goal_radius = GOAL_RADIUS,
        RouteSearch search = RouteSearch::NARROW_THEN_WIDE
    ) const;

    //  The farthest point of `route`, at most `reach` metres ahead, that the
    //  player can run to in a straight line.
    CityPoint next_on(const CityRoute& route, double reach) const;

private:
    static constexpr size_t SIDE = 2 * REACH + 1;

    static bool inside(int east, int south);
    static size_t index(int east, int south);

    //  The share of `seen` that fits the map with the player at (east, south).
    //  Below 0 when too little of it is known there.
    struct Landmarks;
    double fit(const Landmarks& seen, int east, int south) const;
    std::optional<CityPoint> find_player(const MinimapView& view, const CityPoint& expected) const;

    //  The known gate that (east, south) belongs to.
    std::optional<size_t> gate_near(double east, double south, double reach) const;
    //  The direction of the border there, in radians from east to south.
    double border_at(const CityPoint& gate) const;
    //  In the opening of a gate that does not open.
    bool in_closed_gate(int east, int south) const;
    //  What the player ran into, the border of a zone or a gate that does not open.
    bool stops_the_player(const CityPoint& point) const;
    //  From such a place to the nearest one beside it.
    double metres_to_open(const CityPoint& point) const;

    //  What a metre there costs, 1 = a metre of open street.
    double cost(int east, int south) const;
    //  The same on a way to `goal`, which may lie in a building.
    double cost_on_way(const CityPoint& point, const CityPoint& goal, double wall_at_goal, double goal_radius) const;
    //  Looks at most `margin` metres outside the box around the player and the goal.
    CityRoute search_route(const CityPoint& goal, double wall_at_goal, double goal_radius, int margin) const;

    //  The minimap draws a wall there that is none.
    bool passage(int east, int south) const;

    bool m_started = false;
    //  None as long as the player's place in the city is not known.
    const LumioseMap* m_city = nullptr;
    CityPoint m_player;
    //  MinimapGround in the low bits, BLOCKED on top.
    std::vector<uint8_t> m_cells;

    struct Gate{
        CityPoint place;
        bool open = true;
        double border = 0;  //  border_at() of a closed one.
    };
    std::vector<Gate> m_gates;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
