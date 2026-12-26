/*  FRLG Story Generator: the story builder (training, catching, puzzles, segments)
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cstdlib>
#include <deque>
#include <queue>
#include <type_traits>
#include "Story.h"
#include "StoryUtil.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{

using namespace StoryUtil;


namespace{

const char* const RODS[3] = {"OLD ROD", "GOOD ROD", "SUPER ROD"};
constexpr int FISH_EDGE = 1;

std::set<Point> keys_of(const FaceMap& fm){
    std::set<Point> out;
    for (const auto& kv : fm){
        out.insert(kv.first);
    }
    return out;
}
std::string share_text(const std::vector<std::string>& species, const GameData::Share& share){
    std::vector<std::string> parts;
    for (const std::string& slug : species){
        auto it = share.find(slug);
        if (it == share.end()){
            throw StoryError("no share for " + slug);
        }
        parts.push_back(slug + ":" + std::to_string(it->second[0]) + ":" + std::to_string(it->second[1]));
    }
    return join(parts, ",");
}
//  c["species"], or every one of the place (sorted).
template <typename Have>
std::vector<std::string> species_list(const Json& c, const Have& have){
    std::vector<std::string> out;
    const Json& sp = at(c, "species");
    if (sp.is_null()){
        for (const auto& kv : have){
            if constexpr (std::is_same_v<std::decay_t<decltype(kv)>, std::string>){
                out.push_back(kv);
            }else{
                out.push_back(kv.first);
            }
        }
        return out;
    }
    for (const Json& s : sp.items()){
        out.push_back(s.as_string());
    }
    return out;
}

}


//  ------------------------------------------------------------ grass
std::set<Point> Builder::grass_tiles(const std::string& map_id, const Json& tiles) const{
    const MapData& m = d.map(map_id);
    const MapView& v = engine.view(m);
    std::set<XY> warps;
    for (const Warp& w : m.warps){
        warps.emplace(w.x, w.y);
    }
    std::set<XY> ok;
    for (const Json& tj : tiles.items()){
        XY xy = xy_of(tj);
        int x = xy.first;
        int y = xy.second;
        if (!m.in_bounds(x, y)){
            continue;
        }
        Tile t = v.tile(x, y);
        if (t.collision || t.encounter != 1 || v.blocked(x, y) || v.has_sight(x, y) || v.trigger(x, y)){
            continue;
        }
        bool near_warp = warps.count(xy) != 0;
        for (int dir = 0; dir < 4; dir++){
            if (warps.count(XY(x + DX[dir], y + DY[dir]))){
                near_warp = true;
            }
        }
        if (near_warp){
            continue;
        }
        ok.insert(xy);
    }
    std::set<Point> out;
    for (const XY& xy : ok){
        for (int dir = 0; dir < 4; dir++){
            if (ok.count(XY(xy.first + DX[dir], xy.second + DY[dir]))){
                out.emplace(map_id, xy.first, xy.second);
                break;
            }
        }
    }
    if (out.empty()){
        throw StoryError("No usable grass on " + map_id);
    }
    return out;
}

std::map<Point, std::pair<int, int>> Builder::grass_strips(const std::string& map_id, const Json& tiles) const{
    std::set<Point> grass = grass_tiles(map_id, tiles);
    const MapData& m = d.map(map_id);
    const MapView& v = engine.view(m);
    bool dark = gd.dark_maps.count(map_id) != 0;
    auto free_tile = [&](int x, int y){
        return grass.count(Point(map_id, x, y)) && !v.has_soft(x, y) && !v.blocked(x, y) && !v.boulder(x, y)
            && v.item(x, y) == nullptr && !v.cut_tree(x, y) && !v.tile(x, y).collision;
    };
    std::map<Point, std::pair<int, int>> strips;
    for (const Point& p : grass){
        int x = std::get<1>(p);
        int y = std::get<2>(p);
        if (!free_tile(x, y)){
            continue;
        }
        Tile ref = v.tile(x, y);
        for (int dname : {(int)LEFT, (int)RIGHT, (int)UP, (int)DOWN}){
            int cap = dark ? 2 : (dname == LEFT || dname == RIGHT) ? 5 : 4;
            int n = 1;
            while (n < cap){
                int tx = x + DX[dname] * n;
                int ty = y + DY[dname] * n;
                if (!m.in_bounds(tx, ty) || !free_tile(tx, ty)){
                    break;
                }
                Tile t = v.tile(tx, ty);
                if (t.elevation != ref.elevation || t.behavior != ref.behavior){
                    break;
                }
                n++;
            }
            auto it = strips.find(p);
            if (n >= 2 && n > (it == strips.end() ? 0 : it->second.second)){
                strips[p] = std::make_pair(dname, n);
            }
        }
    }
    return strips;
}

std::pair<std::set<Point>, std::map<Point, std::pair<int, int>>> Builder::strip_goal(const std::string& map_id, const Json& tiles) const{
    auto strips = grass_strips(map_id, tiles);
    if (strips.empty()){
        return {grass_tiles(map_id, tiles), {}};
    }
    int most = 0;
    for (const auto& kv : strips){
        most = std::max(most, kv.second.second);
    }
    int best = std::min(4, most);
    std::set<Point> goal;
    for (const auto& kv : strips){
        if (kv.second.second >= best){
            goal.insert(kv.first);
        }
    }
    return {goal, strips};
}

int Builder::osc_dir(const std::set<Point>& grass, const std::string& label) const{
    std::vector<int> order;
    if (pos.f != NO_DIR){
        order.push_back(pos.f);
    }
    for (int dname : {(int)LEFT, (int)RIGHT, (int)UP, (int)DOWN}){
        order.push_back(dname);
    }
    for (int dname : order){
        int nx = pos.x + DX[dname];
        int ny = pos.y + DY[dname];
        if (grass.count(Point(pos.map, nx, ny))){
            const MapView& v = engine.view(d.map(pos.map));
            Tile t = v.tile(nx, ny);
            if (!t.collision && !v.blocked(nx, ny) && t.encounter == 1 && t.behavior == v.tile(pos.x, pos.y).behavior){
                return dname;
            }
        }
    }
    throw StoryError("No second grass tile next to " + pos_repr(pos) + " for '" + label + "'");
}


//  ------------------------------------------------------------ grind
void Builder::grind(const Json& step, Steps& out){
    const Json& g = at(step, "grind");
    std::string label = label_or(step, "Grind");
    const std::string& map_id = at(g, "map").as_string();
    std::set<Point> grass = grass_tiles(map_id, at(g, "tiles"));
    const MapData& pc = d.map(at(g, "pc").as_string());
    XY n = nurse_xy(pc);
    std::set<Point> nurse_goals = keys_of(interact_goals(pc, n.first, n.second, {UP}, true));

    if (!nurse_goals.count(pos.point())){
        walk_to(Target(nurse_goals), label + "_FirstToNurse", out);
        out.push_back(obj({
            {"type", "HEAL"}, {"label", "Heal at " + pc.name},
            {"at", {Json(pos.map), Json(pos.x), Json(pos.y), Json("up")}},
        }));
    }
    pos.f = UP;

    Steps sub;
    auto goal = strip_goal(map_id, at(g, "tiles"));
    walk_to(Target(goal.first), label + "_ToGrass", sub);
    //  Plain walking, or walking and Surf (Route 21 North).
    std::vector<int> legs_to_grass;
    if (!grind_legs(sub, legs_to_grass) || legs_to_grass.empty() || legs_to_grass.back() < 0){
        throw StoryError("Grind route to grass must be walking (and Surf): " + label);
    }
    Pos grass_pos = pos;
    int osc, length;
    auto st = goal.second.find(grass_pos.point());
    if (st != goal.second.end()){
        osc = st->second.first;
        length = st->second.second;
    }else{
        osc = osc_dir(grass, label);
        length = 2;
    }

    Steps sub2;
    walk_to(Target(nurse_goals), label + "_ToNurse", sub2);
    std::vector<int> legs_to_nurse;
    if (!grind_legs(sub2, legs_to_nurse)){
        throw StoryError("Grind route to nurse must be walking (and Surf): " + label);
    }
    Pos nurse_pos{pos.map, pos.x, pos.y, UP};
    pos = nurse_pos;

    Steps sub3;
    walk_to(Target({grass_pos.point()}), label + "_BackToGrass", sub3);
    std::vector<int> legs_back;
    if (!grind_legs(sub3, legs_back)){
        throw StoryError("Grind route back to grass must be walking (and Surf): " + label);
    }

    int64_t p3 = 0;
    if (truthy(g, "slot") || truthy(g, "raise")){
        auto it = gd.wild_max_level.find(map_id);
        p3 = it == gd.wild_max_level.end() ? 0 : it->second;
    }else{
        p3 = int_or(g, "birds_level", 0);
    }
    int64_t p4 = length | (truthy(g, "candies") ? 0x100 : 0) |
        (truthy(g, "short_skip") ? 0x200 : 0) | (truthy(g, "short_no_candies") ? 0x400 : 0) |
        (truthy(g, "birds_skip") ? 0x800 : 0) | (truthy(g, "birds_skip_short") ? 0x1000 : 0) |
        (int_or(g, "x_level", 0) << 16) | (int_or(g, "short_level", 0) << 24);
    out.push_back(obj({
        {"type", truthy(g, "raise") ? "RAISE" : "GRIND"}, {"label", label}, {"p0", at(g, "level")},
        {"p1", int_or(g, "every", 6)}, {"dir", dir_name(osc)},
        {"p2", int_or(g, "slot", -1)}, {"text", str_or(g, "line", "")},
        {"p3", p3}, {"p4", p4},
        {"legs_to_grass", int_list(legs_to_grass)}, {"legs_to_nurse", int_list(legs_to_nurse)},
        {"legs_back", int_list(legs_back)}, {"at", pos_json(nurse_pos)},
    }));
    //  The grind ends healed at the nurse.
    pos = nurse_pos;
}


//  ------------------------------------------------------------ puzzles
void Builder::probe(const Json& step, Steps& out){
    const Json& pr = at(step, "probe");
    std::string label = label_or(step, at(pr, "name").as_string());
    const MapData& m = d.map(at(pr, "map").as_string());
    XY hxy = xy_of(at(pr, "hub"));
    Point hub(m.id, hxy.first, hxy.second);
    walk_to(Target({hub}), label + "_ToHub", out);
    Pos hub_pos = pos;
    std::vector<int> to_t, back;
    const auto& targets = at(pr, "targets").items();
    for (size_t i = 0; i < targets.size(); i++){
        XY t = xy_of(targets[i]);
        pos = hub_pos;
        FaceMap gf = interact_goals(m, t.first, t.second);
        Steps sub;
        walk_to(Target(keys_of(gf)), label + "_To" + std::to_string(i + 1), sub, "STOP", NO_DIR, &gf);
        std::vector<int> l = walk_legs(sub);
        if (l.size() != 1 || sub.size() != 1){
            throw StoryError("Probe " + label + " target " + std::to_string(i + 1) + " needs exactly one plain leg");
        }
        to_t.push_back(l[0]);
        sub.clear();
        walk_to(Target({hub}), label + "_Back" + std::to_string(i + 1), sub);
        l = walk_legs(sub);
        if (l.size() > 1 || sub.size() != l.size()){
            throw StoryError("Probe " + label + " back " + std::to_string(i + 1) + " needs one plain leg");
        }
        back.push_back(l.empty() ? -1 : l[0]);
    }
    pos = hub_pos;
    out.push_back(obj({
        {"type", "PUZZLE"}, {"label", label}, {"text", at(pr, "name")},
        {"legs_to_grass", int_list(to_t)}, {"legs_to_nurse", int_list(back)}, {"legs_back", Json::array()},
    }));
}

void Builder::switch_puzzle(const Json& step, Steps& out){
    const Json& sp = at(step, "switch_puzzle");
    const std::string flag = "FLAG_POKEMON_MANSION_SWITCH_STATE";
    std::set<Point> goal_tiles;
    if (const Json* gt = sp.get("goal_tiles")){
        for (const Json& g : gt->items()){
            goal_tiles.emplace(g.items()[0].as_string(), (int)g.items()[1].as_int(), (int)g.items()[2].as_int());
        }
    }else{
        const Json& talk = at(at(sp, "goal"), "talk");
        const MapData& gm = d.map(at(talk, "map").as_string());
        XY gxy = has(talk, "xy") ? xy_of(at(talk, "xy")) : object_xy(gm, at(talk, "object").as_string());
        goal_tiles = keys_of(interact_goals(gm, gxy.first, gxy.second));
    }
    std::vector<Point> statues;
    std::set<int> allowed;
    for (const auto& kv : gd.mansion){
        allowed.insert(d.map(kv.first).index);
        for (const XY& xy : kv.second.statues){
            statues.emplace_back(kv.first, xy.first, xy.second);
        }
    }
    auto reachable = [&](const Node& n, int facing, bool flag_on, const std::set<Point>& goals){
        bool had = state.flags.count(flag) != 0;
        if (flag_on){
            state.flags.insert(flag);
        }else{
            state.flags.erase(flag);
        }
        engine.invalidate();
        auto r = engine.route(n, goals_of(Target(goals)), facing, 2000000, &allowed);
        if (had){
            state.flags.insert(flag);
        }else{
            state.flags.erase(flag);
        }
        engine.invalidate();
        return r;
    };
    struct Item{
        Node node;
        int facing;
        bool on;
        std::vector<Point> seq;
    };
    std::deque<Item> q;
    q.push_back(Item{node(), pos.f, state.flags.count(flag) != 0, {}});
    std::set<std::pair<Point, bool>> seen;
    std::optional<std::vector<Point>> found;
    while (!q.empty()){
        Item it = q.front();
        q.pop_front();
        if (reachable(it.node, it.facing, it.on, goal_tiles)){
            found = it.seq;
            break;
        }
        if (it.seq.size() >= 6){
            continue;
        }
        for (const Point& st : statues){
            const MapData& m = d.map(std::get<0>(st));
            FaceMap gf = interact_goals(m, std::get<1>(st), std::get<2>(st), sign_dirs(m, std::get<1>(st), std::get<2>(st)));
            auto r = reachable(it.node, it.facing, it.on, keys_of(gf));
            if (!r){
                continue;
            }
            Node end = r->empty() ? it.node : r->back().node;
            auto key = std::make_pair(st, !it.on);
            if (seen.count(key)){
                continue;
            }
            seen.insert(key);
            int endf = gf.at(Point(map_of(end), end.x, end.y));
            std::vector<Point> seq = it.seq;
            seq.push_back(st);
            q.push_back(Item{end, endf, !it.on, seq});
        }
    }
    if (!found){
        throw StoryError("Mansion switch puzzle has no solution");
    }
    for (const Point& st : *found){
        run_step(obj({
            {"talk", obj({{"map", std::get<0>(st)}, {"xy", {Json(std::get<1>(st)), Json(std::get<2>(st))}}, {"mode", "yes"}})},
            {"label", "MansionSwitch_" + d.map(std::get<0>(st)).name + "_" + std::to_string(std::get<1>(st)) + "_" + std::to_string(std::get<2>(st))},
        }), out);
        out.push_back(obj({{"type", "CUTSCENE"}, {"label", "Switch"}, {"p0", 1000}, {"p1", 15000}, {"text", ""}}));
        if (state.flags.count(flag)){
            set_state(obj({{"clear_flags", list1(flag)}}));
        }else{
            set_state(obj({{"flags", list1(flag)}}));
        }
    }
}


//  ------------------------------------------------------------ boulders
namespace{

using NodeKey = std::tuple<int, int, int, int, bool>;
NodeKey key_of(const Node& n){
    return NodeKey(n.map, n.x, n.y, n.elev, n.surf);
}

}

void Builder::boulder_puzzle(const Json& step, Steps& out){
    const Json& bp = at(step, "boulder");
    std::string label = label_or(step, "Boulder");
    const std::string mid = pos.map;
    const MapData& m = d.map(mid);
    std::set<XY> open_goals;
    if (const Json* o = bp.get("open_to")){
        for (const Json& p : o->items()){
            open_goals.insert(xy_of(p));
        }
    }
    bool has_target = has(bp, "target");
    int tx = 0, ty = 0;
    if (has_target){
        XY t = xy_of(at(bp, "target"));
        tx = t.first;
        ty = t.second;
    }
    bool has_origin = truthy(bp, "from");
    XY goal_origin = has_origin ? xy_of(at(bp, "from")) : XY(0, 0);

    std::map<XY, std::string> keys;
    std::set<XY> balls;
    for (const MapObject& o : state_objects(state, m)){
        if (ends_with(o.graphics, "PUSHABLE_BOULDER")){
            keys[XY(o.x, o.y)] = o.key;
        }else if (ends_with(o.graphics, "ITEM_BALL")){
            balls.emplace(o.x, o.y);
        }
    }
    std::set<XY> start_cfg;
    for (const auto& kv : keys){
        start_cfg.insert(kv.first);
    }

    //  Walk graph of this map without boulders (computed once).
    std::map<NodeKey, std::vector<Node>> graph;
    {
        MapView& v = const_cast<MapView&>(engine.view(m));
        std::vector<char> saved = v.m_boulders;
        std::fill(v.m_boulders.begin(), v.m_boulders.end(), (char)0);
        std::deque<Node> todo{node()};
        std::set<NodeKey> graph_seen{key_of(node())};
        std::vector<std::pair<Node, Edge>> next;
        while (!todo.empty()){
            Node n = todo.front();
            todo.pop_front();
            std::vector<Node> lst;
            next.clear();
            engine.edges(n, Goals(), next);
            for (const auto& ne : next){
                const Node& nn = ne.first;
                EdgeKind k = ne.second.kind;
                if (nn.map != m.index || (k != EdgeKind::WALK && k != EdgeKind::JUMP && k != EdgeKind::SMASH && k != EdgeKind::CUT)){
                    continue;
                }
                lst.push_back(nn);
                if (graph_seen.insert(key_of(nn)).second){
                    todo.push_back(nn);
                }
            }
            graph[key_of(n)] = std::move(lst);
        }
        v.m_boulders = std::move(saved);
    }
    const MapView& v0 = engine.view(m);

    auto region = [&](const std::set<XY>& cfg, const Node& start){
        std::map<NodeKey, Node> seen{{key_of(start), start}};
        std::deque<Node> q{start};
        while (!q.empty()){
            Node n = q.front();
            q.pop_front();
            auto it = graph.find(key_of(n));
            if (it == graph.end()){
                continue;
            }
            for (const Node& nn : it->second){
                if (cfg.count(XY(nn.x, nn.y)) || seen.count(key_of(nn))){
                    continue;
                }
                seen.emplace(key_of(nn), nn);
                q.push_back(nn);
            }
        }
        return seen;
    };
    auto behavior_name = [&](int x, int y){
        return d.behaviors().name(v0.tile(x, y).behavior);
    };
    auto can_push_to = [&](XY b, int dir, const std::set<XY>& cfg) -> std::optional<XY>{
        int nx = b.first + DX[dir];
        int ny = b.second + DY[dir];
        if (!m.in_bounds(nx, ny)){
            return std::nullopt;
        }
        Tile t = v0.tile(nx, ny);
        std::string beh = d.behaviors().name(t.behavior);
        if (cfg.count(XY(nx, ny)) || v0.blocked(nx, ny) || balls.count(XY(nx, ny))){
            return std::nullopt;
        }
        if (beh == "MB_FALL_WARP"){
            return XY(nx, ny);
        }
        if (t.collision || beh == "MB_CAVE_DOOR" || m.warp_at(nx, ny) >= 0){
            return std::nullopt;
        }
        int be = v0.tile(b.first, b.second).elevation;
        if (t.elevation != 0 && t.elevation != 15 && t.elevation != be && be != 0 && be != 15){
            return std::nullopt;
        }
        return XY(nx, ny);
    };

    using Plan = std::vector<std::tuple<XY, int, XY>>;
    using Origins = std::vector<std::pair<XY, XY>>;     //  sorted (position, origin)
    auto search = [&](const std::set<XY>& movable, int limit) -> std::optional<Plan>{
        auto origin_of = [](const std::map<XY, XY>& origin, XY p, XY& out_o){
            auto it = origin.find(p);
            if (it == origin.end()){
                return false;
            }
            out_o = it->second;
            return true;
        };
        auto dist = [&](const std::set<XY>& fz, const std::map<XY, XY>& origin){
            if (!open_goals.empty()){
                return 0;
            }
            int best = 99;
            bool any = false;
            for (const XY& p : fz){
                XY o;
                bool ok = origin_of(origin, p, o);
                bool counts = has_origin ? (ok && o == goal_origin) : (ok && movable.count(o));
                if (counts){
                    int dd = std::abs(p.first - tx) + std::abs(p.second - ty);
                    best = any ? std::min(best, dd) : dd;
                    any = true;
                }
            }
            return best;
        };
        struct Entry{
            int f;
            int g;
            int64_t counter;
            std::set<XY> cfg;
            Node pnode;
            Plan plan;
            Origins origins;
        };
        auto cmp = [](const Entry& a, const Entry& b){
            if (a.f != b.f) return a.f > b.f;
            if (a.g != b.g) return a.g > b.g;
            return a.counter > b.counter;
        };
        std::priority_queue<Entry, std::vector<Entry>, decltype(cmp)> heap(cmp);
        int64_t counter = 0;
        {
            Origins o;
            for (const XY& b : start_cfg){
                o.emplace_back(b, b);
            }
            heap.push(Entry{0, 0, counter, start_cfg, node(), {}, o});
        }
        std::set<std::tuple<std::set<XY>, std::tuple<int, int, int>, bool, XY>> seen;
        int expanded = 0;
        while (!heap.empty()){
            Entry e = heap.top();
            heap.pop();
            auto reg = region(e.cfg, e.pnode);
            if (!open_goals.empty()){
                for (const auto& kv : reg){
                    if (open_goals.count(XY(kv.second.x, kv.second.y))){
                        return e.plan;
                    }
                }
            }
            bool has_gpos = false;
            XY gpos(0, 0);
            if (has_origin){
                for (const auto& po : e.origins){
                    if (po.second == goal_origin){
                        gpos = po.first;
                        has_gpos = true;
                        break;
                    }
                }
            }
            std::tuple<int, int, int> low(0, 0, 0);
            bool first = true;
            for (const auto& kv : reg){
                std::tuple<int, int, int> t(kv.second.x, kv.second.y, kv.second.elev);
                if (first || t < low){
                    low = t;
                    first = false;
                }
            }
            if (!seen.emplace(e.cfg, low, has_gpos, gpos).second){
                continue;
            }
            expanded++;
            if (expanded > limit || e.plan.size() > 80){
                continue;
            }
            std::map<XY, Node> reg_xy;
            for (const auto& kv : reg){
                reg_xy.emplace(XY(kv.second.x, kv.second.y), kv.second);
            }
            std::map<XY, XY> origin(e.origins.begin(), e.origins.end());
            for (const XY& b : e.cfg){
                XY ob;
                if (!origin_of(origin, b, ob) || !movable.count(ob)){
                    continue;
                }
                for (int dir = 0; dir < 4; dir++){
                    XY pxy(b.first - DX[dir], b.second - DY[dir]);
                    auto rp = reg_xy.find(pxy);
                    if (rp == reg_xy.end()){
                        continue;
                    }
                    auto nb = can_push_to(b, dir, e.cfg);
                    if (!nb){
                        continue;
                    }
                    std::set<XY> ncfg = e.cfg;
                    ncfg.erase(b);
                    bool fell = behavior_name(nb->first, nb->second) == "MB_FALL_WARP";
                    if (!fell){
                        ncfg.insert(*nb);
                    }
                    Plan nplan = e.plan;
                    nplan.emplace_back(b, dir, *nb);
                    if (has_target && *nb == XY(tx, ty) && (!has_origin || ob == goal_origin)){
                        return nplan;
                    }
                    if (fell){
                        continue;
                    }
                    std::map<XY, XY> no = origin;
                    XY moved = no.at(b);
                    no.erase(b);
                    no[*nb] = moved;
                    int hh = dist(ncfg, no);
                    counter++;
                    heap.push(Entry{e.g + 1 + hh, e.g + 1, counter, ncfg, rp->second, nplan, Origins(no.begin(), no.end())});
                }
            }
        }
        return std::nullopt;
    };

    std::optional<Plan> found;
    if (!open_goals.empty()){
        found = search(start_cfg, 60000);
    }else if (has_origin){
        if (!start_cfg.count(goal_origin)){
            throw StoryError("No boulder at (" + std::to_string(goal_origin.first) + ", " + std::to_string(goal_origin.second)
                + ") for " + label + " on " + mid);
        }
        found = search({goal_origin}, 20000);
        if (!found || found->empty()){
            found = search(start_cfg, 200000);
        }
    }else{
        std::vector<XY> order(start_cfg.begin(), start_cfg.end());
        std::stable_sort(order.begin(), order.end(), [&](const XY& a, const XY& b){
            return std::abs(a.first - tx) + std::abs(a.second - ty) < std::abs(b.first - tx) + std::abs(b.second - ty);
        });
        for (const XY& b : order){
            found = search({b}, 20000);
            if (found && !found->empty()){
                break;
            }
        }
        if (!found){
            found = search(start_cfg, 60000);
        }
    }
    if (!found){
        throw StoryError("No boulder solution for " + label + " on " + mid);
    }

    //  Emit: walk behind the boulder, (first time) use Strength, push.
    std::map<XY, std::string> cur = keys;
    bool strength_on = false;
    if (has_strength_used && strength_map == mid){
        strength_on = true;
        for (size_t i = strength_legs; i < legs.size(); i++){
            if (!(legs[i].start.map == mid && legs[i].end != "WARP_PUSH" && legs[i].end != "WARP_STEP")){
                strength_on = false;
            }
        }
    }
    for (size_t i = 0; i < found->size(); i++){
        XY b = std::get<0>((*found)[i]);
        int dir = std::get<1>((*found)[i]);
        XY nb = std::get<2>((*found)[i]);
        std::string key = cur.at(b);
        cur.erase(b);
        XY pxy(b.first - DX[dir], b.second - DY[dir]);
        FaceMap gf{{Point(mid, pxy.first, pxy.second), dir}};
        walk_to(Target(keys_of(gf)), label + "_Push" + std::to_string(i + 1), out, "STOP", NO_DIR, &gf);
        if (!strength_on){
            out.push_back(obj({{"type", "TALK_YES"}, {"label", "Use Strength"}}));
            out.push_back(obj({{"type", "CUTSCENE"}, {"label", "Strength"}, {"p0", 1500}, {"p1", 20000}, {"text", ""}}));
            strength_on = true;
            has_strength_used = true;
            strength_map = mid;
            strength_legs = legs.size();
        }
        out.push_back(obj({{"type", "PUSH"}, {"label", std::string("Push boulder ") + dir_name(dir)}, {"text", dir_name(dir)}}));
        std::string beh = d.behaviors().name(engine.view(m).tile(nb.first, nb.second).behavior);
        if (truthy(bp, "wait_on_button") && beh == "MB_STRENGTH_BUTTON"){
            out.push_back(obj({
                {"type", "PRESS"}, {"label", label + "_Switch" + std::to_string(i + 1)}, {"text", "B"},
                {"p0", 1}, {"p1", at(bp, "wait_on_button").as_int()},
            }));
        }
        if (beh == "MB_FALL_WARP"){
            set_state(obj({{"objects", obj({{mid, obj({{key, obj({{"hidden", true}})}})}})}}));
        }else{
            set_state(obj({{"objects", obj({{mid, obj({{key, obj({{"x", nb.first}, {"y", nb.second}})}})}})}}));
            cur[nb] = key;
        }
        pos.f = dir;
    }
}


//  ------------------------------------------------------------ roam, dex, catch
void Builder::roam(const Json& step, Steps& out){
    const Json& r = at(step, "roam");
    std::string label = label_or(step, "Roam");
    const MapData& building = d.map(at(r, "building").as_string());
    const std::string& map_id = at(r, "map").as_string();
    auto goal = strip_goal(map_id, at(r, "tiles"));
    walk_to(Target(goal.first), label + "_ToGrass", out);
    Pos grass_pos = pos;
    int osc, length;
    auto st = goal.second.find(grass_pos.point());
    if (st != goal.second.end()){
        osc = st->second.first;
        length = st->second.second;
    }else{
        osc = osc_dir(grass_tiles(map_id, at(r, "tiles")), label);
        length = 2;
    }
    Steps sub;
    walk_to(Target::of_maps({building.id}), label + "_In", sub);
    std::vector<int> legs_in = walk_legs(sub);
    if (!all_walks(sub)){
        throw StoryError("Roam route into the building must be plain walking: " + label);
    }
    sub.clear();
    walk_to(Target({grass_pos.point()}), label + "_Out", sub);
    std::vector<int> legs_out = walk_legs(sub);
    if (!all_walks(sub)){
        throw StoryError("Roam route back to the grass must be plain walking: " + label);
    }
    std::vector<std::string> species;
    for (const Json& s : at(r, "species").items()){
        species.push_back(s.as_string());
    }
    out.push_back(obj({
        {"type", "ROAM"}, {"label", label}, {"text", join(species, ",")},
        {"p0", int_or(r, "per_cycle", 3)}, {"p1", int_or(r, "minutes", 300)}, {"dir", dir_name(osc)}, {"p4", length},
        {"legs_to_grass", int_list(legs_out)}, {"legs_to_nurse", int_list(legs_in)},
    }));
    pos = grass_pos;
}

void Builder::dex(const Json& step, Steps& out){
    const Json& c = at(step, "dex");
    std::string label = label_or(step, "Dex");
    if (const Json* f = c.get("fish"); f != nullptr && !f->is_null()){
        dex_fish(step, out);
        return;
    }
    if (const Json* l = c.get("laps"); l != nullptr && !l->is_null()){
        dex_laps(step, out);
        return;
    }
    const std::string& map_id = at(c, "map").as_string();
    static const std::set<std::string> NONE;
    auto ht = gd.land_slugs.find(map_id);
    const std::set<std::string>& have = ht == gd.land_slugs.end() ? NONE : ht->second;
    std::vector<std::string> species = species_list(c, have);
    if (species.empty()){
        throw StoryError(label + ": no wild Pokemon in the grass of " + map_id);
    }
    std::vector<std::string> missing;
    for (const std::string& s : species){
        if (!have.count(s)){
            missing.push_back(s);
        }
    }
    if (!missing.empty()){
        throw StoryError(label + ": not in the grass of " + map_id + ": " + join(missing, ", "));
    }
    auto goal = strip_goal(map_id, at(c, "tiles"));
    std::set<Point> target = goal.first;
    if (truthy(c, "collect") && !route_cost(Target(target))){
        std::set<Point> strip_starts;
        for (const auto& kv : goal.second){
            strip_starts.insert(kv.first);
        }
        std::set<Point> grass = grass_tiles(map_id, at(c, "tiles"));
        for (const std::set<Point>* other : {&strip_starts, &grass}){
            if (!other->empty() && route_cost(Target(*other))){
                target = *other;
                break;
            }
        }
    }
    walk_to(Target(target), label + "_ToGrass", out);
    int osc, length;
    auto st = goal.second.find(pos.point());
    if (st != goal.second.end()){
        osc = st->second.first;
        length = st->second.second;
    }else{
        osc = osc_dir(grass_tiles(map_id, at(c, "tiles")), label);
        length = 2;
    }
    static const GameData::Share NO_SHARE;
    auto sh = gd.land_share.find(map_id);
    std::string text = share_text(species, sh == gd.land_share.end() ? NO_SHARE : sh->second);
    out.push_back(obj({
        {"type", "DEX"}, {"label", label}, {"text", text},
        {"p0", int_or(c, "idle", 25)}, {"p1", int_or(c, "minutes", 30)},
        {"p2", (truthy(c, "safari") ? 1 : 0) | (truthy(c, "collect") ? 2 : 0)},
        {"p3", int_or(c, "enough", 0)}, {"dir", dir_name(osc)}, {"p4", length},
    }));
}

FaceMap Builder::fish_spots(const std::string& map_id, const Json& tiles) const{
    const MapData& m = d.map(map_id);
    const MapView& v = engine.view(m);
    std::set<XY> warps;
    for (const Warp& w : m.warps){
        warps.emplace(w.x, w.y);
    }
    FaceMap spots;
    const int edge = FISH_EDGE;
    for (const Json& tj : tiles.items()){
        XY xy = xy_of(tj);
        int x = xy.first;
        int y = xy.second;
        if (!(edge <= x && x < m.width - edge && edge <= y && y < m.height - edge)){
            continue;
        }
        Tile t = v.tile(x, y);
        if (t.collision || t.elevation != 3 || t.encounter || m.terrain(x, y)){
            continue;
        }
        if (v.blocked(x, y) || v.has_sight(x, y) || v.trigger(x, y) || v.has_soft(x, y)){
            continue;
        }
        bool near_warp = warps.count(xy) != 0;
        for (int dir = 0; dir < 4; dir++){
            if (warps.count(XY(x + DX[dir], y + DY[dir]))){
                near_warp = true;
            }
        }
        if (near_warp){
            continue;
        }
        for (int dname : {(int)UP, (int)DOWN, (int)LEFT, (int)RIGHT}){
            if (engine.is_blocked_dir(t.behavior, dname)){
                continue;
            }
            int wx = x + DX[dname];
            int wy = y + DY[dname];
            if (!m.in_bounds(wx, wy) || v.blocked(wx, wy)){
                continue;
            }
            Tile wt = v.tile(wx, wy);
            if (wt.collision || wt.elevation == 0 || wt.elevation == 3 || wt.elevation == 15 || m.terrain(wx, wy) != 2){
                continue;
            }
            if (engine.is_blocked_dir(wt.behavior, opposite(dname))){
                continue;
            }
            spots[Point(map_id, x, y)] = dname;
            break;
        }
    }
    return spots;
}

void Builder::dex_fish(const Json& step, Steps& out){
    const Json& c = at(step, "dex");
    std::string label = label_or(step, "Fish");
    int rod = (int)at(c, "fish").as_int();
    const std::string& map_id = at(c, "map").as_string();
    static const GameData::Share NO_SHARE;
    const GameData::Share* share = &NO_SHARE;
    auto mt = gd.fish_share.find(map_id);
    if (mt != gd.fish_share.end()){
        auto rt = mt->second.find(rod);
        if (rt != mt->second.end()){
            share = &rt->second;
        }
    }
    std::vector<std::string> species = species_list(c, *share);
    if (species.empty()){
        throw StoryError(label + ": nothing bites the " + RODS[rod] + " on " + map_id);
    }
    std::vector<std::string> missing;
    for (const std::string& s : species){
        if (!share->count(s)){
            missing.push_back(s);
        }
    }
    if (!missing.empty()){
        throw StoryError(label + ": not on the " + RODS[rod] + " of " + map_id + ": " + join(missing, ", "));
    }
    FaceMap spots = fish_spots(map_id, at(c, "tiles"));
    if (spots.empty()){
        throw StoryError(label + ": no tile to fish from on " + map_id);
    }
    walk_to(Target(keys_of(spots)), label + "_ToWater", out, "STOP", NO_DIR, &spots);
    auto here = spots.find(pos.point());
    if (here == spots.end() || pos.f != here->second || surfing || node().elev != 3){
        throw StoryError(label + ": the walk to the water ends at " + pos_repr(pos));
    }
    Json step_out = obj({
        {"type", "DEX"}, {"label", label}, {"text", share_text(species, *share)},
        {"p0", int_or(c, "idle", 25)}, {"p1", int_or(c, "minutes", 30)},
        {"p2", 4 | (truthy(c, "collect") ? 2 : 0) | (truthy(c, "safari") ? 1 : 0)},
        {"p3", int_or(c, "enough", 0)}, {"dir", dir_name(here->second)}, {"p4", rod},
    });
    if (truthy(c, "safari")){
        const MapData& gate = d.map(at(c, "exit").as_string());
        Pos start = pos;
        bool start_surf = surfing;
        Steps sub;
        walk_to(Target::of_maps({gate.id}), label + "_Leave", sub);
        if (!all_walks(sub) || sub.empty()){
            throw StoryError(label + ": the way out of the Safari Zone must be plain walking");
        }
        step_out["legs_to_nurse"] = int_list(walk_legs(sub));
        pos = start;
        surfing = start_surf;
    }
    out.push_back(step_out);
}

void Builder::dex_laps(const Json& step, Steps& out){
    const Json& c = at(step, "dex");
    std::string label = label_or(step, "Laps");
    std::string ground = str_or(c, "ground", "water");
    const std::string& map_id = at(c, "map").as_string();
    const auto& shares = ground == "water" ? gd.water_share : gd.rock_share;
    static const GameData::Share NO_SHARE;
    auto sh = shares.find(map_id);
    const GameData::Share& share = sh == shares.end() ? NO_SHARE : sh->second;
    std::vector<std::string> species = species_list(c, share);
    if (species.empty()){
        throw StoryError(label + ": no wild Pokemon on the " + ground + " of " + map_id);
    }
    std::vector<std::string> missing;
    for (const std::string& s : species){
        if (!share.count(s)){
            missing.push_back(s);
        }
    }
    if (!missing.empty()){
        throw StoryError(label + ": not on the " + ground + " of " + map_id + ": " + join(missing, ", "));
    }
    Pos start = pos;
    bool start_surf = surfing;
    Steps sub;
    for (const Json& s : at(c, "laps").items()){
        run_step(s, sub);
    }
    if (!(pos.map == start.map && pos.x == start.x && pos.y == start.y) || surfing != start_surf){
        throw StoryError(label + ": the lap ends at " + pos_repr(pos) + ", not " + pos_repr(start));
    }
    std::vector<std::string> other;
    for (const Json& s : sub){
        const std::string& t = type_of(s);
        if (t != "WALK" && t != "TALK_YES" && t != "WAIT"){
            other.push_back(t);
        }
    }
    if (!other.empty() || sub.empty()){
        throw StoryError(label + ": a lap is walks, YES answers and waits, not " + (other.empty() ? "nothing" : join(other, ", ")));
    }
    if (ground == "rocks"){
        auto sd = state.smash_done.find(map_id);
        if (sd != state.smash_done.end() && !sd->second.empty()){
            throw StoryError(label + ": the lap ends with rocks still smashed on " + map_id);
        }
    }
    out.push_back(obj({
        {"type", "DEX"}, {"label", label}, {"text", share_text(species, share)},
        {"p0", int_or(c, "idle", 25)}, {"p1", int_or(c, "minutes", 30)},
        {"p2", 8 | (truthy(c, "collect") ? 2 : 0)},
        {"p3", int_or(c, "enough", 0)}, {"p4", (int)sub.size()},
    }));
    extend(out, sub);
}

void Builder::catch_step(const Json& step, Steps& out){
    const Json& c = at(step, "catch");
    std::string label = label_or(step, "Catch");
    const std::string& map_id = at(c, "map").as_string();
    std::set<Point> grass = grass_tiles(map_id, at(c, "tiles"));
    auto goal = strip_goal(map_id, at(c, "tiles"));
    Steps sub;
    walk_to(Target(goal.first), label + "_ToGrass", sub);
    extend(out, sub);
    int osc, length;
    auto st = goal.second.find(pos.point());
    if (st != goal.second.end()){
        osc = st->second.first;
        length = st->second.second;
    }else{
        osc = osc_dir(grass, label);
        length = 2;
    }
    std::vector<std::string> species;
    for (const Json& s : at(c, "species").items()){
        species.push_back(s.as_string());
    }
    out.push_back(obj({
        {"type", "CATCH"}, {"label", label}, {"text", join(species, ",")}, {"p0", int_or(c, "balls", 5)},
        {"dir", dir_name(osc)}, {"p4", length},
    }));
}


//  ------------------------------------------------------------ segments
const std::vector<Json>& Builder::build(const Json& spec){
    if (const Json* init = spec.get("initial_state")){
        set_state(*init);
    }
    for (const Json& seg : at(spec, "segments").items()){
        if (const Json* vs = seg.get("variants")){
            bool in = false;
            for (const Json& v : vs->items()){
                if (v.as_string() == variant){
                    in = true;
                }
            }
            if (!in){
                continue;
            }
        }
        if (const Json* s = seg.get("start")){
            const Json* f = s->get("facing");
            pos = Pos{at(*s, "map").as_string(), (int)at(*s, "x").as_int(), (int)at(*s, "y").as_int(),
                      f == nullptr ? (int)NO_DIR : dir_of(*f)};
            surfing = false;
        }
        if (const Json* s = seg.get("state")){
            set_state(*s);
        }
        Steps out;
        Pos start_pos = pos;
        segment_id = at(seg, "id").as_string();
        segment_no_repel = truthy(seg, "no_repel");
        if (segment_no_repel && state.repel_left > 0){
            state.repel_left = 0;
            engine.invalidate();
        }
        try{
            for (const Json& step : at(seg, "steps").items()){
                run_step(step, out);
            }
        }catch (const StoryError& e){
            throw StoryError("[" + variant + " / " + segment_id + "] " + e.what());
        }catch (const EngineError& e){
            throw StoryError("[" + variant + " / " + segment_id + "] " + e.what());
        }
        bool saves = any_type(out, {"SAVE"});
        Json steps = Json::array();
        for (Json& s : out){
            steps.push_back(std::move(s));
        }
        const Json* has_dex = seg.get("has_dex");
        //  "title_for": a title of its own for some starters (what the
        //  segment does differs: C13_01 gets FLY first for Bulbasaur and
        //  Squirtle). The program and the Twitch rescue name the segment
        //  by it.
        Json seg_title = seg.get("title") ? *seg.get("title") : Json("");
        if (const Json* by = seg.get("title_for")){
            if (const Json* t = by->get(variant)){
                seg_title = *t;
            }
        }
        segments.push_back(obj({
            {"id", segment_id}, {"title", seg_title},
            {"chapter", seg.get("chapter") ? *seg.get("chapter") : Json(0)},
            {"saves", saves},
            {"has_dex", has_dex != nullptr ? *has_dex : Json(true)},
            {"steps", steps}, {"start", pos_json(start_pos)}, {"end", pos_json(pos)},
            {"notes", seg.get("notes") ? *seg.get("notes") : Json("")},
        }));
    }
    mark_slow_steps();
    return segments;
}



}
}
