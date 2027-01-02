/*  Sinnoh Story Generator: the floors of Platinum's Distortion World
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "DistortionWorld.h"

#include <cctype>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


enum : int{
    //  2048 bytes of tiles each, and boxes of 16-bit numbers.
    PLATFORM_BYTES = 20,
    HOP_BYTES = 40,
    FLOOR_BYTES = 12,
    FLOOR_HEADER = 20,
    NO_PLATFORM = 0xFFFF,
};

static std::string read_whole(const std::string& path){
    std::ifstream file(path, std::ios::binary);
    if (!file){
        throw DecompError("cannot read " + path);
    }
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}


//  The files in an archive of the DS.
static std::vector<Bytes> archive(const std::string& path){
    const std::string data = read_whole(path);
    const Bytes all(data, path);
    size_t table = 0;
    size_t files = 0;
    for (size_t at = 16; at + 8 <= all.size(); at += all.u32(at + 4)){
        const std::string kind = data.substr(at, 4);
        if (kind == "BTAF"){
            table = at;
        }else if (kind == "GMIF"){
            files = at + 8;
        }
        if (all.u32(at + 4) == 0){
            break;
        }
    }
    if (table == 0 || files == 0){
        throw DecompError(path + " is no archive");
    }
    std::vector<Bytes> ret;
    const size_t count = all.u16(table + 8);
    for (size_t i = 0; i < count; i++){
        const size_t first = files + all.u32(table + 12 + i * 8);
        const size_t last = files + all.u32(table + 16 + i * 8);
        if (first > last || last > all.size()){
            throw DecompError(path + " ends too early");
        }
        ret.emplace_back(data.substr(first, last - first), path + " #" + std::to_string(i));
    }
    return ret;
}


//  A table of a C file: {.name = value, {1, 2}, ...}.
struct Value{
    std::string name;           //  ".name ="
    std::string text;           //  A number, a name or an expression
    std::vector<Value> items;   //  {}
};

class Tables{
public:
    Tables(std::string text, const Constants& own, const Constants& all)
        : m_text(std::move(text))
        , m_own(own)
        , m_all(all)
    {}

    Value table(const std::string& name) const;
    //  By its name, or by its place when the list has none.
    const Value& field(const Value& list, const std::string& name, size_t place) const;
    int number(const Value& value) const;
    int number(const Value& list, const std::string& name, size_t place) const{ return number(field(list, name, place)); }

private:
    void skip(size_t& at) const{
        while (at < m_text.size() && std::isspace(static_cast<unsigned char>(m_text[at])) != 0){
            at++;
        }
    }
    std::string word(size_t& at) const{
        const size_t first = at;
        while (at < m_text.size() && (std::isalnum(static_cast<unsigned char>(m_text[at])) != 0 || m_text[at] == '_')){
            at++;
        }
        return m_text.substr(first, at - first);
    }
    Value read(size_t& at) const;

private:
    std::string m_text;
    const Constants& m_own;
    const Constants& m_all;
};

Value Tables::read(size_t& at) const{
    Value ret;
    skip(at);
    if (m_text.at(at) != '{'){
        int depth = 0;
        const size_t first = at;
        for (; at < m_text.size(); at++){
            const char ch = m_text[at];
            if (depth == 0 && (ch == ',' || ch == '}' || ch == ';')){
                break;
            }
            depth += ch == '(' ? 1 : ch == ')' ? -1 : 0;
        }
        ret.text = m_text.substr(first, at - first);
        while (!ret.text.empty() && std::isspace(static_cast<unsigned char>(ret.text.back())) != 0){
            ret.text.pop_back();
        }
        return ret;
    }
    at++;
    while (true){
        skip(at);
        if (m_text.at(at) == '}'){
            at++;
            return ret;
        }
        if (m_text.at(at) == ','){
            at++;
            continue;
        }
        std::string name;
        if (m_text.at(at) == '.'){
            at++;
            name = word(at);
            skip(at);
            at++;       //  =
        }else if (m_text.at(at) == '['){
            at = m_text.find('=', at) + 1;
        }
        ret.items.emplace_back(read(at));
        ret.items.back().name = name;
    }
}

Value Tables::table(const std::string& name) const{
    //  "static const Type name[] = {", and not where it is only announced or used.
    for (size_t at = 0; (at = m_text.find(name, at)) != std::string::npos;){
        const char before = at == 0 ? ' ' : m_text[at - 1];
        size_t end = at;
        const std::string found = word(end);
        at = end;
        if ((before != ' ' && before != '*') || found != name){
            continue;
        }
        while (m_text.at(end) == '['){
            end = m_text.find(']', end) + 1;
        }
        skip(end);
        if (m_text.at(end) != '='){
            continue;
        }
        end++;
        skip(end);
        if (m_text.at(end) == '{'){
            return read(end);
        }
    }
    throw DecompError("no table " + name + " in the code of the Distortion World");
}

const Value& Tables::field(const Value& list, const std::string& name, size_t place) const{
    bool named = false;
    for (const Value& item : list.items){
        if (item.name == name){
            return item;
        }
        named = named || !item.name.empty();
    }
    if (named || place >= list.items.size()){
        throw DecompError("no " + name + " in a table of the Distortion World");
    }
    return list.items[place];
}

class NumberFinder : public NameFinder{
public:
    NumberFinder(const Constants& own, const Constants& all) : m_own(own), m_all(all) {}
    virtual bool find(const std::string& name, int64_t& value) const override{
        if (name == "FX32_ONE"){
            value = 4096;
            return true;
        }
        if (name == "TRUE" || name == "FALSE"){
            value = name == "TRUE" ? 1 : 0;
            return true;
        }
        return m_own.get(name, value) || m_all.get(name, value);
    }

private:
    const Constants& m_own;
    const Constants& m_all;
};

int Tables::number(const Value& value) const{
    return static_cast<int>(evaluate(value.text, NumberFinder(m_own, m_all)));
}


void DistortionWorld::step(Face face, Dir dir, int& x, int& y, int& z){
    const int d = static_cast<int>(dir);
    switch (face){
    case Floor:
    case Ground:
        x += DIR_DX[d];
        z += DIR_DZ[d];
        return;
    case WestWall:
        y -= DIR_DZ[d];
        z -= DIR_DX[d];
        return;
    case EastWall:
        y -= DIR_DZ[d];
        z += DIR_DX[d];
        return;
    case Ceiling:
        x += DIR_DX[d];
        z -= DIR_DZ[d];
        return;
    }
}

uint16_t DistortionWorld::Platform::tile(int x, int y, int z) const{
    if (!box.has(x, y, z)){
        return 0xFFFF;
    }
    int across = 0;
    switch (face){
    case Floor:     across = x - box.x; break;
    case WestWall:  across = box.more_y - (y - box.y); break;
    case EastWall:  across = y - box.y; break;
    case Ceiling:   across = box.more_x - (x - box.x); break;
    case Ground:    return 0xFFFF;
    }
    return tiles.at(static_cast<size_t>(across + (z - box.z) * row));
}


static DistortionWorld::When when_of(const Tables& tables, const Value& list, const std::string& name, size_t place){
    using When = DistortionWorld::When;
    static const std::map<std::string, When> NAMES = {
        {"FLAG_COND_NONE", When::Always},
        {"FLAG_COND_BOULDER_PUZZLE_FALSE", When::PuzzleNot},
        {"FLAG_COND_BOULDER_PUZZLE_TRUE", When::Puzzle},
        {"FLAG_COND_WORLD_PROGRESS_EQ", When::ProgressIs},
        {"FLAG_COND_WORLD_PROGRESS_LEQ", When::ProgressUpTo},
        {"FLAG_COND_WORLD_PROGRESS_GEQ", When::ProgressFrom},
        {"FLAG_COND_MANUAL_ADD_ONLY", When::OnlyByScript},
        {"FLAG_COND_GIRATINA_SHADOW", When::ShadowNotSeen},
        {"FLAG_COND_CYRUS_APPEARANCE", When::CyrusIs},
    };
    const std::string& text = tables.field(list, name, place).text;
    const auto found = NAMES.find(text);
    if (found == NAMES.end()){
        throw DecompError("the Distortion World waits for " + text + ", which is not known");
    }
    return found->second;
}

//  One thing that an event does.
static DistortionWorld::Command command_of(const Tables& tables, const Value& item){
    using Command = DistortionWorld::Command;
    Command ret;
    const std::string& kind = tables.field(item, "kind", 0).text;
    std::string name = tables.field(item, "params", 1).text;
    name = name.substr(name.find_first_not_of("& "));
    const Value params = name == "NULL" ? Value() : tables.table(name);
    auto number = [&](const char* field, size_t place){ return tables.number(params, field, place); };
    if (kind == "EVENT_CMD_START_SCRIPT"){
        ret.kind = Command::StartScript;
        ret.value = number("scriptID", 0);
    }else if (kind == "EVENT_CMD_SET_DISTORTION_WORLD_PROGRESS"){
        ret.kind = Command::SetProgress;
        ret.value = number("progress", 0);
    }else if (kind == "EVENT_CMD_ADD_MAP_OBJECT_WITH_LOCAL_ID"){
        ret.kind = Command::AddObject;
        ret.map = number("mapHeaderID", 0);
        ret.value = number("mapObjLocalID", 1);
    }else if (kind == "EVENT_CMD_DELETE_MAP_OBJECT_WITH_LOCAL_ID"){
        ret.kind = Command::RemoveObject;
        ret.value = number("mapObjLocalID", 0);
    }else if (kind == "EVENT_CMD_SET_PUZZLE_FLAG"){
        ret.kind = Command::SetPuzzle;
        ret.value = number("flagIndex", 0);
    }else if (kind == "EVENT_CMD_CLEAR_PUZZLE_FLAG"){
        ret.kind = Command::ClearPuzzle;
        ret.value = number("flagIndex", 0);
    }else if (kind == "EVENT_CMD_SET_GIRATINA_ANIMATION_FLAG"){
        ret.kind = Command::SetShadow;
        ret.value = number("anim", 0);
    }else if (kind == "EVENT_CMD_PLAY_GIRATINA_ARRIVAL"){
        Value room;
        Value giratina;
        room.text = "MAP_HEADER_DISTORTION_WORLD_GIRATINA_ROOM";
        giratina.text = "DIST_WORLD_MAP_OBJECT_GIRATINA_ROOM_GIRATINA";
        ret.kind = Command::AddObject;
        ret.map = tables.number(room);
        ret.value = tables.number(giratina);
    }else if (kind == "EVENT_CMD_MOVE_PLATFORM"){
        ret.kind = Command::Ride;
        ret.carries = number("movePlayer", 1) != 0;
        ret.dx = number("finalTileXOffset", 2);
        ret.dy = number("finalTileYOffset", 3);
        ret.dz = number("finalTileZOffset", 4);
    }else if (kind == "EVENT_CMD_SET_MAP_OBJECT_ANIMATION"){
        static const char* const JUMPS[] = {"NORTH", "SOUTH", "WEST", "EAST"};
        const std::string& action = tables.field(params, "movementAction", 1).text;
        const std::string jump = "MOVEMENT_ACTION_JUMP_DISTORTION_WORLD_";
        ret.kind = Command::Jump;
        bool found = false;
        for (int i = 0; i < 4; i++){
            if (action == jump + JUMPS[i]){
                ret.dir = static_cast<Dir>(i);
                found = true;
            }
        }
        if (!found || tables.field(params, "mapObjLocalID", 0).text != "LOCALID_PLAYER"){
            throw DecompError("an event of the Distortion World moves someone: " + action);
        }
    }else if (kind == "EVENT_CMD_CASCADE_DOWN" || kind == "EVENT_CMD_CASCADE_UP"){
        ret.kind = Command::Cascade;
        const Value& base = params.items.at(0);
        ret.dx = tables.number(base, "finishingPosFixTileX", 2);
        ret.dy = tables.number(base, "finishingPosFixTileY", 3);
        ret.dz = tables.number(base, "finishingPosFixTileZ", 4);
    }else if (kind == "EVENT_CMD_SHOW_UXIE_BOULDER_TUTO" || kind == "EVENT_CMD_SHOW_AZELF_BOULDER_TUTO" || kind == "EVENT_CMD_SHOW_MESPRIT_BOULDER_TUTO"){
        //  One of the three Pokemon shows where its boulder belongs: seen, and
        //  then it waits a floor lower.
        const std::string start = "EVENT_CMD_SHOW_";
        const std::string who = kind.substr(start.size(), kind.find('_', start.size()) - start.size());
        Value flag;
        flag.text = "DIST_WORLD_PUZZLE_FLAG_" + who + "_IN_B6F";
        ret.kind = Command::SetPuzzle;
        ret.value = tables.number(flag);
    }else if (
        kind != "EVENT_CMD_SHOW_GIRATINA_SHADOW" && kind != "EVENT_CMD_SHOW_GIRATINA_ROOM_PLATFORMS" && kind != "EVENT_CMD_HIDE_GIRATINA_ROOM_PLATFORMS"
    ){
        throw DecompError("an event of the Distortion World does " + kind + ", which is not known");
    }
    return ret;
}


DistortionWorld::DistortionWorld(const std::string& root, const Constants& constants)
    : m_constants(constants)
{
    std::string code = without_comments(read_whole(root + "/src/overlay009/ov9_02249960.c"));
    m_own.read_header(read_whole(root + "/include/overlay009/ov9_02249960.h"));
    m_own.read_header(read_whole(root + "/include/location.h"));
    m_own.read_header(read_whole(root + "/include/system_flags.h"));
    //  Its own names are in front of the first function.
    m_own.read_header(code.substr(0, code.find("\nstatic ")));
    const Tables tables(std::move(code), m_own, m_constants);

    read_floors(root);
    auto is_end = [&](const Value& list){ return list.items.empty() || list.items[0].text == "MAP_HEADER_INVALID"; };
    auto floor_of = [&](const Value& row) -> FloorMap*{
        const auto found = m_floors.find(tables.number(row.items.at(0)));
        return found == m_floors.end() ? nullptr : &found->second;
    };

    for (const Value& row : tables.table("sDistWorldMapConnectionList").items){
        const auto found = m_floors.find(tables.number(row, "currID", 0));
        if (found != m_floors.end()){
            found->second.above = tables.number(row, "prevID", 1);
            found->second.below = tables.number(row, "nextID", 2);
        }
    }
    for (const Value& row : tables.table("sMapEvents").items){
        FloorMap* floor = is_end(row) ? nullptr : floor_of(row);
        if (floor == nullptr){
            continue;
        }
        for (const Value& item : tables.table(row.items.at(1).text).items){
            const std::string& commands = tables.field(item, "cmds", 5).text;
            if (commands == "NULL"){
                break;
            }
            Event event;
            event.x = tables.number(item, "tileX", 0);
            event.y = tables.number(item, "tileY", 1);
            event.z = tables.number(item, "tileZ", 2);
            event.when = when_of(tables, item, "flagCond", 3);
            event.value = tables.number(item, "flagCondVal", 4);
            for (const Value& command : tables.table(commands).items){
                if (tables.field(command, "kind", 0).text == "EVENT_CMD_END"){
                    break;
                }
                event.commands.emplace_back(command_of(tables, command));
            }
            //  What a tutorial sets is also what it waits for.
            if (event.when == When::PuzzleNot && event.commands.size() == 1 && event.commands[0].kind == Command::SetPuzzle){
                Command seen = event.commands[0];
                seen.value = event.value;
                event.commands.emplace_back(seen);
            }
            floor->events.emplace_back(std::move(event));
        }
    }
    for (const Value& row : tables.table("sMapObjectEvents").items){
        FloorMap* floor = is_end(row) ? nullptr : floor_of(row);
        //  The room behind Turnback Cave is not on the way of the story.
        if (floor == nullptr || row.items.at(0).text == "MAP_HEADER_DISTORTION_WORLD_TURNBACK_CAVE_ROOM"){
            continue;
        }
        for (const Value& name : tables.table(row.items.at(1).text).items){
            if (name.text == "NULL"){
                break;
            }
            const Value item = tables.table(name.text.substr(name.text.find_first_not_of("& ")));
            const Value& object = tables.field(item, "objEvent", 4);
            auto number = [&](const char* field){
                for (const Value& value : object.items){
                    if (value.name == field){
                        return tables.number(value);
                    }
                }
                return 0;
            };
            Thing thing;
            thing.when = when_of(tables, item, "flagCond", 0);
            thing.value = tables.number(item, "flagCondVal", 1);
            thing.event.id = number("localID");
            thing.event.gfx = number("graphicsID");
            thing.event.movement = number("movementType");
            thing.event.trainer_type = number("trainerType");
            thing.event.flag = number("hiddenFlag");
            thing.event.script = number("script");
            thing.event.facing = number("dir");
            thing.event.x = number("x");
            thing.event.z = number("z");
            thing.event.y = number("y");
            floor->things.emplace_back(thing);
        }
    }
    const int no_flag = constant("DIST_WORLD_PLATFORM_FLAG_INVALID");
    for (const Value& row : tables.table("sMovingPlatformsMapTemplates").items){
        FloorMap* floor = is_end(row) ? nullptr : floor_of(row);
        if (floor == nullptr){
            continue;
        }
        for (const Value& name : tables.table(row.items.at(1).text).items){
            if (name.text == "NULL"){
                break;
            }
            const Value item = tables.table(name.text.substr(name.text.find_first_not_of("& ")));
            const int dir = tables.number(item, "elevatorDir", 5);
            if (dir == constant("MOVING_PLATFORM_ELEVATOR_DIR_NONE")){
                continue;       //  The events move it
            }
            Lift lift;
            lift.index = tables.number(item, "index", 0);
            lift.x = tables.number(item, "tileX", 1);
            lift.y = tables.number(item, "tileY", 2);
            lift.z = tables.number(item, "tileZ", 3);
            lift.path = tables.number(item, "elevatorPathIndex", 4);
            lift.down = dir == constant("MOVING_PLATFORM_ELEVATOR_DIR_DOWN");
            const int flag = tables.number(item, "persistedFlag", 8);
            lift.flag = flag == no_flag ? -1 : flag;
            floor->lifts.emplace_back(lift);
        }
    }
    for (const Value& item : tables.table("sElevatorPlatformPaths").items){
        Path path;
        path.dx = tables.number(item, "finalTileXOffset", 2);
        path.dy = tables.number(item, "finalTileYOffset", 3);
        path.dz = tables.number(item, "finalTileZOffset", 4);
        const int next = tables.number(item, "nextIndex", 1);
        const int set = tables.number(item, "persistedFlagToSet", 9);
        const int clear = tables.number(item, "persistedFlagToClear", 10);
        path.next = next == constant("ELEVATOR_PLATFORM_PATH_INVALID") ? -1 : next;
        path.set = set == no_flag ? -1 : set;
        path.clear = clear == no_flag ? -1 : clear;
        m_paths.emplace(tables.number(item, "index", 0), path);
    }
    for (const Value& item : tables.table("sBoulderFallLocations").items){
        if (tables.field(item, "mapHeaderID", 0).text == "MAP_HEADER_INVALID"){
            break;
        }
        Pit pit;
        pit.map = tables.number(item, "mapHeaderID", 0);
        pit.x = tables.number(item, "tileX", 1);
        pit.z = tables.number(item, "tileZ", 2);
        pit.flag = tables.number(item, "flagIndex", 3);
        pit.flag = pit.flag < 0 ? static_cast<int>(WRONG_PIT) : pit.flag == constant("DIST_WORLD_PUZZLE_FLAG_INVALID") ? static_cast<int>(NO_PIT) : pit.flag;
        m_pits.emplace_back(pit);
    }
    m_cascade_down = command_of(tables, tables.table("sMapEventB4F_Waterfall").items.at(0));
    m_cascade_up = command_of(tables, tables.table("sMapEventB5F_Waterfall").items.at(0));
}


void DistortionWorld::read_floors(const std::string& root){
    const std::string folder = root + "/res/prebuilt/fielddata/tornworld/";
    const std::vector<Bytes> files = archive(folder + "tw_arc.narc");
    const std::vector<Bytes> tiles = archive(folder + "tw_arc_attr.narc");
    auto s16 = [](const Bytes& data, size_t at){ return static_cast<int>(static_cast<int16_t>(data.u16(at))); };
    auto box = [&](const Bytes& data, size_t at){
        Box ret;
        ret.x = s16(data, at);
        ret.y = s16(data, at + 2);
        ret.z = s16(data, at + 4);
        ret.more_x = s16(data, at + 6);
        ret.more_y = s16(data, at + 8);
        ret.more_z = s16(data, at + 10);
        return ret;
    };
    const Bytes& list = files.at(0);
    const size_t count = list.u32(0);
    for (size_t i = 0; i < count; i++){
        const size_t at = 4 + i * FLOOR_BYTES;
        FloorMap floor;
        floor.map = static_cast<int>(list.u32(at));
        const Bytes& data = files.at(static_cast<size_t>(list.u16(at + 4)) + 1);
        floor.x = s16(list, at + 6);
        floor.y = s16(list, at + 8);
        floor.z = s16(list, at + 10);
        //  A section is empty, or starts with a count.
        size_t next = FLOOR_HEADER;
        if (data.u32(4) != 0){
            for (size_t p = 0; p < data.u32(next); p++){
                const size_t from = next + 4 + p * PLATFORM_BYTES;
                Platform platform;
                const int face = s16(data, from);
                if (face < Floor || face > Ceiling){
                    throw DecompError(data.name() + ": a floor on side " + std::to_string(face));
                }
                platform.face = static_cast<Face>(face);
                platform.box = box(data, from + 4);
                platform.row = data.u16(from + 16);
                const Bytes& own = tiles.at(data.u16(from + 2));
                for (size_t t = 0; t + 2 <= own.size(); t += 2){
                    platform.tiles.emplace_back(own.u16(t));
                }
                floor.platforms.emplace_back(std::move(platform));
            }
            next += data.u32(4);
        }
        if (data.u32(8) != 0){
            for (size_t h = 0; h < data.u32(next); h++){
                const size_t from = next + 4 + h * HOP_BYTES;
                Hop hop;
                hop.dir = static_cast<Dir>(data.u16(from + 2) & 3);
                hop.box = box(data, from + 8);
                hop.dx = s16(data, from + 20);
                hop.dy = s16(data, from + 22);
                hop.dz = s16(data, from + 24);
                hop.facing = static_cast<Dir>(data.u16(from + 34) & 3);
                const int platform = data.u16(from + 38);
                hop.platform = platform == NO_PLATFORM ? -1 : platform;
                if (hop.platform >= static_cast<int>(floor.platforms.size())){
                    throw DecompError(data.name() + ": a hop to a floor that is not there");
                }
                floor.hops.emplace_back(hop);
            }
        }
        m_floors.emplace(floor.map, std::move(floor));
    }
}


const DistortionWorld::FloorMap* DistortionWorld::floor(int map) const{
    const auto found = m_floors.find(map);
    return found == m_floors.end() ? nullptr : &found->second;
}

int DistortionWorld::constant(const std::string& name) const{
    int64_t ret = 0;
    if (!m_own.get(name, ret) && !m_constants.get(name, ret)){
        throw DecompError("no " + name + " in the code of the Distortion World");
    }
    return static_cast<int>(ret);
}


}
}
