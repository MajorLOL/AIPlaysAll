/*  FRLG Story Generator: the map data of the decompilation
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The C++ form of the former Python generator's frlg_data.py.
 *  Everything is read straight from a checkout of pret/pokefirered:
 *    data/maps/<Map>/map.json          objects, warps, triggers, connections
 *    data/layouts/layouts.json         size + tilesets of every layout
 *    data/layouts/<Layout>/map.bin     16-bit block per tile
 *    data/tilesets/.../metatile_attributes.bin   32-bit attributes per metatile
 *
 *  Block (include/global.fieldmap.h): bits 0-9 metatile, 10-11 collision,
 *  12-15 elevation. Metatile attributes (src/fieldmap.c): bits 0-8 behavior,
 *  9-13 terrain, 24-26 encounter type.
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_Decomp_H
#define PokemonAutomation_FRLGStoryGen_Decomp_H

#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include "Json.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


//  The game of the decompilation: pret/pokefirered, or pret/pokeemerald
//  (the former Python Emerald generator's rse_data.py). Emerald has
//  16-bit metatile attributes (bits 0-7 behavior), its behaviors as an enum,
//  the wild encounters of a tile from the behavior's tile flags
//  (src/metatile_behavior.c), 512 metatiles in a primary tileset and no map
//  previews. pret/pokeruby (Ruby and Sapphire) is the same as Emerald but for
//  where it keeps some of that (Game::RUBY).
enum class Game{ FRLG, EMERALD, RUBY };


//  The four directions in the order of the Python generator (DIR_LIST).
enum Dir : int8_t{ UP = 0, DOWN = 1, LEFT = 2, RIGHT = 3, NO_DIR = -1 };
const char* dir_name(int d);
int dir_from_name(const std::string& name);    //  NO_DIR when it is not one
inline int opposite(int d){ return d ^ 1; }
extern const int DX[4];
extern const int DY[4];


class Behaviors{
public:
    Behaviors(const std::string& root, Game game);
    //  The value of an MB_ name; throws when there is none (Python: B.MB_X).
    //  Emerald: -1 for a name it does not have (FRLG's MB_FALL_WARP...).
    int operator()(const std::string& name) const;
    //  ... or -1 (Python: B.by_name.get(name, -1)).
    int get(const std::string& name, int fallback = -1) const;
    bool has(const std::string& name) const;
    std::string name(int value) const;

private:
    bool m_missing_is_none = false;
    std::unordered_map<std::string, int> m_by_name;
    std::map<int, std::string> m_by_id;
};


struct Tileset{
    std::string symbol;
    std::string folder;
    std::vector<uint32_t> attributes;
    std::vector<uint16_t> metatiles;    //  metatiles.bin (the pictures)
};


struct Layout{
    std::string id;
    std::string name;
    int width = 0;
    int height = 0;
    std::string primary;
    std::string secondary;
    std::vector<uint16_t> blocks;
};


struct Tile{
    int metatile;
    int collision;
    int elevation;
    int behavior;
    int encounter;
};


struct Warp{
    int x;
    int y;
    std::string dest_map;
    std::string dest_warp_id;
};


struct Connection{
    int direction;      //  NO_DIR for "dive"/"emerge" (not followed)
    std::string map;
    int offset;
};


class Decomp;

class MapData{
public:
    int index = 0;          //  position in Decomp::maps() (sorted folder names)
    std::string folder;
    std::string id;
    std::string name;
    const Layout* layout = nullptr;
    int width = 0;
    int height = 0;
    std::vector<Connection> connections;
    std::string weather;
    Json objects;           //  object_events, as in map.json
    std::vector<Warp> warps;
    Json coord_events;
    Json bg_events;
    std::string map_type;
    std::string mapsec;
    bool show_map_name = false;
    bool allow_running = false;
    bool allow_escaping = false;
    bool requires_flash = false;

    bool in_bounds(int x, int y) const{
        return 0 <= x && x < width && 0 <= y && y < height;
    }
    const Tile& tile(int x, int y) const;
    int terrain(int x, int y) const;
    //  The index of the first warp on (x, y), or -1.
    int warp_at(int x, int y) const;
    const Decomp& decomp() const{ return *m_decomp; }

private:
    friend class Decomp;
    const Decomp* m_decomp = nullptr;
    mutable std::vector<Tile> m_tiles;
    std::vector<int16_t> m_warp_index;
};


class Decomp{
public:
    //  "sapphire": of pret/pokeruby, Sapphire instead of Ruby.
    explicit Decomp(const std::string& root, Game game = Game::FRLG, bool sapphire = false);

    const std::string& root() const{ return m_root; }
    Game game() const{ return m_game; }
    //  The maps and rules of Generation III's Hoenn: Emerald, or Ruby/Sapphire.
    bool emerald() const{ return m_game == Game::EMERALD || m_game == Game::RUBY; }
    //  pret/pokeruby: Ruby and Sapphire.
    bool ruby() const{ return m_game == Game::RUBY; }
    //  Its version: Sapphire. The scripts (.ifdef SAPPHIRE) and the wild Pokemon
    //  are those of this game.
    bool sapphire() const{ return m_sapphire; }
    //  Emerald: the tile flags of a behavior (rse_data.Decomp).
    bool surfable(int behavior) const;
    int encounter_type(int behavior) const;
    const Behaviors& behaviors() const{ return m_behaviors; }

    const std::vector<std::unique_ptr<MapData>>& maps() const{ return m_maps; }
    //  nullptr when there is no such map ("MAP_" may be left out).
    const MapData* find(const std::string& map_id) const;
    const MapData& map(const std::string& map_id) const;

    uint32_t metatile_attributes(const Layout& layout, int metatile) const;
    //  nullptr when there is no such layout.
    const Layout* layout(const std::string& layout_id) const;

    //  "FOREST", "CAVE" or "" for the preview shown when warping from src to dst.
    std::string warp_preview(const std::string& src_map_id, const std::string& dst_map_id) const;

    //  For a coordinate just outside map m: the connected map and the
    //  coordinate there (src/fieldmap.c). false when there is none.
    bool connection_target(const MapData& m, int x, int y, const MapData*& out, int& ox, int& oy) const;

    const Tileset& tileset(const std::string& symbol) const;

private:

    std::string m_root;
    Game m_game;
    bool m_sapphire;
    Behaviors m_behaviors;
    std::map<int, int> m_tile_flags;     //  Emerald: behavior -> 1 encounters | 2 surfable
    std::map<std::string, std::unique_ptr<Layout>> m_layouts;
    std::map<std::string, std::string> m_tileset_folders;
    std::map<std::string, std::string> m_previews;
    mutable std::map<std::string, std::unique_ptr<Tileset>> m_tilesets;
    std::vector<std::unique_ptr<MapData>> m_maps;
    std::unordered_map<std::string, const MapData*> m_by_id;
};


std::string join_path(const std::string& a, const std::string& b);
bool file_exists(const std::string& path);
std::vector<std::string> list_dir(const std::string& path);     //  sorted names

//  The text of an event script file (data/maps/*/scripts.inc, data/scripts/*.inc).
//  pret/pokeruby writes the address of each label behind an @: those comments
//  are left out, and of ".ifdef SAPPHIRE" and ".ifndef SAPPHIRE" only the lines
//  of that game are there (the decomp's own version when it is not said).
std::string script_text(const Decomp& decomp, const std::string& path);
std::string script_text(const Decomp& decomp, const std::string& path, bool sapphire);
//  The same for a text that was read already: pret/pokeruby's assembly files.
std::string ruby_script_text(const std::string& text, bool sapphire);

//  pret/pokeruby keeps its tilesets in assembly (data/tilesets/*.inc): the
//  folder of each gTileset_X, from its line in headers.inc that starts with
//  "part" ("gTilesetTiles_", "gMetatileAttributes_").
std::map<std::string, std::string> ruby_tileset_folders(const std::string& root, const std::string& part);



}
}
#endif
