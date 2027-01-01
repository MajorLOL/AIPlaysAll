/*  Game Boy Story Generator: the model of Pokemon Red, Blue and Yellow
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The thread that the game runs in, its frames, its memory, and what is there
 *  to try out one part of it.
 *
 */

#include <math.h>
#include <string.h>
#include <algorithm>
#include <ostream>
#include <stdexcept>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "Model_Gen1.h"

namespace GBStoryGen{
namespace Gen1{

using PokemonAutomation::ImageRGB32;
using PokemonAutomation::ImageViewRGB32;
using namespace PokemonAutomation::AIPlaysAll::ClaudePlays;

namespace{

const int WORK_FROM = 0xc000;
const int WORK_BYTES = 0x2000;
const int HIGH_FROM = 0xff80;
const int HIGH_BYTES = 0x80;
const char KEPT[] = "AIPlaysAll Gen1 1";

uint8_t keys_of(const std::vector<std::string>& buttons){
    uint8_t keys = 0;
    for (const std::string& button : buttons){
        keys = (uint8_t)(keys | (
            button == "A" ? KEY_A : button == "B" ? KEY_B :
            button == "START" ? KEY_START : button == "SELECT" ? KEY_SELECT :
            button == "UP" ? KEY_UP : button == "DOWN" ? KEY_DOWN :
            button == "LEFT" ? KEY_LEFT : button == "RIGHT" ? KEY_RIGHT : 0
        ));
    }
    return keys;
}

void add(std::string& out, const void* from, size_t bytes){
    out.append((const char*)from, bytes);
}
bool get(const std::string& in, size_t& place, void* to, size_t bytes){
    if (place + bytes > in.size()){
        return false;
    }
    memcpy(to, in.data() + place, bytes);
    place += bytes;
    return true;
}

}

//  The letters of the game as ours, for what the model tells.
std::string plain_letters(const uint8_t* from, size_t most);
std::string plain_letters(const uint8_t* from, size_t most){
    std::string text;
    for (size_t c = 0; c < most && from[c] != 0x50; c++){
        const uint8_t letter = from[c];
        if (letter >= 0x80 && letter <= 0x99){
            text += (char)('A' + (letter - 0x80));
        }else if (letter >= 0xa0 && letter <= 0xb9){
            text += (char)('a' + (letter - 0xa0));
        }else if (letter >= 0xf6){
            text += (char)('0' + (letter - 0xf6));
        }else{
            switch (letter){
            case 0x7f: text += ' '; break;
            case 0xba: text += 'e'; break;
            case 0xe0: text += '\''; break;
            case 0xe1: text += "PK"; break;
            case 0xe2: text += "MN"; break;
            case 0xe3: text += '-'; break;
            case 0xe6: text += '?'; break;
            case 0xe7: text += '!'; break;
            case 0xe8: text += '.'; break;
            case 0xef: text += "(m)"; break;
            case 0xf5: text += "(f)"; break;
            case 0xf3: text += '/'; break;
            case 0xf4: text += ','; break;
            case 0x54: text += "POKe"; break;
            default: text += '_'; break;
            }
        }
    }
    return text;
}


// ---------------------------------------------------------------------------
//  Beginning and end
// ---------------------------------------------------------------------------

Game::Game(const std::string& checkout, const std::string& edition, uint32_t seed)
    : m_source(checkout, edition)
    , m_edition(edition)
    , m_ram(0x10000, 0)
    , m_save(std::make_shared<const std::vector<uint8_t>>(0x8000, (uint8_t)0xff))
    , m_seed(seed * 0x9e3779b97f4a7c15ull + 0x632be59bd9b4e019ull)
{
#define GEN1_NAME(name) name = m_source.has(#name) ? m_source.label(#name).address : 0;
#include "Model_Gen1_Names.h"
#undef GEN1_NAME
    m_own.random = m_seed;
    write_cartridge();
    read_names();
    add_scripts();

    m_quiet.ram.assign(0x10000, 0);
    m_game_runs = true;
    m_thread = std::thread([this]{ thread(); });
    std::unique_lock<std::mutex> lock(m_lock);
    m_turn.wait(lock, [this]{ return !m_game_runs; });
}
Game::~Game(){
    order(Leave::QUIT);
    m_thread.join();
}

//  The header, and the first bytes of the two places by which the program tells
//  that it knows this edition: the loop of the map calls DelayFrame, the one of
//  the menus clears wPartyMenuAnimMonEnabled.
void Game::write_cartridge(){
    const std::string title = "POKEMON " + std::string(
        m_edition == "Red" ? "RED" : m_edition == "Blue" ? "BLUE" : "YELLOW"
    );
    for (int c = 0; c < 16; c++){
        m_source.put_byte(0, 0x134 + c, c < (int)title.size() ? title[(size_t)c] : 0);
    }
    if (m_source.yellow()){
        m_source.put_byte(0, 0x143, 0x80);          //  For the Game Boy Color too
    }
    m_source.put_byte(0, 0x146, 0x03);
    m_source.put_byte(0, 0x147, m_source.yellow() ? 0x1b : 0x13);
    m_source.put_byte(0, 0x148, 0x05);
    m_source.put_byte(0, 0x149, 0x03);
    m_source.put_byte(0, 0x14a, 0x01);
    m_source.put_byte(0, 0x14b, 0x33);
    int sum = 0;
    for (int c = 0x134; c < 0x14d; c++){
        sum = sum - m_source.rom(0, c) - 1;
    }
    m_source.put_byte(0, 0x14d, sum & 0xff);

    const int loop = m_source.at("OverworldLoop");
    const int wait = m_source.at("DelayFrame");
    m_source.put_byte(0, loop, 0xcd);
    m_source.put_byte(0, loop + 1, wait & 0xff);
    m_source.put_byte(0, loop + 2, wait >> 8);
    const int menus = m_source.at("HandleMenuInput");
    m_source.put_byte(0, menus, 0xaf);
    m_source.put_byte(0, menus + 1, 0xea);
    m_source.put_byte(0, menus + 2, wPartyMenuAnimMonEnabled & 0xff);
    m_source.put_byte(0, menus + 3, wPartyMenuAnimMonEnabled >> 8);
}

void Game::read_names(){
    const auto list = [&](const char* label, int count){
        std::vector<std::string> names(1);
        Label from = m_source.label(label);
        for (int c = 0; c < count; c++){
            uint8_t name[32];
            int length = 0;
            for (; length < 31; length++){
                name[length] = m_source.rom(from, length);
                if (name[length] == 0x50){
                    break;
                }
            }
            name[31] = 0x50;
            names.push_back(plain_letters(name, 31));
            from.address += length + 1;
        }
        return names;
    };
    m_item_names = list("ItemNames", 0x61);
    m_move_names = list("MoveNames", 165);
    m_trainer_names = list("TrainerNames", 47);
    //  The maps by the names of their headers ("PalletTown_h"), and who of them has
    //  trainers that look out for the player.
    const Label headers = m_source.label("MapHeaderPointers");
    const Label banks = m_source.label("MapHeaderBanks");
    for (int map = 0; map < 0xf8; map++){
        const std::string& header = m_source.name_at(m_source.rom(banks, map), m_source.rom16(headers, map * 2));
        if (header.size() < 3){
            continue;
        }
        const std::string name = header.substr(0, header.size() - 2);
        m_map_names[map] = name;
        for (const std::string& after : m_source.names_after(name + "_Script")){
            if (after.find("TrainerHeaders") != std::string::npos){
                m_map_trainers[map] = after;
                break;
            }
        }
    }
    m_species_names.resize(1);
    const Label species = m_source.label("MonsterNames");
    for (int c = 0; c < 190; c++){
        uint8_t name[10];
        for (int l = 0; l < 10; l++){
            name[l] = m_source.rom(species, c * 10 + l);
        }
        m_species_names.push_back(plain_letters(name, 10));
    }
}


// ---------------------------------------------------------------------------
//  The thread
// ---------------------------------------------------------------------------

void Game::thread(){
    for (;;){
        try{
            if (m_own.in_game){
                overworld();
            }else{
                title();
            }
        }catch (Leave why){
            if (why == Leave::QUIT){
                break;
            }
            if (why == Leave::RESET){
                const uint64_t count = m_own.frames;
                const uint64_t luck = m_own.random;
                m_own = Own();
                m_own.frames = count;
                m_own.random = luck;
                std::fill(m_ram.begin() + WORK_FROM, m_ram.end(), (uint8_t)0);
            }else{
                std::copy(m_quiet.ram.begin() + WORK_FROM, m_quiet.ram.end(), m_ram.begin() + WORK_FROM);
                m_save = m_quiet.save;
                m_own = m_quiet.own;
            }
        }catch (const std::exception& problem){
            m_fault = problem.what();
            m_fault += " (" + describe() + ")";
            break;
        }
    }
    std::lock_guard<std::mutex> lock(m_lock);
    m_gone = true;
    m_game_runs = false;
    m_turn.notify_all();
}

void Game::run_frames(uint8_t keys, uint64_t count){
    if (count == 0){
        return;
    }
    if (m_is_quiet){
        take_quiet();
    }
    if (m_quiet.held.empty() || m_quiet.held.back().first != keys){
        m_quiet.held.emplace_back(keys, 0);
    }
    m_quiet.held.back().second += (uint32_t)count;
    std::unique_lock<std::mutex> lock(m_lock);
    if (!m_gone){
        m_keys = keys;
        m_frames_left = count;
        m_game_runs = true;
        m_turn.notify_all();
        m_turn.wait(lock, [this]{ return !m_game_runs; });
    }
    if (m_gone){
        throw std::runtime_error("The model of the game stopped: " + m_fault);
    }
}
void Game::order(Leave what){
    std::unique_lock<std::mutex> lock(m_lock);
    if (m_gone){
        return;
    }
    m_order = what;
    m_ordered = true;
    m_frames_left = 0;
    m_game_runs = true;
    m_turn.notify_all();
    m_turn.wait(lock, [this]{ return !m_game_runs; });
}

//  One picture. Everything that waits, waits here.
void Game::frame(){
    while (m_frames_left == 0){
        std::unique_lock<std::mutex> lock(m_lock);
        m_game_runs = false;
        m_turn.notify_all();
        m_turn.wait(lock, [this]{ return m_game_runs; });
        if (m_ordered){
            m_ordered = false;
            throw m_order;
        }
    }
    m_frames_left--;
    m_own.frames++;
    //  The VBlank of the game.
    ram(hJoyInput) = m_keys;
    if (ram(hFrameCounter)){
        ram(hFrameCounter)--;
    }
    random();
    if (ram(wIgnoreInputCounter) && --ram(wIgnoreInputCounter) == 0){
        //  After a warp the keys do nothing for half a second.
        set_bit(wStatusFlags5, "BIT_UNKNOWN_5_1", false);
        set_bit(wStatusFlags5, "BIT_UNKNOWN_5_2", false);
        if (bit(wStatusFlags5, "BIT_DISABLE_JOYPAD")){
            set_bit(wStatusFlags5, "BIT_DISABLE_JOYPAD", false);
            ram(hJoyPressed) = 0;
            ram(hJoyHeld) = 0;
        }
    }
    if (m_own.in_game && !ram(wPlayTimeMaxed)){
        if (++ram(wPlayTimeFrames) == 60){
            ram(wPlayTimeFrames) = 0;
            if (++ram(wPlayTimeSeconds) == 60){
                ram(wPlayTimeSeconds) = 0;
                if (++ram(wPlayTimeMinutes) == 60){
                    ram(wPlayTimeMinutes) = 0;
                    if (++ram(wPlayTimeHours) == 0xff){
                        ram(wPlayTimeMaxed) = 0xff;
                    }
                }
            }
        }
    }
}

uint8_t Game::random(){
    uint64_t& x = m_own.random;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    ram(hRandomAdd) = (uint8_t)(x >> 24);
    ram(hRandomSub) = (uint8_t)(x >> 40);
    return ram(hRandomAdd);
}

void Game::take_quiet(){
    std::copy(m_ram.begin() + WORK_FROM, m_ram.begin() + WORK_FROM + WORK_BYTES, m_quiet.ram.begin() + WORK_FROM);
    std::copy(m_ram.begin() + HIGH_FROM, m_ram.end(), m_quiet.ram.begin() + HIGH_FROM);
    m_quiet.save = m_save;
    m_quiet.own = m_own;
    m_quiet.held.clear();
}

std::string Game::keep() const{
    //  At a quiet moment the memory itself; else the last one, and the keys.
    const std::vector<uint8_t>& memory = m_is_quiet ? m_ram : m_quiet.ram;
    const Own& own = m_is_quiet ? m_own : m_quiet.own;
    const std::vector<uint8_t>& save = *(m_is_quiet ? m_save : m_quiet.save);
    std::string out(KEPT);
    out += m_edition;
    out += '\n';
    add(out, &own, sizeof(own));
    add(out, memory.data() + WORK_FROM, (size_t)WORK_BYTES);
    add(out, memory.data() + HIGH_FROM, (size_t)HIGH_BYTES);
    add(out, save.data(), save.size());
    const uint32_t count = m_is_quiet ? 0 : (uint32_t)m_quiet.held.size();
    add(out, &count, sizeof(count));
    for (uint32_t c = 0; c < count; c++){
        const uint32_t both[2] = {m_quiet.held[c].first, m_quiet.held[c].second};
        add(out, both, sizeof(both));
    }
    return out;
}
bool Game::go_on_from(const std::string& state){
    const std::string head = std::string(KEPT) + m_edition + "\n";
    if (state.compare(0, head.size(), head) != 0){
        return false;
    }
    size_t place = head.size();
    Quiet quiet;
    quiet.ram.assign(0x10000, 0);
    std::vector<uint8_t> save(0x8000);
    uint32_t count = 0;
    if (!get(state, place, &quiet.own, sizeof(quiet.own)) ||
        !get(state, place, quiet.ram.data() + WORK_FROM, (size_t)WORK_BYTES) ||
        !get(state, place, quiet.ram.data() + HIGH_FROM, (size_t)HIGH_BYTES) ||
        !get(state, place, save.data(), save.size()) ||
        !get(state, place, &count, sizeof(count))
    ){
        return false;
    }
    std::vector<std::pair<uint8_t, uint32_t>> held;
    for (uint32_t c = 0; c < count; c++){
        uint32_t both[2];
        if (!get(state, place, both, sizeof(both))){
            return false;
        }
        held.emplace_back((uint8_t)both[0], both[1]);
    }
    quiet.save = std::make_shared<const std::vector<uint8_t>>(std::move(save));
    m_quiet = std::move(quiet);
    order(Leave::GO_ON);
    std::ostream* const stream = m_trace;
    m_trace = nullptr;
    for (const auto& keys : held){
        run_frames(keys.first, keys.second);
    }
    m_trace = stream;
    return true;
}


// ---------------------------------------------------------------------------
//  The console and the memory
// ---------------------------------------------------------------------------

const PadLayout& Game::layout() const{ return game_boy_layout(); }
void Game::hold(const PadInput& input, std::chrono::milliseconds duration){
    run_frames(keys_of(input.buttons), (uint64_t)llround((double)duration.count() * 59.7275 / 1000.));
}
void Game::mash(const std::string& button, std::chrono::milliseconds duration){
    PadInput input;
    input.buttons = {button};
    for (int64_t left = duration.count(); left > 0; left -= 200){
        hold(input, std::chrono::milliseconds(100));
        wait(std::chrono::milliseconds(100));
    }
}
void Game::wait(std::chrono::milliseconds duration){ hold(PadInput(), duration); }
bool Game::screen(const std::function<void(const ImageViewRGB32&)>& use){
    const ImageRGB32 picture(160, 144);
    use(picture);
    return true;
}
std::string Game::read_text(const ImageViewRGB32&){ return std::string(); }

void Game::reset(){
    order(Leave::RESET);
}

std::vector<uint8_t> Game::read(uint32_t address, size_t bytes){
    std::vector<uint8_t> out(bytes, 0);
    if (m_own.view_old && address < (uint32_t)wTileMap + 360 && address + bytes > (uint32_t)wTileMap){
        tiles();
    }
    for (size_t c = 0; c < bytes; c++){
        const uint32_t place = address + (uint32_t)c;
        if (place < 0x4000){
            out[c] = m_source.rom(0, (int)place);
        }else if (place < 0x8000){
            out[c] = m_source.rom(ram(hLoadedROMBank), (int)place);
        }else if (place >= 0xe000 && place < 0xfe00){
            out[c] = m_ram[place - 0x2000];
        }else if (place < 0x10000){
            out[c] = m_ram[place];
        }
    }
    return out;
}
std::vector<uint8_t> Game::read_bank(uint16_t bank, uint16_t address, size_t bytes){
    std::vector<uint8_t> out(bytes, 0);
    for (size_t c = 0; c < bytes; c++){
        const int place = address + (int)c;
        if (place < 0x8000){
            out[c] = m_source.rom(bank, place);
        }else if (place >= 0xa000 && place < 0xc000){
            const size_t at = (size_t)bank * 0x2000 + (size_t)(place - 0xa000);
            out[c] = at < m_save->size() ? (*m_save)[at] : (uint8_t)0xff;
        }else{
            out[c] = ram(place);
        }
    }
    return out;
}


// ---------------------------------------------------------------------------
//  Small things
// ---------------------------------------------------------------------------

int Game::c(const char* name) const{
    const auto found = m_constants.find(name);
    if (found != m_constants.end()){
        return found->second;
    }
    const int value = m_source.constant(name);
    m_constants.emplace(name, value);
    return value;
}
void Game::note(const std::string& what){
    if (m_trace){
        *m_trace << "[" << m_own.frames << "] " << what << "\n";
    }
}
void Game::copy_name(int address, const std::vector<uint8_t>& name, int length){
    for (int c = 0; c < length; c++){
        ram(address + c) = c < (int)name.size() ? name[(size_t)c] : (uint8_t)0x50;
    }
}
std::string Game::name_in(int address) const{
    return plain_letters(m_ram.data() + address, 20);
}
void Game::set_buffer(int address, const std::string& text){
    const std::vector<uint8_t> name = m_source.letters(text);
    for (size_t c = 0; c < name.size() && c < 19; c++){
        ram(address + (int)c) = name[c];
    }
    ram(address + (int)std::min<size_t>(name.size(), 19)) = 0x50;
}

const std::string& Game::item_name(int item){
    static thread_local std::string machine;
    const int first_hm = c("HM01");
    if (item >= first_hm){
        const int first_tm = c("TM01");
        const int number = item >= first_tm ? item - first_tm + 1 : item - first_hm + 1;
        machine = item >= first_tm ? "TM" : "HM";
        machine += (char)('0' + number / 10);
        machine += (char)('0' + number % 10);
        return machine;
    }
    return m_item_names[(size_t)item < m_item_names.size() ? (size_t)item : 0];
}
const std::string& Game::move_name(int move){
    return m_move_names[(size_t)move < m_move_names.size() ? (size_t)move : 0];
}
const std::string& Game::species_name(int species){
    return m_species_names[(size_t)species < m_species_names.size() ? (size_t)species : 0];
}
const std::string& Game::trainer_name(int trainer){
    return m_trainer_names[(size_t)trainer < m_trainer_names.size() ? (size_t)trainer : 0];
}
int Game::price_of(int item){
    const int first_hm = c("HM01");
    if (item >= first_hm){
        const int first_tm = c("TM01");
        if (item < first_tm){
            return 0;
        }
        //  Two TMs in one byte, in thousands.
        const int number = item - first_tm;
        const uint8_t both = m_source.rom(m_source.label("TechnicalMachinePrices"), number / 2);
        return (number % 2 == 0 ? both >> 4 : both & 0x0f) * 1000;
    }
    const Label prices = m_source.label("ItemPrices");
    int price = 0;
    for (int b = 0; b < 3; b++){
        const uint8_t two = m_source.rom(prices, (item - 1) * 3 + b);
        price = price * 100 + (two >> 4) * 10 + (two & 0x0f);
    }
    return price;
}
int Game::dex_of(int species) const{
    return m_source.rom(m_source.label("PokedexOrder"), species - 1);
}
int Game::move_of_machine(int item) const{
    const int first_hm = c("HM01");
    if (item < first_hm){
        return 0;
    }
    const int first_tm = c("TM01");
    //  The 50 TMs, then the HMs.
    const int number = item >= first_tm ? item - first_tm : 50 + item - first_hm;
    return number < 55 ? m_source.rom(m_source.label("TechnicalMachines"), number) : 0;
}
bool Game::is_key_item(int item) const{
    if (item >= c("HM01")){
        return item < c("TM01");
    }
    const uint8_t eight = m_source.rom(m_source.label("KeyItemFlags"), (item - 1) / 8);
    return ((eight >> ((item - 1) % 8)) & 1) != 0;
}


//  --- The bag and the box of things

int Game::count_of(int item) const{
    for (int at = wBagItems; ram(at) != 0xff && at < wBagItems + 42; at += 2){
        if (ram(at) == item){
            return ram(at + 1);
        }
    }
    return 0;
}
bool Game::add_to(int list, int most, int item, int count){
    int at = list + 1;
    for (; ram(at) != 0xff && at < list + 1 + most * 2; at += 2){
        if (ram(at) == item){
            const int sum = ram(at + 1) + count;
            if (sum <= 99){
                ram(at + 1) = (uint8_t)sum;
                return true;
            }
            //  The rest goes to a place of its own.
            if (ram(list) >= most){
                return false;
            }
            ram(at + 1) = 99;
            count = sum - 99;
        }
    }
    if (ram(list) >= most){
        return false;
    }
    ram(at) = (uint8_t)item;
    ram(at + 1) = (uint8_t)count;
    ram(at + 2) = 0xff;
    ram(list)++;
    return true;
}
void Game::take_at(int list, int place, int count){
    int at = list + 1 + place * 2;
    if (ram(at + 1) > count){
        ram(at + 1) = (uint8_t)(ram(at + 1) - count);
        return;
    }
    for (; ram(at) != 0xff; at += 2){
        ram(at) = ram(at + 2);
        ram(at + 1) = ram(at + 3);
    }
    ram(list)--;
}
void Game::take(int item, int count){
    for (int place = 0; place < ram(wNumBagItems); place++){
        if (ram(wBagItems + place * 2) == item){
            take_at(wNumBagItems, place, count);
            note("Item given away: " + item_name(item));
            return;
        }
    }
}
bool Game::give(int item, int count){
    if (!add_to(wNumBagItems, 20, item, count)){
        return false;
    }
    set_buffer(wNameBuffer, item_name(item));
    set_buffer(wStringBuffer, item_name(item));
    note("Item: " + item_name(item) + (count > 1 ? " x" + std::to_string(count) : std::string()));
    return true;
}
bool Game::give(const char* item, int count){ return give(c(item), count); }

bool Game::event(const char* name) const{
    const int number = c(name);
    return ((ram(wEventFlags + number / 8) >> (number % 8)) & 1) != 0;
}
void Game::change_event(int number, bool on){
    uint8_t& eight = ram(wEventFlags + number / 8);
    const uint8_t mask = (uint8_t)(1 << (number % 8));
    if (((eight & mask) != 0) != on){
        eight = (uint8_t)(eight ^ mask);
        note((on ? "Event: " : "Event over: ") + m_source.constant_name("EVENT_", number));
    }
}


// ---------------------------------------------------------------------------
//  To try out one part
// ---------------------------------------------------------------------------

std::string Game::describe(){
    std::string out;
    if (!m_own.in_game){
        out = "Before the game";
    }else{
        const auto found = m_map_names.find(ram(wCurMap));
        out = (found == m_map_names.end() ? "map " + std::to_string(ram(wCurMap)) : found->second) +
            " (" + std::to_string(ram(wXCoord)) + ", " + std::to_string(ram(wYCoord)) + ")";
        out += ". Team:";
        for (int c = 0; c < ram(wPartyCount) && c < 6; c++){
            const int at = member(c);
            out += " " + species_name(ram(at)) + " " + std::to_string(ram(at + 0x21)) +
                " (" + std::to_string(big(at + 1)) + "/" + std::to_string(big(at + 0x22)) + ")";
        }
        out += ". Bag:";
        for (int at = wBagItems; ram(at) != 0xff && at < wBagItems + 42; at += 2){
            out += " " + item_name(ram(at)) + " x" + std::to_string(ram(at + 1)) + ",";
        }
        out += " badges " + std::to_string(ram(wObtainedBadges));
        if (ram(wIsInBattle)){
            out += ". Battle with " + species_name(ram(wEnemyMon)) + " " + std::to_string(ram(wEnemyMonLevel)) +
                " (" + std::to_string(big(wEnemyMonHP)) + ")";
        }
    }
    const uint8_t* const now = tiles();
    std::string words;
    for (int y = 0; y < 18; y++){
        std::string line = plain_letters(now + y * 20, 20);
        for (char& letter : line){
            letter = letter == '_' ? ' ' : letter;
        }
        const size_t begins = line.find_first_not_of(' ');
        if (begins != std::string::npos && (ram(hWY) < 0x90 || ram(wIsInBattle) || !m_own.in_game)){
            words += " / " + line.substr(begins, line.find_last_not_of(' ') - begins + 1);
        }
    }
    return out + (words.empty() ? ". On the map." : ". On the screen:" + words);
}

bool Game::set_event(const std::string& name, bool on){
    const int number = m_source.find_constant(name);
    if (number < 0){
        return false;
    }
    for (std::vector<uint8_t>* memory : {&m_ram, &m_quiet.ram}){
        uint8_t& eight = (*memory)[(size_t)(wEventFlags + number / 8)];
        const uint8_t mask = (uint8_t)(1 << (number % 8));
        eight = (uint8_t)(on ? eight | mask : eight & ~mask);
    }
    return true;
}
bool Game::set_badge(int number, bool on){
    if (number < 0 || number > 7){
        return false;
    }
    for (std::vector<uint8_t>* memory : {&m_ram, &m_quiet.ram}){
        const uint8_t mask = (uint8_t)(1 << number);
        for (const int place : {wObtainedBadges, wBeatGymFlags}){
            uint8_t& eight = (*memory)[(size_t)place];
            eight = (uint8_t)(on ? eight | mask : eight & ~mask);
        }
    }
    return true;
}
bool Game::give_item(const std::string& name, int count){
    const int item = m_source.find_constant(name);
    if (item <= 0 || item > 255){
        return false;
    }
    const bool fits = add_to(wNumBagItems, 20, item, count);
    if (!m_is_quiet){
        std::swap(m_ram, m_quiet.ram);
        add_to(wNumBagItems, 20, item, count);
        std::swap(m_ram, m_quiet.ram);
    }
    return fits;
}
bool Game::give_pokemon(const std::string& species, int level){
    const int number = m_source.find_constant(species);
    if (number <= 0 || number > 190 || ram(wPartyCount) >= 6){
        return false;
    }
    add_to_team(number, level, 0x9888);
    if (!m_is_quiet){
        std::swap(m_ram, m_quiet.ram);
        add_to_team(number, level, 0x9888);
        std::swap(m_ram, m_quiet.ram);
    }
    return true;
}
void Game::give_money(int amount){
    for (std::vector<uint8_t>* memory : {&m_ram, &m_quiet.ram}){
        int have = 0;
        for (int b = 0; b < 3; b++){
            const uint8_t two = (*memory)[(size_t)(wPlayerMoney + b)];
            have = have * 100 + (two >> 4) * 10 + (two & 0x0f);
        }
        have = std::max(0, std::min(999999, have + amount));
        for (int b = 2; b >= 0; b--){
            (*memory)[(size_t)(wPlayerMoney + b)] = (uint8_t)((have / 10 % 10) << 4 | have % 10);
            have /= 100;
        }
    }
}
bool Game::put_player(const std::string& map, int x, int y){
    const int number = m_source.find_constant(map);
    if (number < 0 || number > 255 || !m_own.in_game){
        return false;
    }
    if (!m_is_quiet && ram(wIsInBattle)){
        return false;
    }
    if (outside_map(number)){
        ram(wLastMap) = (uint8_t)number;
    }
    ram(wCurMap) = (uint8_t)number;
    ram(wXCoord) = (uint8_t)x;
    ram(wYCoord) = (uint8_t)y;
    ram(wWalkCounter) = 0;
    ram(wWalkBikeSurfState) = 0;
    ram(wSimulatedJoypadStatesIndex) = 0;
    ram(wStatusFlags5) = 0;
    ram(wMovementFlags) = 0;
    ram(wJoyIgnore) = 0;
    ram(wDestinationWarpID) = 0xff;
    ram(wCurOpponent) = 0;
    ram(wMapPalOffset) = 0;
    ram(wFontLoaded) = 0;                   //  (Of a menu that was open)
    ram(hWY) = 0x90;
    m_own.enter = 1;
    take_quiet();
    order(Leave::GO_ON);
    //  Until the map is there.
    run_frames(0, 60);
    return true;
}
void Game::heal_team(){
    for (std::vector<uint8_t>* memory : {&m_ram, &m_quiet.ram}){
        std::swap(*memory, m_ram);
        heal();
        std::swap(*memory, m_ram);
    }
}


}


std::unique_ptr<Model> make_gen1_model(const std::string& checkout, const std::string& edition, uint32_t seed){
    return std::make_unique<Gen1::Game>(checkout, edition, seed);
}


}
