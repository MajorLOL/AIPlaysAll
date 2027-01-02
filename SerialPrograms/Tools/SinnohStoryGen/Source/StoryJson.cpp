/*  Sinnoh Story Generator: the story as a file for the program
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "StoryJson.h"
#include "Maps.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{

using FRLGStoryGen::Json;
using FRLGStoryGen::arr;
using FRLGStoryGen::obj;


static const char LETTERS[] = "NSWE";

static const char* facing_name(Dir dir){
    static const char* const NAMES[] = {"north", "south", "west", "east"};
    return NAMES[static_cast<int>(dir)];
}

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


class StoryWriter{
public:
    StoryWriter(Story& story)
        : m_world(story.world())
        , m_decomp(m_world.decomp())
    {}

    Json write(const std::vector<Checkpoint>& checkpoints);

private:
    const MapBox& box(int map);
    Json tile(int map, int x, int z);
    Json stand(const Stand& place);
    std::string object_name(int map, int object) const;
    Json trainer(int id) const;
    Json battle(const Battle& fight);
    Json path(const StoryStep& step);
    Json step(const StoryStep& step);
    Json checkpoint(const Checkpoint& point);

private:
    World& m_world;
    const Decomp& m_decomp;
    std::map<int, MapBox> m_boxes;
};


const MapBox& StoryWriter::box(int map){
    auto found = m_boxes.find(map);
    if (found == m_boxes.end()){
        found = m_boxes.emplace(map, map_box(m_decomp, map)).first;
    }
    return found->second;
}
Json StoryWriter::tile(int map, int x, int z){
    const MapBox& here = box(map);
    return Json{x - here.x, z - here.z};
}
Json StoryWriter::stand(const Stand& place){
    return obj({{"map", box(place.map).name}, {"tile", tile(place.map, place.x, place.z)}, {"facing", facing_name(place.facing)}});
}

//  As the maps for the program call them: "roark_0".
std::string StoryWriter::object_name(int map, int object) const{
    const std::vector<ObjectEvent>& objects = m_decomp.events(m_decomp.map(map).events).objects;
    for (size_t i = 0; i < objects.size(); i++){
        if (objects[i].id == object){
            std::string ret = m_decomp.names().gfx_name(objects[i].gfx) + "_" + std::to_string(i);
            std::transform(ret.begin(), ret.end(), ret.begin(), [](unsigned char ch){ return static_cast<char>(std::tolower(ch)); });
            return ret;
        }
    }
    return "";
}

Json StoryWriter::trainer(int id) const{
    Json ret = obj({{"id", id}});
    const std::vector<Trainer>& trainers = m_decomp.trainers();
    if (id <= 0 || static_cast<size_t>(id) >= trainers.size()){
        return ret;
    }
    const Trainer& data = trainers[static_cast<size_t>(id)];
    ret["class"] = data.trainer_class;
    ret["name"] = data.name;
    Json team = arr();
    for (const TrainerMon& mon : data.party){
        team.push_back(obj({{"species", mon.species}, {"level", mon.level}}));
    }
    ret["team"] = team;
    return ret;
}

Json StoryWriter::battle(const Battle& fight){
    Json ret = obj({{"kind", fight.kind}});
    if (fight.trainer == 0){
        ret["who"] = fight.who;
        return ret;
    }
    //  Not Json{trainer(..)}: of one Json, clang makes a copy and GCC a list.
    Json trainers = arr();
    trainers.push_back(trainer(fight.trainer));
    if (fight.second != 0 && fight.second != fight.trainer){
        trainers.push_back(trainer(fight.second));
    }
    ret["trainers"] = trainers;
    if (fight.partner != 0){
        ret["partner"] = trainer(fight.partner);
    }
    ret["seen_by"] = !fight.asked;
    return ret;
}


//  What happens in a step, in order.
Json StoryWriter::path(const StoryStep& step){
    Json ret = arr();
    std::string run;            //  "E5 N3"
    int run_dir = -1;
    int run_tiles = 0;
    std::string carried;
    int messages = 0;
    auto flush_run = [&](){
        if (run_tiles != 0){
            run += (run.empty() ? "" : " ") + std::string(1, LETTERS[run_dir]) + std::to_string(run_tiles);
        }
        if (!run.empty()){
            ret.push_back(obj({{"walk", run}}));
        }
        run.clear();
        run_dir = -1;
        run_tiles = 0;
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
    const std::vector<Happening>& all = m_world.happenings();
    for (size_t i = step.first; i < step.last; i++){
        const Happening& event = all[i];
        const int dir = static_cast<int>(event.dir);
        const std::string letter(1, LETTERS[dir]);
        if (event.kind == Happening::Walk && event.count <= 1){
            if (messages != 0 || !carried.empty()){
                flush();
            }
            if (run_dir != dir && run_tiles != 0){
                run += (run.empty() ? "" : " ") + std::string(1, LETTERS[run_dir]) + std::to_string(run_tiles);
                run_tiles = 0;
            }
            run_dir = dir;
            run_tiles += event.count;
            continue;
        }
        flush_run();
        if (event.kind == Happening::Message){
            messages++;
            continue;
        }
        if (event.kind == Happening::Carried){
            if (messages != 0){
                flush();
            }
            carried += (carried.empty() ? "" : " ") + letter + std::to_string(event.count);
            continue;
        }
        flush();
        switch (event.kind){
        case Happening::Walk:
            ret.push_back(obj({{event.who == 1 ? "slide" : "jump", letter + std::to_string(event.count)}}));
            break;
        case Happening::Push:
            ret.push_back(obj({{"push", letter}, {"to", tile(event.map, event.x, event.z)}}));
            break;
        case Happening::Press:{
            Json press = obj({{"facing", facing_name(event.dir)}, {"script", event.value}});
            if (event.who >= 0){
                press["object"] = object_name(event.map, event.who);
            }
            press["at"] = tile(event.map, event.x + DIR_DX[dir], event.z + DIR_DZ[dir]);
            if (const char* move = field_move_of(event.value)){
                press["move"] = move;
            }
            ret.push_back(obj({{"a", press}}));
            break;
        }
        case Happening::Trigger:
            ret.push_back(obj({{"trigger", event.value}, {"tile", tile(event.map, event.x, event.z)}}));
            break;
        case Happening::Scene:
            ret.push_back(obj({{"scene", event.value}}));
            break;
        case Happening::Warp:
            ret.push_back(obj({{"warp", event.who}, {"tile", tile(event.map, event.x, event.z)},
                {"enter", event.count == 0 ? Json("step") : Json(letter)}}));
            break;
        case Happening::MapChange:
            ret.push_back(obj({{"map", box(event.map).name}, {"tile", tile(event.map, event.x, event.z)}}));
            break;
        case Happening::Question:
            ret.push_back(obj({{"question", Json{event.who, event.value}}, {"answer", event.count}}));
            break;
        case Happening::Fight:
            ret.push_back(obj({{"battle", battle(m_world.battles()[static_cast<size_t>(event.who)])}}));
            break;
        case Happening::Item:
            ret.push_back(obj({{"item", m_decomp.names().item(event.value)}, {"count", event.count}}));
            break;
        case Happening::Heal:
            ret.push_back(obj({{"heal", true}}));
            break;
        case Happening::Badge:
            ret.push_back(obj({{"badge", event.value + 1}}));
            break;
        case Happening::Fly:
            ret.push_back(obj({{"fly", box(event.value).name}}));
            break;
        case Happening::Fame:
            ret.push_back(obj({{"hall_of_fame", true}}));
            break;
        case Happening::Carried:
        case Happening::Message:
        case Happening::Shop:       //  Only in the story of Platinum
        case Happening::Starter:
        case Happening::Egg:
        case Happening::Bicycle:
        case Happening::Hop:
        case Happening::Ride:
        case Happening::Elevator:
        case Happening::Cascade:
        case Happening::Drop:
        case Happening::Show:
            break;
        }
    }
    flush();
    return ret;
}


Json StoryWriter::step(const StoryStep& step){
    std::string kind = step.kind;
    const MapHeader& from = m_decomp.map(step.from.map);
    if (kind == "warp"){
        kind = "enter";
    }else if (kind == "go"){
        //  Over the border of two maps, or through a door.
        bool joins = m_decomp.map(step.target_map).matrix == from.matrix && m_decomp.matrix(from.matrix).has_headers;
        kind = joins ? "walk_to_map" : "enter";
    }
    Json ret = obj({{"kind", kind}, {"from", stand(step.from)}});
    if (step.target_map >= 0){
        ret["to_map"] = box(step.target_map).name;
    }else if (step.warp >= 0){
        ret["to_map"] = box(step.to.map).name;
    }
    if (step.object >= 0){
        ret["object"] = object_name(step.from.map, step.object);
    }
    if (step.x >= 0){
        ret["target"] = tile(step.from.map, step.x, step.z);
    }
    if (step.script >= 0){
        ret["script"] = step.script;
    }
    if (!step.what.empty()){
        ret["what"] = step.what;
        ret["count"] = step.count;
    }
    if (kind == "note"){
        ret["text"] = step.text;
    }
    if (!step.answers.empty()){
        Json answers = arr();
        for (int answer : step.answers){
            answers.push_back(answer);
        }
        ret["answers"] = answers;
    }
    const Json way = path(step);
    if (way.size() != 0){
        ret["path"] = way;
    }
    ret["to"] = stand(step.to);
    return ret;
}


Json StoryWriter::checkpoint(const Checkpoint& point){
    Json ret = obj({
        {"id", point.id},
        {"title", point.title},
        {"start", stand(point.start)},
        {"end", stand(point.end)},
        {"tiles", point.journal.tiles},
        {"badges", point.badges},
    });
    Json wild = Json::object();
    for (const auto& item : point.journal.wild_tiles){
        wild[box(item.first).name] = item.second;
    }
    ret["wild_tiles"] = wild;
    Json checks = arr();
    for (const std::string& check : point.checks){
        checks.push_back(check);
    }
    ret["checks"] = checks;
    Json steps = arr();
    for (const StoryStep& item : point.steps){
        steps.push_back(step(item));
    }
    steps.push_back(obj({{"kind", "save"}, {"from", stand(point.end)}}));
    ret["steps"] = steps;
    return ret;
}


Json StoryWriter::write(const std::vector<Checkpoint>& checkpoints){
    Json list = arr();
    for (const Checkpoint& point : checkpoints){
        list.push_back(checkpoint(point));
    }
    Json maps = Json::object();
    for (const auto& item : m_boxes){
        const MapHeader& map = m_decomp.map(item.first);
        const Matrix& matrix = m_decomp.matrix(map.matrix);
        maps[item.second.name] = obj({
            {"diamond", map.name},
            {"number", map.id},
            {"place", place_name(m_decomp, map.id)},
            {"origin", Json{item.second.x, item.second.z}},
            {"size", Json{item.second.width, item.second.length}},
            {"outdoors", matrix.has_headers},
            {"fly", map.fly},
        });
    }
    return obj({
        {"format", "aiplaysall-sinnoh-story/1"},
        {"source", obj({{"repository", "pret/pokediamond"}, {"revision", m_decomp.revision()}})},
        {"starter", m_decomp.names().species_name(m_world.starter())},
        {"maps", maps},
        {"checkpoints", list},
    });
}


Json story_json(Story& story){
    return StoryWriter(story).write(story.checkpoints());
}

std::string story_json_text(const Json& story){
    std::string ret = "{\n";
    for (const char* key : {"format", "source", "starter"}){
        ret += "\"" + std::string(key) + "\":" + story.get(key)->dump_ordered() + ",\n";
    }
    ret += "\"maps\":{\n";
    const auto& maps = story.get("maps")->members();
    for (size_t i = 0; i < maps.size(); i++){
        ret += Json(maps[i].first).dump_ordered() + ":" + maps[i].second.dump_ordered() + (i + 1 < maps.size() ? ",\n" : "\n");
    }
    ret += "},\n\"checkpoints\":[\n";
    const std::vector<Json>& points = story.get("checkpoints")->items();
    for (size_t i = 0; i < points.size(); i++){
        ret += "{";
        for (const auto& member : points[i].members()){
            if (member.first == "steps"){
                continue;
            }
            ret += Json(member.first).dump_ordered() + ":" + member.second.dump_ordered() + ",";
        }
        ret += "\"steps\":[\n";
        const std::vector<Json>& steps = points[i].get("steps")->items();
        for (size_t c = 0; c < steps.size(); c++){
            ret += steps[c].dump_ordered() + (c + 1 < steps.size() ? ",\n" : "\n");
        }
        ret += std::string("]}") + (i + 1 < points.size() ? ",\n" : "\n");
    }
    return ret + "]\n}\n";
}

std::set<int> maps_entered(Story& story){
    std::set<int> ret;
    for (const Happening& event : story.world().happenings()){
        ret.insert(event.map);
    }
    return ret;
}


}
}
