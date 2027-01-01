/*  AIPlaysAll AI Plays: Pokemon Gold, Silver and Crystal in an emulator, tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  No game is needed: the console of these tests is a small imitation of the
 *  game with a few made-up maps. It keeps its numbers where the game keeps them
 *  and moves the player, writes texts and runs menus frame by frame. It is
 *  written on its own, not with the code it tests.
 *
 */

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "../ClaudePlays_AnyGame.h"
#include "ClaudePlays_GoldSilverCrystal.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace{

using namespace GoldSilverCrystal;
using std::to_string;


struct Checks{
    std::string failures;

    void check(bool good, const std::string& what){
        if (!good && failures.size() < 4000){
            failures += what + ". ";
        }
    }
    UnitTestResult result() const{
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};
bool holds(const std::string& text, const std::string& part){
    return text.find(part) != std::string::npos;
}

//  Species, by the numbers of the Pokedex.
const uint8_t PIDGEY = 16;
const uint8_t RATTATA = 19;
const uint8_t CYNDAQUIL = 155;
const uint8_t TOTODILE = 158;


//
//  The small game
//

class SmallGame;

//  The memory of a Color game: the program has to ask for bank 1 of its work RAM
//  by its number, for here another one is always in.
class ColorBus : public MadeUpBus{
public:
    bool gives_banks = true;
    uint16_t box_count = 0;
    int boxed = 0;

    uint8_t own(uint32_t address){ return MadeUpBus::read(address, 1)[0]; }
    virtual std::vector<uint8_t> read(uint32_t address, size_t bytes) override{
        std::vector<uint8_t> ret = MadeUpBus::read(address, bytes);
        for (size_t c = 0; gives_banks && c < bytes; c++){
            if (address + c >= 0xd000 && address + c < 0xe000){
                ret[c] = 0xa5;
            }
        }
        return ret;
    }
    virtual std::vector<uint8_t> read_bank(uint16_t bank, uint16_t address, size_t bytes) override{
        if (!gives_banks){
            return {};
        }
        if (address >= 0xd000 && address < 0xe000){
            return bank == 1 ? MadeUpBus::read(address, bytes) : std::vector<uint8_t>(bytes, 0xa5);
        }
        if (address >= 0xa000 && address < 0xc000){
            std::vector<uint8_t> ret(bytes, 0xff);
            if (bank == 1 && address == box_count){
                ret[0] = (uint8_t)boxed;
            }
            return ret;
        }
        return MadeUpBus::read_bank(bank, address, bytes);
    }
};

struct Keys{
    std::vector<std::string> held;
    std::vector<std::string> pressed;

    bool holds(const char* button) const{ return std::find(held.begin(), held.end(), button) != held.end(); }
    bool hit(const char* button) const{ return std::find(pressed.begin(), pressed.end(), button) != pressed.end(); }
};
//  A text, a menu, ... that lies on the screen.
struct Part{
    virtual ~Part() = default;
    //  Draws it, also after what lay over it has gone.
    virtual void draw(SmallGame& game) = 0;
    //  One frame. True: it goes away.
    virtual bool tick(SmallGame& game, const Keys& keys) = 0;
    std::function<void()> then;
};

struct SmallMap{
    uint16_t number = 0;
    uint8_t tileset = 0;
    uint8_t environment = 0;
    std::vector<std::string> rows;
    std::vector<Exit> exits;
    std::vector<Sign> signs;
    struct Someone{
        uint8_t picture = 0;
        Tile at;
        bool walks = false;
        uint8_t item = 0;
        uint8_t trainer = 0;
        int flag = -1;
        std::vector<std::string> says;
        uint8_t times = 0xff;       //  A bit for the morning, the day, the night
    };
    std::vector<Someone> people;
    std::array<Connection, 4> connections;
    std::vector<std::vector<std::string>> sign_texts;
};
const char* const TOWN_NAME = "Violet City";
const char* const ROUTE_NAME = "Route 36";
const char* const SEA_NAME = "Route 32";
const char* const CENTER_NAME = "Violet Pokecenter 1F";
const char* const MART_NAME = "Violet Mart";
const char* const CAVE_NAME = "Union Cave 1F";
const char* const ICE_NAME = "Ice Path 1F";
const char* const ELEVATOR_NAME = "Goldenrod Dept. Store Elevator";

class SmallGame : public PlayConsole{
public:
    ColorBus memory;
    const Edition edition;
    const Addresses& at;
    std::vector<SmallMap> maps;
    int frames = 0;
    //  A wild Pokemon after so many steps in the grass, the telephone after so
    //  many steps at all; 0: never.
    int steps_to_battle = 0;
    int steps_to_call = 0;
    uint8_t wild = RATTATA;
    int wild_level = 3;
    int wild_hp = 14;
    bool caught = false;
    int own_damage = 6;             //  Of a move of the player
    int foe_damage = 3;
    int foes = 1;                   //  How many a trainer has
    bool learns = false;            //  A new move after the next battle
    bool tree_is_empty = true;
    std::vector<std::string> presses;
    std::vector<std::shared_ptr<Part>> parts;
    bool with_cartridge;

    explicit SmallGame(Edition which, bool cartridge = true);

    int get(int address){ return memory.own((uint32_t)address); }
    void set(int address, int value){ memory.set8((uint32_t)address, (uint8_t)value); }
    int get_big(int address){ return get(address) * 256 + get(address + 1); }
    void set_big(int address, int value){
        set(address, value / 256);
        set(address + 1, value % 256);
    }

    //  --- What the player has
    void add_member(uint8_t species, int level, int hp, int max_hp, const std::vector<std::pair<int, int>>& moves, const std::string& nickname);
    int member_at(int index) const{ return at.wPartyMons + index * 0x30; }
    int move_of(int index, int place){ return get(member_at(index) + 2 + place); }
    int pp_of(int index, int place){ return get(member_at(index) + 0x17 + place); }
    void set_move(int index, int place, int move, int pp = 15){
        set(member_at(index) + 2 + place, move);
        set(member_at(index) + 0x17 + place, pp);
    }
    int hp_of(int index){ return get_big(member_at(index) + 0x22); }
    void set_hp(int index, int hp){ set_big(member_at(index) + 0x22, hp); }
    int max_hp_of(int index){ return get_big(member_at(index) + 0x24); }
    std::string nickname_of(int index){ return name_text(memory.MadeUpBus::read((uint32_t)(at.wPartyMonNicknames + 11 * index), 11), 0, 11); }
    int who_knows(int move){
        for (int c = 0; c < 4 * get(at.wPartyCount); c++){
            if (move_of(c / 4, c % 4) == move){
                return c / 4;
            }
        }
        return -1;
    }
    //  Where a pocket is: how many, then the things (with how many of each).
    int pocket_at(Pocket pocket) const{ return pocket == Pocket::ITEMS ? at.wNumItems : pocket == Pocket::BALLS ? at.wNumBalls : at.wNumKeyItems; }
    void give(uint8_t item, int count);
    int count_of(uint8_t item);
    void take(uint8_t item, int count);
    void set_money(int money){
        set(at.wMoney, money / 65536);
        set_big(at.wMoney + 1, money % 65536);
    }
    int money(){ return get(at.wMoney) * 65536 + get_big(at.wMoney + 1); }
    bool flag(int number){ return (get(at.wEventFlags + number / 8) >> number % 8 & 1) != 0; }
    void set_flag(int number){ set(at.wEventFlags + number / 8, get(at.wEventFlags + number / 8) | 1 << number % 8); }
    bool badge(int number){ return (get(at.wJohtoBadges) >> number & 1) != 0; }

    //  --- The screen
    void put(int x, int y, uint8_t tile){
        if (x >= 0 && x < 20 && y >= 0 && y < 18){
            set(at.wTilemap + y * 20 + x, tile);
        }
    }
    void write(int x, int y, const std::string& text);
    void clear(){
        for (int c = 0; c < 360; c++){
            set(at.wTilemap + c, 0x7f);
        }
    }
    void box(int left, int top, int right, int bottom);
    //  The numbers of a menu, and its cursor. "row" and "column" from 0.
    void cursor(int x, int y, int rows, int columns, int down, int across, int row, int column, bool scrolls = false);
    void push(std::shared_ptr<Part> part, std::function<void()> then = nullptr);
    void say(const std::vector<std::string>& pages, std::function<void()> then = nullptr, bool waits = true);
    void ask(int x, int y, const std::vector<std::string>& entries, std::function<void(int)> answer, const std::string& under = "");
    //  A text whose last page stays while YES or NO is chosen (0: YES).
    void question(const std::vector<std::string>& pages, std::function<void(int)> answer);
    void draw_view();
    void close_all();

    //  --- The maps
    uint16_t number_of(const std::string& name) const{ return map_by_name(edition, name); }
    SmallMap& map_of(const std::string& name);
    int map(){ return get(at.wMapGroup) * 256 + get(at.wMapNumber); }
    std::string map_words(){ return map_name(edition, (uint16_t)map()); }
    void enter(uint16_t number, Tile place);
    void enter(const std::string& name, Tile place){ enter(number_of(name), place); }
    SmallMap& here();
    Tile player(){ return Tile{get(at.wXCoord), get(at.wYCoord)}; }
    void place_person(int number, Tile place);
    Tile person_place(int number){ return Tile{get(at.wObjectStructs + 40 * number + 0x10) - 4, get(at.wObjectStructs + 40 * number + 0x11) - 4}; }
    void remove_person(int number);
    char letter(Tile place);
    void change(Tile place, char letter);
    void look_to(int direction){ set(at.wPlayerDirection, direction * 4); }
    void start_menu();
    void pack(bool in_battle);
    void team_menu(const std::function<bool(int)>& chosen, const std::string& under, bool cancel = true);
    void change_places(int one, int other);
    void forget_menu(int member, int move, std::function<void()> then);
    void call();

    //  --- Battles
    void begin_battle(uint8_t species, int level, int hp, bool trainer, int type = 0);
    void battle_menu();
    void foe_moves(std::function<void()> then);
    void foe_faints();
    void end_battle();
    void sync_fighter();
    int fighter(){ return get(at.wCurBattleMon); }
    int foe_hp(){ return get_big(at.wEnemyMon + 0x10); }

    //  --- The console
    virtual const PadLayout& layout() const override{ return game_boy_layout(); }
    virtual void hold(const PadInput& input, std::chrono::milliseconds duration) override{
        const int count = (int)std::llround((double)duration.count() / 16.7427);
        for (int c = 0; c < count; c++){
            frame(input.buttons);
        }
    }
    virtual void mash(const std::string& button, std::chrono::milliseconds duration) override{
        PadInput input;
        input.buttons = {button};
        hold(input, duration);
    }
    virtual void wait(std::chrono::milliseconds duration) override{
        hold(PadInput(), duration);
    }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        ImageRGB32 picture(160, 144);
        use(picture);
        return true;
    }
    virtual std::string read_text(const ImageViewRGB32&) override{ return ""; }
    virtual void settle() override{}
    virtual GameBus* bus() override{ return &memory; }
    virtual bool stand_still() override{ return true; }

private:
    std::vector<std::string> m_held;
    int m_loading = 0;              //  Frames until a new map runs
    int m_busy = 0;                 //  Frames of the step or the turn that is made
    int m_moving = -1;              //  The direction of the step that is made
    int m_forced = -1;              //  A step that the game makes by itself
    int m_length = 1;               //  Of the step: 2 over a ledge
    bool m_climbing = false;
    int m_steps = 0;
    int m_all_steps = 0;
    //  The blocks of a tileset: the collision bytes of their four places.
    struct Blocks{
        uint8_t tileset = 0;
        std::vector<std::array<uint8_t, 4>> list;
    };
    std::vector<Blocks> m_blocks;

    uint8_t block_of(uint8_t tileset, const std::array<uint8_t, 4>& tiles);
    static uint8_t collision_of(char letter);
    std::vector<uint8_t> blocks_of(const SmallMap& map);
    void write_cartridge();
    void frame(const std::vector<std::string>& buttons);
    void walk(const Keys& keys);
    void redraw();
    //  The arrow of a menu below another one is an empty one.
    void leave_arrows();
    void show_state();
    Tile ahead(int direction, int steps = 1){
        const Tile from = player();
        return Tile{
            from.x + (direction == 3 ? steps : direction == 2 ? -steps : 0),
            from.y + (direction == 0 ? steps : direction == 1 ? -steps : 0),
        };
    }
    int facing(){ return get(at.wPlayerDirection) / 4 % 4; }
    int person_on(Tile place);
    void begin_step(int direction, int length = 1);
    void step_ends();
    bool take_exit();
    void press_a();
    void press_a_on_ground(Tile to);
    bool open(Tile from, Tile place, int direction);
    void field_move(int member, int move);
    void fly_map();
    void use_item(uint8_t item);
    void toss_item(uint8_t item);
    void give_item(uint8_t item);
    void throw_ball(uint8_t item);
};


//  A text in the box at the bottom, page by page, a letter each frame.
struct Talk : public Part{
    std::vector<std::string> pages;
    bool waits = true;
    size_t page = 0;
    size_t letters = 0;
    int blink = 0;
    int after = 0;

    virtual void draw(SmallGame& game) override{
        game.box(0, 12, 19, 17);
        const std::string text = page < pages.size() ? pages[page].substr(0, letters) : "";
        const size_t line = text.find('\n');
        game.write(1, 14, text.substr(0, line));
        if (line != std::string::npos){
            game.write(1, 16, text.substr(line + 1));
        }
    }
    virtual bool tick(SmallGame& game, const Keys& keys) override{
        if (letters < pages[page].size()){
            letters++;
            draw(game);
            blink = 0;
            return false;
        }
        const bool last = page + 1 == pages.size();
        if (last && !waits){
            return ++after > 10;
        }
        //  (The last page of a talk shows no arrow.)
        if (!last){
            blink++;
            game.put(18, 17, blink / 16 % 2 == 0 ? 0xee : 0x7a);
        }
        if (keys.hit("A") || keys.hit("B")){
            if (last){
                return true;
            }
            page++;
            letters = 0;
            draw(game);
        }
        return false;
    }
};

//  Entries below each other with the arrow in front of them.
struct Column : public Part{
    int x = 0;
    int y = 0;
    int step = 2;
    int width = 6;
    std::vector<std::string> entries;
    int current = 0;
    bool frame = true;
    bool back = true;
    //  A screen of its own.
    bool whole = false;
    //  What the box at the bottom says meanwhile.
    std::string under;
    //  -1: B. True: the menu goes away.
    std::function<bool(int)> chosen;

    virtual void draw(SmallGame& game) override{
        if (whole){
            game.clear();
        }
        if (!under.empty()){
            game.box(0, 12, 19, 17);
            game.write(1, 14, under.substr(0, under.find('\n')));
            game.write(1, 16, holds(under, "\n") ? under.substr(under.find('\n') + 1) : "");
        }
        if (frame){
            game.box(x - 1, y - step, x + width + 1, y + (int)entries.size() * step - (step == 2 ? 1 : 0));
        }
        for (size_t c = 0; c < entries.size(); c++){
            game.write(x + 1, y + (int)c * step, entries[c]);
        }
        arrow(game);
    }
    void arrow(SmallGame& game){
        for (size_t c = 0; c < entries.size(); c++){
            game.put(x, y + (int)c * step, 0x7f);
        }
        game.cursor(x, y, (int)entries.size(), 1, step, 0, current, 0);
    }
    virtual bool tick(SmallGame& game, const Keys& keys) override{
        const int count = (int)entries.size();
        if (keys.hit("DOWN") || keys.hit("UP")){
            current = (current + (keys.hit("DOWN") ? 1 : count - 1)) % count;
            arrow(game);
        }else if (keys.hit("A")){
            game.put(x, y + current * step, 0xec);
            return chosen(current);
        }else if (keys.hit("B") && back){
            return chosen(-1);
        }
        return false;
    }
};

//  A list that scrolls: a shop, floors.
struct Scrolling : public Part{
    int x = 1;
    int y = 4;
    int rows = 4;
    uint16_t list = 0;
    std::function<std::string(uint8_t)> name = item_name_in_game;
    int position = 0;
    int offset = 0;
    std::function<bool(int)> chosen;    //  -1: B or CANCEL

    virtual int count(SmallGame& game) const{ return game.get(list); }
    virtual std::string word(SmallGame& game, int entry) const{ return name((uint8_t)game.get(list + 1 + entry)); }
    void show(SmallGame& game, int each){
        position = std::min(position, count(game));
        offset = std::clamp(offset, std::max(0, position - rows + 1), position);
        for (int c = 0; c < rows; c++){
            const int entry = offset + c;
            game.write(x + 1, y + 2 * c, std::string((size_t)(18 - x), ' '));
            game.write(x + 1, y + 2 * c, entry > count(game) ? "" : entry == count(game) ? "CANCEL" : word(game, entry));
            game.put(x, y + 2 * c, 0x7f);
        }
        game.set(game.at.wScrollingMenuListSize, count(game));
        game.set(game.at.wMenuData_ScrollingMenuItemFormat, each);
        game.set(game.at.wMenuData_ItemsPointerAddr, list & 0xff);
        game.set(game.at.wMenuData_ItemsPointerAddr + 1, list >> 8);
        game.set(game.at.wMenuScrollPosition, offset);
        game.cursor(x, y, std::min(rows, count(game) + 1), 1, 2, 0, position - offset, 0, true);
    }
    virtual void draw(SmallGame& game) override{
        game.box(x - 1, y - 2, 19, y + 2 * rows - 1);
        show(game, 1);
    }
    virtual bool tick(SmallGame& game, const Keys& keys) override{
        if (keys.hit("DOWN") && position < count(game)){
            position++;
            draw(game);
        }else if (keys.hit("UP") && position > 0){
            position--;
            draw(game);
        }else if (keys.hit("A")){
            game.put(x, y + 2 * (position - offset), 0xec);
            return chosen(position == count(game) ? -1 : position);
        }else if (keys.hit("B")){
            return chosen(-1);
        }
        return false;
    }
};
//  The bag with its four pockets. "chosen": the item; 0: B or CANCEL.
struct Pack : public Scrolling{
    int pocket = 0;
    int positions[4] = {0, 0, 0, 0};
    int turning = 0;
    std::function<bool(uint8_t)> picked;

    Pack(){
        x = 7;
        y = 2;
        rows = 5;
    }
    std::vector<uint8_t> machines(SmallGame& game) const{
        std::vector<uint8_t> ret;
        for (int c = 0; c < MACHINES; c++){
            if (game.get(game.at.wTMsHMs + c) != 0){
                ret.push_back(machine_item(c));
            }
        }
        return ret;
    }
    uint8_t item(SmallGame& game, int entry) const{
        return
            pocket == 3 ? machines(game)[(size_t)entry] :
            (uint8_t)game.get(game.pocket_at((Pocket)pocket) + 1 + entry * (pocket == 2 ? 1 : 2));
    }
    virtual int count(SmallGame& game) const override{ return pocket == 3 ? (int)machines(game).size() : game.get(game.pocket_at((Pocket)pocket)); }
    virtual std::string word(SmallGame& game, int entry) const override{ return item_name_in_game(item(game, entry)); }
    virtual void draw(SmallGame& game) override{
        game.clear();
        game.box(0, 12, 19, 17);
        game.write(1, 14, "What this item");
        game.write(1, 16, "is good for.");
        game.set(game.at.wCurPocket, pocket);
        list = (uint16_t)(pocket == 3 ? game.at.wTMsHMs : game.pocket_at((Pocket)pocket));
        show(game, pocket == 2 ? 1 : 2);
        //  The machines have a list of their own.
        if (pocket == 3){
            game.set(game.at.wTMHMPocketScrollPosition, offset);
            game.set(game.at.wMenuScrollPosition, 3);
        }
    }
    virtual bool tick(SmallGame& game, const Keys& keys) override{
        if (turning > 0){
            if (--turning == 0){
                draw(game);
            }
            return false;
        }
        if (keys.hit("RIGHT") || keys.hit("LEFT")){
            positions[pocket] = position;
            pocket = (pocket + (keys.hit("RIGHT") ? 1 : 3)) % 4;
            position = positions[pocket];
            offset = 0;
            turning = 6;
            game.clear();
            return false;
        }
        return Scrolling::tick(game, keys);
    }
};

struct Quantity : public Part{
    int most = 99;
    int value = 1;
    bool trades = false;                //  In a shop it stands lower down.
    std::function<void(int)> chosen;    //  0: B

    virtual void draw(SmallGame& game) override{
        const int x = trades ? 8 : 16;
        const int y = trades ? 16 : 10;
        game.box(x - 1, y - 1, 19, y + 1);
        game.put(x, y, 0xf1);
        game.write(x + 1, y, (value < 10 ? "0" : "") + to_string(value));
        game.set(game.at.wItemQuantityChange, value);
        game.set(game.at.wItemQuantity, most);
    }
    virtual bool tick(SmallGame& game, const Keys& keys) override{
        if (keys.hit("UP") || keys.hit("DOWN")){
            value += keys.hit("UP") ? 1 : -1;
            value = value > most ? 1 : value < 1 ? most : value;
            draw(game);
        }else if (keys.hit("RIGHT") || keys.hit("LEFT")){
            value = std::clamp(value + (keys.hit("RIGHT") ? 10 : -10), 1, most);
            draw(game);
        }else if (keys.hit("A") || keys.hit("B")){
            const int answer = keys.hit("A") ? value : 0;
            then = [this, answer]{ chosen(answer); };
            return true;
        }
        return false;
    }
};

//  FIGHT and PKMN above PACK and RUN; in the contest with PARK BALLs.
struct BattleMenu : public Part{
    int current = 0;                //  Row by row
    std::function<void(int)> chosen;

    virtual void draw(SmallGame& game) override{
        const bool contest = game.get(game.at.wBattleType) == 6;
        const int x = contest ? 3 : 9;
        const int across = contest ? 12 : 6;
        game.box(0, 12, 19, 17);
        game.box(contest ? 2 : 8, 12, 19, 17);
        game.write(x + 1, 14, "FIGHT");
        game.put(x + 1 + across, 14, 0xe1);
        game.put(x + 2 + across, 14, 0xe2);
        game.write(x + 1, 16, contest ? "PARKBALL*20" : "PACK");
        game.write(x + 1 + across, 16, "RUN");
        game.cursor(x, 14, 2, 2, 2, across, current / 2, current % 2);
    }
    virtual bool tick(SmallGame& game, const Keys& keys) override{
        const int before = current;
        if (keys.hit("DOWN") || keys.hit("UP")){
            current = keys.hit("DOWN") ? (current | 2) : (current & ~2);
        }else if (keys.hit("RIGHT")){
            current |= 1;
        }else if (keys.hit("LEFT")){
            current &= ~1;
        }else if (keys.hit("A")){
            const int answer = current;
            then = [this, answer]{ chosen(answer); };
            return true;
        }
        if (current != before){
            draw(game);
        }
        return false;
    }
};

//  The letters for a name: the cursor is a picture with an entry of its own.
struct Letters : public Part{
    static const int CURSOR = 0xc010;
    int row = 0;
    int column = 0;
    bool capitals = true;
    int most = 10;
    std::string name;
    std::function<void(const std::string&)> chosen;

    char letter(int x, int y) const{
        const std::string all = capitals ? "ABCDEFGHIJKLMNOPQRSTUVWXYZ -?!/.,   " : "abcdefghijklmnopqrstuvwxyz *():;[]   ";
        return all[(size_t)(y * 9 + x)];
    }
    virtual void draw(SmallGame& game) override{
        game.clear();
        game.write(5, 2, "YOUR NAME?");
        game.write(5, 4, name);
        for (int y = 0; y < 4; y++){
            for (int x = 0; x < 9; x++){
                game.write(2 + 2 * x, 8 + 2 * y, std::string(1, letter(x, y)));
            }
        }
        game.write(2, 16, capitals ? "lower  DEL   END" : "UPPER  DEL   END");
        game.set(game.at.wNamingScreenCursorObjectPointer, CURSOR & 0xff);
        game.set(game.at.wNamingScreenCursorObjectPointer + 1, CURSOR >> 8);
        game.set(game.at.wNamingScreenMaxNameLength, most);
        game.set(game.at.wNamingScreenCurNameLength, (int)name.size());
        game.set(game.at.wNamingScreenLetterCase, capitals ? 0 : 1);
        game.set(CURSOR + 0x0c, column);
        game.set(CURSOR + 0x0d, row);
    }
    virtual bool tick(SmallGame& game, const Keys& keys) override{
        if (keys.pressed.empty()){
            return false;
        }
        row = (row + (keys.hit("DOWN") ? 1 : keys.hit("UP") ? 4 : 0)) % 5;
        const int wide = row == 4 ? 3 : 1;
        column = (column / wide * wide + (keys.hit("RIGHT") ? wide : keys.hit("LEFT") ? 9 - wide : 0)) % 9;
        capitals = keys.hit("SELECT") ? !capitals : capitals;
        if (keys.hit("START")){
            row = 4;
            column = 8;
        }
        if (keys.hit("B") && !name.empty()){
            name.pop_back();
        }
        if (keys.hit("A")){
            if (row < 4 && (int)name.size() < most){
                name += letter(column, row);
            }else if (row == 4 && column >= 6){
                then = [this]{ chosen(name); };
                return true;
            }else if (row == 4 && column < 3){
                capitals = !capitals;
            }
        }
        draw(game);
        return false;
    }
};

struct FlyMap : public Part{
    std::vector<std::string> towns;
    size_t current = 0;
    int busy = 15;
    std::function<void(int)> chosen;

    virtual void draw(SmallGame& game) override{
        game.clear();
        for (int x = 1; x < 19; x++){
            game.put(x, 0, 0x30);
        }
        game.write(2, 1, towns[current]);
        game.put(18, 1, 0x34);
    }
    virtual bool tick(SmallGame& game, const Keys& keys) override{
        if (busy > 0){
            busy--;
            return false;
        }
        if (keys.hit("UP") || keys.hit("DOWN")){
            current = (current + (keys.hit("UP") ? 1 : towns.size() - 1)) % towns.size();
            busy = 10;
            draw(game);
        }else if (keys.hit("A") || keys.hit("B")){
            const int answer = keys.hit("A") ? (int)current : -1;
            then = [this, answer]{ chosen(answer); };
            return true;
        }
        return false;
    }
};

//  The Pokegear with the clock, the map, the telephone and the radio.
struct Pokegear : public Part{
    int card = 0;
    int knob = 10;

    virtual void draw(SmallGame& game) override{
        game.clear();
        game.box(0, 12, 19, 17);
        if (card == 3 && knob == 78){
            game.write(2, 9, "POKe FLUTE");
        }
        game.set(game.at.wPokegearCard, card);
        game.set(game.at.wRadioTuningKnob, knob);
    }
    virtual bool tick(SmallGame& game, const Keys& keys) override{
        if (keys.hit("RIGHT")){
            card = std::min(card + 1, 3);
        }else if (keys.hit("LEFT")){
            card = std::max(card - 1, 0);
        }else if (card == 3 && keys.hit("UP")){
            knob = std::min(knob + 2, 80);
        }else if (card == 3 && keys.hit("DOWN")){
            knob = std::max(knob - 2, 0);
        }else if (keys.hit("B")){
            return true;
        }
        if (!keys.pressed.empty()){
            draw(game);
        }
        return false;
    }
};
//  Who calls, in a box of its own at the top.
struct Caller : public Part{
    virtual void draw(SmallGame& game) override{
        game.box(0, 0, 19, 3);
        game.put(1, 2, 0x62);
        game.write(3, 2, "MOM:");
    }
    virtual bool tick(SmallGame&, const Keys&) override{ return false; }
};


SmallGame::SmallGame(Edition which, bool cartridge)
    : edition(which)
    , at(addresses(which))
    , with_cartridge(cartridge)
{
    memory.gives_banks = cartridge;
    memory.box_count = at.sBoxCount;
    const uint16_t town_number = number_of(TOWN_NAME);
    const uint16_t route_number = number_of(ROUTE_NAME);
    const uint16_t sea_number = number_of(SEA_NAME);
    const uint16_t center_number = number_of(CENTER_NAME);
    const uint16_t mart_number = number_of(MART_NAME);
    const uint16_t cave_number = number_of(CAVE_NAME);

    //  A town with a Pokemon Center and a mart, a ledge, a sign, and a route
    //  north of it with grass, a tree and a locked place behind.
    SmallMap town;
    town.number = town_number;
    town.tileset = 1;
    town.environment = Environments::TOWN;
    town.rows = {
        "#####..#############",
        "#..................#",
        "#..####......####..#",
        "#..#D##......#D##..#",
        "#..................#",
        "#..................#",
        "#..S....#..........#",
        "#vvvvvvv#..........#",
        "#########..........#",
        "#..................#",
        "#..................#",
        "#..................#",
        "#####..#############",
        "####################",
    };
    town.exits = {Exit{Tile{4, 3}, center_number, 1}, Exit{Tile{14, 3}, mart_number, 1}};
    town.signs = {Sign{Tile{3, 6}, 0}};
    town.sign_texts = {{"VIOLET CITY\nThe violet town", "It has a mart."}};
    town.people = {
        {0x23, Tile{12, 7}, false, 0, 0, -1, {"Hello there!\nHow are you?", "Good bye."}},
        {0x24, Tile{16, 10}, true, 0, 0, -1, {"I walk."}},
        {0x25, Tile{2, 5}, false, 0, 0, -1, {"I come at night."}, 0x04},
    };
    town.connections[0] = Connection{true, route_number, -4, 11};
    maps.push_back(town);

    SmallMap route;
    route.number = route_number;
    route.tileset = 1;
    route.environment = Environments::ROUTE;
    route.rows = {
        "##############",
        "#............#",
        "#............#",
        "######C#######",
        "#............#",
        "#\"\"\"\"\"\"\"\"\"\"..#",
        "#\"\"\"\"\"\"\"\"\"\"..#",
        "#.............",
        "#...~~~~..T..#",
        "#...~~~~.....#",
        "#............#",
        "#..##....#####",
    };
    route.people = {
        {Pictures::ITEM_BALL, Tile{6, 1}, false, Items::POTION, 0, 700, {}},
        {0x27, Tile{11, 9}, false, 0, 0x16, 701, {"Let me show you\nmy Pokemon!"}},
        {Pictures::ROCK, Tile{1, 10}, false, 0, 0, -1, {}},
        {Pictures::BIG_SNORLAX, Tile{9, 1}, false, 0, 0, 702, {}},
    };
    route.connections[1] = Connection{true, town_number, 4, 0};
    route.connections[3] = Connection{true, sea_number, 1, 0};
    maps.push_back(route);

    //  Water with a whirlpool and a waterfall.
    SmallMap sea;
    sea.number = sea_number;
    sea.tileset = 1;
    sea.environment = Environments::ROUTE;
    sea.rows = {
        "##########",
        "#...~~...#",
        "####~~####",
        "####FF####",
        "####FF####",
        "#~~~~~~~~#",
        "#WWWWWWWW#",
        "#~~~~~~~~#",
        "..~~~~~~.#",
        "##########",
    };
    sea.connections[2] = Connection{true, route_number, -1, 13};
    maps.push_back(sea);

    SmallMap center;
    center.number = center_number;
    center.tileset = 7;
    center.environment = Environments::INDOOR;
    center.rows = {
        "##########",
        "###.###P##",
        "#=====...#",
        "#........#",
        "#........#",
        "#........#",
        "#........#",
        "#..mm....#",
    };
    center.exits = {Exit{Tile{3, 7}, town_number, 1}, Exit{Tile{4, 7}, town_number, 1}};
    center.people = {{Pictures::NURSE, Tile{3, 1}, false, 0, 0, -1, {}}};
    maps.push_back(center);

    SmallMap mart;
    mart.number = mart_number;
    mart.tileset = 7;
    mart.environment = Environments::INDOOR;
    mart.rows = {
        "########",
        "########",
        "#......#",
        "#.=....#",
        "#.=....#",
        "##=....#",
        "#......#",
        "#.mm...#",
    };
    mart.exits = {Exit{Tile{2, 7}, town_number, 2}, Exit{Tile{3, 7}, town_number, 2}};
    mart.people = {{Pictures::CLERK, Tile{1, 3}, false, 0, 0, -1, {}}};
    maps.push_back(mart);

    //  A cave with a boulder and a wall that is only on one side of a place,
    //  above it a floor of ice with a hole, and an elevator.
    SmallMap cave;
    cave.number = cave_number;
    cave.tileset = 24;
    cave.environment = Environments::CAVE;
    cave.rows = {
        "############",
        "#..........#",
        "#..........#",
        "#....#.....#",
        "#..........#",
        "#uuu.......#",
        "#..........#",
        "############",
    };
    cave.exits = {Exit{Tile{9, 5}, cave_number, 1}};
    cave.people = {{Pictures::BOULDER, Tile{4, 4}, false, 0, 0, -1, {}}};
    maps.push_back(cave);

    SmallMap ice;
    ice.number = number_of(ICE_NAME);
    ice.tileset = 24;
    ice.environment = Environments::CAVE;
    ice.rows = {
        "##########",
        "#.iiiiii##",
        "#.iiiiii.#",
        "#.ii#iii.#",
        "#.iiiiii##",
        "##iiiiii##",
        "##..O...##",
        "##########",
    };
    ice.exits = {Exit{Tile{4, 6}, cave_number, 1}};
    maps.push_back(ice);

    SmallMap elevator;
    elevator.number = number_of(ELEVATOR_NAME);
    elevator.tileset = 7;
    elevator.environment = Environments::INDOOR;
    elevator.rows = {
        "####",
        "#..#",
        "#..#",
        "#mm#",
    };
    elevator.exits = {Exit{Tile{1, 3}, 0, Exit::BACK}, Exit{Tile{2, 3}, 0, Exit::BACK}};
    elevator.signs = {Sign{Tile{2, 0}, 1}};
    maps.push_back(elevator);

    //  (The program tries on this one whether maps can be read.)
    SmallMap home;
    home.number = Maps::NEW_BARK_TOWN;
    home.tileset = 1;
    home.environment = Environments::TOWN;
    home.rows = {"####", "#..#", "#..#", "####"};
    maps.push_back(home);

    write_cartridge();

    set(at.wPlayerName, 0x80);
    set(at.wPlayerName + 1, 0x50);
    set(at.wNumItems + 1, 0xff);
    set(at.wNumBalls + 1, 0xff);
    set(at.wNumKeyItems + 1, 0xff);
    set(at.wTimeOfDay, 1);
    set(at.wCurDay, 3);
    set(at.hHours, 11);
    set(at.hMinutes, 5);
    set_money(3000);
    add_member(CYNDAQUIL, 8, 24, 24, {{10, 35}, {52, 25}}, "CYNDAQUIL");
    enter(TOWN_NAME, Tile{10, 5});
    m_loading = 0;
    show_state();
}

void SmallGame::add_member(uint8_t species, int level, int hp, int max_hp, const std::vector<std::pair<int, int>>& moves, const std::string& nickname){
    const int index = get(at.wPartyCount);
    const int base = member_at(index);
    set(at.wPartyCount, index + 1);
    set(at.wPartySpecies + index, species);
    set(at.wPartySpecies + index + 1, 0xff);
    set(base, species);
    set(base + 0x15, 0xaa);
    set(base + 0x16, 0xaa);
    set(base + 0x1b, 70);
    set(base + 0x1f, level);
    set_hp(index, hp);
    set_big(base + 0x24, max_hp);
    for (int c = 0; c < 5; c++){
        set_big(base + 0x26 + 2 * c, 15 + c);
    }
    for (size_t c = 0; c < moves.size(); c++){
        set_move(index, (int)c, moves[c].first, moves[c].second);
    }
    for (int c = 0; c < 11; c++){
        set(at.wPartyMonNicknames + 11 * index + c, c < (int)nickname.size() ? letter_code(nickname[(size_t)c]) : 0x50);
    }
}
void SmallGame::give(uint8_t item, int count){
    const Pocket pocket = pocket_of(item);
    if (pocket == Pocket::MACHINES){
        set(at.wTMsHMs + machine_place(item), count_of(item) + count);
        return;
    }
    const int base = pocket_at(pocket);
    const int each = pocket == Pocket::KEY_ITEMS ? 1 : 2;
    const int places = get(base);
    for (int c = 0; each == 2 && c < places; c++){
        if (get(base + 1 + 2 * c) == item){
            set(base + 2 + 2 * c, get(base + 2 + 2 * c) + count);
            return;
        }
    }
    set(base + 1 + each * places, item);
    if (each == 2){
        set(base + 2 + 2 * places, count);
    }
    set(base + 1 + each * (places + 1), 0xff);
    set(base, places + 1);
}
int SmallGame::count_of(uint8_t item){
    const Pocket pocket = pocket_of(item);
    if (pocket == Pocket::MACHINES){
        return get(at.wTMsHMs + machine_place(item));
    }
    const int base = pocket_at(pocket);
    const int each = pocket == Pocket::KEY_ITEMS ? 1 : 2;
    for (int c = 0; c < get(base); c++){
        if (get(base + 1 + each * c) == item){
            return each == 1 ? 1 : get(base + 2 + 2 * c);
        }
    }
    return 0;
}
void SmallGame::take(uint8_t item, int count){
    const Pocket pocket = pocket_of(item);
    if (pocket == Pocket::MACHINES){
        set(at.wTMsHMs + machine_place(item), count_of(item) - count);
        return;
    }
    const int base = pocket_at(pocket);
    const int places = get(base);
    for (int c = 0; pocket != Pocket::KEY_ITEMS && c < places; c++){
        if (get(base + 1 + 2 * c) != item){
            continue;
        }
        const int left = get(base + 2 + 2 * c) - count;
        if (left > 0){
            set(base + 2 + 2 * c, left);
            return;
        }
        for (int d = 1 + 2 * c; d < 1 + 2 * places; d++){
            set(base + d, get(base + d + 2));
        }
        set(base, places - 1);
        return;
    }
}

void SmallGame::write(int x, int y, const std::string& text){
    for (size_t c = 0; c < text.size(); c++){
        const uint8_t code = letter_code(text[c]);
        put(x + (int)c, y, code == 0 ? 0x7f : code);
    }
}
void SmallGame::box(int left, int top, int right, int bottom){
    for (int y = top; y <= bottom; y++){
        for (int x = left; x <= right; x++){
            const bool side = x == left || x == right;
            const bool level = y == top || y == bottom;
            put(x, y, side && !level ? 0x7c : level && !side ? 0x7a : 0x7f);
        }
    }
    put(left, top, 0x79);
    put(right, top, 0x7b);
    put(left, bottom, 0x7d);
    put(right, bottom, 0x7e);
}
void SmallGame::cursor(int x, int y, int rows, int columns, int down, int across, int row, int column, bool scrolls){
    set(at.w2DMenuCursorInitX, x);
    set(at.w2DMenuCursorInitY, y);
    set(at.w2DMenuNumRows, rows);
    set(at.w2DMenuNumCols, columns);
    set(at.w2DMenuCursorOffsets, down * 16 + across);
    set(at.w2DMenuFlags1, scrolls ? 0x0c : 0x20);
    set(at.wMenuCursorX, column + 1);
    set(at.wMenuCursorY, row + 1);
    put(x + column * across, y + row * down, 0xed);
}
void SmallGame::leave_arrows(){
    for (int c = 0; c < 360; c++){
        if (get(at.wTilemap + c) == 0xed){
            set(at.wTilemap + c, 0xec);
        }
    }
}
//  What the game keeps of itself while something lies over the map.
void SmallGame::show_state(){
    const bool busy = !parts.empty() || m_forced >= 0;
    set(at.wScriptRunning, busy ? 0xff : 0);
    set(at.hWY, parts.empty() || get(at.wBattleMode) != 0 ? 0x90 : 0);
    set(at.wMapStatus, m_loading > 0 ? 1 : 2);
    set(at.hInMenu, parts.empty() ? 0 : 1);
}
void SmallGame::push(std::shared_ptr<Part> part, std::function<void()> then){
    if (then){
        part->then = std::move(then);
    }
    parts.push_back(part);
    leave_arrows();
    part->draw(*this);
    show_state();
}
void SmallGame::say(const std::vector<std::string>& pages, std::function<void()> then, bool waits){
    const std::shared_ptr<Talk> talk = std::make_shared<Talk>();
    talk->pages = pages;
    talk->waits = waits;
    push(talk, std::move(then));
}
void SmallGame::question(const std::vector<std::string>& pages, std::function<void(int)> answer){
    const std::string last = pages.back();
    say(pages, [this, last, answer = std::move(answer)]{
        ask(15, 8, {"YES", "NO"}, [answer](int chosen){ answer(chosen == 0 ? 0 : 1); }, last);
    }, false);
}
void SmallGame::ask(int x, int y, const std::vector<std::string>& entries, std::function<void(int)> answer, const std::string& under){
    const std::shared_ptr<Column> column = std::make_shared<Column>();
    column->x = x;
    column->y = y;
    column->entries = entries;
    column->under = under;
    column->width = 0;
    for (const std::string& entry : entries){
        column->width = std::max(column->width, (int)entry.size());
    }
    Column* const plain = column.get();
    column->chosen = [plain, answer = std::move(answer)](int chosen){
        plain->then = [answer, chosen]{ answer(chosen); };
        return true;
    };
    push(column);
}
void SmallGame::draw_view(){
    //  The map as it is drawn when nothing lies over it.
    const Tile middle = player();
    for (int y = 0; y < 9; y++){
        for (int x = 0; x < 10; x++){
            const uint8_t tile = (uint8_t)(collision_of(letter(Tile{middle.x - 4 + x, middle.y - 4 + y})) & 0x3f);
            for (int c = 0; c < 4; c++){
                put(2 * x + c % 2, 2 * y + c / 2, tile);
            }
        }
    }
}


//
//  Its maps and the cartridge
//

uint8_t SmallGame::collision_of(char letter){
    switch (letter){
    case '.': return 0x00;
    case '"': return 0x18;
    case '~': return 0x29;
    case 'C': return 0x12;
    case 'T': return 0x15;
    case 'W': return 0x24;
    case 'F': return 0x33;
    case 'i': return 0x23;
    case 'D': return 0x71;
    case 'm': return 0x70;
    case 'O': return 0x60;
    case 'v': return 0xa3;
    case 'u': return 0xb2;
    case '=': return 0x90;
    case 'P': return 0x93;
    default: return 0x07;
    }
}
uint8_t SmallGame::block_of(uint8_t tileset, const std::array<uint8_t, 4>& tiles){
    std::vector<Blocks>::iterator found = std::find_if(m_blocks.begin(), m_blocks.end(), [&](const Blocks& one){ return one.tileset == tileset; });
    if (found == m_blocks.end()){
        m_blocks.push_back(Blocks{tileset, {}});
        found = m_blocks.end() - 1;
    }
    const std::vector<std::array<uint8_t, 4>>::iterator same = std::find(found->list.begin(), found->list.end(), tiles);
    if (same != found->list.end()){
        return (uint8_t)(same - found->list.begin());
    }
    found->list.push_back(tiles);
    return (uint8_t)(found->list.size() - 1);
}
std::vector<uint8_t> SmallGame::blocks_of(const SmallMap& map){
    std::vector<uint8_t> ret;
    for (size_t y = 0; y < map.rows.size(); y += 2){
        for (size_t x = 0; x < map.rows[y].size(); x += 2){
            ret.push_back(block_of(map.tileset, {
                collision_of(map.rows[y][x]), collision_of(map.rows[y][x + 1]),
                collision_of(map.rows[y + 1][x]), collision_of(map.rows[y + 1][x + 1]),
            }));
        }
    }
    return ret;
}
void SmallGame::write_cartridge(){
    const CartridgePlaces& places = cartridge_places(edition);
    const auto low = [](int value){ return (uint8_t)(value & 0xff); };
    const auto high = [](int value){ return (uint8_t)(value >> 8 & 0xff); };
    memory.set(places.delay, {0x3e, 0x01, 0xea, low(places.waits), high(places.waits)});
    if (!with_cartridge){
        return;
    }
    memory.set_bank(places.loop_bank, places.loop, {0xaf, 0xea, low(places.status), high(places.status), 0xfa, low(places.status), high(places.status)});
    //  (The first of its blocks is the border: walls.)
    for (const SmallMap& map : maps){
        block_of(map.tileset, {0x07, 0x07, 0x07, 0x07});
    }
    for (size_t c = 0; c < maps.size(); c++){
        const SmallMap& map = maps[c];
        const int group = map.number / 256;
        const int number = map.number % 256;
        const uint8_t bank = 0x30;
        const int base = 0x4000 + (int)c * 0x400;
        const int list = 0x4100 + group * 0x100;
        memory.set_bank(places.groups_bank, (uint16_t)(places.groups + 2 * (group - 1)), {low(list), high(list)});
        memory.set_bank(places.groups_bank, (uint16_t)(list + 9 * (number - 1)), {bank, map.tileset, map.environment, low(base), high(base), 0, 0, 0, 0});
        memory.set_bank(bank, (uint16_t)(base + 0x100), blocks_of(map));
        std::vector<uint8_t> header = {
            0, (uint8_t)(map.rows.size() / 2), (uint8_t)(map.rows[0].size() / 2), bank, low(base + 0x100), high(base + 0x100),
            bank, 0, 0, low(base + 0x200), high(base + 0x200), 0,
        };
        for (size_t side = 0; side < 4; side++){
            const Connection& next = map.connections[side];
            if (!next.there){
                continue;
            }
            header[11] = (uint8_t)(header[11] | 8 >> side);
            const uint8_t along = (uint8_t)(int8_t)next.shift;
            const uint8_t edge = (uint8_t)next.edge;
            const std::vector<uint8_t> bytes = {high(next.map), low(next.map), 0, 0, 0, 0, 0, 0, side < 2 ? edge : along, side < 2 ? along : edge, 0, 0};
            header.insert(header.end(), bytes.begin(), bytes.end());
        }
        memory.set_bank(bank, (uint16_t)base, header);

        std::vector<uint8_t> things = {0, 0, (uint8_t)map.exits.size()};
        const auto add = [&](const std::vector<uint8_t>& one){ things.insert(things.end(), one.begin(), one.end()); };
        for (const Exit& exit : map.exits){
            add({(uint8_t)exit.at.y, (uint8_t)exit.at.x, exit.number, high(exit.map), low(exit.map)});
        }
        //  One place that starts a scene: the program has to read over it.
        add({1, 0, 9, 9, 0, 0, 0, 0, 0});
        add({(uint8_t)(map.signs.size() + 1), 1, 1, 7, 0, 0x50});
        for (const Sign& sign : map.signs){
            add({(uint8_t)sign.at.y, (uint8_t)sign.at.x, sign.kind, 0, 0x50});
        }
        things.push_back((uint8_t)map.people.size());
        for (size_t p = 0; p < map.people.size(); p++){
            const SmallMap::Someone& person = map.people[p];
            const int script = base + 0x300 + 16 * (int)p;
            memory.set_bank(
                bank, (uint16_t)script, person.trainer != 0 ?
                std::vector<uint8_t>{low(person.flag), high(person.flag), person.trainer, 1} :
                std::vector<uint8_t>{person.item, 1}
            );
            const int flag = person.trainer != 0 ? -1 : person.flag;
            add({
                person.picture, (uint8_t)(person.at.y + 4), (uint8_t)(person.at.x + 4), (uint8_t)(person.walks ? 2 : 6), 0, 0xff, person.times,
                (uint8_t)(person.trainer != 0 ? 2 : person.item != 0 ? 1 : 0), 3, low(script), high(script), low(flag), high(flag),
            });
        }
        memory.set_bank(bank, (uint16_t)(base + 0x200), things);
    }
    //  A tree and a whirlpool that are gone.
    for (const SmallMap& map : maps){
        SmallMap changed = map;
        for (std::string& row : changed.rows){
            std::replace(row.begin(), row.end(), 'C', '.');
            std::replace(row.begin(), row.end(), 'W', '~');
        }
        blocks_of(changed);
        for (size_t y = 0; y < map.rows.size(); y++){
            for (size_t x = 0; x < map.rows[y].size(); x++){
                if (map.rows[y][x] == 'W'){
                    changed = map;
                    changed.rows[y][x] = '~';
                    blocks_of(changed);
                }
            }
        }
    }
    for (const Blocks& blocks : m_blocks){
        const uint8_t bank = (uint8_t)(0x20 + blocks.tileset);
        memory.set_bank(places.tilesets_bank, (uint16_t)(places.tilesets + 15 * blocks.tileset), {0, 0, 0, 0, 0, 0, bank, 0x00, 0x50, 0, 0, 0, 0, 0, 0});
        std::vector<uint8_t> shapes;
        for (const std::array<uint8_t, 4>& tiles : blocks.list){
            shapes.insert(shapes.end(), tiles.begin(), tiles.end());
        }
        memory.set_bank(bank, 0x5000, shapes);
    }
}

SmallMap& SmallGame::map_of(const std::string& name){
    const uint16_t number = number_of(name);
    for (SmallMap& one : maps){
        if (one.number == number){
            return one;
        }
    }
    return maps[0];
}
SmallMap& SmallGame::here(){
    for (SmallMap& one : maps){
        if (one.number == map()){
            return one;
        }
    }
    return maps[0];
}
char SmallGame::letter(Tile place){
    const SmallMap& map = here();
    if (place.y < 0 || place.x < 0 || place.y >= (int)map.rows.size() || place.x >= (int)map.rows[0].size()){
        return '#';
    }
    return map.rows[(size_t)place.y][(size_t)place.x];
}
void SmallGame::change(Tile place, char letter){
    here().rows[(size_t)place.y][(size_t)place.x] = letter;
    const Tile where = player();
    enter(here().number, where);
}
//  (Where somebody stood first is in the list of the map; where he is now only
//  in the entry of what is shown.)
void SmallGame::place_person(int number, Tile place){
    set(at.wObjectStructs + 40 * number + 0x10, place.x + 4);
    set(at.wObjectStructs + 40 * number + 0x11, place.y + 4);
}
void SmallGame::remove_person(int number){
    set(at.wObjectMasks + number, 0xff);
    set(at.wMapObjects + 16 * number, 0xff);
    set(at.wObjectStructs + 40 * number, 0);
}
void SmallGame::enter(uint16_t number, Tile place){
    const uint16_t before = (uint16_t)map();
    const bool new_map = before != number;
    if (new_map && number == number_of(ELEVATOR_NAME)){
        set(at.wBackupMapGroup - 1, 2);
        set(at.wBackupMapGroup, number_of(TOWN_NAME) / 256);
        set(at.wBackupMapNumber, number_of(TOWN_NAME) % 256);
    }
    set(at.wMapGroup, number / 256);
    set(at.wMapNumber, number % 256);
    const SmallMap& map = here();
    set(at.wXCoord, place.x);
    set(at.wYCoord, place.y);
    const int width = (int)map.rows[0].size() / 2;
    const int height = (int)map.rows.size() / 2;
    set(at.wMapWidth, width);
    set(at.wMapHeight, height);
    set(at.wMapTileset, map.tileset);
    set(at.wEnvironment, map.environment);
    set(at.wTilesetCollisionBank, 0x20 + map.tileset);
    set(at.wTilesetCollisionAddress, 0x00);
    set(at.wTilesetCollisionAddress + 1, 0x50);
    const std::vector<uint8_t> blocks = blocks_of(map);
    for (int c = 0; c < (width + 6) * (height + 6); c++){
        set(at.wOverworldMapBlocks + c, 0);
    }
    for (int y = 0; y < height; y++){
        for (int x = 0; x < width; x++){
            set(at.wOverworldMapBlocks + (y + 3) * (width + 6) + x + 3, blocks[(size_t)(y * width + x)]);
        }
    }
    if (new_map){
        for (int c = 1; c < 16; c++){
            memory.set((uint32_t)(at.wMapObjects + 16 * c), std::vector<uint8_t>(16, 0));
            set(at.wObjectMasks + c, 0);
        }
        for (int c = 1; c < 13; c++){
            set(at.wObjectStructs + 40 * c, 0);
        }
        for (size_t c = 0; c < map.people.size(); c++){
            const SmallMap::Someone& person = map.people[c];
            const int one = (int)c + 1;
            memory.set((uint32_t)(at.wMapObjects + 16 * one), {(uint8_t)one, person.picture, (uint8_t)(person.at.y + 4), (uint8_t)(person.at.x + 4)});
            set(at.wObjectStructs + 40 * one, person.picture);
            place_person(one, person.at);
            const bool now = person.times == 0xff || (person.times >> get(at.wTimeOfDay) & 1) != 0;
            if (!now || (person.trainer == 0 && person.flag >= 0 && flag(person.flag))){
                remove_person(one);
            }
        }
        set(at.wBikeFlags, get(at.wBikeFlags) & 0xfe);
        m_loading = 20;
        m_busy = 0;
        set(at.wPlayerStepFlags, 0);
        if (collision_of(letter(place)) == 0x71){
            //  Out of a door he takes a step.
            m_forced = 0;
        }
    }
    if (parts.empty()){
        draw_view();
    }
    show_state();
}


//
//  Its frames
//

void SmallGame::redraw(){
    if (get(at.wBattleMode) != 0){
        clear();
    }else{
        draw_view();
    }
    for (const std::shared_ptr<Part>& part : parts){
        leave_arrows();
        part->draw(*this);
    }
    show_state();
}
void SmallGame::close_all(){
    parts.clear();
    redraw();
}

void SmallGame::frame(const std::vector<std::string>& buttons){
    frames++;
    Keys keys;
    keys.held = buttons;
    for (const std::string& button : buttons){
        if (std::find(m_held.begin(), m_held.end(), button) == m_held.end()){
            keys.pressed.push_back(button);
            presses.push_back(button);
        }
    }
    m_held = buttons;
    //  Somebody who walks up and down.
    if (frames % 90 == 0 && map() == maps[0].number){
        const Tile up{16, 9};
        const Tile down{16, 10};
        const Tile to = person_place(2) == up ? down : up;
        if (player() != to){
            place_person(2, to);
        }
    }
    if (m_loading > 0){
        m_loading--;
        show_state();
        return;
    }
    if (parts.empty()){
        if (get(at.wBattleMode) == 0){
            walk(keys);
            show_state();
        }
        return;
    }
    const std::shared_ptr<Part> top = parts.back();
    if (!top->tick(*this, keys)){
        return;
    }
    parts.erase(std::remove(parts.begin(), parts.end(), top), parts.end());
    const size_t before = parts.size();
    if (top->then){
        const std::function<void()> next = top->then;
        redraw();
        next();
    }
    if (parts.size() <= before){
        redraw();
    }
}

int SmallGame::person_on(Tile place){
    const SmallMap& map = here();
    for (int c = 1; c <= (int)map.people.size(); c++){
        const Tile stands = person_place(c);
        const bool large = map.people[(size_t)(c - 1)].picture == Pictures::BIG_SNORLAX;
        const bool on = large ? place.x >= stands.x && place.x <= stands.x + 1 && place.y >= stands.y && place.y <= stands.y + 1 : stands == place;
        if (get(at.wObjectMasks + c) != 0xff && on){
            return c;
        }
    }
    return 0;
}
bool SmallGame::open(Tile from, Tile place, int direction){
    const char what = letter(place);
    if (person_on(place) != 0 || (letter(from) == 'u' && direction == 1) || (what == 'u' && direction == 0)){
        return false;
    }
    return what != '#' && what != 'S' && what != 'C' && what != 'T' && what != '=' && what != 'P' && what != 'W' && what != 'F' && (what != '~' || get(at.wPlayerState) == 4);
}
void SmallGame::begin_step(int direction, int length){
    look_to(direction);
    m_moving = direction;
    m_length = length;
    m_busy = 16 * length;
    set(at.wPlayerStepFlags, 0x20);
}

//  One frame of the loop on the map.
void SmallGame::walk(const Keys& keys){
    if (m_busy > 0){
        if (--m_busy > 0){
            return;
        }
        set(at.wPlayerStepFlags, 0);
        if (m_moving >= 0){
            step_ends();
        }else if (letter(player()) == 'i' && open(player(), ahead(facing()), facing())){
            //  On ice who turns slides off that way.
            begin_step(facing());
        }
        return;
    }
    if (m_forced >= 0){
        const int direction = m_forced;
        m_forced = -1;
        begin_step(direction);
        return;
    }
    if (keys.hit("START")){
        start_menu();
        return;
    }
    if (keys.hit("A")){
        press_a();
        return;
    }
    const char* const names[4] = {"DOWN", "UP", "LEFT", "RIGHT"};
    for (int direction = 0; direction < 4; direction++){
        if (!keys.holds(names[direction])){
            continue;
        }
        if (facing() != direction){
            //  He turns first.
            look_to(direction);
            m_moving = -1;
            m_busy = 4;
            set(at.wPlayerStepFlags, 0x20);
            return;
        }
        const Tile to = ahead(direction);
        const SmallMap& map = here();
        if (letter(player()) == 'm' && direction == 0 && take_exit()){
            return;
        }
        if (to.y < 0 || to.x < 0 || to.y >= (int)map.rows.size() || to.x >= (int)map.rows[0].size()){
            const size_t side = (size_t)(direction == 1 ? 0 : direction == 0 ? 1 : direction);
            if (map.connections[side].there){
                begin_step(direction);
            }
            return;
        }
        const int person = person_on(to);
        if (person != 0 && map.people[(size_t)(person - 1)].picture == Pictures::BOULDER && (get(at.wBikeFlags) & 1) != 0){
            if (open(to, ahead(direction, 2), direction)){
                place_person(person, ahead(direction, 2));
                m_moving = -1;
                m_busy = 16;
                set(at.wPlayerStepFlags, 0x20);
            }
            return;
        }
        if (open(player(), to, direction)){
            begin_step(direction);
        }else if (letter(player()) == 'v' && direction == 0){
            begin_step(direction, 2);
        }
        return;
    }
}
void SmallGame::step_ends(){
    const int direction = m_moving;
    m_moving = -1;
    const Tile to = ahead(direction, m_length);
    const SmallMap& map = here();
    const int side = to.y < 0 ? 0 : to.y >= (int)map.rows.size() ? 1 : to.x < 0 ? 2 : to.x >= (int)map.rows[0].size() ? 3 : -1;
    if (side >= 0){
        const Connection next = map.connections[(size_t)side];
        enter(next.map, side < 2 ? Tile{to.x + next.shift, next.edge} : Tile{next.edge, to.y + next.shift});
        m_loading = 0;
    }else{
        set(at.wXCoord, to.x);
        set(at.wYCoord, to.y);
        draw_view();
    }
    const char now = letter(player());
    if (get(at.wPlayerState) == 4 && now != '~' && now != 'F' && now != 'W'){
        set(at.wPlayerState, 0);
    }
    if (m_climbing){
        m_climbing = now == 'F';
        if (m_climbing){
            begin_step(1);
            return;
        }
    }
    if (now == 'i' && open(player(), ahead(direction), direction)){
        begin_step(direction);
        return;
    }
    if ((now == 'D' || now == 'O') && take_exit()){
        return;
    }
    m_all_steps++;
    if (steps_to_call > 0 && m_all_steps >= steps_to_call){
        m_all_steps = 0;
        steps_to_call = 0;
        call();
    }else if (now == '"' && steps_to_battle > 0 && ++m_steps >= steps_to_battle){
        m_steps = 0;
        begin_battle(wild, wild_level, wild_hp, false);
    }
}
bool SmallGame::take_exit(){
    for (const Exit& exit : here().exits){
        if (!(exit.at == player())){
            continue;
        }
        const bool back = exit.number == Exit::BACK;
        const int leads = back ? get(at.wBackupMapGroup) * 256 + get(at.wBackupMapNumber) : exit.map;
        const int there = back ? get(at.wBackupMapGroup - 1) : exit.number;
        for (const SmallMap& other : maps){
            if (other.number == leads){
                enter(other.number, other.exits[(size_t)(there - 1)].at);
                return true;
            }
        }
    }
    return false;
}

void SmallGame::press_a(){
    const int direction = facing();
    Tile to = ahead(direction);
    if (letter(to) == '='){
        to = ahead(direction, 2);
    }
    const SmallMap& map = here();
    for (size_t c = 0; c < map.signs.size(); c++){
        const Sign& sign = map.signs[c];
        if (sign.at != to || (sign.kind == 1 && direction != 1)){
            continue;
        }
        if (map.number != number_of(ELEVATOR_NAME)){
            say(map.sign_texts[c]);
            return;
        }
        //  Its floors: 1F, 3F and 5F.
        memory.set(at.wCurElevatorCount, {3, 4, 6, 8, 0xff});
        const std::shared_ptr<Scrolling> floors = std::make_shared<Scrolling>();
        floors->x = 13;
        floors->y = 2;
        floors->list = at.wCurElevatorCount;
        floors->name = [](uint8_t number){ return to_string(number - 3) + "F"; };
        floors->chosen = [this](int chosen){
            if (chosen == 1){
                set(at.wBackupMapGroup - 1, 1);
            }
            return true;
        };
        push(floors);
        return;
    }
    const int number = person_on(to);
    if (number == 0){
        press_a_on_ground(to);
        return;
    }
    const SmallMap::Someone& person = map.people[(size_t)(number - 1)];
    switch (person.picture){
    case Pictures::ITEM_BALL:
        if (get(at.wNumItems) >= 20 && count_of(person.item) == 0){
            say({"A found\n" + item_name_in_game(person.item) + "!", "But A can't\ncarry any more."});
            return;
        }
        give(person.item, 1);
        set_flag(person.flag);
        remove_person(number);
        say({"A found\n" + item_name_in_game(person.item) + "!"});
        return;
    case Pictures::ROCK:
        if (who_knows(249) < 0){
            say({"Maybe a POKeMON\ncan break this."});
            return;
        }
        question({"Want to use ROCK\nSMASH?"}, [this, number](int answer){
            if (answer == 0){
                say({"It used\nROCK SMASH!"}, [this, number]{ remove_person(number); }, false);
            }
        });
        return;
    case Pictures::NURSE:
        say({"Good morning!\nWelcome!", "We heal your\nPOKeMON.", "Shall we heal your\nPOKeMON?"}, [this]{
            ask(15, 8, {"YES", "NO"}, [this](int answer){
                if (answer != 0){
                    say({"We hope to see\nyou again."});
                    return;
                }
                say({"OK, may I see\nyour POKeMON?"}, [this]{
                    for (int c = 0; c < get(at.wPartyCount); c++){
                        set_hp(c, max_hp_of(c));
                        set(member_at(c) + 0x20, 0);
                    }
                    say({"Thank you for\nwaiting.", "We hope to see\nyou again."});
                }, false);
            }, "Shall we heal your\nPOKeMON?");
        }, false);
        return;
    case Pictures::CLERK:
        say({"Welcome! How may I\nhelp you?"}, [this]{
            const std::shared_ptr<Column> trade = std::make_shared<Column>();
            trade->x = 1;
            trade->y = 2;
            trade->entries = {"BUY", "SELL", "QUIT"};
            trade->chosen = [this](int chosen){
                if (chosen < 0 || chosen == 2){
                    return true;
                }
                const auto trades = [this](bool buys, uint8_t item){
                    const std::shared_ptr<Quantity> amount = std::make_shared<Quantity>();
                    amount->most = buys ? 99 : count_of(item);
                    amount->trades = true;
                    amount->chosen = [this, buys, item](int count){
                        if (count == 0){
                            return;
                        }
                        question({item_name_in_game(item) + "\nThat will be 200."}, [this, buys, item, count](int answer){
                            if (answer != 0){
                                return;
                            }
                            if (buys && money() < 200 * count){
                                say({"You don't have\nenough money."});
                                return;
                            }
                            set_money(money() + (buys ? -200 : 100) * count);
                            if (buys){
                                give(item, count);
                            }else{
                                take(item, count);
                            }
                            say({"Here you are.\nThank you!"});
                        });
                    };
                    push(amount);
                };
                if (chosen == 0){
                    memory.set(at.wCurMartCount, {5, Items::POKE_BALL, Items::POTION, Items::ANTIDOTE, 0x0d, 0x14, 0xff});
                    const std::shared_ptr<Scrolling> list = std::make_shared<Scrolling>();
                    list->list = at.wCurMartCount;
                    list->chosen = [this, trades](int entry){
                        if (entry < 0){
                            return true;
                        }
                        trades(true, (uint8_t)get(at.wCurMartCount + 1 + entry));
                        return false;
                    };
                    push(list);
                }else{
                    const std::shared_ptr<Pack> list = std::make_shared<Pack>();
                    Pack* const plain = list.get();
                    list->chosen = [this, trades, plain](int entry){
                        if (entry < 0){
                            return true;
                        }
                        trades(false, plain->item(*this, entry));
                        return false;
                    };
                    push(list);
                }
                return false;
            };
            push(trade);
        }, false);
        return;
    default:
        break;
    }
    if (person.trainer != 0 && !flag(person.flag)){
        say(person.says, [this, number]{
            set(at.wOtherTrainerClass, here().people[(size_t)(number - 1)].trainer);
            set_flag(here().people[(size_t)(number - 1)].flag);
            begin_battle(PIDGEY, 4, 12, true);
        });
        return;
    }
    if (!person.says.empty()){
        say(person.says);
    }
}
//  Trees, water, ... ask by themselves.
void SmallGame::press_a_on_ground(Tile to){
    switch (letter(to)){
    case 'P':
        say({"A turned on\nthe PC."});
        break;
    case 'C':
        if (who_knows(15) < 0 || !badge(1)){
            say({"This tree can be\nCUT!"});
            break;
        }
        question({"This tree can be\nCUT!", "Want to use CUT?"}, [this](int answer){
            if (answer == 0){
                field_move(who_knows(15), 15);
            }
        });
        break;
    case 'W':
        if (who_knows(250) < 0 || !badge(6)){
            say({"It's a vicious\nwhirlpool!"});
            break;
        }
        question({"Want to use\nWHIRLPOOL?"}, [this, to](int answer){
            if (answer == 0){
                say({"It used\nWHIRLPOOL!"}, [this, to]{ change(to, '~'); }, false);
            }
        });
        break;
    case 'F':
        if (who_knows(127) < 0 || !badge(7)){
            say({"Wow, it's a huge\nwaterfall."});
            break;
        }
        question({"Do you want to use\nWATERFALL?"}, [this](int answer){
            if (answer == 0){
                say({"It used\nWATERFALL!"}, [this]{
                    m_climbing = true;
                    m_forced = 1;
                }, false);
            }
        });
        break;
    case '~':
        if (who_knows(57) < 0 || !badge(3) || get(at.wPlayerState) == 4){
            break;
        }
        question({"The water is calm.\nWant to SURF?"}, [this](int answer){
            if (answer == 0){
                field_move(who_knows(57), 57);
            }
        });
        break;
    case 'T':
        if (who_knows(29) < 0){
            break;
        }
        question({"Want to HEADBUTT\nthis tree?"}, [this](int answer){
            if (answer != 0){
                return;
            }
            say({"It did a\nHEADBUTT!"}, [this]{
                if (tree_is_empty){
                    say({"Nope. Nothing..."});
                }else{
                    begin_battle(PIDGEY, 5, 15, false);
                }
            }, false);
        });
        break;
    default:
        break;
    }
}
void SmallGame::call(){
    push(std::make_shared<Caller>());
    say({"Hi, A! This is\nMOM.", "Take care!", "Click!", "......"}, [this]{ close_all(); });
}

void SmallGame::change_places(int one, int other){
    const auto change = [this](int here, int there, int bytes){
        for (int c = 0; c < bytes; c++){
            const int before = get(here + c);
            set(here + c, get(there + c));
            set(there + c, before);
        }
    };
    change(member_at(one), member_at(other), 0x30);
    change(at.wPartySpecies + one, at.wPartySpecies + other, 1);
    change(at.wPartyMonNicknames + 11 * one, at.wPartyMonNicknames + 11 * other, 11);
}
void SmallGame::team_menu(const std::function<bool(int)>& chosen, const std::string& under, bool cancel){
    const std::shared_ptr<Column> team = std::make_shared<Column>();
    team->x = 0;
    team->y = 1;
    team->frame = false;
    team->whole = true;
    team->under = under;
    for (int c = 0; c < get(at.wPartyCount); c++){
        team->entries.push_back("  " + nickname_of(c));
    }
    if (cancel){
        team->entries.push_back("CANCEL");
    }
    team->chosen = [this, chosen](int entry){ return chosen(entry == get(at.wPartyCount) ? -1 : entry); };
    push(team);
}
void SmallGame::start_menu(){
    const std::shared_ptr<Column> start = std::make_shared<Column>();
    start->x = 11;
    start->y = 2;
    start->width = 7;
    start->entries = {"POKeDEX", "POKeMON", "PACK", "POKeGEAR", "A", "SAVE", "OPTION", "EXIT"};
    start->chosen = [this](int chosen){
        switch (chosen){
        case 1:
            team_menu([this](int member){
                if (member < 0){
                    return true;
                }
                std::vector<std::string> entries;
                std::vector<int> moves;
                for (int c = 0; c < 4; c++){
                    for (const std::pair<int, const char*>& one : std::vector<std::pair<int, const char*>>{{15, "CUT"}, {19, "FLY"}, {57, "SURF"}, {70, "STRENGTH"}, {148, "FLASH"}}){
                        if (one.first == move_of(member, c)){
                            entries.push_back(one.second);
                            moves.push_back(one.first);
                        }
                    }
                }
                entries.insert(entries.end(), {"STATS", "SWITCH", "ITEM", "CANCEL"});
                ask(11, 16 - 2 * ((int)entries.size() - 1), entries, [this, member, moves](int entry){
                    if (entry >= 0 && entry < (int)moves.size()){
                        field_move(member, moves[(size_t)entry]);
                    }else if (entry == (int)moves.size() + 1){
                        team_menu([this, member](int other){
                            if (other >= 0){
                                change_places(member, other);
                            }
                            return true;
                        }, "Move to where?", false);
                    }else if (entry == (int)moves.size() + 2){
                        ask(13, 13, {"GIVE", "TAKE"}, [this, member](int answer){
                            const int held = get(member_at(member) + 1);
                            if (answer == 1 && held != 0){
                                give((uint8_t)held, 1);
                                set(member_at(member) + 1, 0);
                                say({"Took it from\n" + nickname_of(member) + "."});
                            }
                        });
                    }
                });
                return false;
            }, "Choose a POKeMON.");
            return false;
        case 2:
            pack(false);
            return false;
        case 3:
            push(std::make_shared<Pokegear>());
            return false;
        case 5:
            question({"Would you like to\nsave the game?"}, [this](int answer){
                if (answer == 0){
                    say({"A saved\nthe game."}, [this]{ close_all(); });
                }
            });
            return false;
        default:
            return chosen < 0 || chosen == 7;
        }
    };
    push(start);
}
void SmallGame::field_move(int member, int move){
    const std::string name = nickname_of(member);
    const Tile to = ahead(facing());
    switch (move){
    case 15:
        if (letter(to) != 'C'){
            say({"There's nothing to\nCUT here."});
            return;
        }
        parts.clear();
        say({name + " used\nCUT!"}, [this, to]{ change(to, '.'); }, false);
        break;
    case 57:
        if (letter(to) != '~'){
            say({"You can't SURF\nhere."});
            return;
        }
        parts.clear();
        say({name + " used\nSURF!"}, [this]{
            set(at.wPlayerState, 4);
            m_forced = facing();
        });
        break;
    case 70:
        parts.clear();
        set(at.wBikeFlags, get(at.wBikeFlags) | 1);
        say({name + " used\nSTRENGTH!", name + " can\nmove boulders."});
        break;
    case 148:
        parts.clear();
        set(at.wStatusFlags, get(at.wStatusFlags) | 4);
        say({"A blinding FLASH\nlights the area!"});
        break;
    case 19:
        fly_map();
        break;
    default:
        break;
    }
}
void SmallGame::fly_map(){
    const std::shared_ptr<FlyMap> towns = std::make_shared<FlyMap>();
    towns->towns = {"NEW BARK TOWN", "CHERRYGROVE CITY", "VIOLET CITY"};
    towns->chosen = [this](int town){
        if (town == 2){
            parts.clear();
            set(at.wMapGroup, 0);
            enter(TOWN_NAME, Tile{4, 4});
        }
    };
    push(towns);
}

void SmallGame::pack(bool in_battle){
    const std::shared_ptr<Pack> bag = std::make_shared<Pack>();
    Pack* const list = bag.get();
    bag->chosen = [this, in_battle, list](int entry){
        if (entry < 0){
            if (in_battle){
                list->then = [this]{ battle_menu(); };
            }
            return true;
        }
        const uint8_t item = list->item(*this, entry);
        if (in_battle){
            ask(14, 13, {"USE", "QUIT"}, [this, item](int answer){
                if (answer == 0){
                    parts.clear();
                    throw_ball(item);
                }
            });
            return false;
        }
        if (list->pocket == 2){
            ask(14, 5, {"USE", "SEL", "QUIT"}, [this, item](int answer){
                if (answer == 0){
                    use_item(item);
                }
            });
        }else if (list->pocket == 3){
            ask(14, 5, {"USE", "GIVE", "QUIT"}, [this, item](int answer){
                if (answer == 0){
                    use_item(item);
                }else if (answer == 1){
                    give_item(item);
                }
            });
        }else{
            ask(14, 3, {"USE", "GIVE", "TOSS", "SEL", "QUIT"}, [this, item](int answer){
                if (answer == 0){
                    use_item(item);
                }else if (answer == 1){
                    give_item(item);
                }else if (answer == 2){
                    toss_item(item);
                }
            });
        }
        return false;
    };
    push(bag);
}
void SmallGame::give_item(uint8_t item){
    team_menu([this, item](int member){
        if (member < 0){
            return true;
        }
        const std::shared_ptr<Part> team = parts.back();
        const int held = get(member_at(member) + 1);
        const auto gives = [this, item, member]{
            take(item, 1);
            set(member_at(member) + 1, item);
            say({nickname_of(member) + " holds\n" + item_name_in_game(item) + " now."});
        };
        if (held == 0){
            team->then = gives;
        }else{
            team->then = [this, held, gives]{
                question({"It holds " + item_name_in_game((uint8_t)held) + ".", "Switch items?"}, [this, held, gives](int answer){
                    if (answer == 0){
                        give((uint8_t)held, 1);
                        gives();
                    }
                });
            };
        }
        return true;
    }, "Give to which\nPOKeMON?");
}
void SmallGame::toss_item(uint8_t item){
    const std::shared_ptr<Quantity> amount = std::make_shared<Quantity>();
    amount->most = count_of(item);
    amount->chosen = [this, item](int count){
        if (count > 0){
            question({"Throw away " + to_string(count) + "\n" + item_name_in_game(item) + "?"}, [this, item, count](int answer){
                if (answer == 0){
                    take(item, count);
                    say({"Threw away\n" + item_name_in_game(item) + "."});
                }
            });
        }
    };
    say({"Throw away how\nmany?"}, [this, amount]{ push(amount); }, false);
}
void SmallGame::use_item(uint8_t item){
    if (machine_move(item) != 0){
        const int move = machine_move(item);
        const std::string name = BattleBrain::move_by_number(BattleBrain::Generation::GOLD_SILVER_CRYSTAL, move).name;
        question({"Booted up a TM.", "It contained\n" + name + ".", "Teach " + name + "\nto a POKeMON?"}, [this, item, move, name](int answer){
            if (answer != 0){
                return;
            }
            team_menu([this, item, move, name](int member){
                if (member < 0){
                    return true;
                }
                const std::shared_ptr<Part> team = parts.back();
                const auto used = [this, item]{
                    if (item < Items::HM01){
                        take(item, 1);
                    }
                };
                for (int c = 0; c < 4; c++){
                    if (move_of(member, c) == 0){
                        set_move(member, c, move);
                        team->then = [this, used, name]{
                            used();
                            say({"It learned\n" + name + "!"});
                        };
                        return true;
                    }
                }
                team->then = [this, member, move, used]{ forget_menu(member, move, used); };
                return true;
            }, "Teach which\nPOKeMON?");
        });
        return;
    }
    if (item != Items::POTION){
        say({"OAK: A! This isn't\nthe time to use", "that!"});
        return;
    }
    team_menu([this, item](int member){
        if (member < 0){
            return true;
        }
        const std::shared_ptr<Part> team = parts.back();
        const int most = max_hp_of(member);
        if (hp_of(member) == most){
            team->then = [this]{ say({"It won't have any\neffect."}); };
            return true;
        }
        set_hp(member, std::min(most, hp_of(member) + 20));
        take(item, 1);
        team->then = [this]{ say({"It recovered\n20HP!"}); };
        return true;
    }, "Use on which PKMN?");
}
void SmallGame::forget_menu(int member, int move, std::function<void()> then){
    const std::string name = BattleBrain::move_by_number(BattleBrain::Generation::GOLD_SILVER_CRYSTAL, move).name;
    question(
        {"It is trying to\nlearn " + name + ".", "But it can't learn\nmore than 4 moves.", "Delete an older\nmove to make room?"},
        [this, member, move, name, then](int answer){
            if (answer != 0){
                question({"Stop learning\n" + name + "?"}, [this, member, move, name, then](int stop){
                    if (stop == 0){
                        say({"It did not learn\n" + name + "."}, then);
                    }else{
                        forget_menu(member, move, then);
                    }
                });
                return;
            }
            const std::shared_ptr<Column> moves = std::make_shared<Column>();
            moves->x = 6;
            moves->y = 3;
            moves->width = 12;
            moves->under = "Which move should\nbe forgotten?";
            for (int c = 0; c < 4; c++){
                moves->entries.push_back(BattleBrain::move_by_number(BattleBrain::Generation::GOLD_SILVER_CRYSTAL, move_of(member, c)).name);
            }
            Column* const plain = moves.get();
            moves->chosen = [this, plain, member, move, name, then](int entry){
                if (entry < 0){
                    return false;
                }
                set_move(member, entry, move);
                plain->then = [this, name, then]{ say({"1, 2 and... Poof!", "And... It learned\n" + name + "!"}, then); };
                return true;
            };
            push(moves);
        }
    );
}


//
//  Its battles
//

void SmallGame::sync_fighter(){
    const int from = member_at(fighter());
    const int to = at.wBattleMon;
    const auto copy = [&](int there, int here, int bytes){
        for (int c = 0; c < bytes; c++){
            set(to + there + c, get(from + here + c));
        }
    };
    copy(0x00, 0x00, 6);
    copy(0x06, 0x15, 2);
    copy(0x08, 0x17, 4);
    copy(0x0c, 0x1b, 1);
    copy(0x0d, 0x1f, 2);
    copy(0x10, 0x22, 14);
    for (int c = 0; c < 11; c++){
        set(at.wBattleMonNickname + c, get(at.wPartyMonNicknames + 11 * fighter() + c));
    }
}
void SmallGame::begin_battle(uint8_t species, int level, int hp, bool trainer, int type){
    set(at.wBattleMode, trainer ? 2 : 1);
    set(at.wBattleType, type);
    for (int c = 0; c < 7; c++){
        set(at.wPlayerStatLevels + c, 7);
        set(at.wEnemyStatLevels + c, 7);
    }
    memory.set(at.wEnemyMon, std::vector<uint8_t>(0x26, 0));
    set(at.wEnemyMon, species);
    set(at.wEnemyMon + 2, 33);
    set(at.wEnemyMon + 8, 35);
    set(at.wEnemyMon + 0x0d, level);
    set_big(at.wEnemyMon + 0x10, hp);
    set_big(at.wEnemyMon + 0x12, hp);
    for (int c = 0; c < 5; c++){
        set_big(at.wEnemyMon + 0x14 + 2 * c, 10);
    }
    set(at.wEnemyMon + 0x25, 255);
    int first = 0;
    while (first + 1 < get(at.wPartyCount) && hp_of(first) == 0){
        first++;
    }
    set(at.wCurBattleMon, first);
    sync_fighter();
    redraw();
    say({"Wild POKeMON\nappeared!", "Go! " + nickname_of(first) + "!"}, [this]{ battle_menu(); }, false);
}
void SmallGame::battle_menu(){
    const std::shared_ptr<BattleMenu> menu = std::make_shared<BattleMenu>();
    menu->chosen = [this](int entry){
        switch (entry){
        case 0:{
            const std::shared_ptr<Column> moves = std::make_shared<Column>();
            moves->x = 5;
            moves->y = 13;
            moves->step = 1;
            moves->width = 13;
            for (int c = 0; c < 4; c++){
                const int move = get(at.wBattleMon + 2 + c);
                if (move != 0){
                    moves->entries.push_back(BattleBrain::move_by_number(BattleBrain::Generation::GOLD_SILVER_CRYSTAL, move).name);
                }
            }
            Column* const plain = moves.get();
            moves->chosen = [this, plain](int move){
                if (move < 0){
                    plain->then = [this]{ battle_menu(); };
                    return true;
                }
                const int pp = member_at(fighter()) + 0x17 + move;
                set(pp, get(pp) - 1);
                set(at.wBattleMon + 0x08 + move, get(pp));
                const std::string name = plain->entries[(size_t)move];
                plain->then = [this, name]{
                    say({"CYNDAQUIL\nused " + name + "!"}, [this]{
                        const int hp = std::max(0, foe_hp() - own_damage);
                        set_big(at.wEnemyMon + 0x10, hp);
                        if (hp > 0){
                            foe_moves([this]{ battle_menu(); });
                        }else{
                            foe_faints();
                        }
                    }, false);
                };
                return true;
            };
            push(moves);
            break;
        }
        case 1:
            team_menu([this](int member){
                const std::shared_ptr<Part> team = parts.back();
                if (member < 0){
                    team->then = [this]{ battle_menu(); };
                    return true;
                }
                ask(12, 12, {"SWITCH", "STATS", "CANCEL"}, [this, member](int answer){
                    if (answer == 0){
                        parts.clear();
                        set(at.wCurBattleMon, member);
                        sync_fighter();
                        say({"Go! " + nickname_of(member) + "!"}, [this]{ foe_moves([this]{ battle_menu(); }); }, false);
                    }
                });
                return false;
            }, "Choose a POKeMON.");
            break;
        case 2:
            if (get(at.wBattleType) == 6){
                set(at.wParkBallsRemaining, get(at.wParkBallsRemaining) - 1);
                throw_ball(0);
            }else{
                pack(true);
            }
            break;
        default:
            if (get(at.wBattleMode) == 2){
                say({"No! There's no\nrunning from a", "trainer battle!"}, [this]{ battle_menu(); });
            }else{
                say({"Got away safely!"}, [this]{ end_battle(); });
            }
            break;
        }
    };
    push(menu);
}
void SmallGame::foe_faints(){
    say({"Enemy RATTATA\nfainted!", "It gained\n20 EXP. Points!"}, [this]{
        if (learns){
            learns = false;
            forget_menu(fighter(), 163, [this]{ end_battle(); });
        }else if (get(at.wBattleMode) == 2 && --foes > 0){
            question({"The trainer is\nabout to use", "PIDGEY.\nWill A", "change POKeMON?"}, [this](int answer){
                if (answer != 0){
                    set(at.wEnemyMon, PIDGEY);
                    set_big(at.wEnemyMon + 0x10, get_big(at.wEnemyMon + 0x12));
                    battle_menu();
                    return;
                }
                team_menu([](int){ return false; }, "Choose a POKeMON.");
            });
        }else{
            end_battle();
        }
    });
}
void SmallGame::foe_moves(std::function<void()> then){
    say({"Enemy RATTATA\nused TACKLE!"}, [this, then = std::move(then)]{
        const int one = fighter();
        set_hp(one, std::max(0, hp_of(one) - foe_damage));
        sync_fighter();
        if (hp_of(one) > 0){
            then();
            return;
        }
        int alive = 0;
        for (int c = 0; c < get(at.wPartyCount); c++){
            alive += hp_of(c) > 0 ? 1 : 0;
        }
        if (alive == 0){
            say({"CYNDAQUIL\nfainted!", "A is out of\nuseable POKeMON!", "A whited\nout!"}, [this]{
                for (int c = 0; c < get(at.wPartyCount); c++){
                    set_hp(c, max_hp_of(c));
                }
                enter(CENTER_NAME, Tile{3, 4});
                end_battle();
            });
            return;
        }
        question({"CYNDAQUIL\nfainted!", "Use next POKeMON?"}, [this](int answer){
            if (answer != 0){
                end_battle();
                return;
            }
            team_menu([this](int member){
                if (member < 0 || hp_of(member) == 0){
                    return false;
                }
                parts.back()->then = [this, member]{
                    set(at.wCurBattleMon, member);
                    sync_fighter();
                    say({"Go! " + nickname_of(member) + "!"}, [this]{ battle_menu(); }, false);
                };
                return true;
            }, "Choose a POKeMON.");
        });
    }, false);
}
void SmallGame::throw_ball(uint8_t item){
    if (item == Items::POTION){
        team_menu([this](int member){
            const std::shared_ptr<Part> team = parts.back();
            if (member < 0){
                team->then = [this]{ battle_menu(); };
                return true;
            }
            set_hp(member, std::min(max_hp_of(member), hp_of(member) + 20));
            take(Items::POTION, 1);
            sync_fighter();
            team->then = [this]{ foe_moves([this]{ battle_menu(); }); };
            return true;
        }, "Use on which PKMN?");
        return;
    }
    if (item != 0){
        take(item, 1);
    }
    say({"A used the\nPOKe BALL!"}, [this]{
        caught = true;
        question({"Gotcha! RATTATA\nwas caught!", "RATTATA's data was\nadded.", "Give a nickname to\nRATTATA?"}, [this](int answer){
            if (answer == 0){
                const std::shared_ptr<Letters> letters = std::make_shared<Letters>();
                letters->chosen = [this](const std::string&){ end_battle(); };
                push(letters);
                return;
            }
            if (get(at.wPartyCount) == 6){
                memory.boxed++;
            }else{
                add_member((uint8_t)get(at.wEnemyMon), get(at.wEnemyMon + 0x0d), foe_hp(), get_big(at.wEnemyMon + 0x12), {{33, 35}}, "RATTATA");
            }
            end_battle();
        });
    }, false);
}
void SmallGame::end_battle(){
    set(at.wBattleMode, 0);
    set(at.wBattleType, 0);
    close_all();
}


CartridgeHeader header_of(Edition edition){
    CartridgeHeader header;
    header.game_boy = true;
    header.title = edition == Edition::GOLD ? "POKEMON_GLD" : edition == Edition::SILVER ? "POKEMON_SLV" : "PM_CRYSTAL";
    header.code = edition == Edition::GOLD ? "AAUE" : edition == Edition::SILVER ? "AAXE" : "BYTE";
    header.destination = 1;
    return header;
}
//  The game with the program's expert for it.
struct Play{
    SmallGame game;
    std::unique_ptr<GameExpert> expert;

    explicit Play(Edition edition, bool cartridge = true)
        : game(edition, cartridge)
        , expert(make_gold_silver_crystal_expert(game.memory, header_of(edition)))
    {}
    PlayResult run(const std::string& name, const std::string& input = "{}"){
        PlayCall call;
        call.name = name;
        call.input = input;
        const int before = game.frames;
        const PlayResult result = expert->run(call, game);
        longest = std::max(longest, game.frames - before);
        return result;
    }
    int longest = 0;
};
const Edition EDITIONS[] = {Edition::GOLD, Edition::CRYSTAL};
std::string edition_word(Edition edition){
    return edition == Edition::GOLD ? "Gold: " : edition == Edition::SILVER ? "Silver: " : "Crystal: ";
}


class Test_Header : public UnitTest{
public:
    Test_Header() : UnitTest("ClaudePlays::GoldSilverCrystal - which cartridges"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : {Edition::GOLD, Edition::SILVER, Edition::CRYSTAL}){
            SmallGame game(edition);
            CartridgeHeader header = header_of(edition);
            const std::unique_ptr<GameExpert> expert = make_gold_silver_crystal_expert(game.memory, header);
            checks.check(expert != nullptr, edition_word(edition) + "not known");
            if (!expert){
                continue;
            }
            checks.check(expert->instructions().size() < 6500, "the instructions are too long: " + to_string(expert->instructions().size()));
            checks.check(expert->tools().size() == 13, "tools: " + to_string(expert->tools().size()));
            header.version = 1;
            checks.check(make_gold_silver_crystal_expert(game.memory, header) != nullptr, "edition 1.1");
            header.code = edition == Edition::CRYSTAL ? "BYTD" : "AAUD";
            checks.check(make_gold_silver_crystal_expert(game.memory, header) == nullptr, "a German edition");
            header = header_of(edition);
            game.set(cartridge_places(edition).delay + 3, 0x12);
            checks.check(make_gold_silver_crystal_expert(game.memory, header) == nullptr, "a hack");
            header = CartridgeHeader();
            header.game_boy = true;
            header.title = "POKEMON RED";
            checks.check(make_gold_silver_crystal_expert(game.memory, header) == nullptr, "Pokemon Red");
        }
        return checks.result();
    }
};

class Test_Data : public UnitTest{
public:
    Test_Data() : UnitTest("ClaudePlays::GoldSilverCrystal - names, letters and the story"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        checks.check(item_name(Items::HM01) == "HM01 (Cut)" && machine_move(Items::HM01) == 15, item_name(Items::HM01));
        checks.check(machine_item(machine_place(0xf2)) == 0xf2 && machine_place(Items::TM01) == 0 && machine_place(Items::HM07) == 56, "the places of the machines");
        checks.check(
            pocket_of(Items::BICYCLE) == Pocket::KEY_ITEMS && pocket_of(Items::POTION) == Pocket::ITEMS &&
            pocket_of(Items::POKE_BALL) == Pocket::BALLS && pocket_of(Items::HM01) == Pocket::MACHINES, "pockets"
        );
        checks.check(is_ball(Items::LOVE_BALL) && !is_ball(Items::POTION), "balls");
        for (const char letter : std::string("ABCxyz0189 ()?!.,/-:")){
            const std::string back = letter_text(letter_code(letter));
            checks.check(back == (letter == ' ' ? std::string() : std::string(1, letter)), std::string("the letter ") + letter);
        }
        Step step = Step::UP;
        checks.check(
            permission(0x00) == Permission::LAND && permission(0x07) == Permission::WALL && permission(0x29) == Permission::WATER &&
            is_ledge(0xa3, Step::DOWN) && !is_ledge(0xa3, Step::UP) && is_carpet(0x70, step) && step == Step::DOWN &&
            has_side_wall(0xb2, Step::UP) && !has_side_wall(0xb2, Step::DOWN), "what collision bytes mean"
        );
        for (const Edition edition : EDITIONS){
            for (const AddressName& one : address_names(edition)){
                checks.check(one.address >= 0xa000, std::string(one.name) + " has no address");
            }
            for (const char* name : {TOWN_NAME, ROUTE_NAME, SEA_NAME, CENTER_NAME, MART_NAME, CAVE_NAME, ICE_NAME, ELEVATOR_NAME}){
                const uint16_t number = map_by_name(edition, name);
                checks.check(number != 0 && map_name(edition, number) == name && is_map(edition, number), edition_word(edition) + "no map " + name);
            }

            StoryState state;
            state.edition = edition;
            std::vector<Event> events;
            std::vector<uint8_t> items;
            state.happened = [&](Event event){ return std::find(events.begin(), events.end(), event) != events.end(); };
            state.has_item = [&](uint8_t item){ return std::find(items.begin(), items.end(), item) != items.end(); };
            checks.check(story_step(state) == 0, "a new game");
            events = {Event::GOT_A_POKEMON_FROM_ELM, Event::GOT_MYSTERY_EGG_FROM_MR_POKEMON};
            const size_t egg = story_step(state);
            events.push_back(Event::GAVE_MYSTERY_EGG_TO_ELM);
            const size_t after = story_step(state);
            checks.check(egg > 0 && after > egg && after < 6, "with the egg: " + to_string(egg) + ", " + to_string(after));
            state.halls_of_fame = 1;
            state.badges = 0xffff;
            state.pokegear = 0xff;
            for (const EventName& one : event_names()){
                events.push_back((Event)one.number);
            }
            for (int c = 1; c < 0xff; c++){
                items.push_back((uint8_t)c);
            }
            checks.check(story_step(state) == story().size() && story().size() >= 45, "the end of the story: " + to_string(story_step(state)));
        }
        return checks.result();
    }
};

class Test_Sees : public UnitTest{
public:
    Test_Sees() : UnitTest("ClaudePlays::GoldSilverCrystal - how the game stands"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : EDITIONS){
            Play play(edition);
            SmallGame& game = play.game;
            const std::string who = edition_word(edition);
            std::string sees = play.expert->sees();
            checks.check(holds(sees, "Violet City (10, 5), facing down, in front: nothing."), who + sees);
            checks.check(holds(sees, "Cyndaquil L8 24/24") && holds(sees, "Next: "), who + sees);
            sees = play.expert->sees();
            checks.check(!holds(sees, "Next: ") && !holds(sees, "New: "), who + "told twice: " + sees);
            game.give(Items::POTION, 2);
            game.set(game.at.wJohtoBadges, 1);
            game.set_money(123456);
            game.set(game.at.wTimeOfDay, 2);
            game.set(game.at.hHours, 19);
            game.enter(TOWN_NAME, Tile{3, 5});
            sees = play.expert->sees();
            checks.check(
                holds(sees, "in front: a sign") && holds(sees, "the Zephyr Badge") && holds(sees, "+2 POTION") && holds(sees, "money $123456") &&
                holds(sees, "Wednesday 19:05, night"), who + sees
            );
            game.say({"Hello there!\nHow are you?"});
            game.wait(std::chrono::milliseconds(1000));
            sees = play.expert->sees();
            checks.check(holds(sees, "Text: \"Hello there! How are you?\""), who + sees);
            game.close_all();
            game.set(game.at.wMapStatus, 0);
            sees = play.expert->sees();
            checks.check(holds(sees, "title screen") && !holds(sees, "Violet"), who + sees);
            game.enter(TOWN_NAME, Tile{10, 5});

            game.begin_battle(RATTATA, 3, 14, false);
            game.wait(std::chrono::milliseconds(1000));
            game.mash("B", std::chrono::milliseconds(100));
            game.wait(std::chrono::milliseconds(2000));
            sees = play.expert->sees();
            checks.check(
                holds(sees, "Battle with a wild Pokemon: Rattata") && holds(sees, "L3 14/14 (Normal); yours: Cyndaquil") &&
                holds(sees, "FIGHT (cursor), PKMN, PACK, RUN"), who + sees
            );
            checks.check(!holds(sees, "Text:"), who + "a text in the battle menu: " + sees);

            //  Two hits of Fury Cutter in a row: the next one is four times as strong.
            //  Rollout only while it still rolls.
            game.set(game.at.wEnemyMon + 2, 210);
            game.set(game.at.wEnemyMon + 3, 205);
            game.set(game.at.wEnemyFuryCutterCount, 2);
            game.set(game.at.wEnemyRolloutCount, 3);
            game.set(game.at.wEnemySubStatus1, 0);
            Memory memory(game.memory, edition);
            const auto powers = [&]{
                memory.fresh();
                std::string ret;
                for (const BattleBrain::Move& move : memory.situation(false).foe.moves){
                    ret += move.name + " " + std::to_string(move.power) + " ";
                }
                return ret;
            };
            checks.check(powers() == "Fury Cutter 40 Rollout 30 ", who + powers());
            game.set(game.at.wEnemySubStatus1, 0x40);
            checks.check(powers() == "Fury Cutter 40 Rollout 240 ", who + powers());
        }
        return checks.result();
    }

};

class Test_Map : public UnitTest{
public:
    Test_Map() : UnitTest("ClaudePlays::GoldSilverCrystal - the map and the information"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : EDITIONS){
            Play play(edition);
            const std::string who = edition_word(edition);
            const std::string whole = play.run("map", "{\"whole\":true}").text;
            checks.check(holds(whole, "  0 #####..#############\n"), who + whole);
            checks.check(holds(whole, "  5 #.........@........#\n"), who + whole);
            checks.check(holds(whole, "  7 #vvvvvvv#...P......#\n"), who + whole);
            checks.check(holds(whole, "  6 #..S....#..........#\n"), who + whole);
            checks.check(holds(whole, "(4, 3) to Violet Pokecenter 1F") && holds(whole, "north Route 36"), who + whole);
            checks.check(holds(whole, "(person 1) (12, 7)") && holds(whole, "(16, 10) walking"), who + whole);
            checks.check(!holds(whole, "person 3"), who + "who comes at night is there: " + whole);
            const std::string around = play.run("map").text;
            checks.check(holds(around, "x 0 to 19, y 0 to 13"), who + around);
            play.game.give(Items::POTION, 3);
            play.game.give(Items::BICYCLE, 1);
            play.game.give(Items::HM01, 1);
            play.game.set(play.game.member_at(0) + 1, 0xad);
            const std::string info = play.run("game_info").text;
            checks.check(holds(info, "Ember (Fire") && holds(info, "Badges: none") && holds(info, "BERRY"), who + info);
            checks.check(holds(info, "items (1 of 20 places): POTION x3") && holds(info, "BICYCLE") && holds(info, "HM01 (Cut)") && holds(info, "Wednesday 11:05, day"), who + info);
            checks.check(play.game.frames == 0, who + "looking moved the game on");
            play.game.enter(ROUTE_NAME, Tile{10, 10});
            const std::string route = play.run("map", "{\"whole\":true}").text;
            checks.check(holds(route, "item ball POTION") && holds(route, "######C#######") && holds(route, "east Route 32"), who + route);
            checks.check(holds(route, "Youngster (trainer, person 2) (11, 9)") && holds(route, "the sleeping Snorlax (person 4) (9, 1)"), who + route);
        }
        return checks.result();
    }
};

class Test_WalkTo : public UnitTest{
public:
    Test_WalkTo() : UnitTest("ClaudePlays::GoldSilverCrystal - walk_to"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : EDITIONS){
            Play play(edition);
            SmallGame& game = play.game;
            const std::string who = edition_word(edition);
            const auto stands = [&](const std::string& map, Tile place, const std::string& text){
                const Tile now = game.player();
                checks.check(
                    game.map_words() == map && now == place,
                    who + "at " + game.map_words() + " " + to_string(now.x) + ", " + to_string(now.y) + " instead of " + map + " " +
                    to_string(place.x) + ", " + to_string(place.y) + ": " + text
                );
            };
            PlayResult result = play.run("walk_to", "{\"x\":2,\"y\":7}");
            stands(TOWN_NAME, Tile{2, 7}, result.text);
            //  Over the ledge, down.
            result = play.run("walk_to", "{\"x\":2,\"y\":9}");
            stands(TOWN_NAME, Tile{2, 9}, result.text);
            //  Around it again, and past somebody who walks.
            result = play.run("walk_to", "{\"to\":\"(17, 9)\"}");
            stands(TOWN_NAME, Tile{17, 9}, result.text);
            //  Into a building and out of it.
            result = play.run("walk_to", "{\"to\":\"Pokemon Center\"}");
            checks.check(game.map_words() == CENTER_NAME, who + result.text);
            result = play.run("walk_to", "{\"to\":\"outside\"}");
            stands(TOWN_NAME, Tile{4, 4}, result.text);
            //  Two maps away, by its name.
            result = play.run("walk_to", "{\"to\":\"Violet Mart\"}");
            checks.check(game.map_words() == MART_NAME, who + result.text);
            result = play.run("walk_to", "{\"to\":\"Route 36\"}");
            checks.check(game.map_words() == ROUTE_NAME && holds(result.text, "Arrived"), who + result.text);
            result = play.run("walk_to", "{\"to\":\"south\"}");
            checks.check(game.map_words() == TOWN_NAME, who + result.text);
            //  Nobody gets there without CUT.
            play.run("walk_to", "{\"to\":\"north\"}");
            result = play.run("walk_to", "{\"x\":6,\"y\":2}");
            checks.check(result.is_error && holds(result.text, "CUT"), who + result.text);
            //  With it the tree goes on the way.
            game.add_member(TOTODILE, 10, 30, 30, {{15, 30}, {57, 15}, {250, 15}, {127, 15}}, "TOTODILE");
            game.set(game.at.wJohtoBadges, 0x0a);
            result = play.run("walk_to", "{\"x\":6,\"y\":2}");
            stands(ROUTE_NAME, Tile{6, 2}, result.text);
            checks.check(game.letter(Tile{6, 3}) == '.', who + "the tree stands");
            result = play.run("walk_to", "{\"x\":2,\"y\":9}");
            stands(ROUTE_NAME, Tile{2, 9}, result.text);
            //  Water, only where it is needed.
            result = play.run("walk_to", "{\"x\":5,\"y\":9}");
            stands(ROUTE_NAME, Tile{5, 9}, result.text);
            checks.check(game.get(game.at.wPlayerState) == 4, who + "it does not surf");
            result = play.run("walk_to", "{\"x\":9,\"y\":10}");
            stands(ROUTE_NAME, Tile{9, 10}, result.text);
            checks.check(game.get(game.at.wPlayerState) == 0, who + "it still surfs");
            //  A whirlpool and a waterfall: with the badges only.
            result = play.run("walk_to", "{\"to\":\"Route 32\"}");
            checks.check(game.map_words() == SEA_NAME, who + result.text);
            result = play.run("walk_to", "{\"x\":1,\"y\":1}");
            checks.check(result.is_error && holds(result.text, "WHIRLPOOL"), who + result.text);
            game.set(game.at.wJohtoBadges, 0xff);
            result = play.run("walk_to", "{\"x\":1,\"y\":1}");
            stands(SEA_NAME, Tile{1, 1}, result.text);
            result = play.run("walk_to", "{\"to\":\"Nowhere\"}");
            checks.check(result.is_error, who + result.text);
            result = play.run("walk_to", "{\"to\":\"Pewter City\"}");
            checks.check(result.is_error, who + result.text);
            checks.check(play.longest <= Routines::MOST_FRAMES + 600, who + "a tool took " + to_string(play.longest) + " frames");
        }
        return checks.result();
    }
};

class Test_Caves : public UnitTest{
public:
    Test_Caves() : UnitTest("ClaudePlays::GoldSilverCrystal - ice, a hole and a wall on one side"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : EDITIONS){
            Play play(edition);
            SmallGame& game = play.game;
            const std::string who = edition_word(edition);
            game.enter(ICE_NAME, Tile{1, 1});
            PlayResult result = play.run("walk_to", "{\"x\":8,\"y\":2}");
            checks.check(game.player() == Tile{8, 2}, who + result.text);
            result = play.run("walk_to", "{\"x\":7,\"y\":6}");
            checks.check(game.player() == Tile{7, 6}, who + result.text);
            //  In the middle of the ice nobody stops.
            result = play.run("walk_to", "{\"x\":4,\"y\":2}");
            checks.check(result.is_error, who + result.text);
            result = play.run("walk_to", "{\"to\":\"Union Cave 1F\"}");
            checks.check(game.map_words() == CAVE_NAME && game.player() == Tile{9, 5}, who + result.text);
            //  Down over the wall of (2, 5) there is no way, only around it.
            result = play.run("walk_to", "{\"x\":2,\"y\":4}");
            checks.check(game.player() == Tile{2, 4}, who + result.text);
            result = play.run("walk_to", "{\"x\":2,\"y\":5}");
            checks.check(game.player() == Tile{2, 5}, who + result.text);
        }
        return checks.result();
    }
};

class Test_WildOnTheWay : public UnitTest{
public:
    Test_WildOnTheWay() : UnitTest("ClaudePlays::GoldSilverCrystal - a wild Pokemon and the telephone on the way"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : EDITIONS){
            const std::string who = edition_word(edition);
            for (const char* wild : {"stop", "fight", "run"}){
                Play play(edition);
                SmallGame& game = play.game;
                //  Only the grass leads there.
                game.map_of(ROUTE_NAME).rows[5] = "#\"\"\"\"\"\"\"\"\"\"\"\"#";
                game.map_of(ROUTE_NAME).rows[6] = "#\"\"\"\"\"\"\"\"\"\"\"\"#";
                game.enter(ROUTE_NAME, Tile{9, 7});
                game.steps_to_battle = 2;
                const PlayResult result = play.run("walk_to", std::string("{\"x\":9,\"y\":4,\"wild\":\"") + wild + "\"}");
                if (std::string(wild) == "stop"){
                    checks.check(game.get(game.at.wBattleMode) == 1 && holds(result.text, "wild Pokemon"), who + wild + ": " + result.text);
                }else{
                    checks.check(game.get(game.at.wBattleMode) == 0 && game.player() == Tile{9, 4}, who + wild + ": " + result.text);
                    const bool fought = game.pp_of(0, 0) + game.pp_of(0, 1) < 60;
                    checks.check(fought == (std::string(wild) == "fight"), who + wild + ": the wrong thing was done");
                }
            }
            {
                //  The telephone: the walk goes on, and what was said is told.
                Play play(edition);
                play.game.steps_to_call = 4;
                const PlayResult result = play.run("walk_to", "{\"x\":2,\"y\":10}");
                checks.check(play.game.player() == Tile{2, 10} && play.game.steps_to_call == 0 && holds(result.text, "This is MOM."), who + result.text);
            }
        }
        return checks.result();
    }
};

class Test_NoCartridge : public UnitTest{
public:
    Test_NoCartridge() : UnitTest("ClaudePlays::GoldSilverCrystal - an emulator that gives no banks"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        Play play(Edition::GOLD, false);
        const std::string sees = play.expert->sees();
        checks.check(holds(sees, "Violet City (10, 5)") && holds(sees, "Cyndaquil"), sees);
        const std::string map = play.run("map").text;
        checks.check(holds(map, "bridge") || holds(map, "script"), map);
        PlayResult result = play.run("walk_to", "{\"x\":13,\"y\":8}");
        checks.check(result.is_error && holds(result.text, "script"), result.text);
        result = play.run("talk", "{\"to\":\"person 1\"}");
        checks.check(result.is_error, result.text);
        //  The menus and battles work all the same.
        play.game.begin_battle(RATTATA, 3, 14, false);
        result = play.run("battle", "{\"what\":\"win\"}");
        checks.check(play.game.get(play.game.at.wBattleMode) == 0 && holds(result.text, "The battle is over."), result.text);
        play.game.give(Items::POTION, 1);
        play.game.set_hp(0, 3);
        result = play.run("item", "{\"what\":\"use\",\"item\":\"Potion\",\"on\":\"Cyndaquil\"}");
        checks.check(play.game.hp_of(0) == 23, result.text);
        return checks.result();
    }
};

class Test_Talk : public UnitTest{
public:
    Test_Talk() : UnitTest("ClaudePlays::GoldSilverCrystal - talk and choose"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : EDITIONS){
            Play play(edition);
            SmallGame& game = play.game;
            const std::string who = edition_word(edition);
            PlayResult result = play.run("talk", "{\"to\":\"sign\"}");
            checks.check(holds(result.text, "VIOLET CITY The violet town It has a mart."), who + result.text);
            checks.check(game.parts.empty(), who + "the sign");
            result = play.run("talk", "{\"to\":\"person 1\"}");
            checks.check(holds(result.text, "Hello there! How are you? Good bye."), who + result.text);
            result = play.run("talk", "{\"to\":\"person 2\"}");
            checks.check(holds(result.text, "I walk."), who + result.text);
            play.run("walk_to", "{\"x\":10,\"y\":5}");
            result = play.run("talk");
            checks.check(result.is_error && holds(result.text, "Nothing answers"), who + result.text);
            result = play.run("talk", "{\"x\":8,\"y\":7}");
            checks.check(result.is_error && (game.player() == Tile{7, 7} || game.player() == Tile{9, 7}), who + result.text);

            //  A question is left to the AI.
            play.run("walk_to", "{\"to\":\"Pokemon Center\"}");
            result = play.run("talk", "{\"to\":\"PC\"}");
            checks.check(holds(result.text, "turned on the PC"), who + result.text);
            result = play.run("talk", "{\"to\":\"the nurse\"}");
            checks.check(holds(result.text, "Shall we heal your POKeMON?") && holds(result.text, "YES (cursor), NO"), who + result.text);
            result = play.run("choose", "{\"entries\":[\"NO\"]}");
            checks.check(holds(result.text, "We hope to see you again.") && game.parts.empty(), who + result.text);

            result = play.run("choose", "{\"entries\":[\"START\",\"SAVE\",\"YES\"]}");
            checks.check(holds(result.text, "A saved the game.") && game.parts.empty(), who + result.text);
            result = play.run("choose", "{\"entries\":[\"START\",\"TRADE\"]}");
            checks.check(result.is_error && holds(result.text, "not in this menu"), who + result.text);
            result = play.run("choose", "{\"entries\":[\"CLOSE\"]}");
            checks.check(game.parts.empty(), who + result.text);
            //  The pockets of the bag by their names.
            game.give(Items::POKE_BALL, 4);
            game.give(Items::BICYCLE, 1);
            result = play.run("choose", "{\"entries\":[\"START\",\"PACK\",\"KEY ITEMS\"]}");
            checks.check(holds(result.text, "BICYCLE (cursor)"), who + result.text);
            result = play.run("choose", "{\"entries\":[\"BALLS\",\"POKe BALL\",\"TOSS\",\"3\",\"YES\",\"CLOSE\"]}");
            checks.check(game.count_of(Items::POKE_BALL) == 1 && game.parts.empty(), who + result.text);

            //  An item on the ground, behind a tree.
            game.set(game.at.wJohtoBadges, 0x02);
            game.add_member(TOTODILE, 10, 30, 30, {{15, 30}, {249, 15}, {29, 15}}, "TOTODILE");
            result = play.run("choose", "{\"entries\":[\"START\",\"POKeMON\",\"CYNDAQUIL\",\"SWITCH\",\"TOTODILE\",\"CLOSE\"]}");
            checks.check(game.nickname_of(0) == "TOTODILE" && game.parts.empty(), who + result.text);
            game.change_places(0, 1);
            game.enter(ROUTE_NAME, Tile{10, 4});
            result = play.run("talk", "{\"to\":\"item ball POTION\"}");
            checks.check(game.count_of(Items::POTION) == 1 && holds(result.text, "found POTION!"), who + result.text);
            result = play.run("talk", "{\"to\":\"item ball POTION\"}");
            checks.check(result.is_error, who + result.text);
            //  Something large in the way, a tree to shake and a rock.
            result = play.run("walk_to", "{\"x\":10,\"y\":2}");
            checks.check(result.is_error, who + result.text);
            result = play.run("walk_to", "{\"x\":9,\"y\":8}");
            play.run("choose", "{\"entries\":[\"CLOSE\"]}");
            result = play.run("talk", "{\"to\":\"headbutt tree\"}");
            checks.check(holds(result.text, "HEADBUTT") && holds(result.text, "YES (cursor), NO"), who + result.text);
            result = play.run("choose", "{\"entries\":[\"YES\"]}");
            checks.check(holds(result.text, "Nothing"), who + result.text);
            game.tree_is_empty = false;
            result = play.run("field_move", "{\"move\":\"headbutt\"}");
            checks.check(game.get(game.at.wBattleMode) == 1 && holds(result.text, "battle"), who + result.text);
            play.run("battle", "{\"what\":\"run\"}");
            result = play.run("walk_to", "{\"to\":\"rock\"}");
            result = play.run("field_move", "{\"move\":\"rock_smash\"}");
            checks.check(game.get(game.at.wObjectMasks + 3) == 0xff && !result.is_error, who + result.text);
            //  A trainer.
            result = play.run("talk", "{\"to\":\"person 2\"}");
            checks.check(game.get(game.at.wBattleMode) == 2 && holds(result.text, "Let me show you"), who + result.text);
            result = play.run("battle", "{\"what\":\"win\"}");
            checks.check(game.get(game.at.wBattleMode) == 0, who + result.text);
        }
        return checks.result();
    }
};

class Test_Title : public UnitTest{
public:
    Test_Title() : UnitTest("ClaudePlays::GoldSilverCrystal - a saved game goes on"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  The menu after the title, then what was saved: A goes on, B goes
        //  back.
        struct Saved : public Part{
            int answer = 0;
            virtual void draw(SmallGame& game) override{
                game.box(4, 7, 19, 16);
                game.write(5, 9, "PLAYER A");
            }
            virtual bool tick(SmallGame&, const Keys& keys) override{
                answer = keys.hit("A") ? 1 : keys.hit("B") ? 2 : 0;
                return answer != 0;
            }
        };
        Checks checks;
        Play play(Edition::CRYSTAL);
        SmallGame& game = play.game;
        const int width = game.get(game.at.wMapWidth);
        game.set(game.at.wMapWidth, 0);
        const std::shared_ptr<Saved> saved = std::make_shared<Saved>();
        saved->then = [&, width]{
            if (saved->answer == 1){
                game.set(game.at.wMapWidth, width);
            }
        };
        game.ask(1, 2, {"CONTINUE", "NEW GAME", "OPTION"}, [&](int entry){
            if (entry == 0){
                game.push(saved);
            }
        });
        checks.check(play.run("walk_to", "{\"x\":5,\"y\":5}").is_error, "it walks before there is a game");
        const std::string sees = play.expert->sees();
        checks.check(holds(sees, "CONTINUE (cursor), NEW GAME, OPTION"), sees);
        const PlayResult result = play.run("choose", "{\"entries\":[\"CONTINUE\"]}");
        checks.check(saved->answer == 1 && game.parts.empty(), result.text);
        return checks.result();
    }
};

class Test_Battle : public UnitTest{
public:
    Test_Battle() : UnitTest("ClaudePlays::GoldSilverCrystal - battle"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : EDITIONS){
            const std::string who = edition_word(edition);
            {
                Play play(edition);
                checks.check(play.run("battle", "{\"what\":\"win\"}").is_error, "a battle without a battle");
                play.game.begin_battle(RATTATA, 3, 14, false);
                const PlayResult result = play.run("battle", "{\"what\":\"win\"}");
                checks.check(play.game.get(play.game.at.wBattleMode) == 0 && holds(result.text, "The battle is over."), who + result.text);
                checks.check(holds(result.text, "Ember (") && holds(result.text, "fainted!"), who + result.text);
                checks.check(play.game.hp_of(0) == 24 - 6, who + "HP " + to_string(play.game.hp_of(0)));
            }
            {
                //  A trainer with two: his question is answered. Later the one
                //  in front gets weak, faints, and another one goes on.
                Play play(edition);
                SmallGame& game = play.game;
                game.foes = 2;
                game.begin_battle(RATTATA, 3, 12, true);
                PlayResult result = play.run("battle", "{\"what\":\"win\"}");
                checks.check(game.get(game.at.wBattleMode) == 0 && game.foes == 0, who + result.text);
                game.set_hp(0, 24);
                game.foes = 1;
                game.add_member(TOTODILE, 10, 30, 30, {{33, 35}}, "TOTODILE");
                game.foe_damage = 10;
                game.own_damage = 5;
                game.begin_battle(RATTATA, 3, 25, true);
                result = play.run("battle", "{\"what\":\"win\"}");
                checks.check(game.get(game.at.wBattleMode) == 2 && holds(result.text, "the HP are low"), who + result.text);
                result = play.run("battle", "{\"what\":\"win\"}");
                checks.check(game.get(game.at.wBattleMode) == 0 && game.fighter() == 1, who + result.text);
                checks.check(holds(result.text, "sent in Totodile"), who + result.text);
            }
            {
                Play play(edition);
                play.game.begin_battle(RATTATA, 3, 14, false);
                PlayResult result = play.run("battle", "{\"what\":\"run\"}");
                checks.check(play.game.get(play.game.at.wBattleMode) == 0, who + result.text);
                play.game.begin_battle(RATTATA, 3, 14, true);
                result = play.run("battle", "{\"what\":\"run\"}");
                checks.check(play.game.get(play.game.at.wBattleMode) == 2 && result.is_error, who + result.text);
                result = play.run("battle", "{\"what\":\"catch\"}");
                checks.check(result.is_error, who + result.text);
                result = play.run("battle", "{\"what\":\"move\",\"name\":\"ember\"}");
                checks.check(!result.is_error && play.game.foe_hp() == 8 && holds(result.text, "Ember"), who + result.text);
                result = play.run("battle", "{\"what\":\"move\",\"name\":\"surf\"}");
                checks.check(result.is_error, who + result.text);
            }
            {
                Play play(edition);
                SmallGame& game = play.game;
                game.give(Items::POTION, 1);
                game.give(Items::POKE_BALL, 3);
                game.own_damage = 9;
                game.begin_battle(RATTATA, 3, 14, false);
                PlayResult result = play.run("battle", "{\"what\":\"catch\"}");
                checks.check(game.caught && game.get(game.at.wPartyCount) == 2 && holds(result.text, "was caught"), who + result.text);
                checks.check(game.count_of(Items::POKE_BALL) == 2, who + "the balls");
                //  With a full team it goes to the PC.
                for (int c = 0; c < 4; c++){
                    game.add_member(TOTODILE, 10, 30, 30, {{33, 35}}, "TOTODILE");
                }
                game.caught = false;
                game.begin_battle(RATTATA, 3, 14, false);
                result = play.run("battle", "{\"what\":\"catch\"}");
                checks.check(game.caught && game.memory.boxed == 1 && holds(result.text, "was caught"), who + result.text);
            }
            {
                //  Items and a switch by the AI's own choice.
                Play play(edition);
                SmallGame& game = play.game;
                game.add_member(TOTODILE, 10, 30, 30, {{33, 35}}, "TOTODILE");
                game.give(Items::POTION, 1);
                game.set_hp(0, 5);
                game.begin_battle(RATTATA, 3, 14, false);
                PlayResult result = play.run("battle", "{\"what\":\"item\",\"name\":\"potion\"}");
                checks.check(game.hp_of(0) == 24 - 3 && game.count_of(Items::POTION) == 0, who + result.text);
                result = play.run("battle", "{\"what\":\"switch\",\"name\":\"Totodile\"}");
                checks.check(game.fighter() == 1 && game.hp_of(1) == 27, who + result.text);
                result = play.run("battle", "{\"what\":\"switch\",\"name\":\"Mew\"}");
                checks.check(result.is_error, who + result.text);
            }
            {
                //  A fifth move: the AI decides.
                Play play(edition);
                SmallGame& game = play.game;
                game.set_move(0, 2, 45);
                game.set_move(0, 3, 43);
                game.learns = true;
                game.begin_battle(RATTATA, 3, 5, false);
                PlayResult result = play.run("battle", "{\"what\":\"win\"}");
                checks.check(holds(result.text, "a question waits") && holds(result.text, "the move that goes"), who + result.text);
                result = play.run("choose", "{\"entries\":[\"YES\",\"LEER\"]}");
                checks.check(game.move_of(0, 3) == 163 && game.get(game.at.wBattleMode) == 0, who + result.text);
            }
            {
                //  Everybody faints.
                Play play(edition);
                SmallGame& game = play.game;
                game.foe_damage = 30;
                game.begin_battle(RATTATA, 3, 14, false);
                const PlayResult result = play.run("battle", "{\"what\":\"win\",\"stop_below\":0}");
                checks.check(holds(result.text, "it was lost") && game.map_words() == CENTER_NAME, who + result.text);
            }
            {
                //  The Bug Catching Contest.
                Play play(edition);
                SmallGame& game = play.game;
                game.set(game.at.wParkBallsRemaining, 20);
                game.own_damage = 9;
                game.begin_battle(PIDGEY, 12, 20, false, 6);
                game.wait(std::chrono::milliseconds(1000));
                game.mash("B", std::chrono::milliseconds(100));
                game.wait(std::chrono::milliseconds(2000));
                const std::string sees = play.expert->sees();
                checks.check(holds(sees, "PARK BALLs: 20") && holds(sees, "PARK BALL,"), who + sees);
                const PlayResult result = play.run("battle", "{\"what\":\"catch\"}");
                checks.check(game.caught && game.get(game.at.wParkBallsRemaining) == 19, who + result.text);
            }
        }
        return checks.result();
    }
};

class Test_Things : public UnitTest{
public:
    Test_Things() : UnitTest("ClaudePlays::GoldSilverCrystal - items, the shop and the Pokemon Center"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : EDITIONS){
            const std::string who = edition_word(edition);
            Play play(edition);
            SmallGame& game = play.game;
            game.set_hp(0, 3);
            PlayResult result = play.run("heal");
            checks.check(game.hp_of(0) == 24 && holds(result.text, "healed") && game.parts.empty(), who + result.text);

            result = play.run("shop", "{\"what\":\"buy\",\"item\":\"Poke Ball\"}");
            checks.check(result.is_error && holds(result.text, "no clerk"), who + result.text);
            play.run("walk_to", "{\"to\":\"Violet Mart\"}");
            result = play.run("shop", "{\"what\":\"buy\",\"item\":\"potion\",\"count\":4}");
            checks.check(game.count_of(Items::POTION) == 4 && game.money() == 2200 && game.parts.empty(), who + result.text);
            result = play.run("shop", "{\"what\":\"buy\",\"item\":\"antidote\",\"count\":50}");
            checks.check(result.is_error && holds(result.text, "enough money"), who + result.text);
            result = play.run("shop", "{\"what\":\"buy\",\"item\":\"master ball\"}");
            checks.check(result.is_error && holds(result.text, "not in the list"), who + result.text);
            result = play.run("shop", "{\"what\":\"sell\",\"item\":\"potion\",\"count\":2}");
            checks.check(game.count_of(Items::POTION) == 2 && game.money() == 2400, who + result.text);
            game.give(Items::POKE_BALL, 15);
            result = play.run("shop", "{\"what\":\"sell\",\"item\":\"Poke Ball\",\"count\":12}");
            checks.check(game.count_of(Items::POKE_BALL) == 3 && game.money() == 3600 && game.parts.empty(), who + result.text);

            game.set_hp(0, 1);
            result = play.run("item", "{\"what\":\"use\",\"item\":\"Potion\",\"on\":\"Cyndaquil\"}");
            checks.check(game.hp_of(0) == 21 && game.count_of(Items::POTION) == 1 && game.parts.empty(), who + result.text);
            result = play.run("item", "{\"what\":\"use\",\"item\":\"Potion\"}");
            checks.check(result.is_error && game.count_of(Items::POTION) == 1 && game.parts.empty(), who + result.text);

            //  A TM for a free place, one for a move that has to go.
            const uint8_t dig = machine_item(27);
            game.give(Items::HM01, 1);
            game.give(dig, 1);
            result = play.run("item", "{\"what\":\"teach\",\"item\":\"HM01\",\"on\":\"Cyndaquil\"}");
            checks.check(game.move_of(0, 2) == 15 && game.count_of(Items::HM01) == 1 && game.parts.empty(), who + result.text);
            game.set_move(0, 3, 45);
            result = play.run("item", "{\"what\":\"teach\",\"item\":\"TM28\",\"on\":\"1\",\"forget\":\"growl\"}");
            checks.check(game.move_of(0, 3) == 91 && game.count_of(dig) == 0 && game.parts.empty(), who + result.text);
            result = play.run("item", "{\"what\":\"teach\",\"item\":\"HM01\",\"on\":\"1\"}");
            checks.check(result.is_error, who + result.text);

            //  Held items.
            const uint8_t berry = 0xad;
            game.give(berry, 2);
            result = play.run("item", "{\"what\":\"give\",\"item\":\"berry\",\"on\":\"Cyndaquil\"}");
            checks.check(game.get(game.member_at(0) + 1) == berry && game.count_of(berry) == 1 && game.parts.empty(), who + result.text);
            result = play.run("item", "{\"what\":\"give\",\"item\":\"potion\",\"on\":\"Cyndaquil\"}");
            checks.check(game.get(game.member_at(0) + 1) == Items::POTION && game.count_of(berry) == 2, who + result.text);
            result = play.run("item", "{\"what\":\"take\",\"on\":\"Cyndaquil\"}");
            checks.check(game.get(game.member_at(0) + 1) == 0 && game.count_of(Items::POTION) == 1 && game.parts.empty(), who + result.text);
            result = play.run("item", "{\"what\":\"take\",\"on\":\"Cyndaquil\"}");
            checks.check(result.is_error, who + result.text);
            game.take(berry, 2);

            result = play.run("item", "{\"what\":\"toss\",\"item\":\"HM01\"}");
            checks.check(result.is_error && game.count_of(Items::HM01) == 1, who + result.text);
            game.give(Items::ANTIDOTE, 5);
            game.give(Items::BICYCLE, 1);
            result = play.run("item", "{\"what\":\"use\",\"item\":\"bicycle\"}");
            checks.check(holds(result.text, "OAK"), who + result.text);
            result = play.run("item", "{\"what\":\"toss\",\"item\":\"antidote\",\"count\":2}");
            checks.check(game.count_of(Items::ANTIDOTE) == 3 && game.parts.empty(), who + result.text);
            result = play.run("clean_bag");
            checks.check(game.count_of(Items::ANTIDOTE) == 0 && game.count_of(Items::POTION) == 1, who + result.text);
            result = play.run("clean_bag");
            checks.check(result.is_error && game.get(game.at.wNumItems) == 1, who + result.text);
            //  Many different things: the list scrolls.
            for (int c = 0x13; c < 0x25; c++){
                if (pocket_of((uint8_t)c) == Pocket::ITEMS && !item_name((uint8_t)c).empty() && game.get(game.at.wNumItems) < 19){
                    game.give((uint8_t)c, 1);
                }
            }
            game.give(Items::REVIVE, 2);
            game.enter(ROUTE_NAME, Tile{6, 2});
            result = play.run("item", "{\"what\":\"toss\",\"item\":\"revive\",\"count\":1}");
            checks.check(game.count_of(Items::REVIVE) == 1, who + result.text);
            checks.check(play.longest <= Routines::MOST_FRAMES + 600, who + "a tool took " + to_string(play.longest) + " frames");
        }
        return checks.result();
    }
};

class Test_FieldMoves : public UnitTest{
public:
    Test_FieldMoves() : UnitTest("ClaudePlays::GoldSilverCrystal - field_move, elevator and type_name"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : EDITIONS){
            const std::string who = edition_word(edition);
            Play play(edition);
            SmallGame& game = play.game;
            PlayResult result = play.run("field_move", "{\"move\":\"fly\",\"to\":\"Violet City\"}");
            checks.check(result.is_error && holds(result.text, "Storm Badge"), who + result.text);
            game.set(game.at.wJohtoBadges, 0xff);
            result = play.run("field_move", "{\"move\":\"fly\",\"to\":\"Violet City\"}");
            checks.check(result.is_error && holds(result.text, "Nobody"), who + result.text);
            game.add_member(PIDGEY, 20, 40, 40, {{19, 15}, {70, 15}, {148, 15}, {15, 15}}, "BIRD");
            result = play.run("field_move", "{\"move\":\"fly\",\"to\":\"Violet City\"}");
            checks.check(game.player() == Tile{4, 4} && game.parts.empty(), who + result.text);
            result = play.run("field_move", "{\"move\":\"fly\",\"to\":\"Goldenrod City\"}");
            checks.check(result.is_error && holds(result.text, "CHERRYGROVE CITY") && game.parts.empty(), who + result.text);
            result = play.run("field_move", "{\"move\":\"cut\"}");
            checks.check(result.is_error, who + result.text);
            result = play.run("field_move", "{\"move\":\"flash\"}");
            checks.check(!result.is_error && (game.get(game.at.wStatusFlags) & 4) != 0, who + result.text);

            result = play.run("field_move", "{\"move\":\"radio\",\"to\":\"poke flute\"}");
            checks.check(result.is_error && holds(result.text, "radio card"), who + result.text);
            game.set(game.at.wPokegearFlags, 0xff);
            result = play.run("field_move", "{\"move\":\"radio\",\"to\":\"poke flute\"}");
            checks.check(!result.is_error && holds(result.text, "POKe FLUTE") && game.parts.empty(), who + result.text);

            //  A boulder at (4, 4), wanted at (8, 2): first to the side, then up.
            game.enter(CAVE_NAME, Tile{6, 6});
            result = play.run("field_move", "{\"move\":\"strength\",\"x\":4,\"y\":4,\"to_x\":8,\"to_y\":2}");
            checks.check(game.person_place(1) == Tile{8, 2}, who + result.text);
            play.run("walk_to", "{\"x\":8,\"y\":3}");
            result = play.run("field_move", "{\"move\":\"strength\",\"direction\":\"up\"}");
            checks.check(game.person_place(1) == Tile{8, 1}, who + result.text);
            result = play.run("field_move", "{\"move\":\"strength\",\"x\":8,\"y\":1,\"to_x\":8,\"to_y\":5}");
            checks.check(result.is_error && holds(result.text, "no pushes"), who + result.text);

            game.enter(ELEVATOR_NAME, Tile{1, 1});
            result = play.run("elevator", "{\"floor\":\"9F\"}");
            checks.check(result.is_error && holds(result.text, "5F"), who + result.text);
            result = play.run("elevator", "{\"floor\":\"3F\"}");
            checks.check(game.map_words() == TOWN_NAME && holds(result.text, "Arrived"), who + result.text);
            result = play.run("elevator", "{\"floor\":\"3F\"}");
            checks.check(result.is_error, who + result.text);

            std::string written;
            const std::shared_ptr<Letters> letters = std::make_shared<Letters>();
            letters->name = "OLD";
            letters->chosen = [&](const std::string& name){ written = name; };
            game.push(letters);
            result = play.run("type_name", "{\"name\":\"Max-Z\"}");
            checks.check(written == "Max-Z", who + "\"" + written + "\" " + result.text);
            result = play.run("type_name", "{\"name\":\"Max\"}");
            checks.check(result.is_error, who + result.text);
            checks.check(play.longest <= Routines::MOST_FRAMES + 600, who + "a tool took " + to_string(play.longest) + " frames");
        }
        return checks.result();
    }
};

}


void add_tests_GoldSilverCrystal(UnitTestDatabase& database){
    database.add<Test_Header>();
    database.add<Test_Data>();
    database.add<Test_Sees>();
    database.add<Test_Map>();
    database.add<Test_WalkTo>();
    database.add<Test_Caves>();
    database.add<Test_WildOnTheWay>();
    database.add<Test_NoCartridge>();
    database.add<Test_Talk>();
    database.add<Test_Title>();
    database.add<Test_Battle>();
    database.add<Test_Things>();
    database.add<Test_FieldMoves>();
}


}
}
}
