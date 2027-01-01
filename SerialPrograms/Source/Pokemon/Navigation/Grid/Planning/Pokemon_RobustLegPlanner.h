/*  Robust Leg Planner
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Plans walks whose open legs may go a tile short or long. A leg to a wall
 *  is walked until the player stops; an open leg is walked for its tiles'
 *  worth of time and may end a few tiles either way. The planner searches
 *  over the sets of places the player may stand on after each leg, and
 *  later walls bring them back together, so the plan reaches the goal from
 *  every place the player may be.
 *
 *  A step model is a class with:
 *
 *      using State = ...;      //  where the player is: comparable with ==
 *      using StateLess = ...;  //  a strict order of State, for sets of them:
 *                              //  std::less<State> for TilePos and MapPlace
 *      std::optional<State> step(const State& state, Direction direction) const;
 *      size_t step_tiles(const State& from, const State& to) const;
 *      bool held_at(const State& state, Direction direction) const;
 *      bool wild(const State& state) const;
 *      bool wander(const State& state) const;
 *
 *  step() is where one step `direction` lands, or nothing if the player is
 *  stopped. step_tiles() is how many tiles that step counts (a ledge hop
 *  counts 2). held_at() is whether the player, stopped, stays put however
 *  long the button is held (a wall); a stop that isn't held (a door, an exit
 *  off the maps) makes a leg the planner can't tell the end of, and it is
 *  not used. wild() is a place where a wild battle may stop the walk (tall
 *  grass); wander() one where someone wanders.
 *
 *  Warps and game actions (doors, Surf, spin tiles) are not legs: a stop
 *  that isn't held is never used, so a plan never crosses a warp. Callers
 *  plan each stretch between warps on its own. The step model here and the
 *  one of Pokemon_LegPlanner.h (press(), Step<State>) describe the same
 *  world rules for two planners; a game writes one adapter for each.
 *
 */

#ifndef PokemonAutomation_Pokemon_RobustLegPlanner_H
#define PokemonAutomation_Pokemon_RobustLegPlanner_H

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <queue>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>
#include "Pokemon/Navigation/Grid/Maps/Pokemon_Grid.h"

namespace PokemonAutomation{
namespace Pokemon{


//  A leg of a robust plan: walk `direction` for `tiles` tiles, or until
//  stopped if `to_wall`. `after` lists every place the player may stand on
//  once the leg is done.
template <typename State>
struct RobustLeg{
    Direction direction = Direction::NORTH;
    size_t tiles = 0;           //  tiles travelled; a ledge hop counts 2
    bool to_wall = false;
    std::vector<State> after;
    //  An open leg held for its tiles' time instead of tapped a tile at a
    //  time (RobustLegCosts::hold_open_legs). A held leg is never joined
    //  with the next one the same way: each is its own hold.
    bool held = false;
};


//  The weights of a robust plan and the limits of its search.
struct RobustLegCosts{
    int per_tile = 1;
    int per_wild_tile = 4;      //  extra for each wild tile entered
    int per_wander_tile = 3;    //  extra for each tile entered where someone wanders
    int per_leg = 8;
    int leg_not_at_wall = 50;   //  extra for a leg that stops in the open
    //  An open leg of n tiles may end open_error + n / open_error_per tiles
    //  short or long. open_error_per 0 adds no growth: every open leg is
    //  off by open_error at most, and by nothing if open_error is 0 too.
    int open_error = 1;
    int open_error_per = 5;
    //  Open legs this many tiles or shorter land exactly. 0 keeps every
    //  open leg uncertain.
    int exact_open_tiles = 0;
    //  Extra per tile of an open leg: its timing error grows with its length.
    int per_open_tile = 0;
    //  Open legs that may end off (longer than exact_open_tiles) are held
    //  for their time (RobustLeg::held), not tapped, and pay no
    //  per_open_tile: no such leg is planned whose possible ends past its
    //  shortest enter a wild or wander place or hop a ledge, so a long or
    //  short hold meets nothing a tap would not have.
    bool hold_open_legs = false;
    //  Extra per wild place an open leg enters, on top of per_wild_tile: a
    //  wild battle loses an open leg's count, while a leg to a wall just
    //  walks to the wall again.
    int per_open_wild_tile = 0;
    //  Reject legs that run along where someone wanders (two such places in a
    //  row, the leg's start among them). When false, wander tiles only pay
    //  per_wander_tile.
    bool forbid_along_wander = true;
    int max_open_tiles = 12;    //  longest open leg to consider
    size_t max_spread = 5;      //  most places the player may be on after a leg
    //  Most sets of places to search before giving up. The search is over
    //  sets, not places, so it grows far faster than the map.
    size_t max_searched = 20000;
};


//  The cheapest legs that take the player from any of `from` to places that
//  all satisfy `goal`, even if every open leg ends up to its error off.
//  Legs that run along where someone wanders (two such places in a row, the
//  leg's start among them) are not used. Nothing if no such plan exists, or
//  none is found within `costs.max_searched` sets.
template <typename Model>
std::optional<std::vector<RobustLeg<typename Model::State>>> plan_robust_legs(
    const Model& model,
    std::vector<typename Model::State> from,
    const std::function<bool(const typename Model::State&)>& goal,
    const RobustLegCosts& costs
);

//  What plan_robust_legs() charges for walking `legs` from any of `from`,
//  each leg from the places the one before may end on. A leg it would not
//  plan costs its tiles and legs without wild or wander tiles.
template <typename Model>
long long robust_legs_cost(
    const Model& model,
    std::vector<typename Model::State> from,
    const std::vector<RobustLeg<typename Model::State>>& legs,
    const RobustLegCosts& costs
);



namespace RobustLegPlannerInternal{

template <typename LegModel, typename Enable = void>
struct DefaultRobustStateLess{
    using type = std::less<typename LegModel::State>;
};
template <typename LegModel>
struct DefaultRobustStateLess<LegModel, std::void_t<typename LegModel::StateLess>>{
    using type = typename LegModel::StateLess;
};

} // namespace RobustLegPlannerInternal


//  Adapts a Pokemon_LegPlanner.h step model (`press()` / `Step<State>`) to
//  the Pokemon_RobustLegPlanner.h model interface so a game can share one
//  step model between both planners.
//
//  Warps and non-zero actions are treated as unheld stops so robust plans
//  remain single-stretch walks without crossing warps or actions.
//
//  Optional LegModel members used when present:
//    - `using StateLess = ...;` (defaults to `std::less<State>`)
//    - `size_t step_tiles(const State& from, const State& to) const;` (defaults to 1)
//    - `bool wild(const State& state) const;` (defaults to `wild_fn(state)` if given, else false)
//    - `bool wander(const State& state) const;` (defaults to `wander_fn(state)` if given, else false)
template <
    typename LegModel,
    typename StateLessType = typename RobustLegPlannerInternal::DefaultRobustStateLess<LegModel>::type
>
class RobustModelFromLegModel{
public:
    using State = typename LegModel::State;
    using StateLess = StateLessType;

    explicit RobustModelFromLegModel(
        const LegModel& model,
        std::function<bool(const State&)> wander_fn = {},
        std::function<bool(const State&)> wild_fn = {},
        std::function<size_t(const State&, const State&)> step_tiles_fn = {}
    )
        : m_model(model)
        , m_wander_fn(std::move(wander_fn))
        , m_wild_fn(std::move(wild_fn))
        , m_step_tiles_fn(std::move(step_tiles_fn))
    {}

    std::optional<State> step(const State& state, Direction direction) const{
        const auto s = m_model.press(state, direction);
        if (!s || s->action != 0 || s->warped){
            return std::nullopt;
        }
        return s->next;
    }
    size_t step_tiles(const State& from, const State& to) const{
        if (m_step_tiles_fn){
            return m_step_tiles_fn(from, to);
        }
        if constexpr (requires { m_model.step_tiles(from, to); }){
            return m_model.step_tiles(from, to);
        }else{
            return 1;
        }
    }
    bool held_at(const State& state, Direction direction) const{
        const auto s = m_model.press(state, direction);
        if (s && (s->action != 0 || s->warped)){
            return false;
        }
        return m_model.held_at(state, direction);
    }
    bool wild(const State& state) const{
        if (m_wild_fn){
            return m_wild_fn(state);
        }
        if constexpr (requires { m_model.wild(state); }){
            return m_model.wild(state);
        }else{
            return false;
        }
    }
    bool wander(const State& state) const{
        if (m_wander_fn){
            return m_wander_fn(state);
        }
        if constexpr (requires { m_model.wander(state); }){
            return m_model.wander(state);
        }else{
            return false;
        }
    }

private:
    const LegModel& m_model;
    std::function<bool(const State&)> m_wander_fn;
    std::function<bool(const State&)> m_wild_fn;
    std::function<size_t(const State&, const State&)> m_step_tiles_fn;
};


namespace RobustLegPlannerInternal{

//  Most steps a leg to a wall may take. No map is this long; a model whose
//  steps loop (edge connections that come back round, or a model bug)
//  would otherwise slide forever.
inline constexpr size_t MAX_STEPS_TO_WALL = 1024;

//  Where the player stops walking `direction` until stopped.
template <typename State>
struct WallHit{
    State stop;
    size_t tiles = 0;
    bool held = false;
};
//  Walks `direction` from `from` until the player is stopped. A walk that
//  is not stopped within MAX_STEPS_TO_WALL steps is not held.
template <typename Model>
WallHit<typename Model::State> slide_to_wall(const Model& model, const typename Model::State& from, Direction direction){
    WallHit<typename Model::State> hit{from};
    for (size_t steps = 0; steps < MAX_STEPS_TO_WALL; steps++){
        const auto next = model.step(hit.stop, direction);
        if (!next){
            hit.held = model.held_at(hit.stop, direction);
            return hit;
        }
        hit.tiles += model.step_tiles(hit.stop, *next);
        hit.stop = *next;
    }
    return hit;
}

//  How many tiles an open leg of `tiles` tiles may end short or long.
inline int open_leg_error(int tiles, const RobustLegCosts& costs){
    if (tiles <= costs.exact_open_tiles){
        return 0;
    }
    if (costs.open_error_per <= 0){
        return costs.open_error;
    }
    return costs.open_error + tiles / costs.open_error_per;
}

//  Where `from` ends up after `tiles` tiles `direction`, stopping early
//  where it is held, and the wild and wander tiles it enters. Nothing if a
//  step is stopped where the player is not held.
template <typename State>
struct Stepped{
    State end;
    int wild = 0;
    int wander = 0;
    bool along_wander = false;
};
//  Steps `from` up to `tiles` tiles `direction` (see Stepped).
template <typename Model>
std::optional<Stepped<typename Model::State>> step_tiles(const Model& model, typename Model::State from, Direction direction, int tiles){
    Stepped<typename Model::State> stepped{from};
    int travelled = 0;
    bool in_wander = model.wander(from);
    while (travelled < tiles){
        const auto next = model.step(from, direction);
        if (!next){
            if (!model.held_at(from, direction)){
                return std::nullopt;
            }
            break;
        }
        travelled += (int)model.step_tiles(from, *next);
        stepped.wild += model.wild(*next) ? 1 : 0;
        const bool next_wander = model.wander(*next);
        if (next_wander){
            stepped.wander++;
            stepped.along_wander |= in_wander;
        }
        in_wander = next_wander;
        from = *next;
    }
    stepped.end = from;
    return stepped;
}

//  Prefixes for each count from 1 to `most`, in one walk: when `by_tiles` is
//  true (a timed hold), counts tile distance (a ledge hop counts 2); when
//  false (tapped), counts presses (a ledge hop is 1 tap).
template <typename Model>
std::vector<std::optional<Stepped<typename Model::State>>> step_prefixes(
    const Model& model, typename Model::State from, Direction direction, int most, bool by_tiles
){
    std::vector<std::optional<Stepped<typename Model::State>>> out;
    Stepped<typename Model::State> stepped{from};
    int travelled = 0;
    bool in_wander = model.wander(from);
    while ((int)out.size() < most){
        const auto next = model.step(from, direction);
        if (!next){
            stepped.end = from;
            std::optional<Stepped<typename Model::State>> last;
            if (model.held_at(from, direction)){
                last = stepped;
            }
            out.resize((size_t)most, last);
            break;
        }
        travelled += by_tiles ? (int)model.step_tiles(from, *next) : 1;
        stepped.wild += model.wild(*next) ? 1 : 0;
        const bool next_wander = model.wander(*next);
        if (next_wander){
            stepped.wander++;
            stepped.along_wander |= in_wander;
        }
        in_wander = next_wander;
        from = *next;
        stepped.end = from;
        while ((int)out.size() < std::min(travelled, most)){
            out.push_back(stepped);
        }
    }
    return out;
}

//  The places a search meets, by number, and where each walk from one of them
//  goes. The sets searched are made of the same few places over and over, so
//  each walk is worked out once.
template <typename Model>
class PlaceWalks{
public:
    using State = typename Model::State;
    //  Places by number, in ascending order, each once.
    using Places = std::vector<int>;

    //  To the wall, and the wild and wander tiles on the way.
    struct Wall{
        int stop = 0;
        size_t tiles = 0;
        bool held = false;
        int wild = 0;
        int wander = 0;
        bool along_wander = false;
    };
    //  A number of tiles that way. `end` is -1 if a step is stopped where the
    //  player is not held.
    struct Reach{
        int end = -1;
        int wild = 0;
        int wander = 0;
        bool along_wander = false;
    };

    //  `longest`: the most tiles of an open leg to expect, its error added.
    PlaceWalks(const Model& model, int longest) : m_model(model), m_longest(longest) {}

    int number(const State& state){
        const auto [iter, added] = m_numbers.try_emplace(state, (int)m_states.size());
        if (added){
            m_states.push_back(state);
            m_walks.emplace_back();
        }
        return iter->second;
    }
    Places numbers(const std::vector<State>& states){
        Places places;
        for (const State& state : states){
            places.push_back(number(state));
        }
        normalize(places);
        return places;
    }
    //  In the order of StateLess.
    std::vector<State> states(const Places& places) const{
        std::vector<State> out;
        for (int place : places){
            out.push_back(m_states[(size_t)place]);
        }
        std::sort(out.begin(), out.end(), typename Model::StateLess());
        return out;
    }
    const State& state(int place) const{
        return m_states[(size_t)place];
    }
    static void normalize(Places& places){
        std::sort(places.begin(), places.end());
        places.erase(std::unique(places.begin(), places.end()), places.end());
    }

    Wall wall(int place, Direction direction){
        if (const std::optional<Wall>& known = m_walks[(size_t)place][(size_t)direction].wall){
            return *known;
        }
        const State from = state(place);
        const WallHit<State> hit = slide_to_wall(m_model, from, direction);
        Wall wall;
        wall.stop = number(hit.stop);
        wall.tiles = hit.tiles;
        wall.held = hit.held;
        if (hit.held){
            if (const auto stepped = step_tiles(m_model, from, direction, (int)hit.tiles)){
                wall.wild = stepped->wild;
                wall.wander = stepped->wander;
                wall.along_wander = stepped->along_wander;
            }
        }
        m_walks[(size_t)place][(size_t)direction].wall = wall;
        return wall;
    }
    //  step_prefixes() for each count from 1 to `most` or further. Good until
    //  the next call.
    const std::vector<Reach>& reaches(int place, Direction direction, int most, bool by_tiles){
        const auto known = [&]() -> std::vector<Reach>&{
            return m_walks[(size_t)place][(size_t)direction].reaches[by_tiles ? 1 : 0];
        };
        if ((int)known().size() < most){
            std::vector<Reach> reaches;
            const State from = state(place);
            for (const auto& stepped : step_prefixes(m_model, from, direction, std::max(most, m_longest), by_tiles)){
                reaches.push_back(stepped
                    ? Reach{number(stepped->end), stepped->wild, stepped->wander, stepped->along_wander}
                    : Reach{});
            }
            known() = std::move(reaches);
        }
        return known();
    }

private:
    struct Walks{
        std::optional<Wall> wall;
        std::array<std::vector<Reach>, 2> reaches;      //  tapped, timed
    };

    const Model& m_model;
    const int m_longest;
    std::map<State, int, typename Model::StateLess> m_numbers;
    std::vector<State> m_states;
    std::vector<std::array<Walks, 4>> m_walks;          //  by Direction
};

//  Whether a held leg's possible ends, `count` of them from the shortest,
//  meet nothing past the shortest that a tap would not: no wild or wander
//  place, no ledge hop.
template <typename Model>
bool held_ends_safe(const Model& model, const PlaceWalks<Model>& walks, const int* ends, size_t count){
    for (size_t i = 1; i < count; i++){
        const auto& end = walks.state(ends[i]);
        if (model.step_tiles(walks.state(ends[i - 1]), end) > 1 || model.wild(end) || model.wander(end)){
            return false;
        }
    }
    return true;
}

//  A leg out of a set of places: where every one of them ends, and its cost.
struct Expansion{
    long long cost = 0;
    Direction direction = Direction::NORTH;
    size_t tiles = 0;
    bool to_wall = false;
    bool held = false;
    //  A held leg that may end somewhere unsafe (held_ends_safe()): not to
    //  be used, though a longer one may be.
    bool unsafe = false;
    std::vector<int> after;     //  place by place, not normalized
};

//  To the wall: every place walks until stopped. False unless each is held,
//  and one moves.
template <typename Model>
bool to_wall_leg(
    PlaceWalks<Model>& walks, const std::vector<int>& places, Direction direction, const RobustLegCosts& costs,
    Expansion& expansion
){
    size_t longest = 0;
    int wild = 0;
    int wander = 0;
    expansion.after.clear();
    for (int place : places){
        const auto wall = walks.wall(place, direction);
        if (!wall.held || (costs.forbid_along_wander && wall.along_wander)){
            return false;
        }
        wild = std::max(wild, wall.wild);
        wander = std::max(wander, wall.wander);
        longest = std::max(longest, wall.tiles);
        expansion.after.push_back(wall.stop);
    }
    if (longest == 0){
        return false;
    }
    expansion.cost = (long long)costs.per_leg + (long long)costs.per_tile * longest
        + (long long)costs.per_wild_tile * wild + (long long)costs.per_wander_tile * wander;
    expansion.direction = direction;
    expansion.tiles = longest;
    expansion.to_wall = true;
    expansion.held = false;
    expansion.unsafe = false;
    return true;
}

//  Open: about `tiles` tiles, give or take the error. False if any possible
//  end is stopped where the player is not held. A held leg whose ends may be
//  unsafe is marked so (Expansion::unsafe).
template <typename Model>
bool open_leg(
    const Model& model, PlaceWalks<Model>& walks, const std::vector<int>& places, Direction direction, int tiles,
    const RobustLegCosts& costs, Expansion& expansion
){
    int wild = 0;
    int wander = 0;
    const int error = open_leg_error(tiles, costs);
    const bool held = costs.hold_open_legs && error > 0;
    expansion.after.clear();
    expansion.unsafe = false;
    for (int place : places){
        const size_t first = expansion.after.size();
        const auto& reaches = walks.reaches(place, direction, tiles + error, held);
        for (int n = std::max(1, tiles - error); n <= tiles + error; n++){
            const auto& reach = reaches[(size_t)n - 1];
            if (reach.end < 0 || (costs.forbid_along_wander && reach.along_wander)){
                return false;
            }
            wild = std::max(wild, reach.wild);
            wander = std::max(wander, reach.wander);
            expansion.after.push_back(reach.end);
        }
        if (held && !held_ends_safe(model, walks, expansion.after.data() + first, expansion.after.size() - first)){
            expansion.unsafe = true;
        }
    }
    const int per_open_tile = held ? 0 : costs.per_open_tile;
    expansion.cost = (long long)costs.per_leg + costs.leg_not_at_wall
        + (long long)(costs.per_tile + per_open_tile) * tiles
        + (long long)(costs.per_wild_tile + costs.per_open_wild_tile) * wild + (long long)costs.per_wander_tile * wander;
    expansion.direction = direction;
    expansion.tiles = (size_t)tiles;
    expansion.to_wall = false;
    expansion.held = held;
    return true;
}

//  Whether `next` walks on as one hold with `prev`: both open and tapped,
//  the same way.
template <typename Leg, typename NextLeg>
bool joins(const Leg& prev, const NextLeg& next){
    return prev.direction == next.direction && !prev.to_wall && !prev.held && !next.held;
}

//  Joins an open leg with the next one the same way: they are one hold.
template <typename State>
std::vector<RobustLeg<State>> consolidate(const std::vector<RobustLeg<State>>& legs){
    std::vector<RobustLeg<State>> consolidated;
    for (const RobustLeg<State>& leg : legs){
        if (!consolidated.empty() && joins(consolidated.back(), leg)){
            consolidated.back().tiles += leg.tiles;
            consolidated.back().to_wall = leg.to_wall;
            consolidated.back().after = leg.after;
        }else{
            consolidated.push_back(leg);
        }
    }
    return consolidated;
}

//  The way back: the direction opposite `direction`.
inline Direction opposite(Direction direction){
    return Direction(((int)direction + 2) % 4);
}

//  Dijkstra over sets of places the player may stand on.
template <typename Model>
class Search{
public:
    using State = typename Model::State;
    using Places = typename PlaceWalks<Model>::Places;

    Search(const Model& model, const RobustLegCosts& costs)
        : m_model(model)
        , m_costs(costs)
        , m_walks(model, costs.max_open_tiles + open_leg_error(costs.max_open_tiles, costs))
        , m_index(0, NodeHash{&m_nodes}, NodeEqual{&m_nodes})
    {}

    std::optional<std::vector<RobustLeg<State>>> run(const std::vector<State>& start, const std::function<bool(const State&)>& goal){
        m_nodes.push_back(Node{.places = m_walks.numbers(start)});
        m_index.insert(START);
        m_queue.emplace(0, START);
        size_t searched = 0;
        while (!m_queue.empty()){
            const auto [cost, at] = m_queue.top();
            m_queue.pop();
            Node& node = m_nodes[at];
            if (node.done || node.cost != cost){
                continue;
            }
            node.done = true;
            if (++searched > m_costs.max_searched){
                return std::nullopt;
            }
            if (std::all_of(node.places.begin(), node.places.end(), [&](int place){ return goal(m_walks.state(place)); })){
                return consolidate(legs_to(at));
            }
            expand(at);
        }
        return std::nullopt;
    }

private:
    //  A set of places, the cheapest way to it found so far, and the leg that
    //  ends it.
    struct Node{
        Places places;
        long long cost = 0;
        size_t parent = 0;
        size_t tiles = 0;
        Direction direction = Direction::NORTH;
        bool to_wall = false;
        bool held = false;
        bool done = false;
    };
    static constexpr size_t START = 0;      //  in m_nodes

    //  Nodes are found by their places.
    struct NodeHash{
        const std::vector<Node>* nodes;
        size_t operator()(size_t node) const{
            uint64_t hash = 0;
            for (int place : (*nodes)[node].places){
                hash = (hash ^ (uint64_t)place) * 0x9e3779b97f4a7c15u;
                hash ^= hash >> 32;
            }
            return (size_t)hash;
        }
    };
    struct NodeEqual{
        const std::vector<Node>* nodes;
        bool operator()(size_t a, size_t b) const{
            return (*nodes)[a].places == (*nodes)[b].places;
        }
    };
    using Entry = std::pair<long long, size_t>;     //  cost, node
    struct EntryGreater{
        bool operator()(const Entry& a, const Entry& b) const{
            return a.first > b.first;
        }
    };

    void expand(size_t from){
        const Places places = m_nodes[from].places;
        Expansion wall;
        Expansion open;
        for (Direction direction : ALL_DIRECTIONS){
            const bool walled = to_wall_leg(m_walks, places, direction, m_costs, wall);
            if (walled){
                relax(from, wall);
            }
            //  A held leg unsafe at one length may be safe at a longer one.
            for (int tiles = 1; tiles <= m_costs.max_open_tiles; tiles++){
                if (!open_leg(m_model, m_walks, places, direction, tiles, m_costs, open)){
                    break;
                }
                //  An open leg that ends where the leg to the wall does is
                //  that leg: it is held until the wall stops the player.
                if (walled && wall.tiles == open.tiles && wall.after == open.after){
                    continue;
                }
                if (!open.unsafe){
                    relax(from, open);
                }
            }
        }
    }

    //  Only the start may be wider than costs.max_spread: every leg must
    //  bring the player within it.
    void relax(size_t from, const Expansion& leg){
        long long total = m_nodes[from].cost + leg.cost;
        if (from != START){
            const Node& arrived = m_nodes[from];
            //  A run to a wall and back after a tapped leg along the same axis:
            //  the taps left the player on a known tile, so running past it
            //  and back adds a turn for nothing. From the start, after a leg
            //  to a wall, or after a perpendicular tapped leg it is how a long
            //  leg is made fast and exact.
            if (arrived.to_wall && arrived.parent != START && leg.direction == opposite(arrived.direction)){
                const Node& before = m_nodes[arrived.parent];
                if (!before.to_wall && (before.direction == arrived.direction || before.direction == leg.direction)){
                    return;
                }
            }
            if (joins(arrived, leg)){
                total -= m_costs.per_leg;
            }
        }
        Places next = leg.after;
        PlaceWalks<Model>::normalize(next);
        if (next.size() > m_costs.max_spread || next == m_nodes[from].places){
            return;
        }
        //  Found by its places, so it goes in first, and out again if they
        //  have a node.
        m_nodes.push_back(Node{.places = std::move(next)});
        const auto [iter, added] = m_index.insert(m_nodes.size() - 1);
        if (!added){
            m_nodes.pop_back();
            if (m_nodes[*iter].cost <= total){
                return;
            }
        }
        Node& node = m_nodes[*iter];
        node.cost = total;
        node.parent = from;
        node.tiles = leg.tiles;
        node.direction = leg.direction;
        node.to_wall = leg.to_wall;
        node.held = leg.held;
        node.done = false;
        m_queue.emplace(total, *iter);
    }

    std::vector<RobustLeg<State>> legs_to(size_t end) const{
        std::vector<RobustLeg<State>> legs;
        for (size_t at = end; at != START; at = m_nodes[at].parent){
            const Node& node = m_nodes[at];
            RobustLeg<State> leg;
            leg.direction = node.direction;
            leg.tiles = node.tiles;
            leg.to_wall = node.to_wall;
            leg.after = m_walks.states(node.places);
            leg.held = node.held;
            legs.push_back(std::move(leg));
        }
        std::reverse(legs.begin(), legs.end());
        return legs;
    }

    const Model& m_model;
    const RobustLegCosts& m_costs;
    PlaceWalks<Model> m_walks;
    std::vector<Node> m_nodes;
    std::unordered_set<size_t, NodeHash, NodeEqual> m_index;
    std::priority_queue<Entry, std::vector<Entry>, EntryGreater> m_queue;
};

} // namespace RobustLegPlannerInternal



template <typename Model>
std::optional<std::vector<RobustLeg<typename Model::State>>> plan_robust_legs(
    const Model& model,
    std::vector<typename Model::State> from,
    const std::function<bool(const typename Model::State&)>& goal,
    const RobustLegCosts& costs
){
    return RobustLegPlannerInternal::Search<Model>(model, costs).run(from, goal);
}

template <typename Model>
long long robust_legs_cost(
    const Model& model,
    std::vector<typename Model::State> from,
    const std::vector<RobustLeg<typename Model::State>>& legs,
    const RobustLegCosts& costs
){
    using State = typename Model::State;
    long long total = 0;
    RobustLegPlannerInternal::PlaceWalks<Model> walks(model, /*longest=*/0);
    std::vector<int> places = walks.numbers(from);
    RobustLegPlannerInternal::Expansion expansion;
    const RobustLeg<State>* previous = nullptr;
    for (const RobustLeg<State>& leg : legs){
        const bool planned = leg.to_wall
            ? RobustLegPlannerInternal::to_wall_leg(walks, places, leg.direction, costs, expansion)
            : RobustLegPlannerInternal::open_leg(model, walks, places, leg.direction, (int)leg.tiles, costs, expansion);
        long long cost = (long long)costs.per_leg + (long long)costs.per_tile * (long long)leg.tiles;
        if (!leg.to_wall){
            cost += costs.leg_not_at_wall + (long long)costs.per_open_tile * (long long)leg.tiles;
        }
        if (planned){
            cost = expansion.cost;
        }
        if (previous != nullptr && RobustLegPlannerInternal::joins(*previous, leg)){
            cost -= costs.per_leg;
        }
        total += cost;
        places = walks.numbers(leg.after);
        previous = &leg;
    }
    return total;
}



} // namespace Pokemon
} // namespace PokemonAutomation
#endif
