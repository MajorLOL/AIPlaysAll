/*  AIPlaysAll AI Plays: Metroid II in an emulator, tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  No game is needed: a small imitation of the game with a planet made up
 *  here, whose numbers are where the game and its cartridge keep them. It is
 *  written on its own, not with the code it tests.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "../ClaudePlays_AnyGame.h"
#include "ClaudePlays_Metroid2.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace{

using namespace Metroid2;

struct Checks{
    std::string failures;

    void check(bool good, const std::string& what){
        if (!good && failures.size() < 3000){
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
PlayCall call_of(const std::string& name, const std::string& input = "{}"){
    PlayCall call;
    call.name = name;
    call.input = input;
    return call;
}
CartridgeHeader metroid_header(){
    CartridgeHeader header;
    header.game_boy = true;
    header.title = "METROID2";
    header.destination = 1;
    return header;
}

//  The blocks of the made-up planet, as they are drawn here.
const std::string BLOCKS = ".#sb~=^";
const uint8_t TILES[7] = {0x80, 0x10, 0x20, 0x21, 0x81, 0x22, 0x82};

const uint8_t PIPE_BUG = 0x17;
const uint8_t ALPHA = 0xa4;


class SmallMetroid : public PlayConsole{
public:
    MadeUpBus memory;
    int frames = 0;
    int hits_taken = 0;
    int missile_hits = 0;

    SmallMetroid(){
        //  Tables of the cartridge.
        std::vector<uint8_t> tiles;
        for (const uint8_t tile : TILES){
            tiles.insert(tiles.end(), 4, tile);
        }
        tiles.resize(0x200, 0x10);
        std::vector<uint8_t> properties(0x100, 0);
        properties[0x20] = 0x20;
        properties[0x21] = 0x40;
        properties[0x22] = 0x02;
        properties[0x81] = 0x10;
        properties[0x82] = 0x08;
        memory.set(0xda00, tiles);
        memory.set(0xdc00, properties);
        memory.set8(0xd056, 0x60);
        std::vector<uint8_t> pointers;
        for (int number = 0; number < 8; number++){
            pointers.push_back(0x00);
            pointers.push_back(0x50);
        }
        memory.set_bank(8, 0x5000, properties);
        memory.set_bank(8, 0x7eea, pointers);
        for (int number = 0; number < 8; number++){
            pointers[(size_t)number * 2 + 1] = 0x52;
        }
        memory.set_bank(8, 0x5200, tiles);
        memory.set_bank(8, 0x7f1a, pointers);
        memory.set_bank(8, 0x7efa, std::vector<uint8_t>(32, 0x60));
        for (int bank = 9; bank < 16; bank++){
            m_things[bank].assign(0x200, 0);
            for (size_t screen = 0; screen < 256; screen++){
                m_things[bank][screen * 2] = 0xff;
                m_things[bank][screen * 2 + 1] = 0x5f;
            }
            memory.set_bank(3, (uint16_t)(0x42e0 + (bank - 9) * 0x200), m_things[bank]);
        }
        memory.set_bank(3, 0x5fff, {0xff});
        memory.set(0xc500, std::vector<uint8_t>(0x80, 0xff));
        memory.set(0xc900, std::vector<uint8_t>(0x1c0, 0xff));
        for (int slot = 0; slot < 16; slot++){
            memory.set8((uint32_t)(0xc600 + slot * 0x20), 0xff);
        }
        set(0xff9b, 4);
        set(0xd051, 0x99);
        set(0xd053, 0x30);
        set(0xd081, 0x30);
        set(0xd089, 0x47);
        set(0xd09a, 0x39);
        set(0xd02b, 1);
    }
    int get(int address){ return memory.read8((uint32_t)address); }
    void set(int address, int value){ memory.set8((uint32_t)address, (uint8_t)value); }

    //  A row of screens from "screen" on: 16 lines, each 16 letters a screen.
    //  "shut": the sides of all of them at once (bits as in the game), the
    //  sides between them are open.
    void draw(int bank, int screen, const std::vector<std::string>& lines, int door){
        const int count = (int)lines[0].size() / 16;
        for (int one = 0; one < count; one++){
            std::vector<uint8_t> blocks;
            for (const std::string& line : lines){
                for (int column = 0; column < 16; column++){
                    const char ch = line[(size_t)(one * 16 + column)];
                    blocks.push_back((uint8_t)BLOCKS.find(ch));
                    m_blocks[{bank, screen / 16 * 16 + (int)(blocks.size() - 1) / 16, (screen % 16 + one) * 16 + column}] = ch;
                }
            }
            const uint16_t address = (uint16_t)(0x5000 + (screen + one) * 0x100 % 0x3000);
            memory.set_bank((uint16_t)bank, address, blocks);
            const int at = screen + one;
            memory.set_bank((uint16_t)bank, (uint16_t)(0x4000 + at * 2), {(uint8_t)(address & 0xff), (uint8_t)(address >> 8)});
            const uint8_t shut = (uint8_t)(0x0c | (one == 0 ? 2 : 0) | (one == count - 1 ? 1 : 0));
            memory.set_bank((uint16_t)bank, (uint16_t)(0x4200 + at), {shut});
            m_shut[{bank, at}] = shut;
            memory.set_bank((uint16_t)bank, (uint16_t)(0x4300 + at * 2), {(uint8_t)door, 0x08});
        }
    }
    void door(int number, const std::vector<uint8_t>& script){
        const uint16_t address = (uint16_t)(0x6000 + number * 0x40);
        memory.set_bank(5, (uint16_t)(0x42e5 + number * 2), {(uint8_t)(address & 0xff), (uint8_t)(address >> 8)});
        memory.set_bank(5, address, script);
        m_scripts[number] = script;
    }
    void list_thing(int bank, int number, int kind, int column, int row){
        const int screen = row / 16 * 16 + column / 16;
        const uint16_t address = (uint16_t)(0x6000 + m_lists * 0x10);
        m_lists++;
        memory.set_bank(3, address, {
            (uint8_t)number, (uint8_t)kind, (uint8_t)(column % 16 * 16 + 8), (uint8_t)(row % 16 * 16 + 8), 0xff
        });
        m_things[bank][(size_t)screen * 2] = (uint8_t)(address & 0xff);
        m_things[bank][(size_t)screen * 2 + 1] = (uint8_t)(address >> 8);
        memory.set_bank(3, (uint16_t)(0x42e0 + (bank - 9) * 0x200), m_things[bank]);
    }
    void place(int bank, int column, int row){
        set(0xd058, bank);
        x = column * 16;
        y = row * 16 + 16 - 28;
        write();
    }
    void creature(int slot, int kind, int column, int row, int health){
        enemies[slot] = Enemy{kind, column * 16 + 8, row * 16 + 8, health};
        write();
    }

    struct Enemy{
        int kind = 0;
        int x = 0;
        int y = 0;
        int health = 0;
    };
    std::map<int, Enemy> enemies;
    int x = 0;
    int y = 0;
    bool enemies_move = false;

    void write(){
        set(0xffc0, y & 0xff);
        set(0xffc1, y >> 8);
        set(0xffc2, x & 0xff);
        set(0xffc3, x >> 8);
        const int camera_x = std::clamp(x + 8, x / 256 * 256 + 80, x / 256 * 256 + 176);
        const int camera_y = std::clamp(y + 10, y / 256 * 256 + 72, y / 256 * 256 + 192);
        set(0xffc8, camera_y & 0xff);
        set(0xffc9, camera_y >> 8);
        set(0xffca, camera_x & 0xff);
        set(0xffcb, camera_x >> 8);
        for (int slot = 0; slot < 16; slot++){
            const int start = 0xc600 + slot * 0x20;
            const auto one = enemies.find(slot);
            const int from_left = one == enemies.end() ? 999 : one->second.x - camera_x + 80 + 8;
            const int from_top = one == enemies.end() ? 999 : one->second.y - camera_y + 72 + 16;
            if (from_left < 0 || from_left > 200 || from_top < 0 || from_top > 176){
                set(start, one == enemies.end() ? 0xff : 1);
                continue;
            }
            set(start, 0);
            set(start + 1, from_top);
            set(start + 2, from_left);
            set(start + 3, one->second.kind);
            set(start + 0x0c, one->second.health);
        }
    }

    void frame(const PadInput& input){
        frames++;
        const auto held = [&](const char* button){
            return std::find(input.buttons.begin(), input.buttons.end(), button) != input.buttons.end();
        };
        const char* const NAMES[8] = {"RIGHT", "LEFT", "UP", "DOWN", "A", "B", "SELECT", "START"};
        int now = 0;
        for (int bit = 0; bit < 8; bit++){
            now |= held(NAMES[bit]) ? 1 << bit : 0;
        }
        const int pressed = now & ~m_before;
        m_before = now;
        if (m_door_frames > 0){
            if (--m_door_frames == 0){
                set(0xd00e, 0);
            }
            return;
        }
        if ((pressed & 0x40) != 0){
            set(0xd04d, get(0xd04d) == 8 ? 0 : 8);
        }
        if ((pressed & 0x20) != 0){
            shoot(now);
        }
        const int pose = get(0xd020);
        const int side = (now & 1) != 0 ? 1 : (now & 2) != 0 ? -1 : 0;
        switch (pose){
        case 0: case 3: case 4: case 5:
            if (free(x, y + 1, pose)){
                set(0xd020, pose == 5 ? 8 : 7);
                m_fall = 0;
                break;
            }
            if ((pressed & 8) != 0 && pose != 5){
                set(0xd020, pose == 4 ? 5 : 4);
                break;
            }
            if ((pressed & 4) != 0 && pose >= 4 && free(x, y, pose == 5 ? 4 : 0)){
                set(0xd020, pose == 5 ? 4 : 0);
                break;
            }
            if ((pressed & 0x10) != 0 && pose < 4){
                set(0xd020, 9);
                m_start = 0;
                m_spins = side != 0;
                break;
            }
            if (side != 0 && pose != 4){
                if ((get(0xd02b) != 0) != (side > 0)){
                    set(0xd02b, side > 0 ? 1 : 0);
                    break;
                }
                set(0xd020, pose == 5 ? 5 : 3);
                step(side, pose == 5 ? 2 : 1 + frames % 2, pose);
            }else if (pose == 3){
                set(0xd020, 0);
            }
            break;
        case 9:
            if (++m_start > 3){
                set(0xd020, m_spins ? 2 : 1);
                m_arc = 0x31;
            }
            break;
        case 1: case 2:{
            int down = 0;
            if (m_arc < 0x40){
                if ((now & 0x10) != 0){
                    down = -2;
                }else{
                    m_arc = 0x56;
                }
            }
            if (m_arc >= 0x40){
                const int at = m_arc - 0x40;
                down = at < 4 ? -2 : at < 24 ? -1 + (at % 5 == 4 ? 1 : 0) : at < 32 ? 0 : at < 42 ? 1 : at < 64 ? 2 : 3;
            }
            m_arc++;
            vertical(down, pose);
            if (side != 0){
                set(0xd02b, side > 0 ? 1 : 0);
                step(side, 1, pose);
            }
            break;
        }
        case 7: case 8:
            m_fall++;
            vertical(m_fall < 14 ? 1 : m_fall < 24 ? 2 : 3, pose);
            if (side != 0){
                step(side, 1, pose);
            }
            break;
        default:
            break;
        }
        doors(side, now);
        creatures();
        write();
    }

    virtual const PadLayout& layout() const override{ return game_boy_layout(); }
    virtual void hold(const PadInput& input, std::chrono::milliseconds duration) override{
        const int count = (int)std::llround((double)duration.count() / 16.7427);
        for (int one = 0; one < count; one++){
            frame(input);
        }
    }
    virtual void mash(const std::string& button, std::chrono::milliseconds duration) override{
        PadInput input;
        input.buttons = {button};
        hold(input, duration);
    }
    virtual void wait(std::chrono::milliseconds duration) override{ hold(PadInput(), duration); }
    virtual bool screen(const std::function<void(const ImageViewRGB32&)>& use) override{
        ImageRGB32 picture(160, 144);
        use(picture);
        return true;
    }
    virtual std::string read_text(const ImageViewRGB32&) override{ return ""; }
    virtual void settle() override{}
    virtual GameBus* bus() override{ return &memory; }
    virtual bool stand_still() override{ return true; }

    int column() const{ return (x + 8) / 16; }
    int row() const{ return (y + 27) / 16; }

private:
    struct Cell{
        int bank;
        int row;
        int column;
        bool operator<(const Cell& other) const{
            return bank != other.bank ? bank < other.bank : row != other.row ? row < other.row : column < other.column;
        }
    };
    std::map<Cell, char> m_blocks;
    std::map<std::pair<int, int>, int> m_shut;
    std::map<int, std::vector<uint8_t>> m_scripts;
    std::map<int, std::vector<uint8_t>> m_things;
    int m_lists = 0;
    int m_before = 0;
    int m_door_frames = 0;
    int m_start = 0;
    bool m_spins = false;
    int m_arc = 0;
    int m_fall = 0;
    int m_safe = 0;

    bool wall(int px, int py){
        const auto one = m_blocks.find(Cell{get(0xd058), py >> 4, px >> 4});
        return one == m_blocks.end() ? false : one->second == '#' || one->second == 's' || one->second == 'b';
    }
    static int height(int pose){ return pose == 5 || pose == 8 ? 12 : pose == 4 ? 26 : pose == 1 || pose == 2 ? 24 : 28; }
    bool free(int px, int py, int pose){
        const int feet = py + 28;
        for (int point = feet - height(pose); point < feet; point += 6){
            if (wall(px + 4, point) || wall(px + 12, point)){
                return false;
            }
        }
        return !wall(px + 4, feet - 1) && !wall(px + 12, feet - 1);
    }
    void step(int side, int pixels, int pose){
        if (free(x + side * pixels, y, pose)){
            x += side * pixels;
        }
    }
    void vertical(int down, int pose){
        for (int one = 0; one < std::abs(down); one++){
            //  Down: only what is under her feet counts.
            const bool goes = down > 0 ? !wall(x + 4, y + 28) && !wall(x + 12, y + 28) : free(x, y - 1, pose);
            if (!goes){
                if (down > 0){
                    set(0xd020, pose == 8 ? 5 : 0);
                }else{
                    set(0xd020, 7);
                    m_fall = 0;
                }
                return;
            }
            y += down > 0 ? 1 : -1;
        }
    }
    void shoot(int now){
        const int pose = get(0xd020);
        if (pose == 5){
            //  A bomb breaks what is next to it.
            for (int dy = -1; dy <= 1; dy++){
                for (int dx = -1; dx <= 1; dx++){
                    const auto one = m_blocks.find(Cell{get(0xd058), row() + dy, column() + dx});
                    if (one != m_blocks.end() && one->second == 'b' && (get(0xd045) & 1) != 0){
                        one->second = '.';
                    }
                }
            }
            return;
        }
        const bool missile = get(0xd04d) == 8;
        if (missile){
            const int left = get(0xd053);
            if (left == 0){
                return;
            }
            set(0xd053, (left & 15) == 0 ? left - 7 : left - 1);
        }
        const bool up = (now & 4) != 0;
        const int side = get(0xd02b) != 0 ? 1 : -1;
        int px = x + 8;
        int py = y + (pose == 4 ? 17 : pose == 1 || pose == 2 ? 15 : 7);
        for (int far_away = 0; far_away < 40; far_away++){
            px += up ? 0 : side * 4;
            py -= up ? 4 : 0;
            for (auto& one : enemies){
                if (std::abs(one.second.x - px) < 9 && std::abs(one.second.y - py) < 9){
                    if (one.second.kind != ALPHA || missile){
                        missile_hits += missile ? 1 : 0;
                        if (--one.second.health <= 0){
                            if (one.second.kind == ALPHA){
                                set(0xd089, 0x46);
                                set(0xd09a, 0x38);
                            }
                            enemies.erase(one.first);
                        }
                    }
                    return;
                }
            }
            if (wall(px, py)){
                auto& block = m_blocks[Cell{get(0xd058), py >> 4, px >> 4}];
                block = block == 's' ? '.' : block;
                return;
            }
        }
    }
    void doors(int side, int now){
        const int bank = get(0xd058);
        const int number = (y + 10) / 256 * 16 + (x + 8) / 256;
        const int shut = m_shut[{bank, number}];
        const int in_x = (x + 8) % 256;
        const int going = side > 0 && in_x >= 252 ? 0 : side < 0 && in_x < 4 ? 1 : (now & 0) != 0 ? 2 : (y + 20) % 256 > 250 ? 3 : -1;
        if (going < 0 || (shut & (1 << going)) == 0){
            return;
        }
        const int low = memory.read_bank((uint16_t)bank, (uint16_t)(0x4300 + number * 2), 1)[0];
        const std::vector<uint8_t>& script = m_scripts[low];
        for (size_t at = 0; at + 1 < script.size(); at++){
            if ((script[at] >> 4) == 4){
                set(0xd058, script[at] & 15);
                x = script[at + 1] % 16 * 256 + (going == 0 ? 8 : going == 1 ? 232 : x % 256);
                y = script[at + 1] / 16 * 256 + (going == 3 ? 4 : y % 256);
                set(0xd00e, 1 << going);
                m_door_frames = 60;
                enemies.clear();
                return;
            }
        }
    }
    void creatures(){
        m_safe = std::max(0, m_safe - 1);
        for (auto& one : enemies){
            if (enemies_move && frames % 2 == 0){
                one.second.x += one.second.x < x + 8 ? 1 : -1;
                one.second.y += one.second.y < y + 10 ? (frames % 4 == 0 ? 1 : 0) : (frames % 4 == 0 ? -1 : 0);
            }
            if (std::abs(one.second.x - x - 8) < 12 && std::abs(one.second.y - y - 12) < 18 && m_safe == 0){
                m_safe = 60;
                hits_taken++;
                const int energy = get(0xd051) - 0x10;
                set(0xd051, std::max(0, energy));
            }
        }
    }
};


//  Two screens with what a way can have, a door, and two more screens.
void build_planet(SmallMetroid& game){
    game.draw(0x0f, 0x00, {
        "################################",
        "################################",
        "#..............................#",
        "#..............................#",
        "#..............................#",
        "#..............................#",
        "#..............................#",
        "#.....................##########",
        "#...................############",
        "#..................#############",
        "#........##.......##....s.......",
        "#........##......###....s.......",
        "#.......####.....###..##########",
        "#......#####..#.................",
        "########################.#######",
        "################################",
    }, 1);
    game.door(1, {0x10, 0x20, 0x30, 0xb1, 1, 2, 3, 0x49, 0x20, 0xff});
    game.draw(0x09, 0x20, {
        "################################",
        "#..............................#",
        "#..............................#",
        "#..............................#",
        "#..............................#",
        "#..............................#",
        "#..............................#",
        "#..............................#",
        "#..............................#",
        "#..............................#",
        "...............................#",
        "...............................#",
        "######...#######...............#",
        "######...#############.........#",
        "######~~~#############.........#",
        "################################",
    }, 0);
}


class Test_Header : public UnitTest{
public:
    Test_Header() : UnitTest("ClaudePlays::Metroid2 - which cartridges"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        SmallMetroid game;
        CartridgeHeader header = metroid_header();
        checks.check(make_metroid2_expert(game.memory, header) != nullptr, "the game");
        MadeUpBus other;
        checks.check(make_metroid2_expert(other, header) == nullptr, "a game with its tables elsewhere");
        header.title = "METROID";
        checks.check(make_metroid2_expert(game.memory, header) == nullptr, "another game");
        return checks.result();
    }
};

class Test_Ways : public UnitTest{
public:
    Test_Ways() : UnitTest("ClaudePlays::Metroid2 - ways over the planet"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        SmallMetroid game;
        build_planet(game);
        {
            World world(game.memory, 0x0f, 0x47);
            checks.check(world.block(Place{0x0f, 0, 0}, 0) == Block::WALL && world.block(Place{0x0f, 1, 2}, 0) == Block::OPEN, "walls");
            checks.check(world.block(Place{0x0f, 24, 10}, 0) == Block::SHOOT && world.block(Place{0x09, 6, 46}, 0) == Block::ACID, "other blocks");
            checks.check(world.shut(Place{0x0f, 31, 10}, 0) && !world.shut(Place{0x0f, 15, 10}, 0), "sides");
            Place to;
            int tileset = 0;
            bool door = false;
            checks.check(world.next(Place{0x0f, 31, 10}, 0, 0, to, tileset, door) && door && to == Place{0x09, 0, 42}, "through a door");
            checks.check(world.next(Place{0x0f, 15, 10}, 0, 0, to, tileset, door) && !door && to == Place{0x0f, 16, 10}, "to the next screen");
            checks.check(!world.next(Place{0x09, 31, 42}, 0, 0, to, tileset, door), "a side without a door");
        }
        {
            //  Another way when few Metroids are left.
            game.door(1, {0x90, 0x42, 0x02, 0x00, 0x49, 0x20, 0xff});
            game.door(2, {0x4a, 0x31, 0xff});
            World many(game.memory, 0x0f, 0x47);
            World few(game.memory, 0x0f, 0x42);
            Place to;
            int tileset = 0;
            bool door = false;
            checks.check(many.next(Place{0x0f, 31, 10}, 0, 0, to, tileset, door) && to.bank == 9, "the first edition of an area");
            checks.check(few.next(Place{0x0f, 31, 10}, 0, 0, to, tileset, door) && to == Place{0x0a, 16, 58}, "the second edition of an area");
        }
        {
            //  How high a jump goes, and what is needed for more.
            const auto over = [](const std::vector<std::string>& lines, const Gear& gear, Place target){
                SmallMetroid room;
                room.draw(0x0b, 0x00, lines, 0);
                World world(room.memory, 0x0b, 0x47);
                return world.ways(Place{0x0b, 2, 13}, {target}, gear, 1);
            };
            std::vector<std::string> lines(16, "#..............#");
            lines[0] = lines[14] = lines[15] = "################";
            for (int row = 11; row < 14; row++){
                lines[(size_t)row] = "#.....###......#";
            }
            Gear gear;
            checks.check(!over(lines, gear, Place{0x0b, 13, 13}).empty(), "over three blocks");
            lines[10] = "#.....###......#";
            checks.check(over(lines, gear, Place{0x0b, 13, 13}).empty(), "over four blocks");
            gear.high_jump = true;
            checks.check(!over(lines, gear, Place{0x0b, 13, 13}).empty(), "over four blocks with the boots");
            for (int row = 1; row < 14; row++){
                lines[(size_t)row] = "#.....###......#";
            }
            lines[2] = "#..............#";
            gear = Gear();
            gear.spider_ball = true;
            const std::vector<Way> climbs = over(lines, gear, Place{0x0b, 13, 13});
            checks.check(!climbs.empty() && std::any_of(climbs[0].steps.begin(), climbs[0].steps.end(), [](const WayStep& one){
                return one.move == Move::CLIMB;
            }), "up a wall as a ball");
            gear = Gear();
            lines[13] = "#.....bbb......#";
            checks.check(over(lines, gear, Place{0x0b, 13, 13}).empty(), "through blocks without bombs");
            gear.bombs = true;
            checks.check(!over(lines, gear, Place{0x0b, 13, 13}).empty(), "through blocks with bombs");
        }
        return checks.result();
    }
};

class Test_Sees : public UnitTest{
public:
    Test_Sees() : UnitTest("ClaudePlays::Metroid2 - what the AI is told"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        SmallMetroid game;
        build_planet(game);
        game.list_thing(0x09, 0x41, 0xa0, 28, 46);
        game.list_thing(0x0f, 0x42, 0x99, 3, 13);
        game.place(0x0f, 5, 13);
        const std::unique_ptr<GameExpert> expert = make_metroid2_expert(game.memory, metroid_header());
        game.set(0xd050, 2);
        game.set(0xd052, 1);
        game.set(0xd045, 0x21);
        game.creature(3, PIPE_BUG, 8, 11, 1);
        std::string text = expert->sees();
        checks.check(holds(text, "Samus: block (5,13) of map 7, faces right, stands; energy 99 and 1 of 2 tanks full, missiles 30 of 30"), text);
        checks.check(holds(text, "has Bombs, Spider Ball") && holds(text, "Metroids: 39 left, 1 of them in this area"), text);
        checks.check(holds(text, "Gawron (flies) (8,11) hurts"), text);
        checks.check(holds(text, "Next Metroid: Alpha Metroid (5 missiles) at block (28,46) of map 1"), text);
        checks.check(holds(text, "Missile Tank (3,13)"), text);
        checks.check(!holds(expert->sees(), "Next Metroid"), "the way said again");
        checks.check(holds(expert->advice(), "Next Metroid"), "advice");
        //  Got and beaten things are not named any more.
        game.set(0xc542, 2);
        game.set(0xc900 + 1, 2);
        text = expert->advice();
        checks.check(!holds(text, "Missile Tank") && !holds(text, "Alpha"), "beaten: " + text);
        game.set(0xd089, 0x46);
        checks.check(holds(expert->sees(), "4 of them in this area"), "the next area");
        const std::string map = expert->run(call_of("area_map"), game).text;
        checks.check(holds(map, "13  ") && holds(map, "S") && holds(map, "e"), map);
        game.set(0xff9b, 8);
        checks.check(holds(expert->sees(), "paused"), "paused");
        checks.check(expert->run(call_of("go_to", "{\"to\":\"metroid\"}"), game).is_error, "walking while paused");
        game.set(0xff9b, 1);
        checks.check(expert->sees().empty(), "the title");
        checks.check(game.frames == 0, "looking moved the game on");
        return checks.result();
    }
};

class Test_GoTo : public UnitTest{
public:
    Test_GoTo() : UnitTest("ClaudePlays::Metroid2 - walks, jumps and doors"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        {
            SmallMetroid game;
            build_planet(game);
            game.place(0x0f, 2, 13);
            const std::unique_ptr<GameExpert> expert = make_metroid2_expert(game.memory, metroid_header());
            PlayResult result = expert->run(call_of("go_to", "{\"to\":\"block\",\"column\":13,\"row\":13}"), game);
            checks.check(game.column() >= 12 && game.column() <= 14 && game.row() == 13, "over a hill: " + result.text);
            result = expert->run(call_of("go_to", "{\"to\":\"block\",\"column\":30,\"row\":11}"), game);
            checks.check(game.column() >= 28 && game.row() == 11, "up, through blocks to shoot: " + result.text);
            game.list_thing(0x09, 0x41, 0xa0, 28, 46);
            std::string last;
            for (int calls = 0; calls < 4 && !(game.get(0xd058) == 9 && game.column() >= 25); calls++){
                last = expert->run(call_of("go_to", "{\"to\":\"metroid\"}"), game).text;
            }
            checks.check(game.get(0xd058) == 9 && game.column() >= 25 && holds(last, "Alpha Metroid"), "through a door to a Metroid: " + last);
            checks.check(game.hits_taken == 0 && game.get(0xd051) == 0x99, "hurt on the way");
        }
        {
            //  A tunnel for the ball, with a bomb block in it.
            SmallMetroid game;
            std::vector<std::string> lines(16, "################");
            lines[11] = "#.....####.....#";
            lines[12] = "#.....####.....#";
            lines[13] = "#.......b......#";
            game.draw(0x0b, 0x00, lines, 0);
            game.place(0x0b, 2, 13);
            const std::unique_ptr<GameExpert> expert = make_metroid2_expert(game.memory, metroid_header());
            PlayResult result = expert->run(call_of("go_to", "{\"to\":\"block\",\"column\":13,\"row\":13}"), game);
            checks.check(holds(result.text, "finds no way there"), "without bombs: " + result.text);
            game.set(0xd045, 1);
            result = expert->run(call_of("go_to", "{\"to\":\"block\",\"column\":13,\"row\":13}"), game);
            checks.check(game.column() >= 11 && game.row() == 13, "through a tunnel: " + result.text);
        }
        {
            //  A small enemy on the way is shot, a block for missiles too.
            SmallMetroid game;
            std::vector<std::string> lines(16, "################");
            lines[11] = lines[12] = lines[13] = "#..............#";
            game.draw(0x0b, 0x00, lines, 0);
            game.place(0x0b, 2, 13);
            game.creature(1, PIPE_BUG, 8, 12, 2);
            game.creature(2, 0x75, 11, 12, 5);
            const std::unique_ptr<GameExpert> expert = make_metroid2_expert(game.memory, metroid_header());
            const PlayResult result = expert->run(call_of("go_to", "{\"to\":\"block\",\"column\":14,\"row\":13}"), game);
            checks.check(game.column() >= 12 && game.enemies.empty() && game.hits_taken == 0 && game.missile_hits == 5, "past enemies: " + result.text);
        }
        return checks.result();
    }
};

class Test_Fight : public UnitTest{
public:
    Test_Fight() : UnitTest("ClaudePlays::Metroid2 - fights and exact moves"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        std::vector<std::string> lines(16, "#..............#");
        lines[0] = lines[14] = lines[15] = "################";
        for (const bool moves : {false, true}){
            SmallMetroid game;
            game.draw(0x0b, 0x00, lines, 0);
            game.place(0x0b, 3, 13);
            const std::unique_ptr<GameExpert> expert = make_metroid2_expert(game.memory, metroid_header());
            checks.check(expert->run(call_of("fight"), game).is_error, "a fight without an enemy");
            game.creature(0, ALPHA, 10, 11, 5);
            game.enemies_move = moves;
            std::string last;
            for (int calls = 0; calls < 3 && !game.enemies.empty(); calls++){
                last = expert->run(call_of("fight"), game).text;
            }
            checks.check(game.enemies.empty() && holds(last, "The Metroid is beaten"), std::string(moves ? "moving" : "still") + ": " + last);
            checks.check(game.hits_taken <= 4, "hurt " + std::to_string(game.hits_taken) + " times");
            game.creature(0, ALPHA, 10, 11, 5);
            game.set(0xd053, 0);
            checks.check(expert->run(call_of("fight"), game).is_error, "a fight without missiles");
        }
        {
            SmallMetroid game;
            game.draw(0x0b, 0x00, lines, 0);
            game.place(0x0b, 3, 13);
            const std::unique_ptr<GameExpert> expert = make_metroid2_expert(game.memory, metroid_header());
            const PlayResult result = expert->run(call_of("moves", "{\"steps\":[{\"buttons\":[\"RIGHT\"],\"frames\":40}]}"), game);
            checks.check(!result.is_error && game.frames == 40 && holds(result.text, "Played 40 frames. Samus moved 60 pixels"), result.text);
            checks.check(expert->run(call_of("moves", "{\"steps\":[{\"buttons\":[\"X\"],\"frames\":40}]}"), game).is_error, "a button it does not have");
        }
        return checks.result();
    }
};

}


void add_tests_Metroid2(UnitTestDatabase& database){
    database.add<Test_Header>();
    database.add<Test_Ways>();
    database.add<Test_Sees>();
    database.add<Test_GoTo>();
    database.add<Test_Fight>();
}


}
}
}
