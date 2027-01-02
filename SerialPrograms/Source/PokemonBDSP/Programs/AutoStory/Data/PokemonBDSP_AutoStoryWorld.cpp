/*  BDSP AutoStory - Story world
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>
#include "Common/Cpp/Exceptions.h"
#include "PokemonBDSP_AutoStoryWorld.h"
#include "PokemonBDSP_AutoStoryWalkRules.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using Pokemon::Direction;
using Pokemon::TileKind;
using Pokemon::TilePos;


namespace{

//  The way a ledge is hopped, or nothing for any other tile.
std::optional<Direction> ledge_direction(TileKind tile){
    switch (tile){
    case TileKind::LEDGE_NORTH:
        return Direction::NORTH;
    case TileKind::LEDGE_SOUTH:
        return Direction::SOUTH;
    case TileKind::LEDGE_WEST:
        return Direction::WEST;
    case TileKind::LEDGE_EAST:
        return Direction::EAST;
    case TileKind::WALL:
    case TileKind::OPEN:
    case TileKind::TALL_GRASS:
    case TileKind::WATER:
    case TileKind::DOOR:
    case TileKind::SIGN:
    case TileKind::OUTSIDE:
    case TileKind::CLOSED_NORTH:
    case TileKind::CLOSED_SOUTH:
    case TileKind::CLOSED_WEST:
    case TileKind::CLOSED_EAST:
    case TileKind::SPIN_NORTH:
    case TileKind::SPIN_SOUTH:
    case TileKind::SPIN_WEST:
    case TileKind::SPIN_EAST:
    case TileKind::STOP_SPIN:
    case TileKind::FALL_HOLE:
    case TileKind::STRENGTH_BUTTON:
    case TileKind::GATE:
        return std::nullopt;
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Unknown TileKind.");
}

} // namespace


void StoryWorld::add(std::string name, const Pokemon::MapData& map, const TilePos& offset, const TilePos& corner){
    for (const Placed& placed : m_maps){
        if (placed.name == name){
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Map placed twice: " + name);
        }
    }
    Placed placed{.name = std::move(name), .tiles = map.tiles, .occupied = {}, .wander = {}, .warps = {}, .offset = offset, .corner = corner};
    for (const Pokemon::MapObject& object : map.objects){
        if (!object.wander){
            placed.occupied.push_back({object.x, object.y});
        }else{
            placed.wander.push_back(*object.wander);
        }
    }
    for (const auto& warp : map.warps){
        placed.warps.push_back({warp.x, warp.y});
    }
    check_overlap(placed);
    Pokemon::MapData connected = map;
    connected.name = placed.name;
    connected.world = Pokemon::MapWorld{"story", offset};
    m_connected.push_back(std::move(connected));
    Pokemon::connect_by_world(m_connected);
    m_maps.push_back(std::move(placed));
    rebuild();
}

//  Map images show a border of trees past their edges, so two maps may
//  share walls with nobody on them, but nothing else.
std::optional<TilePos> StoryWorld::conflict(const Placed& map, const Placed& placed){
    const auto free_wall = [](const Placed& in, const TilePos& pos){
        return in.tiles.at(pos) == TileKind::WALL &&
            std::find(in.occupied.begin(), in.occupied.end(), pos) == in.occupied.end();
    };
    for (int y = 0; y < map.tiles.height; y++){
        for (int x = 0; x < map.tiles.width; x++){
            const TilePos other{map.offset.x + x - placed.offset.x, map.offset.y + y - placed.offset.y};
            if (map.tiles.at({x, y}) == TileKind::OUTSIDE || (placed.tiles.contains(other) && placed.tiles.at(other) == TileKind::OUTSIDE)){
                continue;
            }
            if (placed.tiles.contains(other) && (!free_wall(map, {x, y}) || !free_wall(placed, other))){
                return TilePos{x, y};
            }
        }
    }
    return std::nullopt;
}

void StoryWorld::check_overlap(const Placed& map) const{
    for (const Placed& placed : m_maps){
        if (const std::optional<TilePos> at = conflict(map, placed)){
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, std::format(
                "Map {} overlaps {} at its tile {}.", map.name, placed.name, Pokemon::to_string(*at)
            ));
        }
    }
}

void StoryWorld::rebuild(){
    TilePos low = m_maps[0].offset;
    TilePos high = low;
    for (const Placed& placed : m_maps){
        low.x = std::min(low.x, placed.offset.x);
        low.y = std::min(low.y, placed.offset.y);
        high.x = std::max(high.x, placed.offset.x + placed.tiles.width);
        high.y = std::max(high.y, placed.offset.y + placed.tiles.height);
    }
    //  Block and uncover lists are in world tiles of the old origin.
    const TilePos shift{m_origin.x - low.x, m_origin.y - low.y};
    for (std::vector<TilePos>* list : {&m_blocked, &m_uncovered}){
        for (TilePos& pos : *list){
            pos = {pos.x + shift.x, pos.y + shift.y};
        }
    }
    for (EdgeSet& set : m_edges){
        set.pos = {set.pos.x + shift.x, set.pos.y + shift.y};
    }
    m_origin = low;
    m_cells = Pokemon::Grid<Cell>{high.x - low.x, high.y - low.y, {}};
    m_cells.cells.resize((size_t)m_cells.width * m_cells.height);
    for (auto iter = m_maps.rbegin(); iter != m_maps.rend(); ++iter){
        paint(*iter, {iter->offset.x - low.x, iter->offset.y - low.y});
    }
    for (const TilePos& pos : m_blocked){
        if (Cell* blocked = cell(pos)){
            blocked->occupant = BLOCKED;
        }
    }
    for (const TilePos& pos : m_uncovered){
        if (Cell* uncovered = cell(pos)){
            uncovered->covered = false;
        }
    }
    for (const EdgeSet& set : m_edges){
        if (Cell* at = cell(set.pos)){
            at->edges[(size_t)set.direction] = set.edge;
        }
    }
}

void StoryWorld::paint(const Placed& placed, const TilePos& corner){
    for (int y = 0; y < placed.tiles.height; y++){
        for (int x = 0; x < placed.tiles.width; x++){
            if (placed.tiles.at({x, y}) != TileKind::OUTSIDE){
                Pokemon::cell_at({corner.x + x, corner.y + y}, m_cells) = Cell{true, placed.tiles.at({x, y}), NOBODY};
            }
        }
    }
    for (const TilePos& pos : placed.occupied){
        Pokemon::cell_at({corner.x + pos.x, corner.y + pos.y}, m_cells).occupant = PERSON;
    }
    for (const auto& box : placed.wander){
        for (int y = std::max(0, box.y0); y <= std::min(placed.tiles.height - 1, box.y1); y++){
            for (int x = std::max(0, box.x0); x <= std::min(placed.tiles.width - 1, box.x1); x++){
                Cell& c = Pokemon::cell_at({corner.x + x, corner.y + y}, m_cells);
                c.recovery_hazard = true;
                c.wander_hazard = true;
            }
        }
    }
    for (const auto& warp : placed.warps){
        if (placed.tiles.contains(warp)){
            Pokemon::cell_at({corner.x + warp.x, corner.y + warp.y}, m_cells).recovery_hazard = true;
        }
    }
}

const StoryWorld::Cell* StoryWorld::cell(const TilePos& pos) const{
    if (!m_cells.contains(pos) || !m_cells.at(pos).covered){
        return nullptr;
    }
    return &m_cells.at(pos);
}
StoryWorld::Cell* StoryWorld::cell(const TilePos& pos){
    if (!m_cells.contains(pos) || !m_cells.at(pos).covered){
        return nullptr;
    }
    return &Pokemon::cell_at(pos, m_cells);
}


std::optional<TileKind> StoryWorld::tile(const TilePos& pos) const{
    const Cell* found = cell(pos);
    if (found == nullptr){
        return std::nullopt;
    }
    return found->tile;
}

StoryWorld::Occupant StoryWorld::occupied(const TilePos& pos, OccupancyUse use) const{
    const Cell* found = cell(pos);
    if (found && use == OccupancyUse::WALL_RECOVERY && found->recovery_hazard){
        return PERSON;
    }
    return found == nullptr ? NOBODY : found->occupant;
}

namespace{

void add_box_tiles(std::vector<TilePos>& out, const TilePos& corner, const Pokemon::TileBox& box, int max_w, int max_h){
    const int y0 = std::max(0, box.y0);
    const int y1 = std::min(max_h - 1, box.y1);
    const int x0 = std::max(0, box.x0);
    const int x1 = std::min(max_w - 1, box.x1);
    for (int y = y0; y <= y1; y++){
        for (int x = x0; x <= x1; x++){
            out.push_back({corner.x + x, corner.y + y});
        }
    }
}

} // namespace

std::vector<TilePos> wandering_hazards(const StoryWorld& world){
    std::vector<TilePos> result;
    for (const auto& placed : world.m_maps){
        const TilePos corner{placed.offset.x - world.m_origin.x, placed.offset.y - world.m_origin.y};
        for (const auto& box : placed.wander){
            add_box_tiles(result, corner, box, placed.tiles.width, placed.tiles.height);
        }
    }
    std::sort(result.begin(), result.end(), [](const TilePos& a, const TilePos& b){
        if (a.y != b.y){
            return a.y < b.y;
        }
        return a.x < b.x;
    });
    result.erase(std::unique(result.begin(), result.end()), result.end());
    return result;
}

bool wandering_hazard(const StoryWorld& world, const TilePos& pos){
    const StoryWorld::Cell* found = world.cell(pos);
    return found != nullptr && found->wander_hazard;
}

bool recovery_hazard(const StoryWorld& world, const TilePos& pos){
    const StoryWorld::Cell* found = world.cell(pos);
    return found != nullptr && found->recovery_hazard;
}

void StoryWorld::block(const TilePos& pos){
    if (Cell* found = cell(pos)){
        found->occupant = BLOCKED;
        m_blocked.push_back(pos);
    }
}

void StoryWorld::uncover(const TilePos& pos){
    if (Cell* found = cell(pos)){
        found->covered = false;
        m_uncovered.push_back(pos);
    }
}

void StoryWorld::set_edge(const TilePos& pos, Direction direction, Edge edge){
    if (Cell* found = cell(pos)){
        found->edges[(size_t)direction] = edge;
        m_edges.push_back({pos, direction, edge});
    }
}

StoryWorld::Edge StoryWorld::edge(const TilePos& pos, Direction direction) const{
    const Cell* found = cell(pos);
    return found == nullptr ? Edge::OPEN : found->edges[(size_t)direction];
}


TilePos StoryWorld::to_world(const std::string& map, const TilePos& local) const{
    for (const Placed& placed : m_maps){
        if (placed.name == map){
            return {
                placed.offset.x - m_origin.x + local.x - placed.corner.x,
                placed.offset.y - m_origin.y + local.y - placed.corner.y,
            };
        }
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Unknown map: " + map);
}

std::optional<MapTile> StoryWorld::to_local(const TilePos& world) const{
    for (const Placed& placed : m_maps){
        const TilePos local{world.x + m_origin.x - placed.offset.x, world.y + m_origin.y - placed.offset.y};
        if (placed.tiles.contains(local) && placed.tiles.at(local) != TileKind::OUTSIDE){
            return MapTile{placed.name, {local.x + placed.corner.x, local.y + placed.corner.y}};
        }
    }
    return std::nullopt;
}



Pokemon::ConnectedMaps connected_maps(const StoryWorld& world){
    return Pokemon::ConnectedMaps(world.m_connected);
}

bool covered(const StoryWorld& world, const TilePos& pos){
    return world.tile(pos).has_value();
}

bool standable(const StoryWorld& world, const TilePos& pos){
    const std::optional<TileKind> tile = world.tile(pos);
    return tile && (*tile == TileKind::OPEN || *tile == TileKind::TALL_GRASS) && !world.occupied(pos);
}

std::optional<TilePos> step(const StoryWorld& world, const TilePos& from, Direction direction){
    if (world.edge(from, direction) != StoryWorld::Edge::OPEN){
        return std::nullopt;
    }
    const TilePos next = from.next(direction);
    if (standable(world, next)){
        return next;
    }
    const std::optional<TileKind> tile = world.tile(next);
    if (!tile || world.occupied(next) || ledge_direction(*tile) != direction){
        return std::nullopt;
    }
    const TilePos landing = next.next(direction);
    if (standable(world, landing)){
        return landing;
    }
    return std::nullopt;
}

std::vector<TilePos> leg_path(const StoryWorld& grid, TilePos from, Direction direction, size_t tiles){
    std::vector<TilePos> path;
    size_t travelled = 0;
    while (travelled < tiles){
        const std::optional<TilePos> next = step(grid, from, direction);
        if (!next){
            break;
        }
        travelled += std::abs(next->x - from.x) + std::abs(next->y - from.y);
        from = *next;
        path.push_back(from);
    }
    return path;
}

bool warp_within(const StoryWorld& world, const std::vector<TilePos>& from, Direction direction, size_t reach){
    for (TilePos pos : from){
        for (size_t i = 0; i < reach; i++){
            if (world.tile(pos.next(direction)) == TileKind::DOOR){
                return true;
            }
            const std::optional<TilePos> next = step(world, pos, direction);
            if (!next){
                break;
            }
            pos = *next;
        }
    }
    return false;
}

//  Someone standing in the way stops us too, but is no wall to stop against:
//  they may turn and talk, or walk off (r29 ran east into Mom, who talked).
bool at_wall(const StoryWorld& world, const TilePos& pos, Direction direction){
    if (world.edge(pos, direction) == StoryWorld::Edge::KEEP_OFF){
        return false;
    }
    const std::optional<TileKind> next = world.tile(pos.next(direction));
    return next && *next != TileKind::DOOR && world.occupied(pos.next(direction)) != StoryWorld::PERSON &&
        !step(world, pos, direction).has_value();
}

std::string describe(const StoryWorld& world, const TilePos& pos){
    const std::optional<MapTile> local = world.to_local(pos);
    if (!local){
        return "world " + Pokemon::to_string(pos);
    }
    return local->map + " " + Pokemon::to_string(local->pos);
}



} // namespace PokemonBDSP
} // namespace NintendoSwitch
} // namespace PokemonAutomation
