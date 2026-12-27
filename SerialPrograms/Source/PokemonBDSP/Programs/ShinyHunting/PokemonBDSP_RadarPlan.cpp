/*  Radar Plan
 *
 *  From: AIPlaysAll
 *
 */

#include <algorithm>
#include <array>
#include <cstdlib>
#include <limits>
#include "Common/Cpp/PrettyPrint.h"
#include "PokemonBDSP_RadarPlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


namespace{

//  In steps.
const double COST_OF_TURN = 1.5;
const double COST_OF_UNSEEN = 3;
const double COST_OF_MOVEMENT = 4;

//  A tile that moves this much, compared with the lowest that counts as a patch, is not trusted.
const double SUSPICIOUS = 0.5;

//  Patches differ in strength by up to this much by themselves.
const double OTHER_TYPE = 2.5;

//  From this many tiles of grass on, there are enough patches to leave those at the edge.
const int WIDE_GRASS = 11;

const std::array<TileOffset, 4> DIRECTIONS{TileOffset{1, 0}, TileOffset{-1, 0}, TileOffset{0, 1}, TileOffset{0, -1}};


TileOffset add(TileOffset a, TileOffset b){
    return {a.dx + b.dx, a.dy + b.dy};
}

bool is_patch(const RadarReading& reading, TileOffset tile){
    for (const RadarPatch& patch : reading.patches){
        if (patch.tile == tile){
            return true;
        }
    }
    const double motion = reading.motion_at(tile);
    if (motion < 1){
        return false;
    }
    //  Next to a tile that moves more, these are the blades of that one.
    for (int dy = -1; dy <= 1; dy++){
        for (int dx = -1; dx <= 1; dx++){
            if (reading.motion_at(add(tile, {dx, dy})) > 1.25 * motion){
                return false;
            }
        }
    }
    return true;
}

//  What it costs to walk over a tile. Negative if it can't be.
double cost_of_tile(const RadarReading& reading, const GrassArea& grass, TileOffset tile){
    if (tile.ring() > RADAR_REACH || !grass.contains(tile.dx, tile.dy) || is_patch(reading, tile)){
        return -1;
    }
    if (tile.ring() == 0){
        return 1;
    }
    const double motion = reading.motion_at(tile);
    return 1 + (motion < 0 ? COST_OF_UNSEEN : 0) + (motion >= SUSPICIOUS ? COST_OF_MOVEMENT : 0);
}

//  How far the edge of the grass is.
int room(const GrassArea& grass){
    return std::min({grass.left, grass.right, grass.up, grass.down});
}
//  How much in the middle of the grass it is.
int middle(const GrassArea& grass){
    return std::min(grass.left, grass.right) + std::min(grass.up, grass.down);
}

}


TileOffset route_end(const WalkRoute& route){
    TileOffset ret;
    for (const TileOffset& leg : route){
        ret = add(ret, leg);
    }
    return ret;
}
std::string route_to_string(const WalkRoute& route){
    std::string str;
    for (const TileOffset& leg : route){
        str += str.empty() ? "" : ", then ";
        str += leg.to_string();
    }
    return str.empty() ? "stay here" : str;
}


std::optional<WalkRoute> find_route(
    const RadarReading& reading, const GrassArea& grass,
    TileOffset from, TileOffset to
){
    if (from == to){
        return WalkRoute();
    }
    if (from.ring() > RADAR_REACH || to.ring() > RADAR_REACH || !grass.contains(to.dx, to.dy)){
        return std::nullopt;
    }

    //  The cheapest way to each tile, for each direction in which it is entered.
    struct Way{
        double cost = std::numeric_limits<double>::infinity();
        TileOffset previous;
        size_t previous_direction = 0;
        bool start = false;
    };
    std::vector<std::array<Way, 4>> ways((size_t)(RADAR_SIDE * RADAR_SIDE));
    auto ways_to = [&](TileOffset tile) -> std::array<Way, 4>&{
        return ways[(size_t)((tile.dy + RADAR_REACH) * RADAR_SIDE + tile.dx + RADAR_REACH)];
    };
    for (Way& way : ways_to(from)){
        way.cost = 0;
        way.start = true;
    }

    //  There are few tiles, so just go on until nothing gets better.
    for (bool better = true; better;){
        better = false;
        for (int y = -RADAR_REACH; y <= RADAR_REACH; y++){
            for (int x = -RADAR_REACH; x <= RADAR_REACH; x++){
                const TileOffset tile{x, y};
                //  The way ends in the patch itself.
                if (tile == to){
                    continue;
                }
                for (size_t d = 0; d < DIRECTIONS.size(); d++){
                    const TileOffset next = add(tile, DIRECTIONS[d]);
                    if (next.ring() > RADAR_REACH){
                        continue;
                    }
                    const double step = next == to ? 1 : cost_of_tile(reading, grass, next);
                    if (step < 0){
                        continue;
                    }
                    for (size_t entered = 0; entered < DIRECTIONS.size(); entered++){
                        const Way& way = ways_to(tile)[entered];
                        const double cost = way.cost + step + (entered == d || way.start ? 0 : COST_OF_TURN);
                        Way& target = ways_to(next)[d];
                        if (cost < target.cost - 1e-9){
                            target.cost = cost;
                            target.previous = tile;
                            target.previous_direction = entered;
                            better = true;
                        }
                    }
                }
            }
        }
    }

    size_t direction = 0;
    for (size_t d = 1; d < DIRECTIONS.size(); d++){
        if (ways_to(to)[d].cost < ways_to(to)[direction].cost){
            direction = d;
        }
    }
    if (ways_to(to)[direction].cost == std::numeric_limits<double>::infinity()){
        return std::nullopt;
    }

    WalkRoute route;
    TileOffset tile = to;
    size_t last_direction = DIRECTIONS.size();
    while (!(tile == from)){
        if (direction == last_direction){
            route.back() = add(route.back(), DIRECTIONS[direction]);
        }else{
            route.emplace_back(DIRECTIONS[direction]);
        }
        last_direction = direction;
        const Way& way = ways_to(tile)[direction];
        tile = way.previous;
        direction = way.previous_direction;
    }
    std::reverse(route.begin(), route.end());
    return route;
}


PatchChoice choose_patch(
    const RadarReading& reading, const GrassArea& grass,
    int smallest_ring, double usual_strength
){
    PatchChoice ret;
    if (reading.patches.empty()){
        ret.reason = "No patch was seen.";
        return ret;
    }

    //  The best first.
    std::vector<RadarPatch> patches = reading.patches;
    std::stable_sort(
        patches.begin(), patches.end(),
        [](const RadarPatch& a, const RadarPatch& b){
            return a.sparkle != b.sparkle ? a.sparkle : a.tile.ring() > b.tile.ring();
        }
    );

    const bool wide = grass.left + grass.right + 1 >= WIDE_GRASS && grass.up + grass.down + 1 >= WIDE_GRASS;
    for (const RadarPatch& patch : patches){
        ret.reason += ret.reason.empty() ? "" : " ";
        if (!patch.sparkle){
            if (patch.tile.ring() < smallest_ring){
                ret.reason += patch.tile.to_string() + " is too close.";
                continue;
            }
            if (usual_strength > 0 && (
                patch.strength > OTHER_TYPE * usual_strength || patch.strength * OTHER_TYPE < usual_strength
            )){
                ret.reason += patch.tile.to_string() + " shakes in another way ("
                    + tostr_fixed(patch.strength, 2) + ", usually " + tostr_fixed(usual_strength, 2) + ").";
                continue;
            }
            if (wide && room(grass.moved(patch.tile)) <= 0){
                ret.reason += patch.tile.to_string() + " is at the edge of the grass.";
                continue;
            }
        }
        const std::optional<WalkRoute> route = find_route(reading, grass, {0, 0}, patch.tile);
        if (!route){
            ret.reason += "There is no way to " + patch.tile.to_string() + ".";
            continue;
        }
        ret.found = true;
        ret.patch = patch;
        ret.route = *route;
        ret.reason += "Going to " + patch.to_string() + ": " + route_to_string(*route) + ".";
        return ret;
    }
    return ret;
}


WalkedShare walked_share(const WalkRoute& route, TileOffset walked){
    //  Only if all lines along this axis are as long as each other, and do not cancel out.
    auto share = [&](int TileOffset::* axis, int went) -> double{
        int length = 0;
        int planned = 0;
        for (const TileOffset& leg : route){
            const int tiles = leg.*axis;
            if (tiles == 0){
                continue;
            }
            if (length != 0 && std::abs(tiles) != length){
                return 0;
            }
            length = std::abs(tiles);
            planned += tiles;
        }
        if (length < 2 || std::abs(planned) != length){
            return 0;
        }
        return std::max((double)went / planned, 0.);
    };
    return {share(&TileOffset::dx, walked.dx), share(&TileOffset::dy, walked.dy)};
}


WalkRoute Shuffle::route() const{
    WalkRoute ret;
    for (int c = 0; c < passes; c++){
        ret.emplace_back(c % 2 == 0 ? side : TileOffset{-side.dx, -side.dy});
    }
    return ret;
}

std::optional<Shuffle> choose_shuffle(const RadarReading& reading, const GrassArea& grass, int steps){
    //  First only over tiles that can be seen to stand still.
    for (bool strict : {true, false}){
        std::optional<Shuffle> best;
        int best_score = 0;
        for (const TileOffset& direction : DIRECTIONS){
            int length = 0;
            for (int c = 1; c <= RADAR_REACH; c++){
                const TileOffset tile{direction.dx * c, direction.dy * c};
                const double cost = cost_of_tile(reading, grass, tile);
                if (cost < 0 || (strict && cost > 1)){
                    break;
                }
                length = c;
            }
            if (length == 0){
                continue;
            }
            const TileOffset side{direction.dx * length, direction.dy * length};
            int passes = (steps + length - 1) / length;
            const int gain = middle(grass.moved(side)) - middle(grass);
            if ((passes % 2 == 1) != (gain > 0)){
                passes++;
            }
            //  Long lines go wrong less often than short ones.
            const int score = 10 * length + std::max(gain, 0);
            if (score > best_score){
                best_score = score;
                best = Shuffle{side, passes};
            }
        }
        if (best){
            return best;
        }
    }
    return std::nullopt;
}


}
}
}
