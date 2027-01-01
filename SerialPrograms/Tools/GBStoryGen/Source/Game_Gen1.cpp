/*  Game Boy Story Generator: Red, Blue and Yellow, from pret/pokered and
 *  pret/pokeyellow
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

struct Tileset{
    std::vector<unsigned char> blocks;
    std::set<int> passable;
    std::set<int> counters;
    int grass = -1;
    bool water = false;
};

class GameGen1 final : public GameBase{
public:
    explicit GameGen1(const std::string& checkout);

    virtual int generation() const override{ return 1; }
    virtual int toggle(const std::string& name) const override{ return m_toggles.get(name, "toggle"); }
    virtual int species(const std::string& name) const override{ return m_dex.get("DEX_" + name, "species"); }
    virtual int town(const std::string& name) const override{
        const int number = map(name).number;
        if (number > 10){
            throw std::runtime_error("no town to fly to: " + name);
        }
        return number;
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
        std::string label;          //  "PewterGym"
        std::string tileset;
        std::vector<unsigned char> blocks;
        std::set<std::pair<int, int>> signs;
        std::vector<const Block*> scripts;
        std::set<std::string> hidden_items;
        //  Pokemon that stand there (their constants): gone after the battle.
        std::set<std::string> standing;
        //  "TEXT_PEWTERMART_CLERK" -> "PewterMartClerkText"
        std::map<std::string, std::string> texts;
    };
    std::map<std::string, Data> m_data;
    std::map<std::string, Tileset> m_tilesets;
    Constants m_toggles;
    Constants m_dex;
    Constants m_pokemon;
    Constants m_map_numbers;
    //  Toggle -> the map of its object
    std::map<std::string, std::string> m_toggle_map;
    Scripts m_scripts;

    const Data& data(const std::string& name) const{
        map(name);
        return m_data.at(name);
    }
    int tile(const std::string& map, int x, int y) const;
    void read_tilesets();
    void read_maps(const std::set<std::string>& all);
    void read_scripts(const std::set<std::string>& all);
    void read_wild();
};


GameGen1::GameGen1(const std::string& checkout) : GameBase(checkout){
    const bool yellow = file_exists(checkout + "/scripts/SummerBeachHouse.asm");
    m_editions = yellow ? std::vector<std::string>{"Yellow"} : std::vector<std::string>{"Red", "Blue"};
    m_defines["Red"] = {"_RED"};
    m_defines["Blue"] = {"_BLUE"};
    m_defines["Yellow"] = {"_YELLOW"};
    const std::set<std::string> all = yellow ? std::set<std::string>{"_YELLOW"} : std::set<std::string>{"_RED", "_BLUE"};
    m_badges = {"BOULDER", "CASCADE", "THUNDER", "RAINBOW", "SOUL", "MARSH", "VOLCANO", "EARTH"};

    m_events.read(checkout + "/constants/event_constants.asm", all);
    m_items.read(checkout + "/constants/item_constants.asm", all);
    m_moves.read(checkout + "/constants/move_constants.asm", all);
    m_toggles.read(checkout + "/constants/toggle_constants.asm", all);
    m_dex.read(checkout + "/constants/pokedex_constants.asm", all);
    m_pokemon.read(checkout + "/constants/pokemon_constants.asm", all);
    m_map_numbers.read(checkout + "/constants/map_constants.asm", all);

    read_evolutions("data/pokemon/evos_moves.asm", m_pokemon.all());
    read_learnsets("data/pokemon/base_stats");
    read_tilesets();
    read_maps(all);
    read_scripts(all);
    read_wild();
}

void GameGen1::read_tilesets(){
    //  Which blocks belong to a name: "Dojo_Block:: / Gym_Block:: INCBIN ...".
    std::map<std::string, std::string> files;
    std::vector<std::string> waiting;
    for (const Line& line : read_asm(m_root + "/gfx/tilesets.asm", {})){
        if (ends_with(line.label, "_Block")){
            waiting.push_back(line.label.substr(0, line.label.size() - 6));
        }else if (!line.label.empty()){
            waiting.clear();
        }
        if (line.op == "INCBIN" && !waiting.empty()){
            const std::string file = line.args.at(0).substr(1, line.args[0].size() - 2);
            for (const std::string& name : waiting){
                files[name] = file;
            }
            waiting.clear();
        }
    }
    std::map<std::string, std::set<int>> passable;
    waiting.clear();
    for (const Line& line : read_asm(m_root + "/data/tilesets/collision_tile_ids.asm", {})){
        if (ends_with(line.label, "_Coll")){
            waiting.push_back(line.label.substr(0, line.label.size() - 5));
        }
        if (line.op == "coll_tiles"){
            for (const std::string& name : waiting){
                for (const std::string& arg : line.args){
                    int number = 0;
                    if (read_number(arg, number)){
                        passable[name].insert(number);
                    }
                }
            }
            waiting.clear();
        }
    }
    std::set<std::string> with_water;
    for (const Line& line : read_asm(m_root + "/data/tilesets/water_tilesets.asm", {})){
        if (line.op == "db" && !line.args.empty()){
            with_water.insert(line.args[0]);
        }
    }

    Constants names;
    names.read(m_root + "/constants/tileset_constants.asm", {});
    std::vector<std::string> order;
    for (const std::pair<std::string, int>& one : names.all()){
        //  Their size and their number stand in the same file.
        if (!begins_with(one.first, "MAP_") && !begins_with(one.first, "NUM_")){
            order.push_back(one.first);
        }
    }
    size_t index = 0;
    for (const Line& line : read_asm(m_root + "/data/tilesets/tileset_headers.asm", {})){
        if (line.op != "tileset" || line.args.size() < 5 || index >= order.size()){
            continue;
        }
        const std::string constant = order[index++];
        Tileset& tileset = m_tilesets[constant];
        tileset.blocks = read_bytes(m_root + "/" + files.at(line.args[0]));
        tileset.passable = passable[line.args[0]];
        for (size_t c = 1; c < 4; c++){
            tileset.counters.insert(names.value(line.args[c]));
        }
        tileset.counters.erase(-1);
        tileset.grass = names.value(line.args[4]);
        tileset.water = with_water.find(constant) != with_water.end();
    }
}

void GameGen1::read_maps(const std::set<std::string>& all){
    std::map<std::string, std::string> blocks;
    std::vector<std::string> waiting;
    for (const Line& line : read_asm(m_root + "/maps.asm", all)){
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
    //  map_const NAME, width, height
    std::map<std::string, std::pair<int, int>> sizes;
    for (const Line& line : read_asm(m_root + "/constants/map_constants.asm", all)){
        if (line.op == "map_const" && line.args.size() >= 3){
            sizes[line.args[0]] = {m_map_numbers.value(line.args[1]), m_map_numbers.value(line.args[2])};
        }
    }

    std::map<std::string, std::vector<int>> warp_numbers;
    std::map<std::string, std::string> objects_of;      //  "PEWTERGYM_BROCK" -> its map
    for (const std::string& file : asm_files(m_root + "/data/maps/headers")){
        std::string name;
        for (const Line& line : read_asm(file, all)){
            if (line.op == "map_header" && line.args.size() >= 3){
                name = line.args[1];
                const std::string label = line.args[0];
                if (sizes.find(name) == sizes.end() || blocks.find(label) == blocks.end()){
                    name.clear();
                    continue;
                }
                Map& map = m_maps[name];
                map.name = name;
                map.number = m_map_numbers.get(name, "map");
                map.width = sizes[name].first * 2;
                map.height = sizes[name].second * 2;
                Data& data = m_data[name];
                data.label = label;
                data.tileset = line.args[2];
                data.blocks = read_bytes(m_root + "/" + blocks[label]);
            }else if (line.op == "connection" && line.args.size() >= 3 && !name.empty()){
                m_maps[name].neighbours.push_back(line.args[2]);
            }
        }
        if (name.empty()){
            continue;
        }
        const std::string objects = m_root + "/data/maps/objects/" + m_data[name].label + ".asm";
        if (!file_exists(objects)){
            continue;
        }
        Map& map = m_maps[name];
        std::vector<std::string> constants;
        for (const Line& line : read_asm(objects, all)){
            if (line.op == "const_export" && !line.args.empty()){
                constants.push_back(line.args[0]);
            }else if (line.op == "warp_event" && line.args.size() >= 4){
                Warp warp;
                warp.x = m_map_numbers.value(line.args[0]);
                warp.y = m_map_numbers.value(line.args[1]);
                warp.to = line.args[2] == "LAST_MAP" ? "" : line.args[2];
                map.warps.push_back(warp);
                warp_numbers[name].push_back(m_map_numbers.value(line.args[3]) - 1);
            }else if (line.op == "bg_event" && line.args.size() >= 3){
                m_data[name].signs.insert({m_map_numbers.value(line.args[0]), m_map_numbers.value(line.args[1])});
            }else if (line.op == "object_event" && line.args.size() >= 6){
                Object object;
                object.number = (int)map.objects.size() + 1;
                object.x = m_map_numbers.value(line.args[0]);
                object.y = m_map_numbers.value(line.args[1]);
                object.script = line.args[5];
                if ((size_t)object.number <= constants.size()){
                    object.name = constants[(size_t)object.number - 1];
                    objects_of[object.name] = name;
                }
                if (line.args.size() > 7){
                    object.trainer = begins_with(line.args[6], "OPP_");
                    if (!object.trainer){
                        m_data[name].standing.insert(object.name);
                    }
                }else if (line.args.size() > 6){
                    object.item = line.args[6];
                }
                map.objects.push_back(object);
            }
        }
    }
    for (const std::pair<const std::string, Map>& one : m_maps){
        m_names.push_back(one.first);
    }
    std::sort(m_names.begin(), m_names.end(), [&](const std::string& a, const std::string& b){
        return m_maps[a].number < m_maps[b].number;
    });
    finish_warps(warp_numbers);

    //  The toggles, in the order of their constants.
    size_t index = 0;
    for (const Line& line : read_asm(m_root + "/data/maps/toggleable_objects.asm", all)){
        if (line.op != "toggle_object_state" || line.args.empty()){
            continue;
        }
        if (index >= m_toggles.all().size()){
            throw std::runtime_error("more toggles than constants");
        }
        while (index < m_toggles.all().size() && !begins_with(m_toggles.all()[index].first, "TOGGLE_")){
            index++;
        }
        const std::string toggle = m_toggles.all().at(index++).first;
        const auto found = objects_of.find(line.args[0]);
        if (found == objects_of.end()){
            continue;
        }
        m_toggle_map[toggle] = found->second;
        for (Object& object : m_maps[found->second].objects){
            if (object.name == line.args[0]){
                object.flag = toggle;
                object.hidden = line.args.size() >= 2 && line.args[1] == "OFF";
            }
        }
    }
}

void GameGen1::read_scripts(const std::set<std::string>& all){
    for (const char* const folder : {"scripts", "engine/events", "engine/slots", "engine/movie", "data/items"}){
        for (const std::string& file : asm_files(m_root + "/" + folder)){
            m_scripts.read(m_root, file.substr(m_root.size() + 1), all);
        }
    }
    for (const char* const file : {"data/events/prizes.asm", "data/events/trades.asm"}){
        m_scripts.read(m_root, file, all);
    }
    //  What is hidden on the maps: things, and machines with a script.
    std::map<std::string, std::vector<std::string>> functions;
    std::string now;
    for (const Line& line : read_asm(m_root + "/data/events/hidden_events.asm", all)){
        if (line.op == "hidden_events_for" && !line.args.empty()){
            now = line.args[0];
        }else if (begins_with(line.op, "hidden_") && line.args.size() >= 4 && m_data.find(now) != m_data.end()){
            const int x = m_map_numbers.value(line.args[0]);
            const int y = m_map_numbers.value(line.args[1]);
            m_data[now].signs.insert({x, y});
            const std::string place = "(" + std::to_string(x) + ", " + std::to_string(y) + ") ";
            if (line.args[2] == "HiddenItems"){
                m_data[now].hidden_items.insert(line.args[3]);
                m_hidden[now].push_back(place + line.args[3]);
            }else{
                functions[now].push_back(line.args[2]);
                m_hidden[now].push_back(place + line.args[2]);
            }
        }
    }

    for (std::pair<const std::string, Data>& one : m_data){
        const std::string stem = "scripts/" + one.second.label;
        std::vector<std::string> files = {stem + ".asm", stem + "_2.asm", stem + "_3.asm"};
        one.second.scripts = m_scripts.reached(files, functions[one.first], "scripts/");
        for (const Block* const block : one.second.scripts){
            for (const Line& line : block->lines){
                if (line.op == "dw_const" && line.args.size() >= 2 && begins_with(line.args[1], "TEXT_")){
                    one.second.texts[line.args[1]] = line.args[0];
                }
                if (!begins_with(block->file, stem)){
                    continue;
                }
                //  A map that the script names: it takes the player there.
                for (const std::string& arg : line.args){
                    if ((line.op == "ld" || line.op == "db") && m_maps.find(arg) != m_maps.end()){
                        m_more_ways[one.first].insert(arg);
                    }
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
    //  A house leads back to the street with its door.
    for (const std::pair<const std::string, Map>& one : m_maps){
        for (const Warp& warp : one.second.warps){
            if (!warp.to.empty() && one.second.number < m_map_numbers.get("REDS_HOUSE_1F", "map")){
                m_doors_back[warp.to].insert(one.first);
            }
        }
    }
    //  Holes.
    const std::pair<const char*, const char*> holes[] = {
        {"SEAFOAM_ISLANDS_1F", "SEAFOAM_ISLANDS_B1F"}, {"SEAFOAM_ISLANDS_B1F", "SEAFOAM_ISLANDS_B2F"},
        {"SEAFOAM_ISLANDS_B2F", "SEAFOAM_ISLANDS_B3F"}, {"SEAFOAM_ISLANDS_B3F", "SEAFOAM_ISLANDS_B4F"},
        {"VICTORY_ROAD_3F", "VICTORY_ROAD_2F"}, {"POKEMON_MANSION_3F", "POKEMON_MANSION_1F"},
        {"POKEMON_MANSION_3F", "POKEMON_MANSION_2F"},
    };
    for (const std::pair<const char*, const char*>& hole : holes){
        m_more_ways[hole.first].insert(hole.second);
    }
}

void GameGen1::read_wild(){
    //  In parts of 256.
    const int parts[10] = {51, 51, 39, 25, 25, 25, 13, 13, 11, 3};
    //  Which table a map has, in the order of the maps.
    std::vector<std::string> tables;
    for (const Line& line : read_asm(m_root + "/data/wild/grass_water.asm", {})){
        if (line.op == "dw" && line.args.size() == 1 && ends_with(line.args[0], "WildMons")){
            tables.push_back(line.args[0]);
        }
    }
    const std::vector<std::string> files = asm_files(m_root + "/data/wild/maps");
    for (const std::string& edition : m_editions){
        std::map<std::string, std::vector<std::pair<int, std::string>>> grass, water;
        for (const std::string& file : files){
            std::string label;
            int kind = 0;
            for (const Line& line : read_asm(file, m_defines[edition])){
                label = line.label.empty() ? label : line.label;
                kind =
                    line.op == "def_grass_wildmons" ? 1 : line.op == "def_water_wildmons" ? 2 :
                    begins_with(line.op, "end_") ? 0 : kind;
                if (line.op == "db" && line.args.size() == 2 && kind != 0){
                    (kind == 1 ? grass : water)[label].emplace_back(m_items.value(line.args[0]), line.args[1]);
                }
            }
        }
        for (const std::string& name : m_names){
            const size_t number = (size_t)m_maps[name].number;
            if (number >= tables.size()){
                continue;
            }
            const auto add = [&](const std::vector<std::pair<int, std::string>>& all){
                int sum = 0;
                std::map<std::string, int> share;
                for (size_t c = 0; c < all.size() && c < 10; c++){
                    share[all[c].second] += parts[c];
                    sum += parts[c];
                }
                for (size_t c = 0; c < all.size() && c < 10; c++){
                    add_wild(name, edition, all[c].second, all[c].first, 0);
                }
                for (const std::pair<const std::string, int>& one : share){
                    for (const Wild& there : wild(name, edition)){
                        if (there.species == one.first){
                            add_wild(name, edition, one.first, there.lowest, (one.second * 100 + sum / 2) / sum);
                        }
                    }
                }
            };
            //  Those of the water only where there are none on land.
            add(grass[tables[number]].empty() ? water[tables[number]] : grass[tables[number]]);
        }
    }
}


int GameGen1::tile(const std::string& name, int x, int y) const{
    const Map& one = map(name);
    const Data& data = m_data.at(name);
    if (x < 0 || y < 0 || x >= one.width || y >= one.height){
        return -1;
    }
    const size_t block = (size_t)(y / 2 * (one.width / 2) + x / 2);
    if (block >= data.blocks.size()){
        return -1;
    }
    //  Of the four tiles of a step the lower left one counts.
    const size_t index = (size_t)data.blocks[block] * 16 + (size_t)((y % 2 * 2 + 1) * 4 + x % 2 * 2);
    const std::vector<unsigned char>& tiles = m_tilesets.at(data.tileset).blocks;
    return index < tiles.size() ? tiles[index] : -1;
}
Game::Floor GameGen1::floor(const std::string& name, int x, int y) const{
    const int here = tile(name, x, y);
    const Data& data = m_data.at(name);
    const Tileset& tileset = m_tilesets.at(data.tileset);
    if (here < 0){
        return Floor::WALL;
    }
    if (here == tileset.grass){
        return Floor::WILD;
    }
    if (tileset.passable.find(here) != tileset.passable.end()){
        //  In a cave they come everywhere, in the forest only in the grass.
        const bool cave =
            map(name).number >= m_map_numbers.get("REDS_HOUSE_1F", "map") && data.tileset != "FOREST" &&
            !wild(name, m_editions[0]).empty();
        return cave ? Floor::WILD : Floor::LAND;
    }
    if (tileset.water && (here == 0x14 || (here == 0x32 && data.tileset == "SHIP_PORT") || (here == 0x48 && data.tileset == "FOREST"))){
        return Floor::WATER;
    }
    return Floor::WALL;
}
bool GameGen1::tree(const std::string& name, int x, int y) const{
    const int here = tile(name, x, y);
    const std::string& tileset = m_data.at(name).tileset;
    return (tileset == "OVERWORLD" && here == 0x3d) || (tileset == "GYM" && here == 0x50);
}
bool GameGen1::counter(const std::string& name, int x, int y) const{
    const std::set<int>& counters = m_tilesets.at(data(name).tileset).counters;
    return counters.find(tile(name, x, y)) != counters.end();
}
bool GameGen1::thing(const std::string& name, int x, int y) const{
    const std::set<std::pair<int, int>>& signs = data(name).signs;
    return signs.find({x, y}) != signs.end();
}

bool GameGen1::sells(const std::string& name, const std::string& item) const{
    for (const Object& object : map(name).objects){
        if (clerk_sells(name, object, item)){
            return true;
        }
    }
    return false;
}
bool GameGen1::clerk_sells(const std::string& name, const Object& clerk, const std::string& item) const{
    const Data& data = m_data.at(name);
    const auto text = data.texts.find(clerk.script);
    const Block* const block = text == data.texts.end() ? nullptr : m_scripts.find(text->second);
    if (block == nullptr){
        return false;
    }
    for (const Line& line : block->lines){
        if (line.op == "script_mart" && std::find(line.args.begin(), line.args.end(), item) != line.args.end()){
            return true;
        }
    }
    return false;
}

bool GameGen1::gives_pokemon(const std::string& name, const std::string& species) const{
    for (const Block* const block : data(name).scripts){
        for (const Line& line : block->lines){
            for (const std::string& arg : line.args){
                if (m_dex.has("DEX_" + arg) && same_family(arg, species)){
                    return true;
                }
            }
        }
    }
    return false;
}

std::vector<std::string> GameGen1::where_set(const std::string& name, const Cond& condition) const{
    std::vector<std::string> ret;
    const Data& data = this->data(name);
    const auto add = [&](const Block& block, const Line& line){
        ret.push_back(block.file + ":" + std::to_string(line.number) + ", " + block.label);
    };
    switch (condition.what){
    case What::EVENT:{
        const int number = event(condition.name);
        for (const Block* const block : data.scripts){
            for (const Line& line : block->lines){
                const bool sets = begins_with(line.op, "SetEvent") || begins_with(line.op, "CheckAndSetEvent");
                const bool clears = begins_with(line.op, "ResetEvent") || begins_with(line.op, "CheckAndResetEvent");
                if (condition.is_not ? !clears : !sets && line.op != "trainer"){
                    continue;
                }
                bool fits = std::find(line.args.begin(), line.args.end(), condition.name) != line.args.end();
                if (ends_with(line.op, "EventRange") && line.args.size() >= 2 && m_events.has(line.args[0]) && m_events.has(line.args[1])){
                    fits = number >= m_events.value(line.args[0]) && number <= m_events.value(line.args[1]);
                }
                if (fits){
                    add(*block, line);
                }
            }
        }
        //  The quiz machines work out which of the gates it is.
        if (!condition.is_not && name == "CINNABAR_GYM" && begins_with(condition.name, "EVENT_CINNABAR_GYM_GATE")){
            ret.push_back("engine/events/hidden_events/cinnabar_gym_quiz.asm, CinnabarGymQuiz_AskQuestion");
        }
        //  So do the guards, and each looks at the next badge.
        if (!condition.is_not && name == "ROUTE_23" && begins_with(condition.name, "EVENT_PASSED_") && ends_with(condition.name, "BADGE_CHECK")){
            ret.push_back("scripts/Route23.asm, Route23DefaultScript");
        }
        if (condition.is_not && ret.empty()){
            ret.push_back("(not set at the start of the game)");
        }
        break;
    }
    case What::GONE:{
        m_toggles.get(condition.name, "toggle");
        const auto place = m_toggle_map.find(condition.name);
        if (place != m_toggle_map.end() && place->second == name){
            for (const Object& object : map(name).objects){
                //  A ball that is picked up, and a Pokemon that was battled.
                if (object.flag != condition.name || condition.is_not){
                    continue;
                }
                if (!object.item.empty()){
                    ret.push_back("object " + object.name + " (" + object.item + ")");
                }else if (data.standing.find(object.name) != data.standing.end()){
                    ret.push_back("object " + object.name + " (a Pokemon to battle)");
                }
            }
        }
        for (const Block* const block : data.scripts){
            for (const Line& line : block->lines){
                if (std::find(line.args.begin(), line.args.end(), condition.name) != line.args.end()){
                    add(*block, line);
                }
            }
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
        if (data.hidden_items.find(condition.name) != data.hidden_items.end()){
            ret.push_back("hidden");
        }
        for (const Block* const block : data.scripts){
            for (size_t c = 0; c < block->lines.size(); c++){
                const Line& line = block->lines[c];
                if (std::find(line.args.begin(), line.args.end(), condition.name) == line.args.end()){
                    continue;
                }
                //  Only looked for, or taken away?
                bool asks = line.op == "cp";
                for (size_t n = c + 1; n < block->lines.size() && n <= c + 3; n++){
                    for (const std::string& arg : block->lines[n].args){
                        asks = asks || arg == "IsItemInBag" || arg == "RemoveItemByID" || arg == "GetQuantityOfItemInBag";
                    }
                }
                if (!asks){
                    add(*block, line);
                }
            }
        }
        break;
    }
    case What::BADGE:{
        badge(condition.name);
        for (const Block* const block : data.scripts){
            for (const Line& line : block->lines){
                if (line.op == "set" && !line.args.empty() && line.args[0] == "BIT_" + condition.name + "BADGE"){
                    add(*block, line);
                }
            }
        }
        break;
    }
    case What::TOWN:
        town(condition.name);
        if (condition.name == name){
            ret.push_back("by being there");
        }
        break;
    case What::HALL:
        if (name == "HALL_OF_FAME" || name == "CHAMPIONS_ROOM"){
            ret.push_back("the Hall of Fame");
        }
        break;
    default:
        break;
    }
    return ret;
}

}


std::unique_ptr<Game> read_gen1(const std::string& checkout){
    return std::make_unique<GameGen1>(checkout);
}


}
