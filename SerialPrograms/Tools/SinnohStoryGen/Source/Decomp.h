/*  Sinnoh Story Generator: what the decompilation of Diamond holds
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Brilliant Diamond and Shining Pearl have no decompilation, but they keep
 *  the maps, the events and the story of Diamond and Pearl. pret/pokediamond
 *  is read here: the map headers (C), and the maps, events and scripts in the
 *  form that the cartridge holds them in. pret/pokeplatinum only gives names.
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_Decomp_H
#define PokemonAutomation_SinnohStoryGen_Decomp_H

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


class DecompError : public std::runtime_error{
public:
    using std::runtime_error::runtime_error;
};


//  A file of the cartridge, read little endian. Reading past the end throws.
class Bytes{
public:
    Bytes() = default;
    explicit Bytes(std::string data, std::string name);

    size_t size() const{ return m_data.size(); }
    const std::string& name() const{ return m_name; }
    uint8_t u8(size_t at) const;
    uint16_t u16(size_t at) const;
    uint32_t u32(size_t at) const;
    int32_t s32(size_t at) const;

    //  A script of Platinum: other commands from 707 on, and a few other sizes.
    bool platinum() const{ return m_platinum; }
    void set_platinum(){ m_platinum = true; }

private:
    bool m_platinum = false;
    std::string m_data;
    std::string m_name;
};


enum class Dir : uint8_t{ North = 0, South = 1, West = 2, East = 3 };
constexpr int DIR_DX[4] = {0, 0, -1, 1};
constexpr int DIR_DZ[4] = {-1, 1, 0, 0};
const char* dir_name(Dir dir);
Dir opposite(Dir dir);


//  Script numbers from `first` on are those of a common file.
struct ScriptRange{
    int first;
    int file;
    int messages;
};

struct MapHeader{
    int id = 0;
    std::string name;           //  Without MAP_
    int matrix = 0;
    int scripts = 0;            //  scr_seq_release
    int init_scripts = 0;       //  scr_seq_release
    int messages = 0;           //  msg
    int encounters = -1;        //  encounter data of Diamond, -1: none
    int events = 0;             //  zone_event_release
    std::string section;        //  Without MAPSEC_
    std::string music;
    int map_type = 0;           //  1 city, 2 route, 3 cave, 4 building, ...
    bool bike = false;
    bool run = false;
    bool escape_rope = false;
    bool fly = false;
    //  Platinum: the common scripts. Diamond (null): the table in Script.cpp.
    const std::vector<ScriptRange>* ranges = nullptr;
};

struct Matrix{
    int width = 0;
    int height = 0;
    bool has_headers = false;
    std::vector<int> headers;
    std::vector<int> heights;
    std::vector<int> lands;     //  -1: nothing

    int header_at(int cell_x, int cell_z) const;
    int land_at(int cell_x, int cell_z) const;
};

constexpr int CELL_TILES = 32;

//  Heights are fx32 (1/4096): one tile is 16.
//  A triangle of the floor.
struct HeightPlate{
    int32_t x[3], z[3];
    int64_t nx, ny, nz;
    int64_t constant;
    //  Platinum: a rectangle, from the first point to the second.
    bool box = false;
};

struct LandData{
    std::vector<uint16_t> tiles;        //  32 x 32
    std::vector<HeightPlate> plates;

    bool blocked(int x, int z) const{ return (tiles[static_cast<size_t>(z * CELL_TILES + x)] & 0x8000) != 0; }
    int behaviour(int x, int z) const{ return tiles[static_cast<size_t>(z * CELL_TILES + x)] & 0xff; }
    //  The height of the plate closest to `height` at a point (fx32, relative
    //  to the middle of the cell). false: no plate there.
    bool height_at(int32_t height, int32_t x, int32_t z, int32_t& out) const;
};

struct BgEvent{
    int script = 0;
    int kind = 0;               //  0 sign, 1 wall sign, 2 hidden item
    int x = 0, z = 0;
    int y = 0;
    int facing = 0;             //  0 north .. 3 east, 4 all, 5 west-east, 6 north-south
};

struct ObjectEvent{
    int id = 0;
    int gfx = 0;
    int movement = 0;
    int trainer_type = 0;
    int flag = 0;               //  Hidden while this flag is set (0: never)
    int script = 0;
    int facing = 0;
    int data0 = 0;              //  Trainers: how far they see
    int data1 = 0;
    int data2 = 0;
    int range_x = 0, range_z = 0;
    int x = 0, z = 0;
    int32_t y = 0;
};

struct WarpEvent{
    int x = 0, z = 0;
    int map = 0;                //  0x0FFF: where the player came from
    int warp = 0;
};

struct CoordEvent{
    int script = 0;
    int x = 0, z = 0, width = 0, length = 0, y = 0;
    int value = 0;
    int var = 0;
};

struct ZoneEvents{
    std::vector<BgEvent> signs;
    std::vector<ObjectEvent> objects;
    std::vector<WarpEvent> warps;
    std::vector<CoordEvent> triggers;
};

struct FrameScript{
    int var = 0;
    int value = 0;              //  Or a variable (from 0x4000)
    int script = 0;
};

struct InitScripts{
    int on_transition = 0xffff;
    int on_resume = 0xffff;
    int on_load = 0xffff;
    std::vector<FrameScript> on_frame;
};

struct TrainerMon{
    std::string species;
    int level = 0;
    int difficulty = 0;
    std::string item;
    std::vector<std::string> moves;
};

struct Trainer{
    int id = 0;
    std::string name;
    std::string trainer_class;
    bool double_battle = false;
    std::vector<std::string> items;
    std::vector<TrainerMon> party;
};

struct WildSlot{
    std::string species;
    int min_level = 0;
    int max_level = 0;
};

struct WildEncounters{
    int land_rate = 0;
    std::vector<WildSlot> land;         //  12: 20 20 10 10 10 10 5 5 4 4 1 1 %
    int surf_rate = 0;
    std::vector<WildSlot> surf;         //  5
    //  Diamond and Pearl: who takes the third and the fourth place by day, and by night.
    std::vector<std::string> day, night;
};

struct Names{
    std::vector<std::string> species, items, moves;
    std::vector<std::string> gfx, movements;
    std::vector<std::string> trainer_ids;
    std::vector<std::string> sections;      //  Of the region map: "TWINLEAF_TOWN"
    std::map<int, std::string> flags, vars;

    std::string item(int id) const;
    std::string species_name(int id) const;
    std::string move(int id) const;
    std::string flag(int id) const;
    std::string var(int id) const;
    std::string gfx_name(int id) const;
    std::string movement(int id) const;
};


class DiamondFiles;
class GameFacts;
class PlatinumFiles;

class Decomp{
public:
    //  Whose story it is: the remakes', or that of a cartridge for the DS.
    enum class Edition{ Remakes, Diamond, Pearl };
    Decomp(std::string diamond, std::string platinum, Edition edition = Edition::Remakes);
    //  Platinum itself, from pret/pokeplatinum alone (Decomp_Platinum.cpp).
    explicit Decomp(std::string platinum);
    ~Decomp();

    //  Null: this is Diamond.
    const PlatinumFiles* platinum() const{ return m_files.get(); }
    //  What only the games on the DS have. Null: these are the remakes.
    const GameFacts* facts() const{ return m_facts; }

    const std::vector<MapHeader>& maps() const{ return m_maps; }
    const MapHeader& map(int id) const;
    const MapHeader& map(const std::string& name) const;
    bool has_map(const std::string& name) const;

    const Matrix& matrix(int id) const;
    const LandData& land(int id) const;
    const ZoneEvents& events(int id) const;
    const Bytes& script_file(int id) const;
    const InitScripts& init_scripts(int id) const;
    //  The messages of a bank, in English.
    const std::vector<std::string>& messages(int bank) const;
    const std::vector<Trainer>& trainers() const;
    const WildEncounters& encounters(int id) const;
    const Names& names() const{ return m_names; }

    const std::string& diamond() const{ return m_diamond; }
    //  The commit of pokediamond that was read, or "default branch".
    std::string revision() const;

private:
    void read_headers();
    void read_names();

private:
    std::unique_ptr<PlatinumFiles> m_files;
    std::unique_ptr<DiamondFiles> m_diamond_files;
    const GameFacts* m_facts = nullptr;     //  One of these two
    bool m_pearl = false;
    std::string m_diamond;
    std::string m_platinum;
    std::vector<MapHeader> m_maps;
    std::map<std::string, int> m_map_ids;
    Names m_names;
    mutable std::map<int, std::unique_ptr<Matrix>> m_matrices;
    mutable std::map<int, std::unique_ptr<LandData>> m_lands;
    mutable std::map<int, std::unique_ptr<ZoneEvents>> m_events;
    mutable std::map<int, std::unique_ptr<Bytes>> m_scripts;
    mutable std::map<int, std::unique_ptr<InitScripts>> m_inits;
    mutable std::map<int, std::unique_ptr<std::vector<std::string>>> m_messages;
    mutable std::map<int, std::unique_ptr<WildEncounters>> m_encounters;
    mutable std::vector<Trainer> m_trainers;
};


}
}
#endif
