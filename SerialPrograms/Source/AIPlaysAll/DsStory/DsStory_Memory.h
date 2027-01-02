/*  AIPlaysAll Auto Story of the DS games: what the game is doing
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Reads the main memory of a DS that plays Pokemon Platinum (US, both
 *  revisions), Diamond or Pearl (US, revision 5): where the player stands, what
 *  a script waits for, what a battle asks, what a menu has under its cursor. So
 *  a program can look after every step whether the game did what it wanted, and
 *  never has to count pictures.
 *
 *  It only reads, and it trusts nothing: during a change of screen a pointer
 *  can lead anywhere. A question that has no sensible answer at this moment
 *  gives std::nullopt (or an empty list), and never an exception. All of it is
 *  cheap enough to be asked at every picture. Qt-free.
 *
 *  Where the things are: DsStory_Memory_Layout.h.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DsStory_Memory_H
#define PokemonAutomation_AIPlaysAll_DsStory_Memory_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <optional>
#include <string>
#include <vector>
#include "DsStory_Console.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{
namespace DsStory{


struct Gen4Layout;


//
//  Which screen
//

enum class Scene : uint8_t{
    UNKNOWN,            //  the memory makes no sense (yet)
    LOADING,            //  between two screens
    OPENING,            //  the film before the title
    TITLE,
    MAIN_MENU,          //  Continue, New Game, ...
    ROWAN_INTRO,        //  the professor's introduction
    ROWAN_INTRO_TV,     //  the film on television after it
    FIELD,              //  walking around, scripts, start menu, shops
    BATTLE,
    EVOLUTION,
    BAG,
    PARTY_MENU,
    SUMMARY,            //  one Pokemon; also "which move should be forgotten?"
    OPTIONS,
    NAMING,             //  the keyboard
    TRAINER_CARD,
    POKEDEX,
    JOURNAL,
    TOWN_MAP,           //  also to choose where to fly
    PC_BOXES,
    CHOOSE_STARTER,     //  the briefcase
    MOVE_TUTOR,         //  the move reminder and two tutors; the others use the menu of a script
    HALL_OF_FAME,
    CREDITS,
    CUTSCENE,           //  films that need nothing
    EGG_HATCH,
    MAIL,
    OTHER_SCREEN,       //  one that no story needs
};
const char* to_string(Scene scene);

struct SceneInfo{
    Scene scene = Scene::UNKNOWN;
    //  What it lies on top of: FIELD for the bag, BATTLE for the keyboard after
    //  a catch. The same as "scene" when it is on top of nothing.
    Scene below = Scene::UNKNOWN;
    //  Loaded and running. False: it is being built or taken down.
    bool running = false;
    //  The number that the application gives to what it is doing.
    uint32_t state = 0;
    //  For the log when a screen is not known: its overlay (0xffffffff: none)
    //  and its first function.
    uint32_t overlay = 0xffffffff;
    uint32_t function = 0;

    bool operator==(const SceneInfo&) const = default;
};

//  What goes for every screen.
struct UiFrame{
    //  Goes up with the loops of the game: by two in a loop of two pictures, by
    //  one in a loop that took longer.
    uint32_t loops = 0;
    uint16_t held = 0;              //  the buttons as the game sees them (Button)
    uint16_t pressed = 0;           //  those that are new in this loop
    bool touching = false;
    uint8_t touch_x = 0;
    uint8_t touch_y = 0;
    bool fade_running = false;      //  the screens go dark or light: no input
    bool text_printing = false;     //  letters appear
    bool text_waits_for_button = false; //  A or B goes on (the arrow, or the end of a page)
    bool text_goes_on_by_itself = false;//  as in battle

    bool operator==(const UiFrame&) const = default;
};


//
//  Menus
//

//  A menu with a cursor: the small box, or the long list that scrolls.
struct MenuState{
    //  What a choice gives. In a script: what it finds in its result variable.
    static constexpr int32_t CANCEL = -2;
    static constexpr int32_t HEADER = -3;       //  a row that can't be chosen

    bool list = false;                  //  the long list
    int columns = 1;                    //  more than one: "values" goes down each of them
    std::vector<int32_t> values;        //  of all rows, top to bottom
    int visible = 0;                    //  rows on the screen
    int scroll = 0;                     //  the first row on the screen
    int cursor = 0;                     //  counted from there
    bool wraps = false;                 //  up at the first row goes to the last one
    bool cancel_with_b = false;
    uint8_t pager = 0;                  //  1 left and right turn a page, 2 L and R do
    bool accepts_input = false;

    int selected() const{ return scroll + cursor; }
    std::optional<int32_t> value() const;
    //  The row that gives this value. -1: none.
    int row_of(int32_t wanted) const;

    bool operator==(const MenuState&) const = default;
};


//
//  The field
//

enum class Facing : uint8_t{ UP, DOWN, LEFT, RIGHT };

enum class Avatar : uint8_t{ WALKING, CYCLING, SURFING, OTHER };

enum class Motion : uint8_t{ NONE, MOVING, TURNING };

//  What the game does in the field while the player has no control.
enum class FieldTask : uint8_t{
    NONE,
    SCRIPT,
    START_MENU,
    SHOP,
    MAP_CHANGE,         //  doors, stairs, flying, continuing a save
    ENCOUNTER,          //  goes into a battle or comes out of it
    BLACK_OUT,          //  lost: on the way to the last Pokemon Center. A at its text
    APPLICATION,        //  another screen was opened
    FIELD_MOVE,         //  Surf, Waterfall, Rock Climb, fishing, mud
    BICYCLE,
    ESCAPE,             //  Escape Rope, Dig, Teleport
    HEALING,
    GAME_COMPLETE,
    ITEM_MESSAGE,       //  the registered item only gives a text: A
    OTHER,
};
const char* to_string(FieldTask task);

struct FieldState{
    bool loaded = false;            //  the map is there and runs
    //  The player can walk now. After a change of map a script can still start
    //  one loop later: wait until this was true for 8 pictures in a row.
    bool player_free = false;
    bool paused = false;
    //  From the inside out: a battle that a script started is ENCOUNTER, SCRIPT.
    std::vector<FieldTask> tasks;
    uint32_t task_function = 0;     //  of the first one, for the log
    uint8_t map_type = 0;           //  0 the normal world, 1 underground, 2 union room, ...

    FieldTask task() const{ return tasks.empty() ? FieldTask::NONE : tasks[0]; }
    bool has_task(FieldTask task) const;

    bool operator==(const FieldState&) const = default;
};

struct Place{
    uint16_t map = 0;               //  the number of the map's header
    int x = 0;
    int z = 0;                      //  south is higher

    bool operator==(const Place&) const = default;
};
struct HealSpot{
    uint16_t map = 0;
    uint8_t x = 0;
    uint8_t z = 0;
};

struct GameOptions{
    uint8_t text_speed = 0;         //  0 slow, 1 mid, 2 fast
    uint8_t sound = 0;
    uint8_t scene_off = 0;          //  1: battles without the animations of moves
    uint8_t battle_style = 0;       //  0 shift, 1 set
    uint8_t buttons = 0;
    uint8_t frame = 0;

    bool operator==(const GameOptions&) const = default;
};

struct PlayerState{
    //  Where. Without a loaded map ("on_map" is false) this is the place that
    //  the game wrote down last, and nothing moves.
    bool on_map = false;
    Place place;
    double height = 0;              //  16 is one tile
    Facing facing = Facing::DOWN;
    bool moving = false;            //  a step or a turn is not finished yet
    Motion motion = Motion::NONE;
    Avatar avatar = Avatar::WALKING;
    uint8_t tile = 0;               //  the behaviour of the tile below

    //  Who.
    std::string name;               //  empty: a new game that has not asked yet
    uint8_t gender = 0;             //  0 boy, 1 girl
    uint32_t trainer_id = 0;
    uint32_t money = 0;
    uint16_t coins = 0;
    uint8_t badges = 0;             //  a bit for each
    uint16_t hours = 0;
    uint8_t minutes = 0;
    uint8_t seconds = 0;
    GameOptions options;

    //  What.
    bool running_shoes = false;
    bool fast_gear = false;         //  of the bicycle
    bool poketch = false;
    bool national_dex = false;
    bool game_completed = false;
    bool has_bag = false;
    uint16_t starter = 0;           //  species, 0: not chosen yet
    Place heal_spot;                //  where a lost battle ends
    uint16_t safari_steps = 0;
    uint16_t safari_balls = 0;

    int badge_count() const;
    bool operator==(const PlayerState&) const = default;
};

struct MapObject{
    static constexpr uint32_t PLAYER = 0xFF;
    static constexpr uint32_t FOLLOWER = 0xF2;
    static constexpr uint32_t CAMERA = 0xF1;

    uint32_t id = 0;                //  its number on its map
    uint16_t map = 0;
    uint32_t graphics = 0;
    uint32_t movement = 0;          //  the way it moves about
    uint32_t flag = 0;              //  the flag that hides it, 0 none
    uint32_t script = 0;
    uint32_t trainer_type = 0;      //  0: does not look for the player
    int sight = 0;                  //  how many tiles a trainer looks
    uint16_t trainer = 0;           //  number of the trainer, 0 none
    int x = 0;
    int z = 0;
    double height = 0;
    Facing facing = Facing::DOWN;
    bool moving = false;
    bool hidden = false;            //  not drawn, but still in the way

    bool operator==(const MapObject&) const = default;
};

struct Tile{
    bool blocked = false;
    uint8_t behaviour = 0;

    bool operator==(const Tile&) const = default;
};

//  The dark rooms of the Gym of Hearthome City: one of their doors is right, and
//  a mark on the floor tells which. It is drawn when the player comes in.
struct DrawnDoor{
    int door = 0;                   //  from left to right: 0 to 2 first room, 3 to 7 second
    int mark_x = 0;
    int mark_z = 0;

    bool operator==(const DrawnDoor&) const = default;
};

//  The grid of blocks of 32 x 32 tiles that the player walks in.
struct MapGrid{
    uint8_t id = 0;
    int width = 0;
    int height = 0;
    std::vector<uint16_t> maps;     //  the header of each block, row by row

    uint16_t map_at(int x, int z) const;    //  of a tile. 0xffff: outside
    bool operator==(const MapGrid&) const = default;
};


//
//  Scripts
//

enum class ScriptWait : uint8_t{
    NONE,               //  it runs
    PRINTING,           //  text; "text_waits_for_button" tells when to press
    BUTTON,             //  A or B
    BUTTON_OR_PAD,      //  A, B or a direction
    TIMER_OR_BUTTON,
    YES_NO,
    MENU,
    SIGNPOST,           //  a sign: A, B or walk away
    MOVEMENT,           //  people that walk, pictures that move
    TIMER,
    SOUND,
    FADE,
    APPLICATION_EXIT,   //  another screen
    SUB_CONTEXT,        //  the script beside it
    OTHER,
};
const char* to_string(ScriptWait wait);

struct ScriptState{
    uint16_t id = 0;
    uint32_t position = 0;          //  counted from the start of the script file
    ScriptWait wait = ScriptWait::NONE;
    uint32_t wait_function = 0;     //  for the log when it is OTHER
    //  A second script beside the first one.
    bool has_sub_script = false;
    uint32_t sub_position = 0;
    ScriptWait sub_wait = ScriptWait::NONE;

    bool message_open = false;
    uint16_t bank = 0;              //  the file that its texts come from
    //  The text that it prints, or that stands right before a yes/no. -1: not
    //  known; before a menu it is the one that was printed last.
    int message = -1;
    uint16_t result = 0;            //  VAR_RESULT
    uint16_t last_talked = 0;       //  number of the object
    uint32_t target = 0;            //  the same, for scripts of objects. 0: none
    std::array<uint16_t, 2> trainers{}; //  who saw the player, 0 none
    std::optional<MenuState> menu;  //  with YES_NO and MENU

    //  Whichever of the two asks the player something.
    ScriptWait asks() const;

    bool operator==(const ScriptState&) const = default;
};


//
//  Pokemon and things
//

enum class Ailment : uint8_t{ NONE, SLEEP, POISON, BURN, FREEZE, PARALYSIS, BAD_POISON };
Ailment ailment_of(uint32_t status);

struct MoveSlot{
    uint16_t id = 0;
    uint8_t pp = 0;
    uint8_t pp_ups = 0;

    bool operator==(const MoveSlot&) const = default;
};

struct Pokemon{
    uint32_t personality = 0;
    uint32_t trainer_id = 0;
    uint16_t species = 0;
    uint8_t form = 0;
    uint16_t item = 0;
    uint32_t experience = 0;
    uint8_t friendship = 0;         //  for an egg: how far it still is
    uint8_t ability = 0;
    std::array<MoveSlot, 4> moves{};
    std::array<uint8_t, 6> ivs{};   //  HP, Attack, Defense, Speed, Sp. Attack, Sp. Defense
    uint8_t gender = 0;             //  0 male, 1 female, 2 neither
    bool egg = false;
    std::string nickname;

    //  Only in the party.
    uint8_t level = 0;
    uint16_t hp = 0;
    uint16_t max_hp = 0;
    uint32_t status = 0;
    std::array<uint16_t, 5> stats{};//  Attack, Defense, Speed, Sp. Attack, Sp. Defense

    uint8_t nature() const{ return (uint8_t)(personality % 25); }
    bool shiny() const;
    Ailment ailment() const{ return ailment_of(status); }

    bool operator==(const Pokemon&) const = default;
};

enum class Pocket : uint8_t{ ITEMS, MEDICINE, BALLS, MACHINES, BERRIES, MAIL, BATTLE_ITEMS, KEY_ITEMS };

struct ItemStack{
    uint16_t item = 0;
    uint16_t count = 0;

    bool operator==(const ItemStack&) const = default;
};
struct Bag{
    std::array<std::vector<ItemStack>, 8> pockets;
    uint16_t registered = 0;        //  on Y

    const std::vector<ItemStack>& operator[](Pocket pocket) const{ return pockets[(size_t)pocket]; }
    std::vector<ItemStack>& operator[](Pocket pocket){ return pockets[(size_t)pocket]; }
    uint16_t count(uint16_t item) const;

    bool operator==(const Bag&) const = default;
};


//
//  Battle
//

enum class BattlePhase : uint8_t{ STARTING, RUNNING, ENDING, EVOLVING, DONE };
enum class BattleKind : uint8_t{ WILD, TRAINER, CATCH_LESSON, SAFARI, PAL_PARK, LINK, FRONTIER };
enum class BattleResult : uint8_t{ NONE, WON, LOST, DRAW, CAUGHT, PLAYER_FLED, ENEMY_FLED };
enum class Weather : uint8_t{ NONE, RAIN, SANDSTORM, SUN, HAIL, FOG };

//  What the battle wants of the player in this very loop. How to answer:
//  tap a rectangle of BattleTouch.
enum class BattleAsk : uint8_t{
    BUSY,               //  nothing
    COMMAND,            //  Fight, Bag, Pokemon, Run
    MOVE,
    TARGET,
    YES_NO,             //  "yes_no" tells which question
    BAG_POCKET,
    BAG_ITEM,
    BAG_USE,
    PARTY_LIST,
    PARTY_POKEMON,      //  Shift, Summary, Check Moves
    PARTY_SUMMARY,
    PARTY_MOVES,
    PARTY_MOVE_SUMMARY,
    PARTY_LEARN_MOVE,   //  which move to forget
    PARTY_CONFIRM_MOVE,
    PARTY_RESTORE_PP,   //  which move an Ether is for
    SUB_MENU_MESSAGE,   //  a text in the bag or the party: A, B or a tap
    LEVEL_UP_BOX,       //  A or a tap
    DEX_PAGE,           //  A or a tap
    NAMING,             //  the keyboard is on top
};
const char* to_string(BattleAsk ask);

enum class BattleQuestion : uint8_t{ OTHER, FORGET_MOVE, GIVE_UP_MOVE, USE_NEXT_POKEMON, SWITCH_POKEMON, NICKNAME };

enum class BattlePartyMode : uint8_t{ SELECT, MUST_CHOOSE, USE_ITEM, LEARN_MOVE };

//  -6 to 6.
enum class Stage : uint8_t{ ATTACK, DEFENSE, SPEED, SP_ATTACK, SP_DEFENSE, ACCURACY, EVASION };

struct BattleMove{
    uint16_t id = 0;
    uint8_t pp = 0;
    uint8_t pp_ups = 0;
    //  Has PP and isn't kept back by Disable, Torment, Encore or a Choice item.
    //  Taunt, Heal Block, Gravity and Imprison need to know what the move does:
    //  see "taunted" and the others.
    bool usable = false;

    bool operator==(const BattleMove&) const = default;
};

struct Battler{
    uint8_t id = 0;                 //  0 the player's, 1 enemy, 2 the player's (or partner's) second, 3 enemy's second
    uint8_t party_slot = 0;         //  in its own party
    uint16_t species = 0;
    uint8_t form = 0;
    uint8_t gender = 0;
    bool shiny = false;
    uint8_t level = 0;
    int hp = 0;                     //  0: fainted
    int max_hp = 0;
    uint32_t status = 0;
    std::array<uint16_t, 5> stats{};//  Attack, Defense, Speed, Sp. Attack, Sp. Defense, without stages
    std::array<int8_t, 7> stages{}; //  by Stage
    std::array<uint8_t, 2> types{}; //  the game's own numbers
    uint8_t ability = 0;
    uint16_t item = 0;
    std::array<BattleMove, 4> moves{};
    uint16_t last_move = 0;

    //  What is going on with it.
    uint8_t confused = 0;           //  turns
    bool infatuated = false;
    bool trapped = false;           //  Mean Look, Bind and so on, Ingrain
    bool cursed = false;
    bool nightmare = false;
    bool leech_seed = false;
    bool drowsy = false;            //  Yawn
    bool substitute = false;
    bool focus_energy = false;
    bool transformed = false;
    bool must_recharge = false;
    bool locked = false;            //  goes on with its move by itself (two turns, Rollout, Thrash)
    bool out_of_reach = false;      //  in the air, underground, under water, gone
    bool ability_suppressed = false;
    bool tormented = false;
    bool heal_blocked = false;
    bool embargoed = false;
    bool magnet_rise = false;
    bool ingrained = false;
    bool aqua_ring = false;
    uint8_t perish_count = 0;       //  0 when Perish Song isn't on it, else turns left + 1
    uint8_t taunt_turns = 0;
    uint8_t encore_turns = 0;
    uint16_t encored_move = 0;
    uint8_t disable_turns = 0;
    uint16_t disabled_move = 0;
    uint16_t choice_move = 0;       //  what a Choice item holds it to, 0 nothing
    //  The game's own bits, for what is missing here.
    uint32_t conditions = 0;
    uint32_t effects = 0;

    bool is_enemy() const{ return (id & 1) != 0; }
    Ailment ailment() const{ return ailment_of(status); }
    int8_t stage(Stage which) const{ return stages[(size_t)which]; }

    bool operator==(const Battler&) const = default;
};

struct BattleSide{
    bool reflect = false;
    bool light_screen = false;
    bool safeguard = false;
    bool mist = false;
    bool tailwind = false;
    bool lucky_chant = false;
    bool stealth_rock = false;
    uint8_t spikes = 0;
    uint8_t toxic_spikes = 0;

    bool operator==(const BattleSide&) const = default;
};

struct BattleState{
    BattlePhase phase = BattlePhase::STARTING;
    BattleKind kind = BattleKind::WILD;
    bool doubles = false;
    bool has_partner = false;       //  battler 2 is somebody else's
    bool first_battle = false;      //  the one without a bag
    bool cannot_run = false;        //  told by the battle's setup; abilities can do it too
    BattleResult result = BattleResult::NONE;
    std::array<uint16_t, 4> trainers{}; //  by battler, 0 none
    uint32_t type_bits = 0;
    uint32_t status_bits = 0;

    //  From here on only once it runs.
    uint32_t turn = 0;
    std::vector<Battler> battlers;  //  2 or 4
    //  By battler. In a double battle of one trainer 0 and 2 are the same.
    std::array<std::vector<Pokemon>, 4> parties;
    Weather weather = Weather::NONE;
    uint8_t weather_turns = 0;      //  0: until something else comes
    bool trick_room = false;
    bool gravity = false;
    std::array<BattleSide, 2> sides;//  the player's, the enemy's

    BattleAsk ask = BattleAsk::BUSY;
    uint8_t asked_battler = 0;
    //  A button of the DS was used last: then A and B do something at once in
    //  the next menu. After a tap they only show the cursor.
    bool cursor_visible = false;
    BattleQuestion yes_no = BattleQuestion::OTHER;
    uint16_t new_move = 0;          //  FORGET_MOVE, GIVE_UP_MOVE and the screens for it
    std::array<uint8_t, 4> max_pp{};//  MOVE: of the four moves
    std::array<bool, 4> targets{};  //  TARGET: who can be chosen

    //  The battle's own bag.
    uint8_t bag_pocket = 0;         //  0 HP and PP, 1 status, 2 balls, 3 battle items
    uint8_t bag_page = 0;
    uint8_t bag_pages = 0;
    std::vector<ItemStack> bag_items;   //  of the pocket; six on a page
    uint16_t bag_selected = 0;
    uint16_t bag_last_used = 0;

    //  The battle's own party screen.
    BattlePartyMode party_mode = BattlePartyMode::SELECT;
    std::array<uint8_t, 6> party_order{};   //  which slot of the party stands at each place
    uint8_t party_selected = 0;     //  the place that was tapped

    const Battler* battler(uint8_t id) const;
    //  How many of a battler's party can still fight, the one in front included.
    int able_pokemon(uint8_t battler) const;

    bool operator==(const BattleState&) const = default;
};


//  Rectangles on the lower screen: left <= x < right, top <= y < bottom.
//  Measured in the game's own tables of what it takes for a tap.
struct TouchBox{
    uint8_t top;
    uint8_t bottom;
    uint8_t left;
    uint8_t right;

    constexpr Touch middle() const{
        return Touch{(left + right) / 2, (top + bottom) / 2};
    }
    constexpr bool contains(int x, int y) const{
        return left <= x && x < right && top <= y && y < bottom;
    }
};
namespace BattleTouch{
    //  COMMAND. Run is "back" for the second Pokemon of a double battle.
    inline constexpr TouchBox FIGHT             {24, 144, 0, 255};
    inline constexpr TouchBox BAG               {144, 192, 0, 80};
    inline constexpr TouchBox POKEMON           {144, 192, 176, 255};
    inline constexpr TouchBox RUN               {152, 192, 88, 168};
    //  The Safari Game has its own four in the same places.
    inline constexpr TouchBox SAFARI_BALL       {24, 144, 0, 255};
    inline constexpr TouchBox SAFARI_BAIT       {144, 192, 0, 80};
    inline constexpr TouchBox SAFARI_MUD        {144, 192, 176, 255};
    inline constexpr TouchBox PAL_PARK_BALL     {40, 128, 24, 232};
    //  MOVE, PARTY_LEARN_MOVE and PARTY_RESTORE_PP.
    inline constexpr TouchBox MOVES[4]          {{24, 80, 0, 128}, {24, 80, 128, 255}, {88, 144, 0, 128}, {88, 144, 128, 255}};
    inline constexpr TouchBox MOVE_CANCEL       {152, 192, 8, 248};
    //  TARGET, by battler.
    inline constexpr TouchBox TARGETS[4]        {{88, 144, 0, 120}, {8, 80, 136, 255}, {88, 144, 136, 255}, {8, 80, 0, 120}};
    inline constexpr TouchBox TARGET_CANCEL     {152, 192, 8, 248};
    //  YES_NO: the upper one is always "do it".
    inline constexpr TouchBox YES               {40, 96, 8, 248};
    inline constexpr TouchBox NO                {112, 168, 8, 248};
    //  Back, in every screen of the bag and the party.
    inline constexpr TouchBox CANCEL            {152, 191, 216, 255};
    //  BAG_POCKET, by pocket.
    inline constexpr TouchBox BAG_POCKETS[4]    {{8, 79, 0, 127}, {80, 151, 0, 127}, {8, 79, 128, 255}, {80, 151, 128, 255}};
    inline constexpr TouchBox BAG_LAST_USED     {152, 191, 0, 207};
    //  BAG_ITEM: the six of a page.
    inline constexpr TouchBox BAG_ITEMS[6]      {{8, 55, 0, 127}, {8, 55, 128, 255}, {56, 103, 0, 127}, {56, 103, 128, 255}, {104, 151, 0, 127}, {104, 151, 128, 255}};
    inline constexpr TouchBox PREVIOUS_PAGE     {152, 191, 0, 39};
    inline constexpr TouchBox NEXT_PAGE         {152, 191, 40, 79};
    //  BAG_USE.
    inline constexpr TouchBox USE               {152, 191, 0, 207};
    //  PARTY_LIST, by place (BattleState::party_order).
    inline constexpr TouchBox PARTY[6]          {{0, 47, 0, 127}, {8, 55, 128, 255}, {48, 95, 0, 127}, {56, 103, 128, 255}, {96, 143, 0, 127}, {104, 151, 128, 255}};
    //  PARTY_POKEMON.
    inline constexpr TouchBox SHIFT             {8, 143, 8, 247};
    inline constexpr TouchBox SUMMARY           {152, 191, 0, 103};
    inline constexpr TouchBox CHECK_MOVES       {152, 191, 104, 207};
    //  PARTY_MOVES.
    inline constexpr TouchBox CHECKED_MOVES[4]  {{48, 95, 0, 127}, {48, 95, 128, 255}, {96, 143, 0, 127}, {96, 143, 128, 255}};
    //  PARTY_LEARN_MOVE: the new move, below the four old ones.
    inline constexpr TouchBox NEW_MOVE          {144, 191, 64, 191};
    //  PARTY_CONFIRM_MOVE.
    inline constexpr TouchBox FORGET            {152, 191, 0, 207};
}


//
//  The other screens
//

enum class StartMenuEntry : uint8_t{ POKEDEX, POKEMON, BAG, TRAINER_CARD, SAVE, OPTIONS, EXIT, CHAT, RETIRE };

struct StartMenuState{
    std::vector<StartMenuEntry> entries;
    int cursor = 0;
    bool accepts_input = false;

    bool operator==(const StartMenuState&) const = default;
};

enum class BagMode : uint8_t{ NORMAL, GIVE, SELL, PLANT, OTHER };
enum class BagPhase : uint8_t{
    BUSY,
    CHOOSE_ITEM,
    MOVE_ITEM,
    CHOOSE_ACTION,
    THROW_AWAY_COUNT,
    CONFIRM_THROW_AWAY,
    MESSAGE,
    USING_ITEM,
    SELL_COUNT,
    CONFIRM_SALE,
};
//  Walk, Check, Plant and Open are USE too: the game has one function for them.
enum class BagAction : uint8_t{ OTHER, USE, THROW_AWAY, REGISTER, DESELECT, GIVE, CHECK_TAG, CONFIRM, CANCEL };

struct BagMenuState{
    BagMode mode = BagMode::NORMAL;
    BagPhase phase = BagPhase::BUSY;
    Pocket pocket = Pocket::ITEMS;
    int pocket_count = 0;           //  how many pockets the cursor goes round
    int selected = -1;              //  in the pocket. -1: on "close bag"
    uint16_t item = 0;              //  the one there, 0 none
    std::vector<BagAction> actions; //  CHOOSE_ACTION
    std::optional<MenuState> menu;  //  CHOOSE_ACTION and the two questions
    int count = 0;                  //  THROW_AWAY_COUNT and SELL_COUNT
    int max_count = 0;

    bool operator==(const BagMenuState&) const = default;
};

enum class PartyPhase : uint8_t{
    BUSY,
    CHOOSE_POKEMON,
    CONTEXT_MENU,
    MOVE_LIST,                      //  which move an Ether is for
    MESSAGE,
    YES_NO,
    SWITCH_TARGET,
    HP_TRANSFER,
};
enum class PartyAction : uint8_t{
    OTHER,
    SUMMARY, SWITCH, ITEM, GIVE, TAKE, MAIL, READ_MAIL, TAKE_MAIL, CHOOSE, BALL_SEAL,
    CUT, ROCK_SMASH, STRENGTH, SURF, DEFOG, ROCK_CLIMB, FLY, WATERFALL,
    FLASH, TELEPORT, DIG, SWEET_SCENT, CHATTER, MILK_DRINK, SOFTBOILED,
    CANCEL,
};
//  YES_NO: what is asked.
enum class PartyQuestion : uint8_t{ OTHER, FORGET_MOVE, GIVE_UP_MOVE, SWAP_ITEMS };
struct PartyMenuState{
    static constexpr int CONFIRM_SLOT = 6;
    static constexpr int CANCEL_SLOT = 7;

    uint8_t mode = 0;               //  what it was opened for: 0 look, 5 use an item, 6 teach a move, ...
    PartyPhase phase = PartyPhase::BUSY;
    int slot = 0;                   //  0 to 5, CONFIRM_SLOT, CANCEL_SLOT
    int target = 0;                 //  the second Pokemon of "switch"
    bool cannot_cancel = false;
    uint16_t item = 0;              //  that is used or given
    uint16_t move = 0;              //  that is taught
    PartyQuestion question = PartyQuestion::OTHER;
    std::vector<PartyAction> actions;   //  CONTEXT_MENU
    std::optional<MenuState> menu;  //  CONTEXT_MENU, MOVE_LIST and YES_NO

    bool operator==(const PartyMenuState&) const = default;
};

struct SummaryState{
    bool selecting_move = false;    //  "which move should be forgotten?"
    bool accepts_input = false;
    bool message = false;           //  "HM moves can't be forgotten": A
    int page = 0;                   //  0 info, 1 memo, 2 skills, 3 battle moves, 5 contest moves, 7 back
    int cursor = 0;                 //  0 to 3, 4 the new move
    uint16_t new_move = 0;
    int pokemon = 0;                //  the slot that is shown

    bool operator==(const SummaryState&) const = default;
};

struct OptionsState{
    static constexpr int CLOSE_ROW = 6;

    int cursor = 0;
    //  Text speed, sound, battle scene, battle style, buttons, frame, as shown.
    std::array<uint8_t, 6> values{};
    //  The row of each of them.
    std::array<uint8_t, 6> rows{0, 1, 2, 3, 4, 5};
    bool changed = false;
    bool accepts_input = false;
    bool asks_to_save = false;      //  a yes/no menu: A is yes
    //  B forgets the changes without a question: only A on CLOSE_ROW keeps them.
    bool b_forgets = false;

    bool operator==(const OptionsState&) const = default;
};

enum class NamingKind : uint8_t{ PLAYER, POKEMON, BOX, RIVAL, OTHER };

struct NamingState{
    static constexpr int COLUMNS = 13;
    static constexpr int ROWS = 6;
    //  Keys that are no letter.
    static constexpr uint16_t KEY_UPPER = 0xE002;
    static constexpr uint16_t KEY_LOWER = 0xE003;
    static constexpr uint16_t KEY_OTHERS = 0xE004;
    static constexpr uint16_t KEY_BACK = 0xE008;
    static constexpr uint16_t KEY_OK = 0xE009;
    static constexpr uint16_t KEY_SKIP = 0xD004;    //  the cursor jumps over it

    NamingKind kind = NamingKind::PLAYER;
    int page = 0;
    int cursor_x = 0;
    int cursor_y = 0;
    int max_length = 0;
    std::string text;
    std::array<std::array<uint16_t, COLUMNS>, ROWS> keys{};
    bool accepts_input = false;

    bool operator==(const NamingState&) const = default;
};

enum class StarterPhase : uint8_t{ BUSY, CHOOSE, CONFIRM };
struct StarterState{
    StarterPhase phase = StarterPhase::BUSY;
    int cursor = 0;                 //  0 Turtwig, 1 Chimchar, 2 Piplup
    std::optional<MenuState> menu;  //  CONFIRM

    bool operator==(const StarterState&) const = default;
};

struct MainMenuState{
    static constexpr int CONTINUE = 0;
    static constexpr int NEW_GAME = 1;

    int cursor = 0;
    std::array<bool, 8> present{};
    bool accepts_input = false;
    bool alert_open = false;        //  a box that wants A or B
    bool confirms_new_game = false; //  "a new game over your save?": A is yes

    bool operator==(const MainMenuState&) const = default;
};

enum class RowanNeed : uint8_t{
    NOTHING,
    PRESS_A,
    PRESS_A_OR_B,
    INFO_MENU,          //  the third entry goes on at once
    TOUCH_YES_NO,
    TOUCH_BALL,
    CHOOSE_GENDER,
    GENDER_YES_NO,
    NAMING,
    NAME_YES_NO,
    RIVAL_NAMES,
    RIVAL_YES_NO,
};
struct RowanIntroState{
    uint32_t state = 0;
    RowanNeed need = RowanNeed::NOTHING;
    uint8_t gender = 0;             //  the one under the cursor, 0 boy
    std::optional<MenuState> menu;

    bool operator==(const RowanIntroState&) const = default;
};
namespace RowanTouch{
    inline constexpr TouchBox YES               {64, 96, 96, 144};
    inline constexpr TouchBox NO                {104, 136, 96, 144};
    inline constexpr TouchBox BALL              {90, 111, 118, 139};
}

enum class ShopPhase : uint8_t{ BUSY, CHOOSE_ACTION, CHOOSE_ITEM, COUNT, PRINTING_CONFIRM, CONFIRM, MESSAGE, SELLING, GOODBYE };
struct ShopState{
    //  What CHOOSE_ACTION gives (MenuState::values), beside MenuState::CANCEL.
    static constexpr int32_t BUY = 2;
    static constexpr int32_t SELL = 14;

    ShopPhase phase = ShopPhase::BUSY;
    uint8_t kind = 0;               //  0 normal, 1 decorations, 2 seals, 3 for Battle Points
    std::vector<uint16_t> items;
    std::optional<MenuState> menu;  //  CHOOSE_ACTION, CHOOSE_ITEM (one row more than items) and CONFIRM
    uint16_t item = 0;
    int count = 0;
    int max_count = 0;
    uint32_t price = 0;

    bool operator==(const ShopState&) const = default;
};

enum class EvolutionStep : uint8_t{ BUSY, PRINTING, ANIMATING, LEARN_MOVE_YES_NO, CHOOSE_MOVE, STOP_LEARNING_YES_NO, ENDING };
struct EvolutionState{
    uint16_t from = 0;
    uint16_t into = 0;
    EvolutionStep step = EvolutionStep::BUSY;
    bool b_stops_it = false;
    uint16_t new_move = 0;
    std::optional<MenuState> menu;

    bool operator==(const EvolutionState&) const = default;
};

enum class MoveTutorPhase : uint8_t{ BUSY, CHOOSE_MOVE, YES_NO, SUMMARY };
struct MoveTutorState{
    MoveTutorPhase phase = MoveTutorPhase::BUSY;
    std::vector<uint16_t> moves;
    std::optional<MenuState> menu;

    bool operator==(const MoveTutorState&) const = default;
};

enum class TownMapMode : uint8_t{ ITEM, FLY, WALL, OTHER };
struct TownMapState{
    TownMapMode mode = TownMapMode::ITEM;
    bool accepts_input = false;
    int cursor_x = 0;               //  a cell is one map of 32 x 32 tiles
    int cursor_z = 0;
    uint16_t map = 0;               //  below the cursor

    bool operator==(const TownMapState&) const = default;
};


//
//  The reader
//

//  The save in the cartridge, as far as the memory tells.
struct SaveInfo{
    bool exists = false;
    //  A new game was started. With "exists" it is another one than the save,
    //  and the game will not write over that.
    bool new_game = false;
    //  Goes up with every save; a save that fails puts it back.
    uint32_t count = 0;

    bool operator==(const SaveInfo&) const = default;
};


class GameMemory{
public:
    explicit GameMemory(const uint8_t* ram, size_t bytes = DsConsole::RAM_BYTES)
        : m_ram(ram)
        , m_bytes(bytes)
    {}
    explicit GameMemory(const DsConsole& console)
        : GameMemory(console.ram())
    {}

public:
    //  The numbers of the game that runs. Null: no game, or none that is known.
    const Gen4Layout* layout() const;

    //  In plain English why nothing can be read here: another game, another
    //  language, or a memory that doesn't look as it should. Empty: all is
    //  well, or the game is still starting ("ready" tells which).
    std::string problem() const;

    //  The game has started so far that its save data is in the memory.
    bool ready() const;

    std::optional<SaveInfo> save_info() const;

public:
    SceneInfo scene() const;
    UiFrame frame() const;

    std::optional<FieldState> field() const;
    std::optional<PlayerState> player() const;
    std::vector<MapObject> objects() const;     //  the player is one of them
    std::optional<ScriptState> script() const;

    //  Flags 1 to 2911 of the save, and 0x4000 to 0x403F that end with the map.
    std::optional<bool> flag(uint16_t id) const;
    //  0x4000 to 0x411F, and 0x8000 to 0x800D while a script runs.
    std::optional<uint16_t> var(uint16_t id) const;
    std::optional<bool> trainer_defeated(uint16_t trainer) const;
    //  All of the save, to see what a step changed. Empty: not now.
    std::vector<bool> all_flags() const;        //  [id]
    std::vector<uint16_t> all_vars() const;     //  [id - 0x4000]

    //  In the coordinates of the player. Nothing: that part isn't loaded.
    std::optional<Tile> tile(int x, int z) const;
    //  The floor there. With more than one (a bridge) the one next to "beside".
    //  So far from the middle of the tile: 16 is one tile.
    std::optional<double> height(int x, int z, double beside, double off_x = 0, double off_z = 0) const;
    std::optional<MapGrid> grid() const;
    //  Nothing: the player isn't in one of those rooms.
    std::optional<DrawnDoor> drawn_door() const;

    //  Nothing while the game is working on them, which takes a loop at most.
    std::optional<std::vector<Pokemon>> party() const;
    std::optional<Bag> bag() const;
    std::optional<int> boxed_pokemon() const;

    std::optional<BattleState> battle() const;

    std::optional<StartMenuState> start_menu() const;
    std::optional<BagMenuState> bag_menu() const;
    std::optional<PartyMenuState> party_menu() const;
    std::optional<SummaryState> summary() const;
    std::optional<OptionsState> options() const;
    std::optional<NamingState> naming() const;
    std::optional<StarterState> starter() const;
    std::optional<MainMenuState> main_menu() const;
    std::optional<RowanIntroState> rowan_intro() const;
    std::optional<ShopState> shop() const;
    std::optional<EvolutionState> evolution() const;
    std::optional<MoveTutorState> move_tutor() const;
    std::optional<TownMapState> town_map() const;

public:
    //  Whether a pointer of the game leads to so many bytes of the memory.
    bool has(uint32_t address, uint32_t bytes) const;
    //  0 outside the memory.
    uint8_t read_u8(uint32_t address) const;
    uint16_t read_u16(uint32_t address) const;
    uint32_t read_u32(uint32_t address) const;
    //  The pointer that stands there, when it leads to so many bytes. Else 0.
    uint32_t read_pointer(uint32_t address, uint32_t bytes) const;

private:
    //  An application that runs, from the outside in.
    struct App{
        Scene scene;
        uint32_t manager;           //  0: it is no application of its own
        uint32_t function;
        uint32_t overlay;
    };

    std::vector<App> applications(const Gen4Layout& at) const;
    App application(const Gen4Layout& at, uint32_t manager, uint32_t overlay) const;
    //  The data of an application that runs, when it is on the screen. Else 0.
    uint32_t screen_data(const Gen4Layout& at, Scene scene, uint32_t bytes, uint32_t* state = nullptr, uint32_t* arguments = nullptr) const;
    //  The data of the first system task with this function. Else 0.
    uint32_t find_task(const Gen4Layout& at, uint32_t function, uint32_t bytes) const;
    //  The same for a task of the field; with its state.
    uint32_t find_field_task(const Gen4Layout& at, uint32_t function, uint32_t bytes) const;

    uint32_t save_block(const Gen4Layout& at, uint32_t id, uint32_t bytes) const;
    uint32_t field_system(const Gen4Layout& at) const;
    uint32_t loaded_field(const Gen4Layout& at) const;
    bool field_free(const Gen4Layout& at, uint32_t field) const;
    bool fade_running(const Gen4Layout& at) const;

    std::optional<MenuState> read_menu(const Gen4Layout& at, uint32_t menu) const;
    std::optional<MenuState> read_list(const Gen4Layout& at, uint32_t list) const;
    std::optional<MenuState> read_script_menu(const Gen4Layout& at) const;
    ScriptWait read_wait(const Gen4Layout& at, uint32_t context, uint32_t* function, uint32_t* position) const;
    int read_message(const Gen4Layout& at, uint32_t context, ScriptWait wait) const;
    std::string read_text(uint32_t address, uint32_t max_letters) const;
    uint32_t loaded_map(const Gen4Layout& at, uint32_t field, int x, int z, int* local_x, int* local_z) const;
    //  The floor of a loaded piece of the map, measured from the middle of it, in
    //  Diamond and Pearl.
    std::optional<double> height_on_triangles(const Gen4Layout& at, uint32_t floor, double x, double z, double beside) const;

    std::optional<Pokemon> read_pokemon(const Gen4Layout& at, uint32_t address, bool in_party) const;
    std::optional<std::vector<Pokemon>> read_party(const Gen4Layout& at, uint32_t address) const;
    Battler read_battler(const Gen4Layout& at, uint32_t context, uint8_t id) const;
    void read_question(const Gen4Layout& at, uint32_t battle, BattleState& state) const;

private:
    const uint8_t* m_ram;
    size_t m_bytes;
};


//
//  Bits that the made-up memory needs too
//

//  One letter of the game's text as Unicode. 0: no letter that is known.
char32_t gen4_letter(uint16_t code);
//  The code of a letter on the keyboard. 0: there is none.
uint16_t gen4_code(char32_t letter);

//  Where the four parts of a Pokemon stand for this personality: [0] the place
//  of the part with the species, [1] moves, [2] name, [3] trainer.
std::array<uint8_t, 4> gen4_block_places(uint32_t personality);
//  The same call hides and shows the bytes.
void gen4_crypt(uint8_t* data, size_t bytes, uint32_t seed);


void add_tests_DsStoryMemory(UnitTestDatabase& database);


}
}
}
#endif
