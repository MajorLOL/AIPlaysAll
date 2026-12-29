/*  BDSP AutoStory - Sinnoh
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cstdlib>
#include <format>
#include <memory>
#include <mutex>
#include <set>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Pokemon/Navigation/Grid/Maps/Pokemon_MapData.h"
#include "Pokemon/Navigation/Grid/Maps/Pokemon_MapTiles.h"
#include "PokemonBDSP_AutoStoryMaps.h"
#include "PokemonBDSP_AutoStorySinnoh.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using Pokemon::Direction;
using Pokemon::MapData;
using Pokemon::MapObject;
using Pokemon::TileBox;
using Pokemon::TileKind;
using Pokemon::TilePos;


namespace{

const char INDEX_FORMAT[] = "aiplaysall-sinnoh-index/1";
const char INDEX_SOURCE[] = "SinnohIndex/sinnoh.json";
//  The matrix of Diamond's world is made of squares of this many tiles.
constexpr int CELL_TILES = 32;

struct IndexMap{
    SinnohMap map;
    //  The squares of its rectangle that are another map's, by their first tile.
    std::vector<TilePos> others;
};

int number(const JsonValue& value){
    return (int)value.to_integer_throw(INDEX_SOURCE);
}
TilePos tile_from(const JsonArray& at, size_t first = 0){
    return {number(at[first]), number(at[first + 1])};
}
TileBox box_from(const JsonArray& at, size_t first = 0){
    return {.x0 = number(at[first]), .y0 = number(at[first + 1]), .x1 = number(at[first + 2]), .y1 = number(at[first + 3])};
}
std::vector<Direction> directions(const std::string& letters){
    std::vector<Direction> ret;
    for (const char letter : letters){
        switch (letter){
        case 'N':
            ret.push_back(Direction::NORTH);
            break;
        case 'S':
            ret.push_back(Direction::SOUTH);
            break;
        case 'W':
            ret.push_back(Direction::WEST);
            break;
        case 'E':
            ret.push_back(Direction::EAST);
            break;
        default:
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, std::string(INDEX_SOURCE) + ": no direction \"" + letters + "\".");
        }
    }
    return ret;
}
SinnohMapKind kind_from(const std::string& name){
    if (name == "city"){
        return SinnohMapKind::CITY;
    }
    if (name == "route"){
        return SinnohMapKind::ROUTE;
    }
    if (name == "cave"){
        return SinnohMapKind::CAVE;
    }
    return SinnohMapKind::BUILDING;
}

} // namespace


class SinnohIndex{
public:
    static SinnohIndex& instance(){
        static SinnohIndex index;
        return index;
    }

    const SinnohMap* map(std::string_view name) const{
        const auto found = m_maps.find(name);
        return found == m_maps.end() ? nullptr : &found->second.map;
    }
    //  The map of `maps` that a tile of Diamond's world is on.
    const std::string* owner(const std::vector<std::string>& maps, const TilePos& pos) const{
        for (const std::string& name : maps){
            if (owned_tile(name, pos) != TileKind::OUTSIDE){
                return &name;
            }
        }
        return nullptr;
    }
    bool has_row(const std::string& row) const{
        return m_rows.contains(row);
    }
    const SinnohGround* ground(const std::string& row, size_t step){
        const auto found = m_rows.find(row);
        if (found == m_rows.end() || step >= found->second.size() || found->second[step] < 0){
            return nullptr;
        }
        const size_t at = (size_t)found->second[step];
        std::lock_guard<std::mutex> lock(m_lock);
        std::unique_ptr<SinnohGround>& ground = m_grounds[at];
        if (!ground){
            ground = build(at);
            m_by_world[&ground->world()] = ground.get();
        }
        return ground.get();
    }
    const SinnohGround* ground_of(const StoryWorld& world){
        std::lock_guard<std::mutex> lock(m_lock);
        const auto found = m_by_world.find(&world);
        return found == m_by_world.end() ? nullptr : found->second;
    }
    bool doubles(int trainer) const{
        return m_doubles.contains(trainer);
    }

private:
    SinnohIndex();

    //  OUTSIDE where the tile is not on the map, or another map's.
    TileKind owned_tile(const std::string& name, const TilePos& pos) const;
    std::unique_ptr<SinnohGround> build(size_t number) const;
    void add_part(SinnohGround& ground, const std::string& part, const JsonObject& json, const TileBox& window) const;
    void add_corrections(SinnohGround& ground, const JsonObject& json) const;
    void add_people(SinnohGround& ground, const JsonObject& json) const;
    //  What the ground's world calls the map.
    std::string part_name(const std::string& name) const{
        const SinnohMap& map = m_maps.at(name).map;
        return map.has_banner() ? map.place : name;
    }

    JsonValue m_json;
    const JsonArray* m_ground_json = nullptr;
    std::map<std::string, IndexMap, std::less<>> m_maps;
    std::map<std::string, std::vector<int>> m_rows;
    std::set<int> m_doubles;

    std::mutex m_lock;
    std::vector<std::unique_ptr<SinnohGround>> m_grounds;
    std::map<const StoryWorld*, const SinnohGround*> m_by_world;
};

SinnohIndex::SinnohIndex(){
    for (const auto& [name, text] : bdsp_sinnoh_index_json()){
        m_json = parse_json(text);
        const JsonObject& root = m_json.to_object_throw(INDEX_SOURCE);
        if (root.get_string_throw("format", INDEX_SOURCE) != INDEX_FORMAT){
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, std::string(INDEX_SOURCE) + ": another format than " + INDEX_FORMAT + ".");
        }
        for (const auto& [map, value] : root.get_object_throw("maps", INDEX_SOURCE)){
            const JsonObject& json = value.to_object_throw(INDEX_SOURCE);
            IndexMap& add = m_maps[map];
            add.map.place = json.get_string_throw("place", INDEX_SOURCE);
            add.map.kind = kind_from(json.get_string_throw("kind", INDEX_SOURCE));
            add.map.origin = tile_from(json.get_array_throw("origin", INDEX_SOURCE));
            if (const JsonArray* others = json.get_array("other_cells")){
                for (const JsonValue& cell : *others){
                    add.others.push_back(tile_from(cell.to_array_throw(INDEX_SOURCE)));
                }
            }
        }
        for (const auto& [row, value] : root.get_object_throw("rows", INDEX_SOURCE)){
            std::vector<int>& steps = m_rows[row];
            for (const JsonValue& step : value.to_array_throw(INDEX_SOURCE)){
                steps.push_back(number(step));
            }
        }
        m_ground_json = &root.get_array_throw("grounds", INDEX_SOURCE);
        m_grounds.resize(m_ground_json->size());
        for (const JsonValue& ground : *m_ground_json){
            const JsonArray* trainers = ground.to_object_throw(INDEX_SOURCE).get_array("trainers");
            for (size_t i = 0; trainers != nullptr && i < trainers->size(); i++){
                const JsonArray& trainer = (*trainers)[i].to_array_throw(INDEX_SOURCE);
                if (trainer[6].to_boolean_throw(INDEX_SOURCE)){
                    m_doubles.insert(number(trainer[0]));
                }
            }
        }
    }
}

TileKind SinnohIndex::owned_tile(const std::string& name, const TilePos& pos) const{
    const IndexMap& map = m_maps.at(name);
    const TilePos local{pos.x - map.map.origin.x, pos.y - map.map.origin.y};
    const Pokemon::Grid<TileKind>& tiles = story_map(name).tiles;
    if (!tiles.contains(local)){
        return TileKind::OUTSIDE;
    }
    for (const TilePos& cell : map.others){
        if (pos.x >= cell.x && pos.x < cell.x + CELL_TILES && pos.y >= cell.y && pos.y < cell.y + CELL_TILES){
            return TileKind::OUTSIDE;
        }
    }
    return tiles.at(local);
}

//  The part of the ground that its world calls `part`: a map, or the two
//  halves of a route.
void SinnohIndex::add_part(SinnohGround& ground, const std::string& part, const JsonObject& json, const TileBox& window) const{
    std::vector<std::string> maps;
    TileBox box{.x0 = window.x1 + 1, .y0 = window.y1 + 1, .x1 = window.x0 - 1, .y1 = window.y0 - 1};
    for (const std::string& name : ground.m_maps){
        if (part_name(name) != part){
            continue;
        }
        maps.push_back(name);
        const TilePos origin = m_maps.at(name).map.origin;
        const Pokemon::Grid<TileKind>& tiles = story_map(name).tiles;
        box.x0 = std::min(box.x0, std::max(window.x0, origin.x));
        box.y0 = std::min(box.y0, std::max(window.y0, origin.y));
        box.x1 = std::max(box.x1, std::min(window.x1, origin.x + tiles.width - 1));
        box.y1 = std::max(box.y1, std::min(window.y1, origin.y + tiles.height - 1));
    }
    if (box.x1 < box.x0 || box.y1 < box.y0){
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, std::string(INDEX_SOURCE) + ": a ground has nothing of " + part + ".");
    }

    MapData cut;
    cut.name = part;
    cut.source = story_map(maps.front()).source;
    cut.tiles = Pokemon::Grid<TileKind>{box.x1 - box.x0 + 1, box.y1 - box.y0 + 1, {}};
    for (int y = box.y0; y <= box.y1; y++){
        for (int x = box.x0; x <= box.x1; x++){
            const std::string* map = owner(maps, {x, y});
            cut.tiles.cells.push_back(map == nullptr ? TileKind::OUTSIDE : owned_tile(*map, {x, y}));
        }
    }
    if (const JsonArray* tiles = json.get_array("tiles")){
        for (const JsonValue& value : *tiles){
            const JsonArray& run = value.to_array_throw(INDEX_SOURCE);
            TilePos at = tile_from(run);
            for (const char glyph : run[2].to_string_throw(INDEX_SOURCE)){
                const TilePos local{at.x++ - box.x0, at.y - box.y0};
                //  (A hole is taken off below: no more than OUTSIDE, which leaves it to others.)
                if (cut.tiles.contains(local) && cut.tiles.at(local) != TileKind::OUTSIDE && glyph != ' '){
                    const std::optional<TileKind> tile = Pokemon::tile_from_glyph(glyph);
                    if (!tile){
                        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, std::string(INDEX_SOURCE) + ": no tile \"" + glyph + "\".");
                    }
                    Pokemon::cell_at(local, cut.tiles) = *tile;
                }
            }
        }
    }
    if (const JsonArray* people = json.get_array("people")){
        for (const JsonValue& value : *people){
            const JsonArray& person = value.to_array_throw(INDEX_SOURCE);
            const TilePos at = tile_from(person, 1);
            const TilePos local{at.x - box.x0, at.y - box.y0};
            const std::string* map = owner(ground.m_maps, at);
            if (map == nullptr || part_name(*map) != part || !cut.tiles.contains(local)){
                continue;
            }
            MapObject add{.name = person[0].to_string_throw(INDEX_SOURCE), .x = local.x, .y = local.y};
            if (person.size() > 3){
                const TileBox strolls = box_from(person, 3);
                add.wander = TileBox{
                    .x0 = strolls.x0 - box.x0, .y0 = strolls.y0 - box.y0,
                    .x1 = strolls.x1 - box.x0, .y1 = strolls.y1 - box.y0,
                };
            }
            cut.objects.push_back(std::move(add));
        }
    }
    const TilePos origin = m_maps.at(maps.front()).map.origin;
    ground.m_world.add(part, cut, {box.x0, box.y0}, {box.x0 - origin.x, box.y0 - origin.y});
    ground.m_corner = {std::min(ground.m_corner.x, box.x0), std::min(ground.m_corner.y, box.y0)};
}

//  The holes, and the edges that hold the player.
void SinnohIndex::add_corrections(SinnohGround& ground, const JsonObject& json) const{
    const auto here = [&](const TilePos& pos){
        return TilePos{pos.x - ground.m_corner.x, pos.y - ground.m_corner.y};
    };
    if (const JsonArray* tiles = json.get_array("tiles")){
        for (const JsonValue& value : *tiles){
            const JsonArray& run = value.to_array_throw(INDEX_SOURCE);
            TilePos at = tile_from(run);
            for (const char glyph : run[2].to_string_throw(INDEX_SOURCE)){
                if (glyph == ' '){
                    ground.m_world.uncover(here(at));
                }
                at.x++;
            }
        }
    }
    const auto edges = [&](const std::string& key, StoryWorld::Edge edge){
        const JsonArray* list = json.get_array(key);
        for (size_t i = 0; list != nullptr && i < list->size(); i++){
            const JsonArray& tile = (*list)[i].to_array_throw(INDEX_SOURCE);
            for (const Direction direction : directions(tile[2].to_string_throw(INDEX_SOURCE))){
                ground.m_world.set_edge(here(tile_from(tile)), direction, edge);
            }
        }
    };
    edges("closed", StoryWorld::Edge::WALL);
    edges("pits", StoryWorld::Edge::KEEP_OFF);
}

void SinnohIndex::add_people(SinnohGround& ground, const JsonObject& json) const{
    const auto here = [&](const TilePos& pos){
        return TilePos{pos.x - ground.m_corner.x, pos.y - ground.m_corner.y};
    };
    if (const JsonArray* people = json.get_array("people")){
        for (const JsonValue& value : *people){
            const JsonArray& person = value.to_array_throw(INDEX_SOURCE);
            if (person.size() > 3){
                const TileBox box = box_from(person, 3);
                const TilePos low = here({box.x0, box.y0});
                const TilePos high = here({box.x1, box.y1});
                ground.m_strollers.push_back({
                    .name = person[0].to_string_throw(INDEX_SOURCE), .pos = here(tile_from(person, 1)),
                    .box = {.x0 = low.x, .y0 = low.y, .x1 = high.x, .y1 = high.y},
                });
            }
        }
    }
    if (const JsonArray* trainers = json.get_array("trainers")){
        for (const JsonValue& value : *trainers){
            const JsonArray& trainer = value.to_array_throw(INDEX_SOURCE);
            ground.m_trainers.push_back({
                .id = number(trainer[0]), .pos = here(tile_from(trainer, 1)),
                .looks = directions(trainer[3].to_string_throw(INDEX_SOURCE)), .range = number(trainer[4]),
                .expected = trainer[5].to_boolean_throw(INDEX_SOURCE), .doubles = trainer[6].to_boolean_throw(INDEX_SOURCE),
            });
        }
    }
    const auto things = [&](const std::string& key, SinnohThing thing){
        const JsonArray* list = json.get_array(key);
        for (size_t i = 0; list != nullptr && i < list->size(); i++){
            ground.m_things[thing].push_back(here(tile_from((*list)[i].to_array_throw(INDEX_SOURCE))));
        }
    };
    things("cut", SinnohThing::TREE);
    things("rock_smash", SinnohThing::ROCK);
    things("strength", SinnohThing::BOULDER);
    if (const JsonArray* scene = json.get_array("scene")){
        ground.m_scene = here(tile_from(*scene));
    }
    ground.m_surfing = json.get_boolean_default("surfing", false);
}

std::unique_ptr<SinnohGround> SinnohIndex::build(size_t number) const{
    const JsonObject& json = (*m_ground_json)[number].to_object_throw(INDEX_SOURCE);
    auto ground = std::make_unique<SinnohGround>();
    for (const JsonValue& name : json.get_array_throw("maps", INDEX_SOURCE)){
        ground->m_maps.push_back(name.to_string_throw(INDEX_SOURCE));
    }
    const TileBox window = box_from(json.get_array_throw("window", INDEX_SOURCE));
    ground->m_corner = {window.x1, window.y1};
    std::set<std::string> parts;
    for (const std::string& name : ground->m_maps){
        if (parts.insert(part_name(name)).second){
            add_part(*ground, part_name(name), json, window);
        }
    }
    add_corrections(*ground, json);
    add_people(*ground, json);
    return ground;
}


bool SinnohGround::holds(std::string_view map) const{
    return std::find(m_maps.begin(), m_maps.end(), map) != m_maps.end();
}

TilePos SinnohGround::to_world(std::string_view map, const TilePos& local) const{
    const SinnohMap* found = holds(map) ? sinnoh_map(map) : nullptr;
    if (found == nullptr){
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, std::format("The walk's ground has no {}.", map));
    }
    return {found->origin.x + local.x - m_corner.x, found->origin.y + local.y - m_corner.y};
}

std::optional<MapTile> SinnohGround::to_local(const TilePos& pos) const{
    const TilePos at{pos.x + m_corner.x, pos.y + m_corner.y};
    const std::string* map = SinnohIndex::instance().owner(m_maps, at);
    if (map == nullptr || !m_world.to_local(pos)){
        return std::nullopt;
    }
    const TilePos origin = sinnoh_map(*map)->origin;
    return MapTile{*map, {at.x - origin.x, at.y - origin.y}};
}

namespace{
void add_sights(std::vector<TrainerSight>& to, int id, const TilePos& pos, const std::vector<Direction>& looks, int range){
    for (const Direction look : looks){
        to.push_back({.name = sinnoh_trainer_name(id), .pos = pos, .facing = look, .range = range});
    }
}
} // namespace

std::vector<TrainerSight> SinnohGround::sights() const{
    std::vector<TrainerSight> ret;
    for (const Trainer& trainer : m_trainers){
        add_sights(ret, trainer.id, trainer.pos, trainer.looks, trainer.range);
    }
    return ret;
}

std::vector<TilePos> SinnohGround::avoid() const{
    std::vector<TilePos> ret;
    for (const Trainer& trainer : m_trainers){
        for (size_t i = 0; !trainer.expected && i < trainer.looks.size(); i++){
            const std::vector<TilePos> seen = sight_tiles(m_world, {
                .name = "", .pos = trainer.pos, .facing = trainer.looks[i], .range = trainer.range,
            });
            ret.insert(ret.end(), seen.begin(), seen.end());
        }
    }
    return ret;
}

bool SinnohGround::thing_at(SinnohThing thing, const TilePos& pos) const{
    const auto found = m_things.find(thing);
    return found != m_things.end() && std::find(found->second.begin(), found->second.end(), pos) != found->second.end();
}


const SinnohMap* sinnoh_map(std::string_view map){
    return SinnohIndex::instance().map(map);
}
const SinnohGround* sinnoh_ground(const std::string& row, size_t step){
    return SinnohIndex::instance().ground(row, step);
}
const SinnohGround* sinnoh_ground_of(const StoryWorld& world){
    return SinnohIndex::instance().ground_of(world);
}
bool sinnoh_row(const std::string& row){
    return SinnohIndex::instance().has_row(row);
}

namespace{
constexpr std::string_view TRAINER_PREFIX = "trainer:";
} // namespace

std::string sinnoh_trainer_name(int id){
    return std::string(TRAINER_PREFIX) + std::to_string(id);
}
bool sinnoh_trainer_doubles(const std::string& name){
    return name.starts_with(TRAINER_PREFIX) && SinnohIndex::instance().doubles(std::atoi(name.c_str() + TRAINER_PREFIX.size()));
}

std::vector<TrainerSight> SinnohTrainers::on(const SinnohGround& ground){
    std::vector<TrainerSight> ret;
    std::set<int> here;
    for (const SinnohGround::Trainer& trainer : ground.trainers()){
        here.insert(trainer.id);
        if (m_beaten.contains(trainer.id)){
            continue;
        }
        add_sights(ret, trainer.id, trainer.pos, trainer.looks, trainer.range);
        const std::optional<MapTile> at = ground.to_local(trainer.pos);
        if (at && trainer.expected){
            m_left[trainer.id] = {.at = *at, .looks = trainer.looks, .range = trainer.range};
        }
    }
    for (const auto& [id, left] : m_left){
        if (here.contains(id) || m_beaten.contains(id) || !ground.holds(left.at.map)){
            continue;
        }
        const TilePos pos = ground.to_world(left.at.map, left.at.pos);
        if (ground.world().occupied(pos) == StoryWorld::PERSON){
            add_sights(ret, id, pos, left.looks, left.range);
        }
    }
    return ret;
}

void SinnohTrainers::beaten(const std::string& foe){
    if (!foe.starts_with(TRAINER_PREFIX)){
        return;
    }
    const char* at = foe.c_str() + TRAINER_PREFIX.size();
    while (true){
        char* end = nullptr;
        const long id = std::strtol(at, &end, 10);
        if (end == at){
            return;
        }
        m_beaten.insert((int)id);
        if (*end != '+'){
            return;
        }
        at = end + 1;
    }
}



}
}
}
