/*  Sinnoh Story Generator: the story file for the game on the DS
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "DsStoryJson.h"
#include "Decomp_Platinum.h"
#include "DistortionWorld.h"
#include "GameFacts.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <initializer_list>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{

using FRLGStoryGen::Json;
using FRLGStoryGen::arr;
using FRLGStoryGen::obj;


static const char LETTERS[] = "NSWE";
enum : int32_t{ HALF_TILE = 8 * 4096 };

//  The scripts of the tiles and things that ask for a field move.
static const char* field_move_of(int script){
    switch (script){
    case 10000: return "CUT";
    case 10001: return "ROCK_SMASH";
    case 10002: return "STRENGTH";
    case 10003: return "ROCK_CLIMB";
    case 10004: return "SURF";
    case 10005: return "DEFOG";
    case 10006: return "WATERFALL";
    default:    return nullptr;
    }
}

//  The Distortion World of Platinum: floors lie above each other and stand upright.
static bool has_floors(const World& world, int map){
    const PlatinumFiles* platinum = world.decomp().platinum();
    return platinum != nullptr && platinum->distortion().floor(map) != nullptr;
}
//  The height is only told there, the way the game keeps it for people: in half tiles.
static Json place(const World& world, int map, int x, int z, int32_t y){
    Json ret = Json{map, x, z};
    if (has_floors(world, map)){
        ret.push_back(static_cast<int>(y / HALF_TILE));
    }
    return ret;
}
//  On which side of the world that is; nullptr: the usual floor.
static const char* side_name(const World& world, const Happening& event){
    switch (world.side(event.map, event.place)){
    case DistortionWorld::WestWall: return "west_wall";
    case DistortionWorld::EastWall: return "east_wall";
    case DistortionWorld::Ceiling:  return "ceiling";
    default:                        return nullptr;
    }
}
static Json letter(Dir dir){
    return Json(std::string(1, LETTERS[static_cast<int>(dir)]));
}
static Json stand(const World& world, const Stand& at){
    Json ret = Json{Json(at.map), Json(at.x), Json(at.z), letter(at.facing)};
    if (has_floors(world, at.map)){
        ret.push_back(static_cast<int>(at.y / HALF_TILE));
    }
    return ret;
}

//  The tile that the player looks at.
static Json in_front(const World& world, const Happening& event){
    int x = event.x;
    int y = 0;
    int z = event.z;
    DistortionWorld::step(static_cast<DistortionWorld::Face>(world.side(event.map, event.place)), event.dir, x, y, z);
    return place(world, event.map, x, z, event.place.y + y * 2 * HALF_TILE);
}

//  Of one of the two: its class starts with this.
static bool is_class(const World& world, const Battle& fight, std::initializer_list<const char*> classes){
    const std::vector<Trainer>& trainers = world.decomp().trainers();
    for (int trainer : {fight.trainer, fight.second}){
        for (const char* name : classes){
            if (trainer != 0 && trainers.at(static_cast<size_t>(trainer)).trainer_class.rfind(name, 0) == 0){
                return true;
            }
        }
    }
    return false;
}

static Json battle(const World& world, const Battle& fight){
    Json ret = obj({{"kind", fight.kind}});
    if (fight.trainer == 0){
        ret["species"] = fight.species;
        ret["level"] = fight.level;
        if (fight.kind != "first"){
            ret["hard"] = true;
        }
        return ret;
    }
    Json trainers = Json{fight.trainer};
    if (fight.second != 0 && fight.second != fight.trainer){
        trainers.push_back(fight.second);
    }
    ret["trainers"] = trainers;
    if (fight.partner != 0){
        ret["partner"] = fight.partner;
    }
    if (!fight.asked){
        ret["seen_by"] = true;
    }
    if (!fight.certain){
        ret["perhaps"] = true;
    }
    //  Worth what is in the bag. PP have to last through the League, and for its
    //  last battle they are filled up.
    //  (Diamond has the rival's class under his name.)
    if (is_class(world, fight, {"RIVAL", "PKMN_TRAINER_BARRY", "LEADER_", "COMMANDER_", "GALACTIC_BOSS", "ELITE_FOUR_", "CHAMPION"})){
        ret["hard"] = true;
    }
    if (is_class(world, fight, {"ELITE_FOUR_"})){
        ret["save_pp"] = true;
    }
    return ret;
}


//  What happens from `first` up to `last`, in order.
static Json path(const World& world, size_t first, size_t last){
    Json ret = arr();
    std::string run;            //  "E5 N3"
    char run_dir = 0;
    int run_tiles = 0;
    const char* run_side = nullptr;
    std::string carried;
    int messages = 0;
    auto add_run = [&](){
        if (run_tiles != 0){
            run += (run.empty() ? "" : " ") + std::string(1, run_dir) + std::to_string(run_tiles);
        }
        run_tiles = 0;
    };
    auto flush_run = [&](){
        add_run();
        if (!run.empty()){
            Json walk = obj({{"walk", run}});
            if (run_side != nullptr){
                walk["on"] = run_side;
            }
            ret.push_back(walk);
        }
        run.clear();
        run_dir = 0;
    };
    auto flush = [&](){
        flush_run();
        if (messages != 0){
            ret.push_back(obj({{"messages", messages}}));
        }
        messages = 0;
        if (!carried.empty()){
            ret.push_back(obj({{"carried", carried}}));
        }
        carried.clear();
    };
    const std::vector<Happening>& all = world.happenings();
    for (size_t i = first; i < last; i++){
        const Happening& event = all[i];
        const int dir = static_cast<int>(event.dir);
        const char name = LETTERS[dir];
        const std::string tiles = std::string(1, name) + std::to_string(event.count);
        const Json here = place(world, event.map, event.x, event.z, event.place.y);
        const char* const side = side_name(world, event);
        if (event.kind == Happening::Walk && event.count <= 1 && event.who != 1){
            if (messages != 0 || !carried.empty()){
                flush();
            }
            if (run_side != side){
                flush_run();
                run_side = side;
            }
            if (run_dir != name){
                add_run();
            }
            run_dir = name;
            run_tiles += event.count;
            continue;
        }
        flush_run();
        if (event.kind == Happening::Message){
            if (!carried.empty()){
                flush();
            }
            messages++;
            continue;
        }
        if (event.kind == Happening::Carried){
            if (messages != 0){
                flush();
            }
            if (event.count != 0){
                carried += (carried.empty() ? "" : " ") + tiles;
            }
            continue;
        }
        flush();
        switch (event.kind){
        case Happening::Walk:
            if (event.who == 1){
                ret.push_back(obj({{"slide", tiles}, {"to", here}}));
            }else{
                ret.push_back(obj({{"jump", tiles}}));
            }
            break;
        case Happening::Push:
            ret.push_back(obj({{event.count == 1 ? "lift" : "push", letter(event.dir)}, {"to", here}}));
            break;
        case Happening::Press:{
            Json press = obj({
                {"facing", letter(event.dir)},
                {"at", in_front(world, event)},
                {"script", event.value},
            });
            if (event.who >= 0){
                press["object"] = event.who;
            }
            if (const char* move = field_move_of(event.value)){
                press["move"] = move;
            }
            ret.push_back(obj({{"a", press}}));
            break;
        }
        case Happening::Trigger:
            ret.push_back(obj({{"trigger", event.value}, {"at", here}}));
            break;
        case Happening::Scene:
            ret.push_back(obj({{"scene", event.value}}));
            break;
        case Happening::Warp:
            ret.push_back(obj({{"warp", event.who}, {"at", here}, {"enter", event.count == 0 ? Json("step") : letter(event.dir)}}));
            break;
        case Happening::MapChange:
            ret.push_back(obj({{"map", here}}));
            break;
        case Happening::Question:{
            static const char* const MENUS[] = {"yes_no", "lines", "list"};
            ret.push_back(obj({
                {"question", Json{event.who, event.value}}, {"menu", MENUS[event.menu]}, {"line", event.line}, {"answer", event.count},
            }));
            break;
        }
        case Happening::Fight:
            ret.push_back(obj({{"battle", battle(world, world.battles()[static_cast<size_t>(event.who)])}}));
            break;
        case Happening::Item:
            ret.push_back(obj({{"item", Json{event.value, event.count}}}));
            break;
        case Happening::Heal:
            ret.push_back(obj({{"heal", true}}));
            break;
        case Happening::Badge:
            ret.push_back(obj({{"badge", event.value + 1}}));
            break;
        case Happening::Fly:
            ret.push_back(obj({{"fly", event.value}}));
            break;
        case Happening::Fame:
            ret.push_back(obj({{"hall_of_fame", true}}));
            break;
        case Happening::Shop:
            ret.push_back(obj({{"shop", true}}));
            break;
        case Happening::Starter:
            ret.push_back(obj({{"choose_starter", true}}));
            break;
        case Happening::Egg:
            ret.push_back(obj({{"egg", event.value}}));
            break;
        case Happening::Bicycle:
            ret.push_back(obj({{"bicycle", event.count == 1}}));
            break;
        case Happening::Hop:{
            Json hop = obj({{"hop", letter(event.dir)}, {"to", here}});
            if (side != nullptr){
                hop["on"] = side;
            }
            ret.push_back(hop);
            break;
        }
        case Happening::Ride:
            ret.push_back(obj({{"ride", here}}));
            break;
        case Happening::Elevator:
            ret.push_back(obj({{"elevator", event.count == 1 ? "down" : "up"}, {"to", here}}));
            break;
        case Happening::Cascade:
            ret.push_back(obj({{"cascade", "E"}, {"to", here}}));
            break;
        case Happening::Drop:
            ret.push_back(obj({{"falls", event.who}, {"right", event.value == 1}}));
            break;
        case Happening::Show:
            ret.push_back(obj({{"show", true}}));
            break;
        case Happening::Carried:
        case Happening::Message:
            break;
        }
    }
    flush();
    return ret;
}


static Json step_json(const World& world, const StoryStep& step){
    Json ret = obj({{"kind", step.kind}, {"text", step.text}, {"from", stand(world, step.from)}, {"to", stand(world, step.to)}});
    if (step.target_map >= 0){
        ret["to_map"] = step.target_map;
    }
    if (step.object >= 0){
        ret["object"] = step.object;
    }
    if (step.bicycle){
        ret["bicycle"] = true;
    }
    if (!step.answers.empty()){
        Json answers = arr();
        for (int answer : step.answers){
            answers.push_back(answer);
        }
        ret["answers"] = answers;
    }
    if (!step.grass.empty()){
        Json grass = arr();
        for (const Footstep& tile : step.grass){
            grass.push_back(place(world, tile.map, tile.x, tile.z, 0));
        }
        ret["grass"] = grass;
    }
    if (step.kind == "catch"){
        ret["species"] = world.party().at(static_cast<size_t>(step.slot)).species;
        ret["map"] = step.from.map;
        ret["ball"] = step.item;
        ret["balls"] = step.count;
        ret["chance"] = step.chance;
        ret["levels"] = Json{step.low, step.high};
        ret["slot"] = step.slot;
    }else if (step.kind == "teach"){
        ret["item"] = step.item;
        ret["move"] = step.move;
        ret["who"] = step.fighter ? obj({{"fighter", true}})
            : obj({{"species", world.party().at(static_cast<size_t>(step.slot)).species}, {"slot", step.slot}});
        if (!step.only.empty()){
            Json only = arr();
            for (int species : step.only){
                only.push_back(species);
            }
            ret["only"] = only;
        }
    }else if (step.kind == "buy"){
        Json list = arr();
        for (const std::pair<int, int>& item : step.list){
            list.push_back(Json{item.first, item.second, world.price(item.first)});
        }
        ret["list"] = list;
        ret["money"] = step.money;
    }else if (step.kind == "use_item"){
        ret["item"] = step.item;
        ret["count"] = step.count;
        if (step.fighter){
            ret["who"] = obj({{"fighter", true}});
        }
    }else if (step.kind == "train"){
        ret["level"] = step.level;
        ret["fight"] = step.what;
    }else if (step.kind == "options"){
        ret["text_speed"] = "fast";
        ret["battle_scene"] = "off";
        ret["battle_style"] = "set";
    }
    if (!step.beat.empty()){
        Json trainers = arr();
        for (const std::pair<int, int>& trainer : step.beat){
            trainers.push_back(obj({{"object", trainer.first}, {"trainer", trainer.second}}));
        }
        ret["beat"] = trainers;
    }
    if (!step.doors.empty()){
        Json doors = arr();
        for (const std::pair<int, std::shared_ptr<const World>>& door : step.doors){
            const World& after = *door.second;
            doors.push_back(obj({{"door", door.first}, {"path", path(after, step.first, after.happenings().size())}}));
        }
        ret["doors"] = doors;
        return ret;
    }
    const bool train = step.kind == "train";
    const Json way = path(world, step.first, train ? step.heal : step.last);
    if (way.size() != 0){
        ret["path"] = way;
    }
    if (train){
        ret["heal"] = path(world, step.heal, step.back);
        ret["back"] = path(world, step.back, step.last);
    }
    return ret;
}


static Json party_json(const World& world, const std::vector<PartyMon>& party){
    Json ret = arr();
    for (const PartyMon& mon : party){
        Json moves = arr();
        for (int move : mon.moves){
            moves.push_back(move);
        }
        //  The player's choice, and it evolves.
        const bool starter = ret.size() == 0 && mon.species == world.starter();
        Json one = starter ? obj({{"fighter", true}, {"taught", moves}}) : obj({{"species", mon.species}, {"taught", moves}});
        if (mon.egg){
            one["egg"] = true;
        }
        ret.push_back(one);
    }
    return ret;
}

//  What the scripts changed since the checkpoint before.
static Json state_json(const World& world, const Checkpoint* before, const Checkpoint& now){
    static const std::set<int> NO_FLAGS;
    static const std::map<int, int> NOTHING;
    const std::set<int>& old_flags = before == nullptr ? NO_FLAGS : before->flags;
    const std::map<int, int>& old_vars = before == nullptr ? NOTHING : before->vars;
    const std::map<int, int>& old_items = before == nullptr ? NOTHING : before->items;
    const int trainers = World::TRAINER_FLAGS;
    const int trainers_end = trainers + static_cast<int>(world.decomp().trainers().size());
    auto kept = [&](int flag){ return flag > 64 && (flag < trainers || flag >= trainers_end); };

    Json vars = Json::object();
    for (const std::pair<const int, int>& item : now.vars){
        const auto old = old_vars.find(item.first);
        //  Those of the map and of the running script are not in a save, and
        //  0x4020 to 0x402F only say how people look.
        if (item.first >= 0x4030 && item.first < 0x8000 && (old == old_vars.end() ? 0 : old->second) != item.second){
            char name[16];
            std::snprintf(name, sizeof(name), "0x%04X", static_cast<unsigned>(item.first));
            vars[name] = item.second;
        }
    }
    Json set = arr();
    Json clear = arr();
    Json beaten = arr();
    Json perhaps = arr();
    std::set<int> uncertain;
    for (const Battle& fight : now.journal.battles){
        if (!fight.certain && !fight.settled){
            uncertain.insert(fight.trainer);
            uncertain.insert(fight.second);
        }
    }
    for (const StoryStep& step : now.steps){
        for (const std::pair<int, std::shared_ptr<const World>>& door : step.doors){
            for (int flag : door.second->flags()){
                if (flag >= trainers && flag < trainers_end && now.flags.count(flag) == 0 && uncertain.insert(flag - trainers).second){
                    perhaps.push_back(flag - trainers);
                }
            }
        }
    }
    for (int flag : now.flags){
        if (old_flags.count(flag) != 0){
            continue;
        }
        if (kept(flag)){
            set.push_back(flag);
        }else if (flag >= trainers && flag < trainers_end){
            (uncertain.count(flag - trainers) != 0 ? perhaps : beaten).push_back(flag - trainers);
        }
    }
    for (int flag : old_flags){
        if (kept(flag) && now.flags.count(flag) == 0){
            clear.push_back(flag);
        }
    }
    std::map<int, int> items;
    for (const std::pair<const int, int>& item : now.items){
        items[item.first] += item.second;
    }
    for (const std::pair<const int, int>& item : old_items){
        items[item.first] -= item.second;
    }
    Json changed = Json::object();
    for (const std::pair<const int, int>& item : items){
        //  The program uses balls and medicine as it needs them, and decides
        //  which TMs the starter learns.
        const bool machine = world.decomp().names().item(item.first).rfind("TM", 0) == 0;
        if (item.second != 0 && !machine && !world.decomp().facts()->is_used_up(item.first)){
            changed[std::to_string(item.first)] = item.second;
        }
    }
    Json ret = Json::object();
    auto add = [&](const char* name, const Json& value){
        if (value.size() != 0){
            ret[name] = value;
        }
    };
    add("vars", vars);
    add("set", set);
    add("clear", clear);
    add("beaten", beaten);
    add("perhaps", perhaps);
    add("items", changed);
    return ret;
}


Json ds_story_json(Story& story){
    const World& world = story.world();
    const Decomp& decomp = world.decomp();
    Json points = arr();
    const Checkpoint* before = nullptr;
    for (const Checkpoint& point : story.checkpoints()){
        Json steps = arr();
        for (const StoryStep& step : point.steps){
            steps.push_back(step_json(world, step));
        }
        points.push_back(obj({
            {"id", point.id},
            {"title", point.title},
            {"start", stand(world, point.start)},
            {"end", stand(world, point.end)},
            {"badges", point.badges},
            {"tiles", point.journal.tiles},
            {"money", point.money},
            {"party", party_json(world, point.party)},
            {"state", state_json(world, before, point)},
            {"steps", steps},
        }));
        before = &point;
    }
    std::set<int> maps;
    for (const Happening& event : world.happenings()){
        maps.insert(event.map);
    }
    Json names = Json::object();
    for (int map : maps){
        names[std::to_string(map)] = decomp.map(map).name;
    }
    return obj({
        {"format", "aiplaysall-ds-story/1"},
        {"game", decomp.facts()->game()},
        {"source", obj({{"repository", decomp.facts()->repository()}, {"revision", decomp.revision()}})},
        {"starter", world.starter()},
        {"complete", world.finished()},
        {"maps", names},
        {"checkpoints", points},
    });
}


//
//  One file for the three starters: the members that are not the same for the
//  others are in "starter" of the object that they belong to.
//

static const char STARTER[] = "starter";

//  The only ones that may differ. All the rest is where the player walks and
//  what he does there.
static bool may_differ(const std::string& key){
    return key == "trainers" || key == "partner" || key == "level";
}

static Json merged(const Json& base, int starter, const Json& other, const std::string& where){
    Json ret = base;
    if (base == other){
        return ret;
    }
    if (base.is_array() && other.is_array() && base.size() == other.size()){
        for (size_t i = 0; i < base.size(); i++){
            ret.items()[i] = merged(base.items()[i], starter, other.items()[i], where + "/" + std::to_string(i));
        }
        return ret;
    }
    if (!base.is_object() || !other.is_object()){
        throw WorldError("not the same for every starter: " + where + ": " + base.dump() + " and " + other.dump());
    }
    Json changes = Json::object();
    if (const Json* before = base.get(STARTER)){
        changes = *before;
    }
    Json own = Json::object();
    for (const std::pair<std::string, Json>& member : other.members()){
        const Json* value = base.get(member.first);
        if (value != nullptr && *value == member.second){
            continue;
        }
        if (value != nullptr && may_differ(member.first)){
            own[member.first] = member.second;
        }else{
            ret[member.first] = merged(value == nullptr ? Json() : *value, starter, member.second, where + "/" + member.first);
        }
    }
    for (const std::pair<std::string, Json>& member : base.members()){
        if (member.first != STARTER && other.get(member.first) == nullptr){
            throw WorldError("not for every starter: " + where + "/" + member.first);
        }
    }
    if (own.size() != 0){
        changes[std::to_string(starter)] = own;
        ret[STARTER] = changes;
    }
    return ret;
}

Json ds_story_for_all(const std::vector<std::pair<int, Json>>& stories){
    Json ret = stories.at(0).second;
    Json starters = arr();
    for (const std::pair<int, Json>& story : stories){
        starters.push_back(story.first);
        if (&story != &stories.front()){
            Json other = story.second;
            other[STARTER] = stories[0].first;
            ret = merged(ret, story.first, other, "story");
        }
    }
    Json all = Json::object();
    for (const std::pair<std::string, Json>& member : ret.members()){
        all[member.first] = member.second;
        if (member.first == STARTER){
            all["starters"] = starters;
        }
    }
    return all;
}

//  The story of one of them, as if there were no others.
static Json story_of(const Json& value, int starter){
    if (value.is_array()){
        Json ret = arr();
        for (const Json& item : value.items()){
            ret.push_back(story_of(item, starter));
        }
        return ret;
    }
    if (!value.is_object()){
        return value;
    }
    const Json* changes = value.get(STARTER);
    const Json* own = changes != nullptr && changes->is_object() ? changes->get(std::to_string(starter)) : nullptr;
    Json ret = Json::object();
    for (const std::pair<std::string, Json>& member : value.members()){
        if (&member.second == changes && changes->is_object()){
            continue;
        }
        const Json* mine = own == nullptr ? nullptr : own->get(member.first);
        ret[member.first] = mine == nullptr ? story_of(member.second, starter) : *mine;
    }
    return ret;
}


std::string ds_story_text(const Json& story){
    std::string ret = "{\n";
    for (const auto& member : story.members()){
        if (member.first != "checkpoints"){
            ret += Json(member.first).dump_ordered() + ":" + member.second.dump_ordered() + ",\n";
        }
    }
    ret += "\"checkpoints\":[\n";
    const std::vector<Json>& points = story.get("checkpoints")->items();
    for (size_t i = 0; i < points.size(); i++){
        ret += points[i].dump_ordered() + (i + 1 < points.size() ? ",\n" : "\n");
    }
    return ret + "]\n}\n";
}


static const char LIKE[] = "like";
static const char CHECKPOINTS[] = "checkpoints";

Json ds_story_like(const Json& first, const Json& story){
    const std::vector<Json>& points = story.get(CHECKPOINTS)->items();
    const std::vector<Json>& first_points = first.get(CHECKPOINTS)->items();
    if (points.size() != first_points.size()){
        throw WorldError("the two versions do not have the same checkpoints");
    }
    Json own = arr();
    for (size_t i = 0; i < points.size(); i++){
        if (*points[i].get("id") != *first_points[i].get("id")){
            throw WorldError("the two versions do not have the same checkpoints");
        }
        if (points[i] != first_points[i]){
            own.push_back(points[i]);
        }
    }
    Json ret = Json::object();
    for (const std::pair<std::string, Json>& member : story.members()){
        const Json* same = first.get(member.first);
        if (same == nullptr){
            throw WorldError("only one of the two versions has \"" + member.first + "\"");
        }
        if (member.first == CHECKPOINTS){
            ret[CHECKPOINTS] = own;
        }else if (*same != member.second || member.first == "format"){
            ret[member.first] = member.second;
        }
        if (member.first == "game"){
            ret[LIKE] = *same;
        }
    }
    return ret;
}

Json read_ds_story(const std::string& path){
    const Json own = Json::parse(FRLGStoryGen::read_file(path));
    const Json* like = own.get(LIKE);
    if (like == nullptr){
        return own;
    }
    const std::filesystem::path first = std::filesystem::path(path).parent_path() / (like->as_string() + ".json");
    Json ret = Json::parse(FRLGStoryGen::read_file(first.string()));
    for (const std::pair<std::string, Json>& member : own.members()){
        if (member.first == LIKE){
            continue;
        }
        if (member.first != CHECKPOINTS){
            ret[member.first] = member.second;
            continue;
        }
        for (const Json& point : member.second.items()){
            bool found = false;
            for (Json& other : ret[CHECKPOINTS].items()){
                if (*other.get("id") == *point.get("id")){
                    other = point;
                    found = true;
                }
            }
            if (!found){
                throw WorldError("no checkpoint " + point.get("id")->as_string() + " in " + first.string());
            }
        }
    }
    return ret;
}



//
//  The file alone, played again.
//

//  What is not the same at another hour, on another day or with other luck.
struct ByTheClock{
    std::set<std::string> vars;
    std::set<int> flags;
    std::map<std::string, std::set<int>> trainers;  //  By the checkpoint where they see the player
    std::map<int, std::set<int>> questions;         //  By the bank: "Good morning! ..." for "Hello! ..."
};
static const char CLOCK[] = "clock";
//  Noon is the one that the story was made at.
static const World::Clock OTHER_HOURS[] = {{4, 2, 2, 2}, {0, 7, 0, 7}, {2, 18, 4, 18}, {3, 22, 6, 22}};

class Replay{
public:
    //  `others`: at another hour than the file was made, and that is where the
    //  differences go.
    Replay(World& world, ByTheClock known, ByTheClock* others = nullptr)
        : m_world(world), m_known(std::move(known)), m_others(others)
    {}

    void step(const Json& step);
    //  The party and what the game remembers, at the end of a checkpoint.
    void compare(const Json& point);
    void compare_states(const Json& state, const Json& file, const std::string& id);
    size_t tiles() const{ return m_tiles; }

private:
    [[noreturn]] void fail(const std::string& text) const{
        throw WorldError(m_world.where() + ", " + m_text + ": " + text);
    }
    const Json& need(const Json& value, const char* key) const{
        const Json* ret = value.get(key);
        if (ret == nullptr){
            fail(std::string("no \"") + key + "\"");
        }
        return *ret;
    }
    int number(const Json& value, const char* key) const{ return static_cast<int>(need(value, key).as_int()); }
    Dir direction(char ch) const{
        const std::string all = LETTERS;
        const size_t ret = all.find(ch);
        if (ret == std::string::npos){
            fail("a direction that is none");
        }
        return static_cast<Dir>(ret);
    }
    Dir direction(const Json& name) const{ return direction(name.as_string().at(0)); }
    void press(Dir dir);
    void press_all(const std::string& runs);
    size_t around(const std::vector<Dir>& presses, size_t next);
    void walk(const Json& entries);
    void here(const Json& at) const;
    Json without_others(const Json& now, const Json& file);

private:
    World& m_world;
    ByTheClock m_known;
    ByTheClock* m_others;
    std::set<int> m_strangers;      //  Trainers of this checkpoint who are not in the file
    bool m_around = false;          //  Went around one of them
    std::string m_text;
    size_t m_tiles = 0;
    Checkpoint m_before, m_now;
    bool m_first = true;
    size_t m_battles = 0;
};

void Replay::here(const Json& at) const{
    Stand now;
    now.map = m_world.map().id;
    now.x = m_world.x();
    now.z = m_world.z();
    now.facing = m_world.facing();
    now.y = m_world.y();
    if (stand(m_world, now) != at){
        fail("the file says " + at.dump());
    }
}

void Replay::press(Dir dir){
    if (m_world.press(dir) == World::Moved::Blocked){
        fail("something is in the way");
    }
    m_tiles++;
}
//  "E5 N3"
void Replay::press_all(const std::string& runs){
    std::vector<Dir> presses;
    size_t at = 0;
    while (at < runs.size()){
        const Dir dir = direction(runs[at]);
        size_t end = runs.find(' ', at);
        end = end == std::string::npos ? runs.size() : end;
        presses.insert(presses.end(), static_cast<size_t>(std::stoi(runs.substr(at + 1, end - at - 1))), dir);
        at = end + 1;
    }
    for (size_t i = 0; i < presses.size(); i++){
        if (m_world.press(presses[i]) != World::Moved::Blocked){
            m_tiles++;
        }else if (m_others != nullptr && m_world.person_ahead(presses[i])){
            i = around(presses, i);
        }else{
            fail("something is in the way");
        }
    }
}
//  A trainer who is only there at this hour came up to the player and stands in
//  the way now: back to the first tile of the walk that is free again. Returns the
//  press that leads to it.
size_t Replay::around(const std::vector<Dir>& presses, size_t next){
    int x = m_world.x();
    int z = m_world.z();
    for (size_t i = next; i < presses.size(); i++){
        x += presses[i] == Dir::East ? 1 : presses[i] == Dir::West ? -1 : 0;
        z += presses[i] == Dir::South ? 1 : presses[i] == Dir::North ? -1 : 0;
        if (m_world.person_at(x, z)){
            continue;
        }
        World::Goal goal;
        goal.text = "around a trainer";
        goal.here = [=](const Place& place){ return place.x == x && place.z == z; };
        m_world.walk(goal);
        m_around = true;
        return i;
    }
    fail("somebody stands at the end of the walk");
}

static Json without_walks(const Json& entries){
    Json ret = arr();
    for (const Json& entry : entries.items()){
        if (entry.get("walk") == nullptr){
            ret.push_back(entry);
        }
    }
    return ret;
}

//  Leaves out the trainers who are only there at this hour. They cut a walk in
//  two: that is made whole again.
Json Replay::without_others(const Json& now, const Json& file){
    std::set<std::string> expected;
    for (const Json& entry : file.items()){
        if (entry.get("battle") != nullptr){
            expected.insert(entry.dump());
        }
    }
    Json ret = arr();
    bool left_out = false;
    for (const Json& entry : now.items()){
        const Json* fight = entry.get("battle");
        if (fight != nullptr && fight->get("seen_by") != nullptr && expected.count(entry.dump()) == 0){
            for (const Json& trainer : fight->get("trainers")->items()){
                m_strangers.insert(static_cast<int>(trainer.as_int()));
            }
            left_out = true;
            continue;
        }
        const Json* runs = entry.get("walk");
        if (left_out && runs != nullptr && ret.size() != 0 && ret.items().back().get("walk") != nullptr){
            Json& last = ret.items().back()["walk"];
            std::string text = last.as_string();
            std::string more = runs->as_string();
            const size_t start = text.rfind(' ') == std::string::npos ? 0 : text.rfind(' ') + 1;
            if (text[start] == more[0]){
                const size_t end = std::min(more.find(' '), more.size());
                const int tiles = std::stoi(text.substr(start + 1)) + std::stoi(more.substr(1, end - 1));
                text = text.substr(0, start + 1) + std::to_string(tiles) + more.substr(end);
            }else{
                text += " " + more;
            }
            last = text;
        }else{
            ret.push_back(entry);
        }
        left_out = false;
    }
    //  The same question in other words.
    for (size_t i = 0; i < std::min(ret.size(), file.size()); i++){
        const Json* asked = ret.items()[i].get("question");
        const Json* question = file.items()[i].get("question");
        if (asked != nullptr && question != nullptr && *asked != *question && asked->items().at(0) == question->items().at(0)){
            std::set<int>& same = m_others->questions[static_cast<int>(asked->items()[0].as_int())];
            same.insert(static_cast<int>(asked->items().at(1).as_int()));
            same.insert(static_cast<int>(question->items().at(1).as_int()));
            const Json as_in_file = *question;
            ret.items()[i]["question"] = as_in_file;
        }
    }
    return ret;
}

//  Only what the player does. All the rest has to come by itself, and is
//  compared with the file at the end.
void Replay::walk(const Json& entries){
    const size_t first = m_world.happenings().size();
    for (const Json& entry : entries.items()){
        if (const Json* question = entry.get("question")){
            static_cast<void>(question);
            m_world.answer(number(entry, "answer"));
        }
    }
    for (const Json& entry : entries.items()){
        if (const Json* runs = entry.get("walk")){
            press_all(runs->as_string());
        }else if (const Json* jump = entry.get("jump")){
            press(direction(*jump));
        }else if (const Json* slide = entry.get("slide")){
            press(direction(*slide));
        }else if (const Json* push = entry.get("push")){
            press(direction(*push));
        }else if (const Json* hop = entry.get("hop")){
            press(direction(*hop));
        }else if (const Json* cascade = entry.get("cascade")){
            press(direction(*cascade));
        }else if (const Json* button = entry.get("a")){
            m_world.face(direction(need(*button, "facing")));
            m_world.interact();
        }else if (const Json* on = entry.get("bicycle")){
            m_world.bicycle(on->as_bool());
        }else if (const Json* enter = entry.get("enter")){
            if (enter->as_string() != "step"){
                press(direction(*enter));
            }
        }
    }
    if (m_world.answers_left() != 0){
        fail("a question was not asked");
    }
    Json now = path(m_world, first, m_world.happenings().size());
    if (m_others != nullptr){
        now = without_others(now, entries);
    }
    Json file = entries;
    if (m_around){
        now = without_walks(now);
        file = without_walks(file);
        m_around = false;
    }
    if (now != file){
        for (size_t i = 0; i < std::max(now.size(), file.size()); i++){
            const std::string is = i < now.size() ? now.items()[i].dump_ordered() : "nothing";
            const std::string says = i < file.size() ? file.items()[i].dump_ordered() : "nothing";
            if (is != says){
                fail("part " + std::to_string(i) + " is " + is + ", the file says " + says);
            }
        }
    }
}

void Replay::step(const Json& step){
    const std::string& kind = need(step, "kind").as_string();
    m_text = "\"" + need(step, "text").as_string() + "\"";
    here(need(step, "from"));
    if (kind == "buy"){
        std::vector<std::pair<int, int>> list;
        for (const Json& item : need(step, "list").items()){
            list.emplace_back(static_cast<int>(item.items().at(0).as_int()), static_cast<int>(item.items().at(1).as_int()));
        }
        if (m_others == nullptr ? m_world.money() != number(step, "money") : m_world.money() < number(step, "money")){
            fail("there is not that much money");
        }
        m_world.want(list);
    }
    if (const Json* way = step.get("path")){
        walk(*way);
    }
    if (const Json* doors = step.get("doors")){
        //  Each of them, and the story goes on through the first.
        const World before = m_world;
        World first = m_world;
        StoryStep doors_now;
        for (const Json& door : doors->items()){
            m_world = before;
            const std::vector<Json>& entries = need(door, "path").items();
            for (const Json& entry : entries){
                if (const Json* warp = entry.get("warp")){
                    m_world.right_door(static_cast<int>(warp->as_int()));
                }
            }
            walk(need(door, "path"));
            here(need(step, "to"));
            doors_now.doors.emplace_back(0, std::make_shared<World>(m_world));
            if (&door == &doors->items().front()){
                first = m_world;
            }
        }
        m_world = first;
        m_now.steps.emplace_back(std::move(doors_now));
    }
    if (kind == "buy" && m_world.still_wanted() != 0){
        fail("no shop opened");
    }
    if (kind == "train"){
        const int heals = m_world.journal().heals;
        walk(need(step, "heal"));
        if (m_world.journal().heals == heals){
            fail("nobody healed");
        }
        walk(need(step, "back"));
    }
    if (kind == "train" || kind == "catch"){
        const std::vector<Json>& grass = need(step, "grass").items();
        const auto rows = m_world.wild_rows(1);
        for (const Json& tile : grass){
            const std::vector<Json>& at = tile.items();
            if (at.at(0).as_int() != m_world.map().id || rows.count({static_cast<int>(at.at(1).as_int()), static_cast<int>(at.at(2).as_int())}) == 0){
                fail("no safe grass at " + tile.dump());
            }
        }
    }
    if (kind == "catch"){
        m_world.join_party(number(step, "species"));
    }else if (kind == "teach" && need(step, "who").get("fighter") != nullptr){
        const Json* only = step.get("only");
        const int item = number(step, "item");
        if (only == nullptr || std::find(only->items().begin(), only->items().end(), Json(m_world.starter())) != only->items().end()){
            if (m_world.item_count(item) == 0 || m_world.decomp().facts()->move_of(item) != number(step, "move")){
                fail("cannot teach this");
            }
            if (m_world.decomp().names().item(item).rfind("HM", 0) != 0){
                m_world.take_item(item, 1);
            }
        }
    }else if (kind == "teach"){
        const size_t slot = static_cast<size_t>(number(need(step, "who"), "slot"));
        if (m_world.item_count(number(step, "item")) == 0 || m_world.party().at(slot).species != number(need(step, "who"), "species")){
            fail("cannot teach this");
        }
        m_world.learn_move(slot, number(step, "move"));
    }else if (kind == "use_item"){
        m_world.take_item(number(step, "item"), number(step, "count"));
    }
    if (const Json* trainers = step.get("beat")){
        for (const Json& trainer : trainers->items()){
            if (!m_world.trainer_beaten(number(trainer, "trainer"))){
                fail("no battle with trainer " + need(trainer, "trainer").dump());
            }
            m_world.settle(number(trainer, "trainer"));
        }
    }
    here(need(step, "to"));
}


//  The state of a checkpoint as the file tells it.
static Json without_clock(const Json& state, const ByTheClock& clock, const std::string& id){
    Json ret = Json::object();
    for (const std::pair<std::string, Json>& member : state.members()){
        Json kept = member.second;
        if (member.first == "vars"){
            kept = Json::object();
            for (const std::pair<std::string, Json>& var : member.second.members()){
                if (clock.vars.count(var.first) == 0){
                    kept[var.first] = var.second;
                }
            }
        }else if (member.first == "set" || member.first == "clear"){
            kept = arr();
            for (const Json& flag : member.second.items()){
                if (clock.flags.count(static_cast<int>(flag.as_int())) == 0){
                    kept.push_back(flag);
                }
            }
        }
        if (kept.size() != 0){
            ret[member.first] = kept;
        }
    }
    const auto trainers = clock.trainers.find(id);
    if (trainers != clock.trainers.end()){
        Json perhaps = ret.get("perhaps") == nullptr ? arr() : *ret.get("perhaps");
        for (int trainer : trainers->second){
            perhaps.push_back(trainer);
        }
        ret["perhaps"] = perhaps;
    }
    return ret;
}

//  Notes what is not the same at this hour; anything but vars, flags and
//  trainers on the way has to be.
void Replay::compare_states(const Json& state, const Json& file, const std::string& id){
    static const Json NOTHING = Json::object();
    static const Json NO_LIST = arr();
    auto part = [](const Json& of, const char* name, const Json& none) -> const Json&{
        const Json* ret = of.get(name);
        return ret == nullptr ? none : *ret;
    };
    const std::pair<const Json*, const Json*> both[] = {{&state, &file}, {&file, &state}};
    for (const std::pair<const Json*, const Json*>& sides : both){
        for (const std::pair<std::string, Json>& var : part(*sides.first, "vars", NOTHING).members()){
            const Json* other = part(*sides.second, "vars", NOTHING).get(var.first);
            if (other == nullptr || *other != var.second){
                m_others->vars.insert(var.first);
            }
        }
        for (const char* name : {"set", "clear", "beaten"}){
            std::set<int> there;
            for (const Json& flag : part(*sides.second, name, NO_LIST).items()){
                there.insert(static_cast<int>(flag.as_int()));
            }
            for (const Json& item : part(*sides.first, name, NO_LIST).items()){
                const int flag = static_cast<int>(item.as_int());
                if (there.count(flag) != 0){
                    continue;
                }
                if (std::string(name) != "beaten"){
                    m_others->flags.insert(flag);
                }else if (sides.first == &file || m_strangers.count(flag) == 0){
                    fail("trainer " + std::to_string(flag) + " is not beaten at every hour");
                }
            }
        }
    }
    if (part(state, "items", NOTHING) != part(file, "items", NOTHING)){
        fail("other items at this hour");
    }
    if (!m_strangers.empty()){
        m_others->trainers[id].insert(m_strangers.begin(), m_strangers.end());
    }
}

void Replay::compare(const Json& point){
    m_text = "the end";
    m_now.flags = m_world.flags();
    m_now.vars = m_world.vars();
    m_now.items = m_world.items();
    m_now.journal.battles.assign(m_world.battles().begin() + static_cast<std::ptrdiff_t>(m_battles), m_world.battles().end());
    const Json state = state_json(m_world, m_first ? nullptr : &m_before, m_now);
    const Json& file = need(point, "state");
    if (m_others == nullptr){
        Json known = without_clock(state, m_known, need(point, "id").as_string());
        if (known != file){
            fail("the game remembers " + known.dump() + ", the file says " + file.dump());
        }
    }else{
        compare_states(state, file, need(point, "id").as_string());
    }
    const Json party = party_json(m_world, m_world.party());
    if (party != need(point, "party")){
        fail("the party is " + party.dump() + ", the file says " + need(point, "party").dump());
    }
    const int money = number(point, "money");
    if (m_world.badges() != number(point, "badges") || (m_others == nullptr ? m_world.money() != money : m_world.money() < money)){
        fail("other badges or money than in the file");
    }
    m_strangers.clear();
    m_before = std::move(m_now);
    m_now = Checkpoint();
    m_first = false;
    m_battles = m_world.battles().size();
}


static ByTheClock read_clock(const Json& story){
    ByTheClock ret;
    const Json* clock = story.get(CLOCK);
    if (clock == nullptr){
        return ret;
    }
    for (const Json& var : clock->get("vars")->items()){
        ret.vars.insert(var.as_string());
    }
    for (const Json& flag : clock->get("flags")->items()){
        ret.flags.insert(static_cast<int>(flag.as_int()));
    }
    for (const std::pair<std::string, Json>& point : clock->get("trainers")->members()){
        for (const Json& trainer : point.second.items()){
            ret.trainers[point.first].insert(static_cast<int>(trainer.as_int()));
        }
    }
    for (const std::pair<std::string, Json>& bank : clock->get("questions")->members()){
        for (const Json& message : bank.second.items()){
            ret.questions[std::stoi(bank.first)].insert(static_cast<int>(message.as_int()));
        }
    }
    return ret;
}

static bool check_story_of(
    std::ostream& out, const Decomp& decomp, const Json& story, int starter,
    const World::Clock& hour = World::Clock(), ByTheClock* others = nullptr
){
    World world(decomp);
    world.set_starter(starter);
    world.set_clock(hour);
    world.new_game();
    Replay replay(world, read_clock(story), others);
    size_t steps = 0;
    const Json* end = nullptr;
    const std::vector<Json>& points = story.get("checkpoints")->items();
    for (const Json& point : points){
        const std::string& id = point.get("id")->as_string();
        const Json* start = point.get("start");
        if (end != nullptr && *end != *start){
            throw WorldError(id + " does not start where the one before ends");
        }
        const std::vector<Json>& list = point.get("steps")->items();
        const Json* at = start;
        for (const Json& step : list){
            if (*step.get("from") != *at){
                throw WorldError(id + ": a step does not start where the one before ends");
            }
            try{
                replay.step(step);
            }catch (const WorldError& e){
                throw WorldError(id + ": " + e.what());
            }
            at = step.get("to");
            steps++;
        }
        end = point.get("end");
        if (*end != *at){
            throw WorldError(id + " does not end where its last step ends");
        }
        try{
            replay.compare(point);
        }catch (const WorldError& e){
            throw WorldError(id + ": " + e.what());
        }
    }
    if (world.finished() != story.get("complete")->as_bool()){
        throw WorldError("the file and the game do not agree that this is the end");
    }
    out << decomp.names().species_name(starter) << " at " << hour.hour << ":00: " << points.size() << " checkpoints, " << steps << " steps, " << replay.tiles() << " presses of the D-pad, " << world.battles().size()
        << " battles, " << world.badges() << " badges, " << (world.finished() ? "in the Hall of Fame" : "not at the end") << "\n";
    return world.finished();
}

Json ds_story_any_hour(std::ostream& out, const Decomp& decomp, const Json& story){
    const int first = static_cast<int>(story.get("starters")->items().at(0).as_int());
    ByTheClock others;
    for (const World::Clock& hour : OTHER_HOURS){
        check_story_of(out, decomp, story_of(story, first), first, hour, &others);
    }
    Json vars = arr();
    for (const std::string& var : others.vars){
        vars.push_back(var);
    }
    Json flags = arr();
    for (int flag : others.flags){
        flags.push_back(flag);
    }
    Json trainers = Json::object();
    for (const std::pair<const std::string, std::set<int>>& point : others.trainers){
        Json list = arr();
        for (int trainer : point.second){
            list.push_back(trainer);
        }
        trainers[point.first] = list;
    }
    Json questions = Json::object();
    for (const std::pair<const int, std::set<int>>& bank : others.questions){
        Json list = arr();
        for (int message : bank.second){
            list.push_back(message);
        }
        questions[std::to_string(bank.first)] = list;
    }
    Json ret = Json::object();
    for (const std::pair<std::string, Json>& member : story.members()){
        if (member.first == "checkpoints"){
            ret[CLOCK] = obj({{"vars", vars}, {"flags", flags}, {"trainers", trainers}, {"questions", questions}});
        }
        ret[member.first] = member.second;
    }
    for (Json& point : ret["checkpoints"].items()){
        point["state"] = without_clock(*point.get("state"), others, point.get("id")->as_string());
    }
    return ret;
}

bool check_ds_story(std::ostream& out, const Decomp& decomp, const Json& story){
    const Json* format = story.get("format");
    const Json* starters = story.get("starters");
    if (format == nullptr || format->as_string() != "aiplaysall-ds-story/1" || starters == nullptr){
        throw WorldError("not a story file for the DS");
    }
    bool ret = true;
    for (const Json& starter : starters->items()){
        const int species = static_cast<int>(starter.as_int());
        ret &= check_story_of(out, decomp, story_of(story, species), species);
    }
    const int first = static_cast<int>(starters->items().at(0).as_int());
    for (const World::Clock& hour : OTHER_HOURS){
        //  Nobody new may turn up.
        const ByTheClock known = read_clock(story);
        ByTheClock others = known;
        ret &= check_story_of(out, decomp, story_of(story, first), first, hour, &others);
        if (
            others.vars != known.vars || others.flags != known.flags || others.trainers != known.trainers ||
            others.questions != known.questions
        ){
            throw WorldError("the file does not know all that is different at " + std::to_string(hour.hour) + ":00");
        }
    }
    return ret;
}


}
}
