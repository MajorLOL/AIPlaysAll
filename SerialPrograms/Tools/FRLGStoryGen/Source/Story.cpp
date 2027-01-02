/*  FRLG Story Generator: the story builder (legs, routes, battles on the way)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <optional>
#include <regex>
#include "Story.h"
#include "StoryUtil.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{

using namespace StoryUtil;


const char* run_kind_name(RunKind kind){
    switch (kind){
    case RunKind::WALK:             return "WALK";
    case RunKind::CHECKED:          return "CHECKED";
    case RunKind::CHECKED_TRAINER:  return "CHECKED_TRAINER";
    case RunKind::JUMP:             return "JUMP";
    case RunKind::SPIN:             return "SPIN";
    case RunKind::SURF:             return "SURF";
    case RunKind::SURF_CHECKED:     return "SURF_CHECKED";
    case RunKind::DISMOUNT:         return "DISMOUNT";
    case RunKind::SURF_BUMP:        return "SURF_BUMP";
    case RunKind::APPROACH:         return "APPROACH";
    default:                        return "BACK";
    }
}

std::string pos_repr(const Pos& p){
    return "('" + p.map + "', " + std::to_string(p.x) + ", " + std::to_string(p.y) + ", "
        + (p.f == NO_DIR ? std::string("None") : "'" + std::string(dir_name(p.f)) + "'") + ")";
}

Json Leg::to_json() const{
    Json r = Json::array();
    for (const StoryRunData& x : runs){
        r.push_back({Json(dir_name(x.dir)), Json(x.count), Json(run_kind_name(x.kind))});
    }
    Json w = Json::array();
    for (bool b : wall_end){
        w.push_back(Json(b));
    }
    Json s = Json::array();
    for (uint64_t b : slow){
        s.push_back(Json((int64_t)b));
    }
    return obj({
        {"id", id}, {"name", name}, {"start", pos_json(start)}, {"runs", r},
        {"push", dir_json(push)}, {"face", dir_json(face)}, {"end", end},
        {"dark", dark}, {"dest_dark", dest_dark},
        {"preview", preview.empty() ? Json(nullptr) : Json(preview)},
        {"start_facing", dir_json(start_facing)},
        {"warp_to", warp_to.empty() ? Json(nullptr) : Json(warp_to)},
        {"encounter_steps", encounter_steps}, {"trainer_steps", trainer_steps},
        {"run", run}, {"wall_end", w}, {"slow", s},
    });
}


namespace{

//  The edges of a route that are a step for the game's count of the REPEL.
bool repel_step_kind(EdgeKind k){
    switch (k){
    case EdgeKind::WALK: case EdgeKind::SURF: case EdgeKind::JUMP: case EdgeKind::CUT:
    case EdgeKind::SMASH: case EdgeKind::ITEM: case EdgeKind::DOOR:
        return true;
    default:
        return false;
    }
}
//  What takes the player on when a direction is held (the others need A).
bool held_edge_kind(EdgeKind k){
    switch (k){
    case EdgeKind::WALK: case EdgeKind::SURF: case EdgeKind::DISMOUNT: case EdgeKind::JUMP:
    case EdgeKind::SPIN: case EdgeKind::STEPWARP: case EdgeKind::WARP:
        return true;
    default:
        return false;
    }
}
bool walked_kind(RunKind k){
    return k == RunKind::WALK || k == RunKind::CHECKED || k == RunKind::CHECKED_TRAINER
        || k == RunKind::APPROACH || k == RunKind::BACK;
}

constexpr int REPEL_AFTER = 5;
constexpr int SLOW_BITS = 64;

}


//  ----------------------------------------------------------------- frame scenes
namespace{

struct FrameScene{
    std::string var;
    int64_t value;
    std::string script;
};

//  {map id: where}: the maps whose scripts say where an ESCAPE ROPE goes as
//  the player comes in (setescapewarp in the ON_TRANSITION script). The Berry
//  Forest is a route by its map type, so walking in does not set it as a cave
//  does, but its script does: the rope goes to its entrance at the Bond Bridge
//  and not to the last building. No place where a script has more than one (the
//  Pattern Bush: by the side the player came in from).
const std::map<std::string, std::optional<Point>>& escape_scripts(const Decomp& d){
    static std::map<std::string, std::optional<Point>> cache;
    static bool done = false;
    if (done){
        return cache;
    }
    static const std::regex re(R"(\bsetescapewarp\s+(MAP_\w+),\s*(?:\w+,\s*)?(\d+),\s*(\d+))");
    for (const auto& mp : d.maps()){
        std::string path = join_path(join_path(join_path(d.root(), "data/maps"), mp->folder), "scripts.inc");
        if (!file_exists(path)){
            continue;
        }
        const std::string text = read_file(path);
        for (auto it = std::sregex_iterator(text.begin(), text.end(), re); it != std::sregex_iterator(); ++it){
            const Point place((*it)[1].str(), std::stoi((*it)[2].str()), std::stoi((*it)[3].str()));
            auto found = cache.find(mp->id);
            if (found == cache.end()){
                cache[mp->id] = place;
            }else if (found->second != place){
                found->second = std::nullopt;
            }
        }
    }
    done = true;
    return cache;
}

//  {map id: [(var, value, script)]}: frame scripts that move the player a
//  step (not only turn it), outside temporary variables.
const std::map<std::string, std::vector<FrameScene>>& frame_scenes(const Decomp& d){
    //  One for each decompilation (and version) read in this run.
    static std::map<std::pair<std::string, bool>, std::map<std::string, std::vector<FrameScene>>> caches;
    const std::pair<std::string, bool> of(d.root(), d.sapphire());
    const auto known = caches.find(of);
    if (known != caches.end()){
        return known->second;
    }
    std::map<std::string, std::vector<FrameScene>>& cache = caches[of];
    //  (The names of pret/pokeruby's movement.inc: walk_faster_, walk_fastest_,
    //  jump_2_, walk_in_place_ does not match.)
    static const std::regex steps_ruby(R"(\b(walk|jump|jump_2|slide|walk_slow|walk_fast|walk_faster|walk_fastest)_(up|down|left|right)\b)");
    static const std::regex steps_other(R"(\b(walk|jump|slide|walk_slow|walk_fast|player_run)_(up|down|left|right)\b)");
    const std::regex& steps = d.ruby() ? steps_ruby : steps_other;
    static const std::regex script2(R"(map_script_2 (\w+), (\d+), (\w+))");
    static const std::regex apply(R"(applymovement (?:LOCALID_PLAYER|OBJ_EVENT_ID_PLAYER), (\w+))");
    std::string root = join_path(d.root(), "data/maps");
    for (const auto& mp : d.maps()){
        std::string path = join_path(join_path(root, mp->folder), "scripts.inc");
        if (!file_exists(path)){
            continue;
        }
        std::string text = script_text(d, path);
        //  ^(\w+)::\n(.*?)(?=^\w+::|\Z) with re.S | re.M
        std::map<std::string, std::string> labels;
        {
            std::vector<std::string> lines = lines_keep(text);
            bool open = false;
            std::string name;
            std::string body;
            const bool ruby = d.ruby();
            auto label_start = [ruby](std::string& line, size_t& n){
                n = 0;
                while (n < line.size() && is_word(line[n])){
                    n++;
                }
                if (ruby && n > 0 && line.compare(n, 1, ":") == 0 && line.compare(n, 2, "::") != 0){
                    line.insert(n, ":");    //  A label of the file's own.
                }
                return n > 0 && line.compare(n, 2, "::") == 0;
            };
            for (std::string& line : lines){
                size_t n;
                if (label_start(line, n)){
                    if (open){
                        labels[name] = body;
                    }
                    open = line.size() == n + 3 && line[n + 2] == '\n';
                    name = line.substr(0, n);
                    body.clear();
                    continue;
                }
                if (open){
                    body += line;
                }
            }
            if (open){
                labels[name] = body;
            }
        }
        for (auto it = std::sregex_iterator(text.begin(), text.end(), script2); it != std::sregex_iterator(); ++it){
            std::string var = (*it)[1].str();
            int64_t value = std::stoll((*it)[2].str());
            std::string script = (*it)[3].str();
            if (starts_with(var, "VAR_TEMP")){
                continue;
            }
            auto lt = labels.find(script);
            std::string body = lt == labels.end() ? "" : lt->second;
            bool moves = false;
            for (auto mv = std::sregex_iterator(body.begin(), body.end(), apply); mv != std::sregex_iterator(); ++mv){
                auto ml = labels.find((*mv)[1].str());
                if (ml != labels.end() && std::regex_search(ml->second, steps)){
                    moves = true;
                    break;
                }
            }
            if (moves){
                cache[mp->id].push_back(FrameScene{var, value, script});
            }
        }
    }
    return cache;
}

}


//  ----------------------------------------------------------------- builder
Builder::Builder(const Decomp& decomp, const GameData& gamedata, std::string variant_)
    : d(decomp)
    , gd(gamedata)
    , variant(std::move(variant_))
    , state(WorldState::initial(gamedata))
    , engine(decomp, gamedata, state)
{
    emerald = decomp.emerald();
    //  No REPEL was ever on (see REPEL_AFTER).
    state.repel_left = -REPEL_AFTER;
}


//  ------------------------------------------------------------ helpers
Json Builder::layout_tiles(const std::string& map_id, const std::string& layout_id) const{
    const MapData& m = d.map(map_id);
    const Layout* old_l = m.layout;
    const Layout* new_l = d.layout(layout_id);
    if (new_l == nullptr || old_l->width != new_l->width || old_l->height != new_l->height){
        throw StoryError("Layout " + layout_id + " does not fit " + map_id);
    }
    Json out = Json::object();
    for (int y = 0; y < new_l->height; y++){
        for (int x = 0; x < new_l->width; x++){
            uint16_t b = new_l->blocks[(size_t)y * new_l->width + x];
            if (b == old_l->blocks[(size_t)y * old_l->width + x]){
                continue;
            }
            uint32_t attrs = d.metatile_attributes(*new_l, b & 0x3FF);
            out[std::to_string(x) + "," + std::to_string(y)] = obj({
                {"collision", (b >> 10) & 3}, {"elevation", (b >> 12) & 15},
                {"behavior", (int)(attrs & 0x1FF)}, {"encounter", (int)((attrs >> 24) & 7)},
            });
        }
    }
    return out;
}

namespace{
//  dst.update(src) for two objects.
void update(Json& dst, const Json& src){
    for (const auto& kv : src.members()){
        dst[kv.first] = kv.second;
    }
}
}

void Builder::set_state(const Json& change_in){
    Json change = change_in;
    auto copy_tiles = [&](){
        Json tiles = Json::object();
        if (const Json* t = change.get("tiles")){
            for (const auto& kv : t->members()){
                tiles[kv.first] = kv.second;
            }
        }
        return tiles;
    };
    auto pop = [&](const char* key){
        auto& mem = change.members();
        for (auto it = mem.begin(); it != mem.end(); ++it){
            if (it->first == key){
                Json v = it->second;
                mem.erase(it);
                return v;
            }
        }
        return Json();
    };
    if (has(change, "layouts")){
        Json tiles = copy_tiles();
        Json layouts = pop("layouts");
        for (const auto& kv : layouts.members()){
            Json& mt = tiles[kv.first];
            if (mt.is_null()){
                mt = Json::object();
            }
            update(mt, layout_tiles(kv.first, kv.second.as_string()));
        }
        change["tiles"] = tiles;
    }
    if (has(change, "script_tiles")){
        Json tiles = copy_tiles();
        Json st = pop("script_tiles");
        for (const Json& pair : st.items()){
            const std::string& map_id = pair.items()[0].as_string();
            const std::string& label = pair.items()[1].as_string();
            Json& mt = tiles[map_id];
            if (mt.is_null()){
                mt = Json::object();
            }
            if (starts_with(label, "@")){
                //  A label in data/scripts/*.inc.
                const MapData& m = d.map(map_id);
                MetatileTiles tt = gd.metatile_tiles(m, label.substr(1));
                if (tt.empty()){
                    throw StoryError("No setmetatile in " + label);
                }
                for (const auto& kv : tt){
                    mt[std::to_string(kv.first.first) + "," + std::to_string(kv.first.second)] =
                        obj({{"collision", kv.second.collision}, {"behavior", kv.second.behavior}});
                }
            }else{
                update(mt, script_tiles(map_id, label));
            }
        }
        change["tiles"] = tiles;
    }
    state.apply(change);
    engine.invalidate();
}

Json Builder::script_tiles(const std::string& map_id, const std::string& label) const{
    static const std::regex re(R"(setmetatile\s+(\d+),\s*(\d+),\s*(\w+),\s*(\w+))");
    const MapData& m = d.map(map_id);
    std::string p = join_path(join_path(join_path(d.root(), "data/maps"), m.folder), "scripts.inc");
    Json out = Json::object();
    bool inside = false;
    for (const std::string& line : lines_keep(script_text(d, p))){
        std::string t = strip(line);
        if (t == label + "::"){
            inside = true;
            continue;
        }
        if (!inside){
            continue;
        }
        if (ends_with(t, "::")){
            break;
        }
        std::smatch mm;
        if (std::regex_search(t, mm, re, std::regex_constants::match_continuous)){
            int x = std::stoi(mm[1].str());
            int y = std::stoi(mm[2].str());
            std::string name = mm[3].str();
            std::string imp = mm[4].str();
            auto it = gd.metatile_ids.find(name);
            if (it == gd.metatile_ids.end()){
                throw StoryError("Unknown metatile " + name);
            }
            int beh = (int)(d.metatile_attributes(*m.layout, it->second) & 0x1FF);
            int col = (imp == "1" || imp == "TRUE") ? 1 : 0;
            out[std::to_string(x) + "," + std::to_string(y)] = obj({{"collision", col}, {"behavior", beh}});
        }
        if (t == "return" || t == "end"){
            break;
        }
    }
    if (out.size() == 0){
        throw StoryError("No setmetatile in " + label);
    }
    return out;
}

Node Builder::node() const{
    const MapData& m = d.map(pos.map);
    const MapView& v = engine.view(m);
    int e = v.tile(pos.x, pos.y).elevation;
    if (surfing){
        e = 1;
    }else if (e == 0 || e == 15){
        e = 3;
    }
    return Node{m.index, pos.x, pos.y, e, surfing};
}

Leg Builder::new_leg(const std::string& label){
    leg_counter++;
    Leg leg;
    leg.id = (int)legs.size();
    leg.name = label;
    leg.start = pos;
    leg.dark = is_dark(pos.map);
    leg.start_facing = pos.f;
    leg.points.emplace_back(pos.map, pos.x, pos.y);
    return leg;
}

void Builder::add_run(Leg& leg, int d, RunKind kind, int count){
    auto& r = leg.runs;
    if (!r.empty() && r.back().dir == d && r.back().kind == kind
        && kind != RunKind::SPIN && kind != RunKind::DISMOUNT && kind != RunKind::JUMP
    ){
        r.back().count += count;
    }else{
        r.push_back(StoryRunData{d, count, kind});
    }
    if (kind == RunKind::CHECKED || kind == RunKind::SURF_CHECKED){
        leg.encounter_steps += count;
    }
    if (kind == RunKind::CHECKED_TRAINER || kind == RunKind::APPROACH){
        leg.trainer_steps += count;
    }
}

bool Builder::is_dark(const std::string& map_id) const{
    if (gd.dark_maps.count(map_id)){
        return true;
    }
    //  Emerald: DewfordTown_Gym_EventScript_SetFlashLevel, until BRAWLY is
    //  defeated. Not one of the maps that need FLASH.
    return emerald && map_id == "MAP_DEWFORD_TOWN_GYM" && state.flags.count("FLAG_DEFEATED_DEWFORD_GYM") == 0;
}
bool Builder::can_run(const Leg& leg) const{
    if (state.flags.count("FLAG_SYS_B_DASH") == 0){
        return false;
    }
    for (const Point& p : leg.points){
        const MapData& m = d.map(std::get<0>(p));
        if (!m.allow_running || gd.dark_maps.count(m.id)){
            return false;
        }
        int x = std::get<1>(p);
        int y = std::get<2>(p);
        if (!m.in_bounds(x, y)){
            continue;
        }
        std::string name = d.behaviors().name(engine.view(m).tile(x, y).behavior);
        if (name == "MB_ROCK_STAIRS" || name == "MB_RUNNING_DISALLOWED"){
            return false;
        }
        if (d.ruby()){
            //  pokeruby src/bike.c, IsRunningDisallowedByMetatile() (of a
            //  Fortree bridge only the lower part; here all of it).
            static const std::set<std::string> no_running{
                "MB_NO_RUNNING", "MB_LONG_GRASS", "MB_HOT_SPRINGS",
                "MB_PACIFIDLOG_VERTICAL_LOG_1", "MB_PACIFIDLOG_VERTICAL_LOG_2",
                "MB_PACIFIDLOG_HORIZONTAL_LOG_1", "MB_PACIFIDLOG_HORIZONTAL_LOG_2",
                "MB_FORTREE_BRIDGE",
            };
            if (no_running.count(name)){
                return false;
            }
        }
    }
    return true;
}

bool Builder::is_wall(const MapData& m, int x, int y, int dir) const{
    const MapView& v = engine.view(m);
    if (engine.is_blocked_dir(v.tile(x, y).behavior, dir)){
        return true;
    }
    const MapData* tm;
    int nx, ny;
    if (!engine.neighbor_tile(m, x, y, dir, tm, nx, ny)){
        return true;
    }
    const MapView& tv = engine.view(*tm);
    Tile t = tv.tile(nx, ny);
    if (tv.cut_tree(nx, ny) || tv.smash_rock(nx, ny) || tm->warp_at(nx, ny) >= 0){
        return false;
    }
    return t.collision != 0 || engine.is_blocked_dir(t.behavior, opposite(dir));
}

std::vector<bool> Builder::wall_ends(const Leg& leg) const{
    std::vector<bool> walls;
    const MapData* m = &d.map(leg.start.map);
    int x = leg.start.x;
    int y = leg.start.y;
    bool known = true;
    size_t last = leg.runs.size() - 1;
    for (size_t i = 0; i < leg.runs.size(); i++){
        const StoryRunData& r = leg.runs[i];
        bool wall = false;
        RunKind k = r.kind;
        if (known && (k == RunKind::WALK || k == RunKind::CHECKED || k == RunKind::CHECKED_TRAINER
            || k == RunKind::APPROACH || k == RunKind::BACK || k == RunKind::SURF || k == RunKind::SURF_CHECKED
            || k == RunKind::DISMOUNT || k == RunKind::JUMP)
        ){
            int n = r.count * (k == RunKind::JUMP ? 2 : 1);
            for (int s = 0; s < n; s++){
                const MapData* tm;
                int nx, ny;
                if (!engine.neighbor_tile(*m, x, y, r.dir, tm, nx, ny)){
                    known = false;
                    break;
                }
                m = tm;
                x = nx;
                y = ny;
            }
            if (known && (k == RunKind::WALK || k == RunKind::CHECKED)
                && !(i == last && (leg.end == "WARP_STEP" || leg.end == "TRIGGER"))
            ){
                wall = is_wall(*m, x, y, r.dir);
            }
        }else{
            known = false;
        }
        walls.push_back(wall);
    }
    return walls;
}

void Builder::close_leg(Leg& leg, Steps& out){
    note_visited(leg);
    //  Thin ice walked on cracks (it breaks under the next step there).
    int thin = d.behaviors().get("MB_THIN_ICE", -1);
    for (const Point& p : leg.points){
        const MapData& m = d.map(std::get<0>(p));
        int x = std::get<1>(p);
        int y = std::get<2>(p);
        if (m.in_bounds(x, y) && engine.view(m).tile(x, y).behavior == thin){
            state.ice_cracked[m.id].emplace(x, y);
            engine.invalidate();
        }
    }
    leg.run = can_run(leg);
    leg.wall_end = wall_ends(leg);
    if (!leg.runs.empty() || leg.push != NO_DIR || leg.face != NO_DIR || leg.end != "STOP"){
        legs.push_back(leg);
        out.push_back(obj({{"type", "WALK"}, {"label", leg.name}, {"leg", leg.id}}));
    }
}


//  ------------------------------------------------------------ routing
Goals Builder::goals_of(const Target& t) const{
    Goals g;
    g.by_map = t.by_map;
    for (const std::string& m : t.maps){
        const MapData* mp = d.find(m);
        if (mp != nullptr && mp->id == m){
            g.maps.insert(mp->index);
        }
    }
    for (const Point& p : t.tiles){
        const MapData* mp = d.find(std::get<0>(p));
        if (mp != nullptr && mp->id == std::get<0>(p)){
            g.tiles.emplace(mp->index, std::get<1>(p), std::get<2>(p));
        }
    }
    return g;
}

std::optional<std::vector<RouteStep>> Builder::route_to(const Node& start, const Target& goals, int facing) const{
    return engine.route(start, goals_of(goals), facing);
}

std::optional<Builder::Predicted> Builder::predicted_battle_index(const std::vector<RouteStep>& route) const{
    for (size_t i = 0; i < route.size(); i++){
        const Edge& e = route[i].edge;
        switch (e.kind){
        case EdgeKind::WALK: case EdgeKind::JUMP: case EdgeKind::DISMOUNT: case EdgeKind::CUT:
        case EdgeKind::SMASH: case EdgeKind::SPIN: case EdgeKind::ITEM: case EdgeKind::DOOR:
            break;
        default:
            continue;
        }
        const Node& n = route[i].node;
        const auto* sight = engine.view(n.map).sight(n.x, n.y);
        if (sight == nullptr){
            continue;
        }
        for (const SightEntry& s : *sight){
            if (s.predictable && s.sees(n.elev)){
                return Predicted{i, map_of(n), s.key, s.dir, s.dist};
            }
        }
    }
    return std::nullopt;
}

std::optional<Point> Builder::walk_up_conflict(const std::vector<RouteStep>& route) const{
    std::map<int, std::set<XY>> pending;
    for (size_t i = 0; i < route.size(); i++){
        const Node& n = route[i].node;
        if (i + 1 < route.size()){
            auto it = pending.find(n.map);
            if (it != pending.end() && it->second.count(XY(n.x, n.y))){
                return Point(map_of(n), n.x, n.y);
            }
        }
        if (route[i].edge.risk & RISK_TRAINER){
            const auto* sight = engine.view(n.map).sight(n.x, n.y);
            if (sight != nullptr){
                for (const SightEntry& s : *sight){
                    //  (The one the player walks up to is met there.)
                    if (!s.predictable && s.sees(n.elev) && s.dist > 1 && !(engine.approached.first == n.map && engine.approached.second == s.key)){
                        pending[n.map].emplace(n.x - DX[s.dir], n.y - DY[s.dir]);
                    }
                }
            }
        }
    }
    return std::nullopt;
}

std::vector<RouteStep> Builder::avoid_walk_up_tiles(const Node& start, const Target& goals, std::vector<RouteStep> route){
    std::vector<Point> added;
    try{
        for (int k = 0; k < 6; k++){
            std::optional<Point> c = walk_up_conflict(route);
            if (!c){
                break;
            }
            auto& blocked = state.extra_blocked[std::get<0>(*c)];
            XY xy(std::get<1>(*c), std::get<2>(*c));
            if (blocked.count(xy)){
                break;
            }
            blocked.insert(xy);
            added.push_back(*c);
            engine.invalidate();
            auto again = route_to(start, goals, pos.f);
            if (!again){
                break;
            }
            route = std::move(*again);
        }
    }catch (...){
        for (const Point& p : added){
            state.extra_blocked[std::get<0>(p)].erase(XY(std::get<1>(p), std::get<2>(p)));
        }
        if (!added.empty()){
            engine.invalidate();
        }
        throw;
    }
    for (const Point& p : added){
        state.extra_blocked[std::get<0>(p)].erase(XY(std::get<1>(p), std::get<2>(p)));
    }
    if (!added.empty()){
        engine.invalidate();
    }
    std::optional<Point> c = walk_up_conflict(route);
    if (c){
        warnings.push_back(segment_id + ": a trainer that turns around may stand in the way at "
            + std::get<0>(*c) + " (" + std::to_string(std::get<1>(*c)) + "," + std::to_string(std::get<2>(*c)) + ")");
    }
    return route;
}

void Builder::check_scenes_on_the_way(const Node& start, const std::vector<RouteStep>& route, size_t count, const std::string& label){
    const auto& scenes = frame_scenes(d);
    int prev = start.map;
    for (size_t i = 0; i < count; i++){
        const Node& n = route[i].node;
        if (n.map != prev){
            auto it = scenes.find(map_of(n));
            if (it != scenes.end()){
                for (const FrameScene& s : it->second){
                    auto vt = state.vars.find(s.var);
                    int64_t have = vt == state.vars.end() ? 0 : vt->second;
                    if (have == s.value && i + 1 < count){
                        warnings.push_back(segment_id + ": " + label + ": entering " + map_of(n) + " starts "
                            + s.script + " (" + s.var + " == " + std::to_string(s.value) + "), which moves the player");
                    }
                }
            }
            prev = n.map;
        }
    }
}

void Builder::walk_to(
    const Target& goals, const std::string& label, Steps& out,
    const std::string& end_mode, int face, const FaceMap* face_map, bool use_shortcuts
){
    if (use_shortcuts){
        shortcuts(goals, label, out);
    }
    int guard = 0;
    std::map<std::string, int> parts;
    while (true){
        guard++;
        if (guard > 30){
            throw StoryError("Too many planned battles and REPELs on the way to " + label);
        }
        Node start = node();
        auto found = route_to(start, goals, pos.f);
        if (!found){
            std::string some;
            size_t n = 0;
            for (const Point& p : goals.tiles){
                if (n++ == 4){
                    break;
                }
                some += (some.empty() ? "" : ", ") + point_str(p);
            }
            throw StoryError("No route for '" + label + "' from " + pos_repr(pos) + " to [" + some + "]");
        }
        std::vector<RouteStep> route = avoid_walk_up_tiles(start, goals, std::move(*found));
        auto pb = predicted_battle_index(route);
        auto rp = repel_plan(route, use_shortcuts);
        if (rp && (!pb || rp->cut <= pb->i)){
            //  The walk up to where a MAX REPEL is used, or up to where
            //  the one that is on ends; the rest is planned from there.
            if (rp->cut > 0){
                std::string name = label + (rp->use ? "_ToRepel" : "_RepelEnds");
                int k = ++parts[name];
                if (k > 1){
                    name += std::to_string(k);
                }
                check_scenes_on_the_way(start, route, rp->cut, label);
                emit_route(route, rp->cut, name, out, "STOP");
            }
            if (rp->use){
                use_repel(label, out, rp->saved);
            }
            continue;
        }
        if (pb){
            emit_route(route, pb->i + 1, label + "_ToTrainer", out, "STOP");
            const MapData& m = d.map(pb->map);
            out.push_back(obj({{"type", "BATTLE"}, {"label", "Trainer " + pb->key + " on " + m.name}, {"p0", 15000}}));
            //  The trainer walks up to the player and stays next to them.
            state.defeated.emplace(pb->map, pb->key);
            state.extra_blocked[pb->map].emplace(pos.x - DX[pb->dir], pos.y - DY[pb->dir]);
            engine.invalidate();
            if (emerald){
                second_trainers(pb->dir, out);
            }
            if (goals.contains(pos.point())){
                if (face_map != nullptr){
                    Leg leg = new_leg(label + "_Face");
                    leg.face = face_map->at(pos.point());
                    leg.end = "INTERACT";
                    close_leg(leg, out);
                    pos.f = leg.face;
                }
                return;
            }
            continue;
        }
        if (face_map != nullptr){
            Point end = route.empty() ? pos.point() : Point(map_of(route.back().node), route.back().node.x, route.back().node.y);
            face = face_map->at(end);
        }
        check_scenes_on_the_way(start, route, route.size(), label);
        emit_route(route, route.size(), label, out, end_mode, face);
        return;
    }
}

//  Two trainers may see the same tile (the grunts of Mt. Chimney's row 16):
//  the second one comes as soon as the battle with the first is over
//  (pokeemerald src/field_control_avatar.c, ProcessPlayerFieldInput() asks
//  CheckForTrainersWantingBattle() before anything else), unless the first
//  one stands in between.
void Builder::second_trainers(int first_dir, Steps& out){
    std::set<int> dirs{first_dir};
    while (true){
        const MapData& m = d.map(pos.map);
        const auto* sight = engine.view(m).sight(pos.x, pos.y);
        const SightEntry* next = nullptr;
        if (sight != nullptr){
            for (const SightEntry& s : *sight){
                if (s.predictable && dirs.count(s.dir) == 0){
                    next = &s;
                    break;
                }
            }
        }
        if (next == nullptr){
            return;
        }
        const SightEntry trainer = *next;
        out.push_back(obj({{"type", "BATTLE"}, {"label", "Trainer " + trainer.key + " on " + m.name}, {"p0", 15000}}));
        dirs.insert(trainer.dir);
        state.defeated.emplace(m.id, trainer.key);
        state.extra_blocked[m.id].emplace(pos.x - DX[trainer.dir], pos.y - DY[trainer.dir]);
        engine.invalidate();
    }
}

void Builder::emit_route(
    const std::vector<RouteStep>& route, size_t count, const std::string& label, Steps& out,
    const std::string& end_mode, int face
){
    Leg leg = new_leg(label);
    int part = 0;
    auto next_leg = [&](){
        part++;
        leg = new_leg(label + "_" + std::to_string(part));
    };
    for (size_t i = 0; i < count; i++){
        const Edge& edge = route[i].edge;
        const Node& node = route[i].node;
        EdgeKind k = edge.kind;
        int dir = edge.dir;
        uint8_t risk = edge.risk;
        const std::string node_map = map_of(node);
        std::string prev_map = pos.map;
        if (node_map != prev_map && k != EdgeKind::WARP && k != EdgeKind::STEPWARP){
            //  Crossed a map connection: whatever stood around on the old
            //  map is back at its normal place next time.
            leave_map(prev_map);
        }
        auto mt = maybe_at.find(node_map);
        if (mt != maybe_at.end() && k != EdgeKind::WARP){
            auto at = mt->second.find(XY(node.x, node.y));
            if (at != mt->second.end() && !(engine.approached.first == node.map && engine.approached.second == at->second)){
                warnings.push_back(segment_id + ": " + label + " walks where trainer " + at->second
                    + " may stand (" + std::to_string(node.x) + "," + std::to_string(node.y) + ")");
            }
        }
        if (repel_step_kind(k) && state.repel_left > -REPEL_AFTER){
            state.repel_left -= 1;
            if (state.repel_left == REPEL_MARGIN){
                engine.invalidate();
            }
        }
        if ((k == EdgeKind::WALK || k == EdgeKind::SURF) && state.repel_left <= REPEL_MARGIN && !(risk & RISK_ENCOUNTER)){
            //  Planned with the REPEL, which has worn off by now.
            if (engine.tile_risk(engine.view(node.map), node.x, node.y, k == EdgeKind::SURF, 0) & RISK_ENCOUNTER){
                risk |= RISK_ENCOUNTER;
            }
        }
        auto step_to = [&](int facing){
            pos = Pos{node_map, node.x, node.y, facing};
            leg.points.emplace_back(node_map, node.x, node.y);
        };
        switch (k){
        case EdgeKind::WALK:
        case EdgeKind::SURF:{
            RunKind kind;
            if (k == EdgeKind::SURF){
                kind = (risk & (RISK_ENCOUNTER | RISK_TRAINER)) ? RunKind::SURF_CHECKED : RunKind::SURF;
            }else if (risk & RISK_TRAINER){
                kind = RunKind::CHECKED_TRAINER;
                const auto* sight = engine.view(node.map).sight(node.x, node.y);
                if (sight != nullptr){
                    for (const SightEntry& s : *sight){
                        if (s.predictable || !s.sees(node.elev)){
                            continue;
                        }
                        maybe_came[node_map].insert(s.key);
                        if (s.dist > 1){
                            maybe_at[node_map][XY(node.x - DX[s.dir], node.y - DY[s.dir])] = s.key;
                        }
                    }
                }
            }else if (risk & RISK_ENCOUNTER){
                kind = RunKind::CHECKED;
            }else{
                kind = RunKind::WALK;
            }
            add_run(leg, dir, kind);
            step_to(dir);
            break;
        }
        case EdgeKind::JUMP:
            add_run(leg, dir, RunKind::JUMP);
            step_to(dir);
            break;
        case EdgeKind::SPIN:
            add_run(leg, dir, (risk & RISK_ENCOUNTER) ? RunKind::CHECKED : RunKind::WALK);
            add_run(leg, edge.slide_dir, RunKind::SPIN, edge.slide_tiles);
            step_to(edge.slide_dir);
            break;
        case EdgeKind::DISMOUNT:
            add_run(leg, dir, RunKind::DISMOUNT);
            surfing = false;
            step_to(dir);
            break;
        case EdgeKind::CUT:
            state.cut_done[node_map].emplace(node.x, node.y);
            engine.invalidate();
            leg.face = dir;
            leg.end = "INTERACT";
            close_leg(leg, out);
            out.push_back(obj({{"type", "TALK_YES"}, {"label", "Cut tree"}}));
            out.push_back(obj({{"type", "WAIT"}, {"label", "Cut animation"}, {"p0", 2500}}));
            next_leg();
            add_run(leg, dir, (risk & RISK_ENCOUNTER) ? RunKind::CHECKED : RunKind::WALK);
            step_to(dir);
            break;
        case EdgeKind::SMASH:
            state.smash_done[node_map].emplace(node.x, node.y);
            engine.invalidate();
            leg.face = dir;
            leg.end = "INTERACT";
            close_leg(leg, out);
            out.push_back(obj({{"type", "TALK_YES"}, {"label", "Rock Smash"}}));
            out.push_back(obj({{"type", "WAIT"}, {"label", "Rock Smash animation"}, {"p0", 2500}}));
            next_leg();
            add_run(leg, dir, (risk & RISK_ENCOUNTER) ? RunKind::CHECKED : RunKind::WALK);
            step_to(dir);
            break;
        case EdgeKind::DOOR:
            if (state.flags.count(edge.flag)){
                //  Opened by the previous edge of this route (doors are 2 wide).
                add_run(leg, dir, RunKind::WALK);
                step_to(dir);
                break;
            }
            state.flags.insert(edge.flag);
            engine.invalidate();
            leg.face = dir;
            leg.end = "INTERACT";
            close_leg(leg, out);
            out.push_back(obj({{"type", "TALK"}, {"label", "Card Key door (" + edge.flag + ")"}}));
            next_leg();
            add_run(leg, dir, RunKind::WALK);
            step_to(dir);
            break;
        case EdgeKind::ITEM:
            state.flags.insert(edge.flag);
            engine.invalidate();
            leg.face = dir;
            leg.end = "INTERACT";
            close_leg(leg, out);
            out.push_back(obj({{"type", "TALK"}, {"label", "Pick up item (" + edge.flag + ")"}}));
            next_leg();
            add_run(leg, dir, (risk & RISK_ENCOUNTER) ? RunKind::CHECKED : RunKind::WALK);
            step_to(dir);
            break;
        case EdgeKind::WATERFALL:
            leg.face = dir;
            leg.end = "INTERACT";
            close_leg(leg, out);
            out.push_back(obj({{"type", "TALK_YES"}, {"label", "Waterfall"}}));
            out.push_back(obj({{"type", "WAIT"}, {"label", "Waterfall climb"}, {"p0", 2500 + 500 * edge.tiles}}));
            pos = Pos{node_map, node.x, node.y, UP};
            next_leg();
            break;
        case EdgeKind::SURF_START:
            leg.face = dir;
            leg.end = "INTERACT";
            close_leg(leg, out);
            out.push_back(obj({{"type", "TALK_YES"}, {"label", "Surf"}}));
            out.push_back(obj({{"type", "WAIT"}, {"label", "Surf start"}, {"p0", 2000}}));
            surfing = true;
            pos = Pos{node_map, node.x, node.y, dir};
            next_leg();
            break;
        case EdgeKind::WARP:
        case EdgeKind::STEPWARP:{
            if (k == EdgeKind::WARP){
                leg.push = dir;
                leg.end = "WARP_PUSH";
            }else{
                add_run(leg, dir, RunKind::WALK);
                leg.end = "WARP_STEP";
            }
            leg.dest_dark = is_dark(node_map);
            leg.warp_to = node_map;
            //  From outdoors into a building or a cave: where an ESCAPE
            //  ROPE goes from now on.
            const MapData& src = *d.maps()[(size_t)edge.warp_map];
            auto outdoor = [](const std::string& t){
                return t == "MAP_TYPE_TOWN" || t == "MAP_TYPE_CITY" || t == "MAP_TYPE_ROUTE"
                    || t == "MAP_TYPE_UNDERWATER" || t == "MAP_TYPE_OCEAN_ROUTE";
            };
            if (outdoor(src.map_type) && !outdoor(d.map(node_map).map_type) && src.id != "MAP_VIRIDIAN_FOREST"){
                state.has_escape = true;
                state.escape_map = src.id;
                state.escape_x = edge.warp_x;
                state.escape_y = edge.warp_y + (dir == DOWN ? 0 : 1);
            }
            //  Or where the script of the map says.
            const auto escape = escape_scripts(d).find(node_map);
            if (escape != escape_scripts(d).end()){
                state.has_escape = escape->second.has_value();
                if (escape->second){
                    std::tie(state.escape_map, state.escape_x, state.escape_y) = *escape->second;
                }
            }
            leg.preview = d.warp_preview(src.id, node_map);
            close_leg(leg, out);
            pos = Pos{node_map, node.x, node.y, edge.arrive_facing != NO_DIR ? edge.arrive_facing : dir};
            //  Leaving a map resets the trainers that walked up to us.
            leave_map(src.id);
            if (emerald && k == EdgeKind::STEPWARP){
                //  The Lavaridge Gym's holes and geysers: after the fade the
                //  player still falls and the ground shakes (src/field_effect.c,
                //  Task_FallWarpFieldEffect()) or jumps out of the hole
                //  (Task_LavaridgeGymB1FWarpExit()), deaf to the buttons.
                const int beh = engine.view(src).tile(edge.warp_x, edge.warp_y).behavior;
                if (beh == engine.B("MB_LAVARIDGE_GYM_1F_WARP")){
                    out.push_back(obj({{"type", "WAIT"}, {"label", "Fall through the hole"}, {"p0", 2500}}));
                }else if (beh == engine.B("MB_LAVARIDGE_GYM_B1F_WARP")){
                    out.push_back(obj({{"type", "WAIT"}, {"label", "Thrown up by the geyser"}, {"p0", 2500}}));
                }
            }
            next_leg();
            break;
        }
        default:
            throw StoryError(std::string("Unknown edge kind ") + edge_kind_name(k));
        }
    }
    if (end_mode == "TRIGGER"){
        leg.end = "TRIGGER";
    }
    if (face != NO_DIR){
        leg.face = face;
        leg.end = "INTERACT";
        pos.f = face;
    }
    close_leg(leg, out);
}

void Builder::make_bump(const std::string& label){
    Leg& leg = legs.back();
    auto& runs = leg.runs;
    if (leg.end != "STOP" || runs.empty()){
        throw StoryError("bump: " + label + " does not end with a plain run (" + leg.end + ")");
    }
    int dir = runs.back().dir;
    size_t first = runs.size();
    while (first > 0 && runs[first - 1].dir == dir && (
        runs[first - 1].kind == RunKind::SURF || runs[first - 1].kind == RunKind::SURF_CHECKED ||
        runs[first - 1].kind == RunKind::DISMOUNT || runs[first - 1].kind == RunKind::WALK ||
        runs[first - 1].kind == RunKind::CHECKED
    )){
        first--;
    }
    if (first == runs.size() || (runs[first].kind != RunKind::SURF && runs[first].kind != RunKind::SURF_CHECKED)){
        throw StoryError("bump: the last stretch of " + label + " does not start on the water");
    }
    std::vector<std::pair<Node, Edge>> next;
    engine.edges(node(), Goals(), next);
    for (const auto& ne : next){
        if (ne.second.dir == dir && held_edge_kind(ne.second.kind)){
            throw StoryError("bump: " + label + ": the way goes on " + dir_name(dir) + " from " + pos_repr(pos)
                + " (" + edge_kind_name(ne.second.kind) + ")");
        }
    }
    int tiles = 0;
    for (size_t i = first; i < runs.size(); i++){
        tiles += runs[i].count;
    }
    runs.resize(first);
    runs.push_back(StoryRunData{dir, tiles, RunKind::SURF_BUMP});
}

void Builder::mark_slow_steps(){
    int stairs = d.behaviors().get("MB_ROCK_STAIRS", -1);
    auto is_stairs = [&](const MapData& m, int x, int y){
        return m.in_bounds(x, y) && engine.view(m).tile(x, y).behavior == stairs;
    };
    for (Leg& leg : legs){
        leg.slow.assign(leg.runs.size(), 0);
        //  Up from one or down onto one: either way the leg stands on it.
        bool any = false;
        for (const Point& p : leg.points){
            if (is_stairs(d.map(std::get<0>(p)), std::get<1>(p), std::get<2>(p))){
                any = true;
                break;
            }
        }
        if (!any){
            continue;
        }
        const MapData* m = &d.map(leg.start.map);
        int x = leg.start.x;
        int y = leg.start.y;
        Point before(m->id, x, y);
        std::vector<StoryRunData> runs;
        std::vector<uint64_t> slow;
        std::vector<bool> walls;
        for (size_t r = 0; r < leg.runs.size(); r++){
            const StoryRunData run = leg.runs[r];
            bool wall = r < leg.wall_end.size() ? leg.wall_end[r] : false;
            if (run.kind == RunKind::SPIN){
                throw StoryError("rock stairs on a leg with spinner tiles: " + leg.name);
            }
            std::vector<int> steps;
            int n = run.count * (run.kind == RunKind::JUMP ? 2 : 1);
            for (int i = 0; i < n; i++){
                const MapData* m2;
                int x2, y2;
                if (!engine.neighbor_tile(*m, x, y, run.dir, m2, x2, y2)){
                    throw StoryError("rock stairs: " + leg.name + " leaves the map at " + m->id);
                }
                if (walked_kind(run.kind) && (
                    (run.dir == UP && is_stairs(*m, x, y)) || (run.dir == DOWN && is_stairs(*m2, x2, y2))
                )){
                    steps.push_back(i);
                }
                before = Point(m->id, x, y);
                m = m2;
                x = x2;
                y = y2;
            }
            int base = 0;
            while (true){
                int part = run.count - base;
                if (part > SLOW_BITS){
                    for (int s : steps){
                        if (base <= s && s < base + part){
                            part = SLOW_BITS;
                            break;
                        }
                    }
                }
                runs.push_back(StoryRunData{run.dir, part, run.kind});
                uint64_t bits = 0;
                for (int s : steps){
                    if (base <= s && s < base + part){
                        bits += (uint64_t)1 << (s - base);
                    }
                }
                slow.push_back(bits);
                walls.push_back(wall && base + part >= run.count);
                base += part;
                if (base >= run.count){
                    break;
                }
            }
        }
        Point at = leg.end == "WARP_STEP" ? before : Point(m->id, x, y);
        if (at != leg.points.back()){
            throw StoryError("rock stairs: the runs of " + leg.name + " end at " + point_str(at)
                + ", its way at " + point_str(leg.points.back()));
        }
        leg.runs = std::move(runs);
        leg.slow = std::move(slow);
        leg.wall_end = std::move(walls);
    }
}

//  A trainer who turns around may see the player cross their view on the way
//  to the talk: they walk up, and are not in their place when the player
//  presses A there. Only on the straight way to them that is fine
//  (mark_approach). So when the way crosses it: the side of the trainer that
//  can be reached without, or straight through their view, if there is one
//  (TRENT on Ruby and Sapphire's Route 112 looks up and right).
std::set<Point> Builder::unseen_sides(
    const std::set<Point>& goals, const FaceMap& faces, const MapData& m, const std::string& target_key, const std::string& label
){
    auto crosses = [&](const std::vector<RouteStep>& route){
        const MapView& v = engine.view(m);
        bool straight = true;
        int face = NO_DIR;
        for (size_t i = route.size(); i-- > 0;){
            const Node& at = route[i].node;
            if (i + 1 == route.size()){
                face = faces.at(Point(map_of(at), at.x, at.y));
            }
            const auto* sight = at.map == m.index ? v.sight(at.x, at.y) : nullptr;
            if (sight != nullptr && !straight){
                for (const SightEntry& s : *sight){
                    if (s.key == target_key && !s.predictable && s.sees(at.elev) && s.dist > 1){
                        return true;
                    }
                }
            }
            straight = straight && route[i].edge.dir == face;
        }
        return false;
    };
    const auto planned = route_to(node(), Target(goals), pos.f);
    if (!planned || !crosses(*planned)){
        return goals;
    }
    engine.approached = {m.index, target_key};
    std::set<Point> best;
    double best_cost = 0;
    for (const Point& goal : goals){
        const auto route = route_to(node(), Target({goal}), pos.f);
        if (!route || crosses(*route)){
            continue;
        }
        double cost = 0;
        for (const RouteStep& step : *route){
            cost += step.edge.cost;
        }
        if (best.empty() || cost < best_cost){
            best = {goal};
            best_cost = cost;
        }
    }
    if (best.empty()){
        engine.approached = {-1, ""};
        warnings.push_back(segment_id + ": " + label + " may see the player on the way to the talk, and come");
        return goals;
    }
    return best;
}

std::optional<Builder::Approach> Builder::mark_approach(
    const Steps& out, const MapData& m, XY target_xy, const std::string& target_key
){
    if (out.empty() || type_of(out.back()) != "WALK"){
        return std::nullopt;
    }
    Leg& leg = legs[(size_t)out.back().get("leg")->as_int()];
    int face = leg.face;
    if (leg.end != "INTERACT" || face == NO_DIR){
        return std::nullopt;
    }
    const Point g = leg.points.back();
    if (std::get<0>(g) != m.id){
        return std::nullopt;
    }
    int gx = std::get<1>(g);
    int gy = std::get<2>(g);
    int dx = DX[face];
    int dy = DY[face];
    if (XY(gx + dx, gy + dy) != target_xy){
        return std::nullopt;
    }
    std::vector<std::pair<int, RunKind>> moves;
    for (const StoryRunData& r : leg.runs){
        for (int i = 0; i < r.count; i++){
            moves.emplace_back(r.dir, r.kind);
        }
    }
    if (moves.size() != leg.points.size() - 1){
        return std::nullopt;
    }
    size_t trailing = 0;
    while (trailing < moves.size() && moves[moves.size() - 1 - trailing].first == face){
        trailing++;
    }
    const MapView& v = engine.view(m);
    auto seen_by = [&](int x, int y){
        std::set<std::string> keys;
        if (const auto* sight = v.sight(x, y)){
            for (const SightEntry& s : *sight){
                if (!s.predictable){
                    keys.insert(s.key);
                }
            }
        }
        return keys;
    };
    const std::set<std::string> only{target_key};
    int back = 0;
    while ((size_t)back < trailing && seen_by(gx - dx * (back + 1), gy - dy * (back + 1)) == only){
        back++;
    }
    if (back == 0){
        return std::nullopt;
    }
    {
        std::set<std::string> here = seen_by(gx, gy);
        here.erase(target_key);
        if (!here.empty()){
            return std::nullopt;
        }
    }
    size_t n = std::min((size_t)back + 1, moves.size());
    for (size_t i = moves.size() - n; i < moves.size(); i++){
        if (moves[i].second != RunKind::WALK && moves[i].second != RunKind::CHECKED_TRAINER){
            return std::nullopt;
        }
        moves[i].second = RunKind::APPROACH;
    }
    std::vector<StoryRunData> runs;
    for (const auto& mv : moves){
        if (!runs.empty() && runs.back().dir == mv.first && runs.back().kind == mv.second){
            runs.back().count++;
        }else{
            runs.push_back(StoryRunData{mv.first, 1, mv.second});
        }
    }
    leg.runs = std::move(runs);
    return Approach{Point(m.id, gx - dx * back, gy - dy * back), face, back};
}

void Builder::emit_back(const Approach& a, const std::string& label, Steps& out){
    const std::string mid = std::get<0>(a.p);
    int px = std::get<1>(a.p);
    int py = std::get<2>(a.p);
    Leg leg = new_leg(label + "_Back");
    leg.runs.push_back(StoryRunData{opposite(a.face), a.back, RunKind::BACK});
    leg.points.push_back(a.p);
    close_leg(leg, out);
    pos = Pos{mid, px, py, opposite(a.face)};
    auto& blocked = state.extra_blocked[mid];
    for (int k = 1; k <= a.back; k++){
        blocked.emplace(px + DX[a.face] * k, py + DY[a.face] * k);
    }
    engine.invalidate();
}



}
}
