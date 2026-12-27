/*  AIPlaysAll AI Plays: Pokemon Trading Card Game in an emulator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <deque>
#include <map>
#include <set>
#include <utility>
#include <vector>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "../ClaudePlays_AnyGame.h"
#include "../ClaudePlays_TilePath.h"
#include "ClaudePlays_ExactPad.h"
#include "ClaudePlays_TradingCardGame.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{

namespace TradingCardGame{

static const char* const COLORS[7] = {"Fire", "Grass", "Lightning", "Water", "Fighting", "Psychic", "Colorless"};

std::string missing_energy(const Energy& cost, const Energy& has){
    std::string ret;
    int left = 0;
    for (size_t color = 0; color < 6; color++){
        const int less = cost[color] - has[color];
        if (less > 0){
            ret += (ret.empty() ? "" : ", ") + std::to_string(less) + " " + COLORS[color];
        }
        left += std::max(0, -less);
    }
    const int less = cost[6] - left - has[6];
    if (less > 0){
        ret += (ret.empty() ? "" : ", ") + std::to_string(less) + " of any kind";
    }
    return ret;
}

int hit_damage(const Hit& hit){
    int ret = hit.doubled ? hit.damage * 2 : hit.damage;
    if (ret <= 0){
        return 0;
    }
    const int bit = hit.color >= 0 && hit.color < 6 ? 0x80 >> hit.color : 0;
    ret = (hit.weakness & bit) != 0 ? ret * 2 : ret;
    ret -= (hit.resistance & bit) != 0 ? 30 : 0;
    return std::max(0, std::max(0, ret) + hit.plus_powers * 10 - hit.defenders * 20);
}

}


using namespace TradingCardGame;

namespace{

//  The tables of the cartridge.
const int CARD_BANK = 0x0c;
const uint16_t CARDS = 0x4c5c;
const int CARD_COUNT = 228;
const int TEXT_BANK = 0x0d;
const uint16_t TEXTS = 0x4000;
const int PEOPLE_BANK = 0x04;
const uint16_t PEOPLE = 0x58f5;
const int WARP_BANK = 0x07;
const uint16_t WARPS = 0x4099;
//  What the menus have in the memory while they are open.
const int LIST_FUNCTION = 0x5719;
const int LIST_UPDATE = 0x283f;
const int FIELD_FUNCTION = 0x60ce;

const char* const MAPS[0x22] = {
    "world map", "Mason Laboratory", "room with the deck machines", "Ishihara's House", "Fighting Club (entrance)", "Fighting Club (lobby)",
    "Fighting Club", "Rock Club (entrance)", "Rock Club (lobby)", "Rock Club", "Water Club (entrance)", "Water Club (lobby)", "Water Club",
    "Lightning Club (entrance)", "Lightning Club (lobby)", "Lightning Club", "Grass Club (entrance)", "Grass Club (lobby)", "Grass Club",
    "Psychic Club (entrance)", "Psychic Club (lobby)", "Psychic Club", "Science Club (entrance)", "Science Club (lobby)", "Science Club",
    "Fire Club (entrance)", "Fire Club (lobby)", "Fire Club", "Challenge Hall (entrance)", "Challenge Hall (lobby)", "Challenge Hall",
    "Pokemon Dome (entrance)", "Pokemon Dome", "Hall of Honor",
};

//  The places of the world map and where UP, RIGHT, DOWN and LEFT go from each.
struct Spot{
    const char* name;
    uint8_t to[4];
};
const Spot SPOTS[13] = {
    {"nowhere", {0, 0, 0, 0}},
    {"Mason Laboratory", {6, 3, 0, 0}}, {"Ishihara's House", {0, 11, 4, 0}}, {"Fighting Club", {6, 5, 0, 1}}, {"Rock Club", {2, 12, 6, 0}},
    {"Water Club", {7, 0, 0, 3}}, {"Lightning Club", {4, 12, 3, 1}}, {"Grass Club", {9, 0, 5, 8}}, {"Psychic Club", {10, 9, 7, 12}},
    {"Science Club", {10, 0, 7, 8}}, {"Fire Club", {0, 9, 9, 8}}, {"Challenge Hall", {0, 8, 12, 2}}, {"Pokemon Dome", {11, 8, 3, 4}},
};
const char* const DIRECTIONS[4] = {"UP", "RIGHT", "DOWN", "LEFT"};

//  The eight masters, in an order that works with a first deck.
struct Master{
    uint8_t bit;
    const char* name;
    const char* club;
    const char* hint;
};
const Master MASTERS[8] = {
    {0x01, "Mitch", "Fighting Club", "speak with him once: he duels only after his three pupils Michael, Chris and Jessica, who are in other clubs, were beaten. "
        "Psychic cards are strong here"},
    {0x02, "Gene", "Rock Club", "Grass cards are strong here"},
    {0x10, "Amy", "Water Club", "beat the members in the way first. Lightning and Grass cards are strong here"},
    {0x08, "Isaac", "Lightning Club", "he duels only after Jennifer, Nicholas and Brandon. Fighting cards are strong here"},
    {0x80, "Nikki", "Grass Club", "she may be at Ishihara's House at first. Fire cards are strong here"},
    {0x40, "Rick", "Science Club", "beat Joseph first. Psychic and Fighting cards are strong here"},
    {0x04, "Murray", "Psychic Club", "he duels only a player with four medals. Psychic cards of your own are strong here, Fighting ones weak"},
    {0x20, "Ken", "Fire Club", "he duels only a player who owns 300 cards. Water cards are strong here"},
};

struct Attack{
    std::string name;
    std::string text;
    Energy cost{};
    int damage = 0;
    //  0 plain, 1 "+", 2 "-", 3 "x".
    int kind = 0;
    bool power = false;
    bool there() const{ return !name.empty(); }
};
struct Card{
    int id = 0;
    int type = 0xff;
    std::string name;
    int name_text = 0;
    int hp = 0;
    int stage = 0;
    int before_text = 0;
    Attack attacks[2];
    int retreat = 0;
    int weakness = 0;
    int resistance = 0;
    std::string text;
    int level = 0;

    bool pokemon() const{ return type < 8; }
    bool energy() const{ return type >= 8 && type < 0x10; }
    bool trainer() const{ return type == 0x10; }
};

//  A Pokemon on the field.
struct Fighter{
    int deck_index = -1;
    int hp = 0;
    int changed_color = 0;
    int defenders = 0;
    int plus_powers = 0;
    bool may_evolve = false;
    Energy energy{};
};
struct Side{
    std::vector<uint8_t> all;
    std::vector<uint8_t> deck;
    std::vector<Fighter> field;
    std::vector<int> hand;
    int prizes = 0;
    int in_deck = 0;
    int discarded = 0;
    int hand_count = 0;
    int status = 0;
};
struct Duel{
    Side own;
    Side other;
    bool own_turn = false;
    int turns = 0;
    bool energy_played = false;
    bool over = false;
};

struct Menu{
    int item = 0;
    int count = 0;
    int x = 0;
    int y = 0;
    int apart = 0;
    int function = 0;
    int scrolled = 0;
    int list_count = 0;
    int list_function = 0;
    int main_item = 0;
    int screen = 0;
    //  What was opened last; whether it still is, only a press shows.
    bool field() const{ return function == FIELD_FUNCTION && apart == 3; }
    bool list() const{ return x == 1 && y == 3 && function == LIST_UPDATE && list_function == LIST_FUNCTION; }
    //  Yes and no stand beside each other on the second line of a text; the
    //  mark of a text that goes on is lower.
    bool yes_no() const{ return apart == 0 && count == 1 && y == 16; }
    bool choice() const{ return yes_no() || (apart > 0 && count > 0); }
    bool same(const Menu& other) const{
        return x == other.x && y == other.y && apart == other.apart && count == other.count && function == other.function &&
            (!list() || list_count == other.list_count);
    }
    int position() const{ return list() ? scrolled + item : item; }
    int length() const{ return list() ? list_count : count; }
};

struct Person{
    int id = 0;
    int x = 0;
    int y = 0;
    std::string name;
};
struct Room{
    int map = 0;
    int x = 0;
    int y = 0;
    int direction = 0;
    int spot = 0;
    int medals = 0;
    bool moving = false;
    int mode = 0;
    std::vector<Person> people;
    std::vector<uint8_t> ground;
    struct Exit{
        int x = 0;
        int y = 0;
        int map = 0;
    };
    std::vector<Exit> exits;
};

std::string small_letters(std::string text){
    for (char& ch : text){
        ch = (char)std::tolower((unsigned char)ch);
    }
    return text;
}
std::string energy_words(const Energy& energy){
    std::string ret;
    for (size_t color = 0; color < 7; color++){
        if (energy[color] > 0){
            ret += (ret.empty() ? "" : " + ") + std::to_string(energy[color]) + " " + COLORS[color];
        }
    }
    return ret.empty() ? "nothing" : ret;
}
std::string status_words(int status){
    std::string ret;
    switch (status & 0x0f){
    case 1: ret = "confused"; break;
    case 2: ret = "asleep"; break;
    case 3: ret = "paralyzed"; break;
    default: break;
    }
    if ((status & 0x80) != 0){
        ret += std::string(ret.empty() ? "" : " and ") + ((status & 0x40) != 0 ? "badly poisoned" : "poisoned");
    }
    return ret;
}
std::string bits_words(int bits){
    std::string ret;
    for (int color = 0; color < 6; color++){
        if ((bits & (0x80 >> color)) != 0){
            ret += (ret.empty() ? "" : ", ") + std::string(COLORS[color]);
        }
    }
    return ret.empty() ? "nothing" : ret;
}


//  The rooms are counted in half steps: a person takes two of them each way.
class RoomTiles : public TileMap{
public:
    explicit RoomTiles(const Room& room, Tile target) : m_room(room), m_target(target){}
    virtual int width() const override{ return 16; }
    virtual int height() const override{ return 16; }
    bool good(Tile tile) const{
        if (tile.x < 0 || tile.x > 15 || tile.y < 0 || tile.y > 15 || (size_t)(tile.y * 16 + tile.x) >= m_room.ground.size() ||
            (m_room.ground[(size_t)(tile.y * 16 + tile.x)] & 0xc0) != 0
        ){
            return false;
        }
        for (const Person& person : m_room.people){
            if (person.x / 2 == tile.x && person.y / 2 == tile.y){
                return false;
            }
        }
        for (const Room::Exit& exit : m_room.exits){
            if (exit.x / 2 == tile.x && exit.y / 2 == tile.y && !(tile == m_target)){
                return false;
            }
        }
        return true;
    }
    virtual bool can_step(Tile from, Step step, Tile& to) const override{
        to = next_tile(from, step);
        return good(to);
    }

private:
    const Room& m_room;
    Tile m_target;
};


class TradingCardGameExpert : public GameExpert{
public:
    explicit TradingCardGameExpert(GameBus& bus) : m_bus(bus){}

    virtual std::string name() const override{ return "Pokemon Trading Card Game"; }
    virtual std::string instructions() const override;
    virtual std::vector<PlayTool> tools() const override;
    virtual std::string sees() override;
    virtual std::string advice() override;
    virtual PlayResult run(const PlayCall& call, PlayConsole& console) override;

private:
    GameBus& m_bus;
    std::map<int, Card> m_cards;
    std::map<int, std::string> m_texts;
    //  Said once in a duel is enough: what the cards do.
    std::set<int> m_told;

    const std::string& text(int id);
    const Card& card(int id);
    const Card& card_of(const Side& side, int deck_index);

    bool in_duel();
    Side side(int page, int deck);
    Duel duel();
    Menu menu();
    Room room();

    std::string attack_words(const Side& attacker, const Side& target, const Attack& attack, int* damage = nullptr);
    std::string fighter_words(const Side& side, size_t place, const Side& against, bool own);
    std::string card_words(const Card& card, bool always);
    std::string duel_words(bool everything);
    std::string ideas(const Duel& now);
    std::string next_goal(const Room& now);
    std::string room_words(const Room& now);
    static std::string picture_words(PlayConsole& console);

    bool main_menu(ExactPad& pad, int item, int most_frames);
    bool move_to(ExactPad& pad, int position);
    bool wait_field(ExactPad& pad, int most_frames);
    std::string choice_words(const Menu& now, PlayConsole& console);
    PlayResult after_turn(ExactPad& pad, PlayConsole& console, const std::string& done, const Menu& before, int turns = -1);

    PlayResult play_card(const PlayCall& call, PlayConsole& console);
    PlayResult attack(const PlayCall& call, PlayConsole& console);
    PlayResult retreat(const PlayCall& call, PlayConsole& console);
    PlayResult end_turn(PlayConsole& console);
    PlayResult pick(const PlayCall& call, PlayConsole& console);
    PlayResult travel(const PlayCall& call, PlayConsole& console);
    PlayResult walk_to(const PlayCall& call, PlayConsole& console);
};


//  A text of the cartridge by its number: three bytes say where it is.
const std::string& TradingCardGameExpert::text(int id){
    const auto known = m_texts.find(id);
    if (known != m_texts.end()){
        return known->second;
    }
    std::string ret;
    if (id > 0 && id < 0x1000){
        const std::vector<uint8_t> where = m_bus.read_bank(TEXT_BANK, (uint16_t)(TEXTS + id * 3), 3);
        if (where.size() == 3){
            const int offset = where[0] | (where[1] << 8) | (where[2] << 16);
            const std::vector<uint8_t> bytes = m_bus.read_bank(
                (uint16_t)(TEXT_BANK + (offset >> 14)), (uint16_t)(0x4000 | (offset & 0x3fff)), 0x120
            );
            static const char* const SYMBOLS[8] = {" ", "[Fire]", "[Grass]", "[Lightning]", "[Water]", "[Fighting]", "[Psychic]", "[Colorless]"};
            for (size_t at = 0; at < bytes.size() && bytes[at] != 0 && (at + (offset & 0x3fff)) < 0x4000; at++){
                const uint8_t ch = bytes[at];
                if (ch == 0x05){
                    at++;
                    ret += at < bytes.size() && bytes[at] < 8 ? SYMBOLS[bytes[at]] : "";
                }else if (ch == 0x24 || ch == 0x25){
                    ret += ch == 0x24 ? " (male)" : " (female)";
                }else if (ch == 0x60){
                    ret += "e";
                }else if (ch == 0x0a){
                    ret += ' ';
                }else if (ch >= 0x20 && ch < 0x7f){
                    ret += (char)ch;
                }
            }
        }
    }
    return m_texts.emplace(id, std::move(ret)).first->second;
}

const Card& TradingCardGameExpert::card(int id){
    const auto known = m_cards.find(id);
    if (known != m_cards.end()){
        return known->second;
    }
    Card ret;
    ret.id = id;
    if (id > 0 && id <= CARD_COUNT){
        const std::vector<uint8_t> where = m_bus.read_bank(CARD_BANK, (uint16_t)(CARDS + id * 2), 2);
        const int pointer = where.size() == 2 ? where[0] | (where[1] << 8) : 0;
        const std::vector<uint8_t> bytes = pointer >= 0x4000 && pointer < 0x7fc0 ? m_bus.read_bank(CARD_BANK, (uint16_t)pointer, 0x41) :
            std::vector<uint8_t>();
        if (bytes.size() == 0x41){
            const auto word = [&](size_t at){ return bytes[at] | (bytes[at + 1] << 8); };
            ret.type = bytes[0];
            ret.name_text = word(3);
            ret.name = text(ret.name_text);
            if (ret.pokemon()){
                ret.hp = bytes[8];
                ret.stage = bytes[9];
                ret.before_text = word(0x0a);
                for (size_t number = 0; number < 2; number++){
                    const size_t start = number == 0 ? 0x0c : 0x1f;
                    Attack& attack = ret.attacks[number];
                    for (size_t color = 0; color < 7; color++){
                        const uint8_t two = bytes[start + color / 2];
                        attack.cost[color] = color % 2 == 0 ? two >> 4 : two & 15;
                    }
                    attack.name = text(word(start + 4));
                    attack.text = text(word(start + 6));
                    if (word(start + 8) != 0){
                        attack.text += " " + text(word(start + 8));
                    }
                    attack.damage = bytes[start + 10];
                    attack.kind = bytes[start + 11] & 3;
                    attack.power = (bytes[start + 11] & 0x7f) == 4;
                }
                ret.retreat = bytes[0x32];
                ret.weakness = bytes[0x33];
                ret.resistance = bytes[0x34];
                ret.level = bytes[0x39];
            }else{
                ret.text = text(word(0x0a));
                if (word(0x0c) != 0){
                    ret.text += " " + text(word(0x0c));
                }
            }
        }
    }
    return m_cards.emplace(id, std::move(ret)).first->second;
}

const Card& TradingCardGameExpert::card_of(const Side& side, int deck_index){
    return card(deck_index >= 0 && (size_t)deck_index < side.deck.size() ? side.deck[(size_t)deck_index] : 0);
}


bool TradingCardGameExpert::in_duel(){
    const uint8_t whose = m_bus.read8(0xcc05);
    return (whose == 0xc2 || whose == 0xc3) && m_bus.read8(0xcc07) == 0 && m_bus.read8(0xcc08) > 0 && m_bus.read8(0xcc08) <= 6 &&
        m_bus.read8(0xd0b5) != 0 && m_bus.read8(0xd0b5) != 4;
}

Side TradingCardGameExpert::side(int page, int deck){
    Side ret;
    ret.all = m_bus.read((uint32_t)page, 0x100);
    ret.all.resize(0x100, 0xff);
    ret.deck = m_bus.read((uint32_t)deck, 60);
    const auto at = [&](int offset){ return (int)ret.all[(size_t)offset]; };
    ret.hand_count = std::min(60, at(0xee));
    for (int number = 0; number < 60; number++){
        if ((at(number) & 0x3f) == 1){
            ret.hand.push_back(number);
        }
    }
    ret.in_deck = std::max(0, 60 - at(0xba));
    ret.discarded = at(0xed);
    ret.status = at(0xf0);
    for (int bits = at(0xec); bits != 0; bits >>= 1){
        ret.prizes += bits & 1;
    }
    for (int place = 0; place < 6; place++){
        Fighter one;
        one.deck_index = at(0xbb + place);
        if (one.deck_index >= 60){
            if (place == 0){
                //  Between two active Pokemon: the bench keeps its numbers.
                one.deck_index = -1;
                ret.field.push_back(one);
                continue;
            }
            break;
        }
        one.hp = at(0xc8 + place);
        one.changed_color = at(0xd4 + place);
        one.defenders = at(0xda + place);
        one.plus_powers = at(0xe0 + place);
        one.may_evolve = (at(0xc2 + place) & 0x80) != 0;
        for (int number = 0; number < 60; number++){
            if (at(number) != 0x10 + place){
                continue;
            }
            const Card& attached = card_of(ret, number);
            if (attached.type >= 8 && attached.type < 14){
                one.energy[(size_t)(attached.type - 8)]++;
            }else if (attached.type == 14){
                one.energy[6] += 2;
            }
        }
        ret.field.push_back(one);
    }
    return ret;
}

Duel TradingCardGameExpert::duel(){
    Duel ret;
    ret.own = side(0xc200, 0xc400);
    ret.other = side(0xc300, 0xc480);
    ret.own_turn = m_bus.read8(0xcc05) == 0xc2;
    ret.turns = m_bus.read8(0xcc06);
    ret.energy_played = m_bus.read8(0xcc0b) != 0;
    ret.over = m_bus.read8(0xcc07) != 0;
    return ret;
}

Menu TradingCardGameExpert::menu(){
    const std::vector<uint8_t> bytes = m_bus.read(0xcd10, 0x10);
    Menu ret;
    if (bytes.size() == 0x10){
        ret.item = bytes[0];
        ret.x = bytes[1];
        ret.y = bytes[2];
        ret.apart = bytes[3];
        ret.count = bytes[4];
        ret.function = bytes[7] | (bytes[8] << 8);
        ret.scrolled = bytes[9];
        ret.list_count = bytes[0x0b];
        ret.list_function = bytes[0x0d] | (bytes[0x0e] << 8);
    }
    ret.main_item = m_bus.read8(0xcbc6);
    ret.screen = m_bus.read8(0xcac2);
    return ret;
}

Room TradingCardGameExpert::room(){
    Room ret;
    const std::vector<uint8_t> place = m_bus.read(0xd32e, 8);
    if (place.size() < 8){
        return ret;
    }
    ret.spot = place[0];
    ret.map = place[1];
    ret.x = place[2];
    ret.y = place[3];
    ret.direction = place[6] & 3;
    ret.moving = place[7] != 0;
    ret.mode = m_bus.read8(0xd0bf);
    ret.medals = m_bus.read8(0xd3d2);
    ret.ground = m_bus.read(0xd133, 0x100);
    if (ret.map <= 0 || ret.map >= 0x22){
        return ret;
    }
    const std::vector<uint8_t> people = m_bus.read(0xd34a, 8 * 12);
    for (size_t number = 0; number < 8 && number * 12 + 11 < people.size(); number++){
        Person one;
        one.id = people[number * 12];
        one.x = people[number * 12 + 2];
        one.y = people[number * 12 + 3];
        if (one.id == 0){
            continue;
        }
        const std::vector<uint8_t> where = m_bus.read_bank(PEOPLE_BANK, (uint16_t)(PEOPLE + one.id * 2), 2);
        const int pointer = where.size() == 2 ? where[0] | (where[1] << 8) : 0;
        if (pointer >= 0x4000 && pointer < 0x7ff0){
            const std::vector<uint8_t> facts = m_bus.read_bank(PEOPLE_BANK, (uint16_t)(pointer + 7), 2);
            one.name = facts.size() == 2 ? text(facts[0] | (facts[1] << 8)) : "";
        }
        ret.people.push_back(one);
    }
    const std::vector<uint8_t> warps = m_bus.read_bank(WARP_BANK, (uint16_t)(WARPS + ret.map * 2), 2);
    const int pointer = warps.size() == 2 ? warps[0] | (warps[1] << 8) : 0;
    if (pointer >= 0x4000 && pointer < 0x7f80){
        const std::vector<uint8_t> list = m_bus.read_bank(WARP_BANK, (uint16_t)pointer, 60);
        for (size_t at = 0; at + 4 < list.size() && (list[at] != 0 || list[at + 1] != 0); at += 5){
            ret.exits.push_back(Room::Exit{list[at], list[at + 1], list[at + 2]});
        }
    }
    return ret;
}


std::string TradingCardGameExpert::attack_words(const Side& attacker, const Side& target, const Attack& attack, int* damage){
    if (damage != nullptr){
        *damage = 0;
    }
    if (attacker.field.empty() || attacker.field[0].deck_index < 0){
        return "";
    }
    const Fighter& own = attacker.field[0];
    const Card& card = card_of(attacker, own.deck_index);
    std::string ret = attack.name + " (" + energy_words(attack.cost) + (attack.damage > 0 ? ", " + std::to_string(attack.damage) +
        (attack.kind == 1 ? " or more" : attack.kind == 2 ? " or less" : attack.kind == 3 ? " times a number" : "") : "") + ")";
    const std::string missing = missing_energy(attack.cost, own.energy);
    if (!missing.empty()){
        return ret + ": still needs " + missing;
    }
    if (attack.damage == 0 || target.field.empty() || target.field[0].deck_index < 0){
        return ret + ": can be used now";
    }
    const Fighter& other = target.field[0];
    const Card& hit_card = card_of(target, other.deck_index);
    Hit hit;
    hit.damage = attack.damage;
    hit.color = (own.changed_color & 0x80) != 0 ? own.changed_color & 7 : card.type;
    hit.weakness = target.all[0xe9] != 0 ? target.all[0xe9] : hit_card.weakness;
    hit.resistance = target.all[0xea] != 0 ? target.all[0xea] : hit_card.resistance;
    hit.plus_powers = own.plus_powers;
    hit.defenders = other.defenders;
    hit.doubled = (attacker.all[0xeb] & 1) != 0;
    const int done = hit_damage(hit);
    if (damage != nullptr){
        *damage = done;
    }
    const int bit = hit.color < 6 ? 0x80 >> hit.color : 0;
    ret += ": now " + std::to_string(done) + (attack.kind == 0 ? "" : attack.kind == 1 ? " or more" : attack.kind == 2 ? " or less" :
        " for each time") + " to " + hit_card.name + " (" + std::to_string(other.hp) + " HP left";
    ret += (hit.weakness & bit) != 0 ? ", weak to it" : "";
    ret += (hit.resistance & bit) != 0 ? ", resists it" : "";
    ret += ")";
    if (done >= other.hp && attack.kind != 2){
        ret += ", knocks it out";
    }
    //  States that take damage away for a turn.
    const int shield = target.all[0xe7];
    if (shield != 0){
        ret += shield == 0x13 ? ", 20 less this turn" : shield == 0x1e ? ", 10 less this turn" : shield == 0x15 ? ", halved this turn" :
            shield == 0x0f || shield == 0x10 || shield == 0x11 || shield == 0x14 || shield == 0x17 || shield == 0x0c || shield == 0x0d ?
            ", but it may be protected this turn by its last attack" : "";
    }
    return ret;
}

std::string TradingCardGameExpert::card_words(const Card& one, bool always){
    std::string ret = one.name.empty() ? "card " + std::to_string(one.id) : one.name;
    if (!always && m_told.count(one.id) != 0){
        return ret;
    }
    if (one.energy()){
        return ret;
    }
    m_told.insert(one.id);
    if (one.trainer()){
        return ret + " (Trainer: " + one.text + ")";
    }
    if (!one.pokemon()){
        return ret;
    }
    ret += " (" + std::string(COLORS[one.type % 7]) + ", " + std::to_string(one.hp) + " HP, " +
        (one.stage == 0 ? std::string("Basic") : "Stage " + std::to_string(std::min(one.stage, 2)) + " from " + text(one.before_text));
    for (const Attack& attack : one.attacks){
        if (!attack.there()){
            continue;
        }
        ret += attack.power ? "; Pokemon Power " + attack.name : "; " + attack.name + ": " + energy_words(attack.cost) + ", " +
            std::to_string(attack.damage) + (attack.kind == 1 ? "+" : attack.kind == 2 ? "-" : attack.kind == 3 ? "x" : "");
        ret += attack.text.size() > 1 ? " (" + attack.text + ")" : "";
    }
    return ret + "; weak to " + bits_words(one.weakness) + ", resists " + bits_words(one.resistance) + ", retreat " + std::to_string(one.retreat) + ")";
}

std::string TradingCardGameExpert::fighter_words(const Side& side, size_t place, const Side& against, bool own){
    const Fighter& one = side.field[place];
    const std::string where = place == 0 ? "Active" : "Bench " + std::to_string(place);
    if (one.deck_index < 0){
        return where + ": none";
    }
    const Card& card = card_of(side, one.deck_index);
    std::string ret = where + ": " + card_words(card, false) + ", " + std::to_string(one.hp) + "/" + std::to_string(card.hp) + " HP, energy " +
        energy_words(one.energy);
    if (one.plus_powers + one.defenders > 0){
        ret += ", " + std::to_string(one.plus_powers) + " PlusPower, " + std::to_string(one.defenders) + " Defender";
    }
    if (place == 0){
        const std::string status = status_words(side.status);
        ret += status.empty() ? "" : ", " + status;
        for (const Attack& attack : card.attacks){
            if (attack.there() && !attack.power){
                ret += std::string(own ? ". Attack " : ". It has ") + attack_words(side, against, attack);
            }
        }
    }
    return ret;
}

//  What the rules let the player do now, without judging all of it.
std::string TradingCardGameExpert::ideas(const Duel& now){
    std::vector<std::string> ret;
    std::string evolutions;
    std::string basics;
    Energy in_hand{};
    for (const int index : now.own.hand){
        const Card& one = card_of(now.own, index);
        if (one.type >= 8 && one.type < 14){
            in_hand[(size_t)(one.type - 8)]++;
        }else if (one.type == 14){
            in_hand[6] += 2;
        }else if (one.pokemon() && one.stage == 0){
            if (now.own.field.size() < 6 && basics.find(one.name) == std::string::npos){
                basics += (basics.empty() ? "" : ", ") + one.name;
            }
        }else if (one.pokemon()){
            for (size_t place = 0; place < now.own.field.size(); place++){
                const Fighter& fighter = now.own.field[place];
                if (fighter.deck_index >= 0 && fighter.may_evolve && card_of(now.own, fighter.deck_index).name_text == one.before_text){
                    evolutions += (evolutions.empty() ? "" : ", ") + one.name + " on " + (place == 0 ? "the active one" : "bench " +
                        std::to_string(place));
                    break;
                }
            }
        }
    }
    if (!evolutions.empty()){
        ret.push_back("evolve: " + evolutions);
    }
    if (!basics.empty()){
        ret.push_back("put on the bench: " + basics);
    }
    if (!now.energy_played){
        //  Where an energy brings an attack closest.
        std::string best;
        int least = 100;
        for (size_t place = 0; place < now.own.field.size(); place++){
            const Fighter& fighter = now.own.field[place];
            const Card& one = card_of(now.own, fighter.deck_index);
            if (fighter.deck_index < 0){
                continue;
            }
            for (const Attack& attack : one.attacks){
                if (!attack.there() || attack.power || missing_energy(attack.cost, fighter.energy).empty()){
                    continue;
                }
                for (size_t color = 0; color < 7; color++){
                    if (in_hand[color] == 0){
                        continue;
                    }
                    Energy more = fighter.energy;
                    more[color] += color == 6 ? 2 : 1;
                    int before = 0;
                    int after = 0;
                    int own_cost = 0;
                    int own_after = 0;
                    for (size_t one_color = 0; one_color < 6; one_color++){
                        before += std::max(0, attack.cost[one_color] - fighter.energy[one_color]);
                        after += std::max(0, attack.cost[one_color] - more[one_color]);
                    }
                    for (size_t one_color = 0; one_color < 7; one_color++){
                        own_cost += attack.cost[one_color];
                        own_after += more[one_color];
                    }
                    const int left = after + std::max(0, own_cost - own_after - after);
                    //  The active one first, unless one of the bench is ready
                    //  with it and the active one still far from it.
                    const int rank = left * 3 + (place == 0 ? 0 : 4 + (int)place);
                    if ((after < before || attack.cost[6] > 0) && rank < least){
                        least = rank;
                        best = std::string(color == 6 ? "Double Colorless" : COLORS[color]) + " Energy on " +
                            (place == 0 ? "the active " : "bench " + std::to_string(place) + ", ") + one.name + " for " + attack.name +
                            (left == 0 ? "" : " (then " + std::to_string(left) + " more)");
                    }
                }
            }
        }
        if (!best.empty()){
            ret.push_back("one energy: " + best);
        }
    }
    if (!now.own.field.empty() && now.own.field[0].deck_index >= 0 && (now.own.status & 0x0f) != 2 && (now.own.status & 0x0f) != 3){
        const Card& active = card_of(now.own, now.own.field[0].deck_index);
        for (int number = 0; number < 2; number++){
            const Attack& attack = active.attacks[number];
            if (attack.there() && !attack.power && missing_energy(attack.cost, now.own.field[0].energy).empty()){
                ret.push_back("attack " + attack_words(now.own, now.other, attack));
            }
        }
    }
    std::string text;
    for (const std::string& one : ret){
        text += (text.empty() ? "" : "; ") + one;
    }
    std::string danger;
    if (!now.other.field.empty() && now.other.field[0].deck_index >= 0 && !now.own.field.empty() && now.own.field[0].deck_index >= 0){
        int most = 0;
        for (const Attack& attack : card_of(now.other, now.other.field[0].deck_index).attacks){
            int damage = 0;
            if (attack.there() && !attack.power){
                attack_words(now.other, now.own, attack, &damage);
                most = std::max(most, damage);
            }
        }
        if (most > 0){
            danger = " The other side can do " + std::to_string(most) + " to your active Pokemon with what it has" +
                (most >= now.own.field[0].hp ? ": that knocks it out." : ".");
        }
    }
    return (text.empty() ? "Nothing is left to do but end the turn." : "You can " + text + ".") + danger;
}

std::string TradingCardGameExpert::duel_words(bool everything){
    if (everything){
        m_told.clear();
    }
    const Duel now = duel();
    const std::string& other_name = text(m_bus.read8(0xcc16) | (m_bus.read8(0xcc17) << 8));
    std::string ret = "Duel against " + (other_name.empty() ? "the other side" : other_name) + ", turn " + std::to_string(now.turns + 1) + ", " +
        (now.own_turn ? "yours" : "of the other side") + ". Prizes still to take: you " + std::to_string(now.own.prizes) + ", other side " +
        std::to_string(now.other.prizes) + ". Cards left in the deck: you " + std::to_string(now.own.in_deck) + ", other side " +
        std::to_string(now.other.in_deck) + ". Energy " + (now.energy_played ? "was played this turn" : "not played yet this turn") + ".\nYour side: ";
    for (size_t place = 0; place < now.own.field.size(); place++){
        ret += (place == 0 ? "" : " | ") + fighter_words(now.own, place, now.other, true);
    }
    ret += now.own.field.empty() ? "nothing yet" : "";
    ret += ".\nOther side (" + count_words(now.other.hand_count, "card", "cards") + " in the hand): ";
    for (size_t place = 0; place < now.other.field.size(); place++){
        ret += (place == 0 ? "" : " | ") + fighter_words(now.other, place, now.own, false);
    }
    ret += now.other.field.empty() ? "nothing yet" : "";
    ret += ".\nYour hand: ";
    std::map<int, int> counted;
    std::vector<int> order;
    for (const int index : now.own.hand){
        const int id = card_of(now.own, index).id;
        if (counted[id]++ == 0){
            order.push_back(id);
        }
    }
    for (size_t number = 0; number < order.size(); number++){
        ret += (number == 0 ? "" : "; ") + (counted[order[number]] > 1 ? std::to_string(counted[order[number]]) + "x " : std::string()) +
            card_words(card(order[number]), false);
    }
    ret += order.empty() ? "empty." : ".";
    if (now.own_turn){
        ret += "\n" + ideas(now);
    }
    return ret;
}

std::string TradingCardGameExpert::next_goal(const Room& now){
    int medals = 0;
    for (int bits = now.medals; bits != 0; bits >>= 1){
        medals += bits & 1;
    }
    std::string ret = "Medals: " + std::to_string(medals) + " of 8. ";
    if ((m_bus.read8(0xd3d8) & 0x02) != 0){
        return ret + "The four Legendary Cards are won: the story is over. Whatever the player wants next.";
    }
    for (const Master& master : MASTERS){
        if ((now.medals & master.bit) != 0 || (master.bit == 0x04 && medals < 4)){
            continue;
        }
        return ret + "Next: beat " + master.name + ", master of the " + master.club + " (" + master.hint +
            "). Another club is fine too; the members of a club give booster packs for a win.";
    }
    return ret + "Next: the Pokemon Dome: the four Grand Masters one after another, then Ronald. Save and take the best deck first.";
}

std::string TradingCardGameExpert::room_words(const Room& now){
    if (now.map == 0){
        return "World map, at " + std::string(now.spot > 0 && now.spot < 13 ? SPOTS[now.spot].name : "?") + " (travel goes to another place). ";
    }
    if (now.map >= 0x22){
        return "";
    }
    std::string ret = std::string(MAPS[now.map]) + ", you are at (" + std::to_string(now.x) + "," + std::to_string(now.y) + ") and look " +
        DIRECTIONS[now.direction] + ". ";
    if (!now.people.empty()){
        ret += "People: ";
        for (size_t number = 0; number < now.people.size(); number++){
            const Person& one = now.people[number];
            ret += (number == 0 ? "" : ", ") + (one.name.empty() ? "person " + std::to_string(number + 1) : one.name) + " (" +
                std::to_string(one.x) + "," + std::to_string(one.y) + ")";
        }
        ret += ". ";
    }
    std::map<int, const Room::Exit*> exits;
    for (const Room::Exit& exit : now.exits){
        exits.emplace(exit.map, &exit);
    }
    if (!exits.empty()){
        ret += "Exits: ";
        bool first = true;
        for (const auto& one : exits){
            ret += (first ? "" : ", ") + std::string(one.first < 0x22 ? MAPS[one.first] : "?") + " (" + std::to_string(one.second->x) + "," +
                std::to_string(one.second->y) + ")";
            first = false;
        }
        ret += ". ";
    }
    return ret;
}

std::string TradingCardGameExpert::sees(){
    if (in_duel()){
        return "Pokemon Trading Card Game. " + duel_words(false);
    }
    m_told.clear();
    const Room now = room();
    if ((now.map == 0 && now.spot == 0) || now.map >= 0x22){
        return "";
    }
    return "Pokemon Trading Card Game. " + room_words(now) + next_goal(now);
}

std::string TradingCardGameExpert::advice(){
    if (in_duel()){
        const Duel now = duel();
        return now.own_turn ? ideas(now) : "It is the other side's turn.";
    }
    const Room now = room();
    return now.map == 0 && now.spot == 0 ? "" : next_goal(now);
}

std::string TradingCardGameExpert::instructions() const{
    return
        "Pokemon Trading Card Game. The program reads the game's memory and the cards from the cartridge: trust its numbers. Goal: win the medals "
        "of the eight club masters, then beat the four Grand Masters and Ronald at the Pokemon Dome. In a duel, take all prizes (one for each "
        "Pokemon knocked out), or leave the other side without a Pokemon or without a card to draw. In your turn, in this order: play Trainer "
        "cards that draw or search, put basic Pokemon on the bench (always keep one there), evolve, attach one energy (to the Pokemon that will "
        "attack next), then attack: an attack ends the turn. Weakness doubles damage, resistance takes 30 away; the numbers named for each "
        "attack count that in. Do not leave a Pokemon with much energy where it will be knocked out: retreat, or attach to the bench instead. "
        "play_card, attack, retreat and end_turn work the menus by themselves from the duel's main menu; after an attack or end_turn they wait "
        "until it is your turn again or a choice is needed. When the game asks for a choice (a card, a Pokemon, a prize, yes or no), pick moves "
        "the cursor to an item, presses A and goes on to your next choice. At the start of a duel you choose a basic Pokemon as the active one from "
        "the hand, then others for the bench, then B. Outside a duel: walk_to a person (talk=true) or an exit, travel on the "
        "world map. A gate between rooms of a club opens by walking in. Build a deck of two colors with about 24 energy cards and 18 Pokemon, at "
        "a computer or in the START menu; save there too.";
}

std::vector<PlayTool> TradingCardGameExpert::tools() const{
    const std::string nothing = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}";
    std::vector<PlayTool> ret;
    ret.push_back(PlayTool{
        "duel_info",
        "Trading Card Game: the whole duel again: your hand with what every card does, both sides of the field, what each attack would do now.",
        nothing, true
    });
    ret.push_back(PlayTool{
        "play_card",
        "Trading Card Game: plays a card from the hand: a basic Pokemon on the bench, an evolution or an energy on a Pokemon (on: 0 is the active "
        "one, 1 to 5 the bench), a Trainer card. What a Trainer card asks after that is answered with pick.",
        "{\"type\":\"object\",\"properties\":{\"card\":{\"type\":\"string\",\"description\":\"Its name, for example Fire Energy.\"},"
        "\"on\":{\"type\":\"integer\",\"description\":\"0 to 5.\"}},\"required\":[\"card\"],\"additionalProperties\":false}",
        false
    });
    ret.push_back(PlayTool{
        "attack",
        "Trading Card Game: attacks with the active Pokemon and waits until it is your turn again or you have to choose. This ends your turn.",
        "{\"type\":\"object\",\"properties\":{\"name\":{\"type\":\"string\",\"description\":\"The name of the attack.\"}},"
        "\"required\":[\"name\"],\"additionalProperties\":false}",
        false
    });
    ret.push_back(PlayTool{
        "retreat",
        "Trading Card Game: takes the active Pokemon back (its retreat cost in energy is thrown away) and sends one from the bench.",
        "{\"type\":\"object\",\"properties\":{\"to\":{\"type\":\"integer\",\"description\":\"The bench Pokemon to send, 1 to 5.\"}},"
        "\"required\":[\"to\"],\"additionalProperties\":false}",
        false
    });
    ret.push_back(PlayTool{
        "end_turn",
        "Trading Card Game: ends your turn without an attack and waits until it is your turn again or you have to choose.",
        nothing, false
    });
    ret.push_back(PlayTool{
        "pick",
        "Trading Card Game: in an open list or menu, moves the cursor to an item (1 is the first one) and presses A. For yes or no: 1 is yes.",
        "{\"type\":\"object\",\"properties\":{\"item\":{\"type\":\"integer\",\"description\":\"From 1.\"},\"card\":{\"type\":\"string\","
        "\"description\":\"In a list of cards: its name instead of its number.\"}},\"additionalProperties\":false}",
        false
    });
    ret.push_back(PlayTool{
        "travel",
        "Trading Card Game: on the world map, goes to a place and enters it.",
        "{\"type\":\"object\",\"properties\":{\"to\":{\"type\":\"string\",\"description\":\"For example Rock Club.\"}},"
        "\"required\":[\"to\"],\"additionalProperties\":false}",
        false
    });
    ret.push_back(PlayTool{
        "walk_to",
        "Trading Card Game: walks in a room to a person (by name), to an exit (the name of where it leads) or to a place; talk speaks to the "
        "person there.",
        "{\"type\":\"object\",\"properties\":{\"to\":{\"type\":\"string\"},\"x\":{\"type\":\"integer\"},\"y\":{\"type\":\"integer\"},"
        "\"talk\":{\"type\":\"boolean\"}},\"additionalProperties\":false}",
        false
    });
    return ret;
}


std::string TradingCardGameExpert::picture_words(PlayConsole& console){
    std::string ret;
    console.screen([&](const ImageViewRGB32& picture){
        const size_t top = picture.height() * 2 / 3;
        ret = console.read_text(picture.sub_image(0, top, picture.width(), picture.height() - top));
    });
    for (char& ch : ret){
        ch = ch == '\n' || ch == '\r' ? ' ' : ch;
    }
    return ret;
}

//  To the main menu of the duel, with the cursor on an item: 0 Hand, 1 Attack,
//  2 Check, 3 Pokemon Power, 4 Retreat, 5 Done. Only that menu writes where its
//  cursor is to this place of the memory, so a cursor that follows the pad is
//  the proof that it is open.
bool TradingCardGameExpert::main_menu(ExactPad& pad, int item, int most_frames){
    const int first = pad.frames();
    for (int round = 0; pad.frames() - first < most_frames && in_duel() && m_bus.read8(0xcc05) == 0xc2; round++){
        const int before = menu().main_item;
        if (before < 6){
            pad.press("DOWN", 3, 9);
            if (menu().main_item == (before ^ 1)){
                for (int tries = 0; tries < 8; tries++){
                    const int now = menu().main_item;
                    if (now == item){
                        return true;
                    }
                    pad.press((now & 1) != (item & 1) ? "DOWN" : (item > now) ? "RIGHT" : "LEFT", 3, 9);
                }
            }
        }
        //  Something else is open: a list, a page, a text. A list draws its
        //  card after the DOWN and takes no button until then.
        pad.wait(std::min(30, round * 6));
        pad.press("B", 4, 16);
    }
    return false;
}

//  Moves the cursor of an open menu or list, one press after another.
bool TradingCardGameExpert::move_to(ExactPad& pad, int position){
    int stuck = 0;
    for (int tries = 0; tries < 80 && stuck < 6; tries++){
        const Menu now = menu();
        if (now.position() == position){
            return true;
        }
        const bool sideways = now.yes_no();
        pad.press(position > now.position() ? (sideways ? "RIGHT" : "DOWN") : (sideways ? "LEFT" : "UP"), 3, 9);
        stuck = menu().position() == now.position() ? stuck + 1 : 0;
        //  The screen may still be drawn.
        pad.wait(stuck * 10);
    }
    return false;
}

bool TradingCardGameExpert::wait_field(ExactPad& pad, int most_frames){
    const int first = pad.frames();
    while (pad.frames() - first < most_frames){
        const Menu now = menu();
        if (now.field() && now.apart == 3 && now.screen == 2){
            return true;
        }
        pad.wait(8);
    }
    return false;
}

//  What the open menu is about.
std::string TradingCardGameExpert::choice_words(const Menu& now, PlayConsole& console){
    const Duel state = duel();
    if (now.yes_no()){
        return "The game asks yes or no (pick 1 is yes, 2 is no). On the picture: " + picture_words(console);
    }
    if (now.field()){
        const bool lost = !state.own.field.empty() && (state.own.field[0].deck_index < 0 || state.own.field[0].hp == 0);
        const Side& side = !lost && m_bus.read8(0xff97) == 0xc3 ? state.other : state.own;
        std::string ret;
        for (size_t place = now.y == 0 ? 0 : 1; place < side.field.size(); place++){
            const Fighter& one = side.field[place];
            ret += (ret.empty() ? "" : ", ") + std::to_string(now.y == 0 ? place + 1 : place) + ": " + card_of(side, one.deck_index).name + " (" +
                std::to_string(one.hp) + " HP, energy " + energy_words(one.energy) + ")";
        }
        return std::string(lost ? "Your active Pokemon was knocked out. " : "") + "Choose a Pokemon with pick: " + ret + ".";
    }
    if (now.list()){
        const std::vector<uint8_t> list = m_bus.read(0xc510, 61);
        const Side& side = m_bus.read8(0xff97) == 0xc3 ? state.other : state.own;
        std::string ret;
        for (size_t at = 0; at < list.size() && list[at] != 0xff && (int)at < now.list_count; at++){
            ret += (ret.empty() ? "" : ", ") + std::to_string(at + 1) + ": " + card_of(side, list[at]).name;
        }
        return "Choose a card with pick: " + ret + ".";
    }
    return "A menu with " + std::to_string(now.count) + " items is open (pick). On the picture: " + picture_words(console);
}

//  Until the player can act again: the texts of the attack, the other side's
//  turn, coins. "before": the menu of the last press; the memory keeps it, so
//  only another one, or one after a text, is a new choice. "turns": the turn
//  that had to end.
PlayResult TradingCardGameExpert::after_turn(ExactPad& pad, PlayConsole& console, const std::string& done, const Menu& before, int turns){
    const int first = pad.frames();
    int own_frames = 0;
    bool changed = false;
    for (int round = 1; pad.frames() - first < 3000; round++){
        if (!in_duel()){
            const bool finished = m_bus.read8(0xcc07) != 0;
            return tool_result(done + (finished ? " The duel is over: A goes on through the texts." : " No duel goes on now.") + " On the picture: " +
                picture_words(console));
        }
        const Menu now = menu();
        changed = changed || !now.same(before);
        if (changed && now.choice()){
            return tool_result(done + " " + choice_words(now, console));
        }
        if (duel().own_turn){
            const int start = pad.frames();
            if (main_menu(pad, 0, 40)){
                if (turns >= 0 && m_bus.read8(0xcc06) == turns){
                    return tool_result("It did not work: it is still the same turn. " + ideas(duel()));
                }
                return tool_result(done + " It is your turn.\n" + duel_words(false));
            }
            own_frames += pad.frames() - start;
            if (own_frames > 900){
                return tool_result(done + " The game waits for something: pick, A or B. On the picture: " + picture_words(console));
            }
        }
        //  B goes through texts and does nothing else where a card has to be
        //  chosen; only a prize wants A.
        if (menu().same(now) || !menu().choice()){
            pad.press(round % 4 == 0 ? "A" : "B", 4, 16);
        }
    }
    return tool_result(done + " The other side is still busy: call end_turn to wait on.");
}

PlayResult TradingCardGameExpert::play_card(const PlayCall& call, PlayConsole& console){
    const ToolInput input(call);
    const std::string wanted = input.word("card");
    const Duel before = duel();
    if (!before.own_turn){
        return tool_error("It is the other side's turn.");
    }
    int index = -1;
    std::string hand;
    for (const bool exact : {true, false}){
        for (const int one : before.own.hand){
            const std::string name = small_letters(card_of(before.own, one).name);
            hand += exact ? (hand.empty() ? "" : ", ") + card_of(before.own, one).name : std::string();
            if (index < 0 && !wanted.empty() && (exact ? name == wanted : name.find(wanted) != std::string::npos)){
                index = one;
            }
        }
    }
    if (index < 0){
        return tool_error("There is no such card in the hand: " + hand + ".");
    }
    const Card& one = card_of(before.own, index);
    const bool on_field = one.energy() || (one.pokemon() && one.stage > 0);
    const int place = input.integer("on", -1, 0, 5);
    if (on_field){
        if (place < 0){
            return tool_error("Say on which Pokemon: on=0 is the active one, 1 to 5 the bench.");
        }
        if ((size_t)place >= before.own.field.size() || before.own.field[(size_t)place].deck_index < 0){
            return tool_error("There is no Pokemon at " + std::to_string(place) + ".");
        }
        const Card& under = card_of(before.own, before.own.field[(size_t)place].deck_index);
        if (one.pokemon() && under.name_text != one.before_text){
            return tool_error(one.name + " evolves from " + text(one.before_text) + ", not from " + under.name + ".");
        }
        if (one.pokemon() && !before.own.field[(size_t)place].may_evolve){
            return tool_error(under.name + " cannot evolve in the turn it came into play.");
        }
        if (one.energy() && before.energy_played && one.type != 0x0b){
            return tool_error("Energy was played this turn already: once a turn.");
        }
    }else if (one.pokemon() && before.own.field.size() >= 6){
        return tool_error("The bench is full.");
    }

    ExactPad pad(console);
    if (!main_menu(pad, 0, 600)){
        return tool_error("The duel's main menu does not open: something else waits. On the picture: " + picture_words(console));
    }
    pad.press("A", 4, 40);
    //  The list of the hand: the numbers of the cards within the deck.
    int position = -1;
    for (int tries = 0; tries < 12 && position < 0; tries++){
        const std::vector<uint8_t> list = m_bus.read(0xc510, 61);
        if (menu().list() && menu().list_count == (int)before.own.hand.size()){
            for (size_t at = 0; at < list.size() && list[at] != 0xff; at++){
                if (list[at] == index){
                    position = (int)at;
                    break;
                }
            }
        }
        pad.wait(position < 0 ? 10 : 6);
    }
    if (position < 0 || !move_to(pad, position)){
        return tool_error("The list of the hand does not open or its cursor does not move. On the picture: " + picture_words(console));
    }
    //  The card, then "play" (the first of two items). While the list draws
    //  the card it takes no button: the A is given again then.
    pad.wait(8);
    for (int tries = 0; tries < 20 && menu().y != 14; tries++){
        if (tries % 5 == 0){
            pad.press("A", 4, 14);
        }
        pad.wait(6);
    }
    if (menu().y != 14 || !move_to(pad, 0)){
        return tool_error("The card's menu does not open. On the picture: " + picture_words(console));
    }
    pad.press("A", 4, 20);
    if (on_field){
        if (!wait_field(pad, 180)){
            return tool_error(one.name + " cannot be played now. On the picture: " + picture_words(console));
        }
        if (!move_to(pad, place)){
            return tool_error("The cursor does not reach Pokemon " + std::to_string(place) + ". On the picture: " + picture_words(console));
        }
        pad.press("A", 4, 20);
    }
    //  It is played when it has left the hand.
    for (int tries = 0; tries < 60; tries++){
        const Duel now = duel();
        if (std::find(now.own.hand.begin(), now.own.hand.end(), index) == now.own.hand.end()){
            if (one.trainer()){
                pad.wait(30);
                return tool_result(
                    one.name + " is played. It may ask for a choice now (pick) or show texts (A). On the picture: " + picture_words(console)
                );
            }
            if (main_menu(pad, 0, 900)){
                return tool_result(one.name + " is played. " + ideas(duel()));
            }
            return tool_result(one.name + " is played, and the game shows something else now: " + picture_words(console));
        }
        if (one.trainer() && tries > 12){
            break;
        }
        pad.press(one.trainer() ? "B" : "A", 4, 16);
        if (!in_duel()){
            break;
        }
    }
    return tool_result(
        one.name + " is still in the hand: the game may ask for something first (pick), or it cannot be played now. On the picture: " +
        picture_words(console)
    );
}

PlayResult TradingCardGameExpert::attack(const PlayCall& call, PlayConsole& console){
    const ToolInput input(call);
    const std::string wanted = input.word("name");
    const Duel before = duel();
    if (!before.own_turn || before.own.field.empty() || before.own.field[0].deck_index < 0){
        return tool_error("You cannot attack now: it is not your turn or you have no active Pokemon.");
    }
    const Card& active = card_of(before.own, before.own.field[0].deck_index);
    int number = -1;
    std::string names;
    for (int one = 0; one < 2; one++){
        const Attack& attack = active.attacks[one];
        if (attack.there() && !attack.power){
            names += (names.empty() ? "" : ", ") + attack.name;
            if (number < 0 && !wanted.empty() && small_letters(attack.name).find(wanted) != std::string::npos){
                number = one;
            }
        }
    }
    if (number < 0){
        return tool_error(active.name + " has these attacks: " + names + ".");
    }
    const std::string missing = missing_energy(active.attacks[number].cost, before.own.field[0].energy);
    if (!missing.empty()){
        return tool_error(active.attacks[number].name + " still needs " + missing + ".");
    }
    if ((before.own.status & 0x0f) == 2 || (before.own.status & 0x0f) == 3){
        return tool_error(active.name + " is " + status_words(before.own.status) + " and cannot attack.");
    }
    ExactPad pad(console);
    if (!main_menu(pad, 1, 600)){
        return tool_error("The duel's main menu does not open: something else waits. On the picture: " + picture_words(console));
    }
    pad.press("A", 4, 24);
    for (int tries = 0; tries < 12 && (menu().y != 13 || menu().apart != 2); tries++){
        pad.wait(6);
    }
    //  The menu lists the attacks (not a Pokemon Power) as pairs of the card
    //  and the number of the attack.
    const std::vector<uint8_t> list = m_bus.read(0xc510, 8);
    const int count = menu().count;
    int position = -1;
    for (int at = 0; at < std::min(count, 2) && (size_t)(at * 2 + 1) < list.size(); at++){
        if (list[(size_t)(at * 2)] == before.own.field[0].deck_index && list[(size_t)(at * 2 + 1)] == number){
            position = at;
        }
    }
    if (position < 0 || menu().y != 13 || !move_to(pad, position)){
        return tool_error("The list of attacks does not open. On the picture: " + picture_words(console));
    }
    const Menu open = menu();
    pad.press("A", 4, 30);
    return after_turn(pad, console, active.name + " used " + active.attacks[number].name + ".", open, before.turns);
}

PlayResult TradingCardGameExpert::retreat(const PlayCall& call, PlayConsole& console){
    const ToolInput input(call);
    const int to = input.integer("to", 0, 0, 5);
    const Duel before = duel();
    if (!before.own_turn || before.own.field.empty() || before.own.field[0].deck_index < 0){
        return tool_error("You cannot retreat now.");
    }
    if (to < 1 || (size_t)to >= before.own.field.size()){
        return tool_error("There is no Pokemon on that place of the bench.");
    }
    const Card& active = card_of(before.own, before.own.field[0].deck_index);
    int energy = 0;
    for (const int one : before.own.field[0].energy){
        energy += one;
    }
    if (energy < active.retreat){
        return tool_error(active.name + " needs " + std::to_string(active.retreat) + " energy to retreat and has " + std::to_string(energy) + ".");
    }
    if ((before.own.status & 0x0f) == 2 || (before.own.status & 0x0f) == 3){
        return tool_error(active.name + " is " + status_words(before.own.status) + " and cannot retreat.");
    }
    ExactPad pad(console);
    if (!main_menu(pad, 4, 600)){
        return tool_error("The duel's main menu does not open: something else waits. On the picture: " + picture_words(console));
    }
    pad.press("A", 4, 30);
    //  The energy to throw away, one after another, then the text, then the
    //  field. The first in the list is taken.
    bool field = false;
    for (int tries = 0; tries < 12 && !field; tries++){
        const Menu now = menu();
        field = now.field() && now.screen == 2 && now.apart == 3 && now.y == 3;
        if (!field){
            pad.press("A", 4, 24);
        }
    }
    if (!field || !move_to(pad, to - 1)){
        return tool_error("The retreat needs a look. On the picture: " + picture_words(console));
    }
    pad.press("A", 4, 30);
    const bool back = main_menu(pad, 0, 900);
    const Duel now = duel();
    if (!now.own.field.empty() && now.own.field[0].deck_index == before.own.field[(size_t)to].deck_index){
        return tool_result(active.name + " is back on the bench, " + card_of(now.own, now.own.field[0].deck_index).name + " is active. " + ideas(now));
    }
    return tool_result(
        "The retreat did not work" + std::string((before.own.status & 0x0f) == 1 ? " (it was confused: tails)" : "") +
        (back ? "." : ". On the picture: " + picture_words(console))
    );
}

PlayResult TradingCardGameExpert::end_turn(PlayConsole& console){
    const Duel before = duel();
    ExactPad pad(console);
    if (before.own_turn){
        if (!main_menu(pad, 5, 600)){
            return tool_error("The duel's main menu does not open: something else waits. On the picture: " + picture_words(console));
        }
        const Menu open = menu();
        pad.press("A", 4, 30);
        return after_turn(pad, console, "The turn is ended.", open, before.turns);
    }
    return after_turn(pad, console, "Waited.", menu());
}

PlayResult TradingCardGameExpert::pick(const PlayCall& call, PlayConsole& console){
    const ToolInput input(call);
    ExactPad pad(console);
    const Menu now = menu();
    int position = input.integer("item", 0, 1, 60) - 1;
    const std::string wanted = input.word("card");
    if (!wanted.empty()){
        const Duel state = duel();
        const std::vector<uint8_t> list = m_bus.read(0xc510, 61);
        position = -1;
        std::string names;
        const Side& side = m_bus.read8(0xff97) == 0xc3 ? state.other : state.own;
        for (size_t at = 0; at < list.size() && list[at] != 0xff; at++){
            const std::string& name = card_of(side, list[at]).name;
            names += (names.empty() ? "" : ", ") + name;
            if (position < 0 && small_letters(name).find(wanted) != std::string::npos){
                position = (int)at;
            }
        }
        if (position < 0){
            return tool_error("The open list has: " + names + ".");
        }
    }
    if (position < 0){
        return tool_error("Say which item (1 is the first one), or the name of the card.");
    }
    if (!move_to(pad, position)){
        return tool_error(
            "The cursor does not get to item " + std::to_string(position + 1) + " (it is at " + std::to_string(menu().position() + 1) + " of " +
            std::to_string(now.length()) + "). No menu may be open. On the picture: " + picture_words(console)
        );
    }
    pad.wait(12);
    const Menu open = menu();
    pad.press("A", 4, 30);
    const std::string done = "Picked item " + std::to_string(position + 1) + ".";
    if (!in_duel() || menu().same(open)){
        return tool_result(done + " On the picture: " + picture_words(console));
    }
    return after_turn(pad, console, done, open);
}

PlayResult TradingCardGameExpert::travel(const PlayCall& call, PlayConsole& console){
    const ToolInput input(call);
    const std::string wanted = input.word("to");
    Room now = room();
    if (now.map != 0 || now.spot < 1 || now.spot > 12){
        return tool_error("This is not the world map: leave the building first (walk_to its exit).");
    }
    int target = 0;
    std::string names;
    for (int spot = 1; spot < 13; spot++){
        names += (names.empty() ? "" : ", ") + std::string(SPOTS[spot].name);
        if (target == 0 && !wanted.empty() && small_letters(SPOTS[spot].name).find(wanted) != std::string::npos){
            target = spot;
        }
    }
    if (target == 0){
        return tool_error("The places are: " + names + ".");
    }
    ExactPad pad(console);
    for (int presses = 0; presses < 12 && now.spot != target; presses++){
        //  The first press of the shortest way.
        int came[13];
        std::fill(came, came + 13, -1);
        std::deque<int> open = {now.spot};
        came[now.spot] = 0;
        while (!open.empty()){
            const int spot = open.front();
            open.pop_front();
            for (int direction = 0; direction < 4; direction++){
                const int next = SPOTS[spot].to[direction];
                if (next != 0 && came[next] < 0){
                    came[next] = spot == now.spot ? direction : came[spot];
                    open.push_back(next);
                }
            }
        }
        const int before = now.spot;
        pad.press(DIRECTIONS[std::clamp(came[target], 0, 3)], 4, 20);
        for (int wait = 0; wait < 20 && now.spot == before; wait++){
            now = room();
            pad.wait(4);
        }
        if (now.spot == before){
            return tool_error("The cursor does not move. On the picture: " + picture_words(console));
        }
    }
    pad.press("A", 5, 30);
    for (int wait = 0; wait < 60 && now.map == 0; wait++){
        pad.wait(8);
        now = room();
    }
    return tool_result(now.map == 0 ? "At " + std::string(SPOTS[now.spot].name) + ", but not inside yet: look at the picture." :
        "Inside. " + room_words(now));
}

PlayResult TradingCardGameExpert::walk_to(const PlayCall& call, PlayConsole& console){
    const ToolInput input(call);
    const std::string wanted = input.word("to");
    Room now = room();
    if (now.map <= 0 || now.map >= 0x22){
        return tool_error("Not in a room now; on the world map travel goes to a place.");
    }
    Tile target{-1, -1};
    int person = 0;
    std::string aim;
    if (input.has("x") && input.has("y")){
        target = Tile{input.integer("x", 0, 0, 31) / 2, input.integer("y", 0, 0, 31) / 2};
        aim = "the place";
    }
    for (const Person& one : now.people){
        if (person == 0 && ((!wanted.empty() && small_letters(one.name).find(wanted) != std::string::npos) ||
            (target.x == one.x / 2 && target.y == one.y / 2))
        ){
            person = one.id;
            aim = one.name.empty() ? "the person" : one.name;
        }
    }
    if (person == 0 && target.x < 0 && !wanted.empty()){
        for (const Room::Exit& exit : now.exits){
            if (exit.map < 0x22 && small_letters(MAPS[exit.map]).find(wanted) != std::string::npos){
                target = Tile{exit.x / 2, exit.y / 2};
                aim = MAPS[exit.map];
                break;
            }
        }
    }
    if (person == 0 && target.x < 0){
        return tool_error("There is no such person or exit here. " + room_words(now));
    }
    ExactPad pad(console);
    const int first_map = now.map;
    int stuck = 0;
    while (pad.frames() < 1800){
        now = room();
        if (now.map != first_map){
            for (int wait = 0; wait < 20; wait++){
                pad.wait(6);
            }
            return tool_result("Went out. " + room_words(room()));
        }
        if (in_duel()){
            return tool_result("A duel begins.");
        }
        if (now.moving){
            pad.wait(2);
            continue;
        }
        const Tile here{now.x / 2, now.y / 2};
        if (person != 0){
            target = Tile{-1, -1};
            for (const Person& one : now.people){
                target = one.id == person ? Tile{one.x / 2, one.y / 2} : target;
            }
            if (target.x < 0){
                return tool_result(aim + " is not here any more. " + room_words(now));
            }
        }
        const TileWay way = find_way(RoomTiles(now, target), here, target, person != 0);
        if (!way.found){
            return tool_error("No way to " + aim + " from (" + std::to_string(now.x) + "," + std::to_string(now.y) + "). " + room_words(now));
        }
        if (way.steps.empty()){
            if (person == 0){
                return tool_result("There: (" + std::to_string(now.x) + "," + std::to_string(now.y) + "). " + room_words(now));
            }
            const int direction = target.y < here.y ? 0 : target.x > here.x ? 1 : target.y > here.y ? 2 : 3;
            for (int tries = 0; tries < 4 && room().direction != direction; tries++){
                pad.press(DIRECTIONS[direction], 2, 10);
            }
            if (!input.yes("talk", true)){
                return tool_result("Beside " + aim + ".");
            }
            pad.press("A", 5, 60);
            return tool_result("Beside " + aim + " and spoke. On the picture: " + picture_words(console));
        }
        const std::string button = step_button(way.steps[0]);
        pad.hold({button}, 4);
        for (int wait = 0; wait < 12; wait++){
            const Room then = room();
            if (!then.moving && wait > 0){
                break;
            }
            pad.wait(3);
        }
        const Room then = room();
        stuck = then.map == now.map && then.x == now.x && then.y == now.y ? stuck + 1 : 0;
        if (stuck > 5){
            return tool_result(
                "It does not go on at (" + std::to_string(now.x) + "," + std::to_string(now.y) + "): somebody may speak, or a menu is open. "
                "On the picture: " + picture_words(console)
            );
        }
    }
    return tool_result("Still on the way to " + aim + ": call it again.");
}

PlayResult TradingCardGameExpert::run(const PlayCall& call, PlayConsole& console){
    const bool playing = in_duel();
    if (call.name == "pick"){
        return pick(call, console);
    }
    if (call.name == "travel" || call.name == "walk_to"){
        if (playing){
            return tool_error("A duel goes on.");
        }
        return call.name == "travel" ? travel(call, console) : walk_to(call, console);
    }
    if (!playing){
        return tool_error("No duel goes on now.");
    }
    if (call.name == "duel_info"){
        return tool_result(duel_words(true));
    }
    if (call.name == "play_card"){
        return play_card(call, console);
    }
    if (call.name == "attack"){
        return attack(call, console);
    }
    if (call.name == "retreat"){
        return retreat(call, console);
    }
    if (call.name == "end_turn"){
        return end_turn(console);
    }
    return tool_error("There is no tool of this name.");
}

}


std::unique_ptr<GameExpert> make_trading_card_game_expert(GameBus& bus, const CartridgeHeader& header){
    //  Only the American edition: the others have their tables elsewhere.
    if (!header.game_boy || header.title != "POKECARD" || header.code != "AXQE" || header.version != 0){
        return nullptr;
    }
    //  The first cards of the table are the energies, in this order.
    static const uint8_t TYPES[7] = {0x09, 0x08, 0x0b, 0x0a, 0x0c, 0x0d, 0x0e};
    const std::vector<uint8_t> pointers = bus.read_bank(CARD_BANK, (uint16_t)(CARDS + 2), 14);
    for (size_t number = 0; number < 7; number++){
        const int pointer = pointers.size() == 14 ? pointers[number * 2] | (pointers[number * 2 + 1] << 8) : 0;
        const std::vector<uint8_t> type = pointer >= 0x4000 && pointer < 0x8000 ? bus.read_bank(CARD_BANK, (uint16_t)pointer, 1) :
            std::vector<uint8_t>();
        if (type.empty() || type[0] != TYPES[number]){
            return nullptr;
        }
    }
    return std::make_unique<TradingCardGameExpert>(bus);
}


}
}
}
