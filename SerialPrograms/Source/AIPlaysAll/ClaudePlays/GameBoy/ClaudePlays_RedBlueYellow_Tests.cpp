/*  AIPlaysAll AI Plays: Pokemon Red, Blue and Yellow in an emulator, tests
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
#include "ClaudePlays_RedBlueYellow.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace{

using namespace RedBlueYellow;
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

//  Species by the game's own numbers.
const uint8_t CHARMANDER = 0xb0;
const uint8_t SQUIRTLE = 0xb1;
const uint8_t RATTATA = 0xa5;
const uint8_t PIDGEY = 0x24;


//
//  The small game
//

class SmallGame;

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
    uint8_t number = 0;
    uint8_t tileset = 0;
    std::vector<std::string> rows;
    std::vector<Exit> exits;
    std::vector<Sign> signs;
    struct Someone{
        uint8_t picture = 0;
        Tile at;
        bool walks = false;
        uint8_t extra = 0;          //  An item, or a trainer's class + 200
        int toggle = -1;
        std::vector<std::string> says;
    };
    std::vector<Someone> people;
    std::array<Connection, 4> connections;
    std::vector<std::vector<std::string>> sign_texts;
};

class SmallGame : public PlayConsole{
public:
    MadeUpBus memory;
    const Edition edition;
    const Addresses& at;
    std::vector<SmallMap> maps;
    int frames = 0;
    //  A wild Pokemon after so many steps in the grass; 0: never.
    int steps_to_battle = 0;
    uint8_t wild = RATTATA;
    int wild_level = 3;
    int wild_hp = 14;
    bool caught = false;
    int own_damage = 6;             //  Of a move of the player
    int foe_damage = 3;
    bool learns = false;            //  A new move after the next battle
    std::vector<std::string> presses;
    std::vector<std::shared_ptr<Part>> parts;
    bool boulder_pushed = false;
    bool with_cartridge;

    explicit SmallGame(Edition which, bool cartridge = true);

    int get(int address){ return memory.read8((uint32_t)address); }
    void set(int address, int value){ memory.set8((uint32_t)address, (uint8_t)value); }

    //  --- What the player has
    void add_member(uint8_t species, int level, int hp, int max_hp, const std::vector<std::pair<int, int>>& moves, const std::string& nickname);
    int member_at(int index) const{ return at.wPartyMons + index * 0x2c; }
    int hp_of(int index){ return get(member_at(index) + 1) * 256 + get(member_at(index) + 2); }
    void set_hp(int index, int hp){
        set(member_at(index) + 1, hp / 256);
        set(member_at(index) + 2, hp % 256);
    }
    void give(uint8_t item, int count);
    int count_of(uint8_t item);
    void take(uint8_t item, int count);
    void set_money(int money);
    int money();
    void set_event(Event event){
        const int number = event_number(edition, event);
        set(at.wEventFlags + number / 8, get(at.wEventFlags + number / 8) | 1 << number % 8);
    }

    //  --- The screen
    void put(int x, int y, uint8_t tile){
        if (x >= 0 && x < 20 && y >= 0 && y < 18){
            set(at.wTileMap + y * 20 + x, tile);
        }
    }
    void write(int x, int y, const std::string& text);
    void box(int left, int top, int right, int bottom);
    void push(std::shared_ptr<Part> part, std::function<void()> then = nullptr);
    void say(const std::vector<std::string>& pages, std::function<void()> then = nullptr, bool waits = true);
    void ask(int x, int y, const std::vector<std::string>& entries, std::function<void(int)> answer, const std::string& under = "");
    //  A text whose last page stays while YES or NO is chosen (0: YES).
    void question(const std::vector<std::string>& pages, std::function<void(int)> answer);
    void draw_view();
    void close_all();

    //  --- The maps
    void enter(uint8_t number, Tile place);
    SmallMap& here();
    Tile player(){ return Tile{get(at.wXCoord), get(at.wYCoord)}; }
    void place_person(int number, Tile place);
    char letter(Tile place);
    void change(Tile place, char letter);
    void start_menu();
    void bag_menu(bool in_battle);
    void team_menu(const std::function<bool(int)>& chosen, const std::string& under);
    void forget_menu(int member, int move, std::function<void()> then);

    //  --- Battles
    void begin_battle(uint8_t species, int level, int hp, bool trainer);
    void battle_menu();
    void foe_moves(std::function<void()> then);
    void end_battle();
    void sync_fighter();
    int fighter(){ return get(at.wPlayerMonNumber); }
    int foe_hp(){ return get(at.wEnemyMon + 1) * 256 + get(at.wEnemyMon + 2); }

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
    std::vector<std::string> m_seen_held;
    int m_moving = -1;              //  The direction of the step that is made
    int m_forced = -1;              //  A step that the game makes by itself
    bool m_jumping = false;
    int m_steps = 0;
    //  The blocks of a tileset: the lower left tiles of their four places.
    struct Blocks{
        uint8_t tileset = 0;
        std::vector<std::array<uint8_t, 4>> list;
    };
    std::vector<Blocks> m_blocks;

    uint8_t block_of(uint8_t tileset, const std::array<uint8_t, 4>& tiles);
    static uint8_t tile_of(uint8_t tileset, char letter);
    std::vector<uint8_t> blocks_of(const SmallMap& map);
    void write_cartridge();
    void frame(const std::vector<std::string>& buttons);
    void walk(const std::vector<std::string>& held);
    void redraw();
    //  The arrow of a menu below another one is an empty one.
    void leave_arrows();
    Tile ahead(int direction, int steps = 1){
        const Tile from = player();
        return Tile{
            from.x + (direction == 3 ? steps : direction == 2 ? -steps : 0),
            from.y + (direction == 0 ? steps : direction == 1 ? -steps : 0),
        };
    }
    int facing(){ return get(at.wSpriteStateData1 + 9) / 4; }
    int person_on(Tile place);
    void stepped();
    void press_a();
    bool open(Tile place);
    void field_move(int member, int move);
    void use_item(uint8_t item);
    void toss_item(uint8_t item);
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
        if (!last){
            blink++;
            game.put(18, 16, blink / 16 % 2 == 0 ? 0xee : 0x7f);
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
    int first = 0;                  //  The number of the first entry (moves: 1)
    int width = 6;
    std::vector<std::string> entries;
    int current = 0;
    bool frame = true;
    bool back = true;
    //  What the box at the bottom says meanwhile.
    std::string under;
    //  -1: B. True: the menu goes away.
    std::function<bool(int)> chosen;

    virtual void draw(SmallGame& game) override{
        if (!under.empty()){
            game.box(0, 12, 19, 17);
            game.write(1, 14, under.substr(0, under.find('\n')));
            game.write(1, 16, holds(under, "\n") ? under.substr(under.find('\n') + 1) : "");
        }
        if (frame){
            game.box(x - 1, y - (step == 2 ? 2 : 1) + first * step, x + width + 1, y + (int)entries.size() * step + (first - 1) * step + 1);
        }
        for (size_t c = 0; c < entries.size(); c++){
            game.write(x + 1, y + ((int)c + first) * step, entries[c]);
        }
        game.set(game.at.wTopMenuItemX, x);
        game.set(game.at.wTopMenuItemY, y);
        game.set(game.at.wMaxMenuItem, (int)entries.size() - 1 + first);
        game.set(game.at.hUILayoutFlags, step == 1 ? 2 : 0);
        arrow(game, 0xed);
    }
    void arrow(SmallGame& game, uint8_t tile){
        for (size_t c = 0; c < entries.size(); c++){
            game.put(x, y + ((int)c + first) * step, 0x7f);
        }
        game.put(x, y + (current + first) * step, tile);
        game.set(game.at.wCurrentMenuItem, current + first);
    }
    virtual bool tick(SmallGame& game, const Keys& keys) override{
        const int count = (int)entries.size();
        if (keys.hit("DOWN") || keys.hit("UP")){
            current = (current + (keys.hit("DOWN") ? 1 : count - 1)) % count;
            arrow(game, 0xed);
        }else if (keys.hit("A")){
            arrow(game, 0xec);
            return chosen(current);
        }else if (keys.hit("B") && back){
            return chosen(-1);
        }
        return false;
    }
};

//  A list that scrolls: the bag, a shop, floors.
struct Scrolling : public Part{
    int id = 3;
    uint16_t list = 0;
    int position = 0;
    int offset = 0;
    std::function<bool(int)> chosen;    //  -1: B or CANCEL

    int count(SmallGame& game) const{ return game.get(list); }
    virtual void draw(SmallGame& game) override{
        game.box(4, 2, 19, 12);
        position = std::min(position, count(game));
        offset = std::clamp(offset, std::max(0, position - 2), position);
        for (int c = 0; c < 4 && offset + c <= count(game); c++){
            const int entry = offset + c;
            const uint8_t item = (uint8_t)game.get(list + 1 + (id == 3 ? 2 * entry : entry));
            game.write(6, 4 + 2 * c, entry == count(game) ? "CANCEL" : item_name_in_game(item));
        }
        game.set(game.at.wTopMenuItemX, 5);
        game.set(game.at.wTopMenuItemY, 4);
        game.set(game.at.wMaxMenuItem, 2);
        game.set(game.at.hUILayoutFlags, 0);
        game.set(game.at.wListMenuID, id);
        game.set(game.at.wListScrollOffset, offset);
        game.set(game.at.wCurrentMenuItem, position - offset);
        game.set(game.at.wListPointer, list & 0xff);
        game.set(game.at.wListPointer + 1, list >> 8);
        game.put(5, 4 + 2 * (position - offset), 0xed);
    }
    virtual bool tick(SmallGame& game, const Keys& keys) override{
        if (keys.hit("DOWN") && position < count(game)){
            position++;
            draw(game);
        }else if (keys.hit("UP") && position > 0){
            position--;
            draw(game);
        }else if (keys.hit("A")){
            game.put(5, 4 + 2 * (position - offset), 0xec);
            return chosen(position == count(game) ? -1 : position);
        }else if (keys.hit("B")){
            return chosen(-1);
        }
        return false;
    }
};

struct Quantity : public Part{
    int most = 99;
    int value = 1;
    std::function<void(int)> chosen;    //  0: B

    virtual void draw(SmallGame& game) override{
        game.box(15, 9, 19, 11);
        game.put(16, 10, 0xf1);
        game.write(17, 10, (value < 10 ? "0" : "") + to_string(value));
        game.set(game.at.wItemQuantity, value);
        game.set(game.at.wMaxItemQuantity, most);
    }
    virtual bool tick(SmallGame& game, const Keys& keys) override{
        if (keys.hit("UP") || keys.hit("DOWN")){
            value += keys.hit("UP") ? 1 : -1;
            value = value > most ? 1 : value < 1 ? most : value;
            draw(game);
        }else if (keys.hit("A") || keys.hit("B")){
            const int answer = keys.hit("A") ? value : 0;
            then = [this, answer]{ chosen(answer); };
            return true;
        }
        return false;
    }
};

//  FIGHT and PKMN above ITEM and RUN; in the Safari Zone other words.
struct BattleMenu : public Part{
    int current = 0;                //  0 and 1: the left column
    std::function<void(int)> chosen;

    virtual void draw(SmallGame& game) override{
        game.box(0, 12, 19, 17);
        const bool safari = game.get(game.at.wBattleType) == 2;
        if (!safari){
            game.box(8, 12, 19, 17);
            game.write(10, 14, "FIGHT");
            game.write(10, 16, "ITEM");
            game.put(16, 14, 0xe1);
            game.put(17, 14, 0xe2);
            game.write(16, 16, "RUN");
        }else{
            game.write(2, 14, "BALL");
            game.write(2, 16, "THROW ROCK");
            game.write(14, 14, "BAIT");
            game.write(14, 16, "RUN");
        }
        const int x = safari ? (current < 2 ? 1 : 13) : (current < 2 ? 9 : 15);
        game.set(game.at.wTopMenuItemX, x);
        game.set(game.at.wTopMenuItemY, 14);
        game.set(game.at.wMaxMenuItem, 1);
        game.set(game.at.wCurrentMenuItem, current % 2);
        game.set(game.at.hUILayoutFlags, 0);
        game.put(x, 14 + 2 * (current % 2), 0xed);
    }
    virtual bool tick(SmallGame& game, const Keys& keys) override{
        const int before = current;
        if (keys.hit("DOWN") || keys.hit("UP")){
            current = keys.hit("DOWN") ? (current | 1) : (current & ~1);
        }else if (keys.hit("RIGHT")){
            current |= 2;
        }else if (keys.hit("LEFT")){
            current &= ~2;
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

struct Letters : public Part{
    int row = 1;
    int column = 1;
    bool capitals = true;
    std::string name;
    std::function<void(const std::string&)> chosen;

    char letter(int x, int y) const{
        const int number = (y - 1) * 9 + (x - 1) / 2;
        if (number < 26){
            return (char)((capitals ? 'A' : 'a') + number);
        }
        const std::string others = " x():;[]PM-?!mf/.,";
        return number - 26 < (int)others.size() ? others[(size_t)(number - 26)] : ' ';
    }
    virtual void draw(SmallGame& game) override{
        for (int y = 0; y < 18; y++){
            game.write(0, y, std::string(20, ' '));
        }
        game.write(0, 1, "YOUR NAME?");
        game.write(10, 2, name);
        game.box(0, 4, 19, 14);
        for (int y = 1; y <= 5; y++){
            for (int x = 1; x <= 17; x += 2){
                game.write(x + 1, 3 + 2 * y, std::string(1, letter(x, y)));
            }
        }
        game.write(2, 15, capitals ? "lower case" : "UPPER CASE");
        game.set(game.at.wTopMenuItemX, column);
        game.set(game.at.wTopMenuItemY, 3);
        game.set(game.at.wCurrentMenuItem, row);
        game.put(column, 3 + 2 * row, 0xed);
    }
    virtual bool tick(SmallGame& game, const Keys& keys) override{
        if (keys.pressed.empty()){
            return false;
        }
        row += (keys.hit("DOWN") ? 1 : 0) - (keys.hit("UP") ? 1 : 0);
        row = row < 1 ? 6 : row > 6 ? 1 : row;
        column += (keys.hit("RIGHT") ? 2 : 0) - (keys.hit("LEFT") ? 2 : 0);
        column = column < 1 ? 17 : column > 17 ? 1 : column;
        capitals = keys.hit("SELECT") ? !capitals : capitals;
        if (keys.hit("B") && !name.empty()){
            name.pop_back();
        }
        if (keys.hit("A") && name.size() < 7){
            name += letter(column, row);
        }
        if (keys.hit("START")){
            then = [this]{ chosen(name); };
            return true;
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
        for (int y = 0; y < 18; y++){
            game.write(0, y, std::string(20, ' '));
        }
        game.write(0, 0, "To");
        game.write(3, 0, towns[current]);
        game.put(19, 0, 0xee);
    }
    virtual bool tick(SmallGame& game, const Keys& keys) override{
        if (busy > 0){
            busy--;
            return false;
        }
        if (keys.hit("UP")){
            current = (current + 1) % towns.size();
            busy = 15;
            draw(game);
        }else if (keys.hit("A") || keys.hit("B")){
            const int answer = keys.hit("A") ? (int)current : -1;
            then = [this, answer]{ chosen(answer); };
            return true;
        }
        return false;
    }
};


SmallGame::SmallGame(Edition which, bool cartridge)
    : edition(which)
    , at(addresses(which))
    , with_cartridge(cartridge)
{
    const uint8_t nurse = 0x29;
    const uint8_t clerk = 0x26;
    const uint8_t ball = edition == Edition::YELLOW ? 0x47 : 0x3d;
    const uint8_t boulder = edition == Edition::YELLOW ? 0x49 : 0x3f;

    //  A town with a Pokemon Center (P) and a mart (M), a ledge, a sign, and a
    //  route north of it with grass, a tree and a locked place behind.
    SmallMap town;
    town.number = Maps::VIRIDIAN_CITY;
    town.tileset = 0;
    town.rows = {
        "#####..#############",
        "#..................#",
        "#..####......####..#",
        "#..#D##......#D##..#",
        "#..................#",
        "#..................#",
        "#..S....#..........#",
        "#.......#..........#",
        "#vvvvvvv#..........#",
        "#..................#",
        "#..................#",
        "#..................#",
        "#####..#############",
        "####################",
    };
    town.exits = {Exit{Tile{4, 3}, 0x29, 0}, Exit{Tile{14, 3}, 0x2a, 0}};
    town.signs = {Sign{Tile{3, 6}, 1}};
    town.sign_texts = {{"VIRIDIAN CITY\nThe green town", "It has a mart."}};
    town.people = {
        {0x04, Tile{12, 7}, false, 0, -1, {"Hello there!\nHow are you?", "Good bye."}},
        {0x04, Tile{16, 10}, true, 0, -1, {"I walk."}},
    };
    town.connections[0] = Connection{true, 0x0d, -4, 11};
    maps.push_back(town);

    SmallMap route;
    route.number = 0x0d;
    route.tileset = 0;
    route.rows = {
        "##############",
        "#.....i......#",
        "#............#",
        "######C#######",
        "#............#",
        "#\"\"\"\"\"\"\"\"\"\"..#",
        "#\"\"\"\"\"\"\"\"\"\"..#",
        "#............#",
        "#...~~~~.....#",
        "#...~~~~.....#",
        "#............#",
        "#..##....#####",
    };
    route.people = {{ball, Tile{6, 1}, false, Items::POTION, 5, {}}};
    route.connections[1] = Connection{true, Maps::VIRIDIAN_CITY, 4, 0};
    maps.push_back(route);

    SmallMap center;
    center.number = 0x29;
    center.tileset = Tilesets::POKECENTER;
    center.rows = {
        "##############",
        "###.######.#.#",
        "#=====#......#",
        "#............#",
        "#............#",
        "#............#",
        "#............#",
        "#............#",
    };
    center.exits = {Exit{Tile{3, 7}, Maps::LAST_MAP, 0}, Exit{Tile{4, 7}, Maps::LAST_MAP, 0}};
    center.people = {{nurse, Tile{3, 1}, false, 0, -1, {}}};
    maps.push_back(center);

    SmallMap mart;
    mart.number = 0x2a;
    mart.tileset = Tilesets::MART;
    mart.rows = {
        "########",
        "########",
        "#......#",
        "##=....#",
        "#.=....#",
        "#.=....#",
        "##=....#",
        "#......#",
    };
    mart.exits = {Exit{Tile{3, 7}, Maps::LAST_MAP, 1}, Exit{Tile{4, 7}, Maps::LAST_MAP, 1}};
    mart.people = {{clerk, Tile{1, 5}, false, 0, -1, {}}};
    maps.push_back(mart);

    //  A cave with a boulder and an elevator, which nothing leads to.
    SmallMap cave;
    cave.number = Maps::VICTORY_ROAD_1F;
    cave.tileset = 17;
    cave.rows = {
        "############",
        "#..........#",
        "#..........#",
        "#....#.....#",
        "#..........#",
        "#..........#",
        "#..........#",
        "############",
    };
    cave.people = {{boulder, Tile{4, 4}, false, 0, -1, {}}};
    maps.push_back(cave);

    SmallMap elevator;
    elevator.number = Maps::SILPH_CO_ELEVATOR;
    elevator.tileset = 18;
    elevator.rows = {
        "####",
        "#..#",
        "#..#",
        "#..#",
    };
    elevator.exits = {Exit{Tile{1, 3}, 0x2a, 0}, Exit{Tile{2, 3}, 0x2a, 0}};
    elevator.signs = {Sign{Tile{2, 0}, 1}};
    maps.push_back(elevator);

    write_cartridge();

    set(at.wPlayerName, 0x80);
    set(at.wPlayerName + 1, 0x50);
    set(at.wLastMap, 0);
    set(at.wBagItems, 0xff);
    set(at.wMapPalOffset, 0);
    set_money(3000);
    add_member(CHARMANDER, 8, 24, 24, {{10, 35}, {52, 25}}, "CHARMANDER");
    enter(Maps::VIRIDIAN_CITY, Tile{10, 5});
}

void SmallGame::add_member(uint8_t species, int level, int hp, int max_hp, const std::vector<std::pair<int, int>>& moves, const std::string& nickname){
    const int index = get(at.wPartyCount);
    const int base = member_at(index);
    set(at.wPartyCount, index + 1);
    set(at.wPartySpecies + index, species);
    set(at.wPartySpecies + index + 1, 0xff);
    set(base, species);
    set_hp(index, hp);
    set(base + 0x21, level);
    set(base + 0x22, max_hp / 256);
    set(base + 0x23, max_hp % 256);
    for (int c = 0; c < 4; c++){
        set(base + 0x24 + 2 * c, 0);
        set(base + 0x25 + 2 * c, 15 + c);
    }
    for (size_t c = 0; c < moves.size(); c++){
        set(base + 8 + (int)c, moves[c].first);
        set(base + 0x1d + (int)c, moves[c].second);
    }
    for (int c = 0; c < 11; c++){
        set(at.wPartyMonNicks + 11 * index + c, c < (int)nickname.size() ? letter_code(nickname[(size_t)c]) : 0x50);
    }
}
void SmallGame::give(uint8_t item, int count){
    const int places = get(at.wNumBagItems);
    for (int c = 0; c < places; c++){
        if (get(at.wBagItems + 2 * c) == item){
            set(at.wBagItems + 2 * c + 1, get(at.wBagItems + 2 * c + 1) + count);
            return;
        }
    }
    set(at.wBagItems + 2 * places, item);
    set(at.wBagItems + 2 * places + 1, count);
    set(at.wBagItems + 2 * places + 2, 0xff);
    set(at.wNumBagItems, places + 1);
}
int SmallGame::count_of(uint8_t item){
    for (int c = 0; c < get(at.wNumBagItems); c++){
        if (get(at.wBagItems + 2 * c) == item){
            return get(at.wBagItems + 2 * c + 1);
        }
    }
    return 0;
}
void SmallGame::take(uint8_t item, int count){
    const int places = get(at.wNumBagItems);
    for (int c = 0; c < places; c++){
        if (get(at.wBagItems + 2 * c) != item){
            continue;
        }
        const int left = get(at.wBagItems + 2 * c + 1) - count;
        if (left > 0){
            set(at.wBagItems + 2 * c + 1, left);
            return;
        }
        for (int d = 2 * c; d < 2 * places; d++){
            set(at.wBagItems + d, get(at.wBagItems + d + 2));
        }
        set(at.wNumBagItems, places - 1);
        return;
    }
}
void SmallGame::set_money(int money){
    for (int c = 2; c >= 0; c--){
        set(at.wPlayerMoney + c, money % 10 + money / 10 % 10 * 16);
        money /= 100;
    }
}
int SmallGame::money(){
    int ret = 0;
    for (int c = 0; c < 3; c++){
        ret = ret * 100 + from_bcd((uint8_t)get(at.wPlayerMoney + c));
    }
    return ret;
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
void SmallGame::leave_arrows(){
    for (int c = 0; c < 360; c++){
        if (get(at.wTileMap + c) == 0xed){
            set(at.wTileMap + c, 0xec);
        }
    }
}
void SmallGame::push(std::shared_ptr<Part> part, std::function<void()> then){
    if (then){
        part->then = std::move(then);
    }
    parts.push_back(part);
    leave_arrows();
    if (get(at.wIsInBattle) == 0){
        set(at.hWY, 0);
    }
    part->draw(*this);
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
    const SmallMap& map = here();
    for (int y = 0; y < 9; y++){
        for (int x = 0; x < 10; x++){
            const uint8_t tile = tile_of(map.tileset, letter(Tile{middle.x - 4 + x, middle.y - 4 + y}));
            for (int c = 0; c < 4; c++){
                put(2 * x + c % 2, 2 * y + c / 2, tile);
            }
        }
    }
    set(at.hWY, 0x90);
}


//
//  Its maps and the cartridge
//

uint8_t SmallGame::tile_of(uint8_t tileset, char letter){
    const bool outside = tileset == 0;
    switch (letter){
    case '.': return outside ? 0x39 : tileset == 17 ? 0x20 : tileset == 18 ? 0x14 : 0x11;
    case '"': return 0x52;
    case '~': return 0x14;
    case 'C': return 0x3d;
    case 'D': return 0x1b;
    case 'v': return 0x37;
    case '=': return 0x18;
    case 'i': return 0x39;
    default: return 0x40;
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
                tile_of(map.tileset, map.rows[y][x]), tile_of(map.tileset, map.rows[y][x + 1]),
                tile_of(map.tileset, map.rows[y + 1][x]), tile_of(map.tileset, map.rows[y + 1][x + 1]),
            }));
        }
    }
    return ret;
}
void SmallGame::write_cartridge(){
    const CartridgePlaces& places = cartridge_places(edition);
    memory.set(places.loop, {0xcd, (uint8_t)(places.frame & 0xff), (uint8_t)(places.frame >> 8)});
    memory.set(places.menu_input, {0xaf, 0xea, (uint8_t)(places.shaking & 0xff), (uint8_t)(places.shaking >> 8)});
    const auto set_rom = [&](uint16_t bank, uint16_t address, const std::vector<uint8_t>& bytes){
        if (bank == 0){
            memory.set(address, bytes);
        }else if (with_cartridge){
            memory.set_bank(bank, address, bytes);
        }
    };
    const auto low = [](int value){ return (uint8_t)(value & 0xff); };
    const auto high = [](int value){ return (uint8_t)(value >> 8 & 0xff); };
    //  (The first of its blocks is the border: walls.)
    for (const SmallMap& map : maps){
        block_of(map.tileset, {0x40, 0x40, 0x40, 0x40});
    }
    for (size_t c = 0; c < maps.size(); c++){
        const SmallMap& map = maps[c];
        const uint16_t bank = 0x30;
        const int base = 0x4000 + (int)c * 0x400;
        set_rom(places.header_pointers_bank, (uint16_t)(places.header_pointers + 2 * map.number), {low(base), high(base)});
        set_rom(places.header_banks_bank, (uint16_t)(places.header_banks + map.number), {(uint8_t)bank});
        const std::vector<uint8_t> blocks = blocks_of(map);
        std::vector<uint8_t> header = {
            map.tileset, (uint8_t)(map.rows.size() / 2), (uint8_t)(map.rows[0].size() / 2),
            low(base + 0x100), high(base + 0x100), 0, 0, 0, 0, 0,
        };
        for (size_t side = 0; side < 4; side++){
            const Connection& next = map.connections[side];
            if (!next.there){
                continue;
            }
            header[9] = (uint8_t)(header[9] | 8 >> side);
            const uint8_t along = (uint8_t)(int8_t)next.shift;
            const uint8_t edge = (uint8_t)next.edge;
            const std::vector<uint8_t> bytes = {next.map, 0, 0, 0, 0, 0, 0, side < 2 ? edge : along, side < 2 ? along : edge, 0, 0};
            header.insert(header.end(), bytes.begin(), bytes.end());
        }
        header.push_back(low(base + 0x300));
        header.push_back(high(base + 0x300));
        set_rom(bank, (uint16_t)base, header);
        set_rom(bank, (uint16_t)(base + 0x100), blocks);

        std::vector<uint8_t> things = {0, (uint8_t)map.exits.size()};
        for (const Exit& exit : map.exits){
            const std::vector<uint8_t> one = {(uint8_t)exit.at.y, (uint8_t)exit.at.x, exit.number, exit.map};
            things.insert(things.end(), one.begin(), one.end());
        }
        things.push_back((uint8_t)map.signs.size());
        for (const Sign& sign : map.signs){
            const std::vector<uint8_t> one = {(uint8_t)sign.at.y, (uint8_t)sign.at.x, sign.text};
            things.insert(things.end(), one.begin(), one.end());
        }
        things.push_back((uint8_t)map.people.size());
        const int entry = places.toggles + 3 * 5;
        for (size_t p = 0; p < map.people.size(); p++){
            const SmallMap::Someone& person = map.people[p];
            const std::vector<uint8_t> one = {
                person.picture, (uint8_t)(person.at.y + 4), (uint8_t)(person.at.x + 4), (uint8_t)(person.walks ? 0xfe : 0xff), 0,
                (uint8_t)((p + 1) | (person.extra != 0 ? 0x80 : 0)),
            };
            things.insert(things.end(), one.begin(), one.end());
            if (person.extra != 0){
                things.push_back(person.extra);
            }
            if (person.toggle >= 0){
                set_rom(places.toggles_bank, (uint16_t)(places.toggle_pointers + 2 * map.number), {low(entry), high(entry)});
                set_rom(places.toggles_bank, (uint16_t)entry, {map.number, (uint8_t)(p + 1), 1, 0xff});
            }
        }
        set_rom(bank, (uint16_t)(base + 0x300), things);
    }
    //  A tree that is gone.
    for (const SmallMap& map : maps){
        SmallMap changed = map;
        for (std::string& row : changed.rows){
            std::replace(row.begin(), row.end(), 'C', '.');
        }
        blocks_of(changed);
    }
    for (const Blocks& blocks : m_blocks){
        const uint16_t bank = (uint16_t)(0x20 + blocks.tileset);
        set_rom(places.tilesets_bank, (uint16_t)(places.tilesets + 12 * blocks.tileset), {(uint8_t)bank, 0x00, 0x50});
        std::vector<uint8_t> shapes;
        for (const std::array<uint8_t, 4>& tiles : blocks.list){
            for (int c = 0; c < 16; c++){
                shapes.push_back(tiles[(size_t)(c / 8 * 2 + c % 4 / 2)]);
            }
        }
        set_rom(bank, 0x5000, shapes);
    }
}

SmallMap& SmallGame::here(){
    for (SmallMap& map : maps){
        if (map.number == get(at.wCurMap)){
            return map;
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
void SmallGame::place_person(int number, Tile place){
    set(at.wSpriteStateData2 + 16 * number + 4, place.y + 4);
    set(at.wSpriteStateData2 + 16 * number + 5, place.x + 4);
}
void SmallGame::enter(uint8_t number, Tile place){
    const uint8_t before = (uint8_t)get(at.wCurMap);
    const bool new_map = before != number;
    if (new_map && here().tileset == 0){
        set(at.wLastMap, before);
    }
    set(at.wCurMap, number);
    const SmallMap& map = here();
    set(at.wXCoord, place.x);
    set(at.wYCoord, place.y);
    const int width = (int)map.rows[0].size() / 2;
    const int height = (int)map.rows.size() / 2;
    set(at.wCurMapWidth, width);
    set(at.wCurMapHeight, height);
    set(at.wCurMapTileset, map.tileset);
    set(at.wTilesetBank, 0x20 + map.tileset);
    set(at.wTilesetBlocksPtr, 0x00);
    set(at.wTilesetBlocksPtr + 1, 0x50);
    const std::vector<uint8_t> blocks = blocks_of(map);
    for (int c = 0; c < (width + 6) * (height + 6); c++){
        set(at.wOverworldMap + c, 0);
    }
    for (int y = 0; y < height; y++){
        for (int x = 0; x < width; x++){
            set(at.wOverworldMap + (y + 3) * (width + 6) + x + 3, blocks[(size_t)(y * width + x)]);
        }
    }
    const uint16_t sides[4] = {at.wNorthConnectedMap, at.wSouthConnectedMap, at.wWestConnectedMap, at.wEastConnectedMap};
    set(at.wCurMapConnections, 0);
    for (size_t c = 0; c < 4; c++){
        const Connection& side = map.connections[c];
        set(sides[c], side.there ? side.map : 0xff);
        set(sides[c] + (c < 2 ? 7 : 8), side.edge);
        set(sides[c] + (c < 2 ? 8 : 7), (uint8_t)(int8_t)side.shift);
        set(at.wCurMapConnections, get(at.wCurMapConnections) | (side.there ? 8 >> c : 0));
    }
    set(at.wNumberOfWarps, (int)map.exits.size());
    for (size_t c = 0; c < map.exits.size(); c++){
        memory.set((uint32_t)(at.wWarpEntries + 4 * c), {(uint8_t)map.exits[c].at.y, (uint8_t)map.exits[c].at.x, map.exits[c].number, map.exits[c].map});
    }
    set(at.wNumSigns, (int)map.signs.size());
    for (size_t c = 0; c < map.signs.size(); c++){
        memory.set((uint32_t)(at.wSignCoords + 2 * c), {(uint8_t)map.signs[c].at.y, (uint8_t)map.signs[c].at.x});
        set((int)(at.wSignTextIDs + c), map.signs[c].text);
    }
    set(at.wNumSprites, (int)map.people.size());
    set(at.wToggleableObjectList, 0xff);
    int toggles = 0;
    for (size_t c = 0; c < map.people.size(); c++){
        const SmallMap::Someone& person = map.people[c];
        const int one = (int)c + 1;
        set(at.wSpriteStateData1 + 16 * one, person.picture);
        if (new_map || get(at.wSpriteStateData2 + 16 * one + 4) == 0){
            place_person(one, person.at);
        }
        set(at.wSpriteStateData2 + 16 * one + 6, person.walks ? 0xfe : 0xff);
        set(at.wMapSpriteExtraData + 2 * (int)c, person.extra);
        set(at.wMapSpriteExtraData + 2 * (int)c + 1, 0);
        if (person.toggle >= 0){
            set(at.wToggleableObjectList + 2 * toggles, one);
            set(at.wToggleableObjectList + 2 * toggles + 1, person.toggle);
            set(at.wToggleableObjectList + 2 * toggles + 2, 0xff);
            toggles++;
        }
    }
    if (new_map){
        set(at.wStatusFlags1, get(at.wStatusFlags1) & 0xfe);
        boulder_pushed = false;
    }
    if (parts.empty()){
        draw_view();
    }
}


//
//  Its frames
//

void SmallGame::redraw(){
    if (get(at.wIsInBattle) != 0){
        for (int y = 0; y < 18; y++){
            write(0, y, std::string(20, ' '));
        }
    }else{
        draw_view();
        set(at.hWY, parts.empty() ? 0x90 : 0);
    }
    for (const std::shared_ptr<Part>& part : parts){
        leave_arrows();
        part->draw(*this);
    }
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
    if (frames % 90 == 0 && get(at.wCurMap) == Maps::VIRIDIAN_CITY && person_on(Tile{16, 9}) == 0 && person_on(Tile{16, 10}) == 2){
        if (player() != Tile{16, 9}){
            place_person(2, Tile{16, 9});
        }
    }else if (frames % 90 == 0 && get(at.wCurMap) == Maps::VIRIDIAN_CITY && person_on(Tile{16, 9}) == 2 && player() != Tile{16, 10}){
        place_person(2, Tile{16, 10});
    }
    if (parts.empty()){
        if (get(at.wIsInBattle) == 0 && frames % 2 == 0){
            walk(buttons);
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
    for (size_t c = 0; c < map.people.size(); c++){
        const int one = (int)c + 1;
        const int toggle = map.people[c].toggle;
        if (toggle >= 0 && (get(at.wToggleableObjectFlags + toggle / 8) >> toggle % 8 & 1) != 0){
            continue;
        }
        if (get(at.wSpriteStateData2 + 16 * one + 4) == place.y + 4 && get(at.wSpriteStateData2 + 16 * one + 5) == place.x + 4){
            return one;
        }
    }
    return 0;
}
bool SmallGame::open(Tile place){
    const char what = letter(place);
    if (person_on(place) != 0){
        return false;
    }
    return what == '.' || what == '"' || what == 'D' || what == 'i' || (what == '~' && get(at.wWalkBikeSurfState) == 2);
}

//  One round of the loop on the map, two frames.
void SmallGame::walk(const std::vector<std::string>& held){
    Keys keys;
    keys.held = held;
    for (const std::string& button : held){
        if (std::find(m_seen_held.begin(), m_seen_held.end(), button) == m_seen_held.end()){
            keys.pressed.push_back(button);
        }
    }
    m_seen_held = held;

    if (m_moving >= 0){
        const int left = get(at.wWalkCounter) - 1;
        set(at.wWalkCounter, left);
        if (left > 0){
            return;
        }
        const int direction = m_moving;
        const Tile to = ahead(direction);
        const SmallMap& map = here();
        m_moving = -1;
        if (to.y < 0 || to.y >= (int)map.rows.size()){
            const Connection& side = map.connections[to.y < 0 ? 0 : 1];
            enter(side.map, Tile{to.x + side.shift, side.edge});
        }else{
            set(at.wXCoord, to.x);
            set(at.wYCoord, to.y);
            draw_view();
        }
        if (m_jumping){
            m_jumping = false;
            m_moving = direction;
            set(at.wWalkCounter, 8);
            return;
        }
        set(at.wMovementFlags, 0);
        if (m_forced >= 0){
            m_forced = -1;
            set(at.wSimulatedJoypadStatesIndex, 0);
            return;
        }
        stepped();
        return;
    }
    if (m_forced >= 0){
        set(at.wSpriteStateData1 + 9, m_forced * 4);
        m_moving = m_forced;
        set(at.wWalkCounter, 8);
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
            set(at.wSpriteStateData1 + 9, direction * 4);
            return;
        }
        const Tile to = ahead(direction);
        const SmallMap& map = here();
        const bool edge = to.y < 0 || to.x < 0 || to.y >= (int)map.rows.size() || to.x >= (int)map.rows[0].size();
        if (edge){
            for (const Exit& exit : map.exits){
                if (exit.at == player()){
                    const uint8_t leads = exit.map == Maps::LAST_MAP ? (uint8_t)get(at.wLastMap) : exit.map;
                    for (const SmallMap& other : maps){
                        if (other.number == leads){
                            const Tile out = other.exits[exit.number].at;
                            enter(leads, out);
                            if (letter(out) == 'D'){
                                m_forced = 0;
                                set(at.wSimulatedJoypadStatesIndex, 1);
                            }
                            return;
                        }
                    }
                }
            }
            if ((direction == 1 && map.connections[0].there) || (direction == 0 && map.connections[1].there)){
                m_moving = direction;
                set(at.wWalkCounter, 8);
            }
            return;
        }
        const int person = person_on(to);
        if (person != 0 && is_boulder(edition, map.people[(size_t)(person - 1)].picture) && (get(at.wStatusFlags1) & 1) != 0){
            if (!boulder_pushed){
                boulder_pushed = true;
            }else if (open(ahead(direction, 2))){
                place_person(person, ahead(direction, 2));
                boulder_pushed = false;
            }
            return;
        }
        if (letter(to) == 'v' && direction == 0){
            m_jumping = true;
            set(at.wMovementFlags, 0x40);
        }else if (!open(to)){
            return;
        }
        if (get(at.wWalkBikeSurfState) == 2 && letter(to) != '~'){
            set(at.wWalkBikeSurfState, 0);
        }
        m_moving = direction;
        set(at.wWalkCounter, 8);
        return;
    }
}
void SmallGame::stepped(){
    const SmallMap& map = here();
    const Tile now = player();
    if (letter(now) == 'D'){
        for (const Exit& exit : map.exits){
            if (exit.at == now){
                for (const SmallMap& other : maps){
                    if (other.number == exit.map){
                        enter(exit.map, other.exits[exit.number].at);
                        return;
                    }
                }
            }
        }
    }
    if (letter(now) == '"' && steps_to_battle > 0 && ++m_steps >= steps_to_battle){
        m_steps = 0;
        begin_battle(wild, wild_level, wild_hp, false);
    }
}

void SmallGame::press_a(){
    const int direction = facing();
    Tile to = ahead(direction);
    if (letter(to) == '='){
        to = ahead(direction, 2);
    }
    const SmallMap& map = here();
    for (size_t c = 0; c < map.signs.size(); c++){
        if (map.signs[c].at != to){
            continue;
        }
        if (map.number != Maps::SILPH_CO_ELEVATOR){
            say(map.sign_texts[c]);
            return;
        }
        //  Its floors: 1F, 5F and 11F.
        memory.set(at.wItemList, {3, 0x56, 0x5a, 0x60, 0xff});
        const std::shared_ptr<Scrolling> floors = std::make_shared<Scrolling>();
        floors->id = 4;
        floors->list = at.wItemList;
        floors->chosen = [this](int chosen){
            if (chosen == 1){
                set(at.wWarpEntries + 3, Maps::VIRIDIAN_CITY);
                set(at.wWarpEntries + 7, Maps::VIRIDIAN_CITY);
                for (Exit& exit : here().exits){
                    exit.map = Maps::VIRIDIAN_CITY;
                }
            }
            return true;
        };
        push(floors);
        return;
    }
    const int number = person_on(to);
    if (number == 0){
        return;
    }
    const SmallMap::Someone& person = map.people[(size_t)(number - 1)];
    if (person.extra != 0){
        if (get(at.wNumBagItems) >= 20 && count_of(person.extra) == 0){
            say({"No more room for\nitems!"});
            return;
        }
        give(person.extra, 1);
        set(at.wToggleableObjectFlags + person.toggle / 8, get(at.wToggleableObjectFlags + person.toggle / 8) | 1 << person.toggle % 8);
        say({"RED found\n" + item_name_in_game(person.extra) + "!"});
        return;
    }
    if (map.tileset == Tilesets::POKECENTER){
        say({"Welcome to our\nPOKeMON CENTER!", "We heal your\nPOKeMON.", "Shall we heal your\nPOKeMON?"}, [this]{
            ask(12, 8, {"HEAL", "CANCEL"}, [this](int answer){
                if (answer != 0){
                    say({"We hope to see\nyou again!"});
                    return;
                }
                say({"OK. We'll need\nyour POKeMON."}, [this]{
                    for (int c = 0; c < get(at.wPartyCount); c++){
                        set_hp(c, get(member_at(c) + 0x23));
                        set(member_at(c) + 4, 0);
                    }
                    say({"Thank you!\nThey are fit!", "We hope to see\nyou again!"});
                }, false);
            }, "Shall we heal your\nPOKeMON?");
        }, false);
        return;
    }
    if (map.tileset == Tilesets::MART){
        say({"Hi there!\nMay I help you?"}, [this]{
            const std::shared_ptr<Column> trade = std::make_shared<Column>();
            trade->x = 1;
            trade->y = 2;
            trade->entries = {"BUY", "SELL", "QUIT"};
            trade->chosen = [this](int chosen){
                if (chosen < 0 || chosen == 2){
                    return true;
                }
                const bool buys = chosen == 0;
                memory.set(at.wItemList, {4, Items::POKE_BALL, Items::POTION, Items::ANTIDOTE, 0x0f, 0xff});
                const std::shared_ptr<Scrolling> list = std::make_shared<Scrolling>();
                list->id = buys ? 2 : 3;
                list->list = buys ? at.wItemList : at.wNumBagItems;
                list->chosen = [this, buys](int entry){
                    if (entry < 0){
                        return true;
                    }
                    const uint8_t item = (uint8_t)(buys ? get(at.wItemList + 1 + entry) : get(at.wBagItems + 2 * entry));
                    const std::shared_ptr<Quantity> amount = std::make_shared<Quantity>();
                    amount->most = buys ? 99 : count_of(item);
                    amount->chosen = [this, buys, item](int count){
                        if (count == 0){
                            return;
                        }
                        question({item_name_in_game(item) + "?\nThat will be 200."}, [this, buys, item, count](int answer){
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
                            say({"Here you are!\nThank you!"});
                        });
                    };
                    push(amount);
                    return false;
                };
                push(list);
                return false;
            };
            push(trade);
        }, false);
        return;
    }
    if (!person.says.empty()){
        say(person.says);
    }
}

void SmallGame::team_menu(const std::function<bool(int)>& chosen, const std::string& under){
    const std::shared_ptr<Column> team = std::make_shared<Column>();
    team->x = 0;
    team->y = 1;
    team->frame = false;
    team->under = under;
    for (int c = 0; c < get(at.wPartyCount); c++){
        team->entries.push_back("  " + name_text(memory.read(at.wPartyMonNicks + 11 * c, 11), 0, 11));
    }
    team->chosen = chosen;
    for (int y = 0; y < 18; y++){
        write(0, y, std::string(20, ' '));
    }
    push(team);
}
void SmallGame::start_menu(){
    const std::shared_ptr<Column> start = std::make_shared<Column>();
    start->x = 11;
    start->y = 2;
    start->width = 7;
    start->entries = {"POKeDEX", "POKeMON", "ITEM", "A", "SAVE", "OPTION", "EXIT"};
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
                    const int move = get(member_at(member) + 8 + c);
                    for (const std::pair<int, const char*>& one : std::vector<std::pair<int, const char*>>{{15, "CUT"}, {19, "FLY"}, {57, "SURF"}, {70, "STRENGTH"}}){
                        if (one.first == move){
                            entries.push_back(one.second);
                            moves.push_back(move);
                        }
                    }
                }
                entries.insert(entries.end(), {"STATS", "SWITCH", "CANCEL"});
                ask(9, 16 - 2 * ((int)entries.size() - 1), entries, [this, member, moves](int entry){
                    if (entry >= 0 && entry < (int)moves.size()){
                        field_move(member, moves[(size_t)entry]);
                    }
                });
                return false;
            }, "Choose a POKeMON.");
            return false;
        case 2:
            bag_menu(false);
            return false;
        case 4:
            question({"Would you like to\nSAVE the game?"}, [this](int answer){
                if (answer == 0){
                    say({"A saved\nthe game!"}, [this]{ close_all(); });
                }
            });
            return false;
        default:
            return chosen < 0 || chosen == 6;
        }
    };
    push(start);
}
void SmallGame::field_move(int member, int move){
    const std::string name = name_text(memory.read(at.wPartyMonNicks + 11 * member, 11), 0, 11);
    const Tile to = ahead(facing());
    if (move == 15){
        if (letter(to) != 'C'){
            say({"There isn't\nanything to CUT!"});
            return;
        }
        parts.clear();
        say({name + " hacked\naway with CUT!"}, [this, to]{ change(to, '.'); });
    }else if (move == 57){
        if (letter(to) != '~'){
            say({"No SURFing on\n" + name + " here!"});
            return;
        }
        parts.clear();
        say({"A got on\n" + name + "!"}, [this]{
            set(at.wWalkBikeSurfState, 2);
            m_forced = facing();
            set(at.wSimulatedJoypadStatesIndex, 1);
        });
    }else if (move == 70){
        parts.clear();
        set(at.wStatusFlags1, get(at.wStatusFlags1) | 1);
        say({name + " used\nSTRENGTH.", name + " can\nmove boulders."});
    }else if (move == 19){
        const std::shared_ptr<FlyMap> map = std::make_shared<FlyMap>();
        map->towns = {"PALLET TOWN", "PEWTER CITY", "VIRIDIAN CITY"};
        map->chosen = [this](int town){
            if (town == 2){
                parts.clear();
                set(at.wCurMap, 0xff);
                enter(Maps::VIRIDIAN_CITY, Tile{4, 4});
            }
        };
        push(map);
    }
}

void SmallGame::bag_menu(bool in_battle){
    const std::shared_ptr<Scrolling> bag = std::make_shared<Scrolling>();
    bag->list = at.wNumBagItems;
    Scrolling* const list = bag.get();
    bag->chosen = [this, in_battle, list](int entry){
        if (entry < 0){
            if (in_battle){
                list->then = [this]{ battle_menu(); };
            }
            return true;
        }
        const uint8_t item = (uint8_t)get(at.wBagItems + 2 * entry);
        if (in_battle){
            list->then = [this, item]{ throw_ball(item); };
            return true;
        }
        ask(14, 11, {"USE", "TOSS"}, [this, item](int answer){
            if (answer == 0){
                use_item(item);
            }else if (answer == 1){
                toss_item(item);
            }
        });
        return false;
    };
    push(bag);
}
void SmallGame::toss_item(uint8_t item){
    if (is_key_item(item)){
        say({"That's too impor-\ntant to toss!"});
        return;
    }
    const std::shared_ptr<Quantity> amount = std::make_shared<Quantity>();
    amount->most = count_of(item);
    amount->chosen = [this, item](int count){
        if (count > 0){
            question({"Is it OK to toss\n" + item_name_in_game(item) + "?"}, [this, item, count](int answer){
                if (answer == 0){
                    take(item, count);
                    say({"Threw away\n" + item_name_in_game(item) + "."});
                }
            });
        }
    };
    push(amount);
}
void SmallGame::use_item(uint8_t item){
    if (is_machine(item)){
        const int move = machine_move(item);
        const std::string name = BattleBrain::move_by_number(BattleBrain::Generation::RED_BLUE_YELLOW, move).name;
        question({"Booted up a TM!", "It contained\n" + name + "!", "Teach " + name + "\nto a POKeMON?"}, [this, item, move, name](int answer){
            if (answer != 0){
                return;
            }
            team_menu([this, item, move, name](int member){
                if (member < 0){
                    return true;
                }
                const std::shared_ptr<Part> team = parts.back();
                for (int c = 0; c < 4; c++){
                    if (get(member_at(member) + 8 + c) == 0){
                        set(member_at(member) + 8 + c, move);
                        set(member_at(member) + 0x1d + c, 20);
                        team->then = [this, item, name]{
                            if (item >= Items::TM01){
                                take(item, 1);
                            }
                            say({"It learned\n" + name + "!"});
                        };
                        return true;
                    }
                }
                team->then = [this, item, member, move]{
                    forget_menu(member, move, [this, item]{
                        if (item >= Items::TM01){
                            take(item, 1);
                        }
                    });
                };
                return true;
            }, "Use TM on which\nPOKeMON?");
        });
        return;
    }
    if (item != Items::POTION){
        say({"OAK: This isn't the\ntime to use that!"});
        return;
    }
    team_menu([this, item](int member){
        if (member < 0){
            return true;
        }
        const std::shared_ptr<Part> team = parts.back();
        const int most = get(member_at(member) + 0x23);
        if (hp_of(member) == most){
            team->then = [this]{ say({"It won't have any\neffect."}); };
            return true;
        }
        set_hp(member, std::min(most, hp_of(member) + 20));
        take(item, 1);
        team->then = [this]{ say({"It recovered\nby 20!"}); };
        return true;
    }, "Use item on which\nPOKeMON?");
}
void SmallGame::forget_menu(int member, int move, std::function<void()> then){
    const std::string name = BattleBrain::move_by_number(BattleBrain::Generation::RED_BLUE_YELLOW, move).name;
    question(
        {"It is trying to\nlearn " + name + "!", "But it can't learn\nmore than 4 moves!", "Delete an older\nmove to make room?"},
        [this, member, move, name, then](int answer){
            if (answer != 0){
                question({"Abandon learning\n" + name + "?"}, [this, member, move, name, then](int abandon){
                    if (abandon == 0){
                        say({"It did not learn\n" + name + "!"}, then);
                    }else{
                        forget_menu(member, move, then);
                    }
                });
                return;
            }
            const std::shared_ptr<Column> moves = std::make_shared<Column>();
            moves->x = 5;
            moves->y = 8;
            moves->step = 1;
            moves->width = 13;
            moves->under = "Which move should\nbe forgotten?";
            for (int c = 0; c < 4; c++){
                moves->entries.push_back(BattleBrain::move_by_number(BattleBrain::Generation::RED_BLUE_YELLOW, get(member_at(member) + 8 + c)).name);
            }
            Column* const plain = moves.get();
            moves->chosen = [this, plain, member, move, name, then](int entry){
                if (entry < 0){
                    return false;
                }
                set(member_at(member) + 8 + entry, move);
                set(member_at(member) + 0x1d + entry, 15);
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
    for (int c = 0; c < 12; c++){
        set(to + c, get(from + c));
    }
    set(to + 0x0e, get(from + 0x21));
    for (int c = 0; c < 10; c++){
        set(to + 0x0f + c, get(from + 0x22 + c));
    }
    for (int c = 0; c < 4; c++){
        set(to + 0x19 + c, get(from + 0x1d + c));
    }
    for (int c = 0; c < 11; c++){
        set(at.wBattleMonNick + c, get(at.wPartyMonNicks + 11 * fighter() + c));
    }
}
void SmallGame::begin_battle(uint8_t species, int level, int hp, bool trainer){
    set(at.wIsInBattle, trainer ? 2 : 1);
    set(at.wBattleType, 0);
    for (int c = 0; c < 6; c++){
        set(at.wPlayerMonStatMods + c, 7);
        set(at.wEnemyMonStatMods + c, 7);
    }
    memory.set(at.wEnemyMon, std::vector<uint8_t>(0x1d, 0));
    set(at.wEnemyMon, species);
    set(at.wEnemyMon + 2, hp);
    set(at.wEnemyMon + 7, 255);
    set(at.wEnemyMon + 8, 33);
    set(at.wEnemyMon + 0x0e, level);
    set(at.wEnemyMon + 0x10, hp);
    for (int c = 0; c < 4; c++){
        set(at.wEnemyMon + 0x12 + 2 * c, 10);
    }
    set(at.wEnemyMon + 0x19, 35);
    int first = 0;
    while (first + 1 < get(at.wPartyCount) && hp_of(first) == 0){
        first++;
    }
    set(at.wPlayerMonNumber, first);
    sync_fighter();
    redraw();
    say({"Wild RATTATA\nappeared!", "Go! " + name_text(memory.read(at.wBattleMonNick, 11), 0, 11) + "!"}, [this]{ battle_menu(); }, false);
}
void SmallGame::battle_menu(){
    const std::shared_ptr<BattleMenu> menu = std::make_shared<BattleMenu>();
    menu->chosen = [this](int entry){
        if (get(at.wBattleType) == 2){
            if (entry == 0){
                set(at.wNumSafariBalls, get(at.wNumSafariBalls) - 1);
                throw_ball(0);
            }else{
                say({"Got away safely!", ""}, [this]{ end_battle(); });
            }
            return;
        }
        switch (entry){
        case 0:{
            const std::shared_ptr<Column> moves = std::make_shared<Column>();
            moves->x = 5;
            moves->y = 12;
            moves->step = 1;
            moves->first = 1;
            moves->width = 13;
            for (int c = 0; c < 4; c++){
                const int move = get(at.wBattleMon + 8 + c);
                if (move != 0){
                    moves->entries.push_back(BattleBrain::move_by_number(BattleBrain::Generation::RED_BLUE_YELLOW, move).name);
                }
            }
            Column* const plain = moves.get();
            moves->chosen = [this, plain](int move){
                if (move < 0){
                    plain->then = [this]{ battle_menu(); };
                    return true;
                }
                const int pp = member_at(fighter()) + 0x1d + move;
                set(pp, get(pp) - 1);
                set(at.wBattleMon + 0x19 + move, get(pp));
                const std::string name = plain->entries[(size_t)move];
                plain->then = [this, name]{
                    say({"CHARMANDER\nused " + name + "!"}, [this]{
                        const int hp = std::max(0, foe_hp() - own_damage);
                        set(at.wEnemyMon + 2, hp);
                        if (hp > 0){
                            foe_moves([this]{ battle_menu(); });
                            return;
                        }
                        say({"Enemy RATTATA\nfainted!", "It gained\n20 EXP. Points!", ""}, [this]{
                            if (learns){
                                learns = false;
                                forget_menu(fighter(), 163, [this]{ end_battle(); });
                            }else{
                                end_battle();
                            }
                        });
                    }, false);
                };
                return true;
            };
            push(moves);
            break;
        }
        case 1:
            bag_menu(true);
            break;
        case 2:
            team_menu([this](int member){
                const std::shared_ptr<Part> team = parts.back();
                if (member < 0){
                    team->then = [this]{ battle_menu(); };
                    return true;
                }
                ask(12, 12, {"SWITCH", "STATS", "CANCEL"}, [this, member](int answer){
                    if (answer == 0){
                        parts.clear();
                        set(at.wPlayerMonNumber, member);
                        sync_fighter();
                        say({"Go! SQUIRTLE!"}, [this]{ foe_moves([this]{ battle_menu(); }); }, false);
                    }
                });
                return false;
            }, "Bring out which\nPOKeMON?");
            break;
        default:
            if (get(at.wIsInBattle) == 2){
                say({"No! There's no\nrunning from a", "trainer battle!"}, [this]{ battle_menu(); });
            }else{
                say({"Got away safely!", ""}, [this]{ end_battle(); });
            }
            break;
        }
    };
    push(menu);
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
            say({"CHARMANDER\nfainted!", "A is out of\nuseable POKeMON!", "A blacked\nout!", ""}, [this]{
                for (int c = 0; c < get(at.wPartyCount); c++){
                    set_hp(c, get(member_at(c) + 0x23));
                }
                enter(0x29, Tile{3, 4});
                end_battle();
            });
            return;
        }
        question({"CHARMANDER\nfainted!", "Use next POKeMON?"}, [this](int answer){
            if (answer != 0){
                end_battle();
                return;
            }
            team_menu([this](int member){
                if (member < 0 || hp_of(member) == 0){
                    return false;
                }
                parts.back()->then = [this, member]{
                    set(at.wPlayerMonNumber, member);
                    sync_fighter();
                    say({"Go! SQUIRTLE!"}, [this]{ battle_menu(); }, false);
                };
                return true;
            }, "Bring out which\nPOKeMON?");
        });
    }, false);
}
void SmallGame::throw_ball(uint8_t item){
    if (item == Items::POTION){
        team_menu([this](int member){
            const std::shared_ptr<Part> team = parts.back();
            if (member >= 0){
                set_hp(member, std::min(get(member_at(member) + 0x23), hp_of(member) + 20));
                take(Items::POTION, 1);
                sync_fighter();
            }
            team->then = [this]{ foe_moves([this]{ battle_menu(); }); };
            return true;
        }, "Use item on which\nPOKeMON?");
        return;
    }
    if (item != 0){
        take(item, 1);
    }
    say({"A used\nPOKe BALL!"}, [this]{
        caught = true;
        question({"All right!\nRATTATA was", "caught!", "Do you want to\ngive a nickname?"}, [this](int answer){
            if (answer == 0){
                const std::shared_ptr<Letters> letters = std::make_shared<Letters>();
                letters->chosen = [this](const std::string&){ end_battle(); };
                push(letters);
                return;
            }
            add_member((uint8_t)get(at.wEnemyMon), get(at.wEnemyMon + 0x0e), foe_hp(), get(at.wEnemyMon + 0x10), {{33, 35}}, "RATTATA");
            end_battle();
        });
    }, false);
}
void SmallGame::end_battle(){
    set(at.wIsInBattle, 0);
    close_all();
}


CartridgeHeader header_of(Edition edition){
    CartridgeHeader header;
    header.game_boy = true;
    header.title = edition == Edition::RED ? "POKEMON RED" : edition == Edition::BLUE ? "POKEMON BLUE" : "POKEMON YELLOW";
    header.destination = 1;
    return header;
}
//  The game with the program's expert for it.
struct Play{
    SmallGame game;
    std::unique_ptr<GameExpert> expert;

    explicit Play(Edition edition, bool cartridge = true)
        : game(edition, cartridge)
        , expert(make_red_blue_yellow_expert(game.memory, header_of(edition)))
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
const Edition EDITIONS[] = {Edition::RED, Edition::BLUE, Edition::YELLOW};
std::string edition_word(Edition edition){
    return edition == Edition::RED ? "Red: " : edition == Edition::BLUE ? "Blue: " : "Yellow: ";
}


class Test_Header : public UnitTest{
public:
    Test_Header() : UnitTest("ClaudePlays::RedBlueYellow - which cartridges"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : EDITIONS){
            SmallGame game(edition);
            CartridgeHeader header = header_of(edition);
            const std::unique_ptr<GameExpert> expert = make_red_blue_yellow_expert(game.memory, header);
            checks.check(expert != nullptr, edition_word(edition) + "not known");
            if (!expert){
                continue;
            }
            checks.check(expert->instructions().size() < 6500, "the instructions are too long: " + to_string(expert->instructions().size()));
            checks.check(expert->tools().size() == 13, "tools: " + to_string(expert->tools().size()));
            header.destination = 0;
            checks.check(make_red_blue_yellow_expert(game.memory, header) == nullptr, "a Japanese edition");
            header = header_of(edition);
            game.set(cartridge_places(edition).loop + 1, 0x12);
            checks.check(make_red_blue_yellow_expert(game.memory, header) == nullptr, "another language");
            header.title = "POKEMON_GLDAAUE";
            checks.check(make_red_blue_yellow_expert(game.memory, header) == nullptr, "Pokemon Gold");
        }
        return checks.result();
    }
};

class Test_Data : public UnitTest{
public:
    Test_Data() : UnitTest("ClaudePlays::RedBlueYellow - names, letters and the story"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        checks.check(map_name(0x01) == "Viridian City", map_name(0x01));
        checks.check(dex_number(CHARMANDER) == 4 && dex_number(PIDGEY) == 16 && dex_number(0) == 0, "the numbers of the species");
        checks.check(item_name(Items::HM01) == "HM01 (Cut)" && machine_move(Items::HM01) == 15, item_name(Items::HM01));
        checks.check(is_key_item(Items::BICYCLE) && !is_key_item(Items::POTION), "key items");
        for (const char letter : std::string("ABCxyz0189 ()?!.,/-:")){
            const std::string back = letter_text(letter_code(letter));
            checks.check(back == (letter == ' ' ? std::string() : std::string(1, letter)), std::string("the letter ") + letter);
        }
        checks.check(short_form("POKe BALL") == "pokeball" && short_form("Poke Ball") == "pokeball", "short forms");
        for (const Edition edition : EDITIONS){
            for (const AddressName& one : address_names(edition)){
                checks.check(one.address >= 0xc000 || std::string(one.name) == "wPikachuHappiness", std::string(one.name) + " has no address");
            }
            checks.check(is_item_ball(edition, edition == Edition::YELLOW ? 0x47 : 0x3d), edition_word(edition) + "the item ball");
        }

        StoryState state;
        std::vector<Event> events;
        std::vector<uint8_t> items;
        state.happened = [&](Event event){ return std::find(events.begin(), events.end(), event) != events.end(); };
        state.has_item = [&](uint8_t item){ return std::find(items.begin(), items.end(), item) != items.end(); };
        checks.check(story_step(state) == 0, "a new game");
        events = {Event::GOT_STARTER, Event::BATTLED_RIVAL_IN_OAKS_LAB, Event::GOT_OAKS_PARCEL};
        const size_t parcel = story_step(state);
        checks.check(parcel > 0 && parcel < 6, "with the parcel: " + to_string(parcel));
        state.halls_of_fame = 1;
        state.badges = 0xff;
        for (int c = 0; c <= (int)Event::VIRIDIAN_GYM_OPEN; c++){
            events.push_back((Event)c);
        }
        for (int c = 1; c < 0xff; c++){
            items.push_back((uint8_t)c);
        }
        state.towns = 0xffff;
        state.guards_have_their_drink = true;
        checks.check(story_step(state) == story().size(), "the end of the story: " + to_string(story_step(state)));
        return checks.result();
    }
};

class Test_Sees : public UnitTest{
public:
    Test_Sees() : UnitTest("ClaudePlays::RedBlueYellow - how the game stands"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : EDITIONS){
            Play play(edition);
            SmallGame& game = play.game;
            const std::string who = edition_word(edition);
            std::string sees = play.expert->sees();
            checks.check(holds(sees, "Viridian City (10, 5), facing down, in front: nothing."), who + sees);
            checks.check(holds(sees, "Charmander L8 24/24") && holds(sees, "Next: "), who + sees);
            sees = play.expert->sees();
            checks.check(!holds(sees, "Next: ") && !holds(sees, "New: "), who + "told twice: " + sees);
            game.give(Items::POTION, 2);
            game.set(game.at.wObtainedBadges, 1);
            game.set_money(12345);
            game.enter(Maps::VIRIDIAN_CITY, Tile{3, 7});
            game.set(game.at.wSpriteStateData1 + 9, 4);
            sees = play.expert->sees();
            checks.check(
                holds(sees, "in front: a sign") && holds(sees, "the Boulder Badge") && holds(sees, "+2 POTION") && holds(sees, "money $12345"),
                who + sees
            );
            game.say({"Hello there!\nHow are you?"});
            game.wait(std::chrono::milliseconds(1000));
            sees = play.expert->sees();
            checks.check(holds(sees, "Text: \"Hello there! How are you?\""), who + sees);
            game.close_all();
            game.set(game.at.wCurMapWidth, 0);
            sees = play.expert->sees();
            checks.check(holds(sees, "title screen") && !holds(sees, "Viridian"), who + sees);
            game.enter(Maps::VIRIDIAN_CITY, Tile{10, 5});

            game.maps[0].number = Maps::VERMILION_GYM;
            game.enter(Maps::VERMILION_GYM, Tile{10, 5});
            game.set(game.at.wFirstLockTrashCanIndex, 7);
            sees = play.expert->sees();
            checks.check(holds(sees, "first switch is in the trash can at (5, 9)"), who + sees);
            game.maps[0].number = Maps::VIRIDIAN_CITY;
            game.enter(Maps::VIRIDIAN_CITY, Tile{10, 5});

            game.begin_battle(RATTATA, 3, 14, false);
            game.wait(std::chrono::milliseconds(1000));
            game.mash("B", std::chrono::milliseconds(100));
            game.wait(std::chrono::milliseconds(2000));
            sees = play.expert->sees();
            checks.check(
                holds(sees, "Battle with a wild Pokemon: Rattata L3 14/14 (Normal); yours: Charmander L8 24/24.") && holds(sees, "FIGHT (cursor), ITEM, PKMN, RUN"),
                who + sees
            );
            checks.check(!holds(sees, "Text:"), who + "a text in the battle menu: " + sees);
        }
        return checks.result();
    }

};

class Test_Map : public UnitTest{
public:
    Test_Map() : UnitTest("ClaudePlays::RedBlueYellow - the map and the information"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : EDITIONS){
            Play play(edition);
            const std::string who = edition_word(edition);
            const std::string whole = play.run("map", "{\"whole\":true}").text;
            checks.check(holds(whole, "  0 #####..#############\n"), who + whole);
            checks.check(holds(whole, "  5 #.........@........#\n"), who + whole);
            checks.check(holds(whole, "  8 #vvvvvvv#..........#\n"), who + whole);
            checks.check(holds(whole, "  6 #..S....#..........#\n"), who + whole);
            checks.check(holds(whole, "(4, 3) to Viridian Pokemon Center") && holds(whole, "north Route 2"), who + whole);
            checks.check(holds(whole, "(person 1) (12, 7)") && holds(whole, "(16, 10) walking"), who + whole);
            const std::string around = play.run("map").text;
            checks.check(holds(around, "x 0 to 19, y 0 to 13"), who + around);
            const std::string info = play.run("game_info").text;
            checks.check(holds(info, "Ember (Fire 40, PP 25)") && holds(info, "Badges: none") && holds(info, "0 of 20 places"), who + info);
            checks.check(play.game.frames == 0, who + "looking moved the game on");
            play.game.enter(0x0d, Tile{10, 10});
            const std::string route = play.run("map", "{\"whole\":true}").text;
            checks.check(holds(route, "#.....i......#") && holds(route, "item ball POTION") && holds(route, "######C#######"), who + route);
        }
        return checks.result();
    }
};

class Test_WalkTo : public UnitTest{
public:
    Test_WalkTo() : UnitTest("ClaudePlays::RedBlueYellow - walk_to"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : EDITIONS){
            Play play(edition);
            SmallGame& game = play.game;
            const std::string who = edition_word(edition);
            const auto stands = [&](uint8_t map, Tile place, const std::string& text){
                const Tile now = game.player();
                checks.check(
                    game.get(game.at.wCurMap) == map && now == place,
                    who + "on map " + to_string(game.get(game.at.wCurMap)) + " at " + to_string(now.x) + ", " + to_string(now.y) + ": " + text
                );
            };
            PlayResult result = play.run("walk_to", "{\"x\":2,\"y\":7}");
            stands(Maps::VIRIDIAN_CITY, Tile{2, 7}, result.text);
            //  Over the ledge, down.
            result = play.run("walk_to", "{\"x\":2,\"y\":9}");
            stands(Maps::VIRIDIAN_CITY, Tile{2, 9}, result.text);
            //  Around it again, and past somebody who walks.
            result = play.run("walk_to", "{\"to\":\"(17, 9)\"}");
            stands(Maps::VIRIDIAN_CITY, Tile{17, 9}, result.text);
            //  Into a building and out of it.
            result = play.run("walk_to", "{\"to\":\"Pokemon Center\"}");
            checks.check(game.get(game.at.wCurMap) == 0x29, who + result.text);
            result = play.run("walk_to", "{\"to\":\"outside\"}");
            stands(Maps::VIRIDIAN_CITY, Tile{4, 4}, result.text);
            //  Two maps away, by its name.
            result = play.run("walk_to", "{\"to\":\"Viridian Mart\"}");
            checks.check(game.get(game.at.wCurMap) == 0x2a, who + result.text);
            result = play.run("walk_to", "{\"to\":\"Route 2\"}");
            checks.check(game.get(game.at.wCurMap) == 0x0d && holds(result.text, "Arrived"), who + result.text);
            result = play.run("walk_to", "{\"to\":\"south\"}");
            checks.check(game.get(game.at.wCurMap) == Maps::VIRIDIAN_CITY, who + result.text);
            //  Nobody gets there without CUT.
            play.run("walk_to", "{\"to\":\"north\"}");
            result = play.run("walk_to", "{\"x\":6,\"y\":2}");
            checks.check(result.is_error && holds(result.text, "CUT"), who + result.text);
            //  With it the tree goes on the way.
            game.add_member(SQUIRTLE, 10, 30, 30, {{15, 30}, {57, 15}}, "SQUIRTLE");
            game.set(game.at.wObtainedBadges, 0x12);
            result = play.run("walk_to", "{\"x\":6,\"y\":2}");
            stands(0x0d, Tile{6, 2}, result.text);
            checks.check(game.letter(Tile{6, 3}) == '.', who + "the tree stands");
            result = play.run("walk_to", "{\"x\":2,\"y\":9}");
            stands(0x0d, Tile{2, 9}, result.text);
            //  Water, only where it is needed.
            result = play.run("walk_to", "{\"x\":5,\"y\":9}");
            stands(0x0d, Tile{5, 9}, result.text);
            checks.check(game.get(game.at.wWalkBikeSurfState) == 2, who + "it does not surf");
            result = play.run("walk_to", "{\"x\":9,\"y\":10}");
            stands(0x0d, Tile{9, 10}, result.text);
            checks.check(game.get(game.at.wWalkBikeSurfState) == 0, who + "it still surfs");
            result = play.run("walk_to", "{\"to\":\"Nowhere\"}");
            checks.check(result.is_error, who + result.text);
            result = play.run("walk_to", "{\"to\":\"Pallet Town\"}");
            checks.check(result.is_error, who + result.text);
            checks.check(play.longest <= Routines::MOST_FRAMES + 600, who + "a tool took " + to_string(play.longest) + " frames");
        }
        return checks.result();
    }
};

class Test_WildOnTheWay : public UnitTest{
public:
    Test_WildOnTheWay() : UnitTest("ClaudePlays::RedBlueYellow - a wild Pokemon on the way"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : EDITIONS){
            const std::string who = edition_word(edition);
            for (const char* wild : {"stop", "fight", "run"}){
                Play play(edition);
                SmallGame& game = play.game;
                //  Only the grass leads there.
                game.maps[1].rows[5] = "#\"\"\"\"\"\"\"\"\"\"\"\"#";
                game.maps[1].rows[6] = "#\"\"\"\"\"\"\"\"\"\"\"\"#";
                game.enter(0x0d, Tile{9, 7});
                game.steps_to_battle = 2;
                const PlayResult result = play.run("walk_to", std::string("{\"x\":9,\"y\":4,\"wild\":\"") + wild + "\"}");
                if (std::string(wild) == "stop"){
                    checks.check(game.get(game.at.wIsInBattle) == 1 && holds(result.text, "wild Pokemon"), who + wild + ": " + result.text);
                }else{
                    checks.check(game.get(game.at.wIsInBattle) == 0 && game.player() == Tile{9, 4}, who + wild + ": " + result.text);
                    const bool fought = game.get(game.member_at(0) + 0x1d) + game.get(game.member_at(0) + 0x1e) < 60;
                    checks.check(fought == (std::string(wild) == "fight"), who + wild + ": the wrong thing was done");
                }
            }
        }
        return checks.result();
    }
};

class Test_NoCartridge : public UnitTest{
public:
    Test_NoCartridge() : UnitTest("ClaudePlays::RedBlueYellow - an emulator that gives no banks"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        Play play(Edition::RED, false);
        const std::string map = play.run("map").text;
        checks.check(holds(map, "?") && holds(map, "does not give the program the cartridge"), map);
        PlayResult result = play.run("walk_to", "{\"x\":13,\"y\":8}");
        checks.check(play.game.player() == Tile{13, 8}, result.text);
        result = play.run("walk_to", "{\"to\":\"Pewter City\"}");
        checks.check(result.is_error, result.text);
        return checks.result();
    }
};

class Test_Talk : public UnitTest{
public:
    Test_Talk() : UnitTest("ClaudePlays::RedBlueYellow - talk and choose"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : EDITIONS){
            Play play(edition);
            SmallGame& game = play.game;
            const std::string who = edition_word(edition);
            PlayResult result = play.run("talk", "{\"to\":\"sign\"}");
            checks.check(holds(result.text, "VIRIDIAN CITY The green town It has a mart."), who + result.text);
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
            result = play.run("talk", "{\"x\":5,\"y\":3}");
            checks.check(result.is_error && game.player() == Tile{5, 4} && holds(result.text, "a wall at (5, 3)"), who + result.text);

            //  A question is left to the AI.
            play.run("walk_to", "{\"to\":\"Pokemon Center\"}");
            result = play.run("talk", "{\"to\":\"the nurse\"}");
            checks.check(holds(result.text, "Shall we heal your POKeMON?") && holds(result.text, "HEAL (cursor), CANCEL"), who + result.text);
            result = play.run("choose", "{\"entries\":[\"CANCEL\"]}");
            checks.check(holds(result.text, "We hope to see you again!") && game.parts.empty(), who + result.text);

            result = play.run("choose", "{\"entries\":[\"START\",\"SAVE\",\"YES\"]}");
            checks.check(holds(result.text, "A saved the game!") && game.parts.empty(), who + result.text);
            result = play.run("choose", "{\"entries\":[\"START\",\"TRADE\"]}");
            checks.check(result.is_error && holds(result.text, "not in this menu"), who + result.text);
            result = play.run("choose", "{\"entries\":[\"CLOSE\"]}");
            checks.check(game.parts.empty(), who + result.text);

            //  An item on the ground.
            game.set(game.at.wObtainedBadges, 0x02);
            game.add_member(SQUIRTLE, 10, 30, 30, {{15, 30}}, "SQUIRTLE");
            game.enter(0x0d, Tile{10, 4});
            result = play.run("talk", "{\"to\":\"item ball POTION\"}");
            checks.check(game.count_of(Items::POTION) == 1 && holds(result.text, "found POTION!"), who + result.text);
            result = play.run("talk", "{\"to\":\"item ball POTION\"}");
            checks.check(result.is_error, who + result.text);
        }
        return checks.result();
    }
};

class Test_Title : public UnitTest{
public:
    Test_Title() : UnitTest("ClaudePlays::RedBlueYellow - a saved game goes on"){}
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
        Play play(Edition::RED);
        SmallGame& game = play.game;
        const int width = game.get(game.at.wCurMapWidth);
        game.set(game.at.wCurMapWidth, 0);
        const std::shared_ptr<Saved> saved = std::make_shared<Saved>();
        saved->then = [&, width]{
            if (saved->answer == 1){
                game.set(game.at.wCurMapWidth, width);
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
    Test_Battle() : UnitTest("ClaudePlays::RedBlueYellow - battle"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : EDITIONS){
            const std::string who = edition_word(edition);
            {
                Play play(edition);
                checks.check(play.run("battle", "{\"what\":\"win\"}").is_error, "a battle without a battle");
                play.game.begin_battle(RATTATA, 3, 14, false);
                const PlayResult result = play.run("battle", "{\"what\":\"win\"}");
                checks.check(play.game.get(play.game.at.wIsInBattle) == 0 && holds(result.text, "The battle is over."), who + result.text);
                checks.check(holds(result.text, "Ember (2 times), Scratch") && holds(result.text, "fainted!"), who + result.text);
                checks.check(play.game.hp_of(0) == 24 - 6, who + "HP " + to_string(play.game.hp_of(0)));
            }
            {
                //  The one in front gets weak, faints, and another one goes on.
                Play play(edition);
                SmallGame& game = play.game;
                game.add_member(SQUIRTLE, 10, 30, 30, {{33, 35}}, "SQUIRTLE");
                game.foe_damage = 10;
                game.own_damage = 5;
                game.begin_battle(RATTATA, 3, 25, true);
                PlayResult result = play.run("battle", "{\"what\":\"win\"}");
                checks.check(game.get(game.at.wIsInBattle) == 2 && holds(result.text, "the HP are low"), who + result.text);
                result = play.run("battle", "{\"what\":\"win\"}");
                checks.check(game.get(game.at.wIsInBattle) == 0 && game.fighter() == 1, who + result.text);
                checks.check(holds(result.text, "sent in Squirtle"), who + result.text);
            }
            {
                Play play(edition);
                play.game.begin_battle(RATTATA, 3, 14, false);
                PlayResult result = play.run("battle", "{\"what\":\"run\"}");
                checks.check(play.game.get(play.game.at.wIsInBattle) == 0, who + result.text);
                play.game.begin_battle(RATTATA, 3, 14, true);
                result = play.run("battle", "{\"what\":\"run\"}");
                checks.check(play.game.get(play.game.at.wIsInBattle) == 2 && result.is_error, who + result.text);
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
                game.give(Items::POKE_BALL, 3);
                game.own_damage = 9;
                game.begin_battle(RATTATA, 3, 14, false);
                const PlayResult result = play.run("battle", "{\"what\":\"catch\"}");
                checks.check(game.caught && game.get(game.at.wPartyCount) == 2 && holds(result.text, "was caught"), who + result.text);
                checks.check(game.count_of(Items::POKE_BALL) == 2, who + "the balls");
            }
            {
                //  Items and a switch by the AI's own choice.
                Play play(edition);
                SmallGame& game = play.game;
                game.add_member(SQUIRTLE, 10, 30, 30, {{33, 35}}, "SQUIRTLE");
                game.give(Items::POTION, 1);
                game.set_hp(0, 5);
                game.begin_battle(RATTATA, 3, 14, false);
                PlayResult result = play.run("battle", "{\"what\":\"item\",\"name\":\"potion\"}");
                checks.check(game.hp_of(0) == 24 - 3 && game.count_of(Items::POTION) == 0, who + result.text);
                result = play.run("battle", "{\"what\":\"switch\",\"name\":\"Squirtle\"}");
                checks.check(game.fighter() == 1 && game.hp_of(1) == 27, who + result.text);
                result = play.run("battle", "{\"what\":\"switch\",\"name\":\"Mew\"}");
                checks.check(result.is_error, who + result.text);
            }
            {
                //  A fifth move: the AI decides.
                Play play(edition);
                SmallGame& game = play.game;
                game.set(game.member_at(0) + 10, 45);
                game.set(game.member_at(0) + 11, 43);
                game.learns = true;
                game.begin_battle(RATTATA, 3, 5, false);
                PlayResult result = play.run("battle", "{\"what\":\"win\"}");
                checks.check(holds(result.text, "a question waits") && holds(result.text, "the move that goes"), who + result.text);
                result = play.run("choose", "{\"entries\":[\"YES\",\"LEER\"]}");
                checks.check(game.get(game.member_at(0) + 11) == 163 && game.get(game.at.wIsInBattle) == 0, who + result.text);
            }
            {
                //  Everybody faints.
                Play play(edition);
                SmallGame& game = play.game;
                game.foe_damage = 30;
                game.begin_battle(RATTATA, 3, 14, false);
                const PlayResult result = play.run("battle", "{\"what\":\"win\",\"stop_below\":0}");
                checks.check(holds(result.text, "it was lost") && game.get(game.at.wCurMap) == 0x29, who + result.text);
            }
            {
                Play play(edition);
                SmallGame& game = play.game;
                game.begin_battle(RATTATA, 22, 40, false);
                game.set(game.at.wBattleType, 2);
                game.set(game.at.wNumSafariBalls, 30);
                const PlayResult result = play.run("battle", "{\"what\":\"catch\"}");
                checks.check(game.caught && game.get(game.at.wNumSafariBalls) == 29, who + result.text);
            }
        }
        return checks.result();
    }
};

class Test_Things : public UnitTest{
public:
    Test_Things() : UnitTest("ClaudePlays::RedBlueYellow - items, the shop and the Pokemon Center"){}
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
            play.run("walk_to", "{\"to\":\"Viridian Mart\"}");
            result = play.run("shop", "{\"what\":\"buy\",\"item\":\"potion\",\"count\":4}");
            checks.check(game.count_of(Items::POTION) == 4 && game.money() == 2200 && game.parts.empty(), who + result.text);
            result = play.run("shop", "{\"what\":\"buy\",\"item\":\"antidote\",\"count\":50}");
            checks.check(result.is_error && holds(result.text, "enough money"), who + result.text);
            result = play.run("shop", "{\"what\":\"buy\",\"item\":\"master ball\"}");
            checks.check(result.is_error && holds(result.text, "not in the list"), who + result.text);
            result = play.run("shop", "{\"what\":\"sell\",\"item\":\"potion\",\"count\":2}");
            checks.check(game.count_of(Items::POTION) == 2 && game.money() == 2400, who + result.text);

            game.set_hp(0, 1);
            result = play.run("item", "{\"what\":\"use\",\"item\":\"Potion\",\"on\":\"Charmander\"}");
            checks.check(game.hp_of(0) == 21 && game.count_of(Items::POTION) == 1 && game.parts.empty(), who + result.text);
            result = play.run("item", "{\"what\":\"use\",\"item\":\"Potion\"}");
            checks.check(result.is_error && game.count_of(Items::POTION) == 1 && game.parts.empty(), who + result.text);

            //  A TM for a free place, one for a move that has to go.
            game.give(Items::HM01, 1);
            game.give(0xe4, 1);
            result = play.run("item", "{\"what\":\"teach\",\"item\":\"HM01\",\"on\":\"Charmander\"}");
            checks.check(game.get(game.member_at(0) + 10) == 15 && game.count_of(Items::HM01) == 1 && game.parts.empty(), who + result.text);
            game.set(game.member_at(0) + 11, 45);
            result = play.run("item", "{\"what\":\"teach\",\"item\":\"TM28\",\"on\":\"1\",\"forget\":\"growl\"}");
            checks.check(game.get(game.member_at(0) + 11) == 91 && game.count_of(0xe4) == 0 && game.parts.empty(), who + result.text);
            result = play.run("item", "{\"what\":\"teach\",\"item\":\"HM01\",\"on\":\"1\"}");
            checks.check(result.is_error, who + result.text);

            result = play.run("item", "{\"what\":\"toss\",\"item\":\"HM01\"}");
            checks.check(result.is_error && game.count_of(Items::HM01) == 1, who + result.text);
            game.give(Items::ANTIDOTE, 5);
            game.give(Items::BICYCLE, 1);
            result = play.run("item", "{\"what\":\"toss\",\"item\":\"antidote\",\"count\":2}");
            checks.check(game.count_of(Items::ANTIDOTE) == 3 && game.parts.empty(), who + result.text);
            result = play.run("clean_bag");
            checks.check(game.count_of(Items::ANTIDOTE) == 0 && game.count_of(Items::POTION) == 1, who + result.text);
            result = play.run("clean_bag");
            checks.check(result.is_error && game.get(game.at.wNumBagItems) == 3, who + result.text);
        }
        return checks.result();
    }
};

class Test_FieldMoves : public UnitTest{
public:
    Test_FieldMoves() : UnitTest("ClaudePlays::RedBlueYellow - field_move, elevator and type_name"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const Edition edition : EDITIONS){
            const std::string who = edition_word(edition);
            Play play(edition);
            SmallGame& game = play.game;
            PlayResult result = play.run("field_move", "{\"move\":\"fly\",\"to\":\"Viridian City\"}");
            checks.check(result.is_error && holds(result.text, "Thunder Badge"), who + result.text);
            game.set(game.at.wObtainedBadges, 0xff);
            result = play.run("field_move", "{\"move\":\"fly\",\"to\":\"Viridian City\"}");
            checks.check(result.is_error && holds(result.text, "Nobody"), who + result.text);
            game.add_member(PIDGEY, 20, 40, 40, {{19, 15}, {70, 15}}, "BIRD");
            result = play.run("field_move", "{\"move\":\"fly\",\"to\":\"Viridian City\"}");
            checks.check(game.player() == Tile{4, 4} && game.parts.empty(), who + result.text);
            result = play.run("field_move", "{\"move\":\"fly\",\"to\":\"Fuchsia City\"}");
            checks.check(result.is_error && holds(result.text, "PEWTER CITY") && game.parts.empty(), who + result.text);
            result = play.run("field_move", "{\"move\":\"cut\"}");
            checks.check(result.is_error, who + result.text);

            //  A boulder at (4, 4), wanted at (8, 2): first to the side, then up.
            game.enter(Maps::VICTORY_ROAD_1F, Tile{6, 6});
            result = play.run("field_move", "{\"move\":\"strength\",\"x\":4,\"y\":4,\"to_x\":8,\"to_y\":2}");
            const Tile boulder{game.get(game.at.wSpriteStateData2 + 16 + 5) - 4, game.get(game.at.wSpriteStateData2 + 16 + 4) - 4};
            checks.check(boulder == Tile{8, 2}, who + result.text);
            play.run("walk_to", "{\"x\":8,\"y\":3}");
            result = play.run("field_move", "{\"move\":\"strength\",\"direction\":\"up\"}");
            checks.check(game.get(game.at.wSpriteStateData2 + 16 + 4) - 4 == 1, who + result.text);
            result = play.run("field_move", "{\"move\":\"strength\",\"x\":8,\"y\":1,\"to_x\":8,\"to_y\":5}");
            checks.check(result.is_error && holds(result.text, "no pushes"), who + result.text);

            game.enter(Maps::SILPH_CO_ELEVATOR, Tile{1, 2});
            result = play.run("elevator", "{\"floor\":\"9F\"}");
            checks.check(result.is_error && holds(result.text, "11F"), who + result.text);
            result = play.run("elevator", "{\"floor\":\"5F\"}");
            checks.check(game.get(game.at.wCurMap) == Maps::VIRIDIAN_CITY && holds(result.text, "Arrived"), who + result.text);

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


void add_tests_RedBlueYellow(UnitTestDatabase& database){
    database.add<Test_Header>();
    database.add<Test_Data>();
    database.add<Test_Sees>();
    database.add<Test_Map>();
    database.add<Test_WalkTo>();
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
