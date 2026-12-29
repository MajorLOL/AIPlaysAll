/*  Sinnoh Story Generator: Diamond, played on paper
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The player walks over the real tiles, heights, warps and people of the
 *  decompilation, and every script that starts is really carried out. A
 *  command or a puzzle that is not modelled throws: nothing is assumed in
 *  silence. What is assumed, on purpose:
 *    - every battle is won, and a trainer sees in each direction he can turn to
 *    - a field move needs its HM and its badge, and no Pokemon that knows it
 *      (the way of Brilliant Diamond and Shining Pearl)
 *    - a wild battle does not happen: the wild tiles are counted instead
 *
 */

#ifndef PokemonAutomation_SinnohStoryGen_World_H
#define PokemonAutomation_SinnohStoryGen_World_H

#include "Decomp.h"
#include "Script.h"

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <ostream>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace PokemonAutomation{
namespace SinnohStoryGen{


class WorldError : public std::runtime_error{
public:
    using std::runtime_error::runtime_error;
};


enum LocalId : int{
    LOCAL_CAMERA = 0xF1,
    LOCAL_FOLLOWER = 0xF2,
    LOCAL_PLAYER = 0xFF,
};

enum class FieldMove{ Cut, RockSmash, Strength, RockClimb, Surf, Waterfall, Defog, Flash };


//  Someone or something on the map.
struct Object{
    ObjectEvent event;
    int map = 0;
    int x = 0, z = 0;
    int32_t y = 0;
    Dir facing = Dir::South;
    int movement = 0;
    bool persistent = false;
    bool invisible = false;

    //  Comes along behind the player, and is never in the way.
    bool follows() const{ return movement == 48; }
};

//  A place to stand: tile, height, on the water or not, up on a bridge or not.
struct Place{
    int x = 0, z = 0;
    int32_t y = 0;
    bool surf = false;
    bool elevated = false;
    //  How the moving parts of the map stand (gym puzzles, lifts); World_Natives.cpp.
    uint32_t parts = 0;
};


struct Battle{
    std::string kind;       //  "trainer", "double", "tag", "wild"
    std::string who;
    std::string team;
    int trainer = 0;
    int second = 0;
    int partner = 0;
    int map = 0;
    int x = 0, z = 0;
    bool asked = false;     //  Part of the story, not a trainer who saw us.
};
struct ItemGot{
    int item = 0;
    int count = 0;
    int map = 0;
};
//  What happened since the last checkpoint.
struct Journal{
    std::vector<Battle> battles;
    std::vector<ItemGot> items;
    std::map<int, int> wild_tiles;      //  Map -> steps on grass, in caves and on water
    std::vector<int> maps;              //  In the order they were entered
    std::vector<std::string> notes;
    int tiles = 0;
    int heals = 0;
    int talks = 0;
};
//  All of it in order, for the story file. The place is the player's after it.
struct Happening{
    enum Kind{
        Walk,       //  One press of the D-pad: dir; count: tiles (more: a ledge, or a slide: who 1)
        Carried,    //  A scene, Surf, Rock Climb or Waterfall moves the player: dir, count
        Push,       //  A boulder or a part of a puzzle gives way: dir
        Press,      //  Button A: who (the object, -1: a tile), dir, value: the script
        Trigger,    //  value: the script of the tiles stepped on
        Scene,      //  Starts by itself on this map: value: the script
        Warp,       //  who: its number, dir; count 1: walked against it, 0: stepped on it
        MapChange,  //  map; count 1: over the border
        Message,    //  who: the bank, value: the message
        Question,   //  who: the bank, value: the message asked, count: the answer
        Fight,      //  who: the number in World::battles()
        Item,       //  value, count
        Heal,
        Badge,      //  value
        Fly,        //  value: the map
        Fame,       //  The Hall of Fame: the end
    };
    Kind kind = Walk;
    int map = 0;
    int x = 0, z = 0;
    Dir dir = Dir::North;
    int who = -1;
    int value = 0;
    int count = 0;
    //  Where the player is after it, with the height and the water.
    Place place = {};
};
//  One tile of the way, for the guide and the checks.
struct Footstep{
    int map = 0;
    int x = 0, z = 0;
};


class World{
private:
    struct Plan;

public:
    explicit World(const Decomp& decomp, bool girl = false);

    //  The bedroom, as a new game starts.
    void new_game();
    //  Prints every script command and step that is carried out.
    void set_trace(std::ostream* out, bool commands = false){ m_trace = out; m_trace_commands = commands; }
    //  The starter (Diamond's number): 387 Turtwig, 390 Chimchar, 393 Piplup.
    void set_starter(int species){ m_starter = species; }
    int starter() const{ return m_starter; }

public:
    //  State.
    const Decomp& decomp() const{ return *m_decomp; }
    bool flag(int id) const{ return m_flags.count(id) != 0; }
    void set_flag(int id, bool on);
    int var(int id) const;
    void set_var(int id, int value);
    bool trainer_beaten(int trainer) const{ return flag(TRAINER_FLAGS + trainer); }
    bool badge(int id) const{ return m_badges.count(id) != 0; }
    int badges() const{ return static_cast<int>(m_badges.size()); }
    int item_count(int item) const;
    int party_size() const{ return m_party_size; }
    void set_party_size(int size){ m_party_size = size; }
    bool can_use(FieldMove move) const;
    bool finished() const{ return m_hall_of_fame; }
    //  On the Bicycle, and not allowed off it.
    bool cycling_road() const{ return m_forced_bike && m_bike; }

    const MapHeader& map() const{ return m_decomp->map(m_map); }
    const Place& place() const{ return m_place; }
    int x() const{ return m_place.x; }
    int z() const{ return m_place.z; }
    Dir facing() const{ return m_facing; }
    const ZoneEvents& events() const{ return m_events; }
    const std::deque<Object>& objects() const{ return m_objects; }
    const Object* find_object(int local_id) const;
    //  "OREBURGH_CITY (300, 751)"
    std::string where() const;

    Journal& journal(){ return m_journal; }
    std::vector<Footstep>& footsteps(){ return m_footsteps; }
    const std::vector<Happening>& happenings() const{ return m_happenings; }
    //  All battles since the new game.
    const std::vector<Battle>& battles() const{ return m_battles; }
    //  The scripts that ran since this was last cleared, as "map:script".
    std::set<int>& scripts_run(){ return m_scripts_run; }

public:
    //  The buttons.
    enum class Moved{ Blocked, Turned, Walked, Event, Warped };
    //  One step (or what comes of it). Turns first when needed.
    Moved press(Dir dir);
    void face(Dir dir){ m_facing = dir; }
    //  Button A. Returns the script that started, or -1.
    int interact();
    //  Runs what starts by itself: on-frame scripts, trainers who see us.
    //  True if something did.
    bool settle();

    //  What the player says in the next questions (menus and yes/no). Without
    //  one: yes, and the first line of a menu.
    void answer(int value){ m_answers.emplace_back(value); }
    size_t answers_left() const{ return m_answers.size(); }

public:
    //  Walks. They throw a WorldError when there is no way.
    struct Goal{
        std::string text;
        std::function<bool(const Place&)> here;
        //  Fires a trigger, or steps on a warp, that is otherwise avoided.
        int trigger = -1;
        int warp = -1;
    };
    //  False when something else happened on the way (a scene, another map).
    bool walk(const Goal& goal, bool replan = true);
    void walk_to(int x, int z);
    //  To any tile of a map that joins this one.
    void walk_to_map(int map);
    //  Next to a person or a thing, facing it, and A.
    void talk_to(int local_id);
    void talk_to_tile(int x, int z);
    //  Onto the tiles of a trigger of this map.
    void step_on_trigger(int script);
    //  Through a warp of this map, by its number.
    void enter_warp(size_t index);
    //  Through the nearest warp that leads to a map.
    void enter(int map);
    //  Can the player get next to it, or onto it?
    bool can_reach(const Goal& goal) const;
    //  How many tiles away, or -1.
    int distance(const Goal& goal) const;

    void run_script(int script, int talked = -1);
    void warp_to(int map, int x, int z, Dir dir);

    //  Fly to where this map's Pokemon Center or house is.
    //  Lands where the game lands; only towns where the player has been.
    void fly(int map);

public:
    //  What the D-pad would do from any place around here, as everyone and
    //  everything stands now, for the plans (Plans.cpp). The world must
    //  stay as it is, and stay there.
    class Around{
    public:
        struct Press{
            //  None: a wall. Talk: only a field move goes on from here.
            enum Kind{ None, Walk, Jump, Talk, Push } kind = None;
            Place to = {};
            int length = 1;
        };
        //  `gone`: objects that are looked through.
        explicit Around(const World& world, const std::function<bool(const Object&)>& gone = nullptr);
        ~Around();
        Around(const Around&) = delete;
        Around& operator=(const Around&) = delete;

        Press press(const Place& from, Dir dir) const;
        //  A scene waits on this tile, or it leads away.
        bool trigger_at(int x, int z) const;
        bool warp_at(int x, int z) const;

    private:
        const World& m_world;
        std::unique_ptr<Plan> m_plan;
    };
    //  A trainer who has not been beaten: the tiles he sees, and the ways he looks.
    struct Watcher{
        int trainer = 0;
        int object = 0;
        int x = 0, z = 0;
        int range = 0;
        std::vector<Dir> looks;
        std::vector<std::pair<int, int>> sees;
    };
    std::vector<Watcher> watchers() const;
    //  Called at the start of each press(), interact() and fly(), with the
    //  world as it is then.
    void watch(std::function<void(const World&)> before){ m_watch = std::move(before); }
    //  Tiles that are another way on the console than in Diamond (true: a wall),
    //  by matrix, x and z.
    using Measured = std::map<std::array<int, 3>, bool>;
    void measured(Measured tiles){ m_measured = std::make_shared<const Measured>(std::move(tiles)); }
    //  Drops what has been written down (not what is so), for a copy to keep.
    void forget_past();

public:
    //  What can be done here now: people, scenes that wait, ways out.
    void describe(std::ostream& out, bool all = true) const;

    //  For the maps and the pictures.
    int behaviour(int x, int z) const;
    bool blocked_tile(int x, int z) const;
    bool height(int x, int z, int32_t near_y, int32_t& out) const{ return height(x, z, near_y, out, m_place.parts); }
    bool height(int x, int z, int32_t near_y, int32_t& out, uint32_t parts) const;
    int header_at(int x, int z) const;
    //  Diamond's flag number of the first trainer.
    static constexpr int TRAINER_FLAGS = 1360;
    static constexpr int HIDDEN_ITEM_FLAGS = 730;

private:
    struct Step{
        enum Kind{ None, Walk, Jump, Talk, Push, Boulder } kind = None;
        Place to;
        int cost = 1;
        //  Every tile that is touched on the way (a slide over ice).
        int length = 1;
    };
    struct PathStep{
        Dir dir = Dir::North;
        Step::Kind kind = Step::None;
        Place to;
    };
    struct ObjectSpot{
        int32_t y;
        int index;          //  In m_objects, or -1: of a map next to this one
        int script;
        int gfx;
    };

    //  Moving.
    bool path_free(const Place& from, Dir dir, const Object* self) const;
    bool object_at(int x, int z, int32_t y, const Object* self) const;
    Step next_step(const Plan& plan, const Place& from, Dir dir) const;
    bool make_path(const Goal& goal, std::vector<PathStep>& path, int* cost) const;
    //  With boulders pushed aside (Strength), when there is no other way.
    bool make_boulder_path(const Goal& goal, std::vector<PathStep>& path, int* cost) const;
    void prepare_plan(Plan& plan, const Goal& goal) const;
    std::vector<std::pair<int, int>> sight_of(const Object& object) const;
    std::vector<Dir> looks(const Object& object) const;
    int warp_at(int x, int z) const;
    bool after_step();                  //  Triggers and warps; true if something happened
    void follow_warp(size_t index, Dir dir);
    void change_map(int map, int x, int z, Dir dir, bool by_warp);
    void cross_border(int map);
    void load_events(int map);
    void create_objects();
    void refresh_after_battle();
    bool trainer_attacks();
    void followers_to(const Place& place);
    void set_object_place(Object& object, int x, int z, int32_t y);
    Object* object(int local_id);
    Object* add_object(int local_id);
    int trainer_of(const Object& object) const;

    //  Scripts.
    struct Context{
        const Bytes* file = nullptr;
        int messages = 0;
        size_t at = 0;
        std::vector<size_t> calls;
        int compare = 1;
        int depth = 0;
    };
    void execute(Context& context);
    void run_common(int script, int depth);
    void run_init(int script);
    //  A command that is not about the flow of the script.
    void command(Context& context, const Instruction& instruction);
    bool command_gym(const Instruction& instruction);
    //  A part of the puzzle stands on this tile.
    bool parts_block(const Place& from, int x, int z) const;
    //  A floor that moves.
    bool parts_height(int x, int z, uint32_t parts, int32_t& y) const;
    //  Canalave: whether there is a floor to stand on at this height.
    bool parts_floor(int x, int z, int32_t y) const;
    //  A part gives way when the player walks into it, or moves with the player.
    bool parts_push(const Place& from, Dir dir, Place& to) const;
    //  Stepping here moves the parts (and the player, on a lift).
    bool parts_step(Place& place) const;
    int value(int64_t arg) const;
    void apply_movement(int target, const std::vector<MovementStep>& steps);
    void ride(FieldMove move);
    void active_move(const Instruction& instruction, bool& state);
    bool has_move(int move) const;
    int trainer_of_script(int script) const;
    bool is_double(int trainer) const;
    int approaching_trainer(int index) const;
    void approach(int index);
    int floors_above() const;
    Happening& happened(Happening::Kind kind, int value = 0, int count = 0, int who = -1);
    int next_answer(int fallback);
    void show_menu(int destination);
    std::string message_text(const Context& context, int index) const;
    void add_item(int item, int count);
    void trainer_battle(int trainer, int second, int partner);
    std::string team_of(int trainer) const;
    std::string name_of(int trainer) const;
    void wild_battle(const std::string& kind, int species, int level);
    void note(const std::string& text);
    [[noreturn]] void not_modelled(const Instruction& instruction, const std::string& why = "") const;

private:
    const Decomp* m_decomp;
    std::function<void(const World&)> m_watch;
    std::shared_ptr<const Measured> m_measured;
    std::ostream* m_trace = nullptr;
    bool m_trace_commands = false;
    bool m_girl;

    std::set<int> m_flags;
    std::map<int, int> m_vars;
    std::map<int, int> m_items;
    std::set<int> m_badges;
    std::set<int> m_poketch_apps;
    int m_money = 3000;
    int m_party_size = 0;
    int m_starter = 390;
    std::set<int> m_species;            //  What the party has (as given by scripts)
    bool m_pokedex = false;
    bool m_national_dex = false;
    bool m_poketch = false;
    bool m_running_shoes = false;
    bool m_hall_of_fame = false;
    bool m_partner = false;
    bool m_strength = false;
    bool m_defog = false;
    bool m_flash = false;
    bool m_bike = false;
    bool m_forced_bike = false;

    int m_map = -1;
    int m_matrix = -1;
    int m_previous_map = -1;
    std::set<int> m_visited;            //  maps where the player has been (Fly)
    Place m_place;
    Dir m_facing = Dir::North;
    ZoneEvents m_events;                //  Of this map, as its scripts changed them
    std::deque<Object> m_objects;

    //  Where a warp without a place of its own leads back to.
    struct Location{
        int map = -1;
        int warp = -1;
        int x = 0, z = 0;
        Dir dir = Dir::South;
    };
    Location m_special;
    int m_warps_taken = 0;
    Location m_entrance;

    int m_talked = -1;
    int m_approaching[2] = {-1, -1};
    std::vector<int> m_menu;
    int m_menu_var = 0x800C;
    int m_script = -1;                  //  The one that runs, not the common ones it calls
    bool m_border_after_script = false;
    std::deque<int> m_answers;
    int m_running = 0;                  //  Scripts within scripts
    std::set<int> m_scripts_run;

    //  Which puzzle of native code this map has (World_Natives.cpp).
    enum class Puzzle{ None, Pastoria, Hearthome, Canalave, Veilstone, Sunyshore, Lift };
    Puzzle m_puzzle = Puzzle::None;
    int m_puzzle_room = 0;

    Journal m_journal;
    std::vector<Footstep> m_footsteps;
    std::vector<Happening> m_happenings;
    std::vector<Battle> m_battles;
    int m_bank = 0;             //  The last message
    int m_message = 0;
};


}
}
#endif
