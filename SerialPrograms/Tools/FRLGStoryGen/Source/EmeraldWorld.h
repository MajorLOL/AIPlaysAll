/*  FRLG Story Generator: the overworld of Pokemon Emerald, and of Ruby and
 *  Sapphire, played by inputs
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  A small model of the game's overworld: the player on the map, the people,
 *  the flags and variables, the event scripts and the trainers. It is played
 *  with the inputs a player has (walk, A, an answer) and says what happened.
 *  The rules come from the C code of pret/pokeemerald, and each one says from
 *  which function; the maps and scripts are read from the decompilation when
 *  the program runs (EmeraldScript.h). Nothing is shared with the story engine:
 *  that is the point, Replay.cpp plays the engine's story here to check it.
 *
 *  Ruby and Sapphire run on nearly the same code (pret/pokeruby). It is one
 *  model: EmeraldWorld(root, HoennGame::SAPPHIRE) reads pokeruby, runs the
 *  scripts of that version, and follows pokeruby's C code where it differs
 *  (ruby(); trainers above all). Function names in the comments are Emerald's
 *  unless a comment says otherwise; pokeruby often calls them sub_80....
 *
 *  Time does not exist here: a movement in a scene, a delay or a fade is over
 *  at once. Where the game waits for the player, wait() says for what:
 *
 *      EmeraldWorld world(root);               the start of a new game
 *                                              (Emerald; or HoennGame::RUBY)
 *      world.walk(EmeraldWorld::EAST);         one tile, a turn included
 *      world.press_a();                        talk, read, use
 *      while (world.wait() == Wait::TEXT) world.advance();
 *      if (world.wait() == Wait::QUESTION) world.answer(true);
 *      if (world.wait() == Wait::BATTLE) world.battle_result(true);
 *      for (const Event& event : world.take_events()) ...
 *
 *  What is random in the game (wandering people, wild Pokemon, calls) is not
 *  played: people stay where they start. An Event says where it could matter.
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_EmeraldWorld_H
#define PokemonAutomation_FRLGStoryGen_EmeraldWorld_H

#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "EmeraldScript.h"
#include "Json.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


class EmeraldWorld{
public:
    //  DIR_* of include/constants/global.h.
    enum Direction : int{ NO_DIRECTION = 0, SOUTH = 1, NORTH = 2, WEST = 3, EAST = 4 };
    static int dx(int direction);
    static int dy(int direction);
    static Direction opposite(int direction);
    static const char* direction_name(int direction);   //  "UP", "DOWN", "LEFT", "RIGHT"
    static Direction direction_from_name(const std::string& name);

    struct Place{
        std::string map;        //  "MAP_LITTLEROOT_TOWN"
        int x = 0;
        int y = 0;
        Direction facing = SOUTH;
    };

    //  What the game waits for.
    enum class Wait{
        NONE,           //  the player can walk
        TEXT,           //  a press (A or B) in a text box: advance()
        QUESTION,       //  a YES/NO box: answer()
        CHOICE,         //  a list: choose()
        BATTLE,         //  a battle is on: battle_result()
        SCREEN,         //  another screen (shop, clock, starter...): close_screen()
    };
    //  What came of walk().
    enum class Walk{
        MOVED,          //  one tile, or as far as the floor carried on
        JUMPED,         //  over a ledge: two tiles
        BUMPED,         //  something is in the way, nothing moved
        PUSHED,         //  a boulder moved, the player did not
        WARPED,         //  through a door, off a mat or by the tile stepped on
        BUSY,           //  a scene waits for something else, nothing done
    };

    struct Event{
        enum class Kind{
            SCENE,          //  a script started by itself: a trigger, a map's frame table, steps
            TALK,           //  a script started by A
            WARP,           //  to another place; text = from where
            CONNECTION,     //  walked onto the next map
            TRAINER,        //  a trainer saw the player
            MAY_SEE,        //  a trainer who looks around may see the player here
            BATTLE,         //  a battle starts; text = who
            BATTLE_OVER,
            QUESTION,       //  answered; text = the question and the answer
            HEAL,
            ITEM,           //  text = item and number ("ITEM_POTION x1")
            POKEMON,        //  one more in the party
            FLOOR,          //  the floor moved the player (ice, slope, current, hole)
            RANDOM,         //  the game throws a die here; text = what was taken
            NOT_MODELLED,   //  something of the game that is not played here
            PROBLEM,        //  the scripts did something this world does not know
        };
        Kind kind;
        std::string text;
        std::string script;     //  label
        Place at;               //  the player
        bool at_once = false;   //  SCENE: over in the same moment, without a word or a step
    };

    struct Object{
        int local_id = 0;
        int map = 0;
        std::string graphics;       //  "OBJ_EVENT_GFX_..."
        int x = 0;
        int y = 0;
        int home_x = 0;             //  where it was made (initialCoords)
        int home_y = 0;
        int elevation = 0;
        Direction facing = SOUTH;
        int movement_type = 0;
        int range_x = 0;
        int range_y = 0;
        int trainer_type = 0;
        int sight = 0;
        uint32_t script = 0;
        bool invisible = false;
        bool facing_locked = false;
    };

    struct Pokemon{
        int species = 0;
        int level = 0;
        bool egg = false;
        std::vector<int> moves;     //  only the ones taught here and by the scripts
    };

    struct Battle{
        enum class Kind{ TRAINER, WILD, FIRST, TUTORIAL };
        Kind kind = Kind::TRAINER;
        int trainer_a = 0;
        int trainer_b = 0;          //  0 when there is one
        bool two_trainers = false;
        bool two_pokemon = false;   //  a double battle
        int species = 0;            //  wild
        int level = 0;
    };

public:
    //  "root": pret/pokeemerald, or pret/pokeruby for the other two.
    explicit EmeraldWorld(const std::string& root, HoennGame game = HoennGame::EMERALD);
    EmeraldWorld(const EmeraldWorld&) = delete;
    EmeraldWorld& operator=(const EmeraldWorld&) = delete;

    HoennGame game() const{ return m_code.game(); }
    bool ruby() const{ return m_code.ruby(); }          //  Ruby or Sapphire

    //  src/new_game.c NewGameInitData, then the truck ride.
    void new_game(bool female = false);

    //  --- Inputs
    //  Holds the direction until one tile was walked or something is in the
    //  way; turns first when the player looks elsewhere.
    Walk walk(int direction);
    //  A short press: turns, and walks only when already facing there.
    Walk face(int direction);
    //  false when nothing happened.
    bool press_a();
    void advance();
    void answer(bool yes);
    //  B in a list is -1. Returns false when B does nothing there.
    bool choose(int index);
    //  The last battle: won, or lost (white-out).
    void battle_result(bool won);
    //  Leaves a screen: the starter's number (0-2) for "STARTER", the place in
    //  the party for a choice of Pokemon, -1 = B.
    void close_screen(int result = -1);

    //  --- What is on
    Wait wait() const{ return m_wait; }
    bool idle() const{ return m_wait == Wait::NONE && !m_script.active; }
    Place place() const;
    int elevation() const{ return m_elevation; }
    bool surfing() const{ return m_surfing; }
    //  Wait::TEXT, and what a QUESTION or CHOICE stands under: the whole text
    //  as in the source ("...\\n...\\p...{PLAYER}"), the presses left, and the
    //  pages already read.
    const std::string& text() const{ return m_text; }
    int text_page() const{ return m_text_page; }
    int text_presses() const{ return m_text_presses; }
    bool text_box() const{ return m_text_box; }         //  one is on the screen, also between waits
    int choice_list() const{ return m_choice_list; }    //  MULTI_*, -1 = made by a special
    int choice_count() const{ return m_choice_count; }  //  0 = not known
    //  Where the cursor of the list stands, and UP or DOWN in it.
    int choice_cursor() const{ return m_choice_cursor; }
    void move_cursor(int direction);
    const Battle& battle() const{ return m_battle; }
    std::string battle_name() const;                    //  "TRAINER_ROXANNE_1"
    const std::string& screen() const{ return m_screen; }
    //  The running script, or "".
    std::string script_label() const;
    std::vector<Event> take_events();

    //  --- The state
    bool flag(int id) const;
    int var(int id) const;
    bool flag(const std::string& name) const{ return flag(static_cast<int>(m_code.constant(name))); }
    int var(const std::string& name) const{ return var(static_cast<int>(m_code.constant(name))); }
    void set_flag(int id, bool on);
    void set_var(int id, int value);
    bool trainer_defeated(int trainer) const;
    int item_count(int item) const;
    void add_item(int item, int count);
    std::vector<Pokemon>& party(){ return m_party; }
    const std::vector<Pokemon>& party() const{ return m_party; }
    const std::vector<Object>& objects() const{ return m_objects; }
    std::string player_name = "PLAYER";
    //  Whether a species can learn a TM's or HM's move ("ROCK_SMASH").
    bool can_learn(int species, const std::string& move);
    //  The items that teach it: the HM, the TM, or none.
    std::vector<int> machines(const std::string& move) const;
    //  Puts the player somewhere without playing how it got there. On another
    //  map: loads it as a warp does.
    void teleport(const Place& place, bool reload = false);

    //  All flags that are on and variables that are not 0, by name, for a
    //  comparison of two moments. Temporary ones are left out.
    std::map<std::string, int> snapshot() const;

    //  --- The map
    int map_id() const{ return m_map; }
    int width() const;
    int height() const;
    int metatile_at(int x, int y) const;
    int behavior_at(int x, int y) const;
    int collision_at(int x, int y) const;       //  the collision bits
    int elevation_at(int x, int y) const;
    const std::string& map_name(int map);       //  the folder: "LittlerootTown"
    //  Primary and secondary tileset of the current map ("gTileset_General").
    std::pair<std::string, std::string> tilesets() const;
    //  Whether the RUNNING SHOES run from this tile (src/bike.c,
    //  IsRunningDisallowed); the player holds B.
    bool can_run() const;
    //  How far the player sees in the dark, in pixels around the player (200 =
    //  everything): src/field_screen_effect.c, sFlashLevelToRadius.
    int light_radius() const;
    //  Whether a step in this direction would go: src/event_object_movement.c.
    bool can_walk(int direction);
    //  Whether wild Pokemon can come on a step here (on foot).
    bool wild_pokemon_at(int x, int y) const;
    //  Someone who walks a fixed round (MOVEMENT_TYPE_WALK_SEQUENCE_*) and
    //  comes by in front of the player stands there now; "which": the first of
    //  them, the second... False: nobody does.
    bool wait_for_someone(int which = 0);
    //  Someone who wanders is there now.
    void move_object(int local_id, int x, int y);

    //  --- For a picture of the game, which this model does not have: any map
    //  as its files say ("MAP_ROUTE101"). metatile_at() has the current map as
    //  the scripts changed it, objects() the people on it.
    struct MapFiles{
        struct Side{
            Direction direction = NO_DIRECTION;
            std::string map;
            int offset = 0;
        };
        std::string folder;                 //  "data/maps/Route101"
        int width = 0;
        int height = 0;
        std::vector<uint16_t> blocks;       //  metatile (10 bits), collision (2), elevation (4)
        std::vector<uint16_t> border;       //  2 x 2 metatiles, for what is outside
        std::string primary;                //  folders of its tilesets:
        std::string secondary;              //  "data/tilesets/primary/general"
        std::vector<Side> sides;            //  the maps next door
        bool outdoors = false;              //  IsMapTypeOutdoors
        bool dark = false;                  //  needs FLASH
        int wild_rate = 0;                  //  wild Pokemon on land, 0 = none
    };
    MapFiles map_files(const std::string& map_id);
    //  Whose picture it is: "OBJ_EVENT_GFX_VAR_1" is whom the variable says
    //  (VarGetObjectEventGraphicsId; the grunts of the two teams, the rival).
    std::string graphics_of(const Object& object) const;
    //  A text with the names in it: {PLAYER}, {RIVAL}, and of Ruby and Sapphire
    //  {EVIL_TEAM}, {GOOD_LEADER}... (src/string_util.c). What a script puts in
    //  {STR_VAR_1} to _3 is not played here: these stay.
    std::string with_names(std::string words) const;

    //  --- Time, in frames (60 a second). The scripts run at once here, but
    //  what they took is added up: how long since the last take_frames(), and
    //  within that the longest part in which nothing on the screen moved. Texts
    //  are not counted (they depend on the player), nor are walks by walk().
    //  Time under an open text box does not count as still (there is something
    //  to read), nor does a faded picture (it is a pause, not an end).
    int longest_still() const{ return m_longest_still; }
    int take_frames();
    //  Each part without movement: from when (frames since the last
    //  take_frames()), and how long.
    struct Still{
        int from = 0;
        int frames = 0;
    };
    const std::vector<Still>& stills() const{ return m_stills; }
    //  The whole picture has one colour now: a scene faded it to black or
    //  white (fadescreen) and did not fade it back yet.
    bool faded() const{ return m_faded; }

    //  A trainer who turns around sees the player when he can (true), or never
    //  does (false, with a MAY_SEE event).
    bool turning_trainers_see = false;
    //  Ruby and Sapphire: how far a trainer sees. The English (and Japanese)
    //  editions have a fault there: false. The European ones look as Emerald
    //  does: true (BUGFIX_TRAINERAPPROACH, include/config.h; trainer_sees()).
    bool european_trainers = false;
    bool seen_by_other_rule();

    const EmeraldScript& code() const{ return m_code; }
    //  All scripts the game can reach on these maps ("Route104", all when
    //  empty) are read once. Returns the problems.
    std::vector<std::string> check_scripts(const std::vector<std::string>& folders, size_t& commands);
    //  Specials the scripts of these maps use that are neither played nor
    //  known to change nothing here.
    std::set<std::string> unknown_specials() const{ return m_unknown_specials; }

private:
    //  WALK_NORMAL: 16 steps of a pixel (sStepTimes).
    static constexpr int WALK_FRAMES = 16;
    //  BeginNormalPaletteFade with delay 0 (FadeScreen, WarpFadeOutScreen): 16
    //  shades, two at a time, one half of the palettes a frame.
    static constexpr int FADE_FRAMES = 17;
    //  Out, the loading of the map, in again (DoWarp, FieldCB_DefaultWarpExit).
    static constexpr int WARP_FRAMES = 2 * FADE_FRAMES + 20;
    //  StartDoorAnimationTask: a few pictures of 4 frames, src/field_door.c.
    static constexpr int DOOR_FRAMES = 17;
    //  Not from the code but rough: a normal sound effect, a fanfare (sFanfares:
    //  MUS_OBTAIN_ITEM 160), a cry.
    static constexpr int SOUND_FRAMES = 30;
    static constexpr int FANFARE_FRAMES = 160;
    static constexpr int CRY_FRAMES = 90;
    //  TrainerExclamationMark: the mark is up for about a second.
    static constexpr int EXCLAMATION_FRAMES = 60;
    //  Falling through a hole (DoFallWarp, Task_FallWarp...), roughly.
    static constexpr int FALL_FRAMES = 90;
    //  Geysers and pads: spinning out and in (src/field_screen_effect.c), roughly.
    static constexpr int PAD_FRAMES = 120;
    //  src/cable_car.c: the ride, roughly.
    static constexpr int CABLE_CAR_FRAMES = 600;
    //  PetalburgGymSlideOpenRoomDoors: five pictures, roughly.
    static constexpr int SLIDING_DOOR_FRAMES = 30;
    //  Ruby's task50_0807B6D4 (sub_807E25C): white in 6 frames, away in 160.
    static constexpr int FLASH_FRAMES = 166;
    //  The picture of the Pokemon that uses a field move, roughly.
    static constexpr int FIELD_MOVE_FRAMES = 150;

    struct WarpTo{
        int map = -1;
        int warp = -1;      //  WARP_ID_NONE
        int x = -1;
        int y = -1;
    };
    struct Template{
        int local_id = 0;
        std::string graphics;
        int x = 0;
        int y = 0;
        int elevation = 0;
        int movement_type = 0;
        int range_x = 0;
        int range_y = 0;
        int trainer_type = 0;
        int sight = 0;
        uint32_t script = 0;
        int flag = 0;
    };
    struct WarpEvent{
        int x, y, elevation, map, warp;
    };
    struct CoordEvent{
        int x, y, elevation, var, value;
        uint32_t script;
    };
    struct BgEvent{
        enum class Kind{ SIGN, HIDDEN_ITEM, SECRET_BASE };
        Kind kind;
        int x, y, elevation, facing;        //  0 = any direction
        uint32_t script;
        int item, flag;
    };
    struct Link{
        int direction;      //  CONNECTION_*: 1 south, 2 north, 3 west, 4 east, others not walked
        int map;
        int offset;
    };
    struct Layout{
        int width = 0;
        int height = 0;
        std::vector<uint16_t> blocks;
        std::string primary;
        std::string secondary;
        std::vector<uint16_t> attributes;   //  both tilesets, 512 + 512
    };
    struct Map{
        std::string id;
        std::string folder;
        int layout = 0;
        int type = 0;
        bool dark = false;          //  requires_flash
        bool running = true;        //  allow_running, which only Emerald has
        uint32_t scripts = 0;
        std::vector<Template> templates;
        std::vector<WarpEvent> warps;
        std::vector<CoordEvent> coords;
        std::vector<BgEvent> signs;
        std::vector<Link> links;
    };
    struct Context{
        bool active = false;
        uint32_t at = 0;
        uint32_t start = 0;
        std::vector<uint32_t> stack;
        uint32_t data[4] = {0, 0, 0, 0};
        int comparison = 0;
    };
    enum class Exit{ DEFAULT, STAY, LAVARIDGE_JUMP };
    enum class Collision{ NONE, OUTSIDE_RANGE, IMPASSABLE, ELEVATION, OBJECT, STOP_SURFING, LEDGE, PUSHED_BOULDER, ROTATING_GATE };
    struct Action{
        int turn = 0;       //  direction, 0 = none
        int x = 0;
        int y = 0;
        int tiles = 0;
        int frames = 1;
    };
    struct Approach{
        int local_id;
        int distance;
        int facing;
    };

    //  EmeraldWorld_Data.cpp
    void read_tables();
    Map& map(int id);
    const Layout& layout(int id);

    //  EmeraldWorld.cpp: the map and the player
    uint16_t block(int x, int y) const;
    void set_metatile(int x, int y, int metatile_and_collision);
    const Link* link(int direction, int x, int y);
    void load_objects(const Map& data);
    void spawn_objects();
    Object* object(int local_id, int on_map = -1);
    int object_at(int x, int y, int elevation, bool any_elevation = false) const;
    void remove_object(int local_id, int on_map);
    void add_object(int local_id);
    void make_object(const Template& t);
    bool on_border(int x, int y);
    Collision collision(int x, int y, int from_x, int from_y, int elevation, int direction, int self);
    Collision player_collision(int direction);
    void move_player(int direction, int step_x, int step_y);
    void cross(const Link& to, int direction);
    void take_elevation();
    void warp_event(int index);
    void warp_to(const WarpTo& to, Exit exit);
    bool outdoors(int map_type) const;
    void load_map(const WarpTo& to, bool keep_place);
    int warp_at(int x, int y) const;
    bool try_arrow_warp(int direction);
    bool try_door(int direction);
    bool step_events();
    bool step_counters();
    bool forced_step();
    bool trainers();
    int trainer_sees(const Object& trainer, size_t self, int facing);
    std::vector<int> looks(int movement_type) const;
    uint32_t script_in_front();
    void settle();
    void event(Event::Kind kind, std::string text, std::string script = "");

    //  EmeraldWorld_Script.cpp, EmeraldWorld_Specials.cpp: the scripts
    void start_script(uint32_t address);
    void run_at_once(uint32_t address);
    uint32_t map_script(int type);
    uint32_t map_script_table(int type);
    void run_map_script(int type);
    void run();
    bool step(Context& ctx, bool at_once);      //  false: stop for now
    int read_byte(Context& ctx) const;
    int read_half(Context& ctx) const;
    uint32_t read_word(Context& ctx) const;
    void message(uint32_t text, int more_presses);
    void apply_movement(int local_id, uint32_t movement, int on_map);
    uint32_t configure_trainer_battle(Context& ctx);
    int special(const std::string& name);
    void pass(int frames, bool moves);
    void fade(int mode);
    void trainer_approach();
    void back_to_field();
    void white_out();
    void press_mauville_switch();
    void turn_mauville_barriers(bool only_off);
    void petalburg_doors(int room, int metatile);
    std::vector<Place> round_of(size_t object);
    void list(int id, int cursor, bool no_b);
    int party_state() const;
    int number(const char* constant) const;
    void read_metatile_files();
    void read_tile_flags();
    void read_lists();

private:
    EmeraldScript m_code;
    std::string m_root;
    std::unordered_map<std::string, std::string> m_tileset_attributes;  //  gTileset_X -> file
    std::vector<int> m_first_facing;        //  by movement type
    std::vector<char> m_has_range;
    std::vector<Action> m_actions;          //  by movement action
    std::vector<char> m_surfable;           //  by behavior
    std::vector<char> m_wild;               //  by behavior: grass, sand, cave floors...
    std::unordered_map<int, int> m_wild_maps;   //  with wild Pokemon on land: how often
    std::vector<int> m_list_sizes;          //  by MULTI_*
    std::string m_learnsets;                //  src/data/pokemon/tmhm_learnsets.h
    std::unordered_map<int, std::unique_ptr<Map>> m_maps;
    std::unordered_map<int, std::unique_ptr<Layout>> m_layouts;
    std::unordered_map<int, std::string> m_layout_files;
    std::unordered_map<int, std::string> m_border_files;
    std::unordered_map<int, std::string> m_folder_of;
    std::vector<WarpTo> m_heal_places;      //  by HEAL_LOCATION_*
    mutable std::unordered_map<std::string, int> m_numbers;

    std::vector<uint8_t> m_flags;
    std::vector<uint16_t> m_vars;
    std::vector<uint16_t> m_special_vars;
    std::map<int, int> m_bag;
    std::map<int, int> m_pc_items;
    std::vector<Pokemon> m_party;
    std::vector<Pokemon> m_saved_party;
    bool m_female = false;

    int m_map = -1;
    int m_layout = 0;
    std::vector<uint16_t> m_grid;           //  the current map, as changed
    int m_x = 0;
    int m_y = 0;
    int m_facing = SOUTH;
    int m_elevation = 0;
    int m_event_elevation = 0;              //  previousElevation
    bool m_surfing = false;
    bool m_facing_locked = false;
    bool m_took_step = false;
    bool m_sliding = false;
    int m_step_callback = 0;
    int m_last_direction = 0;
    int m_warps = 0;                        //  counts them
    std::vector<Template> m_templates;
    std::vector<Object> m_objects;
    WarpTo m_location;
    WarpTo m_last_warp;
    WarpTo m_dynamic_warp;
    WarpTo m_hole_warp;
    WarpTo m_escape_warp;
    WarpTo m_heal_warp;
    WarpTo m_next_warp;                     //  sWarpDestination
    bool m_warping = false;                 //  a script's warp is on its way
    Exit m_next_exit = Exit::DEFAULT;

    //  Time
    int64_t m_clock = 0;
    bool m_faded = false;
    int m_flash_level = 0;
    int m_frames = 0;
    int m_still = 0;
    int m_longest_still = 0;
    std::vector<Still> m_stills;
    std::map<int, int64_t> m_moving;        //  local id -> the end of its movement
    int m_last_moved = 0;

    Context m_script;
    Wait m_wait = Wait::NONE;
    std::string m_text;
    int m_text_page = 0;
    bool m_text_box = false;
    int m_text_presses = 0;                 //  \p and \l of the message
    int m_choice_list = 0;
    int m_choice_count = 0;
    int m_choice_cursor = 0;
    bool m_choice_no_b = false;
    Battle m_battle;
    int m_battle_outcome = 0;
    std::string m_screen;
    int m_wild_species = 0;
    int m_wild_level = 0;
    std::vector<Event> m_events;
    std::set<std::string> m_unknown_specials;

    //  src/battle_setup.c: sTrainerBattleMode and the rest
    int m_selected_object = -1;             //  local id, -1 = none
    int m_battle_mode = 0;
    int m_trainer_a = 0;
    int m_trainer_b = 0;
    uint32_t m_intro_a = 0;
    uint32_t m_intro_b = 0;
    uint32_t m_cannot_battle = 0;
    uint32_t m_script_a = 0;
    uint32_t m_script_b = 0;
    uint32_t m_after_battle = 0;
    std::vector<Approach> m_approaching;
    int m_approaching_now = 0;
    int m_possible_scripts = 0;
    bool m_check_script_b = false;
};



}
}
#endif
