/*  AIPlaysAll AI Plays: Pokemon Gold, Silver and Crystal in an emulator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Here: what is read from the memory and the cartridge, the ways over the
 *  maps, and what the AI is told. The tools that press buttons are in
 *  ClaudePlays_GoldSilverCrystalRoutines.cpp.
 *
 */

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <queue>
#include <unordered_map>
#include <utility>
#include "ClaudePlays_GoldSilverCrystal.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{
namespace GoldSilverCrystal{

using std::to_string;


//
//  Letters, the screen and its menus
//

std::string letter_text(uint8_t letter){
    if (letter >= 0x80 && letter <= 0x99){
        return std::string(1, (char)('A' + (letter - 0x80)));
    }
    if (letter >= 0xa0 && letter <= 0xb9){
        return std::string(1, (char)('a' + (letter - 0xa0)));
    }
    if (letter >= 0xf6){
        return std::string(1, (char)('0' + (letter - 0xf6)));
    }
    switch (letter){
    case 0x54: return "POKe";
    case 0x4a: return "PKMN";
    case 0x6e: return "Lv";
    case 0x72: return "\"";
    case 0x73: return "\"";
    case 0x75: return "...";
    case 0x9a: return "(";
    case 0x9b: return ")";
    case 0x9c: return ":";
    case 0x9d: return ";";
    case 0x9e: return "[";
    case 0x9f: return "]";
    case 0xd0: return "'d";
    case 0xd1: return "'l";
    case 0xd2: return "'m";
    case 0xd3: return "'r";
    case 0xd4: return "'s";
    case 0xd5: return "'t";
    case 0xd6: return "'v";
    case 0xe0: return "'";
    case 0xe1: return "PK";
    case 0xe2: return "MN";
    case 0xe3: return "-";
    case 0xe6: return "?";
    case 0xe7: return "!";
    case 0xe8: return ".";
    case 0xe9: return "&";
    case 0xea: return "e";
    case 0xef: return " (male)";
    case 0xf0: return "$";
    case 0xf1: return "x";
    case 0xf2: return ".";
    case 0xf3: return "/";
    case 0xf4: return ",";
    case 0xf5: return " (female)";
    default: return "";
    }
}
uint8_t letter_code(char letter){
    if (letter >= 'A' && letter <= 'Z'){
        return (uint8_t)(0x80 + (letter - 'A'));
    }
    if (letter >= 'a' && letter <= 'z'){
        return (uint8_t)(0xa0 + (letter - 'a'));
    }
    if (letter >= '0' && letter <= '9'){
        return (uint8_t)(0xf6 + (letter - '0'));
    }
    switch (letter){
    case ' ': return 0x7f;
    case '(': return 0x9a;
    case ')': return 0x9b;
    case ':': return 0x9c;
    case ';': return 0x9d;
    case '[': return 0x9e;
    case ']': return 0x9f;
    case '-': return 0xe3;
    case '?': return 0xe6;
    case '!': return 0xe7;
    case '.': return 0xe8;
    case '/': return 0xf3;
    case ',': return 0xf4;
    default: return 0;
    }
}
std::string name_text(const std::vector<uint8_t>& bytes, size_t from, size_t length){
    std::string ret;
    for (size_t c = from; c < from + length && c < bytes.size() && bytes[c] != 0x50; c++){
        ret += bytes[c] == 0x7f || bytes[c] == 0x1f ? std::string(" ") : letter_text(bytes[c]);
    }
    return ret;
}

uint8_t Screen::at(int x, int y) const{
    if (x < 0 || y < 0 || x >= WIDTH || y >= HEIGHT || tiles.size() < (size_t)(WIDTH * HEIGHT)){
        return 0;
    }
    return tiles[(size_t)(y * WIDTH + x)];
}
std::string Screen::text(int x, int y, int width) const{
    std::string ret;
    for (int c = x; c < x + width; c++){
        const std::string letter = letter_text(at(c, y));
        if (letter.empty()){
            //  A space, or something that is no letter; one of them is enough.
            if (!ret.empty() && ret.back() != ' '){
                ret += ' ';
            }
        }else{
            ret += letter;
        }
    }
    while (!ret.empty() && ret.back() == ' '){
        ret.pop_back();
    }
    return ret;
}
bool Screen::has_frame(int left, int top, int right, int bottom) const{
    return
        at(left, top) == 0x79 && at(right, top) == 0x7b &&
        at(left, bottom) == 0x7d && at(right, bottom) == 0x7e;
}
bool Screen::has_text_box() const{
    if (!has_frame(0, 12, 19, 17)){
        return false;
    }
    //  (In a battle its menus are drawn over a part of it. The arrow that asks
    //  for a button blinks in its lower edge.)
    for (int x = 1; x < 19; x++){
        const uint8_t tile = at(x, 17);
        if (tile != 0x7a && !(x == 18 && tile == ARROW_DOWN)){
            return false;
        }
    }
    return at(8, 13) != 0x7c && at(4, 13) != 0x7c && at(2, 13) != 0x7c;
}
bool Screen::has_dial() const{
    const auto arrows = [this](int x, int y){ return at(x, y) == 0xef && at(x, y + 3) == 0xf5; };
    return arrows(14, 3) || arrows(11, 7) || arrows(15, 7);
}
std::array<std::string, 2> Screen::box_lines() const{
    if (!has_text_box()){
        return {};
    }
    return {text(1, 14, 18), text(1, 16, 18)};
}


int Menu::find(const std::string& word) const{
    const std::string wanted = short_form(word);
    if (wanted.empty()){
        return -1;
    }
    int begins = -1;
    int count = 0;
    for (size_t c = 0; c < entries.size(); c++){
        const std::string entry = short_form(entries[c]);
        if (entry == wanted){
            return (int)c;
        }
        if (entry.size() > wanted.size() && entry.compare(0, wanted.size(), wanted) == 0){
            begins = (int)c;
            count++;
        }
    }
    return count == 1 ? begins : -1;
}
std::string Menu::in_words() const{
    switch (kind){
    case Kind::NONE:
        return "";
    case Kind::QUANTITY:
        return "How many (choose a number)";
    case Kind::FLY:
        return "The map for FLY, at " + (entries.empty() ? std::string("?") : entries[0]);
    case Kind::NAMING:
        return "The letters to write a name with (type_name)";
    case Kind::RADIO:
        return "The radio of the Pokegear";
    default:
        break;
    }
    //  Of a long list only what is around the cursor.
    const int count = (int)entries.size();
    const int first = count > 24 ? std::max(0, current - 8) : 0;
    const int last = count > 24 ? std::min(count, current + 9) : count;
    std::string ret = first > 0 ? "..., " : "";
    for (int c = first; c < last; c++){
        ret += c > first ? ", " : "";
        ret += entries[(size_t)c].empty() ? "?" : entries[(size_t)c];
        ret += c == current ? " (cursor)" : "";
    }
    return ret + (last < count ? ", ..." : "");
}


//
//  The team and the bag
//

bool Member::knows(int move) const{
    return std::any_of(moves.begin(), moves.end(), [&](const Move& known){ return known.number == move; });
}
std::string Member::name() const{
    if (egg){
        return "EGG";
    }
    if (nickname.empty() || short_form(nickname) == short_form(species_name)){
        return species_name.empty() ? "?" : species_name;
    }
    return nickname + " (" + species_name + ")";
}
std::string status_word(uint8_t status){
    if ((status & 0x07) != 0) return "asleep";
    if ((status & 0x08) != 0) return "poisoned";
    if ((status & 0x10) != 0) return "burned";
    if ((status & 0x20) != 0) return "frozen";
    if ((status & 0x40) != 0) return "paralyzed";
    return "";
}
BattleBrain::Battler Member::battler() const{
    using namespace BattleBrain;
    Battler ret = make_battler(Generation::GOLD_SILVER_CRYSTAL, dex, std::max(1, level));
    ret.name = species_name;
    ret.hp = hp;
    ret.max_hp = std::max(1, max_hp);
    if (attack > 0 && defense > 0 && speed > 0 && sp_attack > 0 && sp_defense > 0){
        ret.attack = attack;
        ret.defense = defense;
        ret.speed = speed;
        ret.sp_attack = sp_attack;
        ret.sp_defense = sp_defense;
        ret.stages_included = true;
    }
    ret.status =
        (status & 0x07) != 0 ? Status::ASLEEP :
        (status & 0x08) != 0 ? Status::POISONED :
        (status & 0x10) != 0 ? Status::BURNED :
        (status & 0x20) != 0 ? Status::FROZEN :
        (status & 0x40) != 0 ? Status::PARALYZED : Status::NONE;
    ret.moves.clear();
    for (const Member::Move& known : moves){
        BattleBrain::Move move = move_by_number(Generation::GOLD_SILVER_CRYSTAL, known.number);
        move.pp = known.pp;
        ret.moves.push_back(std::move(move));
    }
    return ret;
}


//
//  A map
//

bool Person::is_on(Tile place) const{
    if (at == place){
        return true;
    }
    //  Four of them are as large as four people.
    const bool large = picture == Pictures::BIG_SNORLAX || picture == 0x47 || picture == 0x50 || picture == 0xf3;
    return large && place.x >= at.x && place.x <= at.x + 1 && place.y >= at.y && place.y <= at.y + 1;
}
uint8_t MapData::tile(Tile place) const{
    const int x = place.x + BORDER;
    const int y = place.y + BORDER;
    if (x < 0 || y < 0 || x >= width + 2 * BORDER || y >= height + 2 * BORDER){
        return 0xff;
    }
    const size_t at = (size_t)y * (size_t)(width + 2 * BORDER) + (size_t)x;
    return at < tiles.size() ? tiles[at] : 0xff;
}
Ground MapData::ground(Tile place) const{
    const uint8_t here = tile(place);
    if (here == Collision::UNKNOWN){
        return Ground::UNKNOWN;
    }
    if (is_cut_tree(here)){
        return Ground::TREE;
    }
    if (is_headbutt_tree(here)){
        return Ground::HEADBUTT;
    }
    if (is_whirlpool(here)){
        return Ground::WHIRLPOOL;
    }
    if (is_waterfall(here)){
        return Ground::WATERFALL;
    }
    switch (permission(here)){
    case Permission::WATER: return Ground::WATER;
    case Permission::WALL: return Ground::WALL;
    default: break;
    }
    return is_ice(here) ? Ground::ICE : is_grass(here) ? Ground::GRASS : Ground::FLOOR;
}
const Exit* MapData::exit_at(Tile place) const{
    for (const Exit& exit : exits){
        if (exit.at == place){
            return &exit;
        }
    }
    return nullptr;
}
const Person* MapData::person_at(Tile place) const{
    for (const Person& person : people){
        if (!person.gone && person.is_on(place)){
            return &person;
        }
    }
    return nullptr;
}
Tile MapData::carried_to(Tile place, Step step) const{
    for (int c = 0; c < 200; c++){
        const uint8_t here = tile(place);
        Step next = step;
        if (!is_ice(here) && !carries(here, next)){
            break;
        }
        const Tile ahead = next_tile(place, next);
        const Ground ground = inside(ahead) ? MapData::ground(ahead) : Ground::WALL;
        if (
            ground == Ground::WALL || ground == Ground::UNKNOWN || ground == Ground::TREE || ground == Ground::HEADBUTT ||
            (ground == Ground::WATER && is_ice(here)) || person_at(ahead) != nullptr ||
            has_side_wall(here, next) || has_side_wall(tile(ahead), opposite(next))
        ){
            break;
        }
        place = ahead;
        step = next;
    }
    return place;
}


//
//  The memory
//

namespace{

const uint16_t PAGE = 0x100;
const uint16_t ROM_PAGE = 0x400;
const uint8_t EGG = 0xfd;

int big16(const std::vector<uint8_t>& bytes, size_t at){
    return at + 1 < bytes.size() ? bytes[at] * 256 + bytes[at + 1] : 0;
}
uint16_t small16(const std::vector<uint8_t>& bytes, size_t at){
    return at + 1 < bytes.size() ? (uint16_t)(bytes[at] + bytes[at + 1] * 256) : (uint16_t)0;
}

}

Memory::Memory(GameBus& bus, Edition edition)
    : m_bus(bus)
    , m_edition(edition)
    , m_at(addresses(edition))
{}
void Memory::fresh(){
    m_pages.clear();
}
std::vector<uint8_t> Memory::read_page(uint16_t address, size_t bytes){
    if (address >= 0xd000 && address < 0xe000 && !m_no_ram_banks){
        std::vector<uint8_t> ret = m_bus.read_bank(1, address, bytes);
        if (!ret.empty()){
            return ret;
        }
        //  This emulator only gives the bank that is in. That is the first one
        //  nearly always.
        m_no_ram_banks = true;
    }
    return m_bus.read(address, bytes);
}
std::vector<uint8_t> Memory::read(uint16_t address, size_t bytes){
    std::vector<uint8_t> ret(bytes, 0);
    for (size_t c = 0; c < bytes; c++){
        const uint32_t at = address + (uint32_t)c;
        if (at > 0xffff){
            break;
        }
        const uint16_t page = (uint16_t)(at / PAGE);
        std::map<uint16_t, std::vector<uint8_t>>::iterator found = m_pages.find(page);
        if (found == m_pages.end()){
            found = m_pages.emplace(page, read_page((uint16_t)(page * PAGE), PAGE)).first;
        }
        const size_t inside = at % PAGE;
        ret[c] = inside < found->second.size() ? found->second[inside] : (uint8_t)0;
    }
    return ret;
}
uint8_t Memory::read8(uint16_t address){
    return read(address, 1)[0];
}
int Memory::read16_big(uint16_t address){
    return big16(read(address, 2), 0);
}
int Memory::read16(uint16_t address){
    return small16(read(address, 2), 0);
}
std::vector<uint8_t> Memory::rom(uint16_t bank, uint16_t address, size_t bytes){
    std::vector<uint8_t> ret(bytes, 0);
    for (size_t c = 0; c < bytes; c++){
        const uint32_t at = address + (uint32_t)c;
        if (m_no_banks || at >= (bank == 0 ? 0x4000u : 0x8000u)){
            return {};
        }
        const uint32_t page = (uint32_t)bank * 0x100 + at / ROM_PAGE;
        std::map<uint32_t, std::vector<uint8_t>>::iterator found = m_rom.find(page);
        if (found == m_rom.end()){
            const uint16_t from = (uint16_t)(at / ROM_PAGE * ROM_PAGE);
            std::vector<uint8_t> got = bank == 0 ? m_bus.read(from, ROM_PAGE) : m_bus.read_bank(bank, from, ROM_PAGE);
            if (got.size() < ROM_PAGE){
                m_no_banks = m_no_banks || got.empty();
                return {};
            }
            found = m_rom.emplace(page, std::move(got)).first;
        }
        ret[c] = found->second[at % ROM_PAGE];
    }
    return ret;
}

bool Memory::in_game(){
    const int width = read8(m_at.wMapWidth);
    const int height = read8(m_at.wMapHeight);
    const uint8_t name = read8(m_at.wPlayerName);
    const uint8_t status = read8(m_at.wMapStatus);
    return
        width > 0 && width <= 60 && height > 0 && height <= 80 && is_map(m_edition, map()) &&
        status >= 1 && status <= 2 && name >= 0x80 && name != 0xff &&
        read8(m_at.wXCoord) <= 2 * width + 1 && read8(m_at.wYCoord) <= 2 * height + 1;
}
uint16_t Memory::map(){
    return map_id(read8(m_at.wMapGroup), read8(m_at.wMapNumber));
}
Tile Memory::player(){
    //  (Over the edge of the map for the moment of a change: -1.)
    const int x = read8(m_at.wXCoord);
    const int y = read8(m_at.wYCoord);
    return Tile{x == 0xff ? -1 : x, y == 0xff ? -1 : y};
}
Step Memory::facing(){
    switch (read8(m_at.wPlayerDirection) >> 2 & 3){
    case 1: return Step::UP;
    case 2: return Step::LEFT;
    case 3: return Step::RIGHT;
    default: return Step::DOWN;
    }
}
bool Memory::surfing(){
    const uint8_t state = read8(m_at.wPlayerState);
    return state == 4 || state == 8;
}
bool Memory::biking(){
    return read8(m_at.wPlayerState) == 1;
}
int Memory::battle(){
    const uint8_t value = read8(m_at.wBattleMode);
    return value == 1 || value == 2 ? value : 0;
}
bool Memory::contest_battle(){
    return battle() != 0 && read8(m_at.wBattleType) == 6;
}
bool Memory::window_open(){
    return read8(m_at.hWY) < 0x90;
}
bool Memory::free_to_walk(){
    //  (Down the Cycling Road the bicycle rolls by itself, always.)
    const bool rolls = (read8(m_at.wBikeFlags) & 0x04) != 0 && biking();
    return
        read8(m_at.wBattleMode) == 0 && read8(m_at.wMapStatus) == 2 && read8(m_at.wScriptRunning) == 0 &&
        read8(m_at.wMapEventStatus) == 0 && (rolls || (read8(m_at.wPlayerStepFlags) & 0xa0) == 0);
}

Screen Memory::screen(){
    Screen ret;
    const std::vector<uint8_t> first = read(m_at.wTilemap, 180);
    const std::vector<uint8_t> second = read((uint16_t)(m_at.wTilemap + 180), 180);
    ret.tiles = first;
    ret.tiles.insert(ret.tiles.end(), second.begin(), second.end());
    return ret;
}

namespace{

//  "B1F" of the numbers that the lists of elevators have.
std::string floor_name(uint8_t number){
    return
        number < 4 ? "B" + to_string(4 - number) + "F" :
        number < 15 ? to_string(number - 3) + "F" :
        number == 15 ? "ROOF" : "";
}

}

Menu Memory::menu(){
    const Screen now = screen();
    Menu ret;

    const std::string letters = short_form(now.text(1, 16, 18));
    if (letters == "lowerdelend" || letters == "upperdelend"){
        ret.kind = Menu::Kind::NAMING;
        return ret;
    }
    if (now.at(1, 0) == 0x30 && now.at(18, 1) == 0x34){
        ret.kind = Menu::Kind::FLY;
        ret.entries.push_back(now.text(2, 1, 16));
        return ret;
    }
    if (
        (now.has_frame(15, 9, 19, 11) && now.at(16, 10) == Screen::TIMES) ||
        (now.has_frame(7, 15, 19, 17) && now.at(8, 16) == Screen::TIMES)
    ){
        ret.kind = Menu::Kind::QUANTITY;
        ret.current = read8(m_at.wItemQuantityChange);
        return ret;
    }

    const int left = read8(m_at.w2DMenuCursorInitX);
    const int top = read8(m_at.w2DMenuCursorInitY);
    const int rows = read8(m_at.w2DMenuNumRows);
    const int columns = std::max<int>(1, read8(m_at.w2DMenuNumCols));
    const uint8_t offsets = read8(m_at.w2DMenuCursorOffsets);
    const int down = offsets >> 4;
    const int across = offsets & 0x0f;
    const int row = read8(m_at.wMenuCursorY) - 1;
    const int column = read8(m_at.wMenuCursorX) - 1;
    if (
        rows < 1 || rows > 17 || columns > 4 || row < 0 || row >= rows || column < 0 || column >= columns ||
        now.at(left + column * across, top + row * down) != Screen::CURSOR
    ){
        return ret;
    }
    ret.columns = columns;
    ret.current = row * columns + column;

    if (battle() != 0 && rows == 2 && columns == 2 && top == 14){
        ret.kind = contest_battle() ? Menu::Kind::CONTEST : Menu::Kind::BATTLE;
        ret.entries = {"FIGHT", "PKMN", ret.kind == Menu::Kind::CONTEST ? "PARK BALL" : "PACK", "RUN"};
        return ret;
    }
    if (battle() != 0 && left == 5 && down == 1 && columns == 1 && (top == 13 || top == 9)){
        ret.kind = Menu::Kind::MOVES;
        for (const Member::Move& move : own_fighter().moves){
            ret.entries.push_back(move.name);
        }
        return ret;
    }
    const std::vector<Member> members = team();
    //  (Without CANCEL when two change places.)
    const int places = (int)members.size();
    if (left == 0 && top == 1 && down == 2 && columns == 1 && (rows == places + 1 || rows == places) && now.at(0, 0) != 0x79){
        ret.kind = Menu::Kind::PARTY;
        for (const Member& member : members){
            ret.entries.push_back(member.egg ? "EGG" : member.nickname.empty() ? member.species_name : member.nickname);
        }
        if (rows > places){
            ret.entries.push_back("CANCEL");
        }
        return ret;
    }

    //  A list that scrolls. Of what cannot be seen the names come from the
    //  memory; what is no item is read from the screen.
    if ((read8(m_at.w2DMenuFlags1) & 0x0c) == 0x0c && columns == 1){
        ret.kind = Menu::Kind::LIST;
        ret.pack = left == 7 && top == 2;
        const bool machines = ret.pack && read8(m_at.wCurPocket) == (uint8_t)Pocket::MACHINES;
        const int scroll = read8(machines ? m_at.wTMHMPocketScrollPosition : m_at.wMenuScrollPosition);
        ret.current = scroll + row;
        std::vector<std::string> floors;
        if (machines){
            for (const Stack& stack : bag(Pocket::MACHINES)){
                ret.entries.push_back(item_name(stack.item));
            }
        }else{
            const int count = std::min<int>(read8(m_at.wScrollingMenuListSize), 60);
            const uint16_t list = (uint16_t)read16(m_at.wMenuData_ItemsPointerAddr);
            const int each = read8(m_at.wMenuData_ScrollingMenuItemFormat) == 2 ? 2 : 1;
            const std::vector<uint8_t> items = list >= 0xc000 ? read((uint16_t)(list + 1), (size_t)(count * each)) : std::vector<uint8_t>();
            for (int c = 0; c < count; c++){
                const uint8_t item = (size_t)(c * each) < items.size() ? items[(size_t)(c * each)] : (uint8_t)0;
                ret.entries.push_back(item_name(item));
                floors.push_back(floor_name(item));
            }
        }
        ret.entries.push_back("CANCEL");
        floors.push_back("CANCEL");
        const auto seen = [&](int entry){
            const int line = entry - scroll;
            return line >= 0 && line < rows ? now.text(left + 1, top + line * down, Screen::WIDTH - left - 2) : std::string();
        };
        const auto fits = [&](const std::vector<std::string>& names){
            for (size_t c = 0; c < names.size(); c++){
                const std::string word = short_form(seen((int)c));
                const std::string name = short_form(names[c]);
                if (!word.empty() && (name.empty() || (name.compare(0, word.size(), word) != 0 && word.compare(0, name.size(), name) != 0))){
                    return false;
                }
            }
            return true;
        };
        if (!machines && !fits(ret.entries)){
            if (fits(floors)){
                ret.entries = floors;
            }else{
                for (size_t c = 0; c + 1 < ret.entries.size(); c++){
                    ret.entries[c] = seen((int)c);
                }
            }
        }
        return ret;
    }

    ret.kind = Menu::Kind::PLAIN;
    for (int c = 0; c < rows * columns; c++){
        const int x = left + c % columns * across;
        const int y = top + c / columns * down;
        int width = 0;
        while (x + 1 + width < Screen::WIDTH && (columns == 1 || width + 1 < across)){
            const uint8_t tile = now.at(x + 1 + width, y);
            if (tile >= 0x79 && tile <= 0x7e){
                break;
            }
            width++;
        }
        ret.entries.push_back(now.text(x + 1, y, width));
    }
    return ret;
}

Member Memory::read_member(uint16_t address, bool in_battle){
    const std::vector<uint8_t> bytes = read(address, in_battle ? 0x20 : 0x30);
    Member ret;
    ret.dex = bytes[0];
    ret.species_name = BattleBrain::species_by_number(BattleBrain::Generation::GOLD_SILVER_CRYSTAL, ret.dex).name;
    ret.held = bytes[1];
    const size_t genes = in_battle ? 0x06 : 0x15;
    ret.happiness = bytes[in_battle ? 0x0c : 0x1b];
    ret.level = bytes[in_battle ? 0x0d : 0x1f];
    ret.status = bytes[in_battle ? 0x0e : 0x20];
    const size_t numbers = in_battle ? 0x10 : 0x22;
    ret.hp = big16(bytes, numbers);
    ret.max_hp = big16(bytes, numbers + 2);
    ret.attack = big16(bytes, numbers + 4);
    ret.defense = big16(bytes, numbers + 6);
    ret.speed = big16(bytes, numbers + 8);
    ret.sp_attack = big16(bytes, numbers + 10);
    ret.sp_defense = big16(bytes, numbers + 12);
    const uint8_t ratio = gender_ratio(ret.dex);
    const uint8_t gene = (uint8_t)((bytes[genes] & 0xf0) | bytes[genes + 1] >> 4);
    ret.gender =
        ratio == 0xff ? Member::Gender::NONE :
        ratio == 0 || (ratio != 0xfe && gene > ratio) ? Member::Gender::MALE : Member::Gender::FEMALE;
    for (size_t c = 0; c < 4; c++){
        const int number = bytes[2 + c];
        if (number == 0){
            continue;
        }
        Member::Move move;
        move.number = number;
        move.name = BattleBrain::move_by_number(BattleBrain::Generation::GOLD_SILVER_CRYSTAL, number).name;
        move.pp = bytes[(in_battle ? 0x08 : 0x17) + c] & 0x3f;
        ret.moves.push_back(std::move(move));
    }
    return ret;
}
std::vector<Member> Memory::team(){
    std::vector<Member> ret;
    const int count = read8(m_at.wPartyCount);
    if (count > 6){
        return ret;
    }
    for (int c = 0; c < count; c++){
        Member member = read_member((uint16_t)(m_at.wPartyMons + c * 0x30), false);
        member.nickname = name_text(read((uint16_t)(m_at.wPartyMonNicknames + c * 11), 11), 0, 11);
        member.egg = read8((uint16_t)(m_at.wPartySpecies + c)) == EGG;
        ret.push_back(std::move(member));
    }
    return ret;
}
std::vector<Stack> Memory::bag(Pocket pocket){
    std::vector<Stack> ret;
    if (pocket == Pocket::MACHINES){
        const std::vector<uint8_t> counts = read(m_at.wTMsHMs, (size_t)MACHINES);
        for (int c = 0; c < MACHINES; c++){
            if (counts[(size_t)c] != 0){
                ret.push_back(Stack{machine_item(c), counts[(size_t)c]});
            }
        }
        return ret;
    }
    const bool keys = pocket == Pocket::KEY_ITEMS;
    const uint16_t start = keys ? m_at.wNumKeyItems : pocket == Pocket::BALLS ? m_at.wNumBalls : m_at.wNumItems;
    const size_t places = keys ? KEY_ITEM_PLACES : pocket == Pocket::BALLS ? BALL_PLACES : ITEM_PLACES;
    const size_t count = read8(start);
    if (count > places){
        return ret;
    }
    const size_t each = keys ? 1 : 2;
    const std::vector<uint8_t> bytes = read((uint16_t)(start + 1), count * each);
    for (size_t c = 0; c < count && bytes[each * c] != 0xff; c++){
        ret.push_back(Stack{bytes[each * c], keys ? 1 : (int)bytes[each * c + 1]});
    }
    return ret;
}
std::vector<Stack> Memory::bag(){
    std::vector<Stack> ret;
    for (const Pocket pocket : {Pocket::ITEMS, Pocket::BALLS, Pocket::KEY_ITEMS, Pocket::MACHINES}){
        const std::vector<Stack> part = bag(pocket);
        ret.insert(ret.end(), part.begin(), part.end());
    }
    return ret;
}
int Memory::count_of(uint8_t item){
    int ret = 0;
    for (const Stack& stack : bag()){
        ret += stack.item == item ? stack.count : 0;
    }
    return ret;
}
int Memory::money(){
    const std::vector<uint8_t> bytes = read(m_at.wMoney, 3);
    return bytes[0] * 0x10000 + bytes[1] * 0x100 + bytes[2];
}
int Memory::coins(){
    return read16_big(m_at.wCoins);
}
uint16_t Memory::badges(){
    return (uint16_t)(read8(m_at.wJohtoBadges) | read8(m_at.wKantoBadges) << 8);
}
bool Memory::flag(int number){
    return number >= 0 && (read8((uint16_t)(m_at.wEventFlags + number / 8)) >> (number % 8) & 1) != 0;
}
bool Memory::happened(Event event){
    return flag((int)event);
}
Memory::Daytime Memory::daytime(){
    const int now = hour();
    return now < 4 || now >= 18 ? Daytime::NIGHT : now < 10 ? Daytime::MORNING : Daytime::DAY;
}
int Memory::weekday(){
    return read8(m_at.wCurDay) % 7;
}
int Memory::hour(){
    return read8(m_at.hHours) % 24;
}
int Memory::minute(){
    return read8(m_at.hMinutes) % 60;
}
bool Memory::is_gone(const Person& person){
    if (person.picture == 0 || (person.flag >= 0 && flag(person.flag))){
        return true;
    }
    if (person.from_hour == 0xff){
        //  A bit each for the morning, the day and the night; 0xff: always there.
        return person.to_hour != 0xff && (person.to_hour >> (int)daytime() & 1) == 0;
    }
    if (person.from_hour == person.to_hour){
        return false;
    }
    const int now = hour();
    return person.from_hour < person.to_hour ?
        now < person.from_hour || now > person.to_hour :
        now < person.from_hour && now > person.to_hour;
}
int Memory::boxed(){
    const std::vector<uint8_t> count = m_bus.read_bank(1, m_at.sBoxCount, 1);
    return count.empty() || count[0] > 20 ? -1 : count[0];
}
StoryState Memory::story(){
    StoryState ret;
    ret.edition = m_edition;
    ret.badges = badges();
    ret.pokegear = read8(m_at.wPokegearFlags);
    ret.halls_of_fame = read8(m_at.wHallOfFameCount);
    ret.happened = [this](Event event){ return happened(event); };
    ret.has_item = [this](uint8_t item){ return count_of(item) > 0; };
    return ret;
}
int Memory::species_owned(){
    int ret = 0;
    for (int dex = 1; dex <= 251; dex++){
        ret += owns(dex) ? 1 : 0;
    }
    return ret;
}
bool Memory::owns(int dex){
    return dex > 0 && (read8((uint16_t)(m_at.wPokedexCaught + (dex - 1) / 8)) >> ((dex - 1) % 8) & 1) != 0;
}

int Memory::fighting_member(){
    return read8(m_at.wCurBattleMon);
}
Member Memory::own_fighter(){
    Member ret = read_member(m_at.wBattleMon, true);
    ret.nickname = name_text(read(m_at.wBattleMonNickname, 11), 0, 11);
    return ret;
}
Member Memory::foe(){
    return read_member(m_at.wEnemyMon, true);
}
BattleBrain::Situation Memory::situation(bool to_catch){
    BattleBrain::Situation ret;
    ret.generation = BattleBrain::Generation::GOLD_SILVER_CRYSTAL;
    ret.mine = own_fighter().battler();
    ret.foe = foe().battler();
    ret.to_catch = to_catch;
    const auto add = [&](BattleBrain::Battler& battler, uint16_t stages, uint16_t confused, uint16_t seeded, uint16_t screens){
        const std::vector<uint8_t> levels = read(stages, 7);
        const auto stage = [&](size_t which){
            return levels[which] >= 1 && levels[which] <= 13 ? (int)levels[which] - 7 : 0;
        };
        battler.attack_stage = stage(0);
        battler.defense_stage = stage(1);
        battler.speed_stage = stage(2);
        battler.sp_attack_stage = stage(3);
        battler.sp_defense_stage = stage(4);
        battler.accuracy_stage = stage(5);
        battler.evasion_stage = stage(6);
        battler.confused = (read8(confused) & 0x80) != 0;
        battler.seeded = (read8(seeded) & 0x80) != 0;
        battler.light_screen = (read8(screens) & 0x08) != 0;
        battler.reflect = (read8(screens) & 0x10) != 0;
    };
    add(ret.mine, m_at.wPlayerStatLevels, m_at.wPlayerSubStatus3, m_at.wPlayerSubStatus4, m_at.wPlayerScreens);
    add(ret.foe, m_at.wEnemyStatLevels, m_at.wEnemySubStatus3, m_at.wEnemySubStatus4, m_at.wEnemyScreens);
    //  Two moves double each time that they hit in a row.
    const auto grow = [&](BattleBrain::Battler& battler, uint16_t state, uint16_t rolled, uint16_t cut){
        const int rolls = (read8(state) & 0x40) != 0 ? std::min<int>(read8(rolled), 4) : 0;
        const int cuts = std::min<int>(read8(cut), 4);
        for (BattleBrain::Move& move : battler.moves){
            move.power <<= move.number == 205 ? rolls : move.number == 210 ? cuts : 0;
        }
    };
    grow(ret.mine, m_at.wPlayerSubStatus1, m_at.wPlayerRolloutCount, m_at.wPlayerFuryCutterCount);
    grow(ret.foe, m_at.wEnemySubStatus1, m_at.wEnemyRolloutCount, m_at.wEnemyFuryCutterCount);
    const int disabled = read8(m_at.wPlayerDisableCount) >> 4;
    if (disabled >= 1 && disabled <= (int)ret.mine.moves.size()){
        ret.mine.moves[(size_t)(disabled - 1)].disabled = true;
    }
    const std::vector<Member> all = team();
    for (size_t c = 0; c < all.size(); c++){
        if ((int)c != fighting_member() && all[c].hp > 0 && !all[c].egg){
            ret.bench.push_back(all[c].battler());
        }
    }
    //  Every badge makes the player's moves of its own type an eighth stronger.
    using Type = BattleBrain::Type;
    static const Type TYPES[] = {
        Type::FLYING, Type::BUG, Type::NORMAL, Type::GHOST, Type::STEEL, Type::FIGHTING, Type::ICE, Type::DRAGON,
        Type::ROCK, Type::WATER, Type::ELECTRIC, Type::GRASS, Type::POISON, Type::PSYCHIC, Type::FIRE, Type::GROUND,
    };
    const uint16_t have = badges();
    const auto strengthen = [&](BattleBrain::Battler& battler){
        for (BattleBrain::Move& move : battler.moves){
            for (size_t c = 0; c < std::size(TYPES); c++){
                if ((have >> c & 1) != 0 && move.type == TYPES[c]){
                    move.power += move.power / 8;
                }
            }
        }
    };
    strengthen(ret.mine);
    for (BattleBrain::Battler& battler : ret.bench){
        strengthen(battler);
    }
    return ret;
}

void Memory::put_live(MapData& map){
    map.live = true;
    const int blocks_wide = map.width / 2;
    const int blocks_high = map.height / 2;
    const int across = map.width + 2 * MapData::BORDER;

    //  The blocks of the map with three of its neighbours' on each side.
    const int stride = blocks_wide + 6;
    const std::vector<uint8_t> blocks = read(m_at.wOverworldMapBlocks, (size_t)stride * (size_t)(blocks_high + 6));
    const uint16_t bank = read8(m_at.wTilesetCollisionBank);
    const uint32_t shapes = (uint32_t)read16(m_at.wTilesetCollisionAddress);
    const bool known = shapes >= 0x4000 && shapes < 0x8000 && !map.tiles.empty();
    for (int y = -MapData::BORDER; known && y < map.height + MapData::BORDER; y++){
        for (int x = -MapData::BORDER; x < map.width + MapData::BORDER; x++){
            const int column = x + 6;
            const int row = y + 6;
            const uint32_t block = blocks[(size_t)(row / 2 * stride + column / 2)];
            const uint32_t at = shapes + block * 4 + (uint32_t)(row % 2 * 2 + column % 2);
            const std::vector<uint8_t> tile = at < 0x8000 ? rom(bank, (uint16_t)at, 1) : std::vector<uint8_t>();
            if (!tile.empty()){
                map.tiles[(size_t)(y + MapData::BORDER) * (size_t)across + (size_t)(x + MapData::BORDER)] = tile[0];
            }
        }
    }

    //  The things of the map come after the player, in the order of its list.
    const bool listed = !map.people.empty();
    for (int c = 1; c <= 15; c++){
        const std::vector<uint8_t> object = read((uint16_t)(m_at.wMapObjects + 16 * c), 16);
        if (object[1] == 0 || object[1] == 0xff){
            continue;
        }
        const std::vector<Person>::iterator found = std::find_if(
            map.people.begin(), map.people.end(), [&](const Person& person){ return person.number == c; }
        );
        if (listed && found == map.people.end()){
            break;
        }
        Person person = listed ? *found : Person();
        person.number = c;
        person.picture = object[1];
        person.at = Tile{object[3] - 4, object[2] - 4};
        if (object[0] < 13){
            const std::vector<uint8_t> shown = read((uint16_t)(m_at.wObjectStructs + 40 * object[0]), 40);
            if (shown[0] != 0){
                person.at = Tile{shown[0x10] - 4, shown[0x11] - 4};
            }
        }
        person.gone = read8((uint16_t)(m_at.wObjectMasks + c)) == 0xff;
        if (listed){
            *found = person;
        }else{
            map.people.push_back(person);
        }
    }
}


//
//  The world: the way to a place, also over many maps
//

namespace{

const Step STEPS[4] = {Step::UP, Step::DOWN, Step::LEFT, Step::RIGHT};

//  An exit where the player stands is taken as soon as he steps on it, or when
//  he presses "step" on it. False: it only lets people out.
bool way_through(const MapData& map, Tile place, bool& by_itself, Step& step){
    const uint8_t here = map.tile(place);
    by_itself = is_exit_by_itself(here);
    return by_itself || is_carpet(here, step);
}
//  Out of a door or a cave the player takes a step down by himself.
bool steps_out(uint8_t collision){
    return collision == 0x71 || collision == 0x79 || collision == 0x7a || collision == 0x7b;
}

struct Node{
    double cost = 0;
    uint32_t from = 0;
    Hop hop;
    bool first = true;
    bool done = false;
    bool walled = false;        //  Went through something to get here.
};
uint32_t key_of(uint16_t map, Tile tile){
    return (uint32_t)map * 0x10000 + (uint32_t)(uint8_t)tile.y * 0x100 + (uint32_t)(uint8_t)tile.x;
}

}

Step opposite(Step step){
    switch (step){
    case Step::UP: return Step::DOWN;
    case Step::DOWN: return Step::UP;
    case Step::LEFT: return Step::RIGHT;
    default: return Step::LEFT;
    }
}

bool World::knows_the_world(){
    if (m_readable < 0){
        m_readable = read_map(Maps::NEW_BARK_TOWN) ? 1 : 0;
    }
    return m_readable == 1;
}

std::unique_ptr<MapData> World::read_map(uint16_t number){
    const Edition edition = m_memory.edition();
    const CartridgePlaces& places = cartridge_places(edition);
    if (!is_map(edition, number)){
        return nullptr;
    }
    const std::vector<uint8_t> group = m_memory.rom(places.groups_bank, (uint16_t)(places.groups + 2 * ((number >> 8) - 1)), 2);
    if (group.empty()){
        return nullptr;
    }
    const std::vector<uint8_t> entry = m_memory.rom(places.groups_bank, (uint16_t)(small16(group, 0) + 9 * ((number & 0xff) - 1)), 9);
    if (entry.empty()){
        return nullptr;
    }
    const std::vector<uint8_t> header = m_memory.rom(entry[0], small16(entry, 3), 12);
    if (header.empty()){
        return nullptr;
    }
    std::unique_ptr<MapData> ret = std::make_unique<MapData>();
    ret->number = number;
    ret->tileset = entry[1];
    ret->environment = entry[2];
    const int blocks_high = header[1];
    const int blocks_wide = header[2];
    if (blocks_high == 0 || blocks_wide == 0 || blocks_high > 80 || blocks_wide > 60){
        return nullptr;
    }
    ret->width = blocks_wide * 2;
    ret->height = blocks_high * 2;

    uint16_t at = (uint16_t)(small16(entry, 3) + 12);
    for (size_t c = 0; c < 4; c++){
        if ((header[11] >> (3 - c) & 1) == 0){
            continue;
        }
        const std::vector<uint8_t> one = m_memory.rom(entry[0], at, 12);
        at = (uint16_t)(at + 12);
        if (one.empty()){
            return nullptr;
        }
        Connection& side = ret->connections[c];
        side.map = map_id(one[0], one[1]);
        side.there = is_map(edition, side.map);
        const bool upright = c < 2;
        side.edge = one[upright ? 8 : 9];
        side.shift = (int8_t)one[upright ? 9 : 8];
    }

    const std::vector<uint8_t> shape = m_memory.rom(places.tilesets_bank, (uint16_t)(places.tilesets + 15 * ret->tileset + 6), 3);
    const std::vector<uint8_t> blocks = m_memory.rom(header[3], small16(header, 4), (size_t)(blocks_wide * blocks_high));
    if (shape.empty() || blocks.empty()){
        return nullptr;
    }
    const uint32_t shapes = small16(shape, 1);
    const int across = ret->width + 2 * MapData::BORDER;
    ret->tiles.assign((size_t)across * (size_t)(ret->height + 2 * MapData::BORDER), Collision::UNKNOWN);
    for (int y = 0; y < ret->height; y++){
        for (int x = 0; x < ret->width; x++){
            const uint32_t block = blocks[(size_t)(y / 2 * blocks_wide + x / 2)];
            const uint32_t place = shapes + block * 4 + (uint32_t)(y % 2 * 2 + x % 2);
            const std::vector<uint8_t> tile = place < 0x8000 ? m_memory.rom(shape[0], (uint16_t)place, 1) : std::vector<uint8_t>();
            if (!tile.empty()){
                ret->tiles[(size_t)(y + MapData::BORDER) * (size_t)across + (size_t)(x + MapData::BORDER)] = tile[0];
            }
        }
    }

    //  The scripts that run when the player comes onto it: of the scenes (four
    //  bytes each), then the ones with a kind. Kind 1 changes blocks.
    const uint16_t scripts = small16(header, 7);
    const uint16_t bank = header[6];
    if (scripts >= 0x4000 && scripts < 0x8000){
        const std::vector<uint8_t> scenes_there = m_memory.rom(bank, scripts, 1);
        const uint16_t kinds_at = (uint16_t)(scripts + 1 + (scenes_there.empty() ? 0 : scenes_there[0]) * 4);
        const std::vector<uint8_t> kinds = m_memory.rom(bank, kinds_at, 1 + 3 * 8);
        for (size_t c = 0; !kinds.empty() && c < std::min<size_t>(kinds[0], 8); c++){
            const uint16_t place = small16(kinds, 2 + 3 * c);
            if (kinds[1 + 3 * c] == 1 && place >= 0x4000 && place < 0x7f00){
                ret->changes = m_memory.rom(bank, place, 0x100);
                ret->changes_at = place;
                ret->shapes_bank = shape[0];
                ret->shapes = (uint16_t)shapes;
                ret->before = ret->tiles;
                break;
            }
        }
    }

    //  The things on it, in entries of their own lengths.
    uint16_t next = (uint16_t)(small16(header, 9) + 2);
    const auto take = [&](size_t bytes){
        std::vector<uint8_t> got = m_memory.rom(bank, next, bytes);
        got.resize(bytes, 0);
        next = (uint16_t)(next + bytes);
        return got;
    };
    const auto script = [&](uint16_t address, size_t bytes){
        std::vector<uint8_t> got = address >= 0x4000 && address < 0x8000 ? m_memory.rom(bank, address, bytes) : std::vector<uint8_t>();
        got.resize(bytes, 0);
        return got;
    };
    const int exits = std::min<int>(take(1)[0], 40);
    for (int c = 0; c < exits; c++){
        const std::vector<uint8_t> one = take(5);
        ret->exits.push_back(Exit{Tile{one[1], one[0]}, map_id(one[3], one[4]), one[2]});
    }
    const int scenes = std::min<int>(take(1)[0], 40);
    take((size_t)scenes * 8);
    const int signs = std::min<int>(take(1)[0], 40);
    for (int c = 0; c < signs; c++){
        const std::vector<uint8_t> one = take(5);
        //  (Hidden items are not told.)
        if (one[2] < 7){
            ret->signs.push_back(Sign{Tile{one[1], one[0]}, one[2]});
        }
    }
    const int people = std::min<int>(take(1)[0], 15);
    for (int c = 1; c <= people; c++){
        const std::vector<uint8_t> one = take(13);
        Person person;
        person.number = c;
        person.picture = one[0];
        person.at = Tile{one[2] - 4, one[1] - 4};
        person.walks = one[3] == 2 || one[3] == 4 || one[3] == 5 || one[3] == 0x24;
        person.from_hour = one[5];
        person.to_hour = one[6];
        const int event = small16(one, 11);
        person.flag = event == 0xffff ? -1 : event;
        const int role = one[7] & 0x0f;
        if (role == 1){
            person.item = script(small16(one, 9), 2)[0];
        }else if (role == 2){
            const std::vector<uint8_t> trainer = script(small16(one, 9), 4);
            person.beaten_flag = small16(trainer, 0);
            person.trainer = trainer[2];
            person.beaten = m_memory.flag(person.beaten_flag);
        }
        person.gone = m_memory.is_gone(person);
        ret->people.push_back(person);
    }
    change_blocks(*ret);
    return ret;
}

//  Only the few commands that such a script is made of. At any other one it ends:
//  what is changed so far stays.
void World::change_blocks(MapData& map){
    if (map.changes.empty()){
        return;
    }
    map.tiles = map.before;
    const uint8_t change = m_memory.edition() == Edition::CRYSTAL ? 0x7a : 0x79;
    const int across = map.width + 2 * MapData::BORDER;
    bool yes = false;
    size_t at = 0;
    for (int c = 0; c < 200 && at + 4 <= map.changes.size(); c++){
        const uint8_t command = map.changes[at];
        const uint16_t word = small16(map.changes, at + 1);
        if (command == 0x31){
            //  checkevent
            yes = m_memory.flag(word);
            at += 3;
        }else if (command == 0x03 || command == 0x08 || command == 0x09){
            //  sjump, iffalse, iftrue
            if (command == 0x03 || yes == (command == 0x09)){
                if (word < map.changes_at){
                    return;
                }
                at = (size_t)(word - map.changes_at);
            }else{
                at += 3;
            }
        }else if (command == change){
            //  changeblock: a step of the block, and its new number
            const int x = map.changes[at + 1] & ~1;
            const int y = map.changes[at + 2] & ~1;
            const uint32_t place = map.shapes + (uint32_t)map.changes[at + 3] * 4;
            const std::vector<uint8_t> tiles = place + 4 <= 0x8000 ? m_memory.rom(map.shapes_bank, (uint16_t)place, 4) : std::vector<uint8_t>();
            for (int part = 0; part < 4 && !tiles.empty(); part++){
                const Tile tile{x + part % 2, y + part / 2};
                if (map.inside(tile)){
                    map.tiles[(size_t)(tile.y + MapData::BORDER) * (size_t)across + (size_t)(tile.x + MapData::BORDER)] = tiles[(size_t)part];
                }
            }
            at += 4;
        }else{
            return;
        }
    }
}

const MapData* World::map(uint16_t number){
    if (m_live.live && m_live.number == number){
        return &m_live;
    }
    if (!knows_the_world()){
        return nullptr;
    }
    const std::map<uint16_t, std::unique_ptr<MapData>>::const_iterator found = m_maps.find(number);
    if (found != m_maps.end()){
        return found->second.get();
    }
    return m_maps.emplace(number, read_map(number)).first->second.get();
}
void World::update(){
    m_live = MapData();
    for (const std::pair<const uint16_t, std::unique_ptr<MapData>>& one : m_maps){
        if (one.second){
            change_blocks(*one.second);
            for (Person& person : one.second->people){
                person.gone = m_memory.is_gone(person);
                person.beaten = m_memory.flag(person.beaten_flag);
            }
        }
    }
    const uint16_t number = m_memory.map();
    if (const MapData* const known = map(number)){
        m_live = *known;
    }else{
        m_live.number = number;
        m_live.environment = m_memory.read8(m_memory.at().wEnvironment);
        m_live.tileset = m_memory.read8(m_memory.at().wMapTileset);
        m_live.width = m_memory.read8(m_memory.at().wMapWidth) * 2;
        m_live.height = m_memory.read8(m_memory.at().wMapHeight) * 2;
    }
    m_memory.put_live(m_live);
}
bool World::lead_where(const MapData& map, const Exit& exit, uint16_t& number, uint8_t& there) const{
    number = exit.map;
    there = exit.number;
    if (there == Exit::BACK){
        if (!map.live){
            return false;
        }
        //  An elevator, the upper floor of every Pokemon Center: the game
        //  remembers where the player came in.
        number = map_id(m_memory.read8(m_memory.at().wBackupMapGroup), m_memory.read8(m_memory.at().wBackupMapNumber));
        there = m_memory.read8((uint16_t)(m_memory.at().wBackupMapGroup - 1));
    }
    return is_map(m_memory.edition(), number);
}

bool World::can_face(const MapData& map, Tile from, Tile place, Step& step){
    //  A Snorlax takes four places: any of them will do.
    const Person* const person = map.person_at(place);
    //  From below first: that is how signs and the machines on a wall want it.
    for (const Step way : {Step::UP, Step::LEFT, Step::RIGHT, Step::DOWN}){
        const Tile one = next_tile(from, way);
        if (one == place || (person != nullptr && map.person_at(one) == person) || (next_tile(one, way) == place && is_counter(map.tile(one)))){
            step = way;
            return true;
        }
    }
    return false;
}

Route World::find(
    Tile from, bool surfing, const Abilities& abilities,
    const std::vector<Tile>& blocked, bool people_move, bool through_walls,
    const std::function<bool(const MapData&, Tile)>& is_there
){
    Route ret;
    struct Entry{
        double cost;
        uint32_t key;
        bool operator<(const Entry& other) const{ return cost > other.cost; }
    };
    std::unordered_map<uint32_t, Node> nodes;
    std::priority_queue<Entry> open;
    //  Of a map that cannot be read only its number is known.
    std::map<uint16_t, MapData> unknown;
    const auto map_of = [&](uint16_t number) -> const MapData&{
        const MapData* const known = map(number);
        if (known != nullptr && !known->tiles.empty()){
            return *known;
        }
        MapData& one = unknown[number];
        one.number = number;
        return one;
    };

    const uint32_t start = key_of(m_live.number, from);
    nodes[start];
    open.push(Entry{0, start});
    uint32_t end = 0;

    const auto add = [&](uint32_t key, const Node& node, const Hop& hop, double cost, bool walled){
        const uint32_t to = key_of(hop.map, hop.to);
        double total = node.cost + cost;
        if (!node.first && node.hop.step != hop.step){
            //  Of two ways that are as long, the one with fewer turns.
            total += 0.05;
        }
        const std::unordered_map<uint32_t, Node>::iterator found = nodes.find(to);
        if (found != nodes.end() && (found->second.done || found->second.cost <= total)){
            return;
        }
        Node& next = nodes[to];
        next.cost = total;
        next.from = key;
        next.hop = hop;
        next.first = false;
        next.walled = node.walled || walled;
        open.push(Entry{total, to});
    };

    while (!open.empty() && nodes.size() < 400000){
        const Entry entry = open.top();
        open.pop();
        Node& found = nodes[entry.key];
        if (found.done || entry.cost > found.cost){
            continue;
        }
        found.done = true;
        const Node node = found;
        const uint16_t number = (uint16_t)(entry.key / 0x10000);
        const Tile here{(int)(entry.key & 0xff), (int)(entry.key / 0x100 & 0xff)};
        const MapData& now = map_of(number);
        if (is_there(now, here)){
            ret.found = true;
            ret.clear = !node.walled;
            end = entry.key;
            break;
        }
        if (now.width == 0){
            continue;
        }

        if (const Exit* const exit = now.exit_at(here)){
            bool by_itself = false;
            Step step = Step::DOWN;
            uint16_t leads = 0;
            uint8_t there = 0;
            const bool open_now = way_through(now, here, by_itself, step);
            //  (A door that a scene opens later is a wall in the cartridge.)
            const bool lets_through = open_now || (through_walls && !now.live && now.ground(here) == Ground::WALL);
            if (lets_through && !m_stay && lead_where(now, *exit, leads, there)){
                const MapData& other = map_of(leads);
                Hop hop;
                hop.way = Way::EXIT;
                hop.step = by_itself && !node.first ? node.hop.step : step;
                hop.by_itself = by_itself;
                hop.map = leads;
                const bool known = there >= 1 && there <= other.exits.size();
                if (known){
                    hop.to = other.exits[(size_t)(there - 1)].at;
                    if (steps_out(other.tile(hop.to))){
                        hop.to = next_tile(hop.to, Step::DOWN);
                    }
                }
                if (known || other.width == 0){
                    add(entry.key, node, hop, open_now ? 3 : 60, !open_now);
                }
            }
            if (lets_through && by_itself && !node.first && node.hop.way != Way::EXIT){
                //  Nobody can walk on over it.
                continue;
            }
        }

        const uint8_t standing = now.tile(here);
        const Ground under = now.ground(here);
        const bool on_water = node.first ? surfing : under == Ground::WATER || under == Ground::WHIRLPOOL || under == Ground::WATERFALL;
        for (const Step step : STEPS){
            Tile to = next_tile(here, step);
            const MapData* target = &now;
            Hop hop;
            hop.step = step;
            if (!now.inside(to)){
                const Connection& side = now.connections[(size_t)step];
                if (!side.there || m_stay){
                    continue;
                }
                const bool upright = step == Step::UP || step == Step::DOWN;
                to = upright ? Tile{here.x + side.shift, side.edge} : Tile{side.edge, here.y + side.shift};
                target = &map_of(side.map);
                hop.way = Way::CROSS;
                if (target->width != 0 && !target->inside(to)){
                    continue;
                }
            }
            hop.map = target->number;
            hop.to = to;
            if (target->width == 0){
                add(entry.key, node, hop, 1, false);
                continue;
            }

            const uint8_t ahead = target->tile(to);
            const Ground ground = target->ground(to);
            const bool elsewhere = through_walls && !target->live;
            const bool walled_off = has_side_wall(standing, step) || has_side_wall(ahead, opposite(step));
            const Person* person = target->person_at(to);
            double cost = 1;
            bool closed = false;
            if (
                is_ledge(standing, step) && !on_water && hop.way == Way::WALK && person == nullptr &&
                (walled_off || ground == Ground::WALL || ground == Ground::WATER || ground == Ground::HEADBUTT)
            ){
                hop.way = Way::JUMP;
                hop.to = next_tile(to, step);
                cost = 2;
                person = now.person_at(hop.to);
                if (!now.inside(hop.to) || person != nullptr){
                    continue;
                }
            }else{
                closed = walled_off;
                switch (ground){
                case Ground::FLOOR:
                    break;
                case Ground::GRASS:
                    cost = 4;
                    break;
                case Ground::ICE:
                    break;
                case Ground::WATER:
                    if (!on_water){
                        cost = 20;
                        closed = closed || !abilities.surf;
                        ret.needs_surf = ret.needs_surf || !abilities.surf;
                        if (hop.way == Way::WALK){
                            hop.way = Way::SURF;
                        }
                    }
                    break;
                case Ground::TREE:
                    cost = 15;
                    closed = closed || !abilities.cut || on_water;
                    ret.needs_cut = ret.needs_cut || !abilities.cut;
                    if (hop.way == Way::WALK){
                        hop.way = Way::CUT;
                    }
                    break;
                case Ground::WHIRLPOOL:
                    cost = 15;
                    closed = closed || !abilities.whirlpool || !on_water;
                    ret.needs_whirlpool = ret.needs_whirlpool || !abilities.whirlpool;
                    if (hop.way == Way::WALK){
                        hop.way = Way::WHIRLPOOL;
                    }
                    break;
                case Ground::WATERFALL:
                    if (step == Step::UP && hop.way == Way::WALK){
                        cost = 15;
                        closed = closed || !abilities.waterfall || !on_water;
                        ret.needs_waterfall = ret.needs_waterfall || !abilities.waterfall;
                        hop.way = Way::WATERFALL;
                        while (target->inside(hop.to) && target->ground(hop.to) == Ground::WATERFALL){
                            hop.to = next_tile(hop.to, step);
                        }
                    }else{
                        closed = closed || step != Step::DOWN || !on_water;
                    }
                    break;
                default:
                    closed = true;
                    break;
                }
            }
            if (person != nullptr){
                if (person->picture == Pictures::ROCK && abilities.rock_smash && hop.way == Way::WALK && !on_water){
                    hop.way = Way::SMASH;
                    cost = 10;
                }else{
                    closed = closed || !person->walks || (target->live && !people_move);
                }
            }
            if (target->live && std::find(blocked.begin(), blocked.end(), hop.to) != blocked.end()){
                continue;
            }
            if (closed){
                if (!elsewhere){
                    continue;
                }
                cost = 60;
            }
            if (hop.way == Way::WALK && !closed){
                const Tile carried = target->carried_to(to, step);
                Step own = step;
                if (!(carried == to) || is_ice(ahead) || is_ice(standing) || carries(ahead, own)){
                    hop.way = Way::SLIDE;
                    hop.to = carried;
                    cost = 2 + std::abs(carried.x - to.x) + std::abs(carried.y - to.y);
                }
            }
            add(entry.key, node, hop, cost, closed);
        }
    }

    if (ret.found){
        for (uint32_t key = end; key != start; key = nodes[key].from){
            ret.hops.push_back(nodes[key].hop);
        }
        std::reverse(ret.hops.begin(), ret.hops.end());
    }
    return ret;
}


//
//  In words
//

std::string step_word(Step step){
    switch (step){
    case Step::UP: return "up";
    case Step::DOWN: return "down";
    case Step::LEFT: return "left";
    default: return "right";
    }
}
std::string person_label(const Person& person){
    if (person.item != 0){
        return "item ball " + item_name(person.item);
    }
    const std::string number = "person " + to_string(person.number) + ")";
    if (person.trainer != 0){
        return trainer_name(person.trainer) + (person.beaten ? " (trainer, beaten, " : " (trainer, ") + number;
    }
    return person_name(person.picture) + " (" + number;
}
std::string what_is_at(const MapData& map, Tile place){
    if (const Person* const person = map.person_at(place)){
        return person_label(*person);
    }
    for (const Sign& sign : map.signs){
        if (sign.at == place){
            return "a sign";
        }
    }
    if (map.exit_at(place) != nullptr){
        return "an exit";
    }
    const uint8_t tile = map.tile(place);
    const std::string thing = thing_name(tile);
    if (!thing.empty()){
        return thing;
    }
    if (!map.inside(place)){
        return "the edge of the map";
    }
    switch (map.ground(place)){
    case Ground::FLOOR:
        for (const Step step : STEPS){
            if (is_ledge(tile, step)){
                return "a ledge (a jump " + step_word(step) + ")";
            }
        }
        return "nothing";
    case Ground::GRASS: return "tall grass";
    case Ground::WATER: return "water";
    case Ground::ICE: return "ice";
    case Ground::TREE: return "a tree that CUT takes away";
    case Ground::HEADBUTT: return "a tree for HEADBUTT";
    case Ground::WHIRLPOOL: return "a whirlpool";
    case Ground::WATERFALL: return "a waterfall";
    default: return "a wall";
    }
}

std::string draw_map(const MapData& map, Tile player, bool around){
    int left = 0;
    int top = 0;
    int right = map.width - 1;
    int bottom = map.height - 1;
    if (around){
        left = std::max(left, player.x - 10);
        right = std::min(right, player.x + 10);
        top = std::max(top, player.y - 8);
        bottom = std::min(bottom, player.y + 8);
    }
    std::string ret = "x " + to_string(left) + " to " + to_string(right) + ", y " + to_string(top) + " to " + to_string(bottom) + " (up is north):\n";
    std::string used;
    for (int y = top; y <= bottom; y++){
        const std::string row = to_string(y);
        ret += std::string(row.size() < 3 ? 3 - row.size() : 0, ' ') + row + " ";
        for (int x = left; x <= right; x++){
            const Tile place{x, y};
            const uint8_t tile = map.tile(place);
            char letter = '#';
            if (place == player){
                letter = '@';
            }else if (const Person* const person = map.person_at(place)){
                letter =
                    person->item != 0 ? 'i' :
                    person->picture == Pictures::BOULDER ? 'B' :
                    person->picture == Pictures::ROCK ? 'R' :
                    person->trainer != 0 && !person->beaten ? 'T' : 'P';
            }else if (map.exit_at(place) != nullptr){
                letter = 'E';
            }else if (std::any_of(map.signs.begin(), map.signs.end(), [&](const Sign& sign){ return sign.at == place; })){
                letter = 'S';
            }else{
                switch (map.ground(place)){
                case Ground::UNKNOWN: letter = '?'; break;
                case Ground::FLOOR:
                    letter = '.';
                    for (const Step step : STEPS){
                        if (is_ledge(tile, step)){
                            letter = step == Step::LEFT ? '<' : step == Step::RIGHT ? '>' : step == Step::UP ? '^' : 'v';
                        }
                    }
                    break;
                case Ground::GRASS: letter = '"'; break;
                case Ground::WATER: letter = '~'; break;
                case Ground::ICE: letter = '-'; break;
                case Ground::TREE: letter = 'C'; break;
                case Ground::HEADBUTT: letter = 'H'; break;
                case Ground::WHIRLPOOL: letter = 'O'; break;
                case Ground::WATERFALL: letter = 'W'; break;
                case Ground::WALL:
                    letter = is_counter(tile) ? '=' : tile == 0x93 ? 'c' : '#';
                    break;
                }
            }
            if (used.find(letter) == std::string::npos){
                used += letter;
            }
            ret += letter;
        }
        ret += "\n";
    }
    const std::pair<char, const char*> meanings[] = {
        {'@', "the player"}, {'.', "floor"}, {'#', "wall"}, {'"', "tall grass"}, {'~', "water"}, {'-', "ice"},
        {'C', "tree for CUT"}, {'H', "tree for HEADBUTT"}, {'O', "whirlpool"}, {'W', "waterfall"},
        {'v', "ledge, a jump down"}, {'<', "ledge, a jump left"}, {'>', "ledge, a jump right"}, {'^', "ledge, a jump up"},
        {'=', "counter (talk across it)"}, {'c', "PC"}, {'E', "exit"}, {'S', "sign"}, {'P', "person"}, {'T', "trainer, not beaten"},
        {'i', "item"}, {'B', "boulder"}, {'R', "rock to smash"}, {'?', "not known"},
    };
    std::string legend;
    for (const std::pair<char, const char*>& meaning : meanings){
        if (used.find(meaning.first) != std::string::npos){
            legend += (legend.empty() ? "" : ", ") + std::string(1, meaning.first) + " " + meaning.second;
        }
    }
    return ret + legend + ".";
}


//
//  The expert
//

namespace{

std::string place_words(Tile place){
    return "(" + to_string(place.x) + ", " + to_string(place.y) + ")";
}
std::string short_member(const Member& member){
    if (member.egg){
        return "an EGG";
    }
    std::string ret = member.species_name + " L" + to_string(member.level) + " " + to_string(member.hp) + "/" + to_string(member.max_hp);
    const std::string status = status_word(member.status);
    return ret + (member.hp == 0 ? " fainted" : status.empty() ? "" : " " + status);
}
std::string type_words(const Member& member){
    using namespace BattleBrain;
    const Species species = species_by_number(Generation::GOLD_SILVER_CRYSTAL, member.dex);
    std::string ret = type_name(species.first);
    if (species.second != Type::NONE && species.second != species.first){
        ret += "/" + std::string(type_name(species.second));
    }
    return ret;
}
std::string weekday_name(int day){
    static const char* const NAMES[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    return NAMES[day % 7];
}


class GoldSilverCrystalExpert : public GameExpert{
public:
    GoldSilverCrystalExpert(GameBus& bus, Edition edition)
        : m_memory(bus, edition)
        , m_world(m_memory)
    {}

    virtual std::string name() const override;
    virtual std::string instructions() const override;
    virtual std::vector<PlayTool> tools() const override;
    virtual std::string sees() override;
    virtual std::string advice() override;
    virtual PlayResult run(const PlayCall& call, PlayConsole& console) override;
    virtual void player_played() override{}

private:
    Memory m_memory;
    World m_world;

    //  What was told the last time, for what changed since.
    struct Told{
        bool there = false;
        uint16_t badges = 0;
        int money = 0;
        std::vector<Stack> bag;
        std::vector<Member> team;
        size_t step = 0;
        int daytime = -1;
    };
    Told m_told;

    std::string time_words();
    //  "ITEMS (20 places)", if that pocket is full.
    std::string full_pocket();
    std::string changes();
    std::string next_step(bool with_hint);
    std::string describe_map(bool whole);
    std::string info(const std::string& what);
    std::string team_words();
    std::string bag_words();
    std::string progress_words();
};

std::string GoldSilverCrystalExpert::name() const{
    const char* const edition =
        m_memory.edition() == Edition::GOLD ? "Gold" :
        m_memory.edition() == Edition::SILVER ? "Silver" : "Crystal";
    return std::string("Pokemon ") + edition + " (from its memory)";
}

std::string GoldSilverCrystalExpert::instructions() const{
    std::string ret =
        "The program reads this game's memory: after each action it says where the player is, what is in front, the text on "
        "the screen and the menu with its cursor. Trust that more than the picture. Places are (x, y) on the map: x grows to the "
        "right, y grows down. Use the game's tools (walk_to, talk, choose, battle, heal, ...) instead of single presses: they check "
        "every step in the memory, and walk_to finds the way over many maps, through caves, over ice, ledges and warp panels.\n"
        "The goal: the eight badges of Johto, the Elite Four, then by ship to Kanto, its eight badges, and Red on Mt. Silver. game_info "
        "with \"progress\" says the next step of the story; the program ticks a step off by itself.\n"
        "What goes wrong most often:\n"
        "- Go to a person, sign or thing with talk {\"to\": ...}; it walks there. Read what is said: people give items and open the way.\n"
        "- The Pokegear rings on the way. Such a call is read and the walk goes on; what was said is in the result. Mom and Professor Elm "
        "tell the next step that way.\n"
        "- HMs need a Pokemon that knows them and a badge: FLASH Zephyr, CUT Hive, STRENGTH Plain, SURF Fog, FLY Storm, WHIRLPOOL Glacier, "
        "WATERFALL Rising. walk_to uses CUT, SURF, WHIRLPOOL, WATERFALL and ROCK SMASH by itself, field_move the others. An HM move is never "
        "forgotten again (only at the Move Deleter in Blackthorn City): teach it to one that is not needed for fights.\n"
        "- The bag has four pockets: 20 kinds of items, 12 kinds of balls, 25 key items, TMs and HMs. Only the first two get full: "
        "clean_bag or sell.\n"
        "- A Pokemon can hold one item (item with give and take): a BERRY or a GOLD BERRY is eaten when the HP get low, LEFTOVERS "
        "heal each turn, EXP.SHARE shares. Take the item off before a Pokemon goes to the PC for good.\n"
        "- Special is two stats here, Attack and Defense. New types: Dark (no damage from Psychic; Fighting and Bug are strong against it) and Steel "
        "(Fire, Fighting and Ground are strong against it). Ghost and Dark are strong against Psychic.\n"
        "- It has a clock: morning from 4, day from 10, night from 18 hours. Other Pokemon come at night, some people are there only on one "
        "weekday or at one time of the day.\n"
        "- The first Pokemon of the team fights first: choose [\"START\", \"POKeMON\", \"name\", \"SWITCH\", \"other name\"] changes the order. "
        "Save now and then: choose [\"START\", \"SAVE\", \"YES\"].\n"
        "- Heal in every Pokemon Center you pass: the player comes back there when all have fainted, with half of the money.\n"
        "- A full box of the PC (20) catches nothing more until another box is chosen there (BILL's PC, CHANGE BOX). In its lists of "
        "Pokemon the program does not see the cursor: look at the picture there.\n"
        "- An egg needs a place in the team and hatches by walking.\n"
        "- Apricorns from trees go to Kurt in Azalea Town: he makes a special ball of one until the next day.\n"
        "- The Bug Catching Contest (National Park; Tuesday, Thursday, Saturday) takes one Pokemon and 20 PARK BALLs for 20 minutes, and the "
        "Game Corner only costs time: neither is needed.\n"
        "- When Mom asks whether she shall save money: she buys useless things of it; NO keeps it.\n"
        "- Boulders: field_move \"strength\" with the place of a boulder and where it has to go works the pushes out. A boulder that "
        "is stuck is back after leaving and coming back.\n";
    if (m_memory.edition() == Edition::CRYSTAL){
        ret +=
            "- Crystal: the player can be a girl. Suicune is seen on the way several times and waits in the Tin Tower 1F once the Radio Tower is free "
            "and the three beasts were met. The odd egg of the Day Care couple hatches a baby Pokemon.\n";
    }
    return ret;
}

std::vector<PlayTool> GoldSilverCrystalExpert::tools() const{
    const std::string nothing = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}";
    const auto object = [](const std::string& properties, const std::string& required){
        return
            "{\"type\":\"object\",\"properties\":{" + properties + "}," +
            (required.empty() ? "" : "\"required\":[" + required + "],") +
            "\"additionalProperties\":false}";
    };
    const auto words = [](const std::string& key, const std::string& description){
        return "\"" + key + "\":{\"type\":\"string\",\"description\":\"" + description + "\"}";
    };
    const auto number = [](const std::string& key, const std::string& description){
        return "\"" + key + "\":{\"type\":\"integer\",\"description\":\"" + description + "\"}";
    };
    const std::string wild =
        "\"wild\":{\"type\":\"string\",\"enum\":[\"stop\",\"fight\",\"run\"],\"description\":\"What to do when a wild Pokemon comes: stop (default), "
        "or fight or run from it and walk on.\"}";

    std::vector<PlayTool> ret;
    ret.push_back(PlayTool{
        "walk_to",
        "Pokemon: walks to a place by the shortest way that is open, around walls and people and over other maps, and uses exits, ledges, CUT, "
        "SURF, WHIRLPOOL and WATERFALL on the way when the team can. Give \\\"to\\\" (a map such as \\\"Violet City\\\" or \\\"Pokemon Center\\\", a person, "
        "sign or item of this map, \\\"outside\\\", or north, south, west, east for the next map that way) or x and y on this map. It stops "
        "when something happens, and after about a minute: call it again to go on.",
        object(words("to", "Where to, by name.") + "," + number("x", "On this map.") + "," + number("y", "On this map.") + "," + wild, ""),
        false
    });
    ret.push_back(PlayTool{
        "talk",
        "Pokemon: walks up to a person, sign or thing (to, or x and y; without them: what is in front), presses A and reads the text to "
        "its end or to a question. Item balls are picked up this way. If a text is open already, it is read on.",
        object(words("to", "\\\"the nurse\\\", \\\"person 3\\\", \\\"sign 1\\\", \\\"item ball POTION\\\", \\\"PC\\\".") + "," + number("x", "Of the thing, on this map.") + "," + number("y", "Of the thing.") + "," + wild, ""),
        false
    });
    ret.push_back(PlayTool{
        "choose",
        "Pokemon: chooses in menus by their words, one after the other, for example [\\\"YES\\\"], [\\\"START\\\", \\\"SAVE\\\", \\\"YES\\\"] or, at a PC, "
        "[\\\"BILL's PC\\\", \\\"WITHDRAW PKMN\\\"]. START opens the start menu, BACK is the button B, CLOSE closes all menus; a number answers "
        "\\\"how many\\\"; ITEMS, BALLS, KEY ITEMS and TM/HM turn to that pocket of the bag. Texts in between are read. At the title screen: [\\\"START\\\", \\\"NEW GAME\\\"].",
        object("\"entries\":{\"type\":\"array\",\"items\":{\"type\":\"string\"},\"description\":\"The words, in order.\"}", "\"entries\""),
        false
    });
    ret.push_back(PlayTool{
        "battle",
        "Pokemon: fights the battle that runs. win: the program picks the best move each turn, switches when the one in front faints, and "
        "stops when it is over, when the HP get low, or at a question (a new move). run: flees from a wild Pokemon. catch: weakens "
        "it and throws balls (in the Bug Catching Contest PARK BALLs). move, switch, item: one turn of your own choice.",
        object(
            "\"what\":{\"type\":\"string\",\"enum\":[\"win\",\"run\",\"catch\",\"move\",\"switch\",\"item\"]}," +
            words("name", "For move, switch and item: which one. For catch: the ball (default: a fitting one).") + "," +
            words("on", "For item: the Pokemon to use it on.") + "," +
            number("stop_below", "Stop when the HP of the one that fights fall below this percentage (default 25, 0: never)."), "\"what\""
        ),
        false
    });
    ret.push_back(PlayTool{
        "item",
        "Pokemon: uses, teaches (TM, HM), tosses or gives an item from the bag, outside of battles; give: \\\"on\\\" holds it from then on; take: takes "
        "what \\\"on\\\" holds back into the bag. A bicycle, repel or fishing rod needs no \\\"on\\\". When a fifth move is learned, "
        "\\\"forget\\\" names the move that goes; without it the program asks.",
        object(
            "\"what\":{\"type\":\"string\",\"enum\":[\"use\",\"teach\",\"toss\",\"give\",\"take\"]}," + words("item", "Its name: \\\"POTION\\\", \\\"HM01\\\". (Not for take.)") + "," +
            words("on", "The Pokemon.") + "," + words("forget", "The move that is forgotten for the new one.") + "," + number("count", "For toss (default 1)."),
            "\"what\""
        ),
        false
    });
    ret.push_back(PlayTool{
        "shop",
        "Pokemon: buys or sells at a clerk. Go into the mart first; the program walks to the counter. In a department store say which clerk "
        "with \\\"at\\\" (person 2).",
        object(
            "\"what\":{\"type\":\"string\",\"enum\":[\"buy\",\"sell\"]}," + words("item", "Its name.") + "," + number("count", "How many (default 1).") + "," +
            words("at", "The clerk, if there are more."), "\"what\",\"item\""
        ),
        false
    });
    ret.push_back(PlayTool{
        "heal",
        "Pokemon: walks to the nearest Pokemon Center and has the team healed. Call it again if it stops on the way.",
        object(wild, ""),
        false
    });
    ret.push_back(PlayTool{
        "field_move",
        "Pokemon: uses a move outside of battles: cut, surf, whirlpool, waterfall, headbutt, rock_smash (at what is in front), flash, dig, teleport, "
        "sweet_scent, fly (with \\\"to\\\", a town that was visited) or strength. strength with x and y of a boulder and to_x and to_y pushes it "
        "there; with a direction it pushes the boulder in front that way once; alone it only switches it on. radio tunes the Pokegear "
        "(\\\"to\\\": poke flute, pokemon music, lucky channel, ... or a number such as 20.0) and leaves it playing.",
        object(
            "\"move\":{\"type\":\"string\",\"enum\":[\"cut\",\"surf\",\"whirlpool\",\"waterfall\",\"headbutt\",\"rock_smash\",\"flash\",\"strength\",\"fly\",\"dig\",\"teleport\",\"sweet_scent\",\"radio\"]}," +
            words("to", "For fly: the town. For radio: the station.") + "," +
            words("direction", "For strength: up, down, left or right.") + "," + number("x", "Of the boulder.") + "," + number("y", "Of the boulder.") + "," +
            number("to_x", "Where it has to be.") + "," + number("to_y", "Where it has to be."), "\"move\""
        ),
        false
    });
    ret.push_back(PlayTool{
        "elevator",
        "Pokemon: in an elevator, chooses a floor (\\\"5F\\\", \\\"B1F\\\") and gets out there.",
        object(words("floor", "The floor."), "\"floor\""),
        false
    });
    ret.push_back(PlayTool{
        "clean_bag",
        "Pokemon: makes room in the pocket for items of the bag (20 places): tosses the items that are named, or, without names, the two stacks "
        "that are worth least. Never key items, HMs or balls.",
        object("\"items\":{\"type\":\"array\",\"items\":{\"type\":\"string\"},\"description\":\"What to toss.\"}", ""),
        false
    });
    ret.push_back(PlayTool{
        "type_name",
        "Pokemon: writes a name (up to 7 letters for a person, 10 for a Pokemon) on the screen with the letters, and confirms it.",
        object(words("name", "The name."), "\"name\""),
        false
    });
    ret.push_back(PlayTool{
        "map",
        "Pokemon: the map in letters around the player (whole: all of it), with its exits and where they lead, people, items and signs. "
        "Nothing is pressed.",
        object("\"whole\":{\"type\":\"boolean\"}", ""),
        true
    });
    ret.push_back(PlayTool{
        "game_info",
        "Pokemon: the team with its moves, the bag, or the progress and what to do next, from the memory. Nothing is pressed.",
        object("\"what\":{\"type\":\"string\",\"enum\":[\"team\",\"bag\",\"progress\",\"all\"]}", ""),
        true
    });
    //  (Written with \" for the JSON; the descriptions themselves are plain.)
    for (PlayTool& tool : ret){
        std::string plain;
        for (size_t c = 0; c < tool.description.size(); c++){
            if (tool.description[c] == '\\' && c + 1 < tool.description.size() && tool.description[c + 1] == '"'){
                continue;
            }
            plain += tool.description[c];
        }
        tool.description = plain;
    }
    return ret;
}

std::string GoldSilverCrystalExpert::time_words(){
    const Memory::Daytime time = m_memory.daytime();
    const int minute = m_memory.minute();
    return
        weekday_name(m_memory.weekday()) + " " + to_string(m_memory.hour()) + (minute < 10 ? ":0" : ":") + to_string(minute) + ", " +
        (time == Memory::Daytime::MORNING ? "morning" : time == Memory::Daytime::DAY ? "day" : "night");
}
std::string GoldSilverCrystalExpert::full_pocket(){
    return
        m_memory.bag(Pocket::ITEMS).size() >= ITEM_PLACES ? "The pocket for items is full (20 places): clean_bag makes room." :
        m_memory.bag(Pocket::BALLS).size() >= BALL_PLACES ? "The pocket for balls is full (12 places): sell a kind." : "";
}

std::string GoldSilverCrystalExpert::next_step(bool with_hint){
    const std::vector<StoryStep>& steps = GoldSilverCrystal::story();
    const size_t at = story_step(m_memory.story());
    if (at >= steps.size()){
        return "Red is beaten: the story is over.";
    }
    const StoryStep& step = steps[at];
    const bool other = m_memory.edition() == Edition::CRYSTAL && step.hint_crystal != nullptr;
    return std::string("Next: ") + step.title + "." + (with_hint ? " " + std::string(other ? step.hint_crystal : step.hint) : "");
}

std::string GoldSilverCrystalExpert::changes(){
    Told now;
    now.there = true;
    now.badges = m_memory.badges();
    now.money = m_memory.money();
    now.bag = m_memory.bag();
    now.team = m_memory.team();
    now.step = story_step(m_memory.story());
    now.daytime = (int)m_memory.daytime();
    const Told before = std::move(m_told);
    m_told = now;
    const std::string full = full_pocket();
    if (!before.there){
        return next_step(true) + (full.empty() ? "" : " " + full);
    }

    std::vector<std::string> parts;
    for (int c = 0; c < BADGES; c++){
        if ((now.badges >> c & 1) != 0 && (before.badges >> c & 1) == 0){
            parts.push_back("the " + badge_name(c) + " Badge");
        }
    }
    const auto count = [](const std::vector<Stack>& bag, uint8_t item){
        int all = 0;
        for (const Stack& stack : bag){
            all += stack.item == item ? stack.count : 0;
        }
        return all;
    };
    std::vector<uint8_t> items;
    const std::vector<Stack>* const bags[2] = {&before.bag, &now.bag};
    for (const std::vector<Stack>* const bag : bags){
        for (const Stack& stack : *bag){
            if (std::find(items.begin(), items.end(), stack.item) == items.end()){
                items.push_back(stack.item);
            }
        }
    }
    for (const uint8_t item : items){
        const int more = count(now.bag, item) - count(before.bag, item);
        if (more != 0){
            parts.push_back((more > 0 ? "+" : "") + to_string(more) + " " + item_name(item));
        }
    }
    if (now.money != before.money){
        parts.push_back("money $" + to_string(now.money));
    }
    for (size_t c = 0; c < now.team.size(); c++){
        if (c >= before.team.size()){
            parts.push_back((now.team[c].egg ? std::string("an EGG") : now.team[c].species_name) + " joined the team");
            continue;
        }
        const Member& is = now.team[c];
        const Member& was = before.team[c];
        if (was.egg && !is.egg && is.dex == was.dex){
            parts.push_back("the EGG hatched: " + is.species_name);
        }else if (is.dex == was.dex && is.level > was.level){
            parts.push_back(is.species_name + " is level " + to_string(is.level));
        }else if (is.dex != was.dex && now.team.size() == before.team.size() && is.nickname != was.nickname){
            parts.push_back(was.species_name + " is now " + is.species_name);
        }
    }
    std::string ret;
    for (const std::string& part : parts){
        ret += (ret.empty() ? "New: " : ", ") + part;
    }
    ret += ret.empty() ? "" : ".";
    if (!full.empty() && now.bag.size() > before.bag.size()){
        ret += std::string(ret.empty() ? "" : " ") + full;
    }
    if (now.daytime != before.daytime){
        ret += std::string(ret.empty() ? "" : " ") + "It is " + time_words() + " now.";
    }
    if (now.step != before.step){
        ret += std::string(ret.empty() ? "" : " ") + next_step(true);
    }
    return ret;
}

std::string GoldSilverCrystalExpert::sees(){
    m_memory.fresh();
    const Screen screen = m_memory.screen();
    const Menu menu = m_memory.menu();
    std::string text;
    if (screen.has_text_box()){
        const std::array<std::string, 2> lines = screen.box_lines();
        text = lines[0] + (lines[0].empty() || lines[1].empty() ? "" : " ") + lines[1];
    }
    std::string words;
    if (!text.empty()){
        words += "Text: \"" + text + "\"";
    }
    if (menu.kind != Menu::Kind::NONE){
        words += std::string(words.empty() ? "" : "\n") + "Menu: " + menu.in_words() + ".";
    }

    if (!m_memory.in_game()){
        return "The title screen or the introduction." + (words.empty() ? words : "\n" + words);
    }
    if (m_memory.battle() != 0){
        const Member foe = m_memory.foe();
        const Member own = m_memory.own_fighter();
        std::string ret = m_memory.battle() == 2 ? "Battle with a trainer (" + trainer_name(m_memory.read8(m_memory.at().wOtherTrainerClass)) + ")" : "Battle with a wild Pokemon";
        if (foe.dex != 0 && foe.max_hp > 0){
            ret += ": " + short_member(foe) + " (" + type_words(foe) + ")";
        }
        if (own.dex != 0 && own.max_hp > 0){
            ret += "; yours: " + short_member(own) + ".";
        }
        if (m_memory.contest_battle()){
            ret += " PARK BALLs: " + to_string(m_memory.read8(m_memory.at().wParkBallsRemaining)) + ".";
        }
        return ret + (words.empty() ? "" : "\n" + words);
    }

    m_world.update();
    const MapData& map = m_world.live();
    const Tile player = m_memory.player();
    const Step facing = m_memory.facing();
    std::string ret = map_name(m_memory.edition(), map.number) + " " + place_words(player) + ", facing " + step_word(facing);
    std::string front = what_is_at(map, next_tile(player, facing));
    if (front == "a counter"){
        const Person* const person = map.person_at(next_tile(next_tile(player, facing), facing));
        front = person == nullptr ? front : person_label(*person) + " behind a counter";
    }
    ret += ", in front: " + front + ".";
    if (m_memory.surfing()){
        ret += " Surfing.";
    }else if (m_memory.biking()){
        ret += " On the bicycle.";
    }
    if ((m_memory.read8(m_memory.at().wStatusFlags2) & 0x04) != 0){
        ret += " The Bug Catching Contest runs: " + to_string(m_memory.read8(m_memory.at().wParkBallsRemaining)) + " PARK BALLs left.";
    }
    std::string team;
    for (const Member& member : m_memory.team()){
        team += (team.empty() ? " Team: " : ", ") + short_member(member);
    }
    ret += team + (team.empty() ? "" : ".");
    if (!words.empty()){
        ret += "\n" + words;
    }
    const std::string news = changes();
    return ret + (news.empty() ? "" : "\n" + news);
}

std::string GoldSilverCrystalExpert::advice(){
    m_memory.fresh();
    if (!m_memory.in_game()){
        return "Start with choose [\"START\", \"CONTINUE\"], or \"NEW GAME\" if there is no saved game.";
    }
    std::string ret = next_step(true);
    int hp = 0;
    int max_hp = 0;
    for (const Member& member : m_memory.team()){
        hp += member.egg ? 0 : member.hp;
        max_hp += member.egg ? 0 : member.max_hp;
    }
    if (max_hp > 0 && hp * 2 < max_hp){
        ret += " The team is weak: heal first.";
    }
    const std::string full = full_pocket();
    return ret + (full.empty() ? "" : " " + full);
}

std::string GoldSilverCrystalExpert::describe_map(bool whole){
    m_world.update();
    const MapData& map = m_world.live();
    const Edition edition = m_memory.edition();
    const Tile player = m_memory.player();
    std::string ret = map_name(edition, map.number) + ", the player at " + place_words(player) + ".\n";
    if (map.tiles.empty()){
        ret += "(This emulator does not give the program the cartridge: the ground is not known, and walk_to finds no ways. Update the AIPlaysAll script in mGBA, or use the emulator that is built in.)";
    }else{
        ret += draw_map(map, player, !whole);
    }
    //  Exits, those to the same map together.
    std::vector<std::pair<std::string, std::string>> exits;
    for (const Exit& exit : map.exits){
        uint16_t leads = exit.map;
        if (exit.number == Exit::BACK){
            leads = map_id(m_memory.read8(m_memory.at().wBackupMapGroup), m_memory.read8(m_memory.at().wBackupMapNumber));
        }
        std::string to = map_name(edition, leads);
        to = to.empty() ? "?" : to;
        std::vector<std::pair<std::string, std::string>>::iterator found = std::find_if(
            exits.begin(), exits.end(), [&](const std::pair<std::string, std::string>& one){ return one.first == to; }
        );
        if (found == exits.end()){
            exits.emplace_back(to, place_words(exit.at));
        }else{
            found->second += " " + place_words(exit.at);
        }
    }
    if (!exits.empty()){
        ret += "\nExits:";
        for (const std::pair<std::string, std::string>& one : exits){
            ret += " " + one.second + " to " + one.first + ";";
        }
        ret.back() = '.';
    }
    const char* const sides[4] = {"north", "south", "west", "east"};
    std::string beside;
    for (size_t c = 0; c < 4; c++){
        if (map.connections[c].there){
            beside += (beside.empty() ? "\nNext to it: " : ", ") + std::string(sides[c]) + " " + map_name(edition, map.connections[c].map);
        }
    }
    ret += beside + (beside.empty() ? "" : ".");
    std::string people;
    for (const Person& person : map.people){
        if (!person.gone){
            people += (people.empty() ? "\nHere: " : ", ") + person_label(person) + " " + place_words(person.at) + (person.walks ? " walking" : "");
        }
    }
    ret += people + (people.empty() ? "" : ".");
    for (size_t c = 0; c < map.signs.size(); c++){
        ret += (c == 0 ? "\nSigns: " : ", ") + to_string(c + 1) + " " + place_words(map.signs[c].at);
    }
    return ret + (map.signs.empty() ? "" : ".");
}

std::string GoldSilverCrystalExpert::team_words(){
    std::string ret = "Team:";
    const std::vector<Member> team = m_memory.team();
    for (size_t c = 0; c < team.size(); c++){
        const Member& member = team[c];
        if (member.egg){
            ret += "\n" + to_string(c + 1) + ". an EGG (about " + to_string(member.happiness * 256) + " steps to go).";
            continue;
        }
        ret += "\n" + to_string(c + 1) + ". " + member.name() +
            (member.gender == Member::Gender::MALE ? " (male)" : member.gender == Member::Gender::FEMALE ? " (female)" : "") +
            " L" + to_string(member.level) + " (" + type_words(member) + ") HP " + to_string(member.hp) + "/" + to_string(member.max_hp);
        const std::string status = status_word(member.status);
        ret += status.empty() ? "" : " " + status;
        ret += member.held == 0 ? "" : ", holds " + item_name(member.held);
        ret += ", Attack " + to_string(member.attack) + ", Defense " + to_string(member.defense) + ", Speed " + to_string(member.speed) +
            ", Sp. Attack " + to_string(member.sp_attack) + ", Sp. Defense " + to_string(member.sp_defense) + ". Moves:";
        for (size_t m = 0; m < member.moves.size(); m++){
            const BattleBrain::Move move = BattleBrain::move_by_number(BattleBrain::Generation::GOLD_SILVER_CRYSTAL, member.moves[m].number);
            ret += (m == 0 ? " " : ", ") + move.name + " (" + BattleBrain::type_name(move.type) +
                (move.power > 0 ? " " + to_string(move.power) : std::string()) + ", PP " + to_string(member.moves[m].pp) + ")";
        }
        ret += ".";
    }
    if (team.empty()){
        ret += " no Pokemon yet.";
    }
    const int boxed = m_memory.boxed();
    ret += "\n";
    if (boxed >= 0){
        ret += "In the PC's box " + to_string((m_memory.read8(m_memory.at().wCurBox) & 0x0f) + 1) + ": " + to_string(boxed) + " of 20. ";
    }
    return ret + "Species caught: " + to_string(m_memory.species_owned()) + ".";
}
std::string GoldSilverCrystalExpert::bag_words(){
    std::string ret = "Bag:";
    for (const Pocket pocket : {Pocket::ITEMS, Pocket::BALLS, Pocket::KEY_ITEMS, Pocket::MACHINES}){
        const std::vector<Stack> part = m_memory.bag(pocket);
        ret += std::string("\n- ") + pocket_name(pocket);
        ret += pocket == Pocket::ITEMS ? " (" + to_string(part.size()) + " of 20 places)" : pocket == Pocket::BALLS ? " (" + to_string(part.size()) + " of 12 places)" : "";
        ret += part.empty() ? ": none." : ":";
        for (size_t c = 0; c < part.size(); c++){
            const std::string item = item_name(part[c].item);
            ret += (c == 0 ? " " : ", ") + (item.empty() ? std::string("?") : item) + (pocket == Pocket::KEY_ITEMS || part[c].count == 1 ? "" : " x" + to_string(part[c].count));
        }
        ret += part.empty() ? "" : ".";
    }
    ret += "\nMoney: $" + to_string(m_memory.money()) + ".";
    const int coins = m_memory.coins();
    return ret + (coins > 0 ? " Coins: " + to_string(coins) + "." : "");
}
std::string GoldSilverCrystalExpert::progress_words(){
    const std::vector<StoryStep>& steps = GoldSilverCrystal::story();
    const StoryState state = m_memory.story();
    const size_t at = story_step(state);
    std::string badges;
    for (int c = 0; c < BADGES; c++){
        if (state.badge(c)){
            badges += (badges.empty() ? "" : ", ") + badge_name(c);
        }
    }
    std::string ret = "Badges: " + (badges.empty() ? std::string("none") : badges) + ". It is " + time_words() + ".\n";
    ret += "Step " + to_string(std::min(at + 1, steps.size())) + " of " + to_string(steps.size()) + ". " + next_step(true);
    std::string later;
    for (size_t c = at + 1, told = 0; c < steps.size() && told < 3; c++){
        if (!steps[c].done(state)){
            later += (later.empty() ? "\nAfter that: " : "; ") + std::string(steps[c].title);
            told++;
        }
    }
    return ret + later + (later.empty() ? "" : ".");
}
std::string GoldSilverCrystalExpert::info(const std::string& what){
    if (!m_memory.in_game()){
        return "No game is on yet.";
    }
    if (what == "team"){
        return team_words();
    }
    if (what == "bag"){
        return bag_words();
    }
    if (what == "progress"){
        return progress_words();
    }
    return progress_words() + "\n" + team_words() + "\n" + bag_words();
}

PlayResult GoldSilverCrystalExpert::run(const PlayCall& call, PlayConsole& console){
    const ToolInput input(call);
    m_memory.fresh();
    if (call.name == "game_info"){
        return tool_result(info(input.word("what")));
    }
    if (call.name == "map"){
        return m_memory.in_game() ? tool_result(describe_map(input.yes("whole", false))) : tool_error("No game is on yet.");
    }

    using Tool = PlayResult (Routines::*)(const ToolInput& input);
    const std::pair<const char*, Tool> routines[] = {
        {"walk_to", &Routines::walk_to},
        {"talk", &Routines::talk},
        {"choose", &Routines::choose},
        {"battle", &Routines::battle},
        {"item", &Routines::item},
        {"shop", &Routines::shop},
        {"heal", &Routines::heal},
        {"field_move", &Routines::field_move},
        {"elevator", &Routines::elevator},
        {"clean_bag", &Routines::clean_bag},
        {"type_name", &Routines::type_name},
    };
    for (const std::pair<const char*, Tool>& one : routines){
        if (call.name == one.first){
            Routines work(m_memory, m_world, console);
            return (work.*one.second)(input);
        }
    }
    return tool_error("There is no tool \"" + call.name + "\".");
}

}


}


bool GoldSilverCrystal::find_edition(GameBus& bus, const CartridgeHeader& header, Edition& edition){
    //  (The last letter of the code is the country: the French, German, Italian
    //  and Spanish editions have other addresses.)
    if (!header.game_boy){
        return false;
    }else if (header.code == "AAUE"){
        edition = Edition::GOLD;
    }else if (header.code == "AAXE"){
        edition = Edition::SILVER;
    }else if (header.code == "BYTE"){
        edition = Edition::CRYSTAL;
    }else{
        return false;
    }
    //  A hack that moved things keeps the code: two places of the program tell.
    const CartridgePlaces& places = cartridge_places(edition);
    const auto low = [](uint16_t value){ return (uint8_t)(value & 0xff); };
    const auto high = [](uint16_t value){ return (uint8_t)(value >> 8); };
    const std::vector<uint8_t> delay = {0x3e, 0x01, 0xea, low(places.waits), high(places.waits)};
    const std::vector<uint8_t> loop = {0xaf, 0xea, low(places.status), high(places.status), 0xfa, low(places.status), high(places.status)};
    const std::vector<uint8_t> there = bus.read_bank(places.loop_bank, places.loop, loop.size());
    return bus.read(places.delay, delay.size()) == delay && (there.empty() || there == loop);
}

std::unique_ptr<GameExpert> make_gold_silver_crystal_expert(GameBus& bus, const CartridgeHeader& header){
    using namespace GoldSilverCrystal;
    Edition edition = Edition::GOLD;
    if (!find_edition(bus, header, edition)){
        return nullptr;
    }
    return std::make_unique<GoldSilverCrystalExpert>(bus, edition);
}


}
}
}
