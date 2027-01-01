/*  AIPlaysAll AI Plays: Pokemon Red, Blue and Yellow in an emulator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Here: what is read from the memory and the cartridge, the ways over the
 *  maps, and what the AI is told. The tools that press buttons are in
 *  ClaudePlays_RedBlueYellowRoutines.cpp.
 *
 */

#include <algorithm>
#include <cstdlib>
#include <queue>
#include <unordered_map>
#include <utility>
#include "ClaudePlays_RedBlueYellow.h"

//#include <iostream>
//using std::cout;
//using std::endl;

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{
namespace RedBlueYellow{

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
    case 0x6e: return "Lv";
    case 0x75: return "...";
    case 0x9a: return "(";
    case 0x9b: return ")";
    case 0x9c: return ":";
    case 0x9d: return ";";
    case 0x9e: return "[";
    case 0x9f: return "]";
    case 0xba: return "e";
    case 0xbb: return "'d";
    case 0xbc: return "'l";
    case 0xbd: return "'s";
    case 0xbe: return "'t";
    case 0xbf: return "'v";
    case 0xe0: return "'";
    case 0xe1: return "PK";
    case 0xe2: return "MN";
    case 0xe3: return "-";
    case 0xe4: return "'r";
    case 0xe5: return "'m";
    case 0xe6: return "?";
    case 0xe7: return "!";
    case 0xe8: return ".";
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
        ret += bytes[c] == 0x7f ? std::string(" ") : letter_text(bytes[c]);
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
    //  (In a battle its menus are drawn over a part of it.)
    for (int x = 1; x < 19; x++){
        const uint8_t tile = at(x, 17);
        if (tile != 0x7a){
            return false;
        }
    }
    return at(8, 13) != 0x7c && at(4, 13) != 0x7c;
}
std::array<std::string, 2> Screen::box_lines() const{
    if (!has_text_box()){
        return {};
    }
    return {text(1, 14, 18), text(1, 16, at(18, 16) == ARROW_DOWN ? 17 : 18)};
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
    Battler ret = make_battler(Generation::RED_BLUE_YELLOW, dex, std::max(1, level));
    ret.name = species_name;
    ret.hp = hp;
    ret.max_hp = std::max(1, max_hp);
    if (attack > 0 && defense > 0 && speed > 0 && special > 0){
        ret.attack = attack;
        ret.defense = defense;
        ret.speed = speed;
        ret.sp_attack = special;
        ret.sp_defense = special;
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
        BattleBrain::Move move = move_by_number(Generation::RED_BLUE_YELLOW, known.number);
        move.pp = known.pp;
        ret.moves.push_back(std::move(move));
    }
    return ret;
}


//
//  A map
//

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
    const TilesetRow* const row = RedBlueYellow::tileset(tileset);
    if (here == 0xff || row == nullptr){
        return Ground::UNKNOWN;
    }
    if (here == row->grass){
        return Ground::GRASS;
    }
    if (std::find(row->passable.begin(), row->passable.end(), here) != row->passable.end()){
        return Ground::FLOOR;
    }
    if (is_water(tileset, here)){
        return Ground::WATER;
    }
    if (is_cut_tree(tileset, here)){
        return Ground::TREE;
    }
    const bool silph = (number >= Maps::SILPH_CO_2F && number <= Maps::SILPH_CO_8F) || (number >= Maps::SILPH_CO_9F && number <= Maps::SILPH_CO_11F);
    if (silph && (here == 0x18 || here == 0x24 || (number == Maps::SILPH_CO_11F && here == 0x5e))){
        return Ground::LOCKED;
    }
    return Ground::WALL;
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
        if (!person.gone && person.at == place){
            return &person;
        }
    }
    return nullptr;
}


//
//  The memory
//

namespace{

const uint16_t PAGE = 0x100;
const uint16_t ROM_PAGE = 0x400;

int big16(const std::vector<uint8_t>& bytes, size_t at){
    return at + 1 < bytes.size() ? bytes[at] * 256 + bytes[at + 1] : 0;
}
uint16_t small16(const std::vector<uint8_t>& bytes, size_t at){
    return at + 1 < bytes.size() ? (uint16_t)(bytes[at] + bytes[at + 1] * 256) : (uint16_t)0;
}

//  What the third part of a person's entry on a map says, as the cartridge and
//  the memory have it.
void set_role(Edition edition, Person& person, uint8_t first, uint8_t second){
    if (is_item_ball(edition, person.picture) && second == 0){
        person.item = first;
    }else if (first > 200){
        person.trainer = (uint8_t)(first - 200);
    }else if (first != 0 && second != 0){
        person.pokemon = first;
    }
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
std::vector<uint8_t> Memory::read(uint16_t address, size_t bytes){
    if (bytes > PAGE){
        //  A long part is read once and not kept.
        std::vector<uint8_t> ret;
        while (ret.size() < bytes){
            const size_t part = std::min<size_t>(bytes - ret.size(), ROM_PAGE);
            const std::vector<uint8_t> got = m_bus.read((uint32_t)(address + ret.size()), part);
            if (got.size() < part){
                break;
            }
            ret.insert(ret.end(), got.begin(), got.end());
        }
        ret.resize(bytes, 0);
        return ret;
    }
    std::vector<uint8_t> ret(bytes, 0);
    for (size_t c = 0; c < bytes; c++){
        const uint32_t at = address + (uint32_t)c;
        if (at > 0xffff){
            break;
        }
        const uint16_t page = (uint16_t)(at / PAGE);
        std::map<uint16_t, std::vector<uint8_t>>::iterator found = m_pages.find(page);
        if (found == m_pages.end()){
            found = m_pages.emplace(page, m_bus.read((uint32_t)page * PAGE, PAGE)).first;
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
    const int width = read8(m_at.wCurMapWidth);
    const int height = read8(m_at.wCurMapHeight);
    const uint8_t name = read8(m_at.wPlayerName);
    return
        width > 0 && width <= 60 && height > 0 && height <= 80 &&
        map() < Maps::COUNT && (read8(m_at.wCurMapTileset) & 0x7f) < Tilesets::COUNT &&
        name >= 0x50 && name != 0x50 &&
        read8(m_at.wXCoord) <= 2 * width + 1 && read8(m_at.wYCoord) <= 2 * height + 1;
}
uint8_t Memory::map(){
    return read8(m_at.wCurMap);
}
Tile Memory::player(){
    return Tile{read8(m_at.wXCoord), read8(m_at.wYCoord)};
}
Step Memory::facing(){
    switch (read8((uint16_t)(m_at.wSpriteStateData1 + 9))){
    case 4: return Step::UP;
    case 8: return Step::LEFT;
    case 12: return Step::RIGHT;
    default: return Step::DOWN;
    }
}
bool Memory::surfing(){
    return read8(m_at.wWalkBikeSurfState) == 2;
}
bool Memory::biking(){
    return read8(m_at.wWalkBikeSurfState) == 1;
}
int Memory::battle(){
    const uint8_t value = read8(m_at.wIsInBattle);
    return value == 1 || value == 2 ? value : 0;
}
bool Memory::safari_battle(){
    return battle() != 0 && read8(m_at.wBattleType) == 2;
}
bool Memory::window_open(){
    return read8(m_at.hWY) < 0x90;
}
//  The first bytes of the header in the memory are those of the map that the
//  game says it is on. While the screen goes dark after a door they are still
//  the ones of the map before.
bool Memory::map_loaded(){
    const CartridgePlaces& places = cartridge_places(edition());
    const uint8_t number = map();
    if (number >= Maps::COUNT){
        return true;
    }
    const std::vector<uint8_t> pointer = rom(places.header_pointers_bank, (uint16_t)(places.header_pointers + 2 * number), 2);
    const std::vector<uint8_t> banks = rom(places.header_banks_bank, (uint16_t)(places.header_banks + number), 1);
    if (pointer.empty() || banks.empty()){
        return true;
    }
    const std::vector<uint8_t> header = rom(banks[0], small16(pointer, 0), 5);
    const std::vector<uint8_t> now = read(m_at.wCurMapTileset, 5);
    const uint16_t blocks = small16(now, 3);
    return header.empty() || (
        (now[0] & 0x7f) == header[0] && now[1] == header[1] && now[2] == header[2] &&
        (blocks == 0 || blocks == small16(header, 3))
    );
}
bool Memory::free_to_walk(){
    return
        read8(m_at.wIsInBattle) == 0 && !window_open() &&
        //  (Down the Cycling Road the bicycle rolls by itself, always.)
        (read8(m_at.wWalkCounter) == 0 || map() == Maps::ROUTE_17) && read8(m_at.wSimulatedJoypadStatesIndex) == 0 &&
        read8(m_at.wJoyIgnore) == 0 && read8(m_at.wNPCMovementScriptPointerTableNum) == 0 &&
        (read8(m_at.wStatusFlags5) & 0xa1) == 0 && (read8(m_at.wMovementFlags) & 0x40) == 0 && map_loaded();
}

Screen Memory::screen(){
    Screen ret;
    const std::vector<uint8_t> first = read(m_at.wTileMap, 180);
    const std::vector<uint8_t> second = read((uint16_t)(m_at.wTileMap + 180), 180);
    ret.tiles = first;
    ret.tiles.insert(ret.tiles.end(), second.begin(), second.end());
    return ret;
}

Menu Memory::menu(){
    const Screen now = screen();
    Menu ret;

    const std::string letters = short_form(now.text(2, 15, 10));
    if (letters == "lowercase" || letters == "uppercase"){
        ret.kind = Menu::Kind::NAMING;
        return ret;
    }
    if (now.at(19, 0) == Screen::ARROW_DOWN && short_form(now.text(0, 0, 2)) == "to"){
        ret.kind = Menu::Kind::FLY;
        ret.entries.push_back(now.text(3, 0, 15));
        return ret;
    }
    if (
        (now.has_frame(15, 9, 19, 11) && now.at(16, 10) == 0xf1) ||
        (now.has_frame(7, 9, 19, 11) && now.at(8, 10) == 0xf1)
    ){
        ret.kind = Menu::Kind::QUANTITY;
        ret.current = read8(m_at.wItemQuantity);
        return ret;
    }

    const int x = read8(m_at.wTopMenuItemX);
    const int y = read8(m_at.wTopMenuItemY);
    const int cursor = read8(m_at.wCurrentMenuItem);
    const int last = read8(m_at.wMaxMenuItem);
    const int step = (read8(m_at.hUILayoutFlags) & 0x02) != 0 ? 1 : 2;
    if (now.at(x, y + cursor * step) != Screen::CURSOR || cursor > 17){
        return ret;
    }
    ret.current = cursor;

    if (battle() != 0 && y == 14 && step == 2 && last == 1){
        if (x == 9 || x == 15){
            ret.kind = Menu::Kind::BATTLE;
            ret.entries = {"FIGHT", "ITEM", "PKMN", "RUN"};
            ret.current = cursor + (x == 15 ? 2 : 0);
            return ret;
        }
        if (safari_battle() && (x == 1 || x == 13)){
            ret.kind = Menu::Kind::SAFARI;
            ret.entries = {"BALL", "THROW ROCK", "BAIT", "RUN"};
            ret.current = cursor + (x == 13 ? 2 : 0);
            return ret;
        }
    }
    if (battle() != 0 && y == 12 && x == 5 && step == 1){
        ret.kind = Menu::Kind::MOVES;
        for (const Member::Move& move : own_fighter().moves){
            ret.entries.push_back(move.name);
        }
        ret.current = cursor - 1;
        return ret;
    }
    if (x == 0 && y == 1 && step == 2 && now.at(0, 0) != 0x79){
        ret.kind = Menu::Kind::PARTY;
        for (const Member& member : team()){
            ret.entries.push_back(member.nickname.empty() ? member.species_name : member.nickname);
        }
        return ret;
    }
    if (x == 5 && y == 4 && step == 2 && now.at(4, 2) == 0x79 && now.at(4, 6) == 0x7c){
        ret.kind = Menu::Kind::LIST;
        ret.current = cursor + read8(m_at.wListScrollOffset);
        const uint8_t id = read8(m_at.wListMenuID);
        const std::vector<uint8_t> pointer = read(m_at.wListPointer, 2);
        const uint16_t list = small16(pointer, 0);
        const int count = std::min<int>(read8(list), 50);
        const std::vector<uint8_t> rows = read((uint16_t)(list + 1), (size_t)count * 2);
        for (int c = 0; c < count; c++){
            std::string name;
            if (id == 0){
                const uint16_t names = list == m_at.wPartyCount ? m_at.wPartyMonNicks : m_at.wBoxMonNicks;
                name = name_text(read((uint16_t)(names + c * 11), 11), 0, 11);
            }else if (id == 1){
                name = BattleBrain::move_by_number(BattleBrain::Generation::RED_BLUE_YELLOW, rows[(size_t)c]).name;
            }else{
                name = item_name(rows[(size_t)(id == 3 ? c * 2 : c)]);
            }
            const int row = c - (ret.current - cursor);
            if (name.empty() && row >= 0 && row < 4){
                name = now.text(6, 4 + 2 * row, 13);
            }
            ret.entries.push_back(name);
        }
        ret.entries.push_back("CANCEL");
        return ret;
    }

    //  Some lists stay on the screen, with their cursor, while a text goes on
    //  after the choice: a text that waits for a button, or what came of a drink.
    if (battle() == 0 && now.waits_for_button()){
        return ret;
    }
    ret.kind = Menu::Kind::PLAIN;
    for (int c = 0; c <= last && y + c * step < Screen::HEIGHT; c++){
        int width = 0;
        while (x + 1 + width < Screen::WIDTH){
            const uint8_t tile = now.at(x + 1 + width, y + c * step);
            if (tile >= 0x79 && tile <= 0x7e){
                break;
            }
            width++;
        }
        ret.entries.push_back(now.text(x + 1, y + c * step, width));
    }
    const std::string first = ret.entries.empty() ? "" : short_form(ret.entries[0]);
    if (x == 1 && (first == "freshwater" || first == "sodapop" || first == "lemonade")){
        const std::string asked = short_form(now.text(1, 14, 18) + now.text(1, 16, 18));
        if (asked.find("menu") == std::string::npos && asked.find("drink") == std::string::npos){
            return Menu();
        }
    }
    return ret;
}

Member Memory::read_member(uint16_t address, bool in_battle){
    const std::vector<uint8_t> bytes = read(address, in_battle ? 0x1d : 0x2c);
    Member ret;
    ret.species = bytes[0];
    ret.dex = dex_number(ret.species);
    ret.species_name = BattleBrain::species_by_number(BattleBrain::Generation::RED_BLUE_YELLOW, ret.dex).name;
    ret.hp = big16(bytes, 1);
    ret.status = bytes[4];
    ret.level = bytes[in_battle ? 0x0e : 0x21];
    ret.max_hp = big16(bytes, in_battle ? 0x0f : 0x22);
    const size_t stats = in_battle ? 0x11 : 0x24;
    ret.attack = big16(bytes, stats);
    ret.defense = big16(bytes, stats + 2);
    ret.speed = big16(bytes, stats + 4);
    ret.special = big16(bytes, stats + 6);
    if (!in_battle){
        ret.experience = (uint32_t)bytes[0x0e] * 0x10000 + (uint32_t)big16(bytes, 0x0f);
    }
    for (size_t c = 0; c < 4; c++){
        const int number = bytes[8 + c];
        if (number == 0){
            continue;
        }
        Member::Move move;
        move.number = number;
        move.name = BattleBrain::move_by_number(BattleBrain::Generation::RED_BLUE_YELLOW, number).name;
        move.pp = bytes[(in_battle ? 0x19 : 0x1d) + c] & 0x3f;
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
        Member member = read_member((uint16_t)(m_at.wPartyMons + c * 0x2c), false);
        member.nickname = name_text(read((uint16_t)(m_at.wPartyMonNicks + c * 11), 11), 0, 11);
        ret.push_back(std::move(member));
    }
    return ret;
}
std::vector<Stack> Memory::bag(){
    std::vector<Stack> ret;
    const size_t count = read8(m_at.wNumBagItems);
    if (count > BAG_PLACES){
        return ret;
    }
    const std::vector<uint8_t> bytes = read(m_at.wBagItems, count * 2);
    for (size_t c = 0; c < count && bytes[2 * c] != 0xff; c++){
        ret.push_back(Stack{bytes[2 * c], bytes[2 * c + 1]});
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
    const std::vector<uint8_t> bytes = read(m_at.wPlayerMoney, 3);
    return from_bcd(bytes[0]) * 10000 + from_bcd(bytes[1]) * 100 + from_bcd(bytes[2]);
}
int Memory::coins(){
    const std::vector<uint8_t> bytes = read(m_at.wPlayerCoins, 2);
    return from_bcd(bytes[0]) * 100 + from_bcd(bytes[1]);
}
uint8_t Memory::badges(){
    return read8(m_at.wObtainedBadges);
}
bool Memory::happened(Event event){
    const uint16_t number = event_number(m_edition, event);
    return (read8((uint16_t)(m_at.wEventFlags + number / 8)) >> (number % 8) & 1) != 0;
}
bool Memory::is_gone(int toggle){
    return toggle >= 0 && (read8((uint16_t)(m_at.wToggleableObjectFlags + toggle / 8)) >> (toggle % 8) & 1) != 0;
}
StoryState Memory::story(){
    StoryState ret;
    ret.edition = m_edition;
    ret.badges = badges();
    ret.towns = small16(read(m_at.wTownVisitedFlag, 2), 0);
    ret.guards_have_their_drink = (read8(m_at.wStatusFlags1) & 0x40) != 0;
    ret.halls_of_fame = read8(m_at.wNumHoFTeams);
    ret.happened = [this](Event event){ return happened(event); };
    ret.has_item = [this](uint8_t item){ return count_of(item) > 0; };
    return ret;
}
int Memory::species_owned(){
    int ret = 0;
    for (int dex = 1; dex <= 151; dex++){
        ret += owns(dex) ? 1 : 0;
    }
    return ret;
}
bool Memory::owns(int dex){
    return dex > 0 && (read8((uint16_t)(m_at.wPokedexOwned + (dex - 1) / 8)) >> ((dex - 1) % 8) & 1) != 0;
}

int Memory::fighting_member(){
    return read8(m_at.wPlayerMonNumber);
}
Member Memory::own_fighter(){
    Member ret = read_member(m_at.wBattleMon, true);
    ret.nickname = name_text(read(m_at.wBattleMonNick, 11), 0, 11);
    return ret;
}
Member Memory::foe(){
    return read_member(m_at.wEnemyMon, true);
}
BattleBrain::Situation Memory::situation(bool to_catch){
    BattleBrain::Situation ret;
    ret.mine = own_fighter().battler();
    ret.foe = foe().battler();
    ret.to_catch = to_catch;
    const auto add = [&](BattleBrain::Battler& battler, uint16_t stages, uint16_t status){
        const std::vector<uint8_t> mods = read(stages, 6);
        const auto stage = [&](size_t which){
            return mods[which] >= 1 && mods[which] <= 13 ? (int)mods[which] - 7 : 0;
        };
        battler.attack_stage = stage(0);
        battler.defense_stage = stage(1);
        battler.speed_stage = stage(2);
        battler.sp_attack_stage = stage(3);
        battler.sp_defense_stage = stage(3);
        battler.accuracy_stage = stage(4);
        battler.evasion_stage = stage(5);
        const std::vector<uint8_t> flags = read(status, 3);
        battler.confused = (flags[0] & 0x80) != 0;
        battler.seeded = (flags[1] & 0x80) != 0;
        battler.light_screen = (flags[2] & 0x02) != 0;
        battler.reflect = (flags[2] & 0x04) != 0;
    };
    add(ret.mine, m_at.wPlayerMonStatMods, m_at.wPlayerBattleStatus1);
    add(ret.foe, m_at.wEnemyMonStatMods, m_at.wEnemyBattleStatus1);
    const int disabled = read8(m_at.wPlayerDisabledMove) >> 4;
    if (disabled >= 1 && disabled <= (int)ret.mine.moves.size()){
        ret.mine.moves[(size_t)(disabled - 1)].disabled = true;
    }
    const std::vector<Member> all = team();
    for (size_t c = 0; c < all.size(); c++){
        if ((int)c != fighting_member() && all[c].hp > 0){
            ret.bench.push_back(all[c].battler());
        }
    }
    return ret;
}

MapData Memory::current_map(){
    MapData ret;
    ret.live = true;
    ret.number = map();
    ret.tileset = read8(m_at.wCurMapTileset) & 0x7f;
    const int blocks_wide = read8(m_at.wCurMapWidth);
    const int blocks_high = read8(m_at.wCurMapHeight);
    ret.width = blocks_wide * 2;
    ret.height = blocks_high * 2;
    const int across = ret.width + 2 * MapData::BORDER;
    ret.tiles.assign((size_t)across * (size_t)(ret.height + 2 * MapData::BORDER), 0xff);

    //  The blocks of the map with three of its neighbours' on each side.
    const int stride = blocks_wide + 6;
    const std::vector<uint8_t> blocks = read(m_at.wOverworldMap, (size_t)stride * (size_t)(blocks_high + 6));
    const uint16_t bank = read8(m_at.wTilesetBank);
    const uint16_t shapes = small16(read(m_at.wTilesetBlocksPtr, 2), 0);
    bool known = shapes >= 0x4000 && shapes < 0x8000;
    for (int y = -MapData::BORDER; known && y < ret.height + MapData::BORDER; y++){
        for (int x = -MapData::BORDER; x < ret.width + MapData::BORDER; x++){
            const int column = x + 6;
            const int row = y + 6;
            const uint8_t block = blocks[(size_t)(row / 2 * stride + column / 2)];
            //  Four by four tiles; the lower left one of this quarter.
            const int inside = (row % 2 * 2 + 1) * 4 + column % 2 * 2;
            const uint32_t at = (uint32_t)shapes + (uint32_t)block * 16 + (uint32_t)inside;
            if (at >= 0x8000){
                continue;
            }
            const std::vector<uint8_t> tile = rom(bank, (uint16_t)at, 1);
            if (tile.empty()){
                known = false;
                break;
            }
            ret.tiles[(size_t)(y + MapData::BORDER) * (size_t)across + (size_t)(x + MapData::BORDER)] = tile[0];
        }
    }
    if (!known && !window_open() && battle() == 0){
        //  This emulator cannot read the cartridge: what is on the screen.
        const Screen now = screen();
        const Tile middle = player();
        for (int y = -4; y <= 4; y++){
            for (int x = -4; x <= 5; x++){
                const int to_x = middle.x + x + MapData::BORDER;
                const int to_y = middle.y + y + MapData::BORDER;
                if (to_x >= 0 && to_y >= 0 && to_x < across && to_y < ret.height + 2 * MapData::BORDER){
                    ret.tiles[(size_t)to_y * (size_t)across + (size_t)to_x] = now.at(8 + 2 * x, 9 + 2 * y);
                }
            }
        }
    }

    const uint16_t sides[4] = {m_at.wNorthConnectedMap, m_at.wSouthConnectedMap, m_at.wWestConnectedMap, m_at.wEastConnectedMap};
    for (size_t c = 0; c < 4; c++){
        const std::vector<uint8_t> bytes = read(sides[c], 9);
        Connection& side = ret.connections[c];
        side.there = bytes[0] < Maps::COUNT && (read8(m_at.wCurMapConnections) >> (3 - c) & 1) != 0;
        side.map = bytes[0];
        const bool upright = c < 2;
        side.edge = bytes[upright ? 7 : 8];
        side.shift = (int8_t)bytes[upright ? 8 : 7];
    }

    const int exits = std::min<int>(read8(m_at.wNumberOfWarps), 32);
    const std::vector<uint8_t> warps = read(m_at.wWarpEntries, (size_t)exits * 4);
    for (size_t c = 0; c < (size_t)exits; c++){
        ret.exits.push_back(Exit{Tile{warps[4 * c + 1], warps[4 * c]}, warps[4 * c + 3], warps[4 * c + 2]});
    }
    const int signs = std::min<int>(read8(m_at.wNumSigns), 16);
    const std::vector<uint8_t> coords = read(m_at.wSignCoords, (size_t)signs * 2);
    const std::vector<uint8_t> texts = read(m_at.wSignTextIDs, (size_t)signs);
    for (size_t c = 0; c < (size_t)signs; c++){
        ret.signs.push_back(Sign{Tile{coords[2 * c + 1], coords[2 * c]}, texts[c]});
    }

    const int people = std::min<int>(read8(m_at.wNumSprites), 15);
    const std::vector<uint8_t> toggles = read(m_at.wToggleableObjectList, 34);
    for (int c = 1; c <= people; c++){
        const std::vector<uint8_t> first = read((uint16_t)(m_at.wSpriteStateData1 + 16 * c), 16);
        const std::vector<uint8_t> second = read((uint16_t)(m_at.wSpriteStateData2 + 16 * c), 16);
        const std::vector<uint8_t> extra = read((uint16_t)(m_at.wMapSpriteExtraData + 2 * (c - 1)), 2);
        Person person;
        person.number = c;
        person.picture = first[0];
        person.at = Tile{second[5] - 4, second[4] - 4};
        person.walks = second[6] == 0xfe;
        set_role(m_edition, person, extra[0], extra[1]);
        for (size_t t = 0; t + 1 < toggles.size() && toggles[t] != 0xff; t += 2){
            if (toggles[t] == c){
                person.toggle = toggles[t + 1];
            }
        }
        person.gone = person.picture == 0 || is_gone(person.toggle);
        ret.people.push_back(person);
    }
    return ret;
}


//
//  The world: the way to a place, also over many maps
//

namespace{

const Step STEPS[4] = {Step::UP, Step::DOWN, Step::LEFT, Step::RIGHT};

bool is_elevator(uint8_t map){
    return map == Maps::CELADON_MART_ELEVATOR || map == Maps::ROCKET_HIDEOUT_ELEVATOR || map == Maps::SILPH_CO_ELEVATOR;
}

//  No map has this number.
const uint8_t NOWHERE = 0xfe;

//  An exit where the player stands is taken as soon as he steps on it, or when
//  he presses "step" on it. False: it only lets people out.
bool way_through(const MapData& map, Tile place, bool& by_itself, Step& step){
    const TilesetRow* const row = tileset(map.tileset);
    if (row == nullptr){
        return false;
    }
    const uint8_t here = map.tile(place);
    by_itself = std::find(row->exits.begin(), row->exits.end(), here) != row->exits.end();
    if (by_itself){
        return true;
    }
    const bool looks_ahead =
        map.number != Maps::SS_ANNE_3F && (
            map.tileset == Tilesets::OVERWORLD || map.tileset == Tilesets::SHIP ||
            map.tileset == Tilesets::SHIP_PORT || map.tileset == Tilesets::PLATEAU ||
            map.number == Maps::ROCKET_HIDEOUT_B1F || map.number == Maps::ROCKET_HIDEOUT_B2F ||
            map.number == Maps::ROCKET_HIDEOUT_B4F || map.number == Maps::ROCK_TUNNEL_1F
        );
    //  Where the next place can be walked on, the player only walks there: first
    //  the ways on which something stops him (the entrance of the S.S. Anne).
    for (const bool stops : {true, false}){
        for (const Step way : {Step::DOWN, Step::UP, Step::LEFT, Step::RIGHT}){
            const Tile ahead = next_tile(place, way);
            const uint8_t tile = map.tile(ahead);
            const Ground ground = map.inside(ahead) ? map.ground(ahead) : Ground::WALL;
            if ((ground != Ground::FLOOR && ground != Ground::GRASS) != stops){
                continue;
            }
            if (looks_ahead ? (is_way_out(way, tile) || (map.number == Maps::SS_ANNE_BOW && tile == 0x15)) : !map.inside(ahead)){
                step = way;
                return true;
            }
        }
    }
    return false;
}

struct Node{
    double cost = 0;
    uint32_t from = 0;
    Hop hop;
    bool first = true;
    bool done = false;
    bool walled = false;        //  Went through something to get here.
};
uint32_t key_of(uint8_t map, Tile tile){
    return (uint32_t)map * 0x10000 + (uint32_t)(uint8_t)tile.y * 0x100 + (uint32_t)(uint8_t)tile.x;
}

}

bool World::knows_the_world(){
    if (m_readable < 0){
        m_readable = read_map(Maps::VIRIDIAN_CITY) ? 1 : 0;
    }
    return m_readable == 1;
}

std::unique_ptr<MapData> World::read_map(uint8_t number){
    const CartridgePlaces& places = cartridge_places(m_memory.edition());
    const Edition edition = m_memory.edition();
    if (number >= Maps::COUNT){
        return nullptr;
    }
    const std::vector<uint8_t> pointer = m_memory.rom(places.header_pointers_bank, (uint16_t)(places.header_pointers + 2 * number), 2);
    const std::vector<uint8_t> banks = m_memory.rom(places.header_banks_bank, (uint16_t)(places.header_banks + number), 1);
    if (pointer.empty() || banks.empty()){
        return nullptr;
    }
    const uint16_t bank = banks[0];
    const uint16_t start = small16(pointer, 0);
    const std::vector<uint8_t> header = m_memory.rom(bank, start, 10 + 4 * 11 + 2);
    if (header.empty()){
        return nullptr;
    }
    std::unique_ptr<MapData> ret = std::make_unique<MapData>();
    ret->number = number;
    ret->tileset = header[0];
    const int blocks_high = header[1];
    const int blocks_wide = header[2];
    if (ret->tileset >= Tilesets::COUNT || blocks_high == 0 || blocks_wide == 0 || blocks_high > 80 || blocks_wide > 60){
        return nullptr;
    }
    ret->width = blocks_wide * 2;
    ret->height = blocks_high * 2;

    size_t at = 10;
    for (size_t c = 0; c < 4; c++){
        if ((header[9] >> (3 - c) & 1) == 0){
            continue;
        }
        Connection& side = ret->connections[c];
        side.there = header[at] < Maps::COUNT;
        side.map = header[at];
        const bool upright = c < 2;
        side.edge = header[at + (upright ? 7u : 8u)];
        side.shift = (int8_t)header[at + (upright ? 8u : 7u)];
        at += 11;
    }

    const std::vector<uint8_t> shape = m_memory.rom(places.tilesets_bank, (uint16_t)(places.tilesets + 12 * ret->tileset), 3);
    const std::vector<uint8_t> blocks = m_memory.rom(bank, small16(header, 3), (size_t)(blocks_wide * blocks_high));
    if (shape.empty() || blocks.empty()){
        return nullptr;
    }
    const uint16_t shapes = small16(shape, 1);
    const int across = ret->width + 2 * MapData::BORDER;
    ret->tiles.assign((size_t)across * (size_t)(ret->height + 2 * MapData::BORDER), 0xff);
    //  Around the map stands the same block again and again. Some ways out only
    //  work when it is in front of the player (the entrance of the S.S. Anne).
    const std::vector<uint8_t> around = m_memory.rom(bank, small16(header, at), 1);
    for (size_t c = 0; c < 4 && !around.empty(); c++){
        const std::vector<uint8_t> tile = m_memory.rom(shape[0], (uint16_t)(shapes + around[0] * 16 + (c / 2 * 2 + 1) * 4 + c % 2 * 2), 1);
        if (tile.empty()){
            break;
        }
        for (size_t spot = 0; spot < ret->tiles.size(); spot++){
            const size_t x = spot % (size_t)across;
            const size_t y = spot / (size_t)across;
            //  (The border begins an even number of steps outside.)
            const bool same = (x + MapData::BORDER) % 2 == c % 2 && (y + MapData::BORDER) % 2 == c / 2;
            if (same){
                ret->tiles[spot] = tile[0];
            }
        }
    }
    for (int y = 0; y < ret->height; y++){
        for (int x = 0; x < ret->width; x++){
            const uint8_t block = blocks[(size_t)(y / 2 * blocks_wide + x / 2)];
            const int inside = (y % 2 * 2 + 1) * 4 + x % 2 * 2;
            const std::vector<uint8_t> tile = m_memory.rom(shape[0], (uint16_t)(shapes + block * 16 + inside), 1);
            if (!tile.empty()){
                ret->tiles[(size_t)(y + MapData::BORDER) * (size_t)across + (size_t)(x + MapData::BORDER)] = tile[0];
            }
        }
    }

    //  The things on it: exits, signs, people, in entries of their own lengths.
    uint16_t next = small16(header, at);
    const auto take = [&](size_t bytes){
        std::vector<uint8_t> got = m_memory.rom(bank, next, bytes);
        got.resize(bytes, 0);
        next = (uint16_t)(next + bytes);
        return got;
    };
    take(1);
    const int exits = std::min<int>(take(1)[0], 32);
    for (int c = 0; c < exits; c++){
        const std::vector<uint8_t> one = take(4);
        //  (Where an elevator leads is not in the cartridge.)
        ret->exits.push_back(Exit{Tile{one[1], one[0]}, is_elevator(number) ? NOWHERE : one[3], one[2]});
    }
    const int signs = std::min<int>(take(1)[0], 16);
    for (int c = 0; c < signs; c++){
        const std::vector<uint8_t> one = take(3);
        ret->signs.push_back(Sign{Tile{one[1], one[0]}, one[2]});
    }
    //  Which bit says that somebody is gone.
    std::map<int, int> toggles;
    const std::vector<uint8_t> list = m_memory.rom(places.toggles_bank, (uint16_t)(places.toggle_pointers + 2 * number), 2);
    if (!list.empty()){
        uint16_t entry = small16(list, 0);
        for (int c = 0; c < 20 && entry >= places.toggles; c++){
            const std::vector<uint8_t> one = m_memory.rom(places.toggles_bank, entry, 3);
            if (one.empty() || one[0] != number){
                break;
            }
            toggles[one[1]] = (entry - places.toggles) / 3;
            entry = (uint16_t)(entry + 3);
        }
    }
    const int people = std::min<int>(take(1)[0], 15);
    for (int c = 1; c <= people; c++){
        const std::vector<uint8_t> one = take(6);
        Person person;
        person.number = c;
        person.picture = one[0];
        person.at = Tile{one[2] - 4, one[1] - 4};
        person.walks = one[3] == 0xfe;
        if ((one[5] & 0x40) != 0){
            const std::vector<uint8_t> two = take(2);
            set_role(edition, person, two[0], two[1]);
        }else if ((one[5] & 0x80) != 0){
            set_role(edition, person, take(1)[0], 0);
        }
        const std::map<int, int>::const_iterator toggle = toggles.find(c);
        if (toggle != toggles.end()){
            person.toggle = toggle->second;
        }
        person.gone = m_memory.is_gone(person.toggle);
        ret->people.push_back(person);
    }
    return ret;
}

const MapData* World::map(uint8_t number){
    if (m_live.live && m_live.number == number){
        return &m_live;
    }
    if (!knows_the_world()){
        return nullptr;
    }
    const std::map<uint8_t, std::unique_ptr<MapData>>::const_iterator found = m_maps.find(number);
    if (found != m_maps.end()){
        return found->second.get();
    }
    return m_maps.emplace(number, read_map(number)).first->second.get();
}
void World::update(){
    m_live = m_memory.current_map();
    for (const std::pair<const uint8_t, std::unique_ptr<MapData>>& one : m_maps){
        if (one.second){
            for (Person& person : one.second->people){
                person.gone = m_memory.is_gone(person.toggle);
            }
        }
    }
    if (m_outside.empty() && knows_the_world()){
        for (int c = 0; c < Maps::FIRST_INDOOR; c++){
            const MapData* const outside = map((uint8_t)c);
            if (outside == nullptr){
                continue;
            }
            for (const Exit& exit : outside->exits){
                if (exit.map != Maps::LAST_MAP){
                    m_outside.emplace(exit.map, outside->number);
                }
            }
        }
    }
    remember_doors();
}
void World::remember_doors(){
    if (!m_live.live || m_live.tiles == m_compared || !knows_the_world() || !m_memory.map_loaded()){
        return;
    }
    const std::map<uint8_t, std::unique_ptr<MapData>>::iterator found = m_maps.find(m_live.number);
    const std::unique_ptr<MapData>& kept = found != m_maps.end() ? found->second : m_maps.emplace(m_live.number, read_map(m_live.number)).first->second;
    if (!kept || kept->tiles.size() != m_live.tiles.size()){
        return;
    }
    m_compared = m_live.tiles;
    std::map<int, bool>& closed = m_closed[m_live.number];
    closed.clear();
    for (int y = 0; y < m_live.height; y++){
        for (int x = 0; x < m_live.width; x++){
            const Tile place{x, y};
            const Ground now = m_live.ground(place);
            if ((now == Ground::WALL || now == Ground::LOCKED) && kept->ground(place) == Ground::FLOOR){
                closed[y * 256 + x] = now == Ground::LOCKED;
            }
        }
    }
    if (closed.empty()){
        m_closed.erase(m_live.number);
    }
}
bool World::lead_where(const MapData& map, const Exit& exit, uint8_t& number) const{
    number = exit.map;
    if (number != Maps::LAST_MAP){
        return number < Maps::COUNT;
    }
    if (map.number == Maps::ROUTE_22_GATE){
        //  Its script sets where "back" is by where the player stands.
        number = exit.at.y < 4 ? Maps::ROUTE_23 : Maps::ROUTE_22;
        return true;
    }
    if (map.live){
        number = m_memory.read8(m_memory.at().wLastMap);
        return number < Maps::COUNT;
    }
    const std::map<uint8_t, uint8_t>::const_iterator found = m_outside.find(map.number);
    if (found == m_outside.end()){
        return false;
    }
    number = found->second;
    return true;
}

bool World::can_face(const MapData& map, Tile from, Tile place, Step& step){
    const TilesetRow* const row = tileset(map.tileset);
    //  From below first: that is how signs and the machines on a wall want it.
    for (const Step way : {Step::UP, Step::LEFT, Step::RIGHT, Step::DOWN}){
        const Tile one = next_tile(from, way);
        if (one == place){
            step = way;
            return true;
        }
        if (next_tile(one, way) == place && row != nullptr){
            const uint8_t between = map.tile(one);
            if (std::find(row->counters.begin(), row->counters.end(), between) != row->counters.end()){
                step = way;
                return true;
            }
        }
    }
    return false;
}

Route World::find(
    Tile from, bool surfing, const Abilities& abilities,
    const std::vector<Tile>& blocked, bool people_move, bool through_walls,
    const std::function<bool(const MapData&, Tile)>& is_there
){
    //  What was closed may be open now: so without it when there is no way.
    bool remember = !through_walls && !m_closed.empty();
    if (remember){
        const Route ret = search(from, surfing, abilities, blocked, people_move, through_walls, remember, is_there);
        if (ret.found || !remember){
            return ret;
        }
        remember = false;
    }
    return search(from, surfing, abilities, blocked, people_move, through_walls, remember, is_there);
}
Route World::search(
    Tile from, bool surfing, const Abilities& abilities,
    const std::vector<Tile>& blocked, bool people_move, bool through_walls, bool& remember,
    const std::function<bool(const MapData&, Tile)>& is_there
){
    Route ret;
    bool in_the_way = false;
    struct Entry{
        double cost;
        uint32_t key;
        bool operator<(const Entry& other) const{ return cost > other.cost; }
    };
    std::unordered_map<uint32_t, Node> nodes;
    std::priority_queue<Entry> open;
    //  Of a map that cannot be read only its number is known.
    std::map<uint8_t, MapData> unknown;
    const auto map_of = [&](uint8_t number) -> const MapData&{
        const MapData* const known = map(number);
        if (known != nullptr){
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
        //  Who comes out on a teleporter pad can walk on from it; who walks onto
        //  it is carried off. So these are two places (Silph Co.'s CARD KEY).
        const uint32_t to = key_of(hop.map, hop.to) + (hop.way == Way::EXIT ? 0x1000000 : 0);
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
        const uint8_t number = (uint8_t)(entry.key / 0x10000);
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
            uint8_t leads = 0;
            if (lead_where(now, *exit, leads) && way_through(now, here, by_itself, step)){
                const MapData& other = map_of(leads);
                Hop hop;
                hop.way = Way::EXIT;
                hop.step = by_itself && !node.first ? node.hop.step : step;
                hop.by_itself = by_itself;
                hop.map = leads;
                if (exit->number < other.exits.size()){
                    hop.to = other.exits[exit->number].at;
                }
                if (!m_stay && (other.width == 0 || exit->number < other.exits.size())){
                    add(entry.key, node, hop, 3, false);
                }
                if (by_itself && !node.first && node.hop.way != Way::EXIT){
                    //  Nobody can walk on over it.
                    continue;
                }
            }
        }

        const TilesetRow* const row = tileset(now.tileset);
        const uint8_t standing = now.tile(here);
        const bool on_water = node.first ? surfing : now.ground(here) == Ground::WATER;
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
            const bool elsewhere = through_walls && !target->live;
            double cost = 1;
            bool closed = false;
            if (is_ledge(now.tileset, step, standing, ahead) && !on_water && hop.way == Way::WALK){
                hop.way = Way::JUMP;
                hop.to = next_tile(to, step);
                cost = 2;
                if (!now.inside(hop.to) || now.person_at(hop.to) != nullptr){
                    continue;
                }
            }else{
                const Ground ground = target->ground(to);
                switch (ground){
                case Ground::FLOOR:
                    break;
                case Ground::GRASS:
                    cost = 4;
                    break;
                case Ground::WATER:
                    if (!on_water){
                        cost = 20;
                        closed = !abilities.surf;
                        ret.needs_surf = ret.needs_surf || closed;
                        if (hop.way == Way::WALK){
                            hop.way = Way::SURF;
                        }
                    }
                    break;
                case Ground::TREE:
                    cost = 15;
                    closed = !abilities.cut || on_water;
                    ret.needs_cut = ret.needs_cut || !abilities.cut;
                    if (hop.way == Way::WALK){
                        hop.way = Way::CUT;
                    }
                    break;
                case Ground::LOCKED:
                    cost = 5;
                    closed = !abilities.card_key;
                    if (hop.way == Way::WALK){
                        hop.way = Way::UNLOCK;
                    }
                    break;
                default:
                    closed = true;
                    break;
                }
                closed = closed || not_level(now.tileset, standing, ahead, on_water || ground == Ground::WATER);
            }
            if (const Person* const person = target->person_at(hop.to)){
                const bool stands = !person->walks || (target->live && !people_move);
                closed = closed || stands;
            }
            if (target->live && std::find(blocked.begin(), blocked.end(), hop.to) != blocked.end()){
                continue;
            }
            //  Nobody walks over a hole; into one only when that is what is wanted.
            if (is_hole(target->number, hop.to) && !is_there(*target, hop.to)){
                continue;
            }
            if (remember && !target->live){
                const std::map<uint8_t, std::map<int, bool>>::const_iterator doors = m_closed.find(target->number);
                if (doors != m_closed.end()){
                    const std::map<int, bool>::const_iterator door = doors->second.find(hop.to.y * 256 + hop.to.x);
                    if (door != doors->second.end() && !(door->second && abilities.card_key)){
                        in_the_way = true;
                        closed = true;
                    }
                }
            }
            switch (target->number){
            case Maps::ROUTE_5_GATE:
            case Maps::ROUTE_6_GATE:
            case Maps::ROUTE_7_GATE:
            case Maps::ROUTE_8_GATE:
                closed = closed || (!abilities.saffron && !now.live);
                break;
            case Maps::ROUTE_16_GATE_1F:
                closed = closed || (!abilities.bicycle && to.x == 4 && to.y >= 7 && to.y <= 10);
                break;
            case Maps::ROUTE_18_GATE_1F:
                closed = closed || (!abilities.bicycle && to.x == 4 && to.y >= 3 && to.y <= 6);
                break;
            default:
                break;
            }
            if (closed){
                if (!elsewhere){
                    continue;
                }
                cost = 60;
            }
            Tile carried;
            if (hop.way == Way::WALK && carried_off(target->number, to, carried)){
                hop.way = Way::SLIDE;
                hop.to = carried;
                cost = 6;
            }
            if (row != nullptr || elsewhere){
                add(entry.key, node, hop, cost, closed);
            }
        }
    }

    remember = in_the_way;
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
std::string person_label(const Memory& memory, const Person& person){
    std::string ret;
    if (person.item != 0){
        ret = "item ball " + item_name(person.item);
    }else if (person.trainer != 0){
        ret = trainer_name(person.trainer) + " (trainer, person " + to_string(person.number) + ")";
    }else{
        ret = person_name(memory.edition(), person.picture);
        if (person.pokemon != 0){
            //  (Some of them look like an item.)
            ret = "a wild " + BattleBrain::species_by_number(BattleBrain::Generation::RED_BLUE_YELLOW, dex_number(person.pokemon)).name;
        }
        ret = (ret.empty() ? std::string("somebody") : ret) + " (person " + to_string(person.number) + ")";
    }
    return ret;
}
std::string what_is_at(Memory& memory, const MapData& map, Tile place){
    if (const Person* const person = map.person_at(place)){
        return person_label(memory, *person);
    }
    for (const Sign& sign : map.signs){
        if (sign.at == place){
            return "a sign";
        }
    }
    if (map.exit_at(place) != nullptr){
        return "an exit";
    }
    const TilesetRow* const row = tileset(map.tileset);
    if (row != nullptr && std::find(row->counters.begin(), row->counters.end(), map.tile(place)) != row->counters.end()){
        return "a counter";
    }
    if (!map.inside(place)){
        return "the edge of the map";
    }
    switch (map.ground(place)){
    case Ground::FLOOR: return "nothing";
    case Ground::GRASS: return "tall grass";
    case Ground::WATER: return "water";
    case Ground::TREE: return "a tree that CUT takes away";
    case Ground::LOCKED: return "a locked door (CARD KEY)";
    default: return "a wall";
    }
}

std::string draw_map(Memory& memory, const MapData& map, Tile player, bool around){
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
                    is_boulder(memory.edition(), person->picture) ? 'B' :
                    person->trainer != 0 ? 'T' : 'P';
            }else if (map.exit_at(place) != nullptr){
                letter = 'E';
            }else if (std::any_of(map.signs.begin(), map.signs.end(), [&](const Sign& sign){ return sign.at == place; })){
                letter = 'S';
            }else{
                switch (map.ground(place)){
                case Ground::UNKNOWN: letter = '?'; break;
                case Ground::FLOOR: letter = '.'; break;
                case Ground::GRASS: letter = '"'; break;
                case Ground::WATER: letter = '~'; break;
                case Ground::TREE: letter = 'C'; break;
                case Ground::LOCKED: letter = 'L'; break;
                case Ground::WALL:
                    for (const Step step : STEPS){
                        const Step back = step == Step::UP ? Step::DOWN : step == Step::DOWN ? Step::UP : step == Step::LEFT ? Step::RIGHT : Step::LEFT;
                        if (is_ledge(map.tileset, step, map.tile(next_tile(place, back)), tile)){
                            letter = step == Step::LEFT ? '<' : step == Step::RIGHT ? '>' : 'v';
                        }
                    }
                    break;
                }
                const TilesetRow* const about = tileset(map.tileset);
                if (letter == '#' && about != nullptr && std::find(about->counters.begin(), about->counters.end(), tile) != about->counters.end()){
                    letter = '=';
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
        {'@', "the player"}, {'.', "floor"}, {'#', "wall"}, {'"', "tall grass"}, {'~', "water"}, {'C', "tree for CUT"},
        {'L', "locked door"}, {'v', "ledge, only down"}, {'<', "ledge, only left"}, {'>', "ledge, only right"},
        {'=', "counter (talk across it)"}, {'E', "exit"}, {'S', "sign"}, {'P', "person"}, {'T', "trainer"},
        {'i', "item"}, {'B', "boulder"}, {'?', "not known"},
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
    std::string ret = member.species_name + " L" + to_string(member.level) + " " + to_string(member.hp) + "/" + to_string(member.max_hp);
    const std::string status = status_word(member.status);
    return ret + (member.hp == 0 ? " fainted" : status.empty() ? "" : " " + status);
}
std::string type_words(const Member& member){
    using namespace BattleBrain;
    const Species species = species_by_number(Generation::RED_BLUE_YELLOW, member.dex);
    std::string ret = type_name(species.first);
    if (species.second != Type::NONE && species.second != species.first){
        ret += "/" + std::string(type_name(species.second));
    }
    return ret;
}


class RedBlueYellowExpert : public GameExpert{
public:
    RedBlueYellowExpert(GameBus& bus, Edition edition)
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
        uint8_t badges = 0;
        int money = 0;
        std::vector<Stack> bag;
        std::vector<Member> team;
        size_t step = 0;
    };
    Told m_told;

    std::string changes();
    std::string next_step(bool with_hint);
    std::string describe_map(bool whole);
    std::string info(const std::string& what);
    std::string team_words();
    std::string bag_words();
    std::string progress_words();
};

std::string RedBlueYellowExpert::name() const{
    const char* const edition =
        m_memory.edition() == Edition::RED ? "Red" :
        m_memory.edition() == Edition::BLUE ? "Blue" : "Yellow";
    return std::string("Pokemon ") + edition + " (from its memory)";
}

std::string RedBlueYellowExpert::instructions() const{
    std::string ret =
        "The program reads this game's memory: after each action it says where the player is, what is in front, the text on "
        "the screen and the menu with its cursor. Trust that more than the picture. Places are (x, y) on the map: x grows to the "
        "right, y grows down. Use the game's tools (walk_to, talk, choose, battle, heal, ...) instead of single presses: they check "
        "every step in the memory, and walk_to finds the way over many maps, through caves and mazes.\n"
        "The goal: eight badges, the Elite Four, the Hall of Fame. game_info with \"progress\" says the next step of the story; the "
        "program ticks a step off by itself.\n"
        "What goes wrong most often:\n"
        "- Go to a person, sign or thing with talk {\"to\": ...}; it walks there. Read what is said: people give items and open the way.\n"
        "- HMs are used from the party menu, not by pressing A at the thing: field_move does that. Each needs a Pokemon that "
        "knows it and a badge: FLASH Boulder, CUT Cascade, FLY Thunder, STRENGTH Rainbow, SURF Soul. An HM move is never "
        "forgotten again: teach it to one that is not needed for fights.\n"
        "- The bag has 20 places. A full bag means that a gift or an item on the ground is not taken: use clean_bag or sell. Key items "
        "cannot be thrown away; the PC in a Pokemon Center keeps items. Keep up to 6 Pokemon in the team; later ones go to the PC, and "
        "a full box (20) catches nothing more until another box is chosen at the PC.\n"
        "- The first Pokemon of the team fights first: choose [\"START\", \"POKeMON\", \"name\", \"SWITCH\", \"other name\"] changes the order. "
        "Save now and then: choose [\"START\", \"SAVE\", \"YES\"].\n"
        "- Heal in every Pokemon Center you pass: the player comes back there when all have fainted, with half of the money.\n"
        "- A Pokemon learns a fifth move only in place of another one: choose by power and type.\n"
        "- S.S. Anne (Vermilion City) leaves for good after the captain gave HM01 (CUT) and the player walks off: take what you want first.\n"
        "- The guards at the gates of Saffron City want a drink: FRESH WATER, SODA POP or LEMONADE from the machines on the roof of the "
        "Celadon Mart. Until then go around: the Underground Path north-south from Route 5 to 6, west-east from Route 8 to 7.\n"
        "- Ghosts in the Pokemon Tower cannot be fought without the SILPH SCOPE (from Giovanni under the Game Corner of Celadon City: a "
        "switch behind the poster, and the LIFT KEY of a Rocket on B4F).\n"
        "- The POKE FLUTE (from Mr. Fuji after the tower) wakes the two SNORLAX: item use next to them.\n"
        "- Safari Zone (Fuchsia City): 500 steps for $500. The farthest corner has HM03 (SURF) in the secret house, and the GOLD TEETH "
        "lie in the west; the warden in the city gives HM04 (STRENGTH) for them. walk_to takes the shortest way.\n"
        "- Gyms with a trick: Vermilion has two switches in trash cans (the program says in which: talk with its x and y); Cinnabar's door needs the SECRET KEY from the "
        "Pokemon Mansion; Viridian opens after seven badges.\n"
        "- Silph Co: the CARD KEY lies on 5F and opens the doors. The teleport tiles are on the map as exits, and walk_to uses them.\n"
        "- Victory Road: push boulders onto the switches with field_move \"strength\" (it can work out the pushes). Strength is off again "
        "after every change of the map; a boulder that is stuck is back after leaving and coming back.\n"
        "- Type chart of this generation: Psychic is weak only to Bug, and Ghost moves do nothing to it; Special is one stat.\n";
    if (m_memory.edition() == Edition::YELLOW){
        ret +=
            "- Yellow: Pikachu walks behind the player and refuses the THUNDER STONE. It is weak against Brock: catch a MANKEY (Route 22) or a "
            "NIDORAN, or raise a BUTTERFREE. BULBASAUR, CHARMANDER and SQUIRTLE are gifts on the way.\n";
    }
    return ret;
}

std::vector<PlayTool> RedBlueYellowExpert::tools() const{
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
        "Pokemon: walks to a place by the shortest way that is open, around walls and people and over other maps, and uses exits, CUT and "
        "SURF on the way when the team can. Give \\\"to\\\" (a map such as \\\"Pewter City\\\" or \\\"Pokemon Center\\\", a person, sign or item of this map, "
        "\\\"outside\\\", or north, south, west, east for the next map that way) or x and y on this map. It stops when something happens, "
        "and after about a minute: call it again to go on.",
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
        "\\\"how many\\\". Texts in between are read. At the title screen: [\\\"START\\\", \\\"NEW GAME\\\"].",
        object("\"entries\":{\"type\":\"array\",\"items\":{\"type\":\"string\"},\"description\":\"The words, in order.\"}", "\"entries\""),
        false
    });
    ret.push_back(PlayTool{
        "battle",
        "Pokemon: fights the battle that runs. win: the program picks the best move each turn, switches when the one in front faints, and "
        "stops when it is over, when the HP get low, or at a question (a new move). run: flees from a wild Pokemon. catch: weakens "
        "it and throws balls (in the Safari Zone: just throws). move, switch, item: one turn of your own choice.",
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
        "Pokemon: uses, teaches (TM, HM) or tosses an item from the bag, outside of battles. A bicycle, repel, fishing rod or flute needs "
        "no \\\"on\\\". When a fifth move is learned, \\\"forget\\\" names the move that goes; without it the program asks.",
        object(
            "\"what\":{\"type\":\"string\",\"enum\":[\"use\",\"teach\",\"toss\"]}," + words("item", "Its name: \\\"POTION\\\", \\\"HM01\\\".") + "," +
            words("on", "The Pokemon.") + "," + words("forget", "The move that is forgotten for the new one.") + "," + number("count", "For toss (default 1)."),
            "\"what\",\"item\""
        ),
        false
    });
    ret.push_back(PlayTool{
        "shop",
        "Pokemon: buys or sells at a clerk. Go into the mart first; the program walks to the counter. In the Celadon Mart say which clerk "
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
        "Pokemon: uses a move outside of battles from the party menu: cut, surf (both at what is in front), flash, dig, teleport, fly (with \\\"to\\\", a "
        "town that was visited) or strength. strength with x and y of a boulder and to_x and to_y pushes it there; with a direction it "
        "pushes the boulder in front that way once; alone it only switches it on.",
        object(
            "\"move\":{\"type\":\"string\",\"enum\":[\"cut\",\"surf\",\"flash\",\"strength\",\"fly\",\"dig\",\"teleport\"]}," + words("to", "For fly: the town.") + "," +
            words("direction", "For strength: up, down, left or right.") + "," + number("x", "Of the boulder.") + "," + number("y", "Of the boulder.") + "," +
            number("to_x", "Where it has to be.") + "," + number("to_y", "Where it has to be."), "\"move\""
        ),
        false
    });
    ret.push_back(PlayTool{
        "elevator",
        "Pokemon: in an elevator, chooses a floor (\\\"5F\\\", \\\"B4F\\\") and gets out there.",
        object(words("floor", "The floor."), "\"floor\""),
        false
    });
    ret.push_back(PlayTool{
        "clean_bag",
        "Pokemon: makes room in the bag (20 places): tosses the items that are named, or, without names, the two stacks that are worth least. "
        "Never key items, HMs or good balls.",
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

std::string RedBlueYellowExpert::next_step(bool with_hint){
    const std::vector<StoryStep>& steps = RedBlueYellow::story();
    const size_t at = story_step(m_memory.story());
    if (at >= steps.size()){
        return "The Hall of Fame is reached.";
    }
    const StoryStep& step = steps[at];
    const bool other = m_memory.edition() == Edition::YELLOW && step.hint_yellow != nullptr;
    return std::string("Next: ") + step.title + "." + (with_hint ? " " + std::string(other ? step.hint_yellow : step.hint) : "");
}

std::string RedBlueYellowExpert::changes(){
    Told now;
    now.there = true;
    now.badges = m_memory.badges();
    now.money = m_memory.money();
    now.bag = m_memory.bag();
    now.team = m_memory.team();
    now.step = story_step(m_memory.story());
    const Told before = std::move(m_told);
    m_told = now;
    if (!before.there){
        return next_step(true);
    }

    std::vector<std::string> parts;
    for (int c = 0; c < 8; c++){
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
            parts.push_back(now.team[c].species_name + " joined the team");
        }else if (now.team[c].dex == before.team[c].dex && now.team[c].level > before.team[c].level){
            parts.push_back(now.team[c].species_name + " is level " + to_string(now.team[c].level));
        }else if (now.team[c].dex != before.team[c].dex && now.team.size() == before.team.size() && now.team[c].nickname != before.team[c].nickname){
            parts.push_back(before.team[c].species_name + " is now " + now.team[c].species_name);
        }
    }
    std::string ret;
    for (const std::string& part : parts){
        ret += (ret.empty() ? "New: " : ", ") + part;
    }
    ret += ret.empty() ? "" : ".";
    if (now.bag.size() >= BAG_PLACES && before.bag.size() < BAG_PLACES){
        ret += std::string(ret.empty() ? "" : " ") + "The bag is full (20 places): clean_bag makes room.";
    }
    if (now.step != before.step){
        ret += std::string(ret.empty() ? "" : " ") + next_step(true);
    }
    return ret;
}

std::string RedBlueYellowExpert::sees(){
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
        std::string ret = m_memory.battle() == 2 ? "Battle with a trainer (" + trainer_name(m_memory.read8(m_memory.at().wTrainerClass)) + ")" : "Battle with a wild Pokemon";
        if (foe.dex != 0 && foe.max_hp > 0){
            ret += ": " + short_member(foe) + " (" + type_words(foe) + ")";
        }
        if (m_memory.safari_battle()){
            ret += ". Safari balls: " + to_string(m_memory.read8(m_memory.at().wNumSafariBalls)) + ".";
        }else if (own.dex != 0 && own.max_hp > 0){
            ret += "; yours: " + short_member(own) + ".";
        }
        return ret + (words.empty() ? "" : "\n" + words);
    }

    m_world.update();
    const MapData& map = m_world.live();
    const Tile player = m_memory.player();
    const Step facing = m_memory.facing();
    std::string ret = map_name(map.number) + " " + place_words(player) + ", facing " + step_word(facing);
    std::string front = what_is_at(m_memory, map, next_tile(player, facing));
    if (front == "a counter"){
        const Person* const person = map.person_at(next_tile(next_tile(player, facing), facing));
        front = person == nullptr ? front : person_label(m_memory, *person) + " behind a counter";
    }
    ret += ", in front: " + front + ".";
    if (m_memory.surfing()){
        ret += " Surfing.";
    }else if (m_memory.biking()){
        ret += " On the bicycle.";
    }
    if (m_memory.happened(Event::IN_SAFARI_ZONE)){
        ret += " Safari: " + to_string(m_memory.read16_big(m_memory.at().wSafariSteps)) + " steps and " +
            to_string(m_memory.read8(m_memory.at().wNumSafariBalls)) + " balls left.";
    }
    if (map.number == Maps::VERMILION_GYM && !m_memory.happened(Event::SECOND_LOCK_OPENED)){
        const bool second = m_memory.happened(Event::FIRST_LOCK_OPENED);
        const int can = m_memory.read8(second ? m_memory.at().wSecondLockTrashCanIndex : m_memory.at().wFirstLockTrashCanIndex);
        if (can < 15){
            ret += std::string(" The ") + (second ? "second" : "first") + " switch is in the trash can at " + place_words(Tile{1 + can / 3 * 2, 7 + can % 3 * 2}) + ".";
        }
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

std::string RedBlueYellowExpert::advice(){
    m_memory.fresh();
    if (!m_memory.in_game()){
        return "Start with choose [\"START\", \"CONTINUE\"], or \"NEW GAME\" if there is no saved game.";
    }
    std::string ret = next_step(true);
    int hp = 0;
    int max_hp = 0;
    for (const Member& member : m_memory.team()){
        hp += member.hp;
        max_hp += member.max_hp;
    }
    if (max_hp > 0 && hp * 2 < max_hp){
        ret += " The team is weak: heal first.";
    }
    if (m_memory.bag().size() >= BAG_PLACES){
        ret += " The bag is full: clean_bag makes room.";
    }
    return ret;
}

std::string RedBlueYellowExpert::describe_map(bool whole){
    m_world.update();
    const MapData& map = m_world.live();
    const Tile player = m_memory.player();
    std::string ret = map_name(map.number) + ", the player at " + place_words(player) + ".\n";
    ret += draw_map(m_memory, map, player, !whole);
    //  Exits, those to the same map together.
    std::vector<std::pair<std::string, std::string>> exits;
    for (const Exit& exit : map.exits){
        uint8_t leads = exit.map;
        if (leads == Maps::LAST_MAP){
            leads = m_memory.read8(m_memory.at().wLastMap);
        }
        std::string to = map_name(leads);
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
            beside += (beside.empty() ? "\nNext to it: " : ", ") + std::string(sides[c]) + " " + map_name(map.connections[c].map);
        }
    }
    ret += beside + (beside.empty() ? "" : ".");
    std::string people;
    for (const Person& person : map.people){
        if (!person.gone){
            people += (people.empty() ? "\nHere: " : ", ") + person_label(m_memory, person) + " " + place_words(person.at) + (person.walks ? " walking" : "");
        }
    }
    ret += people + (people.empty() ? "" : ".");
    for (size_t c = 0; c < map.signs.size(); c++){
        ret += (c == 0 ? "\nSigns: " : ", ") + to_string(c + 1) + " " + place_words(map.signs[c].at);
    }
    ret += map.signs.empty() ? "" : ".";
    if (!m_world.knows_the_world()){
        ret += "\n(This emulator does not give the program the cartridge: only what is on the screen is known, and walk_to only finds ways there.)";
    }
    return ret;
}

std::string RedBlueYellowExpert::team_words(){
    std::string ret = "Team:";
    const std::vector<Member> team = m_memory.team();
    for (size_t c = 0; c < team.size(); c++){
        const Member& member = team[c];
        ret += "\n" + to_string(c + 1) + ". " + member.name() + " L" + to_string(member.level) + " (" + type_words(member) + ") HP " +
            to_string(member.hp) + "/" + to_string(member.max_hp);
        const std::string status = status_word(member.status);
        ret += status.empty() ? "" : " " + status;
        ret += ", Attack " + to_string(member.attack) + ", Defense " + to_string(member.defense) + ", Speed " + to_string(member.speed) +
            ", Special " + to_string(member.special) + ". Moves:";
        for (size_t m = 0; m < member.moves.size(); m++){
            const BattleBrain::Move move = BattleBrain::move_by_number(BattleBrain::Generation::RED_BLUE_YELLOW, member.moves[m].number);
            ret += (m == 0 ? " " : ", ") + move.name + " (" + BattleBrain::type_name(move.type) +
                (move.power > 0 ? " " + to_string(move.power) : std::string()) + ", PP " + to_string(member.moves[m].pp) + ")";
        }
        ret += ".";
    }
    if (team.empty()){
        ret += " no Pokemon yet.";
    }
    const int boxed = m_memory.read8(m_memory.at().wBoxCount);
    ret += "\nIn the PC's box " + to_string((m_memory.read8(m_memory.at().wCurrentBoxNum) & 0x7f) + 1) + ": " + to_string(std::min(boxed, 20)) + " of 20. Species caught: " +
        to_string(m_memory.species_owned()) + ".";
    return ret;
}
std::string RedBlueYellowExpert::bag_words(){
    const std::vector<Stack> bag = m_memory.bag();
    std::string ret = "Bag (" + to_string(bag.size()) + " of 20 places):";
    for (size_t c = 0; c < bag.size(); c++){
        ret += (c == 0 ? " " : ", ") + item_name(bag[c].item) + (is_key_item(bag[c].item) ? "" : " x" + to_string(bag[c].count));
    }
    ret += bag.empty() ? " empty." : ".";
    ret += " Money: $" + to_string(m_memory.money()) + ".";
    const int coins = m_memory.coins();
    return ret + (coins > 0 ? " Coins: " + to_string(coins) + "." : "");
}
std::string RedBlueYellowExpert::progress_words(){
    const std::vector<StoryStep>& steps = RedBlueYellow::story();
    const StoryState state = m_memory.story();
    const size_t at = story_step(state);
    std::string badges;
    for (int c = 0; c < 8; c++){
        if (state.badge(c)){
            badges += (badges.empty() ? "" : ", ") + badge_name(c);
        }
    }
    std::string ret = "Badges: " + (badges.empty() ? std::string("none") : badges) + ".\n";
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
std::string RedBlueYellowExpert::info(const std::string& what){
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

PlayResult RedBlueYellowExpert::run(const PlayCall& call, PlayConsole& console){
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


bool RedBlueYellow::find_edition(GameBus& bus, const CartridgeHeader& header, Edition& edition){
    if (!header.game_boy || header.destination == 0){
        return false;
    }
    const auto begins = [&](const char* title){
        return header.title.compare(0, std::string(title).size(), title) == 0;
    };
    if (begins("POKEMON RED")){
        edition = Edition::RED;
    }else if (begins("POKEMON BLUE")){
        edition = Edition::BLUE;
    }else if (begins("POKEMON YEL")){
        edition = Edition::YELLOW;
    }else{
        return false;
    }
    //  The French, German, Italian and Spanish editions have the same titles,
    //  but other addresses: two places of the program tell them apart.
    const CartridgePlaces& places = cartridge_places(edition);
    const auto is = [&](uint16_t address, const std::vector<uint8_t>& bytes){
        return bus.read(address, bytes.size()) == bytes;
    };
    const auto low = [](uint16_t value){ return (uint8_t)(value & 0xff); };
    const auto high = [](uint16_t value){ return (uint8_t)(value >> 8); };
    return
        is(places.loop, {0xcd, low(places.frame), high(places.frame)}) &&
        is(places.menu_input, {0xaf, 0xea, low(places.shaking), high(places.shaking)});
}

std::unique_ptr<GameExpert> make_red_blue_yellow_expert(GameBus& bus, const CartridgeHeader& header){
    using namespace RedBlueYellow;
    Edition edition = Edition::RED;
    if (!find_edition(bus, header, edition)){
        return nullptr;
    }
    return std::make_unique<RedBlueYellowExpert>(bus, edition);
}


}
}
}
