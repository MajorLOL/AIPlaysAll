/*  Game Boy Story Generator: the tables of Gold, Silver, Crystal
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Maps, tilesets, Pokemon, moves, items, trainers, wild Pokemon and shops, read
 *  from the lines of Model_Gen2_Asm.h; and the cartridge as far as the program
 *  looks into it, made of them in memory (Model_Gen2_Rom.cpp).
 *
 */

#ifndef GBStoryGen_Model_Gen2_Data_H
#define GBStoryGen_Model_Gen2_Data_H

#include <stdint.h>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "Model_Gen2_Asm.h"

namespace GBStoryGen{
namespace Gen2{


enum Way{ DOWN = 0, UP = 1, LEFT = 2, RIGHT = 3 };
inline int step_x(int way){ return way == LEFT ? -1 : way == RIGHT ? 1 : 0; }
inline int step_y(int way){ return way == UP ? -1 : way == DOWN ? 1 : 0; }

struct Species{
    std::string name;
    int base[6] = {};               //  HP, attack, defense, speed, special attack, special defense
    int types[2] = {};
    int catch_rate = 0;
    int experience = 0;
    int items[2] = {};
    int gender = 0;
    int hatch = 0;
    int growth = 0;
    std::vector<int> machines;      //  The moves that a TM or HM can teach it
    struct Evolution{
        int method = 0;
        int value = 0;
        int more = 0;
        int species = 0;
    };
    std::vector<Evolution> evolutions;
    std::vector<std::pair<int, int>> learns;
};
struct Move{
    std::string name;
    int effect = 0;
    int power = 0;
    int type = 0;
    int accuracy = 0;               //  Of 255
    int pp = 0;
    int chance = 0;                 //  Of 255
};
struct Item{
    std::string name;
    int price = 0;
    int held = 0;
    int parameter = 0;
    int property = 0;
    int pocket = 0;
    int field_menu = 0;
    int battle_menu = 0;
};
struct TrainerMon{
    int level = 0;
    int species = 0;
    int item = 0;
    int moves[4] = {};
    bool own_moves = false;
};
struct Trainer{
    std::string name;
    std::vector<TrainerMon> team;
};
struct TrainerClass{
    std::string name;
    int items[2] = {};
    int reward = 0;
    int cleverness = 0;             //  AI_...
    int item_use = 0;
    int dvs[4] = {};
    std::vector<Trainer> trainers;
};
struct Wild{
    int rates[3] = {};              //  Morning, day, night
    std::vector<std::pair<int, int>> mons[3];   //  Level, species
};
struct TreeMon{
    int chance = 0;
    int species = 0;
    int level = 0;
};
struct FishMon{
    int chance = 0;
    int species = 0;                //  0: "level" is an entry of the table by time
    int level = 0;
};

struct Warp{ int x = 0; int y = 0; int warp = 0; int group = 0; int number = 0; };
struct CoordEvent{ int scene = 0; int x = 0; int y = 0; std::string script; };
struct BgEvent{ int x = 0; int y = 0; int type = 0; std::string script; };
struct ObjectEvent{
    int x = 0;
    int y = 0;
    int sprite = 0;
    int movement = 0;
    int radius_x = 0;
    int radius_y = 0;
    int hour_from = 0;
    int hour_to = 0;
    int palette = 0;
    int type = 0;
    int range = 0;
    std::string script;
    int flag = 0;
};
struct Connection{
    bool there = false;
    int group = 0;
    int number = 0;
    int map = -1;
    int offset = 0;                 //  In blocks
};
struct SceneScript{ std::string script; };
struct Callback{ int type = 0; std::string script; };

struct Map{
    std::string name;               //  "NewBarkTown"
    std::string constant;           //  "NEW_BARK_TOWN"
    int group = 0;
    int number = 0;
    int tileset = 0;
    int environment = 0;
    int landmark = 0;
    int music = 0;
    int no_phone = 0;
    int palette = 0;
    int fish = 0;
    int border = 0;
    int width = 0;                  //  In blocks
    int height = 0;
    std::vector<uint8_t> blocks;
    Connection connections[4];      //  North, south, west, east
    std::vector<SceneScript> scenes;
    std::vector<Callback> callbacks;
    std::vector<Warp> warps;
    std::vector<CoordEvent> coords;
    std::vector<BgEvent> signs;
    std::vector<ObjectEvent> objects;
    std::map<std::string, int> own_names;       //  Its people and scenes by name
    int events_line = 0;
};
struct Tileset{
    std::string name;
    std::vector<uint8_t> tiles;     //  16 of a block
    std::vector<uint8_t> collision; //  4 of a block
};
struct SpawnPoint{ int group = 0; int number = 0; int x = 0; int y = 0; };


class Data{
public:
    Data(const std::string& checkout, const std::string& edition);

    const Asm& text() const{ return m_asm; }
    bool crystal() const{ return m_asm.crystal(); }
    int64_t value(const std::string& expression) const{ return m_asm.value(expression); }

    int map_index(int group, int number) const;             //  -1: none
    int map_index(const std::string& name) const;           //  Either name

    //  "A" -> 0x80. What it has no letter for becomes a question mark.
    std::vector<uint8_t> encode(const std::string& text) const;
    std::string decode(const uint8_t* bytes, size_t most) const;

    //  Bytes that the cartridge has at an address; outside of what the model
    //  wrote there: 0.
    std::vector<uint8_t> cartridge(int bank, uint16_t address, size_t bytes) const;

public:
    std::vector<Species> species;       //  From 1
    std::vector<Move> moves;            //  From 1
    std::vector<Item> items;            //  From 1
    std::vector<TrainerClass> trainers; //  By class
    std::vector<Map> maps;
    std::vector<Tileset> tilesets;
    std::map<int, Wild> grass;          //  By the map's index
    std::map<int, Wild> water;          //  (Its three times are the same.)
    std::map<int, int> trees;           //  The map's index -> a set
    std::map<int, int> rocks;
    std::vector<std::vector<TreeMon>> tree_sets[2];     //  Common, rare
    std::vector<std::vector<FishMon>> fish[3];          //  By rod, by group
    std::vector<FishMon> fish_by_time;                  //  Day, night
    std::vector<int> fish_bite;
    std::vector<std::vector<int>> marts;
    std::vector<SpawnPoint> spawns;
    std::vector<std::pair<int, int>> flypoints;         //  Landmark, spawn
    std::vector<std::string> landmarks;
    std::map<std::pair<int, int>, int> matchups;        //  In tenths
    std::map<int, std::pair<uint16_t, uint8_t>> engine_flags;
    std::map<int, uint16_t> scene_variables;            //  By the map's index
    std::vector<int> machine_moves;                     //  TM01 ... HM07
    std::vector<int> machine_items;

private:
    std::vector<std::string> strings(const std::string& label) const;
    void read_letters();
    void read_tilesets();
    void read_maps();
    void read_events(Map& map);
    void read_pokemon();
    void read_items();
    void read_trainers();
    void read_wild();
    void read_places();

    //  Model_Gen2_Rom.cpp
    void write_cartridge(const std::string& edition);
    void put(int bank, uint16_t address, const std::vector<uint8_t>& bytes);
    void put(const std::string& label, const std::vector<uint8_t>& bytes);
    void put_map(const Map& map);

private:
    Asm m_asm;
    std::vector<std::pair<std::string, uint8_t>> m_letters;
    std::map<std::string, int> m_map_names;
    std::map<int, int> m_map_numbers;
    std::vector<uint8_t> m_image;
};


}
}
#endif
