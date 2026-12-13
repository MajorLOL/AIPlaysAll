/*  FRLG Story Generator: the story builder (Fly, ESCAPE ROPE, MAX REPEL, targets)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <regex>
#include "Story.h"
#include "StoryUtil.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{

using namespace StoryUtil;


namespace{

//  KantoFlyLocation (PokemonFRLG_Navigation.h) in its order: the heal
//  location Fly lands on, and the flag that makes it a destination on the
//  Fly map (region_map.c, GetMapsecType()).
const std::pair<const char*, const char*> KANTO_FLY[] = {
    {"HEAL_LOCATION_PALLET_TOWN", "FLAG_WORLD_MAP_PALLET_TOWN"},
    {"HEAL_LOCATION_VIRIDIAN_CITY", "FLAG_WORLD_MAP_VIRIDIAN_CITY"},
    {"HEAL_LOCATION_PEWTER_CITY", "FLAG_WORLD_MAP_PEWTER_CITY"},
    {"HEAL_LOCATION_ROUTE4", "FLAG_WORLD_MAP_ROUTE4_POKEMON_CENTER_1F"},
    {"HEAL_LOCATION_CERULEAN_CITY", "FLAG_WORLD_MAP_CERULEAN_CITY"},
    {"HEAL_LOCATION_VERMILION_CITY", "FLAG_WORLD_MAP_VERMILION_CITY"},
    {"HEAL_LOCATION_ROUTE10", "FLAG_WORLD_MAP_ROUTE10_POKEMON_CENTER_1F"},
    {"HEAL_LOCATION_LAVENDER_TOWN", "FLAG_WORLD_MAP_LAVENDER_TOWN"},
    {"HEAL_LOCATION_CELADON_CITY", "FLAG_WORLD_MAP_CELADON_CITY"},
    {"HEAL_LOCATION_SAFFRON_CITY", "FLAG_WORLD_MAP_SAFFRON_CITY"},
    {"HEAL_LOCATION_FUCHSIA_CITY", "FLAG_WORLD_MAP_FUCHSIA_CITY"},
    {"HEAL_LOCATION_CINNABAR_ISLAND", "FLAG_WORLD_MAP_CINNABAR_ISLAND"},
    {"HEAL_LOCATION_INDIGO_PLATEAU", "FLAG_WORLD_MAP_INDIGO_PLATEAU_EXTERIOR"},
};

//  Opening the Fly map, the flight and the landing (see story.py).
constexpr double COST_FLY = 60.0;
constexpr double FLY_MARGIN = 20.0;
//  The bag, the spin out and in.
constexpr double COST_ROPE = 60.0;
constexpr double ROPE_MARGIN = 30.0;
constexpr double REPEL_MIN_BATTLES = 2.0;
constexpr int REPEL_STEPS = 250;
constexpr int REPEL_AFTER = 5;

bool fly_map_type(const std::string& t){
    return t == "MAP_TYPE_TOWN" || t == "MAP_TYPE_CITY" || t == "MAP_TYPE_ROUTE" || t == "MAP_TYPE_OCEAN_ROUTE";
}
bool repel_step_kind(EdgeKind k){
    switch (k){
    case EdgeKind::WALK: case EdgeKind::SURF: case EdgeKind::JUMP: case EdgeKind::CUT:
    case EdgeKind::SMASH: case EdgeKind::ITEM: case EdgeKind::DOOR:
        return true;
    default:
        return false;
    }
}

}


const std::vector<Builder::FlyPlace>& Builder::fly_data() const{
    static std::vector<FlyPlace> cache;
    if (cache.empty()){
        Json hl = Json::parse(read_file(join_path(d.root(), "src/data/heal_locations.json")));
        std::map<std::string, const Json*> by_id;
        for (const Json& h : hl.get("heal_locations")->items()){
            by_id[h.get("id")->as_string()] = &h;
        }
        for (const auto& kf : KANTO_FLY){
            const Json& h = *by_id.at(kf.first);
            cache.push_back(FlyPlace{
                h.get("map")->as_string(), (int)h.get("x")->as_int(), (int)h.get("y")->as_int(),
                h.get("respawn_map")->as_string(), kf.second,
            });
        }
    }
    return cache;
}

const std::map<std::string, std::string>& Builder::worldmap_flags() const{
    static std::map<std::string, std::string> cache;
    static bool done = false;
    if (!done){
        static const std::regex re(R"(setworldmapflag\s+(FLAG_WORLD_MAP_\w+))");
        for (const auto& m : d.maps()){
            std::string p = join_path(join_path(join_path(d.root(), "data/maps"), m->folder), "scripts.inc");
            if (!file_exists(p)){
                continue;
            }
            std::string text = read_file(p);
            std::smatch mm;
            if (std::regex_search(text, mm, re)){
                cache[m->id] = mm[1].str();
            }
        }
        done = true;
    }
    return cache;
}

void Builder::note_visited(const Leg& leg){
    const auto& flags = worldmap_flags();
    for (const Point& p : leg.points){
        auto it = flags.find(std::get<0>(p));
        if (it != flags.end()){
            state.flags.insert(it->second);
        }
    }
}

std::optional<int> Builder::fly_destination(const std::string* pc_map_id, int index) const{
    if (!state.ability("fly") || state.flags.count("FLAG_BADGE03_GET") == 0){
        return std::nullopt;
    }
    const auto& data = fly_data();
    for (size_t i = 0; i < data.size(); i++){
        if ((index >= 0 && (int)i == index) || (pc_map_id != nullptr && data[i].respawn_map == *pc_map_id)){
            if (state.flags.count(data[i].flag)){
                return (int)i;
            }
            return std::nullopt;
        }
    }
    return std::nullopt;
}

bool Builder::in_kanto(const std::string& map_id) const{
    static std::set<std::string> mapsecs;
    if (mapsecs.empty()){
        std::string text = read_file(join_path(d.root(), "src/data/region_map/region_map_layout_kanto.h"));
        size_t p = 0;
        while ((p = text.find("MAPSEC_", p)) != std::string::npos){
            size_t e = p + 7;
            while (e < text.size() && is_word(text[e])){
                e++;
            }
            if (e > p + 7){
                mapsecs.insert(text.substr(p, e - p));
                p = e;
            }else{
                p += 7;
            }
        }
        mapsecs.erase("MAPSEC_NONE");
    }
    return mapsecs.count(d.map(map_id).mapsec) != 0;
}

std::set<std::string> Builder::outdoor_maps() const{
    std::set<std::string> out;
    for (const auto& m : d.maps()){
        if (fly_map_type(m->map_type)){
            out.insert(m->id);
        }
    }
    return out;
}

std::optional<double> Builder::route_cost(const Target& goals) const{
    auto r = route_to(node(), goals, pos.f);
    if (!r){
        return std::nullopt;
    }
    double total = 0;
    for (const RouteStep& s : *r){
        total += s.edge.cost;
    }
    return total;
}

bool Builder::fly(int index, const std::string& label, Steps& out, const Target* goals, bool force){
    if (surfing || !in_kanto(pos.map)){
        return false;
    }
    const FlyPlace& h = fly_data()[(size_t)index];
    if (pos.map == h.map && !force){
        return false;
    }
    Target outdoor = Target::of_maps(outdoor_maps());
    bool here = fly_map_type(d.map(pos.map).map_type);
    double exit_cost = 0.0;
    if (!here){
        auto c = route_cost(outdoor);
        if (!c){
            return false;
        }
        exit_cost = *c;
    }
    if (goals != nullptr){
        auto walk = route_cost(*goals);
        Pos saved = pos;
        pos = Pos{h.map, h.x, h.y, DOWN};
        auto after = route_cost(*goals);
        pos = saved;
        if (!after || (walk && *walk <= exit_cost + COST_FLY + *after + FLY_MARGIN)){
            return false;
        }
    }
    if (!here){
        walk_to(outdoor, label + "_Out", out);
    }
    out.push_back(obj({{"type", "FLY"}, {"label", label + "_Fly"}, {"p0", index}, {"p1", state.fly_slot}, {"text", h.map}}));
    leave_map(pos.map);
    pos = Pos{h.map, h.x, h.y, DOWN};
    surfing = false;
    return true;
}

std::optional<double> Builder::cost_from(const Pos& p, const Target& goals, bool s){
    Pos saved_pos = pos;
    bool saved_surf = surfing;
    pos = p;
    surfing = s;
    std::optional<double> c;
    try{
        c = route_cost(goals);
    }catch (...){
        pos = saved_pos;
        surfing = saved_surf;
        throw;
    }
    pos = saved_pos;
    surfing = saved_surf;
    return c;
}

std::optional<std::pair<double, int>> Builder::fly_option(const Target& goals){
    if (surfing || !state.ability("fly") || state.flags.count("FLAG_BADGE03_GET") == 0 || !in_kanto(pos.map)){
        return std::nullopt;
    }
    double exit_cost = 0.0;
    if (!fly_map_type(d.map(pos.map).map_type)){
        auto c = route_cost(Target::of_maps(outdoor_maps()));
        if (!c){
            return std::nullopt;
        }
        exit_cost = *c;
    }
    //  Only the towns nearest the goals.
    std::map<std::string, int> hops = map_hops(goals);
    const auto& data = fly_data();
    std::vector<std::pair<int, int>> candidates;
    for (size_t i = 0; i < data.size(); i++){
        if (state.flags.count(data[i].flag) && data[i].map != pos.map){
            auto it = hops.find(data[i].map);
            candidates.emplace_back(it == hops.end() ? 99 : it->second, (int)i);
        }
    }
    if (candidates.empty()){
        return std::nullopt;
    }
    int nearest = candidates[0].first;
    for (const auto& c : candidates){
        nearest = std::min(nearest, c.first);
    }
    std::vector<std::pair<int, int>> near;
    for (const auto& c : candidates){
        if (c.first <= nearest + 1){
            near.push_back(c);
        }
    }
    std::sort(near.begin(), near.end());
    if (near.size() > 3){
        near.resize(3);
    }
    std::optional<std::pair<double, int>> best;
    for (const auto& c : near){
        const FlyPlace& h = data[(size_t)c.second];
        auto after = cost_from(Pos{h.map, h.x, h.y, DOWN}, goals);
        if (!after){
            continue;
        }
        double total = exit_cost + COST_FLY + *after;
        if (!best || total < best->first){
            best = std::make_pair(total, c.second);
        }
    }
    return best;
}

std::optional<double> Builder::rope_option(const Target& goals){
    auto it = state.items.find("ESCAPE_ROPE");
    int64_t ropes = it == state.items.end() ? 0 : it->second;
    const char* unlimited = std::getenv("STORY_ROPES_UNLIMITED");
    if (ropes <= 0 && (unlimited == nullptr || unlimited[0] == 0)){
        return std::nullopt;
    }
    if (!d.map(pos.map).allow_escaping || !state.has_escape){
        return std::nullopt;
    }
    //  Only to leave: not to a goal in a cave or building of that kind.
    std::set<std::string> goal_maps;
    if (goals.by_map){
        goal_maps = goals.maps;
    }else{
        for (const Point& p : goals.tiles){
            goal_maps.insert(std::get<0>(p));
        }
    }
    for (const std::string& m : goal_maps){
        const MapData* mp = d.find(m);
        if (mp != nullptr && mp->id == m && mp->allow_escaping){
            return std::nullopt;
        }
    }
    Pos landing{state.escape_map, state.escape_x, state.escape_y, DOWN};
    auto walk = cost_from(landing, goals);
    Pos saved_pos = pos;
    bool saved_surf = surfing;
    pos = landing;
    surfing = false;
    std::optional<std::pair<double, int>> fo;
    try{
        fo = fly_option(goals);
    }catch (...){
        pos = saved_pos;
        surfing = saved_surf;
        throw;
    }
    pos = saved_pos;
    surfing = saved_surf;
    std::vector<double> options;
    if (walk){
        options.push_back(*walk);
    }
    if (fo){
        options.push_back(fo->first + FLY_MARGIN);
    }
    if (options.empty()){
        return std::nullopt;
    }
    return COST_ROPE + *std::min_element(options.begin(), options.end());
}

void Builder::shortcuts(const Target& goals, const std::string& label, Steps& out){
    auto walk = route_cost(goals);
    double least = std::min(COST_FLY + FLY_MARGIN, COST_ROPE + ROPE_MARGIN);
    if (!walk || *walk > least){
        auto fo = fly_option(goals);
        auto ro = rope_option(goals);
        const double inf = std::numeric_limits<double>::infinity();
        double w = walk ? *walk : inf;
        double fly_total = fo ? fo->first + FLY_MARGIN : inf;
        double rope_total = ro ? *ro + ROPE_MARGIN : inf;
        if (rope_total < w && rope_total <= fly_total){
            use_rope(label, out);
            shortcut_log.push_back(Shortcut{segment_id, label, "ESCAPE ROPE", w - *ro});
            //  Fly from where it went?
            shortcuts(goals, label, out);
            return;
        }
        if (fly_total < w){
            Pos before = pos;
            if (fly(fo->second, label, out)){
                shortcut_log.push_back(Shortcut{segment_id, label, "FLY from " + before.map, w - fo->first});
            }
        }
    }
}

std::map<std::string, int> Builder::map_hops(const Target& goals) const{
    static std::map<std::string, std::set<std::string>> graph;
    static bool done = false;
    if (!done){
        for (const auto& m : d.maps()){
            auto link = [&](const std::string& other){
                const MapData* o = d.find(other);
                if (o != nullptr && o->id == other){
                    graph[m->id].insert(other);
                    graph[other].insert(m->id);
                }
            };
            for (const Connection& c : m->connections){
                link(c.map);
            }
            for (const Warp& w : m->warps){
                link(w.dest_map);
            }
        }
        done = true;
    }
    std::set<std::string> start;
    if (goals.by_map){
        start = goals.maps;
    }else{
        for (const Point& p : goals.tiles){
            start.insert(std::get<0>(p));
        }
    }
    std::map<std::string, int> dist;
    std::vector<std::string> frontier;
    for (const std::string& m : start){
        dist[m] = 0;
        frontier.push_back(m);
    }
    while (!frontier.empty()){
        std::vector<std::string> next;
        for (const std::string& m : frontier){
            auto it = graph.find(m);
            if (it == graph.end()){
                continue;
            }
            for (const std::string& o : it->second){
                if (dist.count(o) == 0){
                    dist[o] = dist[m] + 1;
                    next.push_back(o);
                }
            }
        }
        frontier = std::move(next);
    }
    return dist;
}

void Builder::use_rope(const std::string& label, Steps& out){
    Point to(state.escape_map, state.escape_x, state.escape_y);
    //  The way out on foot to where the rope goes, for a bag without an
    //  ESCAPE ROPE: planned on a copy of the state.
    Steps alt;
    WorldState saved_state = state;
    Pos saved_pos = pos;
    bool saved_surf = surfing;
    auto saved_came = maybe_came;
    auto saved_at = maybe_at;
    bool saved_has_strength = has_strength_used;
    std::string saved_strength_map = strength_map;
    size_t saved_strength_legs = strength_legs;
    engine.invalidate();
    bool ok;
    try{
        walk_to(Target({to}), label + "_WalkOut", alt);
        ok = true;
        for (const Json& s : alt){
            const std::string& t = type_of(s);
            if (t != "WALK" && t != "WAIT" && t != "TALK_YES" && t != "TALK"){
                ok = false;
            }
            if (t == "TALK"){
                const std::string& l = s.get("label")->as_string();
                if (!starts_with(l, "Pick up item") && !starts_with(l, "Card Key door")){
                    ok = false;
                }
            }
        }
    }catch (StoryError&){
        ok = false;
    }catch (EngineError&){
        ok = false;
    }
    state = saved_state;
    pos = saved_pos;
    surfing = saved_surf;
    maybe_came = saved_came;
    maybe_at = saved_at;
    has_strength_used = saved_has_strength;
    strength_map = saved_strength_map;
    strength_legs = saved_strength_legs;
    engine.invalidate();
    if (!ok){
        alt.clear();
    }
    out.push_back(obj({{"type", "ESCAPE_ROPE"}, {"label", label + "_EscapeRope"}, {"p0", (int)alt.size()}}));
    extend(out, alt);
    state.items["ESCAPE_ROPE"] -= 1;
    leave_map(pos.map);
    //  The spin in ends facing down (ResetInitialPlayerAvatarState()).
    pos = Pos{state.escape_map, state.escape_x, state.escape_y, DOWN};
    surfing = false;
}

double Builder::wild_odds(const Edge& edge, const Node& n) const{
    EdgeKind k = edge.kind;
    if (!repel_step_kind(k)){
        return 0.0;
    }
    double odds = 0.0;
    const std::string mid = map_of(n);
    if (engine.tile_risk(engine.view(n.map), n.x, n.y, k == EdgeKind::SURF, 0) & RISK_ENCOUNTER){
        const auto& rates = k == EdgeKind::SURF ? gd.water_rate : gd.land_rate;
        auto it = rates.find(mid);
        odds = (it == rates.end() ? 0 : it->second) / 100.0;
    }
    if (k == EdgeKind::SMASH){
        auto it = gd.rock_rate.find(mid);
        odds += (it == gd.rock_rate.end() ? 0 : it->second) / 100.0;
    }
    return odds;
}

std::optional<Builder::RepelPlan> Builder::repel_plan(const std::vector<RouteStep>& route, bool may_use) const{
    size_t n = route.size();
    int64_t left = state.repel_left;
    std::vector<int> counted(n);
    for (size_t i = 0; i < n; i++){
        counted[i] = repel_step_kind(route[i].edge.kind) ? 1 : 0;
    }
    auto standing = [&](size_t c){
        if (c == 0){
            return !surfing;
        }
        const Edge& e = route[c - 1].edge;
        const Node& nd = route[c - 1].node;
        switch (e.kind){
        case EdgeKind::WALK: case EdgeKind::JUMP: case EdgeKind::DISMOUNT: case EdgeKind::CUT:
        case EdgeKind::SMASH: case EdgeKind::ITEM: case EdgeKind::DOOR:
            break;
        default:
            return false;
        }
        return !nd.surf && !(e.risk & RISK_TRAINER);
    };
    if (left > REPEL_MARGIN){
        int64_t steps = 0;
        for (size_t i = 0; i < n; i++){
            steps += counted[i];
            if (steps >= left - REPEL_MARGIN && standing(i + 1)){
                for (size_t j = i + 1; j < n; j++){
                    if (wild_odds(route[j].edge, route[j].node) > 0){
                        return RepelPlan{false, i + 1, 0};
                    }
                }
                break;
            }
        }
        return std::nullopt;
    }
    const char* unlimited = std::getenv("STORY_REPELS_UNLIMITED");
    int64_t have;
    if (unlimited != nullptr && unlimited[0] != 0){
        have = 99;
    }else{
        auto it = state.items.find("MAX_REPEL");
        have = it == state.items.end() ? 0 : it->second;
    }
    if (!may_use || !postgame || segment_no_repel || have <= 0 || n == 0){
        return std::nullopt;
    }
    bool land_only = gd.land_encounters.count(map_of(route.back().node)) != 0;
    std::vector<double> odds(n);
    for (size_t i = 0; i < n; i++){
        odds[i] = (land_only && route[i].edge.kind == EdgeKind::SURF) ? 0.0 : wild_odds(route[i].edge, route[i].node);
    }
    std::vector<int> steps_before(n + 1, 0);
    std::vector<double> odds_before(n + 1, 0.0);
    for (size_t i = 0; i < n; i++){
        steps_before[i + 1] = steps_before[i] + counted[i];
        odds_before[i + 1] = odds_before[i] + odds[i];
    }
    const int lasts = REPEL_STEPS - REPEL_MARGIN - 1;
    auto saved_from = [&](size_t c){
        size_t end = c;
        while (end < n && steps_before[end + 1] - steps_before[c] <= lasts){
            end++;
        }
        return odds_before[end] - odds_before[c];
    };
    //  Not before the one that is on (its last steps) is over for sure.
    int64_t wait = std::max<int64_t>(0, left + REPEL_AFTER);
    std::vector<size_t> spots;
    for (size_t c = 0; c < n; c++){
        if (steps_before[c] >= wait && standing(c)){
            spots.push_back(c);
        }
    }
    if (spots.empty()){
        return std::nullopt;
    }
    std::map<size_t, double> save;
    double most = 0;
    bool first_one = true;
    for (size_t c : spots){
        double s = saved_from(c);
        save[c] = s;
        if (first_one || s > most){
            most = s;
            first_one = false;
        }
    }
    if (most < REPEL_MIN_BATTLES){
        return std::nullopt;
    }
    size_t risky0 = n;
    for (size_t i = 0; i < n; i++){
        if (odds[i] > 0 && i >= spots[0]){
            risky0 = i;
            break;
        }
    }
    size_t first = spots[0];
    for (size_t c : spots){
        if (c <= risky0){
            first = std::max(first, c);
        }
    }
    double beyond = (odds_before[n] - odds_before[first]) - save[first];
    if (save[first] >= REPEL_MIN_BATTLES && (beyond < 1.0 || (have >= 2 && beyond >= REPEL_MIN_BATTLES))){
        return RepelPlan{true, first, save[first]};
    }
    size_t best = spots[0];
    for (size_t c : spots){
        if (save[c] >= most - 1e-9){
            best = std::max(best, c);
        }
    }
    return RepelPlan{true, best, save[best]};
}

void Builder::use_repel(const std::string& label, Steps& out, double saved){
    out.push_back(obj({{"type", "USE_REPEL"}, {"label", label + "_MaxRepel"}}));
    state.items["MAX_REPEL"] -= 1;
    state.repel_left = REPEL_STEPS;
    engine.invalidate();
    shortcut_log.push_back(Shortcut{segment_id, label, "MAX REPEL", saved});
}

void Builder::no_repel_here(const std::string& what) const{
    if (state.repel_left > 0){
        throw StoryError("A REPEL is still on (" + std::to_string(state.repel_left) + " steps) at a " + what
            + " step: no REPEL in the segment(s) before it (\"no_repel\")");
    }
}

void Builder::leave_map(const std::string& map_id){
    state.extra_blocked.erase(map_id);
    state.cut_done.erase(map_id);
    state.smash_done.erase(map_id);
    state.ice_cracked.erase(map_id);
    maybe_came.erase(map_id);
    maybe_at.erase(map_id);
    engine.invalidate();
}


//  ------------------------------------------------------------ targets
XY Builder::object_xy(const MapData& m, const std::string& key) const{
    for (const MapObject& o : state_objects(state, m)){
        if (o.key == key){
            return XY(o.x, o.y);
        }
    }
    //  Try by local id.
    for (const Json& o : m.objects.items()){
        const Json* lid = o.get("local_id");
        if (lid != nullptr && lid->is_string() && lid->as_string() == key){
            const Json* ov = nullptr;
            auto mt = state.object_overrides.find(m.id);
            if (mt != state.object_overrides.end()){
                auto it = mt->second.find(key);
                if (it != mt->second.end()){
                    ov = &it->second;
                }
            }
            const Json* x = ov != nullptr && ov->get("x") ? ov->get("x") : o.get("x");
            const Json* y = ov != nullptr && ov->get("y") ? ov->get("y") : o.get("y");
            return XY((int)x->as_int(), (int)y->as_int());
        }
    }
    throw StoryError("Object " + key + " not on " + m.id);
}

std::vector<int> Builder::sign_dirs(const MapData& m, int tx, int ty) const{
    for (const Json& e : m.bg_events.items()){
        const Json* type = e.get("type");
        if (type == nullptr || !type->is_string() || type->as_string() != "sign"){
            continue;
        }
        if (e.get("x")->as_int() != tx || e.get("y")->as_int() != ty){
            continue;
        }
        const Json* f = e.get("player_facing_dir");
        std::string fd = f != nullptr && f->is_string() ? f->as_string() : "";
        if (fd == "BG_EVENT_PLAYER_FACING_NORTH") return {UP};
        if (fd == "BG_EVENT_PLAYER_FACING_SOUTH") return {DOWN};
        if (fd == "BG_EVENT_PLAYER_FACING_EAST") return {RIGHT};
        if (fd == "BG_EVENT_PLAYER_FACING_WEST") return {LEFT};
    }
    return {};
}

Json Builder::talk_alt(const MapData& m, XY main_xy, XY alt_xy, const std::string& label) const{
    static const int CODES[4] = {1, 2, 3, 4};     //  up, down, left, right
    int px = pos.x;
    int py = pos.y;
    auto facing_to = [&](int x, int y){
        for (int dir = 0; dir < 4; dir++){
            if (XY(x + DX[dir], y + DY[dir]) == alt_xy){
                return dir;
            }
        }
        return (int)NO_DIR;
    };
    int f = facing_to(px, py);
    if (f != NO_DIR){
        return obj({{"p2", 1}, {"p3", CODES[f]}});
    }
    Node start = node();
    for (int dir = 0; dir < 4; dir++){
        int nx = px + DX[dir];
        int ny = py + DY[dir];
        if (XY(nx, ny) == main_xy || XY(nx, ny) == alt_xy || !m.in_bounds(nx, ny)){
            continue;
        }
        f = facing_to(nx, ny);
        if (f == NO_DIR){
            continue;
        }
        auto route = route_to(start, Target({Point(pos.map, nx, ny)}), pos.f);
        if (route && route->size() == 1){
            return obj({{"p2", 1}, {"p3", CODES[f]}, {"dir", dir_name(dir)}});
        }
    }
    throw StoryError(label + ": no tile next to (" + std::to_string(alt_xy.first) + ", "
        + std::to_string(alt_xy.second) + ") one step from (" + std::to_string(px) + ", " + std::to_string(py) + ")");
}

FaceMap Builder::interact_goals(const MapData& m, int tx, int ty, const std::vector<int>& only_dirs, bool counter) const{
    FaceMap goals;
    for (int dir = 0; dir < 4; dir++){
        if (!only_dirs.empty() && std::find(only_dirs.begin(), only_dirs.end(), dir) == only_dirs.end()){
            continue;
        }
        int ax = tx - DX[dir];
        int ay = ty - DY[dir];
        if (m.in_bounds(ax, ay)){
            goals[Point(m.id, ax, ay)] = dir;
        }
        if (counter){
            int ax2 = tx - 2 * DX[dir];
            int ay2 = ty - 2 * DY[dir];
            if (m.in_bounds(ax2, ay2)){
                if (d.behaviors().name(m.tile(ax, ay).behavior) == "MB_COUNTER"){
                    goals[Point(m.id, ax2, ay2)] = dir;
                }
            }
        }
    }
    return goals;
}



}
}
