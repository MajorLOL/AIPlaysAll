/*  AIPlaysAll: a Game Boy Pokemon game, as a story sees it
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Both families of games have readers and routines of the same shape
 *  (ClaudePlays/GameBoy/), each in a namespace of its own: SideOf is written
 *  once, and what differs is in Gen1 and Gen2.
 *
 *  Which species evolves into which: from pret/pokecrystal
 *  (data/pokemon/evos_attacks.asm).
 *
 */

#include <algorithm>
#include <array>
#include <deque>
#include <functional>
#include <set>
#include <utility>
#include "../ClaudePlays/ClaudePlays_BattleBrain.h"
#include "../ClaudePlays/GameBoy/ClaudePlays_GoldSilverCrystal.h"
#include "../ClaudePlays/GameBoy/ClaudePlays_RedBlueYellow.h"
#include "GameBoyStory_Side.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace GameBoyStory{

using namespace ClaudePlays;


int Question::find(const std::string& word) const{
    const std::string wanted = RedBlueYellow::short_form(word);
    int part = -1;
    for (size_t c = 0; c < entries.size(); c++){
        const std::string entry = RedBlueYellow::short_form(entries[c]);
        if (entry == wanted){
            return (int)c;
        }
        if (part < 0 && !wanted.empty() && entry.compare(0, wanted.size(), wanted) == 0){
            part = (int)c;
        }
    }
    return part;
}


namespace{


//  The first of the family of each species, by its number in the National Dex.
const std::array<uint8_t, 251> FAMILIES = {
    1, 1, 1, 4, 4, 4, 7, 7, 7, 10, 10, 10, 13, 13, 13, 16, 16, 16, 19, 19, 21, 21, 23, 23, 172, 172, 27, 27, 29, 29,
    29, 32, 32, 32, 173, 173, 37, 37, 174, 174, 41, 41, 43, 43, 43, 46, 46, 48, 48, 50, 50, 52, 52, 54, 54, 56, 56, 58, 58, 60,
    60, 60, 63, 63, 63, 66, 66, 66, 69, 69, 69, 72, 72, 74, 74, 74, 77, 77, 79, 79, 81, 81, 83, 84, 84, 86, 86, 88, 88, 90,
    90, 92, 92, 92, 95, 96, 96, 98, 98, 100, 100, 102, 102, 104, 104, 236, 236, 108, 109, 109, 111, 111, 113, 114, 115, 116, 116, 118, 118, 120,
    120, 122, 123, 238, 239, 240, 127, 128, 129, 129, 131, 132, 133, 133, 133, 133, 137, 138, 138, 140, 140, 142, 143, 144, 145, 146, 147, 147, 147, 150,
    151, 152, 152, 152, 155, 155, 155, 158, 158, 158, 161, 161, 163, 163, 165, 165, 167, 167, 41, 170, 170, 172, 173, 174, 175, 175, 177, 177, 179, 179,
    179, 43, 183, 183, 185, 60, 187, 187, 187, 190, 191, 191, 193, 194, 194, 133, 133, 198, 79, 200, 201, 202, 203, 204, 204, 206, 207, 95, 209, 209,
    211, 123, 213, 214, 215, 216, 216, 218, 218, 220, 220, 222, 223, 223, 225, 226, 227, 228, 228, 116, 231, 231, 137, 234, 235, 236, 236, 238, 239, 240,
    241, 113, 243, 244, 245, 246, 246, 246, 249, 250, 251,
};

const int MOVE_CUT = 15;
const int MOVE_FLY = 19;
const int MOVE_SURF = 57;
const int MOVE_STRENGTH = 70;
const int MOVE_FLASH = 148;
const int MOVE_WHIRLPOOL = 250;
const int MOVE_WATERFALL = 127;

bool in_text(const std::string& text, const char* part){
    return text.find(part) != std::string::npos;
}

std::string quoted(const std::string& text){
    std::string ret = "\"";
    for (const char letter : text){
        if (letter == '"' || letter == '\\'){
            ret += '\\';
        }
        ret += (unsigned char)letter < 0x20 ? ' ' : letter;
    }
    return ret + "\"";
}
//  Of what a routine tells only what the game said: 'The game said: "..." Now
//  a choice waits: ...'.
std::string game_words(const std::string& text){
    const std::string begin = "The game said: \"";
    const size_t from = text.find(begin);
    if (from == std::string::npos){
        return std::string();
    }
    const size_t first = from + begin.size();
    const size_t end = text.find('"', first);
    return text.substr(first, end == std::string::npos ? std::string::npos : end - first);
}
std::string as_json(const Input& input){
    const std::array<const char*, 10> numbers = {
        "x", "y", "to_x", "to_y", "map_number", "person_number", "count", "stop_below", "", "",
    };
    std::string ret = "{";
    for (const std::pair<std::string, std::string>& one : input){
        const bool number =
            !one.second.empty() && std::all_of(one.second.begin(), one.second.end(), [](char c){ return c >= '0' && c <= '9'; }) &&
            std::any_of(numbers.begin(), numbers.end(), [&](const char* name){ return one.first == name; });
        ret += (ret.size() > 1 ? "," : "") + quoted(one.first) + ":" + (number ? one.second : quoted(one.second));
    }
    return ret + "}";
}


struct Gen1{
    using Memory = RedBlueYellow::Memory;
    using World = RedBlueYellow::World;
    using Routines = RedBlueYellow::Routines;
    using Menu = RedBlueYellow::Menu;
    using Member = RedBlueYellow::Member;
    using MapData = RedBlueYellow::MapData;
    using Person = RedBlueYellow::Person;
    using Ground = RedBlueYellow::Ground;
    using Edition = RedBlueYellow::Edition;
    using MapNumber = uint8_t;
    static constexpr int GENERATION = 1;
    static constexpr BattleBrain::Generation RULES = BattleBrain::Generation::RED_BLUE_YELLOW;
    //  wOptions
    static constexpr uint8_t FAST = 1, SPEED_BITS = 0x0f;

    static std::string name(Edition edition){
        return edition == Edition::RED ? "Pokemon Red" : edition == Edition::BLUE ? "Pokemon Blue" : "Pokemon Yellow";
    }
    static int number(Edition edition){
        //  Yellow has a story of its own.
        return edition == Edition::BLUE ? 1 : 0;
    }
    static std::string item_name(uint16_t item){ return RedBlueYellow::item_name((uint8_t)item); }
    static std::string map_name(Edition, uint16_t map){ return RedBlueYellow::map_name((uint8_t)map); }
    static int machine_move(uint16_t item){ return RedBlueYellow::machine_move((uint8_t)item); }
    static bool is_map(Edition, uint16_t map){ return map < RedBlueYellow::Maps::COUNT; }
    static bool egg(const Member&){ return false; }
    static bool gone(Memory& memory, uint16_t number){ return memory.is_gone(number); }
    static uint32_t badges(Memory& memory){ return memory.badges(); }
    static int events(){ return 320; }
    static uint16_t towns(const Memory& memory){ return memory.at().wTownVisitedFlag; }
    static std::vector<RedBlueYellow::Stack> bag(Memory& memory){ return memory.bag(); }
    static bool is_ball(uint8_t item){ return item >= 0x01 && item <= 0x04; }
    static bool has_machine(Memory& memory, uint16_t item){ return memory.count_of((uint8_t)item) > 0; }
    static std::vector<std::pair<uint16_t, int>> medicine(){
        //  POTION, SUPER POTION, FRESH WATER, SODA POP, LEMONADE, HYPER POTION, MAX POTION, FULL RESTORE
        return {{0x14, 20}, {0x3c, 50}, {0x13, 50}, {0x3d, 60}, {0x3e, 80}, {0x12, 200}, {0x11, 999}, {0x10, 999}};
    }
    static bool switch_can(Memory& memory, int& x, int& y){
        if (memory.happened(RedBlueYellow::Event::SECOND_LOCK_OPENED) || memory.map() != RedBlueYellow::Maps::VERMILION_GYM){
            return false;
        }
        const bool second = memory.happened(RedBlueYellow::Event::FIRST_LOCK_OPENED);
        const int can = memory.read8(second ? memory.at().wSecondLockTrashCanIndex : memory.at().wFirstLockTrashCanIndex);
        x = 1 + can / 3 * 2;
        y = 7 + can % 3 * 2;
        return can < 15;
    }
    static bool wild_ground(const MapData& map, Tile place){
        const Ground ground = map.ground(place);
        return map.outside() ? ground == Ground::GRASS : ground == Ground::GRASS || ground == Ground::FLOOR;
    }
};

struct Gen2{
    using Memory = GoldSilverCrystal::Memory;
    using World = GoldSilverCrystal::World;
    using Routines = GoldSilverCrystal::Routines;
    using Menu = GoldSilverCrystal::Menu;
    using Member = GoldSilverCrystal::Member;
    using MapData = GoldSilverCrystal::MapData;
    using Person = GoldSilverCrystal::Person;
    using Ground = GoldSilverCrystal::Ground;
    using Edition = GoldSilverCrystal::Edition;
    using MapNumber = uint16_t;
    static constexpr int GENERATION = 2;
    static constexpr BattleBrain::Generation RULES = BattleBrain::Generation::GOLD_SILVER_CRYSTAL;
    static constexpr uint8_t FAST = 1, SPEED_BITS = 0x07;

    static std::string name(Edition edition){
        return edition == Edition::GOLD ? "Pokemon Gold" : edition == Edition::SILVER ? "Pokemon Silver" : "Pokemon Crystal";
    }
    static int number(Edition edition){
        //  Crystal has a story of its own.
        return edition == Edition::SILVER ? 1 : 0;
    }
    static std::string item_name(uint16_t item){ return GoldSilverCrystal::item_name((uint8_t)item); }
    static std::string map_name(Edition edition, uint16_t map){ return GoldSilverCrystal::map_name(edition, map); }
    static int machine_move(uint16_t item){ return GoldSilverCrystal::machine_move((uint8_t)item); }
    static bool is_map(Edition edition, uint16_t map){ return GoldSilverCrystal::is_map(edition, map); }
    static bool egg(const Member& member){ return member.egg; }
    static bool gone(Memory& memory, uint16_t number){ return memory.flag(number); }
    static uint32_t badges(Memory& memory){ return memory.badges(); }
    static int events(){ return 256; }
    static uint16_t towns(const Memory& memory){ return memory.at().wVisitedSpawns; }
    static std::vector<GoldSilverCrystal::Stack> bag(Memory& memory){ return memory.bag(); }
    static bool is_ball(uint8_t item){ return GoldSilverCrystal::is_ball(item); }
    static std::vector<std::pair<uint16_t, int>> medicine(){
        //  BERRY, POTION, GOLD BERRY, FRESH WATER, SUPER POTION, SODA POP, LEMONADE, MOOMOO MILK, HYPER POTION,
        //  MAX POTION, FULL RESTORE
        return {
            {0xad, 10}, {0x12, 20}, {0xae, 30}, {0x2e, 50}, {0x11, 50}, {0x2f, 60}, {0x30, 80}, {0x48, 100}, {0x10, 200},
            {0x0f, 999}, {0x0e, 999},
        };
    }
    static bool switch_can(Memory&, int&, int&){ return false; }
    static bool wild_ground(const MapData& map, Tile place){
        const Ground ground = map.ground(place);
        return map.outside() ? ground == Ground::GRASS : ground == Ground::GRASS || ground == Ground::FLOOR;
    }
};


template <typename Family>
class SideOf final : public GameSide{
    using Edition = typename Family::Edition;
    using Menu = typename Family::Menu;
    using MapData = typename Family::MapData;
    using Person = typename Family::Person;
    using MapNumber = typename Family::MapNumber;

public:
    SideOf(StoryConsole& console, GameBus& bus, Edition edition)
        : m_console(console)
        , m_edition(edition)
        , m_memory(bus, edition)
        , m_world(m_memory)
        , m_pad(console)
    {}

    virtual std::string name() const override{ return Family::name(m_edition); }
    virtual int edition() const override{ return Family::number(m_edition); }
    virtual int generation() const override{ return Family::GENERATION; }

    virtual void look() override{ m_memory.fresh(); }
    virtual bool in_game() override{ return m_memory.in_game(); }
    virtual bool free_to_walk() override{ return m_memory.in_game() && m_memory.free_to_walk(); }
    virtual Place place() override{
        Place ret;
        ret.map = m_memory.map();
        const Tile player = m_memory.player();
        ret.x = player.x;
        ret.y = player.y;
        ret.words = map_name(ret.map) + " (" + std::to_string(ret.x) + ", " + std::to_string(ret.y) + ")";
        return ret;
    }
    virtual int battle() override{ return m_memory.battle(); }
    virtual std::pair<int, int> foe() override{
        const typename Family::Member foe = m_memory.foe();
        return {foe.dex, foe.level};
    }
    virtual int fighter() override{ return m_memory.fighting_member(); }

    virtual Question question() override{
        Question ret;
        const Menu menu = m_memory.menu();
        switch (menu.kind){
        case Menu::Kind::NAMING:
            ret.naming = true;
            break;
        case Menu::Kind::PARTY:
            ret.party = true;
            ret.entries = menu.entries;
            break;
        case Menu::Kind::PLAIN:
        case Menu::Kind::LIST:
        case Menu::Kind::QUANTITY:
            ret.entries = menu.entries;
            if (ret.entries.empty()){
                ret.entries.push_back("?");
            }
            break;
        default:
            return ret;
        }
        const std::array<std::string, 2> lines = m_memory.screen().box_lines();
        ret.asked = short_words(m_said.substr(m_said.size() > 300 ? m_said.size() - 300 : 0) + lines[0] + lines[1]);
        return ret;
    }

    virtual std::vector<Mate> team() override{
        std::vector<Mate> ret;
        for (const typename Family::Member& member : m_memory.team()){
            Mate mate;
            mate.dex = member.dex;
            mate.species = member.species_name;
            mate.nickname = member.nickname;
            mate.level = member.level;
            mate.hp = member.hp;
            mate.max_hp = member.max_hp;
            mate.ill = member.status != 0;
            mate.egg = Family::egg(member);
            for (const typename Family::Member::Move& move : member.moves){
                const BattleBrain::Move known = BattleBrain::move_by_number(Family::RULES, move.number);
                mate.moves.push_back(MateMove{move.number, move.name, move.pp, known.pp});
            }
            ret.push_back(std::move(mate));
        }
        return ret;
    }
    virtual int money() override{ return m_memory.money(); }
    virtual int count_of(uint16_t item) override{ return m_memory.count_of((uint8_t)item); }
    virtual std::vector<std::pair<uint16_t, int>> medicine() override{
        std::vector<std::pair<uint16_t, int>> ret;
        for (const std::pair<uint16_t, int>& one : Family::medicine()){
            if (count_of(one.first) > 0){
                ret.push_back(one);
            }
        }
        return ret;
    }
    virtual int balls() override{
        int ret = 0;
        for (const auto& stack : Family::bag(m_memory)){
            ret += Family::is_ball(stack.item) ? stack.count : 0;
        }
        return ret;
    }

    virtual bool holds(const Condition& condition) override{
        return is_so(condition) != condition.is_not;
    }
    virtual uint64_t mark() override{
        uint64_t ret = 1469598103934665603u;
        const auto add = [&](uint64_t value){
            ret = (ret ^ value) * 1099511628211u;
        };
        for (const uint8_t byte : m_memory.read(m_memory.at().wEventFlags, (size_t)Family::events())){
            add(byte);
        }
        for (const typename Family::Member& member : m_memory.team()){
            add((uint64_t)member.dex);
            add((uint64_t)member.level);
            for (const typename Family::Member::Move& move : member.moves){
                add((uint64_t)move.number);
            }
        }
        for (const auto& stack : Family::bag(m_memory)){
            add(stack.item);
            add((uint64_t)stack.count);
        }
        add((uint64_t)m_memory.money());
        add(Family::badges(m_memory));
        return ret;
    }

    virtual std::string item_name(uint16_t item) const override{ return Family::item_name(item); }
    virtual std::string map_name(uint16_t map) const override{ return Family::map_name(m_edition, map); }
    virtual int species(const std::string& name) const override{
        const std::string wanted = short_words(name);
        for (int c = 1; c <= BattleBrain::species_in(Family::RULES); c++){
            if (short_words(BattleBrain::species_by_number(Family::RULES, c).name) == wanted){
                return c;
            }
        }
        return 0;
    }
    virtual int family(int dex) const override{
        return dex >= 1 && dex <= (int)FAMILIES.size() ? FAMILIES[(size_t)dex - 1] : 0;
    }
    virtual bool is_field_move(int move) const override{
        return
            move == MOVE_CUT || move == MOVE_FLY || move == MOVE_SURF || move == MOVE_STRENGTH || move == MOVE_FLASH ||
            move == MOVE_WHIRLPOOL || (Family::GENERATION == 2 && move == MOVE_WATERFALL);
    }
    virtual int move_of_machine(uint16_t item) const override{ return Family::machine_move(item); }
    virtual int move_by_name(const std::string& name) const override{
        const std::string wanted = short_words(name);
        for (int c = 1; c <= BattleBrain::moves_in(Family::RULES) && !wanted.empty(); c++){
            if (short_words(BattleBrain::move_by_number(Family::RULES, c).name) == wanted){
                return c;
            }
        }
        return 0;
    }

    virtual double worth(int dex, int move, const std::vector<int>& others) const override{
        const BattleBrain::Species species = BattleBrain::species_by_number(Family::RULES, dex);
        const BattleBrain::Move data = BattleBrain::move_by_number(Family::RULES, move);
        double ret = force(species, data);
        if (data.power > 0){
            //  Of two of one type the weaker one hardly ever has a turn.
            for (const int other : others){
                const BattleBrain::Move one = BattleBrain::move_by_number(Family::RULES, other);
                if (other != move && one.power > 0 && one.type == data.type && force(species, one) >= ret){
                    ret *= 0.35;
                    break;
                }
            }
        }
        return ret;
    }

    virtual Did run(const std::string& tool, const Input& input) override{
        return run_json(tool, as_json(input));
    }
    virtual Did choose(const std::vector<std::string>& words) override{
        std::string list;
        for (const std::string& word : words){
            list += (list.empty() ? "" : ",") + quoted(word);
        }
        return run_json("choose", "{\"entries\":[" + list + "]}");
    }

    virtual bool is_there(uint16_t map, int person) override{
        m_memory.fresh();
        m_world.update();
        const MapData* const data = m_world.map((MapNumber)map);
        if (data == nullptr){
            return true;
        }
        return std::any_of(data->people.begin(), data->people.end(), [&](const Person& one){
            return one.number == person && !one.gone;
        });
    }
    virtual bool where_is(uint16_t map, int person, int& x, int& y) override{
        m_memory.fresh();
        m_world.update();
        const MapData* const data = m_memory.map() == map ? &m_world.live() : m_world.map((MapNumber)map);
        if (data == nullptr){
            return false;
        }
        for (const Person& one : data->people){
            if (one.number == person && !one.gone){
                x = one.at.x;
                y = one.at.y;
                return true;
            }
        }
        return false;
    }
    virtual bool beside(uint16_t map, int x, int y, int& other_x, int& other_y) override{
        m_memory.fresh();
        m_world.update();
        const MapData* const data = m_world.map((MapNumber)map);
        if (data == nullptr){
            return false;
        }
        for (const ClaudePlays::Step step : {
            ClaudePlays::Step::LEFT, ClaudePlays::Step::RIGHT, ClaudePlays::Step::UP, ClaudePlays::Step::DOWN,
        }){
            const Tile next = next_tile(Tile{x, y}, step);
            if (
                data->inside(next) && Family::wild_ground(*data, next) && data->exit_at(next) == nullptr &&
                data->person_at(next) == nullptr
            ){
                other_x = next.x;
                other_y = next.y;
                return true;
            }
        }
        return false;
    }
    virtual void free_ground(uint16_t map, int& x, int& y) override{
        m_memory.fresh();
        m_world.update();
        const MapData* const data = m_world.map((MapNumber)map);
        if (data == nullptr || data->person_at(Tile{x, y}) == nullptr){
            return;
        }
        std::set<std::pair<int, int>> seen = {{x, y}};
        std::deque<Tile> open = {Tile{x, y}};
        while (!open.empty()){
            const Tile here = open.front();
            open.pop_front();
            int other_x = 0;
            int other_y = 0;
            if (data->person_at(here) == nullptr && beside(map, here.x, here.y, other_x, other_y)){
                x = here.x;
                y = here.y;
                return;
            }
            for (const ClaudePlays::Step step : {
                ClaudePlays::Step::LEFT, ClaudePlays::Step::RIGHT, ClaudePlays::Step::UP, ClaudePlays::Step::DOWN,
            }){
                const Tile next = next_tile(here, step);
                if (
                    data->inside(next) && Family::wild_ground(*data, next) && data->exit_at(next) == nullptr &&
                    seen.insert({next.x, next.y}).second
                ){
                    open.push_back(next);
                }
            }
        }
    }
    virtual bool switch_can(int& x, int& y) override{ return Family::switch_can(m_memory, x, y); }

    virtual Did new_game() override{
        const uint64_t until = m_console.frames() + 60 * 60 * 12;
        int free_for = 0;
        bool asked = false;
        std::string last;
        while (m_console.frames() < until){
            m_memory.fresh();
            if (asked && free_to_walk()){
                if (++free_for >= 8){
                    return Did{true, "A new game has begun: " + place().words + "."};
                }
                m_pad.wait(6);
                continue;
            }
            free_for = 0;
            const Question now = question();
            if (!now){
                //  The title, a text, a clock that is set: A goes on.
                m_pad.press("A", 5, 15);
                continue;
            }
            if (now.naming){
                run_json("type_name", "{\"name\":\"RED\"}");
                continue;
            }
            const std::string word =
                now.find("NEW GAME") >= 0 ? "NEW GAME" :
                now.find("NEW NAME") >= 0 && now.entries.size() > 1 ? now.entries[1] :
                now.find("BOY") >= 0 ? "BOY" :
                now.find("YES") >= 0 ? "YES" : now.entries[0];
            asked = asked || word == "NEW GAME";
            if (!pick(word)){
                m_pad.press("A", 5, 15);
            }
            m_pad.wait(10);
        }
        return Did{false, "The new game does not come to its first room."};
    }

    virtual Did load_save() override{
        const uint64_t until = m_console.frames() + 60 * 60 * 3;
        bool asked = false;
        int free_for = 0;
        while (m_console.frames() < until){
            m_memory.fresh();
            if (asked && free_to_walk()){
                if (++free_for >= 8){
                    return Did{true, "Loaded: " + place().words + "."};
                }
                m_pad.wait(6);
                continue;
            }
            free_for = 0;
            const Question now = question();
            if (now.find("CONTINUE") >= 0){
                asked = true;
                pick("CONTINUE");
                m_pad.wait(30);
                continue;
            }
            if (now.find("NEW GAME") >= 0){
                return Did{false, "There is no saved game on the cartridge."};
            }
            m_pad.press(asked || m_console.frames() % 3 != 0 ? "A" : "START", 5, 25);
        }
        return Did{false, "The saved game does not start."};
    }

    virtual Did save() override{
        m_memory.fresh();
        const Did opened = choose({"START", "SAVE"});
        bool saved = in_text(short_words(opened.text), "savedthegame");
        for (int c = 0; c < 8; c++){
            m_memory.fresh();
            if (free_to_walk()){
                break;
            }
            const Question now = question();
            const Did next = now.find("YES") >= 0 ? choose({"YES"}) : run_json("talk", "{}");
            saved = saved || in_text(short_words(next.text), "savedthegame");
        }
        if (!saved){
            return Did{false, "The game does not say that it was saved. " + opened.text};
        }
        return Did{true, "Saved."};
    }

    virtual Did set_options() override{
        const auto options = [&]{
            m_memory.fresh();
            return m_memory.read8(m_memory.at().wOptions);
        };
        const auto good = [&](int row){
            const uint8_t now = options();
            switch (row){
            case 0: return (now & Family::SPEED_BITS) == Family::FAST;
            case 1: return (now & 0x80) != 0;       //  No pictures of the moves
            default: return (now & 0x40) != 0;      //  SET
            }
        };
        if (good(0) && good(1) && good(2)){
            return Did{true, "The options are right already."};
        }
        if (!choose_start("OPTION")){
            return Did{false, "The options do not open."};
        }
        m_pad.wait(40);
        for (int row = 0; row < 3; row++){
            for (int c = 0; c < 8 && !good(row); c++){
                m_pad.press(c < 4 ? "LEFT" : "RIGHT", 4, 10);
                if (!good(row) && Family::GENERATION == 1){
                    //  (It is written down when the screen is left.)
                    continue;
                }
            }
            m_pad.press("DOWN", 4, 10);
        }
        m_pad.press("B", 5, 40);
        for (int c = 0; c < 6; c++){
            m_memory.fresh();
            if (free_to_walk()){
                break;
            }
            m_pad.press("B", 5, 20);
        }
        return good(0) && good(1) && good(2)
            ? Did{true, "Text FAST, no battle animations, battle style SET."}
            : Did{false, "The options could not all be set."};
    }

private:
    StoryConsole& m_console;
    const Edition m_edition;
    typename Family::Memory m_memory;
    typename Family::World m_world;
    ExactPad m_pad;
    //  What the last routine read.
    std::string m_said;

    static std::string short_words(const std::string& text){ return RedBlueYellow::short_form(text); }

    static double force(const BattleBrain::Species& species, const BattleBrain::Move& move){
        using Effect = BattleBrain::Effect;
        using Type = BattleBrain::Type;
        const double hits = move.accuracy == 0 ? 1.0 : move.accuracy / 100.0;
        if (move.power <= 1){
            switch (move.effect){
            case Effect::PUTS_TO_SLEEP: return 34 * hits;
            case Effect::LEVEL_DAMAGE:  return 55 * hits;
            case Effect::FIXED_DAMAGE:  return 32 * hits;
            case Effect::HALF_OF_HP:    return 38 * hits;
            case Effect::PARALYZES:     return 26 * hits;
            case Effect::HEALS_USER:    return 24;
            case Effect::LEECH_SEED:    return 18 * hits;
            case Effect::RAISES_STATS:  return move.stages >= 2 ? 20 : 12;
            case Effect::CONFUSES:      return 14 * hits;
            case Effect::POISONS:       return 12 * hits;
            case Effect::ONE_HIT_KO:    return 14;
            case Effect::LOWERS_STATS:  return 8 * hits;
            default:                    return 2;
            }
        }
        double ret = move.power * hits;
        const bool special =
            move.type == Type::FIRE || move.type == Type::WATER || move.type == Type::GRASS || move.type == Type::ELECTRIC ||
            move.type == Type::PSYCHIC || move.type == Type::ICE || move.type == Type::DRAGON || move.type == Type::DARK;
        const double both = species.attack + species.sp_attack;
        if (both > 0){
            ret *= 2 * (special ? species.sp_attack : species.attack) / both;
        }
        if (move.type == species.first || move.type == species.second){
            ret *= 1.5;
        }
        if (move.type == Type::NORMAL){
            ret *= 0.85;        //  Good against nothing.
        }
        switch (move.effect){
        case Effect::TWO_HITS:          ret *= 2; break;
        case Effect::TWO_TO_FIVE_HITS:  ret *= 3; break;
        case Effect::RECHARGES:         ret *= 0.55; break;
        case Effect::CHARGES:           ret *= 0.5; break;
        case Effect::EXPLODES:          ret *= 0.08; break;
        case Effect::DREAM_EATER:       ret *= 0.1; break;
        case Effect::RECOIL:            ret *= 0.85; break;
        case Effect::TRAPS:             ret *= 1.2; break;
        case Effect::DRAINS:            ret *= 1.2; break;
        default: break;
        }
        if (move.pp > 0 && move.pp <= 5){
            ret *= 0.75;        //  It has to last a gym.
        }
        return ret;
    }

    bool is_so(const Condition& condition){
        switch (condition.what){
        case What::EVENT:
            return (m_memory.read8((uint16_t)(m_memory.at().wEventFlags + condition.a / 8)) >> (condition.a % 8) & 1) != 0;
        case What::GONE:
            return Family::gone(m_memory, condition.a);
        case What::ITEM:
            return count_of(condition.a) >= std::max<int>(condition.b, 1);
        case What::BADGE:
            return (Family::badges(m_memory) >> condition.a & 1) != 0;
        case What::MAP:
            return m_memory.map() == condition.a;
        case What::SPECIES:
            for (const typename Family::Member& member : m_memory.team()){
                if (!Family::egg(member) && member.dex >= condition.a && family(member.dex) == family(condition.a)){
                    return true;
                }
            }
            return false;
        case What::MOVE:
            for (const typename Family::Member& member : m_memory.team()){
                if (!Family::egg(member) && member.knows(condition.a)){
                    return true;
                }
            }
            return false;
        case What::LEVEL:{
            const std::vector<typename Family::Member> team = m_memory.team();
            return !team.empty() && team[0].level >= condition.a;
        }
        case What::TOWN:
            return (m_memory.read8((uint16_t)(Family::towns(m_memory) + condition.a / 8)) >> (condition.a % 8) & 1) != 0;
        case What::MONEY:
            return m_memory.money() >= condition.a * 100;
        case What::HALL:
            return m_memory.story().halls_of_fame > 0;
        case What::TEAM:
            return m_memory.team().size() >= condition.a;
        }
        return false;
    }

    Did run_json(const std::string& tool, const std::string& json){
        using Routines = typename Family::Routines;
        const std::pair<const char*, PlayResult (Routines::*)(const ToolInput&)> tools[] = {
            {"walk_to", &Routines::walk_to}, {"talk", &Routines::talk}, {"choose", &Routines::choose}, {"battle", &Routines::battle},
            {"item", &Routines::item}, {"shop", &Routines::shop}, {"heal", &Routines::heal}, {"field_move", &Routines::field_move},
            {"elevator", &Routines::elevator}, {"clean_bag", &Routines::clean_bag}, {"type_name", &Routines::type_name},
        };
        for (const auto& one : tools){
            if (tool != one.first){
                continue;
            }
            m_memory.fresh();
            PlayCall call;
            call.name = tool;
            call.input = json;
            Routines routines(m_memory, m_world, m_console);
            const PlayResult result = (routines.*one.second)(ToolInput(call));
            m_memory.fresh();
            m_said = game_words(result.text);
            return Did{!result.is_error, result.text};
        }
        return Did{false, "There is no routine \"" + tool + "\"."};
    }

    //  An entry of the menu that waits: nothing is read afterwards.
    bool pick(const std::string& word){
        for (int c = 0; c < 60; c++){
            m_memory.fresh();
            const Menu menu = m_memory.menu();
            const int entry = menu.find(word);
            if (entry < 0){
                m_pad.wait(6);
                if (c > 10){
                    return false;
                }
                continue;
            }
            if (menu.current == entry){
                m_pad.press("A", 5, 12);
                return true;
            }
            m_pad.press(menu.current < entry ? "DOWN" : "UP", 4, 8);
        }
        return false;
    }
    bool choose_start(const std::string& word){
        for (int c = 0; c < 4; c++){
            m_memory.fresh();
            if (free_to_walk()){
                m_pad.press("START", 5, 25);
            }
            if (pick(word)){
                return true;
            }
        }
        return false;
    }
};


}


std::unique_ptr<GameSide> make_red_blue_yellow_side(StoryConsole& console, GameBus& bus, std::string& problem){
    RedBlueYellow::Edition edition = RedBlueYellow::Edition::RED;
    if (!RedBlueYellow::find_edition(bus, read_cartridge_header(bus), edition)){
        problem = "The game in the emulator is not an English Pokemon Red, Blue or Yellow.";
        return nullptr;
    }
    return std::make_unique<SideOf<Gen1>>(console, bus, edition);
}
std::unique_ptr<GameSide> make_gold_silver_crystal_side(StoryConsole& console, GameBus& bus, std::string& problem){
    GoldSilverCrystal::Edition edition = GoldSilverCrystal::Edition::GOLD;
    if (!GoldSilverCrystal::find_edition(bus, read_cartridge_header(bus), edition)){
        problem = "The game in the emulator is not an English Pokemon Gold, Silver or Crystal.";
        return nullptr;
    }
    return std::make_unique<SideOf<Gen2>>(console, bus, edition);
}


}
}
}
