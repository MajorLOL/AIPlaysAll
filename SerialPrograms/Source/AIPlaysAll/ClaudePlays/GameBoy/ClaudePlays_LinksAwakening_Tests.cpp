/*  AIPlaysAll AI Plays: Link's Awakening in an emulator, tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  No game is needed: the console of these tests is a small imitation of the
 *  game that keeps its numbers where the game keeps them, on rooms made up
 *  here. It is written on its own, not with the code it tests.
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
#include "ClaudePlays_LinksAwakening.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace{

using namespace LinksAwakening;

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
CartridgeHeader zelda_header(){
    CartridgeHeader header;
    header.game_boy = true;
    header.title = "ZELDA";
    header.destination = 1;
    return header;
}

const uint8_t OCTOROK = 0x09;
const uint8_t MARIN = 0x3e;


//  The imitation of the game. All of its numbers live in the memory.
class SmallZelda : public PlayConsole{
public:
    MadeUpBus memory;
    int frames = 0;
    int hits_taken = 0;
    //  Rooms that are drawn by hand; the others have the borders of the game
    //  and nothing in them.
    std::map<int, std::vector<std::string>> drawn;

    explicit SmallZelda(bool color = true){
        set(0x0143, color ? 0x80 : 0x00);
        set(0xdb95, 0x0b);
        set(0xdb96, 0x07);
        set(0xdb5a, 24);
        set(0xdb5b, 3);
        for (int entity = 0; entity < 16; entity++){
            set(0xc280 + entity, 0);
        }
    }
    int get(int address){ return memory.read8((uint32_t)address); }
    void set(int address, int value){ memory.set8((uint32_t)address, (uint8_t)value); }

    void enter(int room, int x, int y){
        set(0xfff6, room);
        set(0xff98, x);
        set(0xff99, y);
        set(0xd800 + room, get(0xd800 + room) | 0x80);
        memory.set(0xd700, std::vector<uint8_t>(0x100, 0xff));
        for (int entity = 0; entity < 16; entity++){
            set(0xc280 + entity, 0);
        }
        const auto by_hand = drawn.find(room);
        for (int row = 0; row < 8; row++){
            for (int column = 0; column < 10; column++){
                uint8_t object = 0x0b;
                if (by_hand != drawn.end()){
                    switch (by_hand->second[(size_t)row][(size_t)column]){
                    case '#': object = 0x2f; break;
                    case 'b': object = 0x5c; break;
                    case 'D': object = 0xe2; break;
                    case 'v': object = 0x4a; break;
                    case '~': object = 0x0e; break;
                    default: break;
                    }
                }else{
                    const char* const border = BORDERS[1][room];
                    const auto shut = [&](int index){ return border[index] == '.'; };
                    if ((row == 0 && shut(column)) || (column == 9 && shut(10 + row)) || (row == 7 && shut(18 + column)) || (column == 0 && shut(28 + row))){
                        object = 0x2f;
                    }
                }
                set(0xd711 + row * 16 + column, object);
            }
        }
        for (size_t number = 0; number < HOP_COUNT && by_hand == drawn.end(); number++){
            if (HOPS[number].room == room){
                set(0xd711 + (HOPS[number].y + 1) * 16 + HOPS[number].x, 0x4a);
            }
        }
    }
    void place(int entity, int kind, int column, int row, bool harmless){
        set(0xc200 + entity, column * 16 + 8);
        set(0xc210 + entity, row * 16 + 16);
        set(0xc220 + entity, 0);
        set(0xc230 + entity, 0);
        set(0xc280 + entity, 5);
        set(0xc3a0 + entity, kind);
        set(0xc340 + entity, harmless ? 0x80 : 0x02);
        set(0xc360 + entity, 2);
    }
    //  A text of the cartridge, in lines of 16 letters.
    void write_text(int number, int bank, int address, const std::string& text, bool question){
        memory.set_bank(0x1c, (uint16_t)(0x4001 + number * 2), {(uint8_t)(address & 0xff), (uint8_t)(address >> 8)});
        memory.set_bank(0x1c, (uint16_t)(0x4741 + number), {(uint8_t)(bank | 0x80)});
        std::vector<uint8_t> bytes;
        for (const char ch : text){
            bytes.push_back(ch == '\'' ? 0x5e : (uint8_t)ch);
        }
        bytes.push_back(question ? 0xfe : 0xff);
        bytes.resize(0x200, 0);
        memory.set_bank((uint16_t)bank, (uint16_t)address, bytes);
    }
    void open_text(int number){
        set(0xc173, number & 0xff);
        set(0xc112, number >> 8);
        set(0xc19f, 0x81);
        m_text_frames = 0;
        m_text_parts = 2;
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
        if (get(0xdb95) == 0x0c){
            inventory(pressed);
            return;
        }
        if (get(0xc19f) != 0){
            text(pressed);
            return;
        }
        if (get(0xc124) != 0){
            if (++m_transition > 40){
                set(0xc124, 0);
                enter(m_next_room, m_next_x, m_next_y);
                //  A hop off a ledge ends on the first free ground.
                while (!free_at(m_next_x, get(0xff99) - 1) && get(0xff99) < 100){
                    set(0xff99, get(0xff99) + 16);
                }
            }
            return;
        }
        if (m_hop > 0){
            m_hop--;
            set(0xff99, get(0xff99) + 1);
            set(0xffa2, m_hop > 0 ? 4 : 0);
            return;
        }
        if ((pressed & 0x80) != 0){
            set(0xdb95, 0x0c);
            set(0xdb96, 0);
            m_transition = 0;
            return;
        }
        for (const int slot : {0, 1}){
            if ((pressed & (slot == 1 ? 0x10 : 0x20)) != 0 && get(0xdb00 + slot) == 1){
                strike();
            }
        }
        if ((pressed & 0x10) != 0){
            talk();
        }
        if (m_swing > 0){
            m_swing--;
        }else{
            walk(now);
        }
        creatures();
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
    virtual std::string read_text(const ImageViewRGB32&) override{ return "what the picture says"; }
    virtual void settle() override{}
    virtual GameBus* bus() override{ return &memory; }
    virtual bool stand_still() override{ return true; }

private:
    int m_before = 0;
    int m_transition = 0;
    int m_next_room = 0;
    int m_next_x = 0;
    int m_next_y = 0;
    int m_text_frames = 0;
    int m_text_parts = 0;
    int m_swing = 0;
    int m_safe = 0;
    int m_hop = 0;

    int ground_at(int x, int y){
        const int column = std::clamp(x / 16, 0, 9);
        const int row = std::clamp(y / 16, 0, 7);
        return GROUND[get(0xdba5) != 0 ? 1 : 0][get(0xd711 + row * 16 + column)];
    }
    bool free_at(int x, int y){
        const int ground = ground_at(x, y);
        return ground == 0 || ground == 3 || ground == 5 || ground == 6;
    }
    void inventory(int pressed){
        if (get(0xdb96) != 8){
            if (++m_transition > 30){
                if (get(0xdb96) == 0){
                    set(0xdb96, 8);
                }else{
                    set(0xdb95, 0x0b);
                    set(0xdb96, 7);
                }
            }
            return;
        }
        int place = get(0xdba3);
        const int old = place;
        place += (pressed & 1) != 0 ? 1 : (pressed & 2) != 0 ? -1 : (pressed & 4) != 0 ? -2 : (pressed & 8) != 0 ? 2 : 0;
        set(0xdba3, place < 0 || place > 9 ? old : place);
        for (const int slot : {0, 1}){
            if ((pressed & (slot == 1 ? 0x10 : 0x20)) != 0){
                const int one = get(0xdb00 + slot);
                set(0xdb00 + slot, get(0xdb02 + get(0xdba3)));
                set(0xdb02 + get(0xdba3), one);
            }
        }
        if ((pressed & 0x80) != 0){
            set(0xdb96, 0x0c);
            m_transition = 0;
        }
    }
    void text(int pressed){
        const int state = get(0xc19f) & 0x7f;
        m_text_frames++;
        if (state < 6){
            set(0xc19f, m_text_frames > 20 ? 0x86 : 0x81);
        }else if (state == 6 && m_text_frames > 60){
            m_text_parts--;
            set(0xc19f, m_text_parts > 0 ? 0x89 : asks ? 0x8d : 0x8c);
        }else if (state == 9 && (pressed & 0x10) != 0){
            m_text_frames = 20;
            set(0xc19f, 0x86);
        }else if (state == 0x0c && (pressed & 0x10) != 0){
            set(0xc19f, 0);
        }else if (state == 0x0d){
            if ((pressed & 3) != 0){
                set(0xc177, get(0xc177) ^ 1);
            }
            if ((pressed & 0x10) != 0){
                answered = get(0xc177) + 1;
                asks = false;
                set(0xc19f, 0);
            }
        }
    }
    void talk(){
        for (int entity = 0; entity < 16; entity++){
            if (get(0xc280 + entity) == 5 && get(0xc3a0 + entity) == MARIN &&
                std::abs(get(0xc200 + entity) - get(0xff98)) + std::abs(get(0xc210 + entity) - get(0xff99)) < 22
            ){
                open_text(1);
            }
        }
    }
    void strike(){
        m_swing = 12;
        static const int X[4] = {16, -16, 0, 0};
        static const int Y[4] = {0, 0, -16, 16};
        const int x = get(0xff98) + X[get(0xff9e)];
        const int y = get(0xff99) + Y[get(0xff9e)];
        for (int entity = 0; entity < 16; entity++){
            if (get(0xc280 + entity) == 5 && std::abs(get(0xc200 + entity) - x) < 14 && std::abs(get(0xc210 + entity) - y) < 14 && get(0xc3a0 + entity) == OCTOROK){
                set(0xc360 + entity, get(0xc360 + entity) - 1);
                if (get(0xc360 + entity) == 0){
                    set(0xc280 + entity, 1);
                }
            }
        }
        const int column = std::clamp((x) / 16, 0, 9);
        const int row = std::clamp((y - 4) / 16, 0, 7);
        if (get(0xd711 + row * 16 + column) == 0x5c){
            set(0xd711 + row * 16 + column, 0x04);
        }
    }
    void walk(int now){
        int x = get(0xff98);
        int y = get(0xff99);
        const bool right = (now & 1) != 0;
        const bool left = (now & 2) != 0;
        const bool up = (now & 4) != 0;
        const bool down = (now & 8) != 0;
        if (right || left){
            set(0xff9e, right ? 0 : 1);
        }else if (up || down){
            set(0xff9e, up ? 2 : 3);
        }
        if (right && free_at(x + 1 + 3, y - 7) && free_at(x + 1 + 3, y - 4)){
            x++;
        }
        if (left && free_at(x - 1 - 4, y - 7) && free_at(x - 1 - 4, y - 4)){
            x--;
        }
        if (up && free_at(x - 2, y - 1 - 10) && free_at(x + 1, y - 1 - 10)){
            y--;
        }
        if (down){
            if (free_at(x - 2, y) && free_at(x + 1, y)){
                y++;
            }else if (ground_at(x, y) == 0x10){
                m_hop = 34;
            }
        }
        set(0xff98, x);
        set(0xff99, y);
        const int room = get(0xfff6);
        const auto to = [&](int next, int next_x, int next_y){
            m_next_room = next & 0xff;
            m_next_x = next_x;
            m_next_y = next_y;
            m_transition = 0;
            set(0xc124, 4);
        };
        if (x <= 4){
            to(room - 1, 152, y);
        }else if (x >= 156){
            to(room + 1, 8, y);
        }else if (y <= 10){
            to(room - 16, x, 136);
        }else if (y >= 142){
            to(room + 16, x, 14);
        }else if (get(0xd711 + ((y - 4) / 16) * 16 + x / 16) == 0xe2){
            //  Through the door of a house.
            set(0xdba5, 1);
            set(0xfff7, 0x10);
            to(0xa3, 0x50, 0x70);
        }
    }
    void creatures(){
        m_safe = std::max(0, m_safe - 1);
        for (int entity = 0; entity < 16; entity++){
            if (get(0xc280 + entity) == 1){
                set(0xc280 + entity, 0);
            }
            if (get(0xc280 + entity) != 5 || get(0xc3a0 + entity) != OCTOROK){
                continue;
            }
            const int x = get(0xc200 + entity);
            const int y = get(0xc210 + entity);
            if (frames % 3 == 0 && moves){
                const bool sideways = (frames / 60) % 2 == 0;
                set(0xc200 + entity, sideways ? x + (get(0xff98) > x ? 1 : -1) : x);
                set(0xc210 + entity, sideways ? y : y + (get(0xff99) > y ? 1 : -1));
            }
            if (std::abs(x - get(0xff98)) < 10 && std::abs(y - get(0xff99)) < 10 && m_safe == 0){
                m_safe = 60;
                hits_taken++;
                set(0xdb5a, std::max(0, get(0xdb5a) - 4));
            }
        }
    }

public:
    bool moves = true;
    bool asks = false;
    int answered = 0;
};


class Test_Header : public UnitTest{
public:
    Test_Header() : UnitTest("ClaudePlays::LinksAwakening - which cartridges"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        SmallZelda game;
        CartridgeHeader header = zelda_header();
        checks.check(make_links_awakening_expert(game.memory, header) != nullptr, "the Color edition");
        checks.check(holds(make_links_awakening_expert(game.memory, header)->name(), "DX"), "its name");
        SmallZelda first(false);
        const std::unique_ptr<GameExpert> old = make_links_awakening_expert(first.memory, header);
        checks.check(old != nullptr && holds(old->instructions(), "first edition"), "the first edition says so");
        header.title = "ZELDA DIN";
        checks.check(make_links_awakening_expert(game.memory, header) == nullptr, "another Zelda");
        header = zelda_header();
        header.game_boy = false;
        checks.check(make_links_awakening_expert(game.memory, header) == nullptr, "no Game Boy game");
        MadeUpBus empty;
        checks.check(make_links_awakening_expert(empty, zelda_header())->sees().empty(), "an empty memory");
        return checks.result();
    }
};

class Test_Rooms : public UnitTest{
public:
    Test_Rooms() : UnitTest("ClaudePlays::LinksAwakening - the way through the overworld"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        checks.check(room_number("F2") == 0xf2 && room_number("$d3") == 0xd3 && room_number("0A2") == 0xa2, "numbers of rooms");
        checks.check(room_number("beach") < 0 && room_number("") < 0 && room_number("F") < 0, "no numbers of rooms");
        checks.check(room_name(0x0e) == "0E", "the name of a room");
        for (int sword = 0; sword < 2; sword++){
            for (int room = 0; room < 256; room++){
                const std::string border = BORDERS[sword][room];
                checks.check(border.size() == 36, "the border of room " + room_name(room));
            }
        }
        //  From the house where the story begins to the beach with the sword.
        const std::vector<RoomStep> beach = room_way(0xa2, 'a', 0xf2, 0, false);
        checks.check(beach.size() >= 6 && beach.size() <= 14 && beach.back().room == 0xf2, "to the beach: " + std::to_string(beach.size()));
        for (size_t at = 1; at < beach.size(); at++){
            const int step = beach[at].room - beach[at - 1].room;
            checks.check(step == 16 || step == -16 || step == 1 || step == -1, "a step between rooms that do not touch");
        }
        checks.check(!room_way(0xf2, beach.empty() ? 'a' : beach.back().ground, 0xd3, 0, true).empty(), "from the beach to Tail Cave");
        checks.check(!room_way(0xa2, 'a', 0x62, 0, true).empty(), "into the forest with the sword");
        checks.check(room_way(0xa2, 'a', 0x62, 0, false).empty(), "into the forest without the sword");
        checks.check(room_way(0xa2, 'a', 0x50, 0, true).empty(), "to the toadstool without the cave");
        //  Doors that everybody who played it knows.
        const auto behind = [](int room){
            for (size_t number = 0; number < DOOR_COUNT; number++){
                if (DOORS[number].room == room){
                    return (int)DOORS[number].map;
                }
            }
            return -1;
        };
        checks.check(behind(0xd3) == 0 && behind(0x24) == 1 && behind(0xb5) == 2 && behind(0xd9) == 4, "the entrances of the dungeons");
        checks.check(behind(0xa2) == 0x10 && behind(0x93) == 0x0e && behind(0xb0) == 0x1d, "house, shop and library");
        return checks.result();
    }
};

class Test_Sees : public UnitTest{
public:
    Test_Sees() : UnitTest("ClaudePlays::LinksAwakening - what the AI is told"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        SmallZelda game;
        const std::unique_ptr<GameExpert> expert = make_links_awakening_expert(game.memory, zelda_header());
        game.enter(0xa2, 5 * 16 + 8, 6 * 16 + 16);
        game.set(0xff9e, 3);
        game.set(0xdb5a, 20);
        game.set(0xdb5d, 0x00);
        game.set(0xdb5e, 0x35);
        std::string text = expert->sees();
        checks.check(holds(text, "Overworld, room A2 (row 10, column 2 of 16 by 16: Mabe Village"), text);
        checks.check(holds(text, "Link: tile (5,6), faces down; 2.5 of 3 hearts, 35 rupees; A: nothing, B: nothing."), text);
        checks.check(holds(text, "Next: talk to Tarin"), text);
        game.set(0xdb44, 1);
        game.set(0xdb00, 4);
        text = expert->sees();
        checks.check(holds(text, "Next: get the sword") && holds(text, "Room F2 is") && holds(text, "go_to_room"), text);
        checks.check(holds(text, "B: shield"), text);
        text = expert->sees();
        checks.check(!holds(text, "Next:"), "said again: " + text);
        checks.check(holds(expert->advice(), "Next: get the sword"), expert->advice());
        game.place(3, OCTOROK, 7, 3, false);
        game.place(4, MARIN, 2, 2, true);
        text = expert->sees();
        checks.check(holds(text, "Octorok (7,3) hurts") && holds(text, "Marin (2,2)") && !holds(text, "Marin (2,2) hurts"), text);
        const std::string map = expert->run(call_of("room_map"), game).text;
        checks.check(holds(map, "0123456789") && holds(map, "M") && holds(map, "L"), map);
        checks.check(game.frames == 0, "looking moved the game on");
        for (const PlayTool& tool : expert->tools()){
            checks.check(!tool.description.empty() && tool.name.size() > 3, "a tool without words");
        }

        //  A dungeon.
        game.set(0xdba5, 1);
        game.set(0xfff7, 0);
        game.set(0xfff6, 0x17);
        game.set(0xdbae, 0x3b);
        game.set(0xdbd0, 2);
        game.set(0xdbcd, 1);
        text = expert->sees();
        checks.check(holds(text, "Inside Tail Cave (level 1), room 17 (row 7, column 3 of its map); 2 small keys, compass"), text);

        //  Other screens.
        game.set(0xdb95, 0x0c);
        checks.check(holds(expert->sees(), "inventory"), "the inventory: " + expert->sees());
        checks.check(expert->run(call_of("walk_to", "{\"column\":3,\"row\":3}"), game).is_error, "walking in the inventory");
        game.set(0xdb95, 0x00);
        checks.check(expert->sees().empty(), "the title screen: " + expert->sees());

        //  The first edition: only where the room is marked as visited.
        SmallZelda old(false);
        const std::unique_ptr<GameExpert> first = make_links_awakening_expert(old.memory, zelda_header());
        old.enter(0xa2, 88, 112);
        checks.check(holds(first->sees(), "room A2"), "the first edition: " + first->sees());
        old.set(0xd8a2, 0);
        checks.check(first->sees().empty(), "the first edition with other addresses: " + first->sees());
        return checks.result();
    }
};

//  Every step of the story comes up once with what the memory has then.
class Test_Story : public UnitTest{
public:
    Test_Story() : UnitTest("ClaudePlays::LinksAwakening - where the story goes on"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        SmallZelda game;
        const std::unique_ptr<GameExpert> expert = make_links_awakening_expert(game.memory, zelda_header());
        game.enter(0xa2, 88, 112);
        struct Change{
            int address;
            int value;
            const char* next;
        };
        const Change CHANGES[] = {
            {0xdb44, 1, "get the sword"}, {0xdb4e, 1, "Sleepy Toadstool"}, {0xdb4b, 1, "witch"}, {0xdb4b, 0, "Sleepy Toadstool"}, {0xdb4c, 20, "raccoon"},
            {0xdb48, 1, "Tail Key"}, {0xdb11, 1, "Tail Cave"}, {0xdb65, 2, "something happened"}, {0xdb56, 0x80, "BowWow was taken"},
            {0xdb56, 1, "Bottle Grotto"}, {0xdb66, 2, "bring BowWow back"}, {0xdb56, 0, "buy the shovel"}, {0xdb04, 11, "Kiki"},
            {0xdb0e, 5, "five Golden Leaves in"}, {0xdb15, 5, "Richard"}, {0xdb15, 6, "Key Cavern"}, {0xdb67, 2, "walrus sleeps"},
            {0xdb73, 1, "lead Marin"}, {0xdb12, 1, "Angler's Tunnel"}, {0xdb68, 2, "Catfish's Maw"}, {0xdb79, 1, "House by the Bay"},
            {0xdb7a, 1, "his grave"}, {0xdb69, 2, "Face Key"}, {0xdb13, 1, "Face Shrine (level 6)"}, {0xdb6a, 2, "get the Ocarina"},
            {0xdb05, 9, "Mamu"}, {0xdb49, 1, "wake the rooster"}, {0xdb7b, 1, "Bird Key"}, {0xdb14, 1, "Eagle's Tower"},
            {0xdb6b, 2, "Turtle Rock"}, {0xdb6c, 2, "Magnifying Lens"}, {0xdb0e, 0x0e, "all eight instruments"},
        };
        game.set(0xdb02, 1);
        for (const Change& change : CHANGES){
            game.set(change.address, change.value);
            const std::string text = expert->advice();
            checks.check(holds(text, change.next), std::string("not \"") + change.next + "\" but " + text.substr(0, 90));
        }
        return checks.result();
    }
};

class Test_Walks : public UnitTest{
public:
    Test_Walks() : UnitTest("ClaudePlays::LinksAwakening - walks through rooms"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        const auto at = [](SmallZelda& game, int column, int row){
            return game.get(0xff98) / 16 == column && (game.get(0xff99) - 4) / 16 == row;
        };
        {
            SmallZelda game;
            game.drawn[0xa2] = {
                "..........",
                ".#######..",
                ".#.....#..",
                ".#.###.#..",
                ".#.#D#.#..",
                ".#.....#..",
                ".###.###..",
                "..........",
            };
            game.enter(0xa2, 9 * 16 + 3, 7 * 16 + 11);
            const std::unique_ptr<GameExpert> expert = make_links_awakening_expert(game.memory, zelda_header());
            PlayResult result = expert->run(call_of("walk_to", "{\"column\":2,\"row\":2}"), game);
            checks.check(!result.is_error && at(game, 2, 2) && holds(result.text, "Link is there: tile (2,2)"), "around walls: " + result.text);
            checks.check(game.frames < 700, "around walls took " + std::to_string(game.frames));
            result = expert->run(call_of("walk_to", "{\"column\":3,\"row\":3}"), game);
            checks.check(result.is_error && holds(result.text, "No way"), "into a wall: " + result.text);
            result = expert->run(call_of("walk_to", "{\"column\":3,\"row\":3,\"next_to\":true}"), game);
            checks.check(!result.is_error, "beside a wall: " + result.text);
            result = expert->run(call_of("walk_to", "{\"column\":4,\"row\":4}"), game);
            checks.check(holds(result.text, "another room") && holds(result.text, "a house, room A3"), "through a door: " + result.text);
            result = expert->run(call_of("go_to_room", "{\"room\":\"F2\"}"), game);
            checks.check(result.is_error && holds(result.text, "inside"), "go_to_room from inside: " + result.text);
        }
        {
            //  Through rooms of the game, down a ledge on the way.
            SmallZelda game;
            game.set(0xdb44, 1);
            game.drawn[0xd0] = {
                "#########.",
                "#.........",
                "#.........",
                "#####v####",
                "#........#",
                "#.........",
                "#.........",
                "#...##v###",
            };
            game.enter(0xa2, 88, 112);
            const std::unique_ptr<GameExpert> expert = make_links_awakening_expert(game.memory, zelda_header());
            std::string last = expert->run(call_of("go_to_room", "{\"room\":\"B1\"}"), game).text;
            checks.check(game.get(0xfff6) == 0xb1 && holds(last, "Link is in room B1 (Mabe Village"), "two rooms on: " + last);
            game.enter(0xd0, 152, 32);
            last = expert->run(call_of("go_to_room", "{\"room\":\"E0\"}"), game).text;
            checks.check(game.get(0xfff6) == 0xe0, "down two ledges: " + last);
            checks.check(expert->run(call_of("go_to_room", "{\"room\":\"beach\"}"), game).is_error, "a room without a number");
            last = expert->run(call_of("leave_room", "{\"side\":\"left\"}"), game).text;
            checks.check(holds(last, "no way on foot"), "out of the world: " + last);
        }
        {
            //  Bushes with and without the sword, and a ledge.
            SmallZelda game;
            game.drawn[0xb2] = {
                "####.#####",
                "####b#####",
                "#........#",
                "vvvvvvvvvv",
                "##########",
                "..........",
                "..........",
                "####.#####",
            };
            game.enter(0xb2, 4 * 16 + 8, 2 * 16 + 16);
            const std::unique_ptr<GameExpert> expert = make_links_awakening_expert(game.memory, zelda_header());
            PlayResult result = expert->run(call_of("walk_to", "{\"column\":4,\"row\":0}"), game);
            checks.check(result.is_error, "through a bush without a sword: " + result.text);
            game.set(0xdb4e, 1);
            game.set(0xdb01, 1);
            result = expert->run(call_of("walk_to", "{\"column\":4,\"row\":0}"), game);
            checks.check(!result.is_error && at(game, 4, 0), "through a bush: " + result.text);
            result = expert->run(call_of("walk_to", "{\"column\":7,\"row\":6}"), game);
            checks.check(!result.is_error && at(game, 7, 6), "down a ledge: " + result.text);
            result = expert->run(call_of("walk_to", "{\"column\":4,\"row\":0}"), game);
            checks.check(result.is_error, "up a ledge: " + result.text);
        }
        {
            //  Something stands in the way: it stops and says so.
            SmallZelda game;
            game.drawn[0xa2] = std::vector<std::string>(8, "..........");
            game.enter(0xa2, 24, 48);
            game.place(2, OCTOROK, 5, 2, false);
            const std::unique_ptr<GameExpert> expert = make_links_awakening_expert(game.memory, zelda_header());
            const PlayResult result = expert->run(call_of("walk_to", "{\"column\":8,\"row\":2}"), game);
            checks.check(game.hits_taken == 0 ? at(game, 8, 2) : holds(result.text, "Link was hurt"), "past a monster: " + result.text);
        }
        return checks.result();
    }
};

class Test_Fights : public UnitTest{
public:
    Test_Fights() : UnitTest("ClaudePlays::LinksAwakening - sword, items and texts"){}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks checks;
        {
            SmallZelda game;
            game.drawn[0xa2] = {
                "..........", "..........", "...####...", "..........", "..........", "..........", "..........", "..........",
            };
            game.enter(0xa2, 24, 32);
            const std::unique_ptr<GameExpert> expert = make_links_awakening_expert(game.memory, zelda_header());
            checks.check(expert->run(call_of("attack"), game).is_error, "a fight without a sword");
            game.set(0xdb4e, 1);
            game.set(0xdb02, 1);
            game.set(0xdb00, 4);
            game.set(0xdb05, 10);
            checks.check(holds(expert->run(call_of("attack"), game).text, "equip it first"), "a fight with the sword in the bag");
            PlayResult result = expert->run(call_of("equip", "{\"item\":\"Sword\",\"button\":\"A\"}"), game);
            checks.check(!result.is_error && game.get(0xdb01) == 1 && game.get(0xdb95) == 0x0b, "the sword on A: " + result.text);
            result = expert->run(call_of("equip", "{\"item\":\"roc's feather\",\"button\":\"B\"}"), game);
            checks.check(!result.is_error && game.get(0xdb00) == 10, "the feather on B: " + result.text);
            result = expert->run(call_of("equip", "{\"item\":\"sword\",\"button\":\"B\"}"), game);
            checks.check(!result.is_error && game.get(0xdb00) == 1, "the sword from A to B: " + result.text);
            result = expert->run(call_of("equip", "{\"item\":\"bow\",\"button\":\"B\"}"), game);
            checks.check(result.is_error, "an item Link does not have: " + result.text);
            checks.check(expert->run(call_of("attack"), game).is_error, "a fight without a monster");
            for (const bool moves : {false, true}){
                game.moves = moves;
                game.enter(0xa2, 24, 32);
                game.place(2, OCTOROK, 6, 5, false);
                result = expert->run(call_of("attack"), game);
                checks.check(holds(result.text, "beaten") && game.get(0xc282) == 0, "a fight: " + result.text);
            }
            checks.check(game.hits_taken <= 2, "hurt " + std::to_string(game.hits_taken) + " times");
        }
        {
            SmallZelda game;
            game.drawn[0xa2] = std::vector<std::string>(8, "..........");
            game.enter(0xa2, 24, 32);
            game.place(0, MARIN, 5, 4, true);
            game.write_text(1, 0x16, 0x5000, "You are on the  island, Link!   It's a nice day.", false);
            game.write_text(0x112, 0x09, 0x6000, "Buy it?             Yes  No", true);
            const std::unique_ptr<GameExpert> expert = make_links_awakening_expert(game.memory, zelda_header());
            checks.check(expert->run(call_of("read_dialog"), game).is_error, "reading without a text");
            PlayResult result = expert->run(call_of("walk_to", "{\"column\":5,\"row\":4,\"next_to\":true}"), game);
            checks.check(!result.is_error, "to a person: " + result.text);
            PadInput a;
            a.buttons = {"A"};
            game.hold(a, std::chrono::milliseconds(84));
            game.wait(std::chrono::milliseconds(200));
            checks.check(holds(expert->sees(), "\"You are on the island, Link! It's a nice day.\""), expert->sees());
            checks.check(expert->run(call_of("leave_room", "{\"side\":\"left\"}"), game).is_error, "walking while a text is open");
            result = expert->run(call_of("read_dialog"), game);
            checks.check(holds(result.text, "It's a nice day") && game.get(0xc19f) == 0, "to the end: " + result.text);
            game.asks = true;
            game.open_text(0x112);
            result = expert->run(call_of("read_dialog"), game);
            checks.check(holds(result.text, "Buy it?") && holds(result.text, "It asks") && game.answered == 0, "a question: " + result.text);
            result = expert->run(call_of("read_dialog", "{\"answer\":2}"), game);
            checks.check(game.answered == 2 && game.get(0xc19f) == 0, "the answer: " + result.text);
        }
        {
            //  The first edition: the text comes from the picture.
            SmallZelda game(false);
            game.enter(0xa2, 88, 112);
            game.open_text(1);
            const std::unique_ptr<GameExpert> expert = make_links_awakening_expert(game.memory, zelda_header());
            const PlayResult result = expert->run(call_of("read_dialog"), game);
            checks.check(holds(result.text, "what the picture says") && game.get(0xc19f) == 0, "from the picture: " + result.text);
        }
        return checks.result();
    }
};

}


void add_tests_LinksAwakening(UnitTestDatabase& database){
    database.add<Test_Header>();
    database.add<Test_Rooms>();
    database.add<Test_Sees>();
    database.add<Test_Story>();
    database.add<Test_Walks>();
    database.add<Test_Fights>();
}


}
}
}
