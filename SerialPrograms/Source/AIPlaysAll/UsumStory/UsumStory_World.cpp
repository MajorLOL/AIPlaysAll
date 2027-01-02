/*  AIPlaysAll Pokemon Ultra Sun and Ultra Moon: where the player is, and what goes on
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include "UsumStory_World.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace UsumStory{


namespace{


//  ---- Version 1.2. Where a name has an offset after "+", it is from the object before it.

//  Three places next to each other: the manager of the scenes (+0) and of the game (+0x28).
//  So long an object is looked for by following the pointers, when the 3DS can search too.
constexpr double LONGEST_WALK_MS = 8000;
constexpr uint32_t ROOTS = 0x6a599c;
constexpr uint32_t ROOTS_GAME = 0x28;
//  The manager of the game: that of the scenes again, the events, the data, the place.
constexpr uint32_t GAME_PARTS = 0x1c;
//  The data of the game.
constexpr uint32_t DATA_SAVE = 0x04;
constexpr uint32_t DATA_ZONES = 0x54;
constexpr uint32_t DATA_MODELS = 0xcc;
//  The place: what is here now, and in that the zone.
constexpr uint32_t PLACE_NOW = 0x88;
constexpr uint32_t NOW_PLAYER = 0x18;
//  The models: the player first, then the others.
constexpr uint32_t MODELS_LIST = 0x0c;
constexpr size_t MODELS = 35;
constexpr uint32_t MODEL_THERE = 0xbc;
constexpr uint32_t MODEL_POSITION = 0x3b0;
constexpr uint32_t MODEL_DIRECTION = 0x424;
constexpr size_t MODEL_BYTES = MODEL_DIRECTION + 16 - MODEL_POSITION;
//  The save: flags and counters, money and stamps.
constexpr uint32_t SAVE_STORY = 0x15d8;
constexpr uint32_t SAVE_MISC = 0x38e0;
constexpr uint32_t MISC_STAMPS = 0x0c;
//  The map on the lower screen.
constexpr uint32_t MAP_VIEW = 0xd0;
constexpr uint32_t VIEW_MAP = 0x170;
constexpr uint32_t VIEW_FLAG = 0x19c;
//  Buttons and touch, as the 3DS gives them to every game.
constexpr uint32_t BUTTONS = 0x6bb2e4;
//  Two places, for the two games.
constexpr uint32_t VERSION = 0x3e5884;

//  The classes.
constexpr uint32_t CLASS_SAVE = 0x64f4a0;
constexpr uint32_t CLASS_STORY = 0x64c1cc;
constexpr uint32_t CLASS_MISC = 0x64f384;
constexpr uint32_t CLASS_MODELS = 0x64c628;
constexpr uint32_t CLASS_PLAYER = 0x64c538;
constexpr uint32_t CLASS_ZONES = 0x64bdd0;
constexpr uint32_t CLASS_VIEW = 0x64786c;
constexpr uint32_t CLASS_TEXT = 0x64787c;
constexpr uint32_t CLASS_LIST = 0x647b9c;
//  In the parts of the game that are loaded when they are needed.
constexpr uint32_t FIELD_STATE = 0xd735c;
constexpr uint32_t FIELD_MENU_MAP = 0x183a0;
constexpr uint32_t BATTLE_VIEW = 0x10a528;
//  Events.
constexpr uint32_t EVENT_BATTLE = 0x64be14;
constexpr uint32_t EVENT_LOST = 0x64be5c;
constexpr uint32_t EVENT_DOOR = 0x64bec8;
constexpr uint32_t EVENT_MENU = 0x64bbb8;
constexpr uint32_t EVENT_SAVING = 0x64bea4;
constexpr uint32_t EVENT_APP = 0x64bcd0;

//  The parts that are loaded: the first one, and its header.
constexpr uint32_t FIRST_MODULE = 0x6df000;
constexpr uint32_t MODULE_HEADER = 0x80;
constexpr uint32_t MODULE_MAGIC = 0x44584946;   //  "FIXD"
constexpr size_t MOST_MODULES = 60;

constexpr uint32_t CODE_START = 0x100000;
constexpr uint32_t HEAP_START = 0x30000000;
constexpr uint32_t HEAP_END = 0x34184000;
constexpr size_t MOST_BYTES = 512;
//  So much of an object is looked through for pointers.
constexpr size_t OBJECT_BYTES = 0x100;


uint32_t u32_at(const std::vector<uint8_t>& bytes, size_t at){
    return at + 4 > bytes.size() ? 0 :
        (uint32_t)bytes[at] | ((uint32_t)bytes[at + 1] << 8) | ((uint32_t)bytes[at + 2] << 16) | ((uint32_t)bytes[at + 3] << 24);
}
uint16_t u16_at(const std::vector<uint8_t>& bytes, size_t at){
    return at + 2 > bytes.size() ? (uint16_t)0 : (uint16_t)(bytes[at] | (bytes[at + 1] << 8));
}
float float_at(const std::vector<uint8_t>& bytes, size_t at){
    const uint32_t bits = u32_at(bytes, at);
    float ret;
    static_assert(sizeof(ret) == sizeof(bits));
    std::memcpy(&ret, &bits, sizeof(ret));
    return ret;
}
bool in_heap(uint32_t address){
    return address >= HEAP_START && address < HEAP_END && address % 4 == 0;
}
bool possible(const Place& place){
    for (const float value : {place.x, place.y, place.z}){
        if (!std::isfinite(value) || std::abs(value) > 1000000){
            return false;
        }
    }
    return std::isfinite(place.yaw);
}


struct ZoneNames{
    int first;
    int last;
    const char* name;
};
//  (The first that has the zone: a town can have a shop in between the numbers of others.)
constexpr ZoneNames ZONES[] = {
    {0, 2, "Route 1, Hau'oli Outskirts"}, {3, 5, "Route 1"}, {6, 6, "Route 3"}, {7, 7, "Route 2"}, {8, 8, "Kala'e Bay"},
    {9, 10, "Melemele Sea"}, {11, 11, "Big Wave Beach"}, {12, 12, "Hau'oli City, Beachfront"}, {13, 13, "Hau'oli City, Shopping District"},
    {14, 15, "Hau'oli City, Marina"}, {16, 18, "Iki Town"}, {19, 19, "Mahalo Trail"}, {20, 21, "Mahalo Trail, Plank Bridge"},
    {22, 25, "Ruins of Conflict"}, {26, 27, "Ten Carat Hill"}, {28, 28, "Hau'oli Cemetery"}, {29, 29, "Melemele Meadow"},
    {30, 30, "Seaward Cave"}, {31, 31, "Berry Fields"}, {32, 32, "Sandy Cave"}, {33, 33, "Verdant Cavern"}, {34, 34, "Verdant Cavern, Totem's Den"},
    {35, 38, "a house on Route 1"}, {39, 45, "a house in Iki Town"}, {46, 47, "a house on Route 1"}, {48, 48, "a building in Hau'oli City"},
    {49, 50, "a building on Route 2"}, {51, 53, "a building in Hau'oli City"}, {54, 54, "a house at the Berry Fields"}, {55, 62, "Trainers' School"},
    {63, 71, "a building in Hau'oli City"}, {72, 73, "a building on Route 2"}, {74, 76, "a building in Hau'oli City"}, {77, 77, "a building on Route 1"},
    {78, 78, "a building in Hau'oli City"}, {79, 79, "the Pokemon Center of Route 2"}, {80, 80, "Route 4"}, {81, 81, "Route 5"}, {82, 82, "Route 6"},
    {83, 83, "Route 7"}, {84, 84, "Route 8"}, {85, 85, "Route 9"}, {86, 86, "Hano Grand Resort"}, {87, 87, "Hano Beach"}, {88, 88, "Heahea Beach"},
    {89, 89, "Paniola Town"}, {90, 90, "Heahea City"}, {91, 91, "Konikoni City"}, {92, 92, "Royal Avenue"}, {93, 93, "Dividing Peak Tunnel"},
    {94, 96, "Ruins of Life"}, {97, 97, "Memorial Hill"}, {98, 98, "Akala Outskirts"}, {99, 99, "Diglett's Tunnel"}, {100, 101, "Wela Volcano Park"},
    {102, 104, "Brooklet Hill"}, {105, 109, "Lush Jungle"}, {110, 113, "a building in Paniola Town"}, {114, 122, "a building in Konikoni City"},
    {123, 137, "a building in Heahea City"}, {138, 138, "a building on Route 8"}, {139, 139, "Hano Grand Resort"}, {140, 140, "a building on Royal Avenue"},
    {141, 142, "a building on Route 8"}, {143, 143, "a building on Royal Avenue"}, {144, 145, "a building in Konikoni City"}, {146, 146, "a building on Route 9"},
    {147, 147, "Battle Royal Dome"}, {148, 148, "a building on Route 8"}, {149, 151, "Paniola Ranch"}, {152, 152, "a building in Heahea City"},
    {153, 154, "a building in Konikoni City"}, {155, 155, "a building on Royal Avenue"}, {156, 156, "a building in Heahea City"}, {157, 157, "Pikachu Valley"},
    {158, 158, "a building in Heahea City"}, {159, 159, "a building on Royal Avenue"}, {160, 160, "a building on Route 8"}, {161, 161, "a building in Konikoni City"},
    {162, 162, "a building in Paniola Town"}, {163, 163, "a building on Route 5"}, {164, 164, "Route 10"}, {165, 165, "Route 11"}, {166, 166, "Ula'ula Beach"},
    {167, 167, "Route 13"}, {168, 168, "Tapu Village"}, {169, 169, "Route 14"}, {170, 170, "Route 15"}, {171, 171, "Route 16"}, {172, 172, "Route 17"},
    {173, 173, "Route 12"}, {174, 174, "Malie City"}, {175, 175, "Outer Cape"}, {176, 176, "Po Town"}, {177, 184, "Haina Desert"}, {185, 185, "Ula'ula Meadow"},
    {186, 186, "Malie Garden"}, {187, 187, "Mount Hokulani"}, {188, 188, "Blush Mountain"}, {189, 191, "Ruins of Abundance"}, {192, 195, "Lake of the Sunne"},
    {196, 199, "Lake of the Moone"}, {200, 207, "Mount Lanakila"}, {208, 219, "Shady House"}, {220, 222, "Abandoned Thrifty Megamart"},
    {223, 233, "a building in Malie City"}, {234, 236, "Aether House"}, {237, 238, "a building on Route 13"}, {239, 241, "a building on Route 16 or 17"},
    {242, 245, "Hokulani Observatory"}, {246, 246, "a building on Blush Mountain"}, {247, 247, "a building at the Outer Cape"}, {248, 248, "Aether House"},
    {249, 250, "a building on Route 13"}, {251, 257, "Pokemon League"}, {258, 258, "a building in Malie City"}, {259, 259, "a building in Tapu Village"},
    {260, 260, "a building in Po Town"}, {261, 261, "a building on Route 16 or 17"}, {262, 262, "a building on Mount Lanakila"}, {263, 263, "a building on Mount Hokulani"},
    {264, 264, "Poni Wilds"}, {265, 265, "Ancient Poni Path"}, {266, 266, "Poni Breaker Coast"}, {267, 270, "Poni Grove, Plains, Coast or Gauntlet"},
    {271, 271, "Poni Beach"}, {272, 272, "Seafolk Village"}, {273, 273, "Poni Meadow"}, {274, 279, "Vast Poni Canyon"}, {280, 283, "the Altar"},
    {284, 286, "Ruins of Hope"}, {287, 289, "Resolution Cave"}, {290, 290, "Exeggutor Island"}, {291, 291, "Plains Grotto"}, {292, 296, "a building in Seafolk Village"},
    {297, 298, "a house on the Ancient Poni Path"}, {299, 299, "a building in Seafolk Village"}, {300, 303, "Battle Tree"}, {304, 317, "Aether Paradise"},
    {318, 320, "a building on Route 1"}, {321, 321, "Ultra Space"}, {322, 323, "Ultra Megalopolis"}, {324, 325, "Megalo Tower"}, {326, 336, "Ultra Space"},
    {337, 337, "Aether Paradise"}, {338, 379, "Team Rocket's Castle"},
};


}   //  namespace



std::string zone_name(int zone){
    for (const ZoneNames& names : ZONES){
        if (zone >= names.first && zone <= names.last){
            return names.name;
        }
    }
    return "";
}

double distance(const Place& a, const Place& b){
    return std::hypot((double)a.x - b.x, (double)a.z - b.z);
}

const char* doing_name(Doing doing){
    switch (doing){
    case Doing::LOADING:    return "loading";
    case Doing::WALKING:    return "walking";
    case Doing::EVENT:      return "event";
    case Doing::MENU:       return "menu";
    case Doing::BATTLE:     return "battle";
    case Doing::UNKNOWN:    break;
    }
    return "unknown";
}

std::vector<std::string> pressed(uint32_t before, uint32_t now){
    static constexpr const char* NAMES[12] = {"A", "B", "SELECT", "START", "RIGHT", "LEFT", "UP", "DOWN", "R", "L", "X", "Y"};
    std::vector<std::string> ret;
    for (size_t c = 0; c < 12; c++){
        if ((now >> c & 1) != 0 && (before >> c & 1) == 0){
            ret.emplace_back(NAMES[c]);
        }
    }
    return ret;
}

bool Story::flag(size_t number) const{
    return number / 8 < flags.size() && (flags[number / 8] >> (number % 8) & 1) != 0;
}
int Story::counter() const{
    return works.size() > 68 ? works[68] : -1;
}


World::World(UsumRng::Console& console)
    : m_console(console)
{}


void World::forget(){
    m_modules.clear();
    m_scene = 0;
    m_field_state = 0;
    m_player = 0;
    m_map = 0;
    m_map_stack = 0;
}


//  ---- Reading

std::optional<std::vector<uint8_t>> World::get(uint32_t address, size_t size){
    double ms = 0;
    return get(address, size, ms);
}
std::optional<std::vector<uint8_t>> World::get(uint32_t address, size_t size, double& ms){
    if (address < CODE_START || address >= HEAP_END){
        return std::nullopt;
    }
    std::vector<uint8_t> bytes;
    if (m_console.read(address, size, bytes, ms) && bytes.size() == size){
        return bytes;
    }
    //  Is the game gone, or is only this place not there?
    double other = 0;
    if (!m_console.read(ROOTS, 4, bytes, other) || bytes.size() != 4){
        throw Gone();
    }
    return std::nullopt;
}
uint32_t World::word(uint32_t address){
    const auto bytes = get(address, 4);
    return bytes ? u32_at(*bytes, 0) : 0;
}

void World::load_modules(){
    m_modules.clear();
    uint32_t address = FIRST_MODULE;
    for (size_t c = 0; c < MOST_MODULES && address >= FIRST_MODULE && address < HEAP_START && address % 0x1000 == 0; c++){
        const auto header = get(address + MODULE_HEADER, 12);
        if (!header || u32_at(*header, 0) != MODULE_MAGIC){
            break;
        }
        std::string name;
        if (const auto text = get(u32_at(*header, 4), 24)){
            for (const uint8_t letter : *text){
                if (letter < 0x21 || letter > 0x7e){
                    break;
                }
                name += (char)letter;
            }
        }
        m_modules.push_back({address, std::move(name)});
        address = u32_at(*header, 8);
        if (std::any_of(m_modules.begin(), m_modules.end(), [&](const Module& module){ return module.address == address; })){
            break;
        }
    }
}
const World::Module* World::module_of(uint32_t vtable){
    const Module* ret = nullptr;
    for (const Module& module : m_modules){
        if (module.address <= vtable && (ret == nullptr || module.address > ret->address)){
            ret = &module;
        }
    }
    return ret;
}
bool World::is_of(uint32_t vtable, const char* name, uint32_t offset){
    return std::any_of(m_modules.begin(), m_modules.end(), [&](const Module& module){
        return module.name == name && module.address + offset == vtable;
    });
}
std::vector<std::string> World::modules(){
    load_modules();
    std::vector<std::string> ret;
    for (const Module& module : m_modules){
        ret.emplace_back(module.name);
    }
    return ret;
}
bool World::has_module(const std::string& name){
    load_modules();
    return std::any_of(m_modules.begin(), m_modules.end(), [&](const Module& module){ return module.name == name; });
}
bool World::is_class(uint32_t address, const char* module, uint32_t offset){
    const uint32_t vtable = in_heap(address) ? word(address) : 0;
    return vtable != 0 && (*module == 0 ? vtable == offset : is_of(vtable, module, offset));
}
std::optional<uint32_t> World::find_object(const char* module, uint32_t offset, int steps){
    load_modules();
    const uint32_t scenes = word(ROOTS);
    std::vector<uint32_t> now{scenes};
    std::set<uint32_t> seen;
    const double began = m_console.real_ms();
    for (int step = 0; step <= steps + 1; step++){
        std::vector<uint32_t> next;
        for (const uint32_t address : now){
            if (m_console.real_ms() - began > LONGEST_WALK_MS && can_search()){
                //  Over Wi-Fi this can take longer than a search of the whole memory.
                double took_ms = 0;
                uint32_t vtable = *module == 0 ? offset : 0;
                for (const Module& one : m_modules){
                    vtable = *module != 0 && one.name == module ? one.address + offset : vtable;
                }
                return vtable != 0 ? find_class(vtable, took_ms) : std::nullopt;
            }
            const auto all = in_heap(address) ? get(address, step == 0 ? 0x20 : OBJECT_BYTES) : std::nullopt;
            if (!all){
                continue;
            }
            if (step > 0){
                const uint32_t vtable = u32_at(*all, 0);
                if (*module == 0 ? vtable == offset : is_of(vtable, module, offset)){
                    return address;
                }
            }
            for (size_t c = 0; c + 4 <= all->size(); c += 4){
                const uint32_t pointer = u32_at(*all, c);
                if (in_heap(pointer) && seen.insert(pointer).second){
                    next.emplace_back(pointer);
                }
            }
        }
        now = std::move(next);
    }
    return std::nullopt;
}


std::string World::version(){
    const auto text = get(VERSION, 20);
    if (!text){
        return "";
    }
    const std::string all(text->begin(), text->end());
    return
        all.substr(0, 16) == "fnCAH3KrGIl9dgSd" ? "Ultra Sun 1.2" :
        all.substr(4, 16) == "b3Gq6LF6EqE1bvKy" ? "Ultra Moon 1.2" : "";
}

std::vector<World::Check> World::check(){
    std::vector<Check> ret;
    const uint32_t scenes = word(ROOTS);
    const uint32_t game = word(ROOTS + ROOTS_GAME);
    const auto parts = in_heap(game) ? get(game + GAME_PARTS, 20) : std::nullopt;
    ret.push_back({"the manager of the game", game, parts ? u32_at(*parts, 0) : 0, scenes});
    if (!parts || !in_heap(scenes)){
        return ret;
    }
    const uint32_t data = u32_at(*parts, 8);
    const uint32_t here = u32_at(*parts, 16);
    const auto object = [&](const char* what, uint32_t address, uint32_t should){
        ret.push_back({what, address, in_heap(address) ? word(address) : 0, should});
        return address;
    };
    const uint32_t save = object("the save", in_heap(data) ? word(data + DATA_SAVE) : 0, CLASS_SAVE);
    if (ret.back().ok()){
        (void)object("the flags of the story", save + SAVE_STORY, CLASS_STORY);
        (void)object("the money and the stamps", save + SAVE_MISC, CLASS_MISC);
    }
    (void)object("the zones", in_heap(data) ? word(data + DATA_ZONES) : 0, CLASS_ZONES);
    const uint32_t models = object("the models", in_heap(data) ? word(data + DATA_MODELS) : 0, CLASS_MODELS);
    if (ret.back().ok()){
        const uint32_t player = object("the player", word(models + MODELS_LIST), CLASS_PLAYER);
        const uint32_t now = in_heap(here) ? word(here + PLACE_NOW) : 0;
        ret.push_back({"the place", now, in_heap(now) ? word(now + NOW_PLAYER) : 0, player});
    }
    return ret;
}


//  ---- What goes on

Moment World::look(){
    Moment ret;
    ret.ms = m_console.now();
    ret.doing = Doing::LOADING;
    const auto roots = get(ROOTS, ROOTS_GAME + 4);
    const uint32_t scenes = roots ? u32_at(*roots, 0) : 0;
    const uint32_t game = roots ? u32_at(*roots, ROOTS_GAME) : 0;
    if (!in_heap(scenes) || !in_heap(game)){
        return ret;
    }
    const uint32_t scene = word(scenes);
    if (!in_heap(scene)){
        m_scene = 0;
        return ret;
    }
    const uint32_t scene_class = word(scene);
    if (scene != m_scene){
        m_scene = 0;
        m_field_state = 0;
        m_player = 0;
        m_map = 0;
        load_modules();
    }
    if (scene_class < FIRST_MODULE){
        char text[20];
        snprintf(text, sizeof(text), "main:%08x", (unsigned)scene_class);
        ret.scene = text;
    }else if (const Module* module = module_of(scene_class)){
        ret.scene = module->name;
    }
    m_scene = scene;

    const auto parts = get(game + GAME_PARTS, 20);
    if (!parts || u32_at(*parts, 0) != scenes){
        ret.doing = Doing::UNKNOWN;
        return ret;
    }
    const uint32_t events = u32_at(*parts, 4);
    const uint32_t data = u32_at(*parts, 8);
    const uint32_t here = u32_at(*parts, 16);
    const uint32_t event = in_heap(events) ? word(events) : 0;
    ret.event = in_heap(event) ? word(event) : 0;
    ret.lost = ret.event == EVENT_LOST;

    if (ret.scene == "Battle"){
        ret.doing = Doing::BATTLE;
        return ret;
    }
    if (ret.scene == "TitleMenu"){
        return ret;
    }
    if (ret.scene != "FieldRo"){
        ret.doing = ret.event == EVENT_BATTLE ? Doing::BATTLE : Doing::MENU;
        return ret;
    }

    //  The state of the field is an object inside the scene, at another place on each map.
    if (m_field_state == 0){
        for (uint32_t at = 0; at < 0x800 && m_field_state == 0; at += MOST_BYTES){
            const auto bytes = get(scene + at, MOST_BYTES);
            for (size_t c = 0; bytes && c < MOST_BYTES; c += 4){
                if (is_of(u32_at(*bytes, c), "FieldRo", FIELD_STATE)){
                    m_field_state = scene + at + (uint32_t)c;
                    break;
                }
            }
        }
    }
    int state = -1;
    if (m_field_state != 0){
        const auto bytes = get(m_field_state, 8);
        if (bytes && is_of(u32_at(*bytes, 0), "FieldRo", FIELD_STATE)){
            state = (int)u32_at(*bytes, 4);
        }else{
            m_field_state = 0;
        }
    }

    //  The zone, and where the player is in it.
    const uint32_t now = in_heap(here) ? word(here + PLACE_NOW) : 0;
    const auto place = in_heap(now) ? get(now + NOW_PLAYER, 8) : std::nullopt;
    const uint32_t player = place ? u32_at(*place, 0) : 0;
    if (player != m_player && in_heap(player)){
        const uint32_t models = in_heap(data) ? word(data + DATA_MODELS) : 0;
        m_player = word(player) == CLASS_PLAYER && in_heap(models) && word(models + MODELS_LIST) == player ? player : 0;
    }
    if (in_heap(player) && player == m_player){
        const auto bytes = get(player + MODEL_POSITION, MODEL_BYTES, ret.ms);
        if (bytes){
            const size_t turn = MODEL_DIRECTION - MODEL_POSITION;
            Place found{
                float_at(*bytes, 0), float_at(*bytes, 4), float_at(*bytes, 8),
                (float)(2 * std::atan2(float_at(*bytes, turn + 4), float_at(*bytes, turn + 12)) * 180 / 3.14159265358979)
            };
            if (found.yaw > 180){
                found.yaw -= 360;
            }else if (found.yaw <= -180){
                found.yaw += 360;
            }
            if (possible(found)){
                ret.place = found;
                const uint32_t zone = u32_at(*place, 4);
                ret.zone = zone < 380 ? (int)zone : -1;
            }
        }
    }

    switch (state){
    case 0:
        ret.doing = !ret.place ? Doing::LOADING :
            ret.event == 0 ? Doing::WALKING :
            ret.event == EVENT_DOOR ? Doing::LOADING :
            ret.event == EVENT_BATTLE ? Doing::BATTLE :
            ret.event == EVENT_MENU || ret.event == EVENT_SAVING || ret.event == EVENT_APP ? Doing::MENU :
            Doing::EVENT;
        break;
    case 4:
        ret.doing = Doing::MENU;
        break;
    case 0x1e:
        //  A wild Pokemon: the battle comes.
        ret.doing = Doing::BATTLE;
        break;
    case -1:
        ret.doing = Doing::UNKNOWN;
        break;
    default:
        ret.doing = Doing::EVENT;
    }
    return ret;
}

std::optional<Goal> World::goal(){
    const uint32_t scenes = word(ROOTS);
    const auto stack = in_heap(scenes) ? get(scenes, 32) : std::nullopt;
    if (!stack){
        return std::nullopt;
    }
    bool still_there = false;
    for (size_t c = 0; c < 32; c += 4){
        still_there |= m_map != 0 && u32_at(*stack, c) == m_map_stack;
    }
    if (!still_there){
        m_map = 0;
        for (size_t c = 0; c < 32 && u32_at(*stack, c) != 0; c += 4){
            const uint32_t entry = u32_at(*stack, c);
            if (!in_heap(entry) || !is_of(word(entry), "FieldMenu", FIELD_MENU_MAP)){
                continue;
            }
            const uint32_t view = word(entry + MAP_VIEW);
            if (in_heap(view) && word(view) == CLASS_VIEW){
                m_map = view;
                m_map_stack = entry;
            }
        }
    }
    if (m_map == 0){
        return std::nullopt;
    }
    const auto bytes = get(m_map + VIEW_MAP, VIEW_FLAG + 12 - VIEW_MAP);
    if (!bytes || (*bytes)[VIEW_FLAG + 8 - VIEW_MAP] == 0){
        return std::nullopt;
    }
    const Goal ret{(int)u32_at(*bytes, 0), float_at(*bytes, VIEW_FLAG - VIEW_MAP), float_at(*bytes, VIEW_FLAG + 4 - VIEW_MAP)};
    if (!possible({ret.x, 0, ret.z, 0})){
        return std::nullopt;
    }
    return ret;
}

std::optional<Held> World::held(){
    //  (A piece of memory of the 3DS, that it shares with the game.)
    const uint32_t shared = word(BUTTONS);
    if (shared < 0x10000000 || shared % 4 != 0){
        return std::nullopt;
    }
    const auto bytes = get(shared, 0x108);
    if (!bytes){
        return std::nullopt;
    }
    const uint32_t newest = u32_at(*bytes, 0x10);
    const uint32_t newest_touch = u32_at(*bytes, 0xa8 + 0x10);
    if (newest > 7 || newest_touch > 7){
        return std::nullopt;
    }
    Held ret;
    //  Everything since the last time: a short press can be over already.
    for (size_t c = 0; c < 8; c++){
        ret.buttons |= u32_at(*bytes, 0x28 + 16 * c) & 0xfff;
    }
    const size_t at = 0x28 + 16 * newest;
    //  (156 is the farthest that the circle pad goes.)
    ret.x = std::clamp((int16_t)u16_at(*bytes, at + 12) / 156.0, -1.0, 1.0);
    ret.y = std::clamp((int16_t)u16_at(*bytes, at + 14) / 156.0, -1.0, 1.0);
    const size_t touch = 0xa8 + 0x20 + 8 * newest_touch;
    if ((*bytes)[touch + 4] != 0){
        ret.touch_x = u16_at(*bytes, touch);
        ret.touch_y = u16_at(*bytes, touch + 2);
        if (ret.touch_x >= 320 || ret.touch_y >= 240){
            return std::nullopt;
        }
    }
    return ret;
}

std::optional<Story> World::story(){
    const uint32_t game = word(ROOTS + ROOTS_GAME);
    const uint32_t data = in_heap(game) ? word(game + GAME_PARTS + 8) : 0;
    const uint32_t save = in_heap(data) ? word(data + DATA_SAVE) : 0;
    if (!in_heap(save) || word(save) != CLASS_SAVE || word(save + SAVE_STORY) != CLASS_STORY){
        return std::nullopt;
    }
    std::vector<uint8_t> all;
    const size_t size = 2 * WORKS + FLAGS / 8;
    while (all.size() < size){
        const auto bytes = get(save + SAVE_STORY + 4 + (uint32_t)all.size(), std::min(MOST_BYTES, size - all.size()));
        if (!bytes){
            return std::nullopt;
        }
        all.insert(all.end(), bytes->begin(), bytes->end());
    }
    Story ret;
    for (size_t c = 0; c < WORKS; c++){
        ret.works.push_back(u16_at(all, 2 * c));
    }
    ret.flags.assign(all.begin() + 2 * WORKS, all.end());
    const auto misc = get(save + SAVE_MISC, MISC_STAMPS + 4);
    if (misc && u32_at(*misc, 0) == CLASS_MISC){
        ret.stamps = u32_at(*misc, MISC_STAMPS) >> 4 & 0x7fff;
    }
    return ret;
}

std::optional<Battle> World::battle(){
    const uint32_t scenes = word(ROOTS);
    const uint32_t scene = in_heap(scenes) ? word(scenes) : 0;
    const uint32_t view = in_heap(scene) ? word(scene + 0x94) : 0;
    if (!in_heap(view) || !is_of(word(view), "Battle", BATTLE_VIEW)){
        return std::nullopt;
    }
    const uint32_t all = word(view + 0xd0);
    const auto sides = in_heap(all) ? get(all + 4, 2 * 0x1c) : std::nullopt;
    if (!sides){
        return std::nullopt;
    }
    Battle ret;
    for (size_t side = 0; side < 2; side++){
        const size_t at = 0x1c * side;
        const size_t count = (*sides)[at + 0x18];
        if (count == 0 || count > 6){
            return std::nullopt;
        }
        if (side == 1){
            ret.others_count = (int)count;
        }
        //  (The first is the one that fights. Whether the second does too is not known.)
        for (size_t c = 0; c < std::min<size_t>(count, 2); c++){
            const uint32_t record = u32_at(*sides, at + 4 * c);
            const auto bytes = in_heap(record) ? get(record + 0x0c, 16) : std::nullopt;
            if (!bytes){
                continue;
            }
            const Fighter fighter{u16_at(*bytes, 0), (*bytes)[0x0c], u16_at(*bytes, 4), u16_at(*bytes, 2)};
            if (fighter.species == 0 || fighter.species > 807 || fighter.level == 0 || fighter.level > 100 || fighter.hp > fighter.most_hp){
                return std::nullopt;
            }
            (side == 0 ? ret.mine : ret.others).push_back(fighter);
        }
    }
    return ret;
}

std::vector<Place> World::people(const Place& player){
    std::vector<Place> ret;
    const uint32_t game = word(ROOTS + ROOTS_GAME);
    const uint32_t data = in_heap(game) ? word(game + GAME_PARTS + 8) : 0;
    const uint32_t models = in_heap(data) ? word(data + DATA_MODELS) : 0;
    const auto list = in_heap(models) ? get(models + MODELS_LIST, 4 * MODELS) : std::nullopt;
    for (size_t c = 1; list && c < MODELS; c++){
        const uint32_t model = u32_at(*list, 4 * c);
        const auto there = in_heap(model) ? get(model + MODEL_THERE, 8) : std::nullopt;
        if (!there || u32_at(*there, 0) == 0 || u32_at(*there, 4) == 0){
            continue;
        }
        const auto bytes = get(model + MODEL_POSITION, 12);
        if (!bytes){
            continue;
        }
        const Place place{float_at(*bytes, 0), float_at(*bytes, 4), float_at(*bytes, 8), 0};
        if (possible(place)){
            ret.push_back(place);
        }
    }
    std::sort(ret.begin(), ret.end(), [&](const Place& a, const Place& b){ return distance(a, player) < distance(b, player); });
    return ret;
}


//  ---- Searching

bool World::can_search(){
    //  (What is at this place can just have become something else.)
    for (int c = 0; c < 3 && m_can_search < 0; c++){
        const auto what = get(ROOTS + ROOTS_GAME, 4);
        uint32_t found = 0;
        if (what && u32_at(*what, 0) != 0 && m_console.search(ROOTS, 0x100, *what, found)){
            m_can_search = 1;
        }else if (c == 2){
            m_can_search = 0;
            m_console.log("This 3DS does not search its memory itself: the program follows the pointers, which takes longer.", UsumRng::Console::Say::PLAIN);
        }
    }
    return m_can_search > 0;
}

std::optional<uint32_t> World::find_class(uint32_t vtable, double& took_ms){
    const double started = m_console.real_ms();
    const std::vector<uint8_t> what{(uint8_t)vtable, (uint8_t)(vtable >> 8), (uint8_t)(vtable >> 16), (uint8_t)(vtable >> 24)};
    std::optional<uint32_t> ret;
    //  (In pieces, for the 3DS answers nothing else meanwhile.)
    constexpr uint32_t PIECE = 0x400000;
    for (uint32_t at = HEAP_START; at < HEAP_END && !ret; at += PIECE){
        uint32_t from = at;
        const uint32_t until = std::min(at + PIECE, HEAP_END);
        while (from < until){
            uint32_t found = 0;
            if (!m_console.search(from, until - from, what, found)){
                break;
            }
            if (found % 4 == 0){
                ret = found;
                break;
            }
            from = found + 1;
        }
    }
    took_ms = m_console.real_ms() - started;
    return ret;
}
std::optional<uint32_t> World::find_list(double& took_ms){
    return find_class(CLASS_LIST, took_ms);
}
std::optional<uint32_t> World::find_text(double& took_ms){
    return find_class(CLASS_TEXT, took_ms);
}

std::string World::numbers_of(uint32_t address, size_t size){
    std::string ret;
    for (size_t at = 0; at < size; at += MOST_BYTES){
        const size_t piece = std::min(MOST_BYTES, size - at);
        const auto bytes = get(address + (uint32_t)at, piece);
        if (!bytes){
            break;
        }
        for (size_t c = 0; c + 4 <= piece; c += 4){
            const uint32_t value = u32_at(*bytes, c);
            ret += ret.empty() ? "" : " ";
            //  (A letter is 65 or more.)
            ret += value < 64 ? std::to_string(value) : value >= CODE_START && value < HEAP_END ? "p" : "-";
        }
    }
    return ret;
}


}
}
}
