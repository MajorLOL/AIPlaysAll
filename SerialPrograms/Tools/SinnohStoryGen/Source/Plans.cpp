/*  Sinnoh Story Generator: the checkpoints for the program
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Plans.h"
#include "Maps.h"
#include "PlanTeam.h"
#include "Story.h"
#include "Tiles.h"
#include "World.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <ostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{

using FRLGStoryGen::Json;
using FRLGStoryGen::arr;
using FRLGStoryGen::obj;


namespace{

using Tile = std::pair<int, int>;       //  In the matrix: x, z

//  How far around the way the ground is written down.
const int MARGIN = 9;
//  A walk with more steps than this is cut at a corner of the way.
const int LONGEST_WALK = 30;

//  The scripts of the field moves (World_Walk.cpp).
const char* field_move_of(int script){
    switch (script){
    case 10000: return "cut";
    case 10001: return "rock_smash";
    case 10002: return "strength";
    case 10003: return "rock_climb";
    case 10004: return "surf";
    case 10006: return "waterfall";
    default:    return nullptr;
    }
}
const char* facing_name(Dir dir){
    static const char* const NAMES[] = {"north", "south", "west", "east"};
    return NAMES[static_cast<int>(dir)];
}
Tile beside(const Tile& tile, Dir dir){
    return {tile.first + DIR_DX[static_cast<int>(dir)], tile.second + DIR_DZ[static_cast<int>(dir)]};
}
Tile tile_of(const Place& place){
    return {place.x, place.z};
}
bool same_place(const Place& a, const Place& b){
    return
        a.x == b.x && a.z == b.z && std::abs(a.y - b.y) < 16 * 4096 &&
        a.surf == b.surf && a.elevated == b.elevated && a.parts == b.parts;
}
const char* map_kind(const MapHeader& header){
    return header.map_type == 1 ? "city" : header.map_type == 2 ? "route" : header.map_type == 3 ? "cave" : "building";
}
//  "Route205South" -> "route_205_south"
std::string slug(const std::string& name){
    std::string ret;
    for (size_t i = 0; i < name.size(); i++){
        const char ch = name[i];
        const bool upper = ch >= 'A' && ch <= 'Z';
        const bool digit = ch >= '0' && ch <= '9';
        const char last = i == 0 ? '_' : name[i - 1];
        const bool last_digit = last >= '0' && last <= '9';
        if (!upper && !digit && !(ch >= 'a' && ch <= 'z')){
            ret += ret.empty() || ret.back() == '_' ? "" : "_";
            continue;
        }
        if (i != 0 && ((upper && !last_digit && !(last >= 'A' && last <= 'Z')) || (upper && last_digit && i + 1 < name.size() && name[i + 1] >= 'a' && name[i + 1] <= 'z') || (digit && !last_digit && !(last >= 'A' && last <= 'Z')))){
            ret += ret.empty() || ret.back() == '_' ? "" : "_";
        }
        ret += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return ret;
}

std::string read_text(const std::string& path){
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}
void write_text(const std::string& path, const std::string& text){
    std::ofstream file(path, std::ios::binary);
    file << text;
    file.close();
    if (!file){
        throw std::runtime_error("cannot write " + path);
    }
}


//  The world right before an input, and where the player is then.
struct Snapshot{
    size_t at = 0;                      //  How many happenings came before it
    World world;
};
struct Pose{
    size_t at = 0;
    int map = 0;
    Place place;
    Dir facing = Dir::North;
};
//  What the plan does that the story leaves open: it takes the place of the
//  happenings from `at` on, or stands between them.
struct Extra{
    std::string action;
    Json args;
};

//  A way over the tiles: the places, and the steps between them.
struct Way{
    std::vector<Place> places;
    std::vector<int> maps;              //  Of each place
    std::vector<Dir> dirs;              //  Of each step
    std::vector<size_t> at;             //  The happening of each step
    std::set<int> fought;               //  Trainers who saw us
};

//  What stands next to the end of a way, for the action after it.
struct Tail{
    enum Kind{ Nothing, Face, Trigger, Door } kind = Nothing;
    Dir dir = Dir::North;
    int script = 0;
    //  The thing ahead that a field move is for.
    std::string thing;
};

struct Event{
    std::string id;
    std::string action;
    std::string why;
    Json args;
    int world = -1;
};


class PlanWriter{
public:
    PlanWriter(const Decomp& decomp, Story& story, const std::string& folder, std::string from, std::ostream& out);

    bool write();

private:
    //  Recording.
    void before_input(const World& world);
    void at_checkpoint(const std::string& id);
    void go_through(const std::vector<const char*>& maps);

    //  The maps.
    const MapBox& box(int map);
    const std::vector<std::string>& tiles_of(int map);
    std::string place_text(int map) const{ return place_name(m_decomp, map); }
    char base_glyph(int map, const Tile& tile);
    Json pose_json(int map, const std::vector<Tile>& tiles, const Dir* facing);
    Json pose_json(const Pose& pose);

    //  The story, as events.
    const Pose& pose_at(size_t at) const;
    const Snapshot& snapshot_at(size_t at, int map) const;
    const Snapshot& snapshot_after(size_t at, int map) const;
    bool changes_parts(size_t at) const;
    bool after_the_last_plan();
    void checkpoint(const Checkpoint& point);
    Way take_way(size_t& i, size_t last);
    bool find_way(const World::Around& around, const Place& start, const Tile& goal, const Tile* never, std::vector<std::pair<Place, Dir>>& steps) const;
    bool before_the_mat(Way& way, Dir push, size_t at) const;
    void from_here(Way& way, size_t at) const;
    size_t ride(size_t warp, size_t last);
    void walk(const Way& way, const Dir* facing, const Tail& tail, size_t after);
    size_t content(size_t i, size_t last, const Pose& before);
    size_t through_warp(size_t i, size_t last);
    Place place_behind(size_t end) const;
    bool names_itself(int from, int to) const;
    std::vector<Dir> way_back(const Pose& there, size_t end, const Pose& before, Dir dir) const;
    size_t visit(size_t i, size_t last);
    const StoryStep& step_of(size_t at) const;
    Event& add(const std::string& action, const std::string& id, size_t at, Json args);
    void set_pose_after(Event& event, const Pose& pose);
    std::string object_name(int map, int object) const;
    void trouble(const std::string& text);

    //  Who strolls is in nobody's way: the program waits for him.
    bool strolls(const Object& object) const;
    //  Where he may come: left, top, right and bottom.
    std::array<int, 4> stroll_box(int map, const Object& object);

    //  The ground.
    int ground(const Way& way, size_t first, size_t last, size_t at, const Tail& tail);

    std::string plan_text(const Checkpoint& point);
    std::string index_text();

private:
    const Decomp& m_decomp;
    Story& m_story;
    const World& m_world;
    std::string m_folder;
    std::string m_from;
    std::ostream& m_out;
    bool m_recording = false;

    std::deque<Snapshot> m_snapshots;
    std::vector<Pose> m_poses;
    std::map<size_t, Extra> m_extras;

    std::map<int, MapBox> m_boxes;
    std::map<int, std::vector<std::string>> m_tiles;
    std::set<int> m_maps;               //  That the plans walk on

    const Checkpoint* m_point = nullptr;
    Pose m_start;                       //  Of the checkpoint
    Pose m_pose;                        //  Where the player is after the events so far
    std::vector<Place> m_arrivals;      //  Where a ride may have ended, until the next walk
    bool m_first_checkpoint = true;
    std::vector<Event> m_events;
    std::vector<std::pair<std::string, std::vector<int>>> m_rows;

    std::vector<Json> m_worlds;
    std::map<std::string, int> m_world_numbers;
    int m_troubles = 0;
};


PlanWriter::PlanWriter(const Decomp& decomp, Story& story, const std::string& folder, std::string from, std::ostream& out)
    : m_decomp(decomp)
    , m_story(story)
    , m_world(story.world())
    , m_folder(folder)
    , m_from(std::move(from))
    , m_out(out)
{
    story.world().watch([this](const World& world){ before_input(world); });
    story.on_checkpoint([this](const std::string& id){ at_checkpoint(id); });
}

//  What was measured on the console ("patches"), in the files of the first maps.
static World::Measured measured_tiles(const Decomp& decomp, const std::string& folder){
    World::Measured ret;
    for (int map : known_maps(decomp)){
        const MapBox box = map_box(decomp, map);
        const Json json = Json::parse(read_text(folder + "/MapData/" + box.name + ".json"));
        const Json* patches = json.get("patches");
        for (size_t i = 0; patches != nullptr && i < patches->items().size(); i++){
            const Json& patch = patches->items()[i];
            const std::vector<Json>& coord = patch.get("coord")->items();
            const std::string& glyph = patch.get("glyph")->as_string();
            ret[{
                decomp.map(map).matrix, box.x + static_cast<int>(coord[0].as_int()), box.z + static_cast<int>(coord[1].as_int()),
            }] = glyph != "." && glyph != "~";
        }
    }
    return ret;
}

void PlanWriter::trouble(const std::string& text){
    m_out << (m_point == nullptr ? "" : m_point->id) << ": " << text << "\n";
    m_troubles++;
}


//  Recording.

void PlanWriter::before_input(const World& world){
    if (!m_recording){
        return;
    }
    const std::vector<Happening>& all = world.happenings();
    const size_t at = all.size();
    m_poses.emplace_back(Pose{at, world.map().id, world.place(), world.facing()});
    if (!m_snapshots.empty()){
        bool plain = true;
        for (size_t i = m_snapshots.back().at; i < at; i++){
            const Happening& one = all[i];
            plain = plain && one.kind == Happening::Walk && (one.count == 1 || one.who != 1);
        }
        if (plain){
            return;
        }
    }
    m_snapshots.emplace_back(Snapshot{at, world});
    m_snapshots.back().world.forget_past();
}

void PlanWriter::go_through(const std::vector<const char*>& maps){
    for (const char* map : maps){
        m_story.go(map);
    }
}

void PlanWriter::at_checkpoint(const std::string& id){
    if (id >= m_from && !m_recording){
        //  (Scenes of Diamond before it stand where the console has a wall.)
        m_story.world().measured(measured_tiles(m_decomp, m_folder));
    }
    m_recording = id >= m_from;
    if (!m_recording){
        return;
    }
    //  The first input of a checkpoint may be the same as the last one's end.
    before_input(m_world);
    for (const PlanShopping& shop : plan_shopping()){
        if (id != shop.checkpoint){
            continue;
        }
        go_through(shop.way);
        World::Goal goal;
        const size_t before = m_world.happenings().size();
        m_story.talk(shop.clerk);
        //  The talk is the last button of it.
        size_t press = m_world.happenings().size();
        while (press > before && m_world.happenings()[press - 1].kind != Happening::Press){
            press--;
        }
        if (press == before){
            throw WorldError(m_world.where() + ": the clerk did not answer");
        }
        Json items = arr();
        for (const PlanItem& item : shop.items){
            items.push_back(obj({{"item", item.item}, {"quantity", item.count}}));
        }
        m_extras[press - 1] = Extra{"buy", obj({{"items", items}})};
        go_through(shop.back);
    }
    for (const PlanTraining& training : plan_training()){
        if (id != training.checkpoint){
            continue;
        }
        for (const char* map : training.way){
            m_story.go(map);
            if (training.center != nullptr && std::string(map) == training.center){
                m_story.heal();
            }
        }
        m_story.walk_local(training.x, training.z);
        m_extras[m_world.happenings().size()] = Extra{"train", obj({{"level", training.level}})};
        go_through(training.back);
        if (training.center != nullptr){
            m_story.visit_center(training.center);
        }
    }
}


//  The maps.

const MapBox& PlanWriter::box(int map){
    auto found = m_boxes.find(map);
    if (found == m_boxes.end()){
        found = m_boxes.emplace(map, map_box(m_decomp, map)).first;
    }
    return found->second;
}
//  As the program has them: what was measured on the console is in the file.
const std::vector<std::string>& PlanWriter::tiles_of(int map){
    auto found = m_tiles.find(map);
    if (found != m_tiles.end()){
        return found->second;
    }
    Json json;
    if (known_map(m_decomp, map)){
        json = Json::parse(read_text(m_folder + "/MapData/" + box(map).name + ".json"));
    }else{
        json = runtime_map(m_decomp, map);
    }
    std::vector<std::string> rows;
    for (const Json& row : json.get("tiles")->items()){
        rows.emplace_back(row.as_string());
    }
    if (const Json* patches = json.get("patches")){
        for (const Json& patch : patches->items()){
            const std::vector<Json>& coord = patch.get("coord")->items();
            rows.at(static_cast<size_t>(coord[1].as_int())).at(static_cast<size_t>(coord[0].as_int())) = patch.get("glyph")->as_string().at(0);
        }
    }
    m_maps.insert(map);
    return m_tiles.emplace(map, std::move(rows)).first->second;
}
//  ' ' where the map has nothing.
char PlanWriter::base_glyph(int map, const Tile& tile){
    const MapBox& here = box(map);
    const std::vector<std::string>& rows = tiles_of(map);
    const int x = tile.first - here.x;
    const int z = tile.second - here.z;
    if (z < 0 || x < 0 || z >= static_cast<int>(rows.size()) || x >= static_cast<int>(rows[static_cast<size_t>(z)].size())){
        return ' ';
    }
    return rows[static_cast<size_t>(z)][static_cast<size_t>(x)];
}

Json PlanWriter::pose_json(int map, const std::vector<Tile>& tiles, const Dir* facing){
    const MapBox& here = box(map);
    m_maps.insert(map);
    Json list = arr();
    for (const Tile& tile : tiles){
        list.push_back(Json{tile.first - here.x, tile.second - here.z});
    }
    Json ret = Json::object();
    if (facing != nullptr){
        ret["facing"] = facing_name(*facing);
    }
    ret["map"] = here.name;
    ret["tiles"] = list;
    return ret;
}
Json PlanWriter::pose_json(const Pose& pose){
    return pose_json(pose.map, {tile_of(pose.place)}, &pose.facing);
}

//  As the maps for the program call them: "roark_0".
std::string PlanWriter::object_name(int map, int object) const{
    const std::vector<ObjectEvent>& objects = m_decomp.events(m_decomp.map(map).events).objects;
    for (size_t i = 0; i < objects.size(); i++){
        if (objects[i].id == object){
            std::string ret = m_decomp.names().gfx_name(objects[i].gfx) + "_" + std::to_string(i);
            std::transform(ret.begin(), ret.end(), ret.begin(), [](unsigned char ch){ return static_cast<char>(std::tolower(ch)); });
            return ret;
        }
    }
    return "object_" + std::to_string(object);
}


//  The story, as events.

//  Where the player is when `at` happenings are over.
const Pose& PlanWriter::pose_at(size_t at) const{
    auto found = std::lower_bound(m_poses.begin(), m_poses.end(), at, [](const Pose& pose, size_t value){ return pose.at < value; });
    if (found == m_poses.end()){
        throw WorldError("no pose at happening " + std::to_string(at));
    }
    return *found;
}
//  How a map was at that time: the last look at it before, or the next one.
const Snapshot& PlanWriter::snapshot_at(size_t at, int map) const{
    const Snapshot* ret = nullptr;
    for (const Snapshot& one : m_snapshots){
        if (one.world.map().id != map){
            continue;
        }
        if (one.at <= at || ret == nullptr){
            ret = &one;
        }
        if (one.at >= at){
            break;
        }
    }
    if (ret == nullptr){
        throw WorldError("nobody has been on " + m_decomp.map(map).name);
    }
    return *ret;
}

//  The first one on that map after that happening.
const Snapshot& PlanWriter::snapshot_after(size_t at, int map) const{
    for (const Snapshot& one : m_snapshots){
        if (one.at > at && one.world.map().id == map){
            return one;
        }
    }
    return snapshot_at(at, map);
}

const StoryStep& PlanWriter::step_of(size_t at) const{
    for (const StoryStep& step : m_point->steps){
        if (at < step.last){
            return step;
        }
    }
    return m_point->steps.back();
}

Event& PlanWriter::add(const std::string& action, const std::string& id, size_t at, Json args){
    Event event;
    event.action = action;
    const size_t number = m_events.size() + 1;
    event.id = id + (number < 10 ? "_0" : "_") + std::to_string(number);
    event.why = step_of(at).text;
    event.args = std::move(args);
    m_events.emplace_back(std::move(event));
    return m_events.back();
}
void PlanWriter::set_pose_after(Event& event, const Pose& pose){
    event.args["pose_after"] = pose_json(pose);
    m_pose = pose;
}

//  Whether the trigger that starts here moves the parts of a puzzle, or the
//  player along with them, without a word.
bool PlanWriter::changes_parts(size_t at) const{
    const Place& before = m_world.happenings()[at].place;
    const Pose& after = pose_at(at + 1);
    return before.parts != after.place.parts;
}


//  The steps from `i` on, up to the first thing that is no step. Over a border,
//  and past the trainers who see the player on the way.
Way PlanWriter::take_way(size_t& i, size_t last){
    const std::vector<Happening>& all = m_world.happenings();
    Way way;
    way.places.emplace_back(m_pose.place);
    way.maps.emplace_back(m_pose.map);
    const size_t first = i;
    for (; i < last; i++){
        const Happening& one = all[i];
        if (i != first && m_extras.count(i) != 0){
            break;
        }
        if (one.kind == Happening::Walk && (one.count == 1 || one.who != 1)){
            way.places.emplace_back(one.place);
            way.maps.emplace_back(one.map);
            way.dirs.emplace_back(one.dir);
            way.at.emplace_back(i);
        }else if (one.kind == Happening::MapChange && one.count == 1 && !way.dirs.empty()){
            way.maps.back() = one.map;
        }else if (one.kind == Happening::Message && !way.dirs.empty()){
            continue;
        }else if (one.kind == Happening::Fight && !way.dirs.empty() && !m_world.battles()[static_cast<size_t>(one.who)].asked){
            const Battle& fight = m_world.battles()[static_cast<size_t>(one.who)];
            way.fought.insert(fight.trainer);
            way.fought.insert(fight.second);
        }else if (one.kind == Happening::Trigger){
            const Happening::Kind next = i + 1 < last ? all[i + 1].kind : Happening::Walk;
            const bool silent = next == Happening::Walk || next == Happening::Press || next == Happening::Push || next == Happening::Fly;
            if (!silent || changes_parts(i)){
                break;
            }
        }else{
            break;
        }
    }
    return way;
}


//  The shortest way on one map, over no scene, warp or part of a puzzle: the
//  places after each step, the last one first.
bool PlanWriter::find_way(
    const World::Around& around, const Place& start, const Tile& goal, const Tile* never, std::vector<std::pair<Place, Dir>>& steps
) const{
    struct Back{
        Place from;
        Dir dir;
    };
    std::map<Tile, Back> found{{tile_of(start), {start, Dir::North}}};
    std::map<Tile, Place> places{{tile_of(start), start}};
    std::deque<Tile> open{tile_of(start)};
    while (!open.empty() && places.count(goal) == 0){
        const Place from = places.at(open.front());
        open.pop_front();
        for (int d = 0; d < 4; d++){
            const World::Around::Press made = around.press(from, static_cast<Dir>(d));
            const Tile to = tile_of(made.to);
            if (
                made.kind != World::Around::Press::Walk || made.length != 1 || made.to.parts != from.parts || (never != nullptr && to == *never) ||
                places.count(to) != 0 || around.trigger_at(to.first, to.second) || around.warp_at(to.first, to.second)
            ){
                continue;
            }
            places.emplace(to, made.to);
            found.emplace(to, Back{from, static_cast<Dir>(d)});
            open.emplace_back(to);
        }
    }
    if (places.count(goal) == 0){
        return false;
    }
    for (Tile tile = goal; tile != tile_of(start);){
        const Back& back = found.at(tile);
        steps.emplace_back(places.at(tile), back.dir);
        tile = tile_of(back.from);
    }
    return true;
}

//  The way came onto a mat or a stair from its side: leads it to the tile from
//  which the push goes straight on over it. False when there is none.
bool PlanWriter::before_the_mat(Way& way, Dir push, size_t at) const{
    const int map = way.maps.back();
    const World::Around around(snapshot_at(at, map).world);
    const Place mat = way.places.back();
    const Tile mat_tile = tile_of(mat);
    if (way.dirs.empty() || way.maps[way.maps.size() - 2] != map){
        return false;
    }
    const Place start = way.places[way.places.size() - 2];
    std::vector<std::pair<Place, Dir>> steps;
    if (!find_way(around, start, beside(mat_tile, opposite(push)), &mat_tile, steps)){
        return false;
    }
    if (!same_place(around.press(steps.empty() ? start : steps.front().first, push).to, mat)){
        return false;
    }
    way.places.pop_back();
    way.maps.pop_back();
    way.dirs.pop_back();
    way.at.pop_back();
    for (auto step = steps.rbegin(); step != steps.rend(); ++step){
        way.places.emplace_back(step->first);
        way.maps.emplace_back(map);
        way.dirs.emplace_back(step->second);
        way.at.emplace_back(at);
    }
    return true;
}

//  The ride came out of another door than the World's: from there onto its way.
void PlanWriter::from_here(Way& way, size_t at) const{
    const Pose& theirs = pose_at(at);
    if (tile_of(theirs.place) == tile_of(m_pose.place)){
        return;
    }
    const int map = m_pose.map;
    const World::Around around(snapshot_at(at, map).world);
    std::vector<std::pair<Place, Dir>> best;
    size_t onto = 0;
    size_t least = static_cast<size_t>(-1);
    for (size_t i = 0; i < way.places.size() && way.maps[i] == map; i++){
        const Place& place = i == 0 ? theirs.place : way.places[i];
        std::vector<std::pair<Place, Dir>> steps;
        if (find_way(around, m_pose.place, tile_of(place), nullptr, steps) && steps.size() + way.places.size() - i < least){
            least = steps.size() + way.places.size() - i;
            best = std::move(steps);
            onto = i;
        }
    }
    if (theirs.map != map || best.empty() || way.at.empty()){
        throw WorldError(m_point->id + ": no way from where the ride ended");
    }
    Way ret;
    ret.places.emplace_back(m_pose.place);
    ret.maps.emplace_back(map);
    for (auto step = best.rbegin(); step != best.rend(); ++step){
        ret.places.emplace_back(step->first);
        ret.maps.emplace_back(map);
        ret.dirs.emplace_back(step->second);
        ret.at.emplace_back(way.at.front());
    }
    for (size_t i = onto; i < way.dirs.size(); i++){
        ret.places.emplace_back(way.places[i + 1]);
        ret.maps.emplace_back(way.maps[i + 1]);
        ret.dirs.emplace_back(way.dirs[i]);
        ret.at.emplace_back(way.at[i]);
    }
    ret.fought = way.fought;
    way = std::move(ret);
}


//  The Cycling Road is one ride to the door at its end, as the program rides it
//  (ride_to_door() in PokemonBDSP_AutoStoryBicycle.cpp): straight on until
//  something is in the way, then a tile aside, two back, and so on. Returns the
//  happening after it.
size_t PlanWriter::ride(size_t warp, size_t last){
    const std::vector<Happening>& all = m_world.happenings();
    const int map = m_pose.map;
    const Dir dir = all[warp].dir;
    const World& world = snapshot_at(warp, map).world;
    const World::Around around(world);
    const Dir aside = dir == Dir::North || dir == Dir::South ? Dir::East : Dir::South;

    Way way;
    way.places.emplace_back(m_pose.place);
    way.maps.emplace_back(map);
    auto go = [&](Dir to){
        const World::Around::Press made = around.press(way.places.back(), to);
        if (made.kind != World::Around::Press::Walk || made.length != 1){
            return false;
        }
        way.places.emplace_back(made.to);
        way.maps.emplace_back(map);
        way.dirs.emplace_back(to);
        way.at.emplace_back(warp);
        return true;
    };
    Tile door;
    for (int tries = 0;;){
        door = beside(tile_of(way.places.back()), dir);
        if (around.warp_at(door.first, door.second)){
            break;
        }
        if (go(dir)){
            tries = 0;
            continue;
        }
        if (tries == 8){
            throw WorldError(m_point->id + ": the ride ends at (" + std::to_string(door.first) + ", " + std::to_string(door.second) + ")");
        }
        tries++;
        for (int i = 0; i < tries && go(tries % 2 != 0 ? aside : opposite(aside)); i++){}
    }

    Tail tail;
    tail.kind = Tail::Door;
    tail.dir = dir;
    const int number = ground(way, 0, way.dirs.size(), warp, tail);

    //  Behind the doors in that row; the one of the ride first.
    const std::vector<WarpEvent>& doors = world.events().warps;
    auto arrival = [&](const WarpEvent& one){
        const WarpEvent& there = m_decomp.events(m_decomp.map(one.map).events).warps[static_cast<size_t>(one.warp)];
        return Tile{there.x, there.z};
    };
    const size_t end = through_warp(warp, last);
    Pose there = pose_at(end);
    there.place = place_behind(end);
    there.map = all[end - 1].map;
    there.facing = all[end - 1].dir;
    const Tile theirs = arrival(doors[static_cast<size_t>(all[warp].who)]);
    const Tile off{there.place.x - theirs.first, there.place.z - theirs.second};
    std::vector<Tile> tiles;
    for (const WarpEvent& one : doors){
        if (one.map != there.map || (dir == Dir::North || dir == Dir::South ? one.z != door.second : one.x != door.first)){
            continue;
        }
        const Tile tile{arrival(one).first + off.first, arrival(one).second + off.second};
        const bool ours = one.x == door.first && one.z == door.second;
        if (ours){
            there.place.x = tile.first;
            there.place.z = tile.second;
            tiles.erase(std::remove(tiles.begin(), tiles.end(), tile), tiles.end());
            tiles.insert(tiles.begin(), tile);
        }else if (std::find(tiles.begin(), tiles.end(), tile) == tiles.end()){
            tiles.emplace_back(tile);
        }
    }
    Event& event = add("ride", "ride_" + std::string(facing_name(dir)), warp, obj({{"direction", facing_name(dir)}}));
    event.world = number;
    set_pose_after(event, there);
    event.args["pose_after"] = pose_json(there.map, tiles, &there.facing);
    m_arrivals.clear();
    for (const Tile& tile : tiles){
        Place place = there.place;
        place.x = tile.first;
        place.z = tile.second;
        m_arrivals.emplace_back(place);
    }
    return end;
}


bool PlanWriter::strolls(const Object& object) const{
    const std::string movement = m_decomp.names().movement(object.movement);
    return object.event.trainer_type == 0 && (movement.compare(0, 6, "WANDER") == 0 || movement.compare(0, 4, "WALK") == 0);
}
std::array<int, 4> PlanWriter::stroll_box(int map, const Object& object){
    const MapBox& here = box(map);
    const ObjectEvent& event = object.event;
    return {
        std::max(here.x, event.x - event.range_x), std::max(here.z, event.z - event.range_z),
        std::min(here.x + here.width - 1, event.x + event.range_x), std::min(here.z + here.length - 1, event.z + event.range_z),
    };
}


//  A walk as routes, each to a corner of the way at most LONGEST_WALK steps on.
//  Not where somebody strolls, if it can be helped: he may stand right there,
//  and has nowhere to go if the player waits before him.
//  Several share a ground as long as it is flat and has two maps at most.
void PlanWriter::walk(const Way& way, const Dir* facing, const Tail& tail, size_t after){
    const size_t steps = way.dirs.size();
    if (steps == 0 && tail.kind == Tail::Nothing && facing == nullptr){
        return;
    }
    auto fits = [&](size_t first, size_t last){
        std::set<int> maps;
        std::map<Tile, const Place*> seen;
        for (size_t i = first; i <= last; i++){
            maps.insert(way.maps[i]);
            auto found = seen.emplace(tile_of(way.places[i]), &way.places[i]);
            if (!same_place(*found.first->second, way.places[i])){
                return false;
            }
        }
        return maps.size() <= 2;
    };
    auto look_at = [&](size_t i){ return i < way.at.size() ? way.at[i] : after; };
    auto strolled = [&](const World& world, size_t i){
        for (const Object& object : world.objects()){
            if (object.follows() || !strolls(object)){
                continue;
            }
            const std::array<int, 4> box = stroll_box(way.maps[i], object);
            const Place& place = way.places[i];
            if (box[0] <= place.x && place.x <= box[2] && box[1] <= place.z && place.z <= box[3]){
                return true;
            }
        }
        return false;
    };

    //  Where the routes end.
    std::vector<size_t> ends;
    for (size_t start = 0; start < steps;){
        size_t most = start + 1;
        while (most < steps && most - start < static_cast<size_t>(LONGEST_WALK) && fits(start, most + 1)){
            most++;
        }
        size_t end = most;
        if (end != steps){
            //  The last of each kind; [1]: where nobody strolls, if that is not right away.
            size_t corner[2] = {0, 0};
            size_t held[2] = {0, 0};
            size_t any = 0;
            for (size_t i = start + 1; i <= most; i++){
                const World& world = snapshot_at(look_at(i), way.maps[i]).world;
                const bool clear = i >= start + 4 && !strolled(world, i);
                if (clear){
                    any = i;
                }
                if (way.dirs[i - 1] == way.dirs[i] || way.maps[i] != way.maps[i + 1]){
                    continue;
                }
                corner[clear] = i;
                const World::Around around(world, [this](const Object& object){ return strolls(object); });
                if (around.press(way.places[i], way.dirs[i - 1]).kind == World::Around::Press::None){
                    held[clear] = i;
                }
            }
            end = held[1] != 0 ? held[1] : corner[1] != 0 ? corner[1] : any != 0 ? any : held[0] != 0 ? held[0] : corner[0] != 0 ? corner[0] : most;
        }
        ends.emplace_back(end);
        start = end;
    }

    //  The grounds.
    size_t start = 0;
    size_t first_end = 0;
    if (steps == 0){
        const int number = ground(way, 0, 0, after, tail);
        const Tile here = tile_of(way.places[0]);
        if (tile_of(m_pose.place) != here || (facing != nullptr && *facing != m_pose.facing)){
            Event& event = add("route", "turn", after, obj({
                {"fight_wild", false}, {"target", pose_json(way.maps[0], {here}, facing)},
            }));
            event.world = number;
        }
        m_pose.place = way.places[0];
        m_pose.facing = facing != nullptr ? *facing : m_pose.facing;
        if (tail.kind != Tail::Nothing){
            m_events.emplace_back(Event{"", "", "", Json(), number});
        }
        return;
    }
    while (first_end < ends.size()){
        size_t last_end = first_end;
        while (last_end + 1 < ends.size() && fits(start, ends[last_end + 1])){
            last_end++;
        }
        const bool whole = last_end + 1 == ends.size();
        const int number = ground(way, start, ends[last_end], look_at(start), whole ? tail : Tail());
        for (size_t i = first_end; i <= last_end; i++){
            const size_t end = ends[i];
            const bool at_end = end == steps;
            const Dir look = at_end && facing != nullptr ? *facing : at_end ? way.dirs[steps - 1] : way.dirs[end];
            Json args = obj({{"fight_wild", false}, {"target", pose_json(way.maps[end], {tile_of(way.places[end])}, &look)}});
            const bool onto = at_end && tail.kind == Tail::Trigger;
            if (onto){
                args["variant"] = "trigger";
            }
            Event& event = add("route", onto ? "onto_the_scene" : "to_" + slug(box(way.maps[end]).name), way.at[end - 1], std::move(args));
            event.world = number;
        }
        if (whole && (tail.kind == Tail::Face || tail.kind == Tail::Door)){
            m_events.emplace_back(Event{"", "", "", Json(), number});
        }
        start = ends[last_end];
        first_end = last_end + 1;
    }
    m_pose.map = way.maps.back();
    m_pose.place = way.places.back();
    m_pose.facing = facing != nullptr ? *facing : way.dirs.back();
}


//  Texts, questions, battles and scenes, up to the next button.
size_t PlanWriter::content(size_t i, size_t last, const Pose& before){
    const std::vector<Happening>& all = m_world.happenings();
    const size_t first = i;
    std::vector<int> answers;
    bool text = false;
    bool more = false;
    bool fought = false;
    bool fame = false;
    size_t events = 0;
    auto choose = [&](){
        for (int answer : answers){
            add("choose", "choose", first, obj({{"index", answer}}));
            events++;
        }
        answers.clear();
    };
    for (; i < last && (i == first || m_extras.count(i) == 0); i++){
        const Happening& one = all[i];
        bool stop = false;
        switch (one.kind){
        case Happening::Message:
            text = true;
            break;
        case Happening::Question:
            text = true;
            answers.emplace_back(one.count);
            break;
        case Happening::Scene:
        case Happening::Badge:
        case Happening::Heal:
            break;
        case Happening::Fame:
            fame = true;
            break;
        case Happening::Carried:
        case Happening::Item:
            more = true;
            break;
        case Happening::MapChange:
            more = true;
            break;
        case Happening::Fight:{
            choose();
            const Battle& fight = m_world.battles()[static_cast<size_t>(one.who)];
            Json args = Json::object();
            std::string id = "fight_" + slug(fight.who);
            if (fight.trainer != 0){
                std::string foe = "trainer:" + std::to_string(fight.trainer);
                if (fight.second != 0 && fight.second != fight.trainer){
                    foe += "+" + std::to_string(fight.second);
                }
                args["foe"] = foe;
                const std::vector<Trainer>& trainers = m_decomp.trainers();
                if (fight.kind != "trainer" || trainers[static_cast<size_t>(fight.trainer)].double_battle){
                    args["variant"] = "doubles";
                }
                id = "fight_" + slug(foe.substr(8));
            }else if (fight.kind == "legendary"){
                args["foe"] = "legendary";
            }
            add("battle", id, i, std::move(args));
            events++;
            fought = true;
            text = more = false;
            break;
        }
        default:
            stop = true;
            break;
        }
        if (stop){
            break;
        }
    }
    const Pose& after = pose_at(i);
    if (fame && fought){
        //  The program watches the rest by itself (watch_hall_of_fame()).
        m_pose = after;
        return i;
    }
    const bool moved = after.map != before.map || tile_of(after.place) != tile_of(before.place) || after.facing != before.facing;
    const bool all_yes = std::all_of(answers.begin(), answers.end(), [](int answer){ return answer == 0; });
    const bool all_no = std::all_of(answers.begin(), answers.end(), [](int answer){ return answer == 1; });
    if (!answers.empty() || more || (fought ? moved && after.map != before.map : text)){
        const bool ask = !answers.empty();
        if (ask && !all_yes && !all_no){
            choose();
        }
        add("scene", "scene", first, ask && all_yes ? obj({{"variant", "a"}}) : Json::object());
        events++;
    }
    if (moved && events == 0){
        add("scene", "scene", first, Json::object());
        events++;
    }
    if (moved){
        set_pose_after(m_events.back(), after);
    }
    m_pose = after;
    return i;
}


//  A visit to the nurse that is nothing else is one event: heal.
size_t PlanWriter::visit(size_t i, size_t last){
    const std::vector<Happening>& all = m_world.happenings();
    const int town = m_pose.map;
    if (i + 1 >= last || all[i + 1].kind != Happening::MapChange){
        return 0;
    }
    const std::string& name = m_decomp.map(all[i + 1].map).name;
    if (name.find("POKECENTER_1F") == std::string::npos){
        return 0;
    }
    int presses = 0;
    bool healed = false;
    for (size_t c = i + 1; c < last; c++){
        if (m_extras.count(c) != 0){
            return 0;
        }
        switch (all[c].kind){
        case Happening::Press:
            presses++;
            break;
        case Happening::Heal:
            healed = true;
            break;
        case Happening::Fight: case Happening::Item: case Happening::Badge: case Happening::Scene:
        case Happening::Trigger: case Happening::Fly:
            return 0;
        case Happening::Warp:{
            if (!healed || presses != 1 || c + 1 >= last || all[c + 1].map != town){
                return 0;
            }
            size_t end = c + 2;
            if (end < last && all[end].kind == Happening::Carried){
                end++;
            }
            return end;
        }
        default:
            break;
        }
    }
    return 0;
}

//  Through a door, over the steps of a cave: the warp itself, the map after it
//  and the step out of the door.
size_t PlanWriter::through_warp(size_t i, size_t last){
    const std::vector<Happening>& all = m_world.happenings();
    size_t end = i + 1;
    while (end < last && (all[end].kind == Happening::MapChange || all[end].kind == Happening::Carried)){
        end++;
        if (all[end - 1].kind == Happening::Carried){
            break;
        }
    }
    return end;
}


//  Where that leads. A Gym sets its floors only after it.
Place PlanWriter::place_behind(size_t end) const{
    const Happening& warp = m_world.happenings()[end - 1];
    const Pose& next = pose_at(end);
    Place ret = warp.place;
    if (next.map == warp.map){
        ret.parts = next.place.parts;
    }
    return ret;
}


//  Whether the console shows the name of the place on the way from one map to the other.
bool PlanWriter::names_itself(int from, int to) const{
    const auto inside = [&](int map){ return map_kind(m_decomp.map(map)) == std::string("building"); };
    return !inside(to) && (inside(from) || place_text(from) != place_text(to));
}

//  The steps back through the door that the player came through toward `dir` from
//  `before`, one of them mostly: the program takes them when it has not seen the door go
//  by. From there, a step away from the door and back leads through it again. Empty: there
//  is no such way.
std::vector<Dir> PlanWriter::way_back(const Pose& there, size_t end, const Pose& before, Dir dir) const{
    //  Did these steps lead through one door, to `goal`, and nowhere else?
    const auto leads = [](World& world, const std::vector<Dir>& steps, const Pose& goal){
        const size_t first = world.happenings().size();
        for (size_t i = 0; i < steps.size(); i++){
            world.press(steps[i]);
            size_t warps = 0;
            for (size_t c = first; c < world.happenings().size(); c++){
                const Happening::Kind kind = world.happenings()[c].kind;
                if (kind != Happening::Walk && kind != Happening::Warp && kind != Happening::MapChange && kind != Happening::Carried){
                    return false;
                }
                warps += kind == Happening::Warp;
            }
            if (warps != 0){
                const int away = std::abs(world.place().x - goal.place.x) + std::abs(world.place().z - goal.place.z);
                return warps == 1 && i + 1 == steps.size() && world.map().id == goal.map && away <= 2;
            }
        }
        return false;
    };
    static const std::vector<std::vector<Dir>> WAYS = []{
        std::vector<std::vector<Dir>> ret;
        const Dir all[] = {Dir::North, Dir::South, Dir::West, Dir::East};
        for (Dir one : all){
            ret.push_back({one});
        }
        for (Dir one : all){
            ret.push_back({one, opposite(one)});
        }
        return ret;
    }();
    std::vector<std::vector<Dir>> ways{{opposite(dir)}, {dir, opposite(dir)}};
    ways.insert(ways.end(), WAYS.begin(), WAYS.end());
    for (const std::vector<Dir>& way : ways){
        try{
            World world = snapshot_after(end - 1, there.map).world;
            world.watch(nullptr);
            if (!same_place(world.place(), there.place)){
                world.warp_to(there.map, there.place.x, there.place.z, there.facing);
            }
            if (!leads(world, way, before)){
                continue;
            }
            //  And once more through the door.
            for (size_t steps = 1; steps <= 3; steps++){
                World again = world;
                std::vector<Dir> on(steps, dir);
                on.insert(on.begin(), opposite(dir));
                if (leads(again, on, there)){
                    return way;
                }
            }
        }catch (const WorldError&){
            //  Not on that map yet, or a scene that does not go on from there.
        }
    }
    return {};
}


//  The plan before the first one that is written may leave the player a tile
//  from where the World is. Returns whether it does.
bool PlanWriter::after_the_last_plan(){
    std::string last;
    for (const Checkpoint& point : m_story.checkpoints()){
        if (point.id < m_from){
            last = point.id;
        }
    }
    const std::string text = last.empty() ? "" : read_text(m_folder + "/StoryData/bdsp-" + last + ".plan.json");
    if (text.empty()){
        return false;
    }
    const Json plan = Json::parse(text);
    const Json* end = nullptr;
    const std::vector<Json>& events = plan.get("checkpoint")->get("events")->items();
    for (const Json& event : events){
        const Json* args = event.get("args");
        const Json* pose = args == nullptr ? nullptr : args->get("pose_after");
        end = pose != nullptr ? pose : end;
    }
    if (end == nullptr || end->get("map")->as_string() != box(m_pose.map).name || end->get("tiles")->size() != 1){
        throw WorldError(m_from + " does not start where " + last + " ends");
    }
    const std::vector<Json>& tile = end->get("tiles")->items().front().items();
    const Tile there{box(m_pose.map).x + static_cast<int>(tile[0].as_int()), box(m_pose.map).z + static_cast<int>(tile[1].as_int())};
    if (there == tile_of(m_pose.place)){
        return false;
    }
    m_pose.place.x = there.first;
    m_pose.place.z = there.second;
    return true;
}

void PlanWriter::checkpoint(const Checkpoint& point){
    const std::vector<Happening>& all = m_world.happenings();
    m_point = &point;
    m_events.clear();
    const size_t last = point.steps.back().last;
    size_t i = point.steps.front().first;
    m_pose = pose_at(i);

    //  The ground of the action after a walk is left at the end of m_events.
    auto take_ground = [&]() -> int{
        if (!m_events.empty() && m_events.back().action.empty()){
            const int ret = m_events.back().world;
            m_events.pop_back();
            return ret;
        }
        return -1;
    };
    auto stand = [&](size_t at, const Dir* facing, const Tail& tail){
        Way way;
        way.places.emplace_back(m_pose.place);
        way.maps.emplace_back(m_pose.map);
        walk(way, facing, tail, at);
        return take_ground();
    };

    bool rode = false;
    if (m_first_checkpoint){
        rode = after_the_last_plan();
        m_first_checkpoint = false;
    }
    m_start = m_pose;
    while (i < last){
        auto extra = m_extras.find(i);
        if (extra != m_extras.end() && extra->second.action == "train"){
            Tail tail;
            tail.kind = Tail::Face;
            tail.dir = m_pose.facing;
            const int number = stand(i, nullptr, tail);
            Event& event = add("train", "train", i == 0 ? 0 : i - 1, extra->second.args);
            event.world = number;
            m_extras.erase(extra);
            continue;
        }

        size_t next = i;
        Way way = take_way(next, last);
        if (rode){
            from_here(way, i);
            rode = false;
        }
        const Happening* then = next < last && m_extras.count(next) == 0 ? &all[next] : nullptr;
        if (next < last && m_extras.count(next) != 0 && m_extras[next].action == "buy"){
            then = &all[next];
        }
        Tail tail;
        const Dir* facing = nullptr;
        Dir dir = way.dirs.empty() ? m_pose.facing : way.dirs.back();

        if (then == nullptr){
            if (way.dirs.empty() && next == i){
                throw WorldError(point.id + ": stuck at happening " + std::to_string(i));
            }
            walk(way, facing, tail, next);
            i = next;
            continue;
        }

        //  The last step of the way is the one that sets it off.
        auto take_back = [&](){
            dir = way.dirs.back();
            way.places.pop_back();
            way.maps.pop_back();
            way.dirs.pop_back();
            way.at.pop_back();
        };
        if (then->kind == Happening::Warp && snapshot_at(next, m_pose.map).world.cycling_road()){
            i = ride(next, last);
            rode = true;
            continue;
        }
        switch (then->kind){
        case Happening::Warp:{
            const Tile warp = tile_of(way.places.back());
            const int tile = m_decomp.map(way.maps.back()).id >= 0 ? snapshot_at(next, way.maps.back()).world.behaviour(warp.first, warp.second) : 0;
            if (then->count == 0){
                take_back();
            }else{
                dir = then->dir;
                //  A mat or a stair: from the tile before it, as a door.
                if (Tiles::warps_towards(tile, dir)){
                    if (!way.dirs.empty() && way.dirs.back() == dir){
                        take_back();
                    }else{
                        if (!before_the_mat(way, dir, next)){
                            m_out << point.id << ": from the mat itself, " << m_decomp.map(way.maps.back()).name << " (" << warp.first << ", " << warp.second << ")\n";
                        }
                    }
                }
            }
            tail.kind = Tail::Door;
            tail.dir = dir;
            facing = &dir;
            walk(way, facing, tail, next);
            const int number = take_ground();
            if (const size_t healed = visit(next, last)){
                Event& event = add("heal", "heal", next, Json::object());
                event.world = number;
                set_pose_after(event, pose_at(healed));
                i = healed;
                break;
            }
            const size_t end = through_warp(next, last);
            const Pose before = m_pose;
            Event& event = add("step", "into_" + slug(box(all[next + 1].map).name), next, obj({{"direction", facing_name(dir)}}));
            event.world = number;
            Pose there = pose_at(end);
            //  A scene may start right there: where the warp itself leads.
            there.place = place_behind(end);
            there.map = all[end - 1].map;
            there.facing = all[end - 1].dir;
            if (!names_itself(before.map, there.map)){
                const std::vector<Dir> back = way_back(there, end, before, dir);
                if (back != std::vector<Dir>{opposite(dir)}){
                    Json list = arr();
                    for (Dir step : back){
                        list.push_back(facing_name(step));
                    }
                    event.args["back"] = list;
                }
            }
            set_pose_after(event, there);
            i = end;
            break;
        }
        case Happening::Walk:{
            //  A slide.
            dir = then->dir;
            tail.kind = Tail::Face;
            tail.dir = dir;
            tail.thing = "slide";
            facing = &dir;
            walk(way, facing, tail, next);
            const int number = take_ground();
            Event& event = add("slide", "slide_" + std::string(facing_name(dir)), next, obj({{"direction", facing_name(dir)}}));
            event.world = number;
            Pose there = m_pose;
            there.place = then->place;
            there.map = then->map;
            there.facing = dir;
            set_pose_after(event, there);
            i = next + 1;
            break;
        }
        case Happening::Trigger:{
            if (changes_parts(next)){
                take_back();
                tail.kind = Tail::Face;
                tail.dir = dir;
                tail.thing = "slide";
                facing = &dir;
                walk(way, facing, tail, next);
                const int number = take_ground();
                Event& event = add("slide", "press_the_floor", next, obj({{"direction", facing_name(dir)}}));
                event.world = number;
                set_pose_after(event, pose_at(next + 1));
                i = next + 1;
                break;
            }
            tail.kind = Tail::Trigger;
            tail.script = then->value;
            walk(way, facing, tail, next);
            i = content(next + 1, last, m_pose);
            break;
        }
        case Happening::Push:{
            const Happening* before = next == 0 ? nullptr : &all[next - 1];
            const Pose after = pose_at(next + 1);
            const bool same_tile = tile_of(after.place) == tile_of(before == nullptr ? after.place : before->place);
            if (before != nullptr && !way.dirs.empty() && before->kind == Happening::Walk && after.place.parts != before->place.parts && way.places.back().parts == before->place.parts && m_decomp.map(after.map).name == "CANALAVE_CITY_GYM"){
                //  Onto a floor that goes at once.
                take_back();
                tail.kind = Tail::Face;
                tail.dir = dir;
                tail.thing = "slide";
                facing = &dir;
                walk(way, facing, tail, next);
                const int number = take_ground();
                Event& event = add("slide", "ride_the_floor", next, obj({{"direction", facing_name(dir)}}));
                event.world = number;
                set_pose_after(event, after);
                i = next + 1;
                break;
            }
            dir = then->dir;
            tail.kind = Tail::Face;
            tail.dir = dir;
            tail.thing = "push";
            facing = &dir;
            walk(way, facing, tail, next);
            const int number = take_ground();
            int tiles = 1;
            size_t end = next + 1;
            Pose there = after;
            there.facing = dir;
            if (same_tile){
                //  A boulder: it goes, and we go after it.
                while (true){
                    if (end < last && all[end].kind == Happening::Walk && all[end].dir == dir && all[end].count == 1){
                        there.place = all[end].place;
                        end++;
                    }else{
                        //  The World stays behind it; the program goes along.
                        there.place = after.place;
                        there.place.x = all[end - 1].place.x + DIR_DX[static_cast<int>(dir)];
                        there.place.z = all[end - 1].place.z + DIR_DZ[static_cast<int>(dir)];
                        break;
                    }
                    if (end < last && all[end].kind == Happening::Push && all[end].dir == dir){
                        tiles++;
                        end++;
                    }else{
                        break;
                    }
                }
            }
            Event& event = add("push", "push_" + std::string(facing_name(dir)), next, obj({{"direction", facing_name(dir)}, {"tiles", tiles}}));
            event.world = number;
            set_pose_after(event, there);
            i = end;
            break;
        }
        case Happening::Press:{
            dir = then->dir;
            facing = &dir;
            tail.kind = Tail::Face;
            tail.dir = dir;
            const char* move = field_move_of(then->value);
            if (move != nullptr){
                tail.thing = move;
            }
            auto buys = m_extras.find(next);
            walk(way, facing, tail, next);
            const int number = take_ground();
            if (buys != m_extras.end()){
                Event& event = add("buy", "buy", next, buys->second.args);
                event.world = number;
                m_extras.erase(buys);
                i = next + 1;
                while (i < last && (all[i].kind == Happening::Message || all[i].kind == Happening::Question)){
                    i++;
                }
                m_pose = pose_at(i);
                break;
            }
            if (move != nullptr){
                Event& event = add("field_move", move, next, obj({{"move", move}, {"direction", facing_name(dir)}}));
                event.world = number;
                size_t end = next + 1;
                while (end < last && (all[end].kind == Happening::Message || all[end].kind == Happening::Question || all[end].kind == Happening::Carried)){
                    end++;
                }
                Pose there = pose_at(end);
                there.facing = dir;
                set_pose_after(event, there);
                i = end;
                break;
            }
            const std::string who = then->who >= 0 ? object_name(then->map, then->who) : "the_thing";
            Event& event = add("talk", "talk_to_" + who, next, Json::object());
            event.world = number;
            i = content(next + 1, last, m_pose);
            break;
        }
        case Happening::Fly:{
            walk(way, facing, tail, next);
            Event& event = add("fly", "fly_to_" + slug(box(then->value).name), next, obj({{"to", box(then->value).name}}));
            const size_t end = through_warp(next, last);
            Pose there = pose_at(end);
            there.place = place_behind(end);
            there.map = all[end - 1].map;
            there.facing = all[end - 1].dir;
            set_pose_after(event, there);
            i = end;
            break;
        }
        default:
            //  A scene by itself.
            if (!way.dirs.empty()){
                tail.kind = Tail::Trigger;
            }
            walk(way, facing, tail, next);
            i = content(next, last, m_pose);
            if (i == next){
                throw WorldError(point.id + ": what is happening " + std::to_string(i) + " (kind " + std::to_string(static_cast<int>(all[i].kind)) + ")?");
            }
            break;
        }
    }
}


//  The ground.

//  The ground of the way from place `first` to place `last`, and of what is
//  done at its end; its number in the index.
int PlanWriter::ground(const Way& way, size_t first, size_t last, size_t at, const Tail& tail){
    using Press = World::Around::Press;
    std::vector<int> maps;
    for (size_t i = first; i <= last; i++){
        if (std::find(maps.begin(), maps.end(), way.maps[i]) == maps.end()){
            maps.emplace_back(way.maps[i]);
        }
    }
    const Matrix& matrix = m_decomp.matrix(m_decomp.map(maps[0]).matrix);

    auto stroller = [this](const Object& object){ return strolls(object); };
    std::map<int, const World*> worlds;
    std::map<int, std::unique_ptr<World::Around>> arounds;
    for (int map : maps){
        //  As the map is when the player comes there.
        size_t enters = first;
        while (way.maps[enters] != map){
            enters++;
        }
        const World& world = (enters == first ? snapshot_at(at, map) : snapshot_after(way.at[enters - 1], map)).world;
        worlds[map] = &world;
        arounds[map] = std::make_unique<World::Around>(world, stroller);
    }
    auto map_at = [&](const Tile& tile){
        const int header = worlds[maps[0]]->header_at(tile.first, tile.second);
        for (int map : maps){
            if (header == map && base_glyph(map, tile) != ' '){
                return map;
            }
        }
        return -1;
    };

    //  The part of the maps around the way.
    //  Right after a ride the player may stand behind any door of that row.
    std::vector<Place> walked(way.places.begin() + static_cast<std::ptrdiff_t>(first), way.places.begin() + static_cast<std::ptrdiff_t>(last + 1));
    walked.insert(walked.end(), m_arrivals.begin(), m_arrivals.end());
    m_arrivals.clear();
    int left = walked[0].x, right = left;
    int top = walked[0].z, bottom = top;
    for (const Place& place : walked){
        left = std::min(left, place.x);
        right = std::max(right, place.x);
        top = std::min(top, place.z);
        bottom = std::max(bottom, place.z);
    }
    left -= MARGIN;
    right += MARGIN;
    top -= MARGIN;
    bottom += MARGIN;
    if (!matrix.has_headers){
        const MapBox& whole = box(maps[0]);
        left = std::max(left, whole.x);
        top = std::max(top, whole.z);
        right = std::min(right, whole.x + whole.width - 1);
        bottom = std::min(bottom, whole.z + whole.length - 1);
    }
    auto inside = [&](const Tile& tile){
        return tile.first >= left && tile.first <= right && tile.second >= top && tile.second <= bottom && map_at(tile) >= 0;
    };

    //  Everywhere the player can stand, starting from the way: one place a tile.
    std::map<Tile, Place> places;
    std::set<Tile> on_way;
    std::set<Tile> holes;               //  Where the program must not come
    std::deque<Tile> open;
    for (const Place& place : walked){
        const Tile tile = tile_of(place);
        if (map_at(tile) < 0){
            trouble("the way leaves the maps at (" + std::to_string(tile.first) + ", " + std::to_string(tile.second) + ")");
            continue;
        }
        places.emplace(tile, place);
        on_way.insert(tile);
        open.emplace_back(tile);
    }
    const Tile end = tile_of(way.places[last]);
    const Tile ahead = beside(end, tail.dir);
    if (tail.kind == Tail::Trigger){
        //  It ends there.
        open.erase(std::remove(open.begin(), open.end(), end), open.end());
    }
    auto press = [&](const Tile& tile, Dir dir){
        const int map = map_at(tile);
        return arounds[map]->press(places.at(tile), dir);
    };
    auto plain = [&](const Press& made, const Place& from){
        return made.to.parts == from.parts && ((made.kind == Press::Walk && made.length == 1) || (made.kind == Press::Jump && made.length == 2));
    };
    while (!open.empty()){
        const Tile tile = open.front();
        open.pop_front();
        for (int d = 0; d < 4; d++){
            const Press made = press(tile, static_cast<Dir>(d));
            if (made.kind == Press::None || made.kind == Press::Talk || !plain(made, places.at(tile))){
                continue;
            }
            const Tile to = tile_of(made.to);
            if (!inside(to) || places.count(to) != 0){
                continue;
            }
            const World::Around& around = *arounds[map_at(to)];
            if (around.trigger_at(to.first, to.second) || around.warp_at(to.first, to.second) || (tail.kind != Tail::Nothing && to == ahead)){
                continue;
            }
            places.emplace(to, made.to);
            open.emplace_back(to);
        }
    }

    //  Who stands there.
    struct Person{
        std::string name;
        Tile tile;
        bool strolls = false;
        std::array<int, 4> box = {};
        bool thing = false;
        std::string gfx;
    };
    std::map<Tile, Person> people;
    std::vector<Person> strollers;
    std::map<std::string, std::set<Tile>> things;
    for (int map : maps){
        for (const Object& object : worlds[map]->objects()){
            const Tile tile{object.x, object.z};
            if (object.follows() || !inside(tile) || map_at(tile) != map){
                continue;
            }
            Person add;
            add.tile = tile;
            add.gfx = m_decomp.names().gfx_name(object.event.gfx);
            add.name = object_name(map, object.event.id);
            add.strolls = strolls(object);
            if (add.strolls){
                add.box = stroll_box(map, object);
                strollers.emplace_back(add);
                continue;
            }
            if (places.count(tile) != 0){
                continue;       //  On another floor
            }
            static const std::set<std::string> THINGS{
                "CUT_TREE", "ROCK_SMASH", "STRENGTH_BOULDER", "BERRY_SOIL", "VENT", "POKEBALL", "MAILBOX",
            };
            add.thing = THINGS.count(add.gfx) != 0 || add.gfx.find("SIGN") != std::string::npos;
            if (add.gfx == "CUT_TREE"){
                things["cut"].insert(tile);
            }else if (add.gfx == "ROCK_SMASH"){
                things["rock_smash"].insert(tile);
            }else if (add.gfx == "STRENGTH_BOULDER"){
                things["strength"].insert(tile);
            }
            people.emplace(tile, add);
        }
    }

    //  What each tile is to the program.
    std::map<Tile, char> glyphs;
    auto make_glyphs = [&](){
        glyphs.clear();
        for (int z = top; z <= bottom; z++){
            for (int x = left; x <= right; x++){
                const Tile tile{x, z};
                const int map = map_at(tile);
                if (map < 0){
                    continue;
                }
                char glyph = base_glyph(map, tile);
                const World::Around& around = *arounds[map];
                auto person = people.find(tile);
                if (holes.count(tile) != 0){
                    glyph = ' ';
                }else if (places.count(tile) != 0){
                    glyph = glyph == '~' || Tiles::is_grass(worlds[map]->behaviour(x, z)) ? '~' : '.';
                }else if (around.warp_at(x, z)){
                    glyph = 'D';
                }else if (person != people.end() && person->second.thing){
                    glyph = person->second.gfx.find("SIGN") != std::string::npos || person->second.gfx == "POKEBALL" || person->second.gfx == "MAILBOX" ? 'S' : '#';
                }else if (around.trigger_at(x, z)){
                    glyph = ' ';
                }
                glyphs[tile] = glyph;
            }
        }
        if (tail.kind == Tail::Door && glyphs.count(ahead) != 0){
            glyphs[ahead] = 'D';
        }
        if (tail.kind == Tail::Face && glyphs.count(ahead) != 0){
            if (tail.thing == "slide" || tail.thing == "push"){
                if (people.count(ahead) == 0 && on_way.count(ahead) == 0){
                    glyphs[ahead] = ' ';
                }
            }else if (tail.thing.empty() && people.count(ahead) == 0 && places.count(ahead) == 0){
                glyphs[ahead] = 'S';
            }
        }
        //  Who came in over a mat goes out again by pressing on against the wall.
        for (const Tile& tile : on_way){
            const int map = map_at(tile);
            if (!arounds[map]->warp_at(tile.first, tile.second)){
                continue;
            }
            for (int d = 0; d < 4; d++){
                if (Tiles::warps_towards(worlds[map]->behaviour(tile.first, tile.second), static_cast<Dir>(d))){
                    const Tile out = beside(tile, static_cast<Dir>(d));
                    if (glyphs.count(out) != 0 && places.count(out) == 0 && (tail.kind != Tail::Door || out != ahead)){
                        glyphs[out] = ' ';
                    }
                }
            }
        }
    };

    //  The program's own rule for a step (step() in PokemonBDSP_AutoStoryWorld.cpp).
    std::set<std::pair<Tile, int>> closed;
    std::set<std::pair<Tile, int>> pits;
    auto glyph_at = [&](const Tile& tile){
        auto found = glyphs.find(tile);
        return found == glyphs.end() ? ' ' : found->second;
    };
    auto standable = [&](const Tile& tile){
        const char glyph = glyph_at(tile);
        auto person = people.find(tile);
        return (glyph == '.' || glyph == '~') && (person == people.end() || person->second.thing);
    };
    auto program_step = [&](const Tile& tile, int d, Tile& to){
        if (closed.count({tile, d}) != 0 || pits.count({tile, d}) != 0){
            return false;
        }
        to = beside(tile, static_cast<Dir>(d));
        if (standable(to)){
            return true;
        }
        if (glyph_at(to) != "^v<>"[d] || people.count(to) != 0){
            return false;
        }
        to = beside(to, static_cast<Dir>(d));
        return standable(to);
    };

    //  Until both agree on every step from every tile.
    for (int round = 0;; round++){
        make_glyphs();
        closed.clear();
        pits.clear();
        bool changed = false;
        for (const auto& item : places){
            const Tile& tile = item.first;
            if (holes.count(tile) != 0 || (tail.kind == Tail::Trigger && tile == end)){
                continue;
            }
            for (int d = 0; d < 4; d++){
                const Dir dir = static_cast<Dir>(d);
                Tile theirs;
                const bool goes = program_step(tile, d, theirs);
                const Press made = press(tile, dir);
                const Tile next = beside(tile, dir);
                if (made.kind == Press::None || made.kind == Press::Talk){
                    if (goes){
                        closed.insert({tile, d});
                    }
                    continue;
                }
                const Tile to = tile_of(made.to);
                auto known = places.find(to);
                const bool agreed = plain(made, item.second) && known != places.end() && same_place(known->second, made.to) && holes.count(to) == 0;
                if (agreed){
                    if (!goes || theirs != to){
                        if (inside(next)){
                            trouble(
                                "the program cannot step " + std::string(dir_name(dir)) + " from (" + std::to_string(tile.first) + ", "
                                + std::to_string(tile.second) + ") on " + m_decomp.map(map_at(tile)).name
                            );
                        }
                    }
                    continue;
                }
                if (!goes){
                    //  A way that the program does not take. It must not lean on it as on a wall.
                    if (glyph_at(next) != ' ' && glyph_at(next) != 'D' && inside(next) && holes.insert(next).second){
                        if (places.count(next) != 0){
                            holes.erase(next);
                        }else{
                            changed = true;
                        }
                    }
                    continue;
                }
                //  The program would come to another floor than the World.
                if (on_way.count(theirs) == 0){
                    holes.insert(theirs);
                    changed = true;
                }else if (on_way.count(tile) == 0){
                    holes.insert(tile);
                    changed = true;
                }else{
                    //  Onto a lift or the ice again: not that way.
                    pits.insert({tile, d});
                }
            }
        }
        if (!changed){
            break;
        }
        if (round > 400){
            trouble("the ground does not settle");
            break;
        }
    }

    //  Written down.
    Json names = arr();
    for (int map : maps){
        names.push_back(box(map).name);
    }
    Json edits = arr();
    for (int z = top; z <= bottom; z++){
        for (int x = left; x <= right;){
            const Tile tile{x, z};
            const int map = map_at(tile);
            if (map < 0 || glyphs[tile] == base_glyph(map, tile)){
                x++;
                continue;
            }
            std::string row;
            const int start = x;
            for (; x <= right; x++){
                const int there = map_at({x, z});
                if (there < 0 || glyphs[{x, z}] == base_glyph(there, {x, z})){
                    break;
                }
                row += glyphs[{x, z}];
            }
            edits.push_back(Json{start, z, row});
        }
    }
    auto sides = [](const std::set<std::pair<Tile, int>>& edges){
        std::map<Tile, std::string> dirs;
        for (const auto& one : edges){
            dirs[one.first] += "NSWE"[one.second];
        }
        Json list = arr();
        for (const auto& one : dirs){
            list.push_back(Json{one.first.first, one.first.second, one.second});
        }
        return list;
    };
    Json folk = arr();
    for (const auto& one : people){
        if (!one.second.thing){
            folk.push_back(Json{one.second.name, one.first.first, one.first.second});
        }
    }
    for (const Person& one : strollers){
        folk.push_back(Json{one.name, one.tile.first, one.tile.second, one.box[0], one.box[1], one.box[2], one.box[3]});
    }
    Json trainers = arr();
    for (int map : maps){
        for (const World::Watcher& watcher : worlds[map]->watchers()){
            const bool sees = std::any_of(watcher.sees.begin(), watcher.sees.end(), [&](const Tile& tile){ return places.count(tile) != 0; });
            if (!inside({watcher.x, watcher.z}) || !sees){
                continue;
            }
            std::string dirs;
            for (Dir look : watcher.looks){
                dirs += "NSWE"[static_cast<int>(look)];
            }
            Json one = Json{watcher.trainer, watcher.x, watcher.z, dirs, watcher.range};
            one.push_back(way.fought.count(watcher.trainer) != 0);
            one.push_back(m_decomp.trainers()[static_cast<size_t>(watcher.trainer)].double_battle);
            trainers.push_back(one);
        }
    }

    Json ret = obj({{"maps", names}, {"window", Json{left, top, right, bottom}}});
    auto put = [&](const char* key, const Json& value){
        if (value.size() != 0){
            ret[key] = value;
        }
    };
    put("tiles", edits);
    put("closed", sides(closed));
    put("pits", sides(pits));
    put("people", folk);
    put("trainers", trainers);
    for (const auto& kind : things){
        Json list = arr();
        for (const Tile& tile : kind.second){
            list.push_back(Json{tile.first, tile.second});
        }
        ret[kind.first] = list;
    }
    if (places.at(end).surf){
        ret["surfing"] = true;
    }
    if (tail.kind == Tail::Trigger){
        ret["scene"] = Json{end.first, end.second, tail.script};
    }

    const std::string text = ret.dump_ordered();
    auto found = m_world_numbers.find(text);
    if (found != m_world_numbers.end()){
        return found->second;
    }
    const int number = static_cast<int>(m_worlds.size());
    m_worlds.emplace_back(std::move(ret));
    m_world_numbers[text] = number;
    return number;
}


//  The files.

std::string PlanWriter::plan_text(const Checkpoint& point){
    Json events = arr();
    for (const Event& event : m_events){
        Json one = obj({{"id", event.id}, {"action", event.action}, {"why", event.why}});
        if (event.args.size() != 0){
            one["args"] = event.args;
        }
        events.push_back(one);
    }
    Json plan = obj({
        {"format", "pokesim-authored-checkpoint/1"},
        {"game", "bdsp"},
        {"checkpoint", obj({
            {"id", point.id},
            {"title", point.title},
            {"start", pose_json(m_start)},
            {"events", events},
            {"metadata", obj({{"phase", "testing"}})},
        })},
        {"execution", obj({{"on_failure", "reload_and_retry"}, {"saves_in", place_text(point.start.map)}})},
    });
    std::string ret;
    plan.dump_indented(ret, 2);
    return ret + "\n";
}

std::string PlanWriter::index_text(){
    std::set<std::string> used;
    for (const Json& world : m_worlds){
        for (const Json& name : world.get("maps")->items()){
            used.insert(name.as_string());
        }
    }
    std::map<std::string, Json> maps;
    for (int map : m_maps){
        const MapHeader& header = m_decomp.map(map);
        const MapBox& here = box(map);
        Json one = obj({
            {"diamond", header.name},
            {"place", place_text(map)},
            {"origin", Json{here.x, here.z}},
            {"kind", map_kind(header)},
        });
        //  A map that is no rectangle: the cells in it that are another's.
        const Matrix& matrix = m_decomp.matrix(header.matrix);
        if (matrix.has_headers){
            Json others = arr();
            for (int z = here.z / CELL_TILES; z * CELL_TILES < here.z + here.length; z++){
                for (int x = here.x / CELL_TILES; x * CELL_TILES < here.x + here.width; x++){
                    if (matrix.header_at(x, z) != map){
                        others.push_back(Json{x * CELL_TILES, z * CELL_TILES});
                    }
                }
            }
            if (others.size() != 0){
                one["other_cells"] = others;
            }
        }
        maps[here.name] = one;
    }
    std::string ret = "{\n  \"format\": \"aiplaysall-sinnoh-index/1\",\n  \"maps\": {\n";
    size_t number = 0;
    for (const auto& map : maps){
        ret += "    \"" + map.first + "\": " + map.second.dump_ordered() + (++number < maps.size() ? ",\n" : "\n");
    }
    ret += "  },\n  \"rows\": {\n";
    number = 0;
    for (const auto& row : m_rows){
        Json list = arr();
        for (int world : row.second){
            list.push_back(world);
        }
        ret += "    \"" + row.first + "\": " + list.dump_ordered() + (++number < m_rows.size() ? ",\n" : "\n");
    }
    ret += "  },\n  \"grounds\": [\n";
    for (size_t i = 0; i < m_worlds.size(); i++){
        ret += "    " + m_worlds[i].dump_ordered() + (i + 1 < m_worlds.size() ? ",\n" : "\n");
    }
    return ret + "  ]\n}\n";
}

bool PlanWriter::write(){
    //  Where the story ends.
    m_poses.emplace_back(Pose{m_world.happenings().size(), m_world.map().id, m_world.place(), m_world.facing()});
    std::filesystem::create_directories(m_folder + "/StoryData");
    std::filesystem::create_directories(m_folder + "/MapData");
    std::filesystem::create_directories(m_folder + "/SinnohIndex");
    size_t plans = 0;
    size_t events = 0;
    for (const Checkpoint& point : m_story.checkpoints()){
        if (point.id < m_from){
            continue;
        }
        checkpoint(point);
        std::vector<int> grounds;
        for (const Event& event : m_events){
            grounds.emplace_back(event.world);
        }
        m_rows.emplace_back(point.id, std::move(grounds));
        write_text(m_folder + "/StoryData/bdsp-" + point.id + ".plan.json", plan_text(point));
        plans++;
        events += m_events.size();
    }
    m_point = nullptr;
    size_t maps = 0;
    for (int map : m_maps){
        if (!known_map(m_decomp, map)){
            write_text(m_folder + "/MapData/" + box(map).name + ".json", runtime_map_text(runtime_map(m_decomp, map)));
            maps++;
        }
    }
    write_text(m_folder + "/SinnohIndex/sinnoh.json", index_text());
    m_out << m_folder << ": " << plans << " plans with " << events << " events, " << maps << " maps, " << m_worlds.size() << " grounds\n";
    return m_troubles == 0;
}

}


bool write_plans(const Decomp& decomp, int starter, const std::string& folder, const std::string& from, std::ostream& out){
    World world(decomp);
    world.set_starter(starter);
    std::ostringstream report;
    Story story(world, report);
    PlanWriter writer(decomp, story, folder, from, out);
    if (!play_story(story, "", report)){
        out << report.str();
        return false;
    }
    return writer.write();
}


}
}
