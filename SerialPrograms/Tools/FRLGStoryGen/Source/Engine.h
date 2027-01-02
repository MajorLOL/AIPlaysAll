/*  FRLG Story Generator: route engine
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The C++ form of the former Python generator's engine.py:
 *  the world model and the router over every map, following the movement
 *  rules of the pokefirered decompilation (collision, elevation, ledges,
 *  warps and connections, spinners, ice, surfing, waterfalls, cut trees,
 *  rocks, card key doors, coordinate triggers, trainer sight lines).
 *
 *  It has to give the same answers as the Python engine, step for step: the
 *  costs, the order in which the moves of a tile are tried and the tie
 *  breaking of the search are the same. check-routes (main.cpp) holds the
 *  two side by side.
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_Engine_H
#define PokemonAutomation_FRLGStoryGen_Engine_H

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "Decomp.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


//  ----------------------------------------------------------------- costs
constexpr double COST_STEP = 1.0;
constexpr double COST_TURN = 0.35;
constexpr double COST_LAND_ENCOUNTER = 18.0;
constexpr int REPEL_MARGIN = 10;
constexpr double COST_WATER_ENCOUNTER = 3.0;
constexpr double COST_NPC_RANGE = 25.0;
constexpr double COST_TRAINER_SIGHT = 400.0;
constexpr double COST_TOWARD_TRAINER = 2000.0;
constexpr double COST_WARP = 6.0;
constexpr double COST_CUT = 12.0;
constexpr double COST_SURF_START = 10.0;
constexpr double COST_LEDGE = 2.0;
constexpr double COST_SPIN = 0.5;
constexpr double COST_ITEM = 20.0;
constexpr double COST_TRAINER_AREA = 300.0;
constexpr double COST_WALK_LOOP = 300.0;


class EngineError : public std::runtime_error{
public:
    using std::runtime_error::runtime_error;
};


using XY = std::pair<int, int>;


//  ----------------------------------------------------------------- game data
//  Extra decompilation data on top of Decomp (engine.GameData).
struct MetatileChange{
    int collision;
    int behavior;
};
using MetatileTiles = std::map<XY, MetatileChange>;

struct SilphDoor{
    std::string flag;
    std::set<XY> bg;
    MetatileTiles open;
    MetatileTiles close;
};

struct MansionFloor{
    MetatileTiles press;
    MetatileTiles reset;
    std::vector<XY> statues;
};

class GameData{
public:
    explicit GameData(const Decomp& decomp);

    const Decomp& d;
    std::set<std::string> land_encounters;
    std::set<std::string> water_encounters;
    std::set<std::string> initial_flags;
    std::unordered_set<std::string> harmless_scripts;
    std::map<std::string, int> metatile_ids;
    //  label -> (x, y, metatile name, impassable)
    struct SetMetatile{
        int x;
        int y;
        std::string name;
        bool impassable;
    };
    std::map<std::string, std::vector<SetMetatile>> setmetatile_labels;
    std::map<std::string, std::vector<SilphDoor>> silph_doors;
    std::map<std::string, MansionFloor> mansion;
    std::set<std::string> dark_maps;
    //  Emerald, Ruby and Sapphire: the scripts of the trainers of a double
    //  battle.
    std::set<std::string> double_scripts;

    //  Wild Pokemon (story.py): the Kanto species in the grass (cave) of a
    //  map, both games ("nidoran-f"); how often each comes there of 100,
    //  [FireRed, LeafGreen]; the same for the water, the rocks and each rod;
    //  the highest level in the grass; the encounter rates.
    using Share = std::map<std::string, std::array<int, 2>>;
    std::map<std::string, std::set<std::string>> land_slugs;
    std::map<std::string, Share> land_share;
    std::map<std::string, Share> water_share;
    std::map<std::string, std::map<int, Share>> fish_share;
    std::map<std::string, Share> rock_share;
    std::map<std::string, int> wild_max_level;
    std::map<std::string, int> land_rate;
    std::map<std::string, int> water_rate;
    std::map<std::string, int> rock_rate;

    //  {(x,y): (collision, behavior)} for a setmetatile label on map m.
    MetatileTiles metatile_tiles(const MapData& m, const std::string& label) const;

private:
    void load_emerald_wild();
    void parse_setmetatile(const std::string& path);
    void parse_silph_doors();
};


//  ----------------------------------------------------------------- world state
//  What changes as the story goes on and matters for walking (engine.WorldState).
struct WorldState{
    std::set<std::string> flags;
    std::map<std::string, int64_t> vars;
    std::set<std::pair<std::string, std::string>> defeated;
    //  map -> object key -> overrides ({"x":..., "hidden": true, ...})
    std::map<std::string, std::map<std::string, Json>> object_overrides;
    //  map -> (x,y) -> {"collision", "elevation", "behavior", "encounter"}
    std::map<std::string, std::map<XY, Json>> tile_overrides;
    std::map<std::string, bool> abilities;
    //  The party slot that uses FLY (1: the starter, Charizard).
    int fly_slot = 1;
    std::map<std::string, std::set<XY>> extra_blocked;
    std::map<std::string, std::set<XY>> cut_done;
    std::map<std::string, std::set<XY>> smash_done;
    std::map<std::string, std::set<XY>> ice_cracked;
    std::map<std::string, std::map<std::string, int64_t>> map_vars;
    int64_t repel_left = 0;
    //  Consumables the story bought (ESCAPE_ROPE, MAX_REPEL).
    std::map<std::string, int64_t> items;
    //  Where an ESCAPE ROPE goes: (map, x, y), when has_escape.
    bool has_escape = false;
    std::string escape_map;
    int escape_x = 0;
    int escape_y = 0;

    //  A new game: the flags EventScript_ResetAllMapFlags sets.
    static WorldState initial(const GameData& gd);
    //  A "set" step of the story (WorldState.apply()).
    void apply(const Json& change);

    bool ability(const std::string& name) const;
    bool is_defeated(const MapData& m, const std::string& key) const;

    //  The form trace_engine.py writes (state_json()).
    static WorldState from_json(const Json& j);
};


//  One object of a map as it is under a world state (WorldState.objects()).
struct MapObject{
    std::string key;
    int index;
    int x;
    int y;
    std::string graphics;
    std::string movement;
    int rx;
    int ry;
    bool trainer;
    //  A trainer who hides under ash or a hole (TRAINER_TYPE_BURIED, only in
    //  Emerald): sees in all four directions, whichever way it faces
    //  (src/trainer_see.c, GetTrainerApproachDistance()).
    bool buried;
    int sight;
    std::string script;
    const Json* raw;
};
//  The key of an object: its local_id, or its place in the map's list, counted
//  from 0. In Ruby and Sapphire only a few objects have a local_id, and their
//  scripts count from 1: "applymovement 4" moves the object with the key "3".
std::vector<MapObject> state_objects(const WorldState& st, const MapData& m);
std::string object_key(const MapData& m, size_t index);
//  The way an object of this movement type always faces, or NO_DIR when it
//  turns (engine.fixed_facing()).
int fixed_facing_of(const std::string& movement);


//  ----------------------------------------------------------------- map view
struct SightEntry{
    std::string key;
    bool predictable;
    int dir;
    int dist;
    //  Ruby and Sapphire, on a bridge (a tile of height 15, for who walks on it
    //  and for who walks below): the trainer's own height. 0: sees either.
    int height = 0;

    //  A player of this height (Node::elev, 0: not known) on the tile. The two
    //  must meet: src/trainer_see.c, CheckPathBetweenTrainerAndPlayer(), and
    //  AreZCoordsCompatible().
    bool sees(int elevation) const{
        return height == 0 || elevation == 0 || height == elevation;
    }
};

struct TileOverride{
    int collision = -1;
    int elevation = -1;
    int behavior = -1;
    int encounter = -1;
};

class Engine;
class Builder;

//  Walking info for one map under one world state (engine.MapView).
class MapView{
public:
    MapView(const Engine& engine, const MapData& m);

    const MapData& m;
    std::vector<MapObject> objs;

    Tile tile(int x, int y) const;

    bool blocked(int x, int y) const{ return grid_has(m_blocked, x, y); }
    bool cut_tree(int x, int y) const{ return grid_has(m_cut_trees, x, y); }
    bool smash_rock(int x, int y) const{ return grid_has(m_smash_rocks, x, y); }
    bool boulder(int x, int y) const{ return grid_has(m_boulders, x, y); }
    bool trigger(int x, int y) const{ return m_triggers.find(XY(x, y)) != m_triggers.end(); }
    const std::string* item(int x, int y) const;
    double soft(int x, int y) const;
    const std::vector<SightEntry>* sight(int x, int y) const;
    const SilphDoor* door(int x, int y) const;
    bool has_soft(int x, int y) const{ return soft(x, y) != 0; }
    bool has_sight(int x, int y) const{ return sight(x, y) != nullptr; }

    bool land_enc = false;
    bool water_enc = false;
    bool dark = false;

    std::map<XY, std::string> m_triggers;
    std::map<XY, std::string> m_items;

private:
    friend class Builder;   //  the boulder puzzle takes the boulders away for a while
    bool grid_has(const std::vector<char>& g, int x, int y) const{
        return m.in_bounds(x, y) && g[(size_t)y * m.width + x];
    }
    void set(std::vector<char>& g, int x, int y){
        if (m.in_bounds(x, y)){
            g[(size_t)y * m.width + x] = 1;
        }
    }
    void add_soft(int x, int y, double cost);
    void ruby_sight(const WorldState& st, const MapObject& o, const std::map<XY, std::set<int>>& area, bool sure);

    const Behaviors& B;
    std::vector<char> m_blocked;
    std::vector<char> m_cut_trees;
    std::vector<char> m_smash_rocks;
    std::vector<char> m_boulders;
    std::vector<double> m_soft;
    std::map<XY, std::vector<SightEntry>> m_sight;
    std::map<XY, TileOverride> m_tile_ov;
    std::map<XY, const SilphDoor*> m_doors;
};


//  ----------------------------------------------------------------- nodes and moves
struct Node{
    int map;        //  MapData::index
    int x;
    int y;
    int elev;
    bool surf;

    bool operator==(const Node& n) const{
        return map == n.map && x == n.x && y == n.y && elev == n.elev && surf == n.surf;
    }
};

enum class EdgeKind{
    WALK, SURF, JUMP, SPIN, WARP, STEPWARP, SURF_START, DISMOUNT, CUT, SMASH, DOOR, ITEM, WATERFALL,
};
const char* edge_kind_name(EdgeKind kind);

constexpr uint8_t RISK_ENCOUNTER = 1;
constexpr uint8_t RISK_TRAINER = 2;

struct Edge{
    EdgeKind kind = EdgeKind::WALK;
    int dir = NO_DIR;
    double cost = 0;
    bool has_risk = false;
    uint8_t risk = 0;
    bool has_warp = false;
    int warp_map = 0;
    int warp_x = 0;
    int warp_y = 0;
    int arrive_facing = NO_DIR;     //  present when not NO_DIR
    const char* warp_kind = nullptr;
    int slide_dir = NO_DIR;
    int slide_tiles = -1;
    int tiles = -1;
    std::string flag;               //  present when not empty
};

//  Route goals: tiles, or any tile of some maps (MapGoals).
struct Goals{
    bool by_map = false;
    std::set<std::tuple<int, int, int>> tiles;
    std::set<int> maps;

    bool contains(int map, int x, int y) const{
        if (by_map){
            return maps.count(map) != 0;
        }
        return tiles.count(std::make_tuple(map, x, y)) != 0;
    }
};

struct RouteStep{
    Edge edge;
    Node node;
};


//  ----------------------------------------------------------------- engine
class Engine{
public:
    Engine(const Decomp& decomp, const GameData& gamedata, const WorldState& state);

    const Decomp& d;
    const GameData& gd;
    const Behaviors& B;
    const WorldState* state;
    //  A trainer (map index, object key) the player walks up to for a battle:
    //  no detour around their look (Builder::unseen_sides).
    std::pair<int, std::string> approached{-1, ""};

    void invalidate();
    const MapView& view(int map) const;
    const MapView& view(const MapData& m) const{ return view(m.index); }

    bool is_water(int behavior) const;
    //  The tile one step in direction d, across a map connection if needed.
    bool neighbor_tile(const MapData& m, int x, int y, int d, const MapData*& tm, int& nx, int& ny) const;

    void edges(const Node& node, const Goals& goals, std::vector<std::pair<Node, Edge>>& out) const;
    Edge walk_edge(const MapView& tv, int x, int y, int d, bool surfing, bool goal, int elevation = 0) const;
    //  repel: -1 = from the world state, 0 = no, 1 = yes.
    uint8_t tile_risk(const MapView& tv, int x, int y, bool surfing, int repel = -1, int elevation = 0) const;
    bool can_stand(int map, int x, int y, bool warp_target = false) const;
    Node node_at(int map, int x, int y) const;

    std::optional<std::vector<RouteStep>> route(
        const Node& start, const Goals& goals, int start_facing = NO_DIR,
        size_t max_nodes = 2000000, const std::set<int>* allowed_maps = nullptr
    ) const;

    //  Precomputed behavior sets.
    int MB_WARP_DOOR;
    int MB_CAVE_DOOR;
    int MB_STOP_SPINNING;
    int MB_WATERFALL;
    int MB_ICE;
    int MB_THIN_ICE;
    int jump[4];
    std::vector<int> water_behaviors;
    std::vector<int> step_on_warps;
    std::map<int, int> arrow_warps;
    std::map<int, int> stair_warps;
    std::map<int, int> spin;
    std::vector<int> blocked_dirs[4];
    std::vector<int> no_walking;        //  Emerald: needs a bike

    bool is_blocked_dir(int behavior, int d) const;

private:
    struct WarpInfo{
        int stand_x;
        int stand_y;
        int push;           //  NO_DIR for a step-on warp
        const char* kind;   //  door, arrow, stairs, step
    };
    bool warp_info(const MapData& m, int wx, int wy, WarpInfo& out) const;
    //  (map, x, y, facing) where a warp puts the player.
    bool warp_arrival(const MapData& m, int wx, int wy, int moving_dir, int& dm, int& ax, int& ay, int& af) const;
    struct Slide{
        int map;
        int x;
        int y;
        int dir;
        int tiles;
    };
    Slide ice_slide(const MapData* m, int x, int y, int d) const;
    std::optional<Slide> slide(const MapData* m, int x, int y, int d) const;

    mutable std::vector<std::unique_ptr<MapView>> m_views;
};


std::string node_json(const Decomp& d, const Node& n);
std::string edge_json(const Decomp& d, const Edge& e);



}
}
#endif
