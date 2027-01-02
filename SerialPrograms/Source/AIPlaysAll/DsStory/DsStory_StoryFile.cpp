/*  AIPlaysAll Auto Story of the DS games: the story file
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "DsStory_StoryFile.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{



//
//  Places
//

std::string to_string(const StorySpot& spot){
    std::string text = "(" + std::to_string(spot.x) + ", " + std::to_string(spot.z);
    if (spot.level){
        text += ", height " + std::to_string(*spot.level);
    }
    return text + ") of map " + std::to_string(spot.map);
}

void add_step(StorySpot& spot, WorldSide side, Facing direction, int tiles){
    const int right = direction == Facing::RIGHT ? tiles : direction == Facing::LEFT ? -tiles : 0;
    const int down = direction == Facing::DOWN ? tiles : direction == Facing::UP ? -tiles : 0;
    switch (side){
    case WorldSide::FLOOR:
        spot.x += right;
        spot.z += down;
        return;
    case WorldSide::CEILING:
        spot.x += right;
        spot.z -= down;
        return;
    //  Up a wall is up in the world.
    case WorldSide::WEST_WALL:
        spot.z -= right;
        break;
    case WorldSide::EAST_WALL:
        spot.z += right;
        break;
    }
    if (spot.level){
        *spot.level -= 2 * down;
    }
}

bool is_done_by_player(PathKind kind){
    return kind <= PathKind::CASCADE;
}

void advance(PathCursor& cursor, const PathEntry& entry){
    switch (entry.kind){
    case PathKind::WALK:
    case PathKind::JUMP:
    case PathKind::SLIDE:
        cursor.side = entry.side;
        if (entry.told){
            cursor.spot = entry.spot;
            return;
        }
        [[fallthrough]];
    case PathKind::CARRIED:
        for (const StoryRun& run : entry.runs){
            add_step(cursor.spot, cursor.side, run.direction, run.tiles);
        }
        return;
    case PathKind::HOP:
        cursor.side = entry.side;
        cursor.spot = entry.spot;
        return;
    case PathKind::CASCADE:
    case PathKind::ELEVATOR:
    case PathKind::MAP:
        cursor.side = WorldSide::FLOOR;
        cursor.spot = entry.spot;
        return;
    case PathKind::PUSH:
    case PathKind::LIFT:
    case PathKind::RIDE:
        cursor.spot = entry.spot;
        return;
    default:
        return;
    }
}

const char* to_string(StepKind kind){
    switch (kind){
    case StepKind::NEW_GAME:    return "new_game";
    case StepKind::OPTIONS:     return "options";
    case StepKind::GO:          return "go";
    case StepKind::WARP:        return "warp";
    case StepKind::WALK:        return "walk";
    case StepKind::TALK:        return "talk";
    case StepKind::CHECK:       return "check";
    case StepKind::TRIGGER:     return "trigger";
    case StepKind::PRESS:       return "press";
    case StepKind::PUSH:        return "push";
    case StepKind::HEAL:        return "heal";
    case StepKind::MEND:        return "mend";
    case StepKind::ITEM:        return "item";
    case StepKind::BUY:         return "buy";
    case StepKind::CATCH:       return "catch";
    case StepKind::TEACH:       return "teach";
    case StepKind::TRAIN:       return "train";
    case StepKind::BICYCLE:     return "bicycle";
    case StepKind::DOORS:       return "doors";
    case StepKind::USE_ITEM:    return "use_item";
    }
    return "?";
}



//
//  The file
//

std::string StoryFile::map_name(uint16_t map) const{
    const auto found = maps.find(map);
    return found == maps.end() ? "map " + std::to_string(map) : found->second;
}
int StoryFile::index_of(const std::string& id) const{
    for (size_t c = 0; c < checkpoints.size(); c++){
        if (checkpoints[c].id == id){
            return (int)c;
        }
    }
    return -1;
}


namespace{

constexpr const char* STARTER = "starter";

class StoryReader{
public:
    explicit StoryReader(uint16_t starter)
        : m_starter(std::to_string(starter))
    {}

    StoryFile read(const std::string& json, const std::string& base);

private:
    //  An object of the file, with what is different for this starter on top.
    class Node{
    public:
        Node(const StoryReader& reader, const JsonValue& value)
            : m_reader(reader)
            , m_object(value.to_object())
        {
            if (m_object == nullptr){
                reader.fail("something else than an object is where one belongs");
            }
            if (const JsonObject* others = m_object->get_object(STARTER)){
                m_own = others->get_object(reader.m_starter);
            }
        }

        const JsonValue* find(const char* key) const{
            const JsonValue* ret = m_own == nullptr ? nullptr : m_own->get_value(key);
            return ret != nullptr ? ret : m_object->get_value(key);
        }
        const JsonValue& get(const char* key) const{
            const JsonValue* ret = find(key);
            if (ret == nullptr){
                m_reader.fail(std::string("\"") + key + "\" is missing");
            }
            return *ret;
        }
        bool has(const char* key) const{ return find(key) != nullptr; }
        bool flag(const char* key) const{
            const JsonValue* value = find(key);
            return value != nullptr && m_reader.boolean(*value, key);
        }
        std::string text(const char* key) const{ return m_reader.text(get(key), key); }
        template <typename Type>
        Type number(const char* key) const{ return m_reader.number<Type>(get(key), key); }
        template <typename Type>
        Type number(const char* key, Type other) const{
            const JsonValue* value = find(key);
            return value == nullptr ? other : m_reader.number<Type>(*value, key);
        }

    private:
        const StoryReader& m_reader;
        const JsonObject* m_object;
        const JsonObject* m_own = nullptr;
    };

    [[noreturn]] void fail(const std::string& problem) const{
        throw std::runtime_error("The story file can't be used: " + problem + (m_where.empty() ? "" : " (" + m_where + ")") + ".");
    }

    bool boolean(const JsonValue& value, const std::string& name) const{
        if (!value.is_boolean()){
            fail("\"" + name + "\" has to be true or false");
        }
        return value.to_boolean_default();
    }
    std::string text(const JsonValue& value, const std::string& name) const{
        const std::string* ret = value.to_string();
        if (ret == nullptr){
            fail("\"" + name + "\" has to be a text");
        }
        return *ret;
    }
    template <typename Type>
    Type number(const JsonValue& value, const std::string& name) const{
        if (!value.is_integer()){
            fail("\"" + name + "\" has to be a number");
        }
        const int64_t ret = value.to_integer_default();
        if (ret < (int64_t)std::numeric_limits<Type>::min() || ret > (int64_t)std::numeric_limits<Type>::max()){
            fail("\"" + name + "\" is " + std::to_string(ret) + ", which can't be");
        }
        return (Type)ret;
    }
    //  "415" or "0x4070" as the name of a member.
    uint16_t number_in(const std::string& name) const{
        size_t used = 0;
        unsigned long ret = 0;
        try{
            ret = std::stoul(name, &used, 0);
        }catch (const std::logic_error&){
            used = 0;
        }
        if (used == 0 || used != name.size() || ret > 0xffff){
            fail("\"" + name + "\" has to be a number");
        }
        return (uint16_t)ret;
    }
    const JsonArray& list(const JsonValue& value, const std::string& name) const{
        const JsonArray* ret = value.to_array();
        if (ret == nullptr){
            fail("\"" + name + "\" has to be a list");
        }
        return *ret;
    }
    std::vector<uint16_t> numbers(const JsonValue& value, const std::string& name) const{
        std::vector<uint16_t> ret;
        for (const JsonValue& item : list(value, name)){
            ret.emplace_back(number<uint16_t>(item, name));
        }
        return ret;
    }

    Facing direction(const std::string& letter) const;
    std::vector<StoryRun> runs(const JsonValue& value, const std::string& name) const;
    //  [map, x, z], ["N"], [height]
    StorySpot spot(const JsonValue& value, const std::string& name, std::optional<Facing>* facing = nullptr) const;
    WorldSide side(const Node& node) const;
    ItemStack stack(const JsonValue& value, const std::string& name) const;
    StoryBattle battle(const Node& node) const;
    PathEntry entry(const Node& node) const;
    StoryPath path(const JsonValue& value, const std::string& name) const;
    void check_path(const StoryPath& path, const StorySpot& from, const StorySpot* to) const;
    StoryStep step(const Node& node) const;
    StoryCheckpoint checkpoint(const Node& node, const StoryCheckpoint* before);
    void check_format(const JsonValue& file) const;
    void state(const Node& node, StoryCheckpoint& point) const;

private:
    const std::string m_starter;
    std::string m_where;
    std::set<uint16_t> m_clock_vars;
    std::set<uint16_t> m_clock_flags;
};


Facing StoryReader::direction(const std::string& letter) const{
    if (letter == "N"){
        return Facing::UP;
    }
    if (letter == "S"){
        return Facing::DOWN;
    }
    if (letter == "W"){
        return Facing::LEFT;
    }
    if (letter == "E"){
        return Facing::RIGHT;
    }
    fail("\"" + letter + "\" is no direction");
}

//  "E5 N3"
std::vector<StoryRun> StoryReader::runs(const JsonValue& value, const std::string& name) const{
    const std::string all = text(value, name);
    std::vector<StoryRun> ret;
    for (size_t c = 0; c < all.size();){
        const size_t end = std::min(all.find(' ', c), all.size());
        StoryRun run;
        run.direction = direction(all.substr(c, 1));
        for (size_t i = c + 1; i < end; i++){
            if (all[i] < '0' || all[i] > '9' || run.tiles > 9999){
                fail("\"" + all + "\" is no walk");
            }
            run.tiles = run.tiles * 10 + (all[i] - '0');
        }
        if (run.tiles == 0){
            fail("\"" + all + "\" is no walk");
        }
        ret.emplace_back(run);
        c = end + 1;
    }
    if (ret.empty()){
        fail("\"" + name + "\" is empty");
    }
    return ret;
}

StorySpot StoryReader::spot(const JsonValue& value, const std::string& name, std::optional<Facing>* facing) const{
    const JsonArray& parts = list(value, name);
    if (parts.size() < 3 || parts.size() > 5){
        fail("\"" + name + "\" is no place");
    }
    StorySpot ret;
    ret.map = number<uint16_t>(parts[0], name);
    ret.x = number<int>(parts[1], name);
    ret.z = number<int>(parts[2], name);
    for (size_t c = 3; c < parts.size(); c++){
        if (!parts[c].is_string()){
            ret.level = number<int>(parts[c], name);
        }else if (facing != nullptr){
            *facing = direction(text(parts[c], name));
        }
    }
    return ret;
}

WorldSide StoryReader::side(const Node& node) const{
    if (!node.has("on")){
        return WorldSide::FLOOR;
    }
    const std::string name = node.text("on");
    if (name == "west_wall"){
        return WorldSide::WEST_WALL;
    }
    if (name == "east_wall"){
        return WorldSide::EAST_WALL;
    }
    if (name == "ceiling"){
        return WorldSide::CEILING;
    }
    fail("\"" + name + "\" is no side of the world");
}

ItemStack StoryReader::stack(const JsonValue& value, const std::string& name) const{
    const JsonArray& parts = list(value, name);
    if (parts.size() < 2){
        fail("\"" + name + "\" has to be an item and a number");
    }
    return ItemStack{number<uint16_t>(parts[0], name), number<uint16_t>(parts[1], name)};
}

StoryBattle StoryReader::battle(const Node& node) const{
    StoryBattle ret;
    const std::string kind = node.text("kind");
    ret.seen_by = node.flag("seen_by");
    ret.perhaps = node.flag("perhaps");
    ret.hard = node.flag("hard");
    ret.save_pp = node.flag("save_pp");
    ret.partner = node.number<uint16_t>("partner", 0);
    if (kind == "legendary" || kind == "first"){
        ret.kind = kind == "first" ? StoryBattle::Kind::FIRST : StoryBattle::Kind::LEGENDARY;
        ret.species = node.number<uint16_t>("species");
        ret.level = node.number<uint8_t>("level");
        return ret;
    }
    ret.kind =
        kind == "trainer" ? StoryBattle::Kind::TRAINER :
        kind == "double" ? StoryBattle::Kind::DOUBLE :
        StoryBattle::Kind::TAG;
    if (ret.kind == StoryBattle::Kind::TAG && kind != "tag"){
        fail("\"" + kind + "\" is no kind of battle");
    }
    ret.trainers = numbers(node.get("trainers"), "trainers");
    if (ret.trainers.empty()){
        fail("a battle against nobody");
    }
    return ret;
}

uint16_t field_move(const std::string& name){
    static const std::map<std::string, uint16_t> MOVES{
        {"CUT", (uint16_t)15}, {"SURF", (uint16_t)57}, {"STRENGTH", (uint16_t)70}, {"WATERFALL", (uint16_t)127},
        {"ROCK_SMASH", (uint16_t)249}, {"ROCK_CLIMB", (uint16_t)431}, {"DEFOG", (uint16_t)432},
    };
    const auto found = MOVES.find(name);
    return found == MOVES.end() ? (uint16_t)0 : found->second;
}

PathEntry StoryReader::entry(const Node& node) const{
    PathEntry ret;
    const auto with_runs = [&](PathKind kind, const char* key){
        ret.kind = kind;
        ret.runs = runs(node.get(key), key);
        ret.side = side(node);
        return ret;
    };
    const auto with_press = [&](PathKind kind, const char* key){
        ret.kind = kind;
        ret.direction = direction(node.text(key));
        ret.side = side(node);
        ret.spot = spot(node.get("to"), "to");
        return ret;
    };
    const auto with_number = [&](PathKind kind, const char* key){
        ret.kind = kind;
        ret.number = node.number<int>(key);
        return ret;
    };
    const auto alone = [&](PathKind kind){
        ret.kind = kind;
        return ret;
    };

    if (node.has("walk")){
        return with_runs(PathKind::WALK, "walk");
    }
    if (node.has("jump")){
        with_runs(PathKind::JUMP, "jump");
        if (ret.runs.size() != 1){
            fail("a jump is one press");
        }
        return ret;
    }
    if (node.has("slide")){
        with_runs(PathKind::SLIDE, "slide");
        if (ret.runs.size() != 1){
            fail("a slide is one press");
        }
        ret.told = node.has("to");
        if (ret.told){
            ret.spot = spot(node.get("to"), "to");
        }
        return ret;
    }
    if (node.has("carried")){
        return with_runs(PathKind::CARRIED, "carried");
    }
    if (node.has("push")){
        return with_press(PathKind::PUSH, "push");
    }
    if (node.has("lift")){
        return with_press(PathKind::LIFT, "lift");
    }
    if (node.has("hop")){
        return with_press(PathKind::HOP, "hop");
    }
    if (node.has("cascade")){
        return with_press(PathKind::CASCADE, "cascade");
    }
    if (node.has("a")){
        const Node press(*this, node.get("a"));
        ret.kind = PathKind::PRESS_A;
        ret.direction = direction(press.text("facing"));
        ret.spot = spot(press.get("at"), "at");
        ret.script = press.number<uint16_t>("script");
        ret.object = press.number<int>("object", -1);
        if (press.has("move")){
            ret.move = field_move(press.text("move"));
            if (ret.move == 0){
                fail("\"" + press.text("move") + "\" is no field move");
            }
        }
        return ret;
    }
    if (node.has("trigger")){
        with_number(PathKind::TRIGGER, "trigger");
        ret.spot = spot(node.get("at"), "at");
        return ret;
    }
    if (node.has("scene")){
        return with_number(PathKind::SCENE, "scene");
    }
    if (node.has("warp")){
        with_number(PathKind::WARP, "warp");
        ret.spot = spot(node.get("at"), "at");
        const std::string enters = node.text("enter");
        ret.by_step = enters == "step";
        if (!ret.by_step){
            ret.direction = direction(enters);
        }
        return ret;
    }
    if (node.has("map")){
        ret.kind = PathKind::MAP;
        ret.spot = spot(node.get("map"), "map");
        return ret;
    }
    if (node.has("ride")){
        ret.kind = PathKind::RIDE;
        ret.spot = spot(node.get("ride"), "ride");
        return ret;
    }
    if (node.has("elevator")){
        ret.kind = PathKind::ELEVATOR;
        ret.spot = spot(node.get("to"), "to");
        return ret;
    }
    if (node.has("messages")){
        return with_number(PathKind::MESSAGES, "messages");
    }
    if (node.has("question")){
        const std::vector<uint16_t> which = numbers(node.get("question"), "question");
        if (which.size() != 2){
            fail("a question is a file and a text");
        }
        ret.kind = PathKind::QUESTION;
        ret.question.bank = which[0];
        ret.question.message = which[1];
        ret.question.yes_no = node.text("menu") == "yes_no";
        ret.question.line = node.number<int>("line");
        ret.question.answer = node.number<int>("answer");
        if (ret.question.line < 0 || (ret.question.yes_no && ret.question.line > 1)){
            fail("a question has no line " + std::to_string(ret.question.line));
        }
        return ret;
    }
    if (node.has("battle")){
        ret.kind = PathKind::BATTLE;
        ret.battle = battle(Node(*this, node.get("battle")));
        return ret;
    }
    if (node.has("item")){
        ret.kind = PathKind::ITEM;
        ret.item = stack(node.get("item"), "item");
        return ret;
    }
    if (node.has("heal")){
        return alone(PathKind::HEAL);
    }
    if (node.has("badge")){
        return with_number(PathKind::BADGE, "badge");
    }
    if (node.has("egg")){
        return with_number(PathKind::EGG, "egg");
    }
    if (node.has("falls")){
        return with_number(PathKind::FALLS, "falls");
    }
    if (node.has("show")){
        return alone(PathKind::SHOW);
    }
    if (node.has("shop")){
        return alone(PathKind::SHOP);
    }
    if (node.has("choose_starter")){
        return alone(PathKind::CHOOSE_STARTER);
    }
    if (node.has("bicycle")){
        ret.kind = PathKind::BICYCLE;
        ret.on = node.flag("bicycle");
        return ret;
    }
    if (node.has("hall_of_fame")){
        return alone(PathKind::HALL_OF_FAME);
    }
    fail("a part of a path that this program doesn't know. It is made for a newer version");
}

StoryPath StoryReader::path(const JsonValue& value, const std::string& name) const{
    StoryPath ret;
    for (const JsonValue& item : list(value, name)){
        ret.emplace_back(entry(Node(*this, item)));
    }
    return ret;
}

//  Every press starts where the one before ended. Only how a slide over ice ends
//  isn't told: on a slope the player comes back a tile, and that one is counted
//  too. So there are two places to go on from, until something says which.
void StoryReader::check_path(const StoryPath& path, const StorySpot& from, const StorySpot* to) const{
    std::vector<PathCursor> at{PathCursor{from, WorldSide::FLOOR}};
    const auto keep = [&](const StorySpot& spot, const char* what){
        const StorySpot other = at.front().spot;
        std::erase_if(at, [&](const PathCursor& cursor){ return cursor.spot != spot; });
        if (at.empty()){
            fail("the way is at " + to_string(other) + " and not at " + what + " " + to_string(spot));
        }
    };
    for (const PathEntry& part : path){
        if (part.kind == PathKind::WARP){
            keep(part.spot, "its warp");
        }
        std::vector<PathCursor> next;
        const auto add = [&](const PathCursor& cursor){
            if (std::none_of(next.begin(), next.end(), [&](const PathCursor& known){ return known.spot == cursor.spot; })){
                next.emplace_back(cursor);
            }
        };
        for (const PathCursor& cursor : at){
            PathCursor end = cursor;
            advance(end, part);
            add(end);
            if (part.kind == PathKind::SLIDE && !part.told && part.runs[0].tiles > 1){
                add_step(end.spot, end.side, part.runs[0].direction, -2);
                add(end);
            }
        }
        at = std::move(next);
    }
    if (to != nullptr){
        keep(*to, "the end of its step");
    }
}

StoryStep StoryReader::step(const Node& node) const{
    StoryStep ret;
    const std::string kind = node.text("kind");
    bool known = false;
    for (int c = 0; c <= (int)StepKind::USE_ITEM; c++){
        if (kind == to_string((StepKind)c)){
            ret.kind = (StepKind)c;
            known = true;
        }
    }
    if (!known){
        fail("a step of the kind \"" + kind + "\", which this program doesn't know. It is made for a newer version");
    }
    ret.text = node.text("text");
    ret.from = spot(node.get("from"), "from");
    std::optional<Facing> facing;
    ret.to = spot(node.get("to"), "to", &facing);
    ret.to_facing = facing.value_or(Facing::DOWN);
    ret.bicycle = node.flag("bicycle");
    ret.manual = node.flag("manual");
    if (const JsonValue* way = node.find("path")){
        ret.path = path(*way, "path");
    }
    if (ret.kind == StepKind::CATCH || ret.kind == StepKind::TRAIN || ret.kind == StepKind::BUY){
        check_path(ret.path, ret.from, ret.kind == StepKind::CATCH ? nullptr : &ret.to);
    }else if (ret.kind != StepKind::DOORS){
        check_path(ret.path, ret.from, &ret.to);
    }

    const auto grass = [&]{
        for (const JsonValue& tile : list(node.get("grass"), "grass")){
            ret.grass.emplace_back(spot(tile, "grass"));
        }
        const bool row =
            ret.grass.size() == 2 && ret.grass[0].map == ret.grass[1].map &&
            (ret.grass[0].x == ret.grass[1].x) != (ret.grass[0].z == ret.grass[1].z);
        if (!row){
            fail("\"grass\" has to be the two ends of a row of tiles");
        }
    };
    if (const JsonValue* beat = node.find("beat")){
        for (const JsonValue& value : list(*beat, "beat")){
            const Node one(*this, value);
            ret.beat.emplace_back(StoryRival{one.number<int>("object"), one.number<uint16_t>("trainer")});
        }
    }
    switch (ret.kind){
    case StepKind::BUY:
        for (const JsonValue& item : list(node.get("list"), "list")){
            StoryPurchase purchase;
            purchase.item = stack(item, "list");
            const JsonArray& parts = list(item, "list");
            purchase.price = parts.size() > 2 ? number<uint32_t>(parts[2], "list") : 0;
            ret.list.emplace_back(purchase);
        }
        if (ret.list.empty() || ret.path.empty() || ret.path.back().kind != PathKind::SHOP){
            fail("nothing to buy, or no shop");
        }
        break;
    case StepKind::CATCH:
        grass();
        ret.species = node.number<uint16_t>("species");
        ret.ball = node.number<uint16_t>("ball", 0);
        ret.balls = node.number<int>("balls", 0);
        break;
    case StepKind::TRAIN:
        grass();
        ret.level = node.number<int>("level");
        if (ret.level < 1 || ret.level > 100){
            fail("a training to level " + std::to_string(ret.level));
        }
        ret.fight = node.has("fight") ? node.text("fight") : std::string();
        ret.heal = path(node.get("heal"), "heal");
        ret.back = path(node.get("back"), "back");
        {
            PathCursor nurse{ret.to, WorldSide::FLOOR};
            for (const PathEntry& part : ret.heal){
                advance(nurse, part);
            }
            check_path(ret.heal, ret.to, nullptr);
            check_path(ret.back, nurse.spot, &ret.to);
        }
        break;
    case StepKind::TEACH:{
        ret.item = node.number<uint16_t>("item");
        ret.move = node.number<uint16_t>("move");
        const Node who(*this, node.get("who"));
        ret.who_fighter = who.flag("fighter");
        ret.who_species = who.number<uint16_t>("species", 0);
        ret.who_slot = who.number<int>("slot", ret.who_fighter ? 0 : -1);
        if (ret.who_slot < 0 || ret.who_slot > 5){
            fail("a Pokemon that the party doesn't have");
        }
        if (const JsonValue* only = node.find("only")){
            ret.only = numbers(*only, "only");
        }
        break;
    }
    case StepKind::USE_ITEM:
        ret.item = node.number<uint16_t>("item");
        ret.count = node.number<int>("count", 1);
        break;
    case StepKind::DOORS:
        for (const JsonValue& value : list(node.get("doors"), "doors")){
            const Node door(*this, value);
            StoryDoor one;
            one.door = door.number<int>("door");
            one.path = path(door.get("path"), "path");
            check_path(one.path, ret.from, &ret.to);
            ret.doors.emplace_back(std::move(one));
        }
        if (ret.doors.empty()){
            fail("no doors");
        }
        break;
    default:
        break;
    }
    return ret;
}

void StoryReader::state(const Node& node, StoryCheckpoint& point) const{
    const JsonValue* value = node.find("state");
    if (value == nullptr){
        return;
    }
    const Node now(*this, *value);
    if (const JsonValue* vars = now.find("vars")){
        const JsonObject* object = vars->to_object();
        if (object == nullptr){
            fail("\"vars\" has to be an object");
        }
        for (const auto& var : *object){
            const uint16_t id = number_in(var.first);
            if (m_clock_vars.count(id) == 0){
                point.change.vars[id] = number<uint16_t>(var.second, var.first);
            }
        }
    }
    const auto flags = [&](const char* name, bool on){
        if (const JsonValue* ids = now.find(name)){
            for (uint16_t id : numbers(*ids, name)){
                if (m_clock_flags.count(id) == 0){
                    point.change.flags[id] = on;
                }
            }
        }
    };
    flags("set", true);
    flags("clear", false);
    if (const JsonValue* ids = now.find("beaten")){
        const std::vector<uint16_t> trainers = numbers(*ids, "beaten");
        point.change.beaten.insert(trainers.begin(), trainers.end());
    }
    if (const JsonValue* ids = now.find("perhaps")){
        const std::vector<uint16_t> trainers = numbers(*ids, "perhaps");
        point.perhaps.insert(trainers.begin(), trainers.end());
    }
}

StoryCheckpoint StoryReader::checkpoint(const Node& node, const StoryCheckpoint* before){
    StoryCheckpoint ret;
    ret.id = node.text("id");
    m_where = "checkpoint " + ret.id;
    ret.title = node.text("title");
    ret.start = spot(node.get("start"), "start");
    std::optional<Facing> facing;
    ret.end = spot(node.get("end"), "end", &facing);
    ret.end_facing = facing.value_or(Facing::DOWN);
    ret.badges = node.number<int>("badges");
    ret.money = node.number<uint32_t>("money", 0);
    if (before != nullptr && before->end != ret.start){
        fail("it starts at " + to_string(ret.start) + ", and the one before ends at " + to_string(before->end));
    }

    if (const JsonValue* party = node.find("party")){
        for (const JsonValue& value : list(*party, "party")){
            const Node one(*this, value);
            StoryMember member;
            member.fighter = one.flag("fighter");
            member.egg = one.flag("egg");
            member.species = one.number<uint16_t>("species", 0);
            if (const JsonValue* taught = one.find("taught")){
                member.taught = numbers(*taught, "taught");
            }
            ret.party.emplace_back(std::move(member));
        }
    }

    state(node, ret);
    ret.change.badges = ret.badges;
    if (before != nullptr){
        ret.state = before->state;
    }
    ret.state.badges = ret.badges;
    for (const auto& var : ret.change.vars){
        ret.state.vars[var.first] = var.second;
    }
    for (const auto& flag : ret.change.flags){
        ret.state.flags[flag.first] = flag.second;
    }
    ret.state.beaten.insert(ret.change.beaten.begin(), ret.change.beaten.end());

    StorySpot at = ret.start;
    size_t number_of_step = 1;
    for (const JsonValue& value : list(node.get("steps"), "steps")){
        m_where = "checkpoint " + ret.id + ", step " + std::to_string(number_of_step);
        StoryStep next = step(Node(*this, value));
        if (next.from != at){
            fail("it starts at " + to_string(next.from) + ", and the step before ends at " + to_string(at));
        }
        at = next.to;
        ret.steps.emplace_back(std::move(next));
        number_of_step++;
    }
    m_where = "checkpoint " + ret.id;
    if (at != ret.end){
        fail("its last step ends at " + to_string(at) + " and not at " + to_string(ret.end));
    }
    return ret;
}

void StoryReader::check_format(const JsonValue& file) const{
    const JsonObject* top = file.to_object();
    if (top == nullptr){
        fail("it is damaged or not complete");
    }
    const std::string* format = top->get_string("format");
    if (format == nullptr || *format != "aiplaysall-ds-story/1"){
        fail("it isn't a story of a DS game that this version knows");
    }
}

StoryFile StoryReader::read(const std::string& json, const std::string& base){
    const JsonValue own_file = parse_json(json);
    check_format(own_file);
    const Node own(*this, own_file);

    //  The checkpoints that stand in the place of those of the other version.
    std::map<std::string, const JsonValue*> others;
    JsonValue base_file;
    const bool has_base = own.has("like");
    if (has_base){
        base_file = parse_json(base);
        check_format(base_file);
        if (Node(*this, base_file).text("game") != own.text("like")){
            fail("it is like the story of \"" + own.text("like") + "\", and that is another file");
        }
        for (const JsonValue& value : list(own.get("checkpoints"), "checkpoints")){
            others[Node(*this, value).text("id")] = &value;
        }
    }
    const Node node(*this, has_base ? base_file : own_file);

    StoryFile ret;
    ret.game = own.text("game");
    ret.complete = node.flag("complete");
    const std::vector<uint16_t> starters = numbers(node.get("starters"), "starters");
    const uint16_t starter = number_in(m_starter);
    if (std::find(starters.begin(), starters.end(), starter) == starters.end()){
        fail("it has no story for Pokemon " + m_starter);
    }
    ret.starter = starter;
    if (const JsonValue* maps = node.find("maps")){
        const JsonObject* object = maps->to_object();
        if (object == nullptr){
            fail("\"maps\" has to be an object");
        }
        for (const auto& map : *object){
            ret.maps[number_in(map.first)] = text(map.second, "maps");
        }
    }
    if (const JsonValue* value = node.find("clock")){
        const Node clock(*this, *value);
        if (const JsonValue* vars = clock.find("vars")){
            for (const JsonValue& var : list(*vars, "vars")){
                m_clock_vars.insert(number_in(text(var, "vars")));
            }
        }
        if (const JsonValue* flags = clock.find("flags")){
            const std::vector<uint16_t> ids = numbers(*flags, "flags");
            m_clock_flags.insert(ids.begin(), ids.end());
        }
        if (const JsonValue* questions = clock.find("questions")){
            const JsonObject* object = questions->to_object();
            if (object == nullptr){
                fail("\"questions\" has to be an object");
            }
            for (const auto& bank : *object){
                const std::vector<uint16_t> ids = numbers(bank.second, "questions");
                ret.same_questions[number_in(bank.first)] = std::set<uint16_t>(ids.begin(), ids.end());
            }
        }
    }
    for (const JsonValue& value : list(node.get("checkpoints"), "checkpoints")){
        const auto other = others.find(Node(*this, value).text("id"));
        const JsonValue& used = other == others.end() ? value : *other->second;
        StoryCheckpoint next = checkpoint(Node(*this, used), ret.checkpoints.empty() ? nullptr : &ret.checkpoints.back());
        if (ret.index_of(next.id) >= 0){
            fail("there are two of it");
        }
        ret.checkpoints.emplace_back(std::move(next));
    }
    m_where.clear();
    if (ret.checkpoints.empty()){
        fail("it has no checkpoints");
    }
    for (const auto& other : others){
        if (ret.index_of(other.first) < 0){
            fail("the other story has no checkpoint " + other.first);
        }
    }
    return ret;
}

}


StoryFile read_story(const std::string& json, uint16_t starter, const std::string& base){
    return StoryReader(starter).read(json, base);
}


}
}
}
