/*  Game Boy Story Generator: the model of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  An imitation of the game at button level, written by hand after the public
 *  disassemblies. What the game keeps in its memory is kept at the same place
 *  here (the names wCurMap, hWY, ... are those of the .sym file); the tables,
 *  the maps and the texts come from the checkout (Model_Gen1_Source.h).
 *
 *  The game runs in a thread of its own and only while a button (or none) is
 *  held: frame() is one picture of the console. So that a text, a menu or a
 *  walk can be written down one line after the other, as it happens.
 *
 */

#ifndef GBStoryGen_Model_Gen1_H
#define GBStoryGen_Model_Gen1_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <condition_variable>
#include <functional>
#include <initializer_list>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include "Model.h"
#include "Model_Gen1_Source.h"

namespace GBStoryGen{
namespace Gen1{


enum Key : uint8_t{
    KEY_A = 0x01, KEY_B = 0x02, KEY_SELECT = 0x04, KEY_START = 0x08,
    KEY_RIGHT = 0x10, KEY_LEFT = 0x20, KEY_UP = 0x40, KEY_DOWN = 0x80,
    KEY_ARROWS = 0xf0,
};
//  As the game writes down where somebody looks.
enum Facing{ FACE_DOWN = 0, FACE_UP = 4, FACE_LEFT = 8, FACE_RIGHT = 12 };

//  Thrown in the thread of the game to leave whatever runs.
enum class Leave{ RESET, GO_ON, QUIT };
//  Thrown when all Pokemon of the player have fainted: the map script ends here.
struct BlackedOut{};
//  Thrown when a script ends the map it runs on: the new one is wCurMap.
struct EnterMap{};

struct Spot{
    int x = 0;
    int y = 0;
};

using Tiles = std::array<uint8_t, 20 * 18>;

//  What the model keeps beside the memory of the game. Copied byte by byte.
struct Own{
    uint64_t random = 1;
    uint64_t frames = 0;
    int32_t in_game = 0;                //  0: the title screen comes
    int32_t view_old = 0;               //  The tiles on the screen are not the map's
    int32_t enter = 0;                  //  The map is entered anew
    int32_t arrow_on = 0;
};

//  A Pokemon in the memory of the game: where its record begins.
struct Fighter;

class Game final : public Model{
public:
    Game(const std::string& checkout, const std::string& edition, uint32_t seed);
    virtual ~Game();

    //  --- PlayConsole
    virtual const PokemonAutomation::AIPlaysAll::ClaudePlays::PadLayout& layout() const override;
    virtual void hold(const PokemonAutomation::AIPlaysAll::ClaudePlays::PadInput& input, std::chrono::milliseconds duration) override;
    virtual void mash(const std::string& button, std::chrono::milliseconds duration) override;
    virtual void wait(std::chrono::milliseconds duration) override;
    virtual bool screen(const std::function<void(const PokemonAutomation::ImageViewRGB32&)>& use) override;
    virtual std::string read_text(const PokemonAutomation::ImageViewRGB32& picture) override;
    virtual void settle() override{}
    virtual PokemonAutomation::AIPlaysAll::ClaudePlays::GameBus* bus() override{ return this; }
    virtual bool stand_still() override{ return true; }
    //  --- StoryConsole
    virtual void reset() override;
    virtual uint64_t frames() const override{ return m_own.frames; }
    //  --- GameBus
    virtual std::vector<uint8_t> read(uint32_t address, size_t bytes) override;
    virtual std::vector<uint8_t> read_bank(uint16_t bank, uint16_t address, size_t bytes) override;
    //  --- Model
    virtual std::string describe() override;
    virtual void trace(std::ostream* stream) override{ m_trace = stream; }
    virtual std::string keep() const override;
    virtual bool go_on_from(const std::string& state) override;
    virtual bool set_event(const std::string& name, bool on) override;
    virtual bool set_badge(int number, bool on) override;
    virtual bool give_item(const std::string& name, int count) override;
    virtual bool give_pokemon(const std::string& species, int level) override;
    virtual void give_money(int amount) override;
    virtual bool put_player(const std::string& map, int x, int y) override;
    virtual void heal_team() override;

private:
    //  --- Model_Gen1.cpp: the thread, the frames, the memory
    void run_frames(uint8_t keys, uint64_t count);
    void order(Leave what);
    void thread();
    void frame();
    void frames(int count){ for (int c = 0; c < count; c++) frame(); }
    void write_cartridge();
    void read_names();

    uint8_t& ram(int address){ return m_ram[(size_t)(address & 0xffff)]; }
    uint8_t ram(int address) const{ return m_ram[(size_t)(address & 0xffff)]; }
    //  Two bytes: the high one first (HP), or the low one first (addresses).
    int big(int address) const{ return ram(address) * 256 + ram(address + 1); }
    void set_big(int address, int value){ ram(address) = (uint8_t)(value >> 8); ram(address + 1) = (uint8_t)value; }
    int little(int address) const{ return ram(address) + ram(address + 1) * 256; }
    void set_little(int address, int value){ ram(address) = (uint8_t)value; ram(address + 1) = (uint8_t)(value >> 8); }
    bool bit(int address, const char* name) const{ return ((ram(address) >> c(name)) & 1) != 0; }
    void set_bit(int address, const char* name, bool on = true){
        const uint8_t mask = (uint8_t)(1 << c(name));
        ram(address) = (uint8_t)(on ? ram(address) | mask : ram(address) & ~mask);
    }
    void copy_name(int address, const std::vector<uint8_t>& name, int length);
    std::string name_in(int address) const;

    //  A constant of the disassembly. The names are written out in the program:
    //  they are kept by the place where they stand.
    int c(const char* name) const;
    uint8_t random();                               //  0 to 255
    void note(const std::string& what);

    //  The keys as the game reads them.
    void joypad();
    void joypad_slowly();
    void delay(int count){ frames(count); }

    //  --- Model_Gen1_Title.cpp: from the title screen into the game
    void title();
    bool main_menu();
    void new_game();
    void introduction();
    void options();
    void name_screen(int address, const char* title);
    std::string ask_name(int address, const char* kind, const std::vector<std::string>& names);
    bool has_save();
    void write_save();
    bool read_save();
    bool save_menu();                               //  With its questions
    void hall_of_fame();

    //  --- Model_Gen1_Text.cpp: the screen, texts, menus
    Tiles screen_tiles();
    void show_tiles(const Tiles& tiles);
    void show_map();                                //  Draws the map over everything
    uint8_t* tiles();                               //  Up to date
    void tile(int x, int y, uint8_t value);
    uint8_t tile_at(int x, int y);
    void write(int x, int y, const std::string& text);
    void write_name(int x, int y, int address);
    void write_bytes(int x, int y, const std::vector<uint8_t>& letters, bool single = false);
    void write_number(int x, int y, int value, int digits, bool zeros = false, bool left = false);
    void write_money(int x, int y, int value);      //  With its sign, right aligned at x + 6
    void frame_box(int left, int top, int right, int bottom);
    void clear(int left, int top, int right, int bottom);
    void money_box();

    //  In the box at the bottom, which is drawn anew.
    void print(const char* label);
    void print_more(const char* label);             //  Goes on in the box as it is
    void print_text(Label from);
    void run_text(int bank, int address);
    void letters(int address_kind, int bank, int& address);
    void one_letter(uint8_t letter);
    void letter_delay();
    void wait_for_button();                         //  A or B, with the arrow blinking
    void prompt();                                  //  The arrow, and waits
    void scroll_line();
    void set_buffer(int address, const std::string& text);

    int menu();                                     //  HandleMenuInput: the keys
    void place_cursor();
    void menu_at(int x, int y, int last, int current, int keys);
    //  Two answers in a box; true: the first one.
    bool two_options(int x, int y, const char* first, const char* second, int width, bool blank, int start = 0);
    bool yes();
    enum ListKind{ LIST_TEAM_BOX, LIST_MOVES, LIST_PRICED, LIST_ITEMS, LIST_SPECIAL };
    //  The place in the list, or -1. After it: wCurListMenuItem, wItemQuantity.
    int list_menu(int pointer, ListKind kind, bool with_prices, int* scroll = nullptr, int* current = nullptr);
    bool ask_quantity(bool priced, int most, int price);

    //  --- Names and tables
    const std::string& item_name(int item);
    const std::string& move_name(int move);
    const std::string& species_name(int species);
    const std::string& trainer_name(int trainer);
    int price_of(int item);
    int dex_of(int species) const;
    int move_of_machine(int item) const;            //  0: it is no TM or HM
    bool is_key_item(int item) const;

    //  --- Model_Gen1_Map.cpp: the overworld
    void overworld();
    void enter_map();
    void load_map_header();
    void load_map_people();
    void load_block_map();
    void load_toggle_list();
    void special_warp();                            //  FLY, a hole, a blackout
    void pass();                                    //  Once through the loop
    void step_ends();
    bool new_battle();
    void battle_occurred();
    void advance_player();
    void joypad_overworld();
    bool hidden_event();
    void press_a();
    int text_in_front(bool with_signs);
    bool collision_on_land();
    bool collision_on_water();
    bool pair_collision(const char* table, int from, int to);
    bool handle_ledge();
    bool passable(int tile);
    void warps_after_step();
    bool warps_after_collision();
    bool extra_warp_check();
    void take_warp(int number);
    bool on_door_or_warp_tile();
    void map_connections();
    void boulder_push();
    void run_map_script();
    void black_out();
    void update_people();
    void update_person(int number);
    bool person_may_step(int number, int dx, int dy);
    void put_view_pointer();
    int block_at(int x, int y) const;               //  Of a step's place
    int tile_in_map(int x, int y) const;            //  Its lower left tile
    int tile_in_block(int x, int y, int right, int down) const;
    Spot in_front(int steps = 1) const;
    void replace_block(int block_x, int block_y, int block);
    bool outside_map(int map) const;
    bool poison_step();
    bool controlled() const;                        //  The game walks, not the player
    void set_player_facing(int facing);
    int person_address(int number, int field) const{ return wSpriteStateData1 + number * 16 + field; }
    int person_address2(int number, int field) const{ return wSpriteStateData2 + number * 16 + field; }
    Spot person_at(int number) const;
    bool person_hidden(int number) const;
    bool trainer_in_sight(int header, int number);
    void trainers(const char* headers);             //  Whoever sees the player comes
    void talk_to_trainer(Label header);
    void trainer_fight(Label header, int person, bool seen);
    int header_event(Label header) const;
    void set_party_of(int trainer_class, int number);
    void safari_steps();
    void safari_balls();
    void safari_ends();
    int safari_for_less();                          //  The balls for what is left
    void safari_gate();

    //  --- What the scripts of the maps are written with
    bool event(const char* name) const;
    void set(const char* name){ change_event(c(name), true); }
    void reset(const char* name){ change_event(c(name), false); }
    void change_event(int number, bool on);
    bool has(const char* item) const{ return count_of(c(item)) > 0; }
    int count_of(int item) const;
    //  Into the bag, with the names for the texts; false: no room.
    bool give(const char* item, int count = 1);
    bool give(int item, int count = 1);
    bool add_to(int list, int most, int item, int count);
    void take(const char* item, int count = 1){ take(c(item), count); }
    void take(int item, int count = 1);
    void take_at(int list, int place, int count);
    bool give_mon(int species, int level);          //  With its questions
    bool give_mon(const char* species, int level){ return give_mon(c(species), level); }
    void show(const char* object){ toggle(object, true); }
    void hide(const char* object){ toggle(object, false); }
    void toggle(const char* object, bool shown);
    bool shown(const char* object) const;
    //  The text of a map by its constant ("TEXT_OAKSLAB_OAK1").
    void tell(const char* text){ display_text(c(text)); }
    //  Only A and B from here on, or everything again.
    void lock(){ ram(wJoyIgnore) = 0xfc; }
    void unlock(){ ram(wJoyIgnore) = 0; }
    bool yellow() const{ return m_source.yellow(); }
    //  "!" over somebody's head.
    void bubble(){ delay(80); }
    //  Offers something, gives it and remembers that by an event.
    void present(const char* got, const char* item, const char* offers, const char* received, const char* no_room, const char* after, int count = 1);
    //  One of Oak's aides: something for so many kinds that were caught.
    void aide(const char* got, int kinds, const char* item, const char* after);
    //  What a leader of a gym says and does. "won" comes with the badge.
    struct Leader{
        const char* opponent;
        int number;                                 //  Of his team
        int badge;
        const char* beaten;                         //  Events
        const char* got;
        const char* machine;
        const char* before;                         //  Texts
        const char* loses;
        const char* badge_info;
        const char* received;
        const char* no_room;
        const char* after;
    };
    void leader(const Leader& who, const std::function<void()>& won);
    //  Yellow: the two of them come, fight and vanish.
    struct Pair{
        const char* jessie;
        const char* james;
        const char* show_jessie;
        const char* show_james;
        std::string jessie_way;
        std::string james_way;
        int number;
        const char* first;
        const char* second;
        const char* loses;
        const char* last;
        const char* beaten;
    };
    void jessie_and_james(const Pair& who, const char* player_way);
    //  A guide in a gym: before and after the badge.
    void guide(int badge, const std::function<void()>& before, const char* after);
    //  A Pokemon, with the question for its name.
    void ask_nickname(int address);
    void dex_page(int species);
    //  In this pass nobody looks out for the player.
    void no_trainers(){ m_no_trainers = true; }
    //  The box opens, says it, waits and closes.
    void say(const char* label);
    void say(const std::function<void()>& what);
    void display_text(int number);
    void text_of_pointer(int number);
    void open_text();
    void close_text(bool wait);
    void face(int person, int facing);
    //  "DDLRU": steps, one letter each; "d", "u", "l", "r": looks that way.
    void person_walks(int person, const std::string& way);
    void person_and_player_walk(int person, const std::string& way, const std::string& player_way);
    void player_walks(const std::string& way);
    //  The same through the game's own list: the loop of the map goes on.
    void simulate(const std::string& way);
    bool simulating() const{ return ram(wSimulatedJoypadStatesIndex) != 0; }
    void put_person(int person, int x, int y);
    //  Steps from one place to another, first up and down (or first aside).
    static std::string way_to(Spot from, Spot to, bool aside_first = false);
    //  True: won. Lost: BlackedOut, unless "may_lose".
    bool fight(const char* trainer_class, int number, const char* lost_text = nullptr, bool may_lose = false);
    bool fight_with(int opponent, int number, bool may_lose);
    //  Red and Blue: which of the three teams the rival has, by what he took.
    int rival_team(int first, int in_yellow) const{
        if (yellow()){
            return in_yellow;
        }
        const int his = ram(wRivalStarter);
        return his == c("STARTER2") ? first : his == c("STARTER3") ? first + 1 : first + 2;
    }
    //  The one that the map says for this person.
    bool fight_person(int person, const char* lost_text);
    bool on(int x, int y) const{ return ram(wXCoord) == x && ram(wYCoord) == y; }
    Spot here() const{ return Spot{ram(wXCoord), ram(wYCoord)}; }
    int facing() const{ return ram(wSpriteStateData1 + 9); }
    bool on_map(const char* name) const{ return ram(wCurMap) == c(name); }
    //  The place in a list of the scripts ("dbmapcoord"), from 1; 0: not there.
    int coords(const char* label, Spot place) const;
    int coords(const char* label) const{ return coords(label, here()); }
    void maps_frames(int count);                    //  The people walk on
    void warp_to(const char* map, int warp);
    void drop_to(const char* map, int number);
    bool just_loaded();                             //  Once after the map is entered
    bool just_loaded_again();
    void nurse();
    void shop(int address, int bank);
    void vending_machine();
    void elevator_list(std::initializer_list<const char*> floors, const char* warps);
    void hidden_item();
    void hidden_coins();
    bool pay(int amount);                           //  False: not enough
    int money() const;
    void set_money(int amount);
    void pick_up_item();
    void heal();
    //  A door of Silph Co.: its block, the block that closes it, its event.
    struct SilphDoor{
        int x;
        int y;
        int closed;
        const char* unlocked;
    };
    void silph_doors(const std::vector<SilphDoor>& doors);
    void spinners(const char* table);               //  Plates that send the player on
    //  A floor of the Seafoam Islands: its two holes, and what a boulder in them does.
    struct SeafoamFloor{
        const char* map_below;
        Spot holes[2];
        const char* down[2];
        const char* here[2];
        const char* below[2];
    };
    bool seafoam_floor(const SeafoamFloor& floor);
    bool falls_down(const char* map, Spot hole, int number);
    void quiz(int gate, bool yes_is_right);
    void cinnabar_gates();
    void cinnabar_trainer(int person);
    void badge_guard(int number);
    bool boulder_is_at(int x, int y) const;
    //  Once the box has closed: what a text begins (a battle, a walk).
    void then(std::function<void()> what){ m_then = std::move(what); }
    void walk_step(int person, char way, char player_way, int passes);
    void add_scripts();                             //  All of them:
    void add_scripts_pallet();
    void oaks_lab();
    void add_scripts_viridian();
    void add_scripts_pewter();
    void add_scripts_cerulean();
    void add_scripts_vermilion();
    void add_scripts_celadon();
    void add_scripts_lavender();
    void add_scripts_saffron();
    void add_scripts_fuchsia();
    void add_scripts_seafoam();
    void add_scripts_cinnabar();
    void add_scripts_league();
    void add_scripts_elite();
    void add_scripts_everywhere();
    using Handler = std::function<void()>;
    void on_text(const char* label, Handler what){ m_texts[label] = std::move(what); }
    void on_map_script(const char* map, Handler what);
    //  After whoever fights by a trainer's header there has lost.
    void on_trainer_beaten(const char* map, Handler what){ m_beaten[c(map)] = std::move(what); }
    void on_hidden(const char* routine, Handler what){ m_hidden[routine] = std::move(what); }

    //  --- Model_Gen1_Menus.cpp: START and what is behind it
    void start_menu();
    void start_team();
    void start_bag();
    bool field_move(int member, int move);
    //  The place in the team, or -1. "under" is written below the list.
    int party_menu(const char* under, int machine_move = 0, bool may_cancel = true);
    void draw_party(int machine_move);
    void status_screen(int member);
    void switch_members(int first);
    enum class Used{ NO, YES, LEAVES };             //  LEAVES: back to the map
    Used use_item(int item, int place);
    bool use_on_member(int item, int member);
    Used use_machine(int item);
    Used use_ball(int item);
    Used use_flute();
    bool learn_move(int member, int move);          //  With the questions
    int which_move(int member, const char* under);
    void fly_menu();
    bool use_bicycle();
    bool use_surf();
    void use_cut();
    bool use_rod(int item);

    //  --- Model_Gen1_Pokemon.cpp: records, levels, evolutions
    int member(int index) const;                    //  Its address
    int base(int species, int field) const;
    int stat_of(int base_value, int dv, int stat_exp, int level, bool hp) const;
    void reckon_stats(int record, bool keep_damage);
    int experience_for(int species, int level) const;
    int level_for(int species, int experience) const;
    void new_record(int record, int species, int level, int dvs, bool in_team);
    void moves_until(int species, int level, int moves);
    int move_at_level(int species, int level) const;
    bool add_to_team(int species, int level, int dvs);
    bool add_to_box(int species, int level, int dvs);
    bool any_alive() const;
    int max_pp(int move, int ups) const;
    void check_evolutions();
    bool evolve(int index, int into, bool may_stop);
    bool stone_evolves(int item, int member_index);
    void gain_experience();
    bool learns_machine(int species, int item) const;
    void owned(int species);

    //  --- Model_Gen1_Battle*.cpp
    enum Outcome{ BATTLE_WON, BATTLE_LOST, BATTLE_FLED, BATTLE_CAUGHT };
    Outcome battle(bool trainer);
    bool wild_encounter();
    void battle_screen();
    void draw_hud();
    void send_out(int index);
    void enemy_sends_out(int index);
    void load_enemy(int species, int level, int dvs);
    void to_battle_struct(int index);
    void from_battle_struct();
    enum class Turn{ FIGHTS, USED, ENDS };
    Turn battle_menu();
    bool choose_move();
    void battle_text(const char* label);
    void enemy_chooses();
    bool one_attack(bool player);                   //  True: somebody fainted or it ended
    bool may_move(bool player);
    bool hits(bool player);
    void do_move(bool player);
    void side_effect(bool player, int effect, bool sure);
    int damage_of(bool player, bool critical, int power, int type, int& effectiveness);
    void lose_hp(bool player_side, int amount);
    void change_stage(bool player_side, int stat, int by, bool by_foe);
    void set_stages_stats(bool player_side);
    bool residual_damage(bool player);
    bool faints();                                  //  True: the battle goes on
    bool choose_next(bool must);
    bool try_run();
    void win_money();
    void enemy_uses_item();
    void old_man_battle(const char* species);
    //  Yellow: Oak catches the first one himself.
    void pikachu_battle();
    void pikachu_follows(bool on);
    //  Yellow: Oak's PIKACHU likes and dislikes things; "what" is a name of the
    //  disassembly, "index" its place in the team (-1: wherever it is).
    void pikachu_feels(const char* what, int index = -1);
    bool pikachu_is_there(Spot place) const;
    void safari_turn(int what);
    void damage_text(int effectiveness, bool critical);

    //  --- Fields
    Source m_source;
    std::string m_edition;
    std::ostream* m_trace = nullptr;
    std::vector<uint8_t> m_ram;
    std::shared_ptr<const std::vector<uint8_t>> m_save;     //  The cartridge RAM
    Own m_own;
    uint64_t m_seed;

    std::unordered_map<std::string, Handler> m_texts;
    std::unordered_map<std::string, Handler> m_hidden;
    std::unordered_map<int, Handler> m_map_scripts;
    std::unordered_map<int, Handler> m_beaten;
    //  For the maps without a script of their own: who fights there.
    std::unordered_map<int, std::string> m_map_trainers;
    mutable std::unordered_map<const char*, int> m_constants;
    std::vector<std::string> m_item_names;
    std::vector<std::string> m_move_names;
    std::vector<std::string> m_species_names;
    std::vector<std::string> m_trainer_names;
    std::unordered_map<int, std::string> m_map_names;

    //  Where the next letter of a text goes.
    int m_text_x = 1;
    int m_text_y = 14;
    bool m_text_delay = true;
    //  In a battle.
    bool m_ran = false;
    bool m_over = false;
    int m_battle_kind = 0;
    bool m_ghost = false;                   //  Without the SILPH SCOPE
    bool m_enemy_used_item = false;
    //  B in the list below START closes it, and START too.
    bool m_close_start = false;
    //  Of the text that runs: it closes without waiting for a button.
    bool m_no_wait = false;
    bool m_no_trainers = false;
    int m_talking = 0;
    std::function<void()> m_then;
    std::string m_end_text;                 //  What a trainer says when beaten

    //  The thread of the game, and what the caller gives it.
    std::thread m_thread;
    std::mutex m_lock;
    std::condition_variable m_turn;
    bool m_game_runs = false;
    bool m_ordered = false;
    bool m_gone = false;
    Leave m_order = Leave::QUIT;
    std::string m_fault;
    uint64_t m_frames_left = 0;
    uint8_t m_keys = 0;

    //  The last moment at which only the memory counts, and what was held
    //  since: from there keep() can bring the game back to where it is.
    struct Quiet{
        std::vector<uint8_t> ram;
        std::shared_ptr<const std::vector<uint8_t>> save;
        Own own;
        std::vector<std::pair<uint8_t, uint32_t>> held;
    };
    Quiet m_quiet;
    bool m_is_quiet = false;
    bool m_script_walks = false;                    //  simulate(), by the script of the map
    void take_quiet();

    //  The names of the memory that the model uses.
#define GEN1_NAME(name) int name = 0;
#include "Model_Gen1_Names.h"
#undef GEN1_NAME
};


}
}
#endif
