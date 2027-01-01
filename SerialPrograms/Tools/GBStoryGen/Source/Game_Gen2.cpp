/*  Game Boy Story Generator: Gold, Silver and Crystal, from pret/pokegold and
 *  pret/pokecrystal
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <stdexcept>
#include "GameBase.h"

namespace GBStoryGen{


namespace{

//  What can be on a place (constants/collision_constants.asm).
namespace Coll{
const int CUT_TREE = 0x12;
const int LONG_GRASS = 0x14;
const int TALL_GRASS = 0x18;
const int CUT_TREE_2 = 0x1a;
const int ICE = 0x23;
const int COUNTER = 0x90;
}

class GameGen2 final : public GameBase{
public:
    explicit GameGen2(const std::string& checkout);

    virtual int generation() const override{ return 2; }
    //  An object that comes and goes has an event flag.
    virtual int toggle(const std::string& name) const override{ return event(name); }
    virtual int species(const std::string& name) const override{ return m_pokemon.get(name, "species"); }
    virtual int town(const std::string& name) const override{
        if (!begins_with(name, "SPAWN_")){
            throw std::runtime_error("a town is named by its SPAWN_ constant here, not " + name);
        }
        return m_spawns.get(name, "town");
    }
    virtual Floor floor(const std::string& map, int x, int y) const override;
    virtual bool sells(const std::string& map, const std::string& item) const override;
    virtual bool tree(const std::string& map, int x, int y) const override;
    virtual bool counter(const std::string& map, int x, int y) const override;
    virtual bool thing(const std::string& map, int x, int y) const override;
    virtual bool clerk_sells(const std::string& map, const Object& clerk, const std::string& item) const override;
    virtual bool gives_pokemon(const std::string& map, const std::string& species) const override;
    virtual std::vector<std::string> where_set(const std::string& map, const Cond& condition) const override;

private:
    struct Data{
        std::string label;          //  "VioletGym"
        std::string tileset;
        std::string environment;
        std::vector<unsigned char> blocks;
        std::set<std::pair<int, int>> signs;
        std::vector<const Block*> scripts;
        //  Event flags of objects, by the constant of the object: "disappear" sets it.
        std::map<std::string, std::string> flags;
    };
    std::map<std::string, Data> m_data;
    //  Of each tileset: four places for each block.
    std::map<std::string, std::vector<int>> m_collisions;
    //  Of each kind of place: 0 land, 1 water, 15 wall
    std::vector<int> m_permissions;
    Constants m_pokemon;
    Constants m_spawns;
    //  "MART_VIOLET" -> what is sold
    std::map<std::string, std::set<std::string>> m_marts;
    std::map<std::string, std::string> m_fruit;
    Scripts m_scripts;

    const Data& data(const std::string& name) const{
        map(name);
        return m_data.at(name);
    }
    int collision(const std::string& map, int x, int y) const;
    std::set<std::string> sold_by(const Block* block) const;
    void read_tilesets(const std::set<std::string>& all);
    void read_maps(const std::set<std::string>& all);
    void read_scripts(const std::set<std::string>& all);
    void read_shops(const std::set<std::string>& all);
    void read_wild();
};


GameGen2::GameGen2(const std::string& checkout) : GameBase(checkout){
    const bool crystal = file_exists(checkout + "/maps/BattleTower1F.asm");
    m_editions = crystal ? std::vector<std::string>{"Crystal"} : std::vector<std::string>{"Gold", "Silver"};
    m_defines["Gold"] = {"_GOLD"};
    m_defines["Silver"] = {"_SILVER"};
    m_defines["Crystal"] = {"_CRYSTAL"};
    const std::set<std::string> all = crystal ? std::set<std::string>{"_CRYSTAL"} : std::set<std::string>{"_GOLD", "_SILVER"};
    m_badges = {
        "ZEPHYR", "HIVE", "PLAIN", "FOG", "MINERAL", "STORM", "GLACIER", "RISING",
        "BOULDER", "CASCADE", "THUNDER", "RAINBOW", "SOUL", "MARSH", "VOLCANO", "EARTH",
    };

    m_events.read(checkout + "/constants/event_flags.asm", all);
    m_items.read(checkout + "/constants/item_constants.asm", all);
    m_moves.read(checkout + "/constants/move_constants.asm", all);
    m_pokemon.read(checkout + "/constants/pokemon_constants.asm", all);
    m_spawns.read(checkout + "/constants/map_data_constants.asm", all);

    read_evolutions("data/pokemon/evos_attacks.asm", m_pokemon.all());
    read_learnsets("data/pokemon/base_stats");
    read_tilesets(all);
    read_maps(all);
    read_scripts(all);
    read_shops(all);
    read_wild();
}

void GameGen2::read_tilesets(const std::set<std::string>& all){
    Constants kinds;
    kinds.read(m_root + "/constants/collision_constants.asm", all);
    for (const Line& line : read_asm(m_root + "/data/collision/collision_permissions.asm", all)){
        if (line.op == "db" && !line.args.empty()){
            const std::string what = strip(split(line.args[0], '|')[0]);
            m_permissions.push_back(kinds.value(what));
        }
    }

    //  "TilesetJohtoColl::" and the file after it.
    std::map<std::string, std::string> files;
    std::vector<std::string> waiting;
    for (const Line& line : read_asm(m_root + "/gfx/tilesets.asm", all)){
        if (ends_with(line.label, "Coll")){
            waiting.push_back(line.label.substr(0, line.label.size() - 4));
        }
        if (line.op == "INCLUDE" && !waiting.empty()){
            for (const std::string& name : waiting){
                files[name] = line.args.at(0).substr(1, line.args[0].size() - 2);
            }
            waiting.clear();
        }
    }
    Constants names;
    names.read(m_root + "/constants/tileset_constants.asm", all);
    std::vector<std::string> order = {"TILESET_0"};
    for (const std::pair<std::string, int>& one : names.all()){
        if (begins_with(one.first, "TILESET_") && one.second == (int)order.size()){
            order.push_back(one.first);
        }
    }
    size_t index = 0;
    for (const Line& line : read_asm(m_root + "/data/tilesets.asm", all)){
        if (line.op != "tileset" || line.args.empty() || index >= order.size()){
            continue;
        }
        std::vector<int>& places = m_collisions[order[index++]];
        const auto found = files.find(line.args[0]);
        if (found == files.end()){
            continue;
        }
        for (const Line& block : read_asm(m_root + "/" + found->second, all)){
            if (block.op != "tilecoll"){
                continue;
            }
            for (const std::string& arg : block.args){
                int number = 0;
                if (kinds.has("COLL_" + arg)){
                    number = kinds.value("COLL_" + arg);
                }else if (!read_number("$" + arg, number)){
                    throw std::runtime_error("no such collision: " + arg);
                }
                places.push_back(number);
            }
        }
    }
}

void GameGen2::read_maps(const std::set<std::string>& all){
    std::map<std::string, std::string> blocks;
    std::vector<std::string> waiting;
    for (const Line& line : read_asm(m_root + "/data/maps/blocks.asm", all)){
        if (ends_with(line.label, "_Blocks")){
            waiting.push_back(line.label.substr(0, line.label.size() - 7));
        }
        if (line.op == "INCBIN" && !waiting.empty()){
            for (const std::string& name : waiting){
                blocks[name] = line.args.at(0).substr(1, line.args[0].size() - 2);
            }
            waiting.clear();
        }
    }
    int group = 0;
    int number = 0;
    for (const Line& line : read_asm(m_root + "/constants/map_constants.asm", all)){
        if (line.op == "newgroup"){
            group++;
            number = 0;
        }else if (line.op == "map_const" && line.args.size() >= 3){
            Map& map = m_maps[line.args[0]];
            map.name = line.args[0];
            map.number = group << 8 | ++number;
            map.width = m_items.value(line.args[1]) * 2;
            map.height = m_items.value(line.args[2]) * 2;
            m_names.push_back(map.name);
        }
    }
    std::map<std::string, std::string> by_label;
    std::string now;
    for (const Line& line : read_asm(m_root + "/data/maps/attributes.asm", all)){
        if (line.op == "map_attributes" && line.args.size() >= 2){
            now = line.args[1];
            if (m_maps.find(now) == m_maps.end()){
                throw std::runtime_error("a map without a number: " + now);
            }
            by_label[line.args[0]] = now;
            m_data[now].label = line.args[0];
            m_data[now].blocks = read_bytes(m_root + "/" + blocks.at(line.args[0]));
        }else if (line.op == "connection" && line.args.size() >= 3 && !now.empty()){
            m_maps[now].neighbours.push_back(line.args[2]);
        }
    }
    for (const Line& line : read_asm(m_root + "/data/maps/maps.asm", all)){
        if (line.op == "map" && line.args.size() >= 4 && by_label.find(line.args[0]) != by_label.end()){
            Data& data = m_data[by_label[line.args[0]]];
            data.tileset = line.args[1];
            data.environment = line.args[2];
        }
    }

    std::map<std::string, std::vector<int>> warp_numbers;
    for (const std::string& name : m_names){
        Data& data = m_data[name];
        const std::string file = m_root + "/maps/" + data.label + ".asm";
        if (data.label.empty() || !file_exists(file)){
            continue;
        }
        Map& map = m_maps[name];
        std::vector<std::string> constants;
        bool naming = false;
        for (const Line& line : read_asm(file, all)){
            if (line.op == "object_const_def"){
                naming = true;
            }else if (naming && line.op == "const" && !line.args.empty()){
                constants.push_back(line.args[0]);
            }else if (!line.label.empty()){
                naming = false;
            }
            if (line.op == "warp_event" && line.args.size() >= 4){
                Warp warp;
                warp.x = m_items.value(line.args[0]);
                warp.y = m_items.value(line.args[1]);
                warp.to = line.args[2];
                map.warps.push_back(warp);
                warp_numbers[name].push_back(m_items.value(line.args[3]) - 1);
            }else if (line.op == "bg_event" && line.args.size() >= 4){
                data.signs.insert({m_items.value(line.args[0]), m_items.value(line.args[1])});
                m_hidden[name].push_back("(" + line.args[0] + ", " + line.args[1] + ") " + line.args[3]);
            }else if (line.op == "coord_event" && line.args.size() >= 4){
                m_hidden[name].push_back("(" + line.args[0] + ", " + line.args[1] + ") begins " + line.args[3]);
            }else if (line.op == "object_event" && line.args.size() >= 13){
                Object object;
                object.number = (int)map.objects.size() + 1;
                object.x = m_items.value(line.args[0]);
                object.y = m_items.value(line.args[1]);
                object.script = line.args[11];
                object.trainer = line.args[9] == "OBJECTTYPE_TRAINER";
                object.flag = line.args[12] == "-1" ? "" : line.args[12];
                if ((size_t)object.number <= constants.size()){
                    object.name = constants[(size_t)object.number - 1];
                    data.flags[object.name] = object.flag;
                }
                map.objects.push_back(object);
            }
        }
    }
    finish_warps(warp_numbers);
}

void GameGen2::read_scripts(const std::set<std::string>& all){
    for (const char* const folder : {"maps", "engine/events"}){
        for (const std::string& file : asm_files(m_root + "/" + folder)){
            m_scripts.read(m_root, file.substr(m_root.size() + 1), all);
        }
    }
    for (const std::string& name : m_names){
        Data& data = m_data[name];
        if (data.label.empty()){
            continue;
        }
        const std::string file = "maps/" + data.label + ".asm";
        data.scripts = m_scripts.reached({file}, {}, "maps/");
        for (const Block* const block : data.scripts){
            for (const Line& line : block->lines){
                if (block->file != file || line.op == "warp_event" || line.op == "setmapscene" || line.op == "blackoutmod"){
                    continue;
                }
                for (const std::string& arg : line.args){
                    if (m_maps.find(arg) != m_maps.end()){
                        m_more_ways[name].insert(arg);
                    }
                }
            }
        }
        for (Object& object : m_maps[name].objects){
            const Block* const block = m_scripts.find(object.script);
            if (block == nullptr){
                continue;
            }
            for (const Line& line : block->lines){
                if (line.op == "itemball" && !line.args.empty()){
                    object.item = line.args[0];
                }
            }
        }
    }
    //  Out of an elevator one comes to the floors that lead into it.
    for (const std::pair<const std::string, Map>& one : m_maps){
        for (const Warp& warp : one.second.warps){
            if (ends_with(warp.to, "_ELEVATOR")){
                m_more_ways[warp.to].insert(one.first);
            }
        }
    }
}

void GameGen2::read_shops(const std::set<std::string>& all){
    //  The marts, in the order of their constants.
    Constants names;
    names.read(m_root + "/constants/mart_constants.asm", all);
    std::vector<std::string> order;
    for (const std::pair<std::string, int>& one : names.all()){
        if (begins_with(one.first, "MART_")){
            order.push_back(one.first);
        }
    }
    std::vector<std::string> labels;
    std::map<std::string, std::set<std::string>> sold;
    std::string now;
    for (const Line& line : read_asm(m_root + "/data/items/marts.asm", all)){
        now = line.label.empty() ? now : line.label;
        if (line.op == "dw" && now == "Marts" && !line.args.empty()){
            labels.push_back(line.args[0]);
        }else if (line.op == "db" && !line.args.empty() && m_items.has(line.args[0])){
            sold[now].insert(line.args[0]);
        }
    }
    for (size_t c = 0; c < order.size() && c < labels.size(); c++){
        m_marts[order[c]] = sold[labels[c]];
    }
    for (const char* const file : {"bargain_shop", "rooftop_sale"}){
        const std::string path = m_root + "/data/items/" + file + ".asm";
        if (!file_exists(path)){
            continue;
        }
        for (const Line& line : read_asm(path, all)){
            if (!line.args.empty() && m_items.has(line.args[0])){
                m_marts[file].insert(line.args[0]);
            }
        }
    }
    Constants trees;
    trees.read(m_root + "/constants/script_constants.asm", all);
    std::vector<std::string> fruit;
    for (const Line& line : read_asm(m_root + "/data/items/fruit_trees.asm", all)){
        if (line.op == "db" && !line.args.empty()){
            fruit.push_back(line.args[0]);
        }
    }
    for (const std::pair<std::string, int>& one : trees.all()){
        if (begins_with(one.first, "FRUITTREE_") && one.second >= 1 && (size_t)one.second <= fruit.size()){
            m_fruit[one.first] = fruit[(size_t)one.second - 1];
        }
    }
}

void GameGen2::read_wild(){
    const int grass_parts[7] = {30, 30, 20, 10, 5, 4, 1};
    const int water_parts[3] = {60, 30, 10};
    for (const std::string& edition : m_editions){
        std::set<std::string> on_land;
        for (const char* const file : {"johto_grass", "kanto_grass", "johto_water", "kanto_water"}){
            const bool water = ends_with(file, "_water");
            std::string now;
            size_t index = 0;
            std::vector<std::pair<int, std::string>> found;
            for (const Line& line : read_asm(m_root + "/data/wild/" + file + ".asm", m_defines[edition])){
                if (begins_with(line.op, "def_") && !line.args.empty()){
                    now = line.args[0];
                    index = 0;
                    if (!water){
                        on_land.insert(now);
                    }
                    continue;
                }
                if (line.op != "db" || line.args.size() != 2 || now.empty() || !m_pokemon.has(line.args[1])){
                    continue;
                }
                const int part = water ? water_parts[index % 3] : grass_parts[index % 7];
                index++;
                if (!water || on_land.find(now) == on_land.end()){
                    //  A third for each time of the day: in parts of 300 until the end.
                    add_wild(now, edition, line.args[1], m_items.value(line.args[0]), water ? part * 3 : part);
                }
            }
        }
        for (std::pair<const std::pair<std::string, std::string>, std::vector<Wild>>& one : m_wild){
            if (one.first.second == edition){
                for (Wild& wild : one.second){
                    wild.percent = std::max(1, (wild.percent + 1) / 3);
                }
            }
        }
    }
}


int GameGen2::collision(const std::string& name, int x, int y) const{
    const Map& one = map(name);
    const Data& data = m_data.at(name);
    if (x < 0 || y < 0 || x >= one.width || y >= one.height){
        return -1;
    }
    const size_t block = (size_t)(y / 2 * (one.width / 2) + x / 2);
    const auto places = m_collisions.find(data.tileset);
    if (block >= data.blocks.size() || places == m_collisions.end()){
        return -1;
    }
    const size_t index = (size_t)data.blocks[block] * 4 + (size_t)(y % 2 * 2 + x % 2);
    return index < places->second.size() ? places->second[index] : -1;
}
Game::Floor GameGen2::floor(const std::string& name, int x, int y) const{
    const int here = collision(name, x, y);
    if (here < 0 || (size_t)here >= m_permissions.size()){
        return Floor::WALL;
    }
    const int permission = m_permissions[(size_t)here];
    if (permission == 1){
        return Floor::WATER;
    }
    if (permission != 0){
        return Floor::WALL;
    }
    if (here == Coll::TALL_GRASS || here == Coll::LONG_GRASS){
        return Floor::WILD;
    }
    const Data& data = m_data.at(name);
    const bool cave = (data.environment == "CAVE" || data.environment == "DUNGEON") && here != Coll::ICE;
    return cave && !wild(name, m_editions[0]).empty() ? Floor::WILD : Floor::LAND;
}
bool GameGen2::tree(const std::string& name, int x, int y) const{
    const int here = collision(name, x, y);
    return here == Coll::CUT_TREE || here == Coll::CUT_TREE_2;
}
bool GameGen2::counter(const std::string& name, int x, int y) const{
    return collision(name, x, y) == Coll::COUNTER;
}
bool GameGen2::thing(const std::string& name, int x, int y) const{
    const std::set<std::pair<int, int>>& signs = data(name).signs;
    //  0x15: a tree for HEADBUTT; 0x24, 0x33: a whirlpool, a waterfall; 0x90 and
    //  higher: a PC, a shelf, ...
    const int here = collision(name, x, y);
    return signs.find({x, y}) != signs.end() || here == 0x15 || here == 0x24 || here == 0x33 || (here >= 0x90 && here < 0xa0);
}

std::set<std::string> GameGen2::sold_by(const Block* first) const{
    std::set<std::string> ret;
    if (first == nullptr){
        return ret;
    }
    for (const Block* const block : m_scripts.reached({}, {first->label}, "maps/")){
        if (block->file != first->file){
            continue;
        }
        for (const Line& line : block->lines){
            if (line.op != "pokemart" || line.args.size() < 2){
                continue;
            }
            const std::string mart =
                line.args[0] == "MARTTYPE_BARGAIN" ? "bargain_shop" :
                line.args[0] == "MARTTYPE_ROOFTOP" ? "rooftop_sale" : line.args[1];
            const auto found = m_marts.find(mart);
            if (found != m_marts.end()){
                ret.insert(found->second.begin(), found->second.end());
            }
        }
    }
    return ret;
}
bool GameGen2::sells(const std::string& name, const std::string& item) const{
    for (const Object& object : map(name).objects){
        if (clerk_sells(name, object, item)){
            return true;
        }
    }
    return false;
}
bool GameGen2::clerk_sells(const std::string& name, const Object& clerk, const std::string& item) const{
    map(name);
    const std::set<std::string> sold = sold_by(m_scripts.find(clerk.script));
    return sold.find(item) != sold.end();
}

bool GameGen2::gives_pokemon(const std::string& name, const std::string& species) const{
    for (const Block* const block : data(name).scripts){
        for (const Line& line : block->lines){
            if (line.op != "givepoke" && line.op != "loadwildmon" && line.op != "giveegg" && line.op != "npctrade" && line.op != "trade"){
                continue;
            }
            for (const std::string& arg : line.args){
                if (m_pokemon.has(arg) && same_family(arg, species)){
                    return true;
                }
            }
        }
    }
    return false;
}

std::vector<std::string> GameGen2::where_set(const std::string& name, const Cond& condition) const{
    std::vector<std::string> ret;
    const Data& data = this->data(name);
    const auto add = [&](const Block& block, const Line& line){
        ret.push_back(block.file + ":" + std::to_string(line.number) + ", " + block.label);
    };
    const auto has = [&](const Line& line, const std::string& word){
        return std::find(line.args.begin(), line.args.end(), word) != line.args.end();
    };
    switch (condition.what){
    case What::EVENT:
    case What::GONE:{
        event(condition.name);
        for (const Block* const block : data.scripts){
            for (const Line& line : block->lines){
                const bool sets =
                    line.op == "setevent" || line.op == "trainer" || line.op == "hiddenitem" ||
                    (line.op == "ld" && !begins_with(block->file, "maps/"));
                if (condition.is_not ? line.op == "clearevent" || line.op == "ld" : sets){
                    if (has(line, condition.name)){
                        add(*block, line);
                    }
                    continue;
                }
                //  An object that is taken away has its flag set.
                if (line.op == (condition.is_not ? "appear" : "disappear") && !line.args.empty()){
                    const auto flag = data.flags.find(line.args[0]);
                    if (flag != data.flags.end() && flag->second == condition.name){
                        add(*block, line);
                    }
                }
            }
        }
        for (const Object& object : map(name).objects){
            if (object.flag == condition.name && !object.item.empty() && !condition.is_not){
                ret.push_back("object " + object.name + " (" + object.item + ")");
            }
        }
        //  Set by the scripts that a new game begins with.
        if (condition.is_not && ret.empty()){
            ret.push_back("(perhaps not set from the start)");
        }
        break;
    }
    case What::ITEM:{
        item(condition.name);
        for (const Object& object : map(name).objects){
            if (object.item == condition.name){
                ret.push_back("object " + object.name);
            }
        }
        for (const Block* const block : data.scripts){
            for (const Line& line : block->lines){
                if (line.op == "checkitem" || line.op == "takeitem" || line.op == "cp"){
                    continue;
                }
                bool fits = has(line, condition.name);
                if (line.op == "fruittree" && !line.args.empty()){
                    const auto fruit = m_fruit.find(line.args[0]);
                    fits = fruit != m_fruit.end() && fruit->second == condition.name;
                }
                if (fits){
                    add(*block, line);
                }
            }
        }
        if (sells(name, condition.name)){
            ret.push_back("sold");
        }
        break;
    }
    case What::BADGE:
        badge(condition.name);
        for (const Block* const block : data.scripts){
            for (const Line& line : block->lines){
                if (line.op == "setflag" && has(line, "ENGINE_" + condition.name + "BADGE")){
                    add(*block, line);
                }
            }
        }
        break;
    case What::TOWN:{
        town(condition.name);
        //  Only Mt. Silver has two names.
        const std::string flag =
            condition.name == "SPAWN_MT_SILVER" ? "ENGINE_FLYPOINT_SILVER_CAVE" : "ENGINE_FLYPOINT_" + condition.name.substr(6);
        for (const Block* const block : data.scripts){
            for (const Line& line : block->lines){
                if (line.op == "setflag" && !line.args.empty() && begins_with(line.args[0], flag)){
                    add(*block, line);
                }
            }
        }
        break;
    }
    case What::HALL:
        if (name == "HALL_OF_FAME" || name == "LANCES_ROOM"){
            ret.push_back("the Hall of Fame");
        }
        break;
    default:
        break;
    }
    return ret;
}

}


std::unique_ptr<Game> read_gen2(const std::string& checkout){
    return std::make_unique<GameGen2>(checkout);
}


}
