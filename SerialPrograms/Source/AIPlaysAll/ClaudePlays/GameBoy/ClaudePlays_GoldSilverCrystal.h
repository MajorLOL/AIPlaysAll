/*  AIPlaysAll AI Plays: Pokemon Gold, Silver and Crystal in an emulator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Reads from the game's memory where the player is, the team, the bag, the
 *  battle and the text on the screen (no picture is needed), knows every map
 *  from the cartridge, and brings the tools that take the AI through the game:
 *  walk_to (also to a place many maps away), talk, choose (menus by their
 *  words), battle, item, shop, heal, field_move, elevator, clean_bag, map,
 *  game_info and type_name. Each step is checked in the memory before the next
 *  one; nothing is written into the game.
 *
 *  For the English editions. Facts of the games (addresses, tables) are from
 *  their public disassemblies: ClaudePlays_GoldSilverCrystalData.h.
 *
 *  Experimental: tested with a made-up game, not yet with a real one.
 *
 *  No Qt in this header.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_GoldSilverCrystal_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_GoldSilverCrystal_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "../ClaudePlays_BattleBrain.h"
#include "../ClaudePlays_Expert.h"
#include "../ClaudePlays_TilePath.h"
#include "ClaudePlays_ExactPad.h"
#include "ClaudePlays_GoldSilverCrystalData.h"

namespace PokemonAutomation{

class UnitTestDatabase;

namespace AIPlaysAll{
namespace ClaudePlays{


//  Null: another game, or an edition the program does not know (another
//  language, a hack that moved things).
std::unique_ptr<GameExpert> make_gold_silver_crystal_expert(GameBus& bus, const CartridgeHeader& header);


namespace GoldSilverCrystal{


//  Which of the English editions it is. False: none of them.
bool find_edition(GameBus& bus, const CartridgeHeader& header, Edition& edition);

//  A letter of the game's own set, as text ("POKe" for its one sign of that).
std::string letter_text(uint8_t letter);
//  A name in the memory, up to its end sign.
std::string name_text(const std::vector<uint8_t>& bytes, size_t from, size_t length);
//  The sign of the game for a letter; 0: it has none.
uint8_t letter_code(char letter);


//  What is written on the screen: the numbers of its 20 x 18 tiles.
class Screen{
public:
    static const int WIDTH = 20;
    static const int HEIGHT = 18;
    static const uint8_t CURSOR = 0xed;
    static const uint8_t ARROW_DOWN = 0xee;     //  "Press a button."
    static const uint8_t TIMES = 0xf1;          //  "x", before how many

    std::vector<uint8_t> tiles;

    uint8_t at(int x, int y) const;
    //  The words from there on, without the spaces around them.
    std::string text(int x, int y, int width) const;
    //  A frame with its corners there.
    bool has_frame(int left, int top, int right, int bottom) const;
    //  The large box at the bottom in which the game talks.
    bool has_text_box() const;
    std::array<std::string, 2> box_lines() const;
    //  The hour, the minutes or the day of the week, between two arrows: UP and
    //  DOWN turn it, A takes it.
    bool has_dial() const;
    bool waits_for_button() const{ return at(18, 17) == ARROW_DOWN; }
};


//  A menu that waits for a choice.
struct Menu{
    enum class Kind{
        NONE,
        PLAIN,          //  A column of words
        LIST,           //  A list that scrolls (the bag, a shop, the PC, floors)
        PARTY,
        BATTLE,         //  FIGHT, PKMN, PACK, RUN
        CONTEST,        //  FIGHT, PKMN, PARK BALL, RUN: the Bug Catching Contest
        MOVES,          //  Of the Pokemon that fights
        QUANTITY,       //  How many
        FLY,            //  The map for FLY
        RADIO,          //  The radio of the Pokegear
        NAMING,         //  The letters to write a name with
    };
    Kind kind = Kind::NONE;
    std::vector<std::string> entries;
    int current = 0;
    //  How many stand side by side; the entries go row by row.
    int columns = 1;
    //  It is a pocket of the bag.
    bool pack = false;
    //  Two answers, YES and NO (or HEAL and CANCEL, ...).
    bool is_question() const{ return kind == Kind::PLAIN && entries.size() == 2; }
    //  -1: not there. The same word, or the only entry that begins with it.
    int find(const std::string& word) const;
    //  "YES (cursor), NO"
    std::string in_words() const;
};


struct Member{
    int dex = 0;                //  The game counts them as the Pokedex does.
    bool egg = false;
    std::string species_name;
    std::string nickname;
    int level = 0;
    int hp = 0;
    int max_hp = 0;
    uint8_t status = 0;
    int attack = 0, defense = 0, speed = 0, sp_attack = 0, sp_defense = 0;
    uint8_t held = 0;           //  The item it holds
    int happiness = 0;
    enum class Gender{ NONE, MALE, FEMALE } gender = Gender::NONE;
    struct Move{
        int number = 0;
        std::string name;
        int pp = 0;
    };
    std::vector<Move> moves;

    bool knows(int move) const;
    //  "CHARMANDER"; a nickname with the species after it.
    std::string name() const;
    BattleBrain::Battler battler() const;
};
std::string status_word(uint8_t status);        //  "poisoned"; empty: healthy
struct Stack{
    uint8_t item = 0;
    int count = 0;
};
//  How many different things the pockets hold (a machine: always its place).
const size_t ITEM_PLACES = 20;
const size_t BALL_PLACES = 12;
const size_t KEY_ITEM_PLACES = 25;


struct Connection{
    bool there = false;
    uint16_t map = 0;
    //  What is added to the coordinate along the edge, and the other one on the
    //  new map.
    int shift = 0;
    int edge = 0;
};
struct Exit{
    Tile at;
    uint16_t map = 0;
    uint8_t number = 0;         //  Of the exit there where the player comes out, from 1
    static const uint8_t BACK = 0xff;   //  To where the player came in
};
struct Sign{
    Tile at;
    uint8_t kind = 0;           //  1 to 4: read only by who looks up, down, right, left
};
struct Person{
    int number = 0;             //  1 to 15, as the map lists them
    uint8_t picture = 0;
    Tile at;
    bool walks = false;         //  Moves around by itself
    bool gone = false;          //  Not there (any more, or not yet)
    uint8_t trainer = 0;        //  Its class; 0: no trainer
    bool beaten = false;        //  The trainer
    int beaten_flag = -1;
    uint8_t item = 0;           //  What an item ball holds
    int flag = -1;              //  Its bit among the events: set, it is gone
    uint8_t from_hour = 0xff;   //  Some are there only at a time of the day
    uint8_t to_hour = 0xff;

    bool is_on(Tile place) const;
};
//  What a place is made of.
enum class Ground{
    UNKNOWN,
    WALL,
    FLOOR,
    GRASS,          //  Tall: wild Pokemon
    WATER,
    ICE,            //  Slides on to the next wall or to other ground
    TREE,           //  CUT takes it away
    HEADBUTT,       //  A tree that a HEADBUTT may shake a Pokemon out of
    WHIRLPOOL,
    WATERFALL,
};
//  One map: what can be walked on, and what is on it.
struct MapData{
    uint16_t number = 0;
    uint8_t environment = 0;    //  Environments
    uint8_t tileset = 0;
    //  In steps (two for each block).
    int width = 0;
    int height = 0;
    //  The collision byte of each place, with a border of two places around the
    //  map.
    std::vector<uint8_t> tiles;
    std::array<Connection, 4> connections;      //  By Step
    std::vector<Exit> exits;
    std::vector<Sign> signs;
    std::vector<Person> people;
    //  The game's script that changes blocks of the map when the player comes
    //  onto it: the stairs behind a shelf, a door that a password opened. Empty:
    //  it has none. "before": the tiles without it.
    std::vector<uint8_t> changes;
    uint16_t changes_at = 0;            //  Where it stands in its bank
    uint8_t shapes_bank = 0;            //  The collision bytes of its blocks
    uint16_t shapes = 0;
    std::vector<uint8_t> before;
    //  It is the one the player is on, as it is in the memory now.
    bool live = false;

    static const int BORDER = 2;
    //  Under the sky, not in a building or a cave.
    bool outside() const{ return environment == Environments::TOWN || environment == Environments::ROUTE; }
    bool inside(Tile tile) const{ return tile.x >= 0 && tile.y >= 0 && tile.x < width && tile.y < height; }
    //  0xff: outside of what is known.
    uint8_t tile(Tile place) const;
    Ground ground(Tile place) const;
    const Exit* exit_at(Tile place) const;
    const Person* person_at(Tile place) const;
    //  Whoever comes onto "place" with a step that way ends there: ice and
    //  currents carry him on.
    Tile carried_to(Tile place, Step step) const;
};


//  What the program reads at one moment. Everything comes from the memory in
//  pages that are read once; fresh() after the game went on.
class Memory{
public:
    Memory(GameBus& bus, Edition edition);

    Edition edition() const{ return m_edition; }
    const Addresses& at() const{ return m_at; }
    void fresh();

    uint8_t read8(uint16_t address);
    int read16_big(uint16_t address);           //  The high byte first
    int read16(uint16_t address);               //  The low byte first
    std::vector<uint8_t> read(uint16_t address, size_t bytes);
    //  From the cartridge. Empty: this emulator cannot.
    std::vector<uint8_t> rom(uint16_t bank, uint16_t address, size_t bytes);

    //  A game is on: a map runs, and its numbers make sense. (Not on the title
    //  screen or while the first texts run.)
    bool in_game();

    uint16_t map();
    Tile player();
    Step facing();
    bool surfing();
    bool biking();
    //  The player can walk: no battle, no text, no scene, no step half done.
    bool free_to_walk();
    //  A box, a menu or a screen of its own lies over the map.
    bool window_open();
    //  0: none, 1: with a wild Pokemon, 2: with a trainer
    int battle();
    bool contest_battle();

    Screen screen();
    Menu menu();

    std::vector<Member> team();
    std::vector<Stack> bag(Pocket pocket);
    std::vector<Stack> bag();                   //  All four pockets
    int count_of(uint8_t item);
    int money();
    int coins();
    uint16_t badges();                          //  Kanto's in the high byte
    bool happened(Event event);
    bool flag(int number);
    //  Somebody is not there: an event, or the time of the day.
    bool is_gone(const Person& person);
    StoryState story();
    //  How many Pokemon are in the box of the PC that is in use; -1: this
    //  emulator does not tell.
    int boxed();
    enum class Daytime{ MORNING, DAY, NIGHT };
    Daytime daytime();
    int weekday();                              //  0: Sunday
    int hour();
    int minute();

    //  How many species were caught.
    int species_owned();
    bool owns(int dex);

    //  In a battle: who fights.
    int fighting_member();
    Member own_fighter();
    Member foe();
    BattleBrain::Situation situation(bool to_catch);

    //  Fills in what is on the map of the player now: the ground (scripts
    //  change it) and the people where they stand.
    void put_live(MapData& map);

private:
    GameBus& m_bus;
    const Edition m_edition;
    const Addresses& m_at;
    std::map<uint16_t, std::vector<uint8_t>> m_pages;
    std::map<uint32_t, std::vector<uint8_t>> m_rom;
    bool m_no_banks = false;
    bool m_no_ram_banks = false;

    //  A Color game keeps most of what counts in bank 1 of its work RAM, and
    //  now and then has another one in: that part is read by its bank.
    std::vector<uint8_t> read_page(uint16_t address, size_t bytes);

    Member read_member(uint16_t address, bool in_battle);
};


//  What the player can do on the way.
struct Abilities{
    bool cut = false;
    bool surf = false;
    bool whirlpool = false;
    bool waterfall = false;
    bool rock_smash = false;
};
enum class Way{
    WALK,       //  A step
    JUMP,       //  Down a ledge
    SLIDE,      //  Onto ice or a current, which carries on from there
    CUT,        //  Cut the tree first
    SURF,       //  Onto the water first
    WHIRLPOOL,  //  Make it still first
    WATERFALL,  //  Up it
    SMASH,      //  Smash the rock first
    EXIT,       //  Through an exit
    CROSS,      //  Over the edge onto the next map
};
struct Hop{
    Way way = Way::WALK;
    Step step = Step::DOWN;
    //  Where it ends.
    uint16_t map = 0;
    Tile to;
    //  An exit that takes the player along as soon as he steps on it. (The
    //  others: "step" has to be pressed on it.)
    bool by_itself = false;
};
struct Route{
    bool found = false;
    //  Every step of it can be taken as far as the program knows. False: on a
    //  map farther on something is in the way.
    bool clear = true;
    std::vector<Hop> hops;
    //  Where the search came to a place that only something else opens: a tree
    //  without CUT, water without SURF.
    bool needs_cut = false;
    bool needs_surf = false;
    bool needs_whirlpool = false;
    bool needs_waterfall = false;
};
//  All the maps, from the cartridge; the one the player is on from the memory.
class World{
public:
    explicit World(Memory& memory) : m_memory(memory){}

    //  Null: not known (the emulator cannot read the cartridge).
    const MapData* map(uint16_t number);
    //  The player is on "live" now. Kept until the next call.
    void update();
    const MapData& live() const{ return m_live; }
    //  The other maps can be read.
    bool knows_the_world();

    //  The cheapest way to the first place that "is_there" says yes to.
    //  "blocked": places of the live map that did not let the player through.
    Route find(
        Tile from, bool surfing, const Abilities& abilities,
        const std::vector<Tile>& blocked, bool people_move, bool through_walls,
        const std::function<bool(const MapData&, Tile)>& is_there
    );
    //  The ways do not leave the map: whoever comes back finds its boulders at
    //  their first places.
    void stay_here(bool on){ m_stay = on; }
    //  Beside a place, or across a counter from it: whether the player can talk
    //  to what is on it from here, and which way he has to look.
    static bool can_face(const MapData& map, Tile from, Tile place, Step& step);

private:
    Memory& m_memory;
    MapData m_live;
    std::map<uint16_t, std::unique_ptr<MapData>> m_maps;
    int m_readable = -1;
    bool m_stay = false;

    std::unique_ptr<MapData> read_map(uint16_t number);
    //  Makes the changes of the map's script, by the events of now.
    void change_blocks(MapData& map);
    //  "exit" there: from 1.
    bool lead_where(const MapData& map, const Exit& exit, uint16_t& number, uint8_t& there) const;
};


Step opposite(Step step);

//  A map in letters, for the AI. "around": only what is close to the player.
std::string draw_map(const MapData& map, Tile player, bool around);
std::string step_word(Step step);               //  "up"
//  "the nurse (person 1)"
std::string person_label(const Person& person);
//  What is on a place: "tall grass", "a sign".
std::string what_is_at(const MapData& map, Tile place);


//  The fewest pushes that bring a boulder (person "number" of the map) to a
//  place, with the player where he is now. False: there are none.
struct Push{
    Tile boulder;       //  Where it is before it
    Step step = Step::UP;
};
bool plan_pushes(const MapData& map, Tile player, int number, Tile to, std::vector<Push>& pushes);


//  A tool's work on the console: presses, and looks at what came of each.
class Routines{
public:
    //  A tool comes back after this many frames of the game (a minute).
    static const int MOST_FRAMES = 3600;

    Routines(Memory& memory, World& world, PlayConsole& console);

    PlayResult walk_to(const ToolInput& input);
    PlayResult talk(const ToolInput& input);
    PlayResult choose(const ToolInput& input);
    PlayResult battle(const ToolInput& input);
    PlayResult item(const ToolInput& input);
    PlayResult shop(const ToolInput& input);
    PlayResult heal(const ToolInput& input);
    PlayResult field_move(const ToolInput& input);
    PlayResult elevator(const ToolInput& input);
    PlayResult clean_bag(const ToolInput& input);
    PlayResult type_name(const ToolInput& input);

private:
    Memory& m_memory;
    World& m_world;
    ExactPad m_pad;

    //  --- The pad and the clock
    bool out_of_time() const{ return m_pad.frames() >= MOST_FRAMES; }
    void press(const std::string& button, int frames = 4, int after = 6);
    void wait(int frames);
    //  Waits until "is_so" is true; false: "frames" went by before.
    bool wait_until(const std::function<bool()>& is_so, int frames, int every = 4);

    //  --- Texts and menus
    enum class Now{
        FREE,           //  The player can walk.
        MENU,           //  A menu or a question waits.
        BATTLE,         //  A battle has begun, or its menu waits.
        BUSY,           //  Something still runs.
    };
    //  What was read on the way, for the result, and the page on the screen.
    std::string m_said;
    std::array<std::string, 2> m_page;
    bool m_page_new = true;
    //  A telephone call was on the screen.
    bool m_phone = false;
    void note_page(const Screen& screen);
    void end_page();
    //  What was said since the last call of it.
    std::string take_said();
    //  Reads the text on the screen through to its end or to a question, and
    //  presses B only where the game waits for a button.
    Now read_on(int frames);
    //  Moves the cursor onto an entry and looks whether it is there.
    bool move_cursor(int entry);
    //  Moves it there and presses A; true: something came of it.
    bool pick(int entry);
    bool pick(const std::string& word);
    bool press_and_see(const std::string& button);
    //  Closes every menu; true: the player can walk.
    bool close_menus();
    //  START, and the entry of that name (empty: only the menu).
    bool open_start_menu(const std::string& entry);
    //  "text", with what was said before it and the menu that waits after it.
    PlayResult finish(const std::string& text, bool is_error = false);

    //  --- Walking
    enum class Arrival{
        THERE,
        STOPPED,        //  Something came between: m_why.
        NO_WAY,
        LATE,           //  Out of time; it can go on.
    };
    std::string m_why;
    //  What to do with a wild Pokemon on the way.
    enum class Wild{ STOP, FIGHT, RUN } m_wild = Wild::STOP;
    void set_wild(const ToolInput& input);
    using Goal = std::function<bool(const MapData&, Tile)>;
    Arrival go(const Goal& goal);
    //  Takes the first steps of a way; true: they went as they should.
    bool ride(const Hop& hop);
    bool take_hops(const Route& route, std::vector<Tile>& blocked);
    //  Holds a direction for so many steps.
    void hold_steps(Step step, int count);
    //  Until a step or a scene is over; false: something else runs.
    bool wait_free(int frames);
    //  A battle began on the way. True: it is over, and the way goes on.
    bool battle_on_the_way();
    bool turn(Step step);
    Abilities abilities();
    //  The memory and the map as they are now.
    void look();
    //  To where the player can talk to the thing on "place", and faces it.
    Arrival go_to_face(const std::function<Tile()>& place, bool from_below);

    //  What an AI may call a place.
    struct Target{
        enum class Kind{ NONE, TILE, FACE, PERSON, MAP, CENTER, OUTSIDE };
        Kind kind = Kind::NONE;
        Tile tile;
        bool from_below = false;    //  It answers best to who stands below it.
        int person = 0;
        //  MAP: any of these. TILE, FACE and PERSON: on this one (none: where the
        //  player is).
        std::vector<uint16_t> maps;
        std::string name;
        std::string problem;
    };
    Target find_target(const ToolInput& input, const std::string& key);
    //  The same by numbers ("map_number", "person_number", "x" and "y"), for a
    //  program: also on another map (GameBoyStory/).
    Target target_by_number(const ToolInput& input);
    Arrival go_to(const Target& target);
    PlayResult arrival_result(Arrival arrival, const std::string& where);
    std::string place_now();

    //  --- Battles
    struct Orders{
        enum class What{ WIN, RUN, CATCH, MOVE, SWITCH, ITEM };
        What what = What::WIN;
        std::string word;           //  The move, the Pokemon, the item or the ball
        std::string on;
        int stop_below = 25;        //  In percent of the HP
    };
    enum class Fight{
        OVER,
        STOPPED,        //  A question, or a limit: m_why.
        FAILED,         //  The order could not be carried out: m_why.
        LATE,
    };
    Fight fight(const Orders& orders);
    //  One turn. False: it is not taken, m_why says why.
    bool fight_turn(const Orders& orders);
    //  What was done, turn by turn.
    std::vector<std::string> m_turns;
    //  The program has said that the HP are low, or they were from the start.
    bool m_low = false;
    bool m_switched = false;
    bool use_move(int index);
    //  In the menu of the team: this one, and SWITCH or USE.
    bool send_in(int member);
    uint8_t best_ball(const std::string& word);
    //  In the bag: the pocket of the item, and the cursor on it.
    bool open_pocket(Pocket pocket);
    bool find_in_bag(uint8_t item);
    //  The answer to a question of a battle; empty: the AI has to answer.
    std::string battle_answer(const std::string& text);

    //  --- Things
    int find_member(const std::string& words);
    //  In the bag, or anywhere; 0: no such item.
    uint8_t find_item(const std::string& words, bool in_bag);
    //  In a list with numbers: picks "count" of them.
    bool set_quantity(int count);
    PlayResult use_item(uint8_t item, const std::string& on, const std::string& forget);
    PlayResult give_item(uint8_t item, const std::string& on);
    PlayResult take_item(const std::string& from);
    //  After a TM or an item was put to use on a Pokemon: answers the
    //  questions about a move that has to go.
    Now learn(const std::string& forget);
    bool toss(uint8_t item, int count);
    //  The move at what is in front: button A, and YES to the question.
    bool use_at_front(int move);
    //  From the menu of the team.
    bool use_field_move(int move);
    PlayResult fly_to(const std::string& town);
    PlayResult tune_radio(const std::string& station);
    PlayResult push_boulder(const ToolInput& input);
};


}


void add_tests_GoldSilverCrystal(UnitTestDatabase& database);


}
}
}
#endif
