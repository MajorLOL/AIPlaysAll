/*  FRLG Story Generator: the story builder
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The C++ form of the former Python generator's story.py:
 *  turns the story spec (Spec.h) into the concrete steps of the C++ program,
 *  legs of runs over the map, battles, talks, saves. It keeps the world
 *  state and the player position across the segments, plans the trainer
 *  battles a route cannot avoid, Fly, ESCAPE ROPEs and MAX REPELs, and
 *  solves the boulder and switch puzzles.
 *
 *  It has to give the same story as the Python builder, leg for leg: the
 *  order in which things are tried is the same. check-story (main.cpp)
 *  holds the two side by side.
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_Story_H
#define PokemonAutomation_FRLGStoryGen_Story_H

#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <vector>
#include "Engine.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


class StoryError : public std::runtime_error{
public:
    using std::runtime_error::runtime_error;
};


//  The kinds of runs (see story.py).
enum class RunKind{
    WALK, CHECKED, CHECKED_TRAINER, JUMP, SPIN, SURF, SURF_CHECKED, DISMOUNT, SURF_BUMP, APPROACH, BACK,
};
const char* run_kind_name(RunKind kind);

struct StoryRunData{
    int dir;
    int count;
    RunKind kind;
};

//  (map, x, y)
using Point = std::tuple<std::string, int, int>;

//  The player: map, tile, facing (NO_DIR: not known).
struct Pos{
    std::string map;
    int x = 0;
    int y = 0;
    int f = NO_DIR;

    Point point() const{ return Point(map, x, y); }
    bool operator==(const Pos& p) const{ return map == p.map && x == p.x && y == p.y && f == p.f; }
    bool operator!=(const Pos& p) const{ return !(*this == p); }
};

struct Leg{
    int id = 0;
    std::string name;
    Pos start;
    std::vector<StoryRunData> runs;
    int push = NO_DIR;
    int face = NO_DIR;
    std::string end = "STOP";
    bool dark = false;
    bool dest_dark = false;
    std::string preview;            //  "" = None
    int start_facing = NO_DIR;
    std::vector<Point> points;
    std::string warp_to;            //  "" = None
    int encounter_steps = 0;
    int trainer_steps = 0;
    bool run = false;
    std::vector<bool> wall_end;
    std::vector<uint64_t> slow;

    //  As story.json has it (without "points").
    Json to_json() const;
};

//  Where a walk goes: tiles, or any tile of some maps (MapGoals).
struct Target{
    bool by_map = false;
    std::set<Point> tiles;
    std::set<std::string> maps;

    Target() = default;
    Target(std::set<Point> t) : tiles(std::move(t)) {}
    static Target of_maps(std::set<std::string> m){
        Target t;
        t.by_map = true;
        t.maps = std::move(m);
        return t;
    }
    bool contains(const Point& p) const{
        return by_map ? maps.count(std::get<0>(p)) != 0 : tiles.count(p) != 0;
    }
};

using FaceMap = std::map<Point, int>;
using Steps = std::vector<Json>;


class Builder{
public:
    Builder(const Decomp& decomp, const GameData& gamedata, std::string variant);

    //  The whole story: the segments (as story.json has them).
    const std::vector<Json>& build(const Json& spec);

    const Decomp& d;
    const GameData& gd;
    std::string variant;
    //  The Emerald builder (the former Python Emerald generate.py): its steps on
    //  top of FRLG's. Set from the decompilation's game.
    bool emerald = false;
    WorldState state;
    Engine engine;
    std::vector<Leg> legs;
    std::vector<Json> segments;
    std::vector<std::string> warnings;
    struct Shortcut{
        std::string segment;
        std::string label;
        std::string kind;
        double gain;
    };
    std::vector<Shortcut> shortcut_log;

private:
    friend struct StoryHelpers;

    //  ------------------------------------------------------------ helpers
    Json layout_tiles(const std::string& map_id, const std::string& layout_id) const;
    void set_state(const Json& change);
    Json script_tiles(const std::string& map_id, const std::string& label) const;
    Node node() const;
    Leg new_leg(const std::string& label);
    static void add_run(Leg& leg, int d, RunKind kind, int count = 1);
    bool can_run(const Leg& leg) const;
    //  Only a small circle around the player is seen on this map.
    bool is_dark(const std::string& map_id) const;
    bool is_wall(const MapData& m, int x, int y, int d) const;
    std::vector<bool> wall_ends(const Leg& leg) const;
    void close_leg(Leg& leg, Steps& out);

    //  ------------------------------------------------------------ routing
    Goals goals_of(const Target& t) const;
    std::string map_of(const Node& n) const{ return d.maps()[(size_t)n.map]->id; }
    std::optional<std::vector<RouteStep>> route_to(const Node& start, const Target& goals, int facing) const;
    struct Predicted{
        size_t i;
        std::string map;
        std::string key;
        int dir;
        int dist;
    };
    std::optional<Predicted> predicted_battle_index(const std::vector<RouteStep>& route) const;
    std::optional<Point> walk_up_conflict(const std::vector<RouteStep>& route) const;
    std::vector<RouteStep> avoid_walk_up_tiles(const Node& start, const Target& goals, std::vector<RouteStep> route);
    void check_scenes_on_the_way(const Node& start, const std::vector<RouteStep>& route, size_t count, const std::string& label);
    void second_trainers(int first_dir, Steps& out);
    void walk_to(
        const Target& goals, const std::string& label, Steps& out,
        const std::string& end_mode = "STOP", int face = NO_DIR, const FaceMap* face_map = nullptr,
        bool shortcuts = false
    );
    void emit_route(const std::vector<RouteStep>& route, size_t count, const std::string& label, Steps& out,
                    const std::string& end_mode, int face = NO_DIR);
    void make_bump(const std::string& label);
    void mark_slow_steps();
    struct Approach{
        Point p;
        int face;
        int back;
    };
    std::optional<Approach> mark_approach(const Steps& out, const MapData& m, XY target_xy, const std::string& target_key);
    std::set<Point> unseen_sides(const std::set<Point>& goals, const FaceMap& faces, const MapData& m, const std::string& target_key,
                                 const std::string& label);      //  may set engine.approached
    void emit_back(const Approach& approach, const std::string& label, Steps& out);

    //  ------------------------------------------------------------ fly
    struct FlyPlace{
        std::string map;
        int x;
        int y;
        std::string respawn_map;
        std::string flag;
    };
    const std::vector<FlyPlace>& fly_data() const;
    const std::map<std::string, std::string>& worldmap_flags() const;
    void note_visited(const Leg& leg);
    std::optional<int> fly_destination(const std::string* pc_map_id, int index) const;
    bool in_kanto(const std::string& map_id) const;
    std::optional<double> route_cost(const Target& goals) const;
    bool fly(int index, const std::string& label, Steps& out, const Target* goals = nullptr, bool force = false);
    std::optional<double> cost_from(const Pos& pos, const Target& goals, bool surfing = false);
    std::optional<std::pair<double, int>> fly_option(const Target& goals);
    std::optional<double> rope_option(const Target& goals);
    void shortcuts(const Target& goals, const std::string& label, Steps& out);
    std::map<std::string, int> map_hops(const Target& goals) const;
    void use_rope(const std::string& label, Steps& out);
    double wild_odds(const Edge& edge, const Node& node) const;
    struct RepelPlan{
        bool use;       //  false: "ends"
        size_t cut;
        double saved;
    };
    std::optional<RepelPlan> repel_plan(const std::vector<RouteStep>& route, bool may_use) const;
    void use_repel(const std::string& label, Steps& out, double saved);
    void no_repel_here(const std::string& what) const;
    void leave_map(const std::string& map_id);
    std::set<std::string> outdoor_maps() const;

    //  ------------------------------------------------------------ targets
    XY object_xy(const MapData& m, const std::string& key) const;
    std::vector<int> sign_dirs(const MapData& m, int tx, int ty) const;
    Json talk_alt(const MapData& m, XY main_xy, XY alt_xy, const std::string& label) const;
    FaceMap interact_goals(const MapData& m, int tx, int ty, const std::vector<int>& only_dirs = {}, bool counter = false) const;

    //  ------------------------------------------------------------ steps
    void run_step(const Json& step, Steps& out);
    void run_step_frlg(const Json& step, Steps& out);
    bool run_step_blocks(const Json& step, Steps& out);
    bool run_step_pc(const Json& step, Steps& out);
    bool run_step_misc(const Json& step, Steps& out);
    void oscillate(const Json& step, Steps& out);
    XY nurse_xy(const MapData& pc) const;
    std::set<Point> grass_tiles(const std::string& map_id, const Json& tiles) const;
    std::map<Point, std::pair<int, int>> grass_strips(const std::string& map_id, const Json& tiles) const;
    std::pair<std::set<Point>, std::map<Point, std::pair<int, int>>> strip_goal(const std::string& map_id, const Json& tiles) const;
    int osc_dir(const std::set<Point>& grass, const std::string& label) const;
    void grind(const Json& step, Steps& out);
    void probe(const Json& step, Steps& out);
    void switch_puzzle(const Json& step, Steps& out);
    void boulder_puzzle(const Json& step, Steps& out);
    void roam(const Json& step, Steps& out);
    void dex(const Json& step, Steps& out);
    FaceMap fish_spots(const std::string& map_id, const Json& tiles) const;
    void dex_fish(const Json& step, Steps& out);
    void dex_laps(const Json& step, Steps& out);
    void catch_step(const Json& step, Steps& out);

    //  ------------------------------------------------------------ state
    Pos pos;
    bool surfing = false;
    //  (map, number of legs then) when Strength was used.
    bool has_strength_used = false;
    std::string strength_map;
    size_t strength_legs = 0;
    int leg_counter = 0;
    std::map<std::string, std::set<std::string>> maybe_came;
    std::map<std::string, std::map<XY, std::string>> maybe_at;
    std::string segment_id;
    bool postgame = false;
    bool has_saved_consumables = false;
    std::map<std::string, int64_t> saved_items;
    //  Move -> the party slot that was taught it last.
    std::map<std::string, int64_t> taught_slots;
    int64_t saved_repel = 0;
    bool segment_no_repel = false;
};


//  Python's repr() of a few values, for the error and warning texts.
std::string pos_repr(const Pos& p);



}
}
#endif
