/*  Game Boy Story Generator: the model of Gold, Silver, Crystal: its frames and its memory
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <ostream>
#include <sstream>
#include <type_traits>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "Model_Gen2_Game.h"

namespace GBStoryGen{

using namespace PokemonAutomation;
using namespace PokemonAutomation::AIPlaysAll::ClaudePlays;

namespace Gen2{


static_assert(std::is_trivially_copyable_v<Kept>);

namespace{

const double FRAME_MS = 70224.0 * 1000 / 4194304;
const uint32_t FRAMES_BETWEEN_SNAPSHOTS = 600;
const char* const STATE_BEGINS = "GEN2MODEL 1\n";

uint8_t key_of(const std::string& button){
    static const std::map<std::string, uint8_t> KEYS = {
        {"A", (uint8_t)A}, {"B", (uint8_t)B}, {"SELECT", (uint8_t)SELECT}, {"START", (uint8_t)START},
        {"RIGHT", (uint8_t)PAD_RIGHT}, {"LEFT", (uint8_t)PAD_LEFT}, {"UP", (uint8_t)PAD_UP}, {"DOWN", (uint8_t)PAD_DOWN},
    };
    const auto found = KEYS.find(button);
    return found == KEYS.end() ? (uint8_t)0 : found->second;
}

}


Game::Game(std::shared_ptr<const Data> data, uint32_t seed)
    : m_data(std::move(data))
    , m_ram(0x10000, 0)
    , m_sram(0x2000, 0)
{
    const Asm& lines = text();
#define GEN2_ONE(name) m_at.name = lines.address(#name);
    GEN2_ADDRESSES(GEN2_ONE)
#undef GEN2_ONE
    m_kept.random = (uint64_t)seed * 0x9e3779b97f4a7c15ull + 0x1234567;
    //  The cartridge's clock was started some time ago.
    m_kept.clock = 3 * 86400 + 5 * 3600;
    m_cells.fill(-1);

    //  Which scenes of a map only end: they need no script to run.
    m_no_scene.assign(m_data->maps.size(), 0);
    for (size_t c = 0; c < m_data->maps.size(); c++){
        const Map& one = m_data->maps[c];
        for (size_t scene = 0; scene < one.scenes.size() && scene < 8; scene++){
            const int line = lines.find(one.scenes[scene].script);
            if (line < 0 || lines.line(line).word == "end"){
                m_no_scene[c] = (uint8_t)(m_no_scene[c] | 1 << scene);
            }
        }
    }
    int tile = 0;
    for (const int64_t one : lines.numbers(lines.find("CollisionPermissionTable"))){
        if (tile < 256){
            m_permissions[(size_t)tile++] = (uint8_t)one;
        }
    }
    for (int c = lines.find("SpriteMovementData"); c < lines.size() && m_movement_data.size() < 6 * 40; c++){
        if (lines.line(c).word == "db"){
            m_movement_data.push_back((int)value(std::string(lines.line(c).rest)));
        }else if (lines.line(c).word == "end_of_file"){
            break;
        }
    }
    reset();
}
Game::~Game(){
    m_base.reset();
}


//
//  Frames
//

void Game::start_again(){
    m_base.reset();
    m_stack.parts.clear();
    m_stack.waits = false;
    m_stack.skips = 0;
    m_cells.fill(-1);
    m_dirty = true;
    m_windows.clear();
    m_text_open = false;
    m_queued_script = -1;
    m_deferred = -1;
    m_doing.clear();
}
void Game::reset(){
    start_again();
    std::fill(m_ram.begin(), m_ram.end(), (uint8_t)0);
    m_kept.on_map = 0;
    m_kept.resume = 0;
    m_kept.map = -1;
    m_kept.down = 0;
    m_kept.pressed = 0;
    m_kept.mem_script = -1;
    window_off();
    clear_screen();
    m_snapshot = Snapshot{m_ram, m_sram, m_kept};
    m_log.clear();
    tell("the console is switched on");
}

Task<void> Game::base(){
    while (true){
        if (m_kept.on_map == 0){
            co_await title();
        }else{
            co_await overworld();
        }
    }
}

void Game::run_frame(uint8_t keys){
    m_keys = keys;
    if (m_stack.skips > 0){
        m_stack.skips--;
    }else{
        TaskStack::current() = &m_stack;
        m_stack.waits = false;
        while (!m_stack.waits){
            if (m_stack.parts.empty()){
                if (m_base){
                    if (m_base->error()){
                        const std::exception_ptr error = m_base->error();
                        m_base.reset();
                        std::rethrow_exception(error);
                    }
                    start_again();
                }
                m_base = std::make_unique<Task<void>>(base());
                m_stack.parts.push_back(m_base->handle());
            }
            m_stack.parts.back().resume();
        }
    }
    m_kept.frames++;
    if (++m_kept.clock_frames >= 60){
        //  59.7275 of them make a second: every 220th second has one frame less.
        m_kept.clock_frames = m_kept.clock % 4 == 0 ? 1 : 0;
        m_kept.clock++;
    }
    if (m_kept.repeat > 0){
        m_kept.repeat--;
    }
}
void Game::run(uint8_t keys, int64_t frames){
    for (int64_t c = 0; c < frames; c++){
        if (!m_log.empty() && m_log.back().keys == keys && m_log.back().change.empty()){
            m_log.back().count++;
        }else{
            m_log.push_back(Input{keys, 1, ""});
        }
        run_frame(keys);
    }
}

//  At the head of the loop on the map, where everything that matters is in the
//  memory and in Kept.
void Game::remember(){
    if (m_replays || m_kept.frames < m_snapshot.kept.frames + FRAMES_BETWEEN_SNAPSHOTS){
        return;
    }
    m_snapshot.ram = m_ram;
    m_snapshot.sram = m_sram;
    m_snapshot.kept = m_kept;
    m_log.clear();
    m_log.push_back(Input{m_keys, 1, ""});
}

const PadLayout& Game::layout() const{
    return game_boy_layout();
}
void Game::hold(const PadInput& input, std::chrono::milliseconds duration){
    uint8_t keys = 0;
    for (const std::string& button : input.buttons){
        keys = (uint8_t)(keys | key_of(button));
    }
    run(keys, std::llround((double)duration.count() / FRAME_MS));
}
void Game::mash(const std::string& button, std::chrono::milliseconds duration){
    const int64_t count = std::llround((double)duration.count() / FRAME_MS);
    for (int64_t c = 0; c < count; c += 8){
        run(key_of(button), std::min<int64_t>(4, count - c));
        run(0, std::clamp<int64_t>(count - c - 4, 0, 4));
    }
}
void Game::wait(std::chrono::milliseconds duration){
    run(0, std::llround((double)duration.count() / FRAME_MS));
}
bool Game::screen(const std::function<void(const ImageViewRGB32&)>& use){
    //  (It draws no picture.)
    ImageRGB32 picture(160, 144);
    use(picture);
    return true;
}
std::string Game::read_text(const ImageViewRGB32&){
    return std::string();
}


//
//  Memory
//

std::vector<uint8_t> Game::read(uint32_t address, size_t bytes){
    if (address + bytes > m_at.wTilemap && address < (uint32_t)m_at.wTilemap + 360 && m_dirty){
        compose();
    }
    std::vector<uint8_t> ret(bytes, 0);
    for (size_t c = 0; c < bytes; c++){
        const size_t at = address + c;
        if (at > 0xffff){
            break;
        }
        if (at < 0x4000){
            const std::vector<uint8_t> cartridge = m_data->cartridge(0, (uint16_t)at, std::min<size_t>(bytes - c, 0x4000 - at));
            std::copy(cartridge.begin(), cartridge.end(), ret.begin() + (std::ptrdiff_t)c);
            c += cartridge.size() - 1;
        }else if (at >= 0x8000){
            //  Which bank of the save RAM is in changes all the time: nothing to
            //  rely on.
            ret[c] = at >= 0xa000 && at < 0xc000 ? (uint8_t)0xff : m_ram[at >= 0xe000 && at < 0xfe00 ? at - 0x2000 : at];
        }
    }
    return ret;
}
std::vector<uint8_t> Game::read_bank(uint16_t bank, uint16_t address, size_t bytes){
    if (address < 0x8000){
        return m_data->cartridge(bank, address, bytes);
    }
    std::vector<uint8_t> ret(bytes, 0);
    for (size_t c = 0; c < bytes; c++){
        const size_t at = (size_t)address + c;
        if (at >= 0xa000 && at < 0xc000){
            ret[c] = bank == 1 ? m_sram[at - 0xa000] : (uint8_t)0;
        }else if (at >= 0xd000 && at < 0xe000){
            ret[c] = bank == 1 ? m_ram[at] : (uint8_t)0;
        }else if (at <= 0xffff){
            ret[c] = m_ram[at];
        }
    }
    return ret;
}
int Game::big(int address, int bytes) const{
    int ret = 0;
    for (int c = 0; c < bytes; c++){
        ret = ret << 8 | get(address + c);
    }
    return ret;
}
void Game::set_big(int address, int bytes, int64_t value){
    for (int c = 0; c < bytes; c++){
        set(address + c, value >> 8 * (bytes - 1 - c));
    }
}
int Game::number(const char* constant) const{
    const auto found = m_numbers.find(constant);
    if (found != m_numbers.end()){
        return found->second;
    }
    const int value = (int)text().value(constant);
    m_numbers.emplace(constant, value);
    return value;
}
std::string Game::word(int address, int most) const{
    return m_data->decode(m_ram.data() + address, (size_t)most);
}
void Game::set_word(int address, const std::string& text, int length){
    const std::vector<uint8_t> bytes = m_data->encode(text);
    for (int c = 0; c < length; c++){
        set(address + c, c < (int)bytes.size() && c + 1 < length ? bytes[(size_t)c] : 0x50);
    }
}
int Game::random(int below){
    m_kept.random ^= m_kept.random << 13;
    m_kept.random ^= m_kept.random >> 7;
    m_kept.random ^= m_kept.random << 17;
    return below <= 1 ? 0 : (int)((m_kept.random * 0x2545f4914f6cdd1dull >> 33) % (uint64_t)below);
}
bool Game::event(int flag) const{
    return flag >= 0 && flag < 0x4000 && (get(m_at.wEventFlags + flag / 8) >> flag % 8 & 1) != 0;
}
void Game::set_event(int flag, bool on){
    if (flag < 0 || flag >= 0x4000){
        return;
    }
    if (m_trace != nullptr && event(flag) != on && flag >= 8){
        tell((on ? "sets " : "clears ") + text().name_of("EVENT_", flag));
    }
    const int place = m_at.wEventFlags + flag / 8;
    set(place, on ? get(place) | 1 << flag % 8 : get(place) & ~(1 << flag % 8));
}
bool Game::engine_flag(int flag) const{
    const auto found = m_data->engine_flags.find(flag);
    return found != m_data->engine_flags.end() && (get(found->second.first) & found->second.second) != 0;
}
void Game::set_engine_flag(int flag, bool on){
    const auto found = m_data->engine_flags.find(flag);
    if (found == m_data->engine_flags.end()){
        return;
    }
    if (m_trace != nullptr && engine_flag(flag) != on){
        tell((on ? "sets " : "clears ") + text().name_of("ENGINE_", flag));
    }
    const int before = get(found->second.first);
    set(found->second.first, on ? before | found->second.second : before & ~found->second.second);
}
bool Game::badge(const char* name) const{
    return engine_flag(number(name));
}
void Game::tell(const std::string& text){
    if (m_trace == nullptr || m_replays){
        return;
    }
    *m_trace << "[" << m_kept.frames << "] " << text << "\n";
}
void Game::note(const std::string& text){
    if (m_noted.insert(text).second){
        tell("NOT KNOWN: " + text);
    }
}

//  The clock of the cartridge, set to what the player said.
void Game::update_time(){
    const uint64_t clock = m_kept.clock;
    const int second = (int)(clock % 60) + get(m_at.wStartSecond);
    const int minute = (int)(clock / 60 % 60) + get(m_at.wStartMinute) + second / 60;
    const int hour = (int)(clock / 3600 % 24) + get(m_at.wStartHour) + minute / 60;
    const int day = (int)(clock / 86400) + get(m_at.wStartDay) + hour / 24;
    set(m_at.hSeconds, second % 60);
    set(m_at.hMinutes, minute % 60);
    set(m_at.hHours, hour % 24);
    set(m_at.wCurDay, day % 140);
    const int now = hour % 24;
    set(m_at.wTimeOfDay, now < 4 ? 2 : now < 10 ? 0 : now < 18 ? 1 : 2);
    //  What can be done once a day: fruit trees, the people of a weekday, ...
    if (m_kept.on_map != 0 && (get(m_at.wDailyResetTimer) == 0 || get(m_at.wDailyResetTimer + 1) != get(m_at.wCurDay))){
        if (get(m_at.wDailyResetTimer) != 0){
            set(m_at.wDailyFlags1, 0);
            set(m_at.wDailyFlags2, 0);
        }
        set(m_at.wDailyResetTimer, 1);
        set(m_at.wDailyResetTimer + 1, get(m_at.wCurDay));
    }
}

void Game::poll(){
    const int down = m_keys;
    m_kept.pressed = down & ~m_kept.down;
    m_kept.down = down;
}
//  In menus and texts: a held button counts again after 15 frames, then every
//  5 frames.
void Game::poll_repeating(){
    poll();
    if (m_kept.pressed != 0){
        m_kept.repeat = 15;
    }else if (m_kept.repeat == 0){
        m_kept.pressed = get(m_at.hInMenu) != 0 ? m_kept.down : 0;
        m_kept.repeat = 5;
    }
}


//
//  Keeping a state, trying out
//

namespace{

void add_bytes(std::string& to, const void* from, size_t bytes){
    to.append((const char*)from, bytes);
}
bool take_bytes(const std::string& from, size_t& at, void* to, size_t bytes){
    if (from.size() < at + bytes){
        return false;
    }
    std::memcpy(to, from.data() + at, bytes);
    at += bytes;
    return true;
}

}

std::string Game::keep() const{
    std::string ret = STATE_BEGINS;
    add_bytes(ret, m_snapshot.ram.data(), m_snapshot.ram.size());
    add_bytes(ret, m_snapshot.sram.data(), m_snapshot.sram.size());
    add_bytes(ret, &m_snapshot.kept, sizeof(Kept));
    const uint32_t count = (uint32_t)m_log.size();
    add_bytes(ret, &count, sizeof(count));
    for (const Input& input : m_log){
        const uint32_t length = (uint32_t)input.change.size();
        add_bytes(ret, &input.keys, sizeof(input.keys));
        add_bytes(ret, &input.count, sizeof(input.count));
        add_bytes(ret, &length, sizeof(length));
        ret += input.change;
    }
    return ret;
}
bool Game::go_on_from(const std::string& state){
    size_t at = std::strlen(STATE_BEGINS);
    if (state.compare(0, at, STATE_BEGINS) != 0){
        return false;
    }
    Snapshot snapshot{std::vector<uint8_t>(m_ram.size()), std::vector<uint8_t>(m_sram.size()), Kept()};
    uint32_t count = 0;
    if (!take_bytes(state, at, snapshot.ram.data(), snapshot.ram.size()) || !take_bytes(state, at, snapshot.sram.data(), snapshot.sram.size()) ||
        !take_bytes(state, at, &snapshot.kept, sizeof(Kept)) || !take_bytes(state, at, &count, sizeof(count))
    ){
        return false;
    }
    std::vector<Input> log;
    for (uint32_t c = 0; c < count; c++){
        Input input;
        uint32_t length = 0;
        if (!take_bytes(state, at, &input.keys, sizeof(input.keys)) || !take_bytes(state, at, &input.count, sizeof(input.count)) ||
            !take_bytes(state, at, &length, sizeof(length)) || state.size() < at + length
        ){
            return false;
        }
        input.change = state.substr(at, length);
        at += length;
        log.push_back(std::move(input));
    }

    start_again();
    m_ram = snapshot.ram;
    m_sram = snapshot.sram;
    m_kept = snapshot.kept;
    if (m_kept.on_map == 0){
        clear_screen();
    }
    m_snapshot = std::move(snapshot);
    m_replays = true;
    for (const Input& input : log){
        if (!input.change.empty()){
            (void)apply(input.change);
        }
        for (uint32_t c = 0; c < input.count; c++){
            run_frame(input.keys);
        }
    }
    m_replays = false;
    m_log = std::move(log);
    return true;
}

void Game::change(const std::string& what){
    m_log.push_back(Input{0, 0, what});
}
bool Game::set_event(const std::string& name, bool on){
    const std::string what = std::string(on ? "event " : "noevent ") + name;
    if (!apply(what)){
        return false;
    }
    change(what);
    return true;
}
bool Game::set_badge(int number, bool on){
    const std::string what = std::string(on ? "badge " : "nobadge ") + std::to_string(number);
    if (!apply(what)){
        return false;
    }
    change(what);
    return true;
}
bool Game::give_item(const std::string& name, int count){
    const std::string what = "item " + name + " " + std::to_string(count);
    if (!apply(what)){
        return false;
    }
    change(what);
    return true;
}
bool Game::give_pokemon(const std::string& species, int level){
    const std::string what = "pokemon " + species + " " + std::to_string(level);
    if (!apply(what)){
        return false;
    }
    change(what);
    return true;
}
void Game::give_money(int amount){
    const std::string what = "money " + std::to_string(amount);
    if (apply(what)){
        change(what);
    }
}
std::string Game::plan() const{
    std::ostringstream ret;
    if (m_kept.on_map == 0 || m_kept.map < 0){
        return "";
    }
    ret << map().constant << ": . land, ~ water, # wall, else the tile's own number (12: CUT, 15: HEADBUTT)\n";
    for (int y = 0; y < 2 * map().height; y++){
        ret << (y < 10 ? " " : "") << y << " ";
        for (int x = 0; x < 2 * map().width; x++){
            const int tile = collision(x, y);
            const int what = permission(tile);
            const int somebody = body_at(x + 4, y + 4, -1);
            const char* const DIGITS = "0123456789ABCDEF";
            if (somebody >= 0){
                ret << " " << (somebody == 0 ? "P" : "o");
            }else if (tile > 0 && tile < 256 && (what == 0 || tile == 0x12 || tile == 0x15 || tile == 0x1a || tile == 0x1d)){
                ret << DIGITS[tile >> 4 & 15] << DIGITS[tile & 15];
            }else{
                ret << " " << (what == 0 ? "." : (what & 15) == 1 ? "~" : "#");
            }
        }
        ret << "\n";
    }
    return ret.str();
}
int Game::map_number(const std::string& name) const{
    const int index = m_data->map_index(name);
    return index < 0 ? -1 : m_data->maps[(size_t)index].group << 8 | m_data->maps[(size_t)index].number;
}
int Game::event_at(const std::string& name) const{
    if (!text().knows(name)){
        return -1;
    }
    const int flag = (int)value(name);
    return name.rfind("EVENT_", 0) == 0 ? (event(flag) ? 1 : 0) : name.rfind("ENGINE_", 0) == 0 ? (engine_flag(flag) ? 1 : 0) : -1;
}
void Game::turn_clock(int minutes){
    const std::string what = "clock " + std::to_string(minutes);
    if (apply(what)){
        change(what);
    }
}
int Game::scene_at(const std::string& map) const{
    const int index = m_data->map_index(map);
    return index < 0 ? -1 : scene_of(index);
}
bool Game::put_player(const std::string& map, int x, int y){
    const std::string what = "put " + map + " " + std::to_string(x) + " " + std::to_string(y);
    if (!apply(what)){
        return false;
    }
    change(what);
    return true;
}
void Game::heal_team(){
    if (apply("heal")){
        change("heal");
    }
}

bool Game::apply(const std::string& what){
    std::istringstream words(what);
    std::string kind, name;
    int one = 0, two = 0;
    words >> kind >> name >> one >> two;
    const Asm& lines = text();
    if (kind == "event" || kind == "noevent"){
        if (lines.knows(name) && name.rfind("EVENT_", 0) == 0){
            set_event((int)value(name), kind == "event");
        }else if (lines.knows(name) && name.rfind("ENGINE_", 0) == 0){
            set_engine_flag((int)value(name), kind == "event");
        }else{
            return false;
        }
    }else if (kind == "badge" || kind == "nobadge"){
        //  1 to 8 of Johto, 9 to 16 of Kanto.
        const int badge = std::atoi(name.c_str()) - 1;
        if (badge < 0 || badge >= 16){
            return false;
        }
        const int place = badge < 8 ? m_at.wJohtoBadges : m_at.wKantoBadges;
        const int bit = 1 << badge % 8;
        set(place, kind == "badge" ? get(place) | bit : get(place) & ~bit);
    }else if (kind == "item"){
        const int item = item_of(name);
        if (item <= 0){
            return false;
        }
        return one >= 0 ? add_item(item, one) : take_item(item, -one);
    }else if (kind == "pokemon"){
        if (!lines.knows(name) || value(name) <= 0 || value(name) > 251){
            return false;
        }
        return add_to_team((int)value(name), one, 0, species((int)value(name)).name) >= 0;
    }else if (kind == "money"){
        set_money(money() + std::atoi(name.c_str()));
    }else if (kind == "clock"){
        m_kept.clock += (uint64_t)std::max(0, std::atoi(name.c_str())) * 60;
        update_time();
    }else if (kind == "heal"){
        restore_all();
    }else if (kind == "put"){
        const int map = m_data->map_index(name);
        if (map < 0){
            return false;
        }
        start_again();
        if (m_kept.on_map == 0){
            if (get(m_at.wPlayerName) == 0){
                begin_memory();
                set_word(m_at.wPlayerName, "RED", 11);
                set_word(m_at.wRivalName, "SILVER", 11);
            }
            m_kept.on_map = 1;
        }
        set(m_at.wMapGroup, m_data->maps[(size_t)map].group);
        set(m_at.wMapNumber, m_data->maps[(size_t)map].number);
        set(m_at.wXCoord, one);
        set(m_at.wYCoord, two);
        set(m_at.wDefaultSpawnpoint, 0xff);
        set(m_at.hMapEntryMethod, number("MAPSETUP_BADWARP"));
        set(m_at.wMapStatus, 1);
        set(m_at.wMapEventStatus, 0);
        set(m_at.wPlayerStepFlags, 0);
        set(m_at.wStateFlags, 0);
        set(m_at.wScriptRunning, 0);
        set(m_at.wBattleMode, 0);
        window_off();
        //  (From here on it can be played over: a new start.)
        m_snapshot = Snapshot{m_ram, m_sram, m_kept};
        m_log.clear();
    }else{
        return false;
    }
    return true;
}

std::string Game::describe(){
    std::ostringstream ret;
    if (m_kept.on_map == 0 || m_kept.map < 0){
        ret << "at the title screen; " << m_doing;
        return ret.str();
    }
    ret << map().constant << " (" << map().group << "." << map().number << ") at (" << player_x() << ", " << player_y() << ") facing "
        << (facing() == DOWN ? "down" : facing() == UP ? "up" : facing() == LEFT ? "left" : "right") << ", "
        << get(m_at.hHours) << ":" << get(m_at.hMinutes) << " day " << get(m_at.wCurDay) % 7 << ", money " << money() << "\n";
    for (int c = 0; c < team_size(); c++){
        ret << "  " << (is_egg(c) ? "EGG" : nickname(c)) << " " << species(get(mon(c))).name << " L" << get(mon(c) + Mon::LEVEL)
            << " " << hp_of(c) << "/" << big(mon(c) + Mon::MAX_HP, 2);
        for (int k = 0; k < 4; k++){
            const int known = get(mon(c) + Mon::MOVES + k);
            if (known != 0){
                ret << (k == 0 ? ": " : ", ") << move(known).name << " " << (get(mon(c) + Mon::PP + k) & 63);
            }
        }
        ret << "\n";
    }
    ret << "  badges " << get(m_at.wJohtoBadges) << "/" << get(m_at.wKantoBadges) << "; bag:";
    for (int item = 1; item < 256; item++){
        const int count = item_count(item);
        if (count > 0){
            ret << " " << item_name(item) << "*" << count;
        }
    }
    ret << "\n";
    if (get(m_at.wBattleMode) != 0){
        ret << "  in a battle with " << species(get(m_at.wEnemyMon)).name << " L" << get(m_at.wEnemyMon + 0x0d) << " " << big(m_at.wEnemyMon + 0x10, 2) << " HP\n";
    }
    if (get(m_at.wScriptRunning) != 0 && m_script_line >= 0){
        ret << "  script " << text().place(m_script_line) << ": " << text().line(m_script_line).word << " " << text().line(m_script_line).rest << "\n";
    }
    const std::vector<uint8_t> screen = read(m_at.wTilemap, 360);
    if (get(m_at.hWY) < 0x90 || get(m_at.wBattleMode) != 0){
        for (int y = 0; y < 18; y++){
            std::string row;
            for (int x = 0; x < 20; x++){
                const uint8_t tile = screen[(size_t)(y * 20 + x)];
                row += tile == 0x50 ? "@" : m_data->decode(&tile, 1);
            }
            ret << "  |" << row << "|\n";
        }
    }
    return ret.str();
}


}   //  namespace Gen2


std::unique_ptr<Model> make_gen2_model(const std::string& checkout, const std::string& edition, uint32_t seed){
    //  The tables are read once for a game.
    static std::mutex lock;
    static std::map<std::string, std::shared_ptr<const Gen2::Data>> known;
    std::lock_guard<std::mutex> guard(lock);
    std::shared_ptr<const Gen2::Data>& data = known[checkout + "|" + edition];
    if (!data){
        data = std::make_shared<const Gen2::Data>(checkout, edition);
    }
    return std::make_unique<Gen2::Game>(data, seed);
}


}
