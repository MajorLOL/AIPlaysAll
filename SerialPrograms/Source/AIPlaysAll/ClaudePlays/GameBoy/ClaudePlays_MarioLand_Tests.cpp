/*  AIPlaysAll AI Plays: Super Mario Land in an emulator, tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  No game is needed: the console of these tests is a small imitation of the
 *  game that keeps its numbers where the game keeps them and moves Mario the
 *  way the game's disassembly says, on levels made up here. It is written on
 *  its own, not with the code it tests.
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "../ClaudePlays_AnyGame.h"
#include "ClaudePlays_MarioLand.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace{

using namespace MarioLand;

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


//  A level as text: 16 lines from the top, one letter a tile.
struct Drawn{
    std::vector<std::string> rows;

    explicit Drawn(int width){
        rows.assign(16, std::string((size_t)width, '.'));
    }
    int width() const{ return (int)rows[0].size(); }
    //  From column "from", "count" of them, the rows "top" to "bottom".
    void fill(int from, int count, int top, int bottom, char letter){
        for (int row = top; row <= bottom; row++){
            for (int column = from; column < from + count && column < width(); column++){
                rows[(size_t)row][(size_t)column] = letter;
            }
        }
    }
    uint8_t tile(int column, int row) const{
        switch (rows[(size_t)row][(size_t)column]){
        case '#': return 0x65;
        case '=': return 0x68;
        case 'P': return 0x70;
        case '?': return 0x81;
        case 'B': return 0x82;
        case 'x': return 0xed;
        case 'c': return 0xf4;
        default: return BLANK;
        }
    }
};

//  The level in the way of the cartridge: runs of tiles, column by column.
//  Three screens come before it, as in the game.
std::vector<uint8_t> packed(const Drawn& level, int index){
    std::vector<uint8_t> bank(0x4000, 0);
    const size_t table = 0x1000;
    size_t at = 0x1200;
    const auto word = [&](size_t place, size_t value){
        bank[place] = (uint8_t)(value & 0xff);
        bank[place + 1] = (uint8_t)(value >> 8);
    };
    word((size_t)index * 2, 0x4000 + table);
    const int screens = 3 + (level.width() + 19) / 20;
    for (int screen = 0; screen < screens; screen++){
        word(table + (size_t)screen * 2, 0x4000 + at);
        for (int column = 0; column < 20; column++){
            const int from = (screen - 3) * 20 + column;
            if (screen >= 3 && from < level.width()){
                int row = 0;
                while (row < 16){
                    if (level.tile(from, row) == BLANK){
                        row++;
                        continue;
                    }
                    int end = row;
                    bool same = true;
                    while (end < 16 && level.tile(from, end) != BLANK){
                        same = same && level.tile(from, end) == level.tile(from, row);
                        end++;
                    }
                    bank[at++] = (uint8_t)(row * 16 + ((end - row) & 15));
                    if (same && end - row > 2){
                        bank[at++] = 0xfd;
                        bank[at++] = level.tile(from, row);
                    }else{
                        for (int one = row; one < end; one++){
                            bank[at++] = level.tile(from, one);
                        }
                    }
                    row = end;
                }
            }
            bank[at++] = 0xfe;
        }
    }
    bank[table + (size_t)screens * 2] = 0xff;
    return bank;
}


//  The imitation of the game. All of its numbers live in the memory.
class SmallMario : public PlayConsole{
public:
    MadeUpBus memory;
    Drawn level;
    int frames = 0;
    int stomps = 0;
    //  Enemies that appear when the picture gets there: column, height of
    //  their feet (row), kind.
    struct Spawn{
        int column;
        int y;
        int kind;
        bool done = false;
    };
    std::vector<Spawn> spawns;

    explicit SmallMario(Drawn drawn, bool with_cartridge = true)
        : level(std::move(drawn))
    {
        if (with_cartridge){
            memory.set_bank(2, 0x4000, packed(level, 0));
        }
        //  The table of what enemies become, somewhere in the first bank.
        std::vector<uint8_t> table(0x63 * 5, 0);
        const std::vector<std::pair<size_t, std::vector<uint8_t>>> lines = {
            {0x00, {0x01, 0x11, 0xff, 0x11, 0x11}}, {0x04, {0x05, 0x12, 0xff, 0x12, 0x12}}, {0x0e, {0x0f, 0x15, 0xff, 0x15, 0x15}},
            {0x3c, {0x3d, 0x15, 0xff, 0x15, 0x15}}, {0x3f, {0x40, 0x15, 0xff, 0x15, 0x15}}, {0x42, {0x43, 0x15, 0xff, 0x15, 0x15}},
            {0x56, {0x57, 0x15, 0xff, 0x15, 0x15}}, {0x10, {0x00, 0x15, 0xff, 0x15, 0x15}}, {0x23, {0x00, 0x15, 0xff, 0x00, 0x00}},
        };
        for (const auto& line : lines){
            std::copy(line.second.begin(), line.second.end(), table.begin() + (std::ptrdiff_t)(line.first * 5));
        }
        memory.set(0x31a7, table);

        set(0xffb3, 0x00);
        set(0xffb4, 0x11);
        set(0xffe4, 0);
        set(0xda15, 0x02);
        set(0xda01, 0x99);
        set(0xda02, 0x03);
        memory.set(0x9800, std::vector<uint8_t>(0x400, BLANK));
        for (int slot = 0; slot < 10; slot++){
            set(0xd100 + slot * 16, 0xff);
        }
        set(0xc201, 0x86);
        set(0xc202, 0x32);
        set(0xc20a, 1);
        set(0xffe5, 3);
        set(0xffe9, 0x40);
        for (int column = 0; column < 27; column++){
            draw_column();
        }
    }

    int get(int address){ return memory.read8((uint32_t)address); }
    void set(int address, int value){ memory.set8((uint32_t)address, (uint8_t)value); }
    bool plays(){ return get(0xffb3) == 0; }
    //  Where he is in the level, in tiles.
    int column(){
        return m_scrolled / 8 + (get(0xc202) - 8) / 8;
    }

    void frame(const PadInput& input){
        frames++;
        if (!plays()){
            return;
        }
        const auto held = [&](const char* button){
            return std::find(input.buttons.begin(), input.buttons.end(), button) != input.buttons.end();
        };
        const int before = get(0xff80);
        const int now = (held("A") ? 1 : 0) | (held("B") ? 2 : 0) | (held("RIGHT") ? 0x10 : 0) | (held("LEFT") ? 0x20 : 0) |
            (held("UP") ? 0x40 : 0) | (held("DOWN") ? 0x80 : 0);
        set(0xff80, now);
        set(0xff81, now & ~before);

        head();
        feet();
        platforms();
        buttons(now, now & ~before);
        jump();
        walk(now);
        touch();
        enemies();
        if (get(0xc201) >= 0xb0 && get(0xc201) < 0xf0){
            set(0xffb3, 3);
        }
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
    int m_scrolled = 0;

    //  The next column of the level into the ring of 32 of the tile map.
    void draw_column(){
        const int number = get(0xffe5) * 20 + get(0xffe6) - 60;
        if (number >= level.width()){
            set(0xc0d2, get(0xc0d2) + 1);
            return;
        }
        const int slot = get(0xffe9) - 0x40;
        for (int row = 0; row < 16; row++){
            set(0x9800 + (row + 2) * 32 + slot, level.tile(number, row));
        }
        set(0xffe9, slot == 31 ? 0x40 : slot + 0x41);
        const int next = get(0xffe6) + 1;
        set(0xffe6, next % 20);
        set(0xffe5, get(0xffe5) + next / 20);
        set(0xffea, 2);
    }
    int tile_at(int x, int y){
        const int row = (((y - 16) & 0xff) >> 3);
        const int slot = (((x + get(0xffa4) - 8) & 0xff) >> 3);
        return get(0x9800 + row * 32 + slot);
    }
    void grounded(int y){
        set(0xc201, y);
        set(0xc207, 0);
        set(0xc208, 0);
        set(0xc209, 0);
        set(0xc20a, 1);
        if (get(0xc20c) >= 7){
            set(0xc20c, 6);
        }
    }

    void head(){
        if (get(0xc207) != 1){
            return;
        }
        for (const int side : {2, -2}){
            const int tile = tile_at(get(0xc202) + side, get(0xc201) - 3);
            if (tile >= 0x60 && tile != 0x68 && tile != 0xf4){
                set(0xc207, 2);
                return;
            }
        }
    }
    void feet(){
        if (get(0xc207) == 1){
            return;
        }
        const int x = get(0xc202) - 2;
        const int y = get(0xc201) + 11;
        const int more = get(0xc20e) == 4 && get(0xc207) == 0 ? 8 : 4;
        for (const int side : {0, more}){
            const int tile = tile_at(x + side, y);
            if (tile >= 0x60 && tile != 0xf4){
                grounded(((get(0xc201) - 2) & 0xfc) | 6);
                return;
            }
        }
        if (get(0xc207) == 2){
            return;
        }
        set(0xc201, get(0xc201) + 3);
        set(0xc20a, 0);
        if (get(0xc20e) == 0){
            set(0xc20e, 2);
        }
    }
    void platforms(){
        if (get(0xc207) == 1){
            return;
        }
        for (int slot = 0; slot < 10; slot++){
            const int at = 0xd100 + slot * 16;
            if (get(at) == 0xff || (get(at + 0x0a) & 0x80) == 0){
                continue;
            }
            const int top = get(at + 2) - 8 * ((get(at + 0x0a) & 15) - 1);
            const int above = top - (get(0xc201) + 6);
            const int left = get(at + 3);
            const int right = left + 8 * ((get(at + 0x0a) >> 4) & 7);
            if (above >= 0 && above < 7 && get(0xc202) > left - 3 && get(0xc202) < right + 3){
                grounded(top - 10);
                set(at + 0x0b, 1);
                return;
            }
        }
    }
    void buttons(int held, int pressed){
        if ((held & 2) != 0){
            if (get(0xc207) == 0){
                set(0xc20e, get(0xc20c) < 3 ? 2 : 4);
            }
        }else if (get(0xc20e) == 4){
            set(0xc20e, 2);
        }
        if ((held & 1) == 0){
            if (get(0xc207) == 1 && get(0xc208) < 15){
                set(0xc209, get(0xc208) - 1);
                set(0xc208, 15);
            }
            return;
        }
        if (get(0xc207) != 0 || get(0xc20a) == 0 || (pressed & 1) == 0){
            return;
        }
        set(0xc20a, 0);
        if (get(0xc20e) != 4){
            set(0xc20e, 2);
            set(0xc208, 2);
        }
        set(0xc20c, 0x30);
        set(0xc207, 1);
    }
    void jump(){
        static const int CURVE[] = {4, 4, 3, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1, 0, 0, 0x7f};
        const int status = get(0xc207);
        int index = get(0xc208);
        if (status == 0){
            return;
        }
        if (status == 1){
            if (CURVE[index] != 0x7f){
                set(0xc201, get(0xc201) - CURVE[index]);
                set(0xc208, index + 1);
                return;
            }
            set(0xc207, 2);
            index--;
        }else if (index == 0xff){
            set(0xc207, 0);
            set(0xc208, 0);
            return;
        }else if (CURVE[index] == 0x7f){
            index--;
        }
        set(0xc201, get(0xc201) + CURVE[index]);
        set(0xc208, index - 1);
    }
    bool wall(int side){
        const int tile = tile_at(get(0xc202) + side, get(0xc201) + 7);
        return tile >= 0x60 && tile != 0x68 && tile != 0xf4;
    }
    int pixels(){
        static const int PACE[] = {0, 1, 1, 1, 1, 2};
        set(0xc20f, get(0xc20f) ^ 1);
        return PACE[get(0xc20e) + get(0xc20f)];
    }
    void go(bool right, bool held){
        if (wall(right ? 6 : -6)){
            set(0xc20e, 2);
            return;
        }
        if (held && get(0xc20c) != 6){
            set(0xc20c, get(0xc20c) + 1);
            set(0xc20d, right ? 0x10 : 0x20);
        }
        if (!right){
            if (get(0xc202) >= 0x0f){
                set(0xc202, get(0xc202) - pixels());
            }
            return;
        }
        const bool stands_still = get(0xc0d2) >= 7 && (get(0xffa4) & 0x0c) == 0;
        if (get(0xc202) <= 0x50 || stands_still){
            set(0xc202, get(0xc202) + pixels());
            if (get(0xc0d2) >= 7 && get(0xc202) >= 0xa0){
                set(0xffb3, 7);
            }
            return;
        }
        const int by = pixels();
        const int old = m_scrolled;
        m_scrolled += by;
        set(0xffa4, m_scrolled);
        for (int slot = 0; slot < 10; slot++){
            const int at = 0xd100 + slot * 16;
            if (get(at) != 0xff){
                set(at + 3, get(at + 3) - by);
                if (get(at + 3) >= 0xf0){
                    set(at, 0xff);
                }
            }
        }
        if (m_scrolled / 8 != old / 8){
            draw_column();
            for (Spawn& spawn : spawns){
                if (!spawn.done && spawn.column <= m_scrolled / 8 + 24){
                    spawn.done = true;
                    place(spawn.kind, spawn.column * 8 - m_scrolled + 8, spawn.y);
                }
            }
        }
    }
    void walk(int held){
        if (get(0xc20d) == 1){
            if (get(0xc20c) == 0){
                set(0xc20d, 0);
                if (get(0xc207) == 0){
                    set(0xc20e, 0);
                }
            }else{
                set(0xc20c, get(0xc20c) - 1);
            }
            return;
        }
        if (get(0xc20c) == 6 && get(0xc20e) == 0){
            set(0xc20e, 2);
        }
        if ((held & 0x30) != 0){
            const bool right = (held & 0x10) != 0;
            if (get(0xc20d) == (right ? 0x20 : 0x10)){
                set(0xc20d, 1);
                set(0xc20c, 8);
                return;
            }
            go(right, true);
            return;
        }
        if (get(0xc20c) != 0){
            set(0xc20e, 0);
            set(0xc20c, get(0xc20c) - 1);
            if (get(0xc20d) == 0x10 || get(0xc20d) == 0x20){
                go(get(0xc20d) == 0x10, false);
            }
            return;
        }
        set(0xc20d, 0);
        if (get(0xc207) == 0){
            set(0xc20e, 0);
        }
    }
    void touch(){
        for (int slot = 0; slot < 10; slot++){
            const int at = 0xd100 + slot * 16;
            const int kind = get(at);
            const int size = get(at + 0x0a);
            if (kind == 0xff || (size & 0x80) != 0 || (size & 0x0f) == 0){
                continue;
            }
            const int x = get(0xc202);
            const int y = get(0xc201);
            const int left = get(at + 3);
            const int right = left + 8 * ((size >> 4) & 7);
            const int bottom = get(at + 2) + 8;
            const int top = get(at + 2) - 8 * ((size & 15) - 1);
            if (y >= bottom || y + 6 < top || x + 2 < left || x - 3 >= right){
                continue;
            }
            if (y < get(at + 2) - 3){
                if (kind == 0x10){
                    continue;
                }
                set(at, 0xff);
                stomps++;
                set(0xc20a, 0);
                set(0xc208, 0x0d);
                set(0xc207, 1);
            }else{
                set(0xffb3, 3);
            }
            return;
        }
    }
    void enemies(){
        for (int slot = 0; slot < 10; slot++){
            const int at = 0xd100 + slot * 16;
            if (get(at) == 0xff){
                continue;
            }
            if ((get(at + 7) & 2) != 0){
                const int below = tile_at(get(at + 3) + 4, get(at + 2) + 8);
                if (below < 0x5f || below >= 0xf0){
                    set(at + 2, get(at + 2) + 1);
                    if (get(at + 2) >= 0xc0){
                        set(at, 0xff);
                    }
                    continue;
                }
            }
            const int timer = get(at + 9);
            if ((timer >> 4) != (timer & 15)){
                set(at + 9, timer + 16);
                continue;
            }
            set(at + 9, timer & 15);
            const int speed = get(at + 1) & 15;
            const int up_down = get(at + 1) >> 4;
            const bool right = (get(at + 5) & 1) != 0;
            if (speed != 0){
                if (get(at) == 0x0a){
                    //  A platform goes to and fro over some tiles.
                    const int way = get(at + 0x0d) + 1;
                    set(at + 0x0d, way % 48);
                    if (way == 48){
                        set(at + 5, get(at + 5) ^ 1);
                    }
                }else{
                    const int side = right ? 8 : 0;
                    const int tile = tile_at(get(at + 3) + side, get(at + 2));
                    if (tile >= 0x5f && tile < 0xf0){
                        set(at + 5, get(at + 5) ^ 1);
                        continue;
                    }
                }
                const int moved = (get(at + 5) & 1) != 0 ? speed : -speed;
                set(at + 3, get(at + 3) + moved);
                if (get(at + 0x0b) != 0){
                    set(0xc202, get(0xc202) + moved);
                }
                if (get(at + 3) >= 0xe0){
                    set(at, 0xff);
                }
            }
            if (up_down != 0){
                set(at + 2, get(at + 2) + ((get(at + 5) & 2) != 0 ? up_down : -up_down));
            }
            set(at + 0x0b, 0);
        }
    }

public:
    //  An enemy or a platform into the first free slot: "x" on the screen.
    void place(int kind, int x, int y){
        for (int slot = 0; slot < 9; slot++){
            const int at = 0xd100 + slot * 16;
            if (get(at) != 0xff){
                continue;
            }
            const std::vector<uint8_t> none(16, 0);
            memory.set((uint32_t)at, none);
            set(at, kind);
            set(at + 2, y);
            set(at + 3, x);
            const bool platform = kind == 0x0a;
            set(at + 1, 1);
            set(at + 7, platform ? 0 : 6);
            set(at + 9, platform ? 1 : 2);
            set(at + 0x0a, platform ? 0xb1 : 0x11);
            return;
        }
    }
};

const uint8_t CHIBIBO = 0x00;
const uint8_t MOVING_PLATFORM = 0x0a;
const uint8_t HONEN = 0x10;

CartridgeHeader mario_header(){
    CartridgeHeader header;
    header.game_boy = true;
    header.title = "SUPER MARIOLAND";
    header.version = 1;
    return header;
}
PlayCall call_of(const std::string& name, const std::string& input = "{}"){
    PlayCall call;
    call.name = name;
    call.input = input;
    return call;
}

Drawn flat_level(int width){
    Drawn level(width);
    level.fill(0, width, 14, 15, '#');
    return level;
}
//  Steps, gaps of 3 to 8 tiles, a pipe, treetops, a wall with a way over it.
Drawn varied_level(){
    Drawn level = flat_level(200);
    level.fill(24, 3, 14, 15, '.');
    level.fill(34, 2, 11, 13, 'P');
    level.fill(44, 6, 14, 15, '.');
    level.fill(56, 4, 12, 13, '#');
    level.fill(60, 4, 10, 13, '#');
    level.fill(64, 8, 14, 15, '.');
    level.fill(80, 1, 10, 10, '?');
    level.fill(90, 14, 14, 15, '.');
    level.fill(93, 3, 12, 12, '=');
    level.fill(99, 3, 9, 9, '=');
    level.fill(118, 2, 9, 13, '#');
    level.fill(130, 5, 14, 15, '.');
    level.fill(150, 2, 12, 13, '#');
    level.fill(160, 7, 14, 15, '.');
    return level;
}


class Test_Header : public UnitTest{
public:
    Test_Header() : UnitTest("ClaudePlays::MarioLand - which cartridges"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        MadeUpBus bus;
        CartridgeHeader header = mario_header();
        checks.check(make_mario_land_expert(bus, header) != nullptr, "the second edition");
        header.version = 0;
        checks.check(make_mario_land_expert(bus, header) != nullptr, "the first edition");
        header.version = 2;
        checks.check(make_mario_land_expert(bus, header) == nullptr, "an edition nobody knows");
        header.version = 1;
        header.title = "MARIOLAND2";
        checks.check(make_mario_land_expert(bus, header) == nullptr, "Super Mario Land 2");
        header.title = "SUPER MARIOLAND";
        header.game_boy = false;
        checks.check(make_mario_land_expert(bus, header) == nullptr, "no Game Boy game");
        return checks.result();
    }
};

class Test_Level : public UnitTest{
public:
    Test_Level() : UnitTest("ClaudePlays::MarioLand - a level as the cartridge keeps it"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        const Drawn level = varied_level();
        const std::vector<Column> read = read_level(packed(level, 0), 0);
        checks.check(read.size() == 60 + 200, "the number of columns is " + std::to_string(read.size()));
        for (int column = 0; column < level.width() && read.size() == 260; column++){
            for (int row = 0; row < 16; row++){
                checks.check(
                    read[(size_t)(column + 60)][(size_t)row] == level.tile(column, row),
                    "column " + std::to_string(column) + ", row " + std::to_string(row)
                );
            }
        }
        checks.check(read_level(std::vector<uint8_t>(0x4000, 0), 0).empty(), "an empty bank");
        checks.check(read_level(std::vector<uint8_t>(0x4000, 0x55), 3).empty(), "a bank full of something else");
        checks.check(read_level({}, 0).empty(), "no bank");
        return checks.result();
    }
};

//  The jump of the program against the imitation of the game.
class Test_Jump : public UnitTest{
public:
    Test_Jump() : UnitTest("ClaudePlays::MarioLand - how high and how far a jump goes"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        Tiles tiles;
        tiles.first = 0;
        tiles.columns = read_level(packed(flat_level(100), 0), 0);
        tiles.world = 1;
        struct Case{
            bool run;
            int hold;
            int high;
            int longest;
        };
        //  By hand from the table of heights: 4 4 3 3, nine times 2, seven times
        //  1, then 0 1 0 1 0 0. A walking jump leaves out the first two.
        for (const Case& one : {Case{false, 40, 33, 60}, Case{true, 40, 41, 90}, Case{false, 1, 10, 45}, Case{true, 1, 11, 60}}){
            Moving mario;
            mario.tiles = &tiles;
            mario.x = 70 * 8;
            mario.y = 0x86;
            mario.screen_x = 0x32;
            Pad pad;
            pad.right = true;
            pad.b = one.run;
            for (int frame = 0; frame < 30; frame++){
                mario.step(pad);
            }
            const int from = mario.x;
            int highest = mario.y;
            int frames = 0;
            pad.a = true;
            while (frames < 200){
                pad.a = frames < one.hold;
                mario.step(pad);
                frames++;
                highest = std::min(highest, mario.y);
                if (mario.stands()){
                    break;
                }
            }
            const std::string name = std::string(one.run ? "running" : "walking") + ", A for " + std::to_string(one.hold);
            checks.check(0x86 - highest == one.high, name + ": " + std::to_string(0x86 - highest) + " pixels high, not " + std::to_string(one.high));
            const int wide = mario.x - from;
            checks.check(wide == (one.run ? frames * 3 / 2 : frames) || wide == frames * 3 / 2 + 1, name + ": " + std::to_string(wide) + " pixels in " + std::to_string(frames) + " frames");
            checks.check(wide <= one.longest && mario.y == 0x86, name + ": too far, or not on the ground again");
        }
        return checks.result();
    }
};

class Test_Sees : public UnitTest{
public:
    Test_Sees() : UnitTest("ClaudePlays::MarioLand - what the AI is told"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        Drawn level = flat_level(120);
        level.fill(14, 3, 14, 15, '.');
        level.fill(20, 2, 11, 13, 'P');
        SmallMario game(level);
        game.place(CHIBIBO, 0x32 + 8 * 8, 0x88);
        const std::unique_ptr<GameExpert> expert = make_mario_land_expert(game.memory, mario_header());
        std::string text = expert->sees();
        checks.check(holds(text, "World 1-1, tile 5 of 120. Mario is small, stands; 2 lives, 0 coins, time 399."), text);
        checks.check(holds(text, "a gap 3 tiles wide begins 9 tiles ahead"), text);
        checks.check(holds(text, "then a pipe 3 tiles high 15 tiles ahead"), text);
        checks.check(holds(text, "Chibibo") && holds(text, "8 tiles ahead, coming nearer"), text);
        //  A block with a mushroom above him.
        game.set(0x9800 + 12 * 32 + 8, 0x80);
        game.set(0xc800 + 12 * 32 + 8, 0x28);
        text = expert->sees();
        checks.check(holds(text, "a mushroom or flower 3 tiles ahead, 4 tiles above his feet"), text);
        const std::string map = expert->run(call_of("level_map"), game).text;
        checks.check(holds(map, "....MM") || holds(map, "....M"), map);
        checks.check(holds(map, "############...###PP####") || holds(map, "#...###"), map);
        checks.check(game.frames == 0, "looking moved the game on");

        //  Other states.
        game.set(0xffb3, 0x0f);
        checks.check(holds(expert->sees(), "title screen"), "the title screen: " + expert->sees());
        checks.check(expert->run(call_of("go_right"), game).is_error, "go_right on the title screen");
        game.set(0xffb3, 0x00);
        game.set(0xff9f, 0x28);
        checks.check(holds(expert->sees(), "demo"), "the demo: " + expert->sees());
        game.set(0xff9f, 0x00);
        game.set(0xffb3, 0x3a);
        checks.check(holds(expert->sees(), "game over"), "game over: " + expert->sees());
        game.set(0xffb3, 0x0d);
        game.set(0xffb4, 0x23);
        game.set(0xffe4, 5);
        checks.check(holds(expert->sees(), "submarine"), "the submarine: " + expert->sees());
        game.set(0xffb3, 0xee);
        checks.check(holds(expert->sees(), "does not know"), "a strange state: " + expert->sees());

        //  Nothing but noughts: no numbers that make no sense.
        MadeUpBus empty;
        checks.check(make_mario_land_expert(empty, mario_header())->sees().empty(), "an empty memory");
        return checks.result();
    }
};

class Test_Moves : public UnitTest{
public:
    Test_Moves() : UnitTest("ClaudePlays::MarioLand - moves and jumps end where the program says"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        for (const int hold : {1, 6, 12, 20, 27}){
            for (const bool run : {false, true}){
                SmallMario game(varied_level());
                const std::unique_ptr<GameExpert> expert = make_mario_land_expert(game.memory, mario_header());
                const std::string more = run ? ",\"B\"" : "";
                const std::string steps = "\"steps\":[{\"buttons\":[\"RIGHT\"" + more + "],\"frames\":20},{\"buttons\":[\"RIGHT\"" +
                    more + ",\"A\"],\"frames\":" + std::to_string(hold) + "}]";
                const PlayResult tried = expert->run(call_of("moves", "{" + steps + ",\"only_try\":true}"), game);
                checks.check(game.frames == 0 && !tried.is_error, "a try pressed something");
                const int before = game.column();
                const PlayResult done = expert->run(call_of("moves", "{" + steps + "}"), game);
                const int went = game.column() - before;
                const std::string said = "lands " + std::to_string(went) + " tiles ahead";
                const std::string nearly = "lands " + std::to_string(went + 1) + " tiles ahead";
                checks.check(
                    holds(tried.text, said) || holds(tried.text, nearly),
                    "A for " + std::to_string(hold) + (run ? " running" : " walking") + ": went " + std::to_string(went) + " tiles, but " + tried.text
                );
                checks.check(holds(done.text, "stands"), done.text);
            }
        }
        SmallMario game(varied_level());
        const std::unique_ptr<GameExpert> expert = make_mario_land_expert(game.memory, mario_header());
        const std::string table = expert->run(call_of("jumps"), game).text;
        checks.check(holds(table, "RIGHT and B: 1 frames: lands") && holds(table, "LEFT"), table);
        checks.check(expert->run(call_of("moves"), game).is_error, "moves without steps");
        checks.check(
            expert->run(call_of("moves", "{\"steps\":[{\"buttons\":[\"X\"],\"frames\":3}]}"), game).is_error, "a button that is not there"
        );
        checks.check(
            expert->run(call_of("moves", "{\"steps\":[{\"buttons\":[\"LEFT\",\"RIGHT\"],\"frames\":3}]}"), game).is_error, "left and right"
        );
        checks.check(
            expert->run(call_of("moves", "{\"steps\":[{\"buttons\":[\"A\",\"B\",\"START\",\"SELECT\"],\"frames\":3}]}"), game).is_error, "a reset"
        );
        checks.check(game.frames == 0, "a wrong call pressed something");
        return checks.result();
    }
};

//  Through whole levels with go_right alone.
class Test_GoRight : public UnitTest{
public:
    Test_GoRight() : UnitTest("ClaudePlays::MarioLand - through made-up levels with go_right"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        const auto through = [&](SmallMario& game, const std::string& name, int most_calls){
            const std::unique_ptr<GameExpert> expert = make_mario_land_expert(game.memory, mario_header());
            std::string last;
            int calls = 0;
            while (game.plays() && calls < most_calls){
                last = expert->run(call_of("go_right", "{\"tiles\":25}"), game).text;
                calls++;
            }
            checks.check(
                game.get(0xffb3) == 7,
                name + ": state " + std::to_string(game.get(0xffb3)) + " at tile " + std::to_string(game.column()) + " after " +
                    std::to_string(calls) + " calls: " + last
            );
            checks.check(game.frames < 60 * 200, name + " took " + std::to_string(game.frames) + " frames");
        };
        {
            SmallMario game(varied_level());
            through(game, "gaps and steps", 12);
        }
        {
            //  The same without the level from the cartridge: only what is drawn.
            SmallMario game(varied_level(), false);
            through(game, "only the drawn columns", 12);
        }
        {
            SmallMario game(varied_level());
            for (const int column : {30, 40, 52, 76, 84, 87, 110, 115, 126, 140, 144, 147, 172, 176, 190}){
                game.spawns.push_back({column, 0x88, column % 4 == 3 ? HONEN : CHIBIBO});
            }
            through(game, "with enemies", 15);
        }
        {
            //  A gap that only a platform crosses.
            Drawn level = flat_level(120);
            level.fill(50, 19, 14, 15, '.');
            SmallMario game(level);
            game.spawns.push_back({58, 0x80, MOVING_PLATFORM});
            through(game, "with a platform", 20);
        }
        {
            //  A wall nobody can get over: it says so and comes back.
            Drawn level = flat_level(120);
            level.fill(40, 2, 3, 13, '#');
            SmallMario game(level);
            const std::unique_ptr<GameExpert> expert = make_mario_land_expert(game.memory, mario_header());
            const PlayResult result = expert->run(call_of("go_right", "{\"tiles\":60}"), game);
            checks.check(holds(result.text, "No safe way"), "the wall: " + result.text);
            checks.check(game.plays() && game.frames < 60 * 60, "the wall took " + std::to_string(game.frames) + " frames");
        }
        return checks.result();
    }
};


//  A player who only reads what the AI reads: proof that the words are enough
//  to get through a level without go_right.
class Test_ByWords : public UnitTest{
public:
    Test_ByWords() : UnitTest("ClaudePlays::MarioLand - a player who only reads the words gets through"){}

    //  The number before " tiles ahead" (or " tile ahead") behind "what".
    static int ahead_of(const std::string& text, const std::string& what){
        const size_t at = text.find(what);
        if (at == std::string::npos){
            return 1000;
        }
        size_t end = text.find(" ahead", at);
        if (end == std::string::npos){
            return 1000;
        }
        end = text.rfind(" tile", end);
        size_t begin = end;
        while (begin > 0 && text[begin - 1] >= '0' && text[begin - 1] <= '9'){
            begin--;
        }
        return std::atoi(text.substr(begin, end - begin).c_str());
    }
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        Drawn level = flat_level(140);
        level.fill(24, 3, 14, 15, '.');
        level.fill(36, 2, 11, 13, 'P');
        level.fill(50, 6, 14, 15, '.');
        level.fill(70, 4, 12, 13, '#');
        level.fill(90, 5, 14, 15, '.');
        SmallMario game(level);
        for (const int column : {33, 45, 64, 84, 104, 112}){
            game.spawns.push_back({column, 0x88, CHIBIBO});
        }
        const std::unique_ptr<GameExpert> expert = make_mario_land_expert(game.memory, mario_header());
        std::string history;
        int calls = 0;
        const auto act = [&](const std::string& steps, bool only_try){
            return expert->run(call_of("moves", "{\"steps\":[" + steps + "]" + (only_try ? ",\"only_try\":true}" : "}")), game).text;
        };
        const std::string run = "{\"buttons\":[\"RIGHT\",\"B\"],\"frames\":";
        const std::string jump = "{\"buttons\":[\"RIGHT\",\"B\",\"A\"],\"frames\":";
        while (game.plays() && calls < 200){
            const std::string words = expert->sees();
            const int danger = std::min({
                ahead_of(words, "a gap"), ahead_of(words, "a pipe"), ahead_of(words, "a step"), ahead_of(words, "Chibibo")
            });
            calls++;
            if (danger > 6){
                act(run + "10}", false);
                continue;
            }
            //  The first jump that the program says is good.
            bool jumped = false;
            for (const char* hold : {"27}", "16}", "8}", "1}"}){
                const std::string said = act(jump + hold, true);
                if (!holds(said, "falls") && !holds(said, "touch") && !holds(said, "lands where") &&
                    (holds(said, "lands") || holds(said, "reaches"))
                ){
                    act(jump + hold, false);
                    jumped = true;
                    break;
                }
            }
            if (jumped){
                continue;
            }
            //  Nearer, or else out of the way: a jump back or straight up.
            const std::string nearer = act(run + "4}", true);
            if (danger > 2 && !holds(nearer, "touch") && !holds(nearer, "falls")){
                act(run + "4}", false);
                continue;
            }
            for (const char* back : {"{\"buttons\":[\"LEFT\",\"B\",\"A\"],\"frames\":27}", "{\"buttons\":[\"A\"],\"frames\":27}", "{\"buttons\":[],\"frames\":10}"}){
                const std::string said = act(back, true);
                if (!holds(said, "falls") && !holds(said, "touch")){
                    act(back, false);
                    break;
                }
            }
        }
        checks.check(
            game.get(0xffb3) == 7,
            "state " + std::to_string(game.get(0xffb3)) + " at tile " + std::to_string(game.column()) + " after " + std::to_string(calls) +
                " calls: " + expert->sees()
        );
        return checks.result();
    }
};

class Test_Fly : public UnitTest{
public:
    Test_Fly() : UnitTest("ClaudePlays::MarioLand - the submarine keeps away from what comes"){}

    //  Only what fly needs: the picture moves on by half a pixel a frame, he
    //  goes one a frame in each direction, enemies come straight at him.
    class Submarine : public SmallMario{
    public:
        int touched = 0;
        int shots = 0;
        Submarine() : SmallMario(flat_level(300), false){
            set(0xffb3, 0x0d);
            set(0xffb4, 0x23);
            set(0xffe4, 5);
            set(0xc201, 0x60);
        }
        virtual void hold(const PadInput& input, std::chrono::milliseconds duration) override{
            const int count = (int)std::llround((double)duration.count() / 16.7427);
            for (int one = 0; one < count; one++){
                const auto held = [&](const char* button){
                    return std::find(input.buttons.begin(), input.buttons.end(), button) != input.buttons.end();
                };
                shots += held("A") ? 1 : 0;
                set(0xc201, std::clamp(get(0xc201) + (held("DOWN") ? 1 : 0) - (held("UP") ? 1 : 0), 0x30, 0x94));
                set(0xc202, std::clamp(get(0xc202) + (held("RIGHT") ? 1 : 0) - (held("LEFT") ? 1 : 0), 0x10, 0xa0));
                frames++;
                if (frames % 90 == 1){
                    //  At his height: he has to get out of the way.
                    place(0x23, 0xd0, get(0xc201) + 4);
                }
                for (int slot = 0; slot < 9; slot++){
                    const int at = 0xd100 + slot * 16;
                    if (get(at) == 0xff){
                        continue;
                    }
                    set(at + 1, 2);
                    set(at + 7, 0);
                    set(at + 9, 0);
                    const int x = get(at + 3) - 2;
                    if (x < 2){
                        set(at, 0xff);
                        continue;
                    }
                    set(at + 3, x);
                    if (std::abs(x + 4 - get(0xc202)) < 8 && std::abs(get(at + 2) - 2 - get(0xc201)) < 9){
                        touched++;
                        set(at, 0xff);
                    }
                }
            }
        }
    };
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        Submarine game;
        const std::unique_ptr<GameExpert> expert = make_mario_land_expert(game.memory, mario_header());
        const PlayResult result = expert->run(call_of("fly", "{\"seconds\":20}"), game);
        checks.check(!result.is_error && holds(result.text, "20 s"), result.text);
        checks.check(game.touched == 0, "touched " + std::to_string(game.touched) + " of 13");
        checks.check(game.shots > 1000, "it hardly shot");
        checks.check(expert->run(call_of("go_right"), game).is_error, "go_right in the submarine");
        return checks.result();
    }
};

}


void add_tests_MarioLand(UnitTestDatabase& database){
    database.add<Test_Header>();
    database.add<Test_Level>();
    database.add<Test_Jump>();
    database.add<Test_Sees>();
    database.add<Test_Moves>();
    database.add<Test_GoRight>();
    database.add<Test_ByWords>();
    database.add<Test_Fly>();
}


}
}
}
