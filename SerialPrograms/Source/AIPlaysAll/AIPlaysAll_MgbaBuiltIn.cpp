/*  AIPlaysAll: mGBA built into the program (experimental)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <charconv>
#include <fstream>
#include <filesystem>
#include <format>
#include <iterator>
#include <random>
#include <thread>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Sockets/ServerSocket.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "miniz-3.1.2/miniz.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "Controllers/MgbaLink/MgbaLink_Connection.h"
#include "Controllers/MgbaLink/MgbaLink_KeySender.h"
#include "Controllers/MgbaLink/MgbaLink_Protocol.h"
#include "AIPlaysAll_MgbaCore.h"
#include "AIPlaysAll_PoolThread.h"
#include "AIPlaysAll_SaveBackup.h"
#include "AIPlaysAll_MgbaBuiltIn.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace MgbaLink;


namespace{

constexpr size_t MAX_LINE = 4096;
constexpr size_t READ_MAX = 1024;
constexpr uint16_t KEY_MASK_MAX = 0x3ff;

std::vector<std::string_view> split_words(std::string_view line){
    std::vector<std::string_view> words;
    size_t c = 0;
    while (c < line.size()){
        while (c < line.size() && (line[c] == ' ' || line[c] == '\t')){
            c++;
        }
        size_t start = c;
        while (c < line.size() && line[c] != ' ' && line[c] != '\t'){
            c++;
        }
        if (c > start){
            words.emplace_back(line.substr(start, c - start));
        }
    }
    return words;
}

//  A whole decimal number, as bridge.lua's to_int().
std::optional<uint64_t> to_int(std::string_view text){
    if (text.empty()){
        return std::nullopt;
    }
    uint64_t value = 0;
    auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc() || result.ptr != text.data() + text.size()){
        return std::nullopt;
    }
    return value;
}
//  Decimal, or hex with 0x.
std::optional<uint64_t> to_number(std::string_view text){
    if (text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X')){
        uint64_t value = 0;
        std::string_view hex = text.substr(2);
        auto result = std::from_chars(hex.data(), hex.data() + hex.size(), value, 16);
        if (result.ec != std::errc() || result.ptr != hex.data() + hex.size()){
            return std::nullopt;
        }
        return value;
    }
    return to_int(text);
}

//  The rest of the line after the command word ("SAVE <file with spaces>").
std::string rest_of_line(std::string_view line){
    size_t c = 0;
    while (c < line.size() && line[c] != ' ' && line[c] != '\t'){
        c++;
    }
    while (c < line.size() && (line[c] == ' ' || line[c] == '\t')){
        c++;
    }
    std::string_view rest = line.substr(c);
    while (!rest.empty() && (rest.back() == ' ' || rest.back() == '\t')){
        rest.remove_suffix(1);
    }
    return std::string(rest);
}

//  UTF-8 text <-> a path (also on Windows, where string() is not UTF-8).
std::filesystem::path utf8_path(const std::string& text){
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}
std::string path_utf8(const std::filesystem::path& path){
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

//  The picture as a PNG (RGBA), through miniz (no Qt here).
bool write_png(const std::string& path, const MgbaBuiltIn::Frame& frame){
    const size_t w = frame.width;
    const size_t h = frame.height;
    std::vector<uint8_t> rgba(w * h * 4, 0);
    for (size_t c = 0; c < w * h; c++){
        const uint32_t p = frame.pixels ? (*frame.pixels)[c] : 0xff000000u;
        rgba[4 * c + 0] = (uint8_t)(p >> 16);
        rgba[4 * c + 1] = (uint8_t)(p >> 8);
        rgba[4 * c + 2] = (uint8_t)(p >> 0);
        rgba[4 * c + 3] = 0xff;
    }
    size_t bytes = 0;
    void* png = tdefl_write_image_to_png_file_in_memory(rgba.data(), (int)w, (int)h, 4, &bytes);
    if (png == nullptr){
        return false;
    }
    std::ofstream file(utf8_path(path), std::ios::binary | std::ios::trunc);
    file.write(static_cast<const char*>(png), (std::streamsize)bytes);
    file.close();
    mz_free(png);
    return !file.fail();
}

std::string opt_text(const std::optional<uint64_t>& value){
    return value ? std::to_string(*value) : std::string("-");
}

}  // namespace



MgbaBuiltIn::MgbaBuiltIn(Logger& logger, ThreadPool& thread_pool, Options options)
    : m_logger(logger)
    , m_options(std::move(options))
    , m_core(std::make_unique<MgbaCore>())
{
    if (m_options.rom_bytes.empty() && m_options.rom_path.empty()){
        m_error = "No game chosen. Under Video Input, pick \"Built-in mGBA\" again and choose your game (.gba, .gbc or .gb).";
    }else if (m_options.rom_bytes.empty()){
        m_error = m_core->load_rom_file(m_options.rom_path, m_options.save_path);
    }else{
        m_error = m_core->load_rom_bytes(std::move(m_options.rom_bytes));
        m_options.rom_bytes.clear();
    }
    if (!m_error.empty()){
        m_logger.log("Built-in mGBA: " + m_error, COLOR_RED);
        return;
    }
    m_game_code = m_core->game_code();
    m_game_title = m_core->game_title();
    m_latest.width = m_core->width();
    m_latest.height = m_core->height();

    if (m_options.listen){
        m_server = std::make_unique<ServerSocket>(thread_pool);
        m_server->add_listener(*this);
        //  One program at a time: a second client is closed right away.
        m_server->set_max_connections(1);
        m_error = listen();
        if (!m_error.empty()){
            m_logger.log("Built-in mGBA: " + m_error, COLOR_RED);
            m_server->remove_listener(*this);
            m_server.reset();
            return;
        }
    }
    m_logger.log(std::format(
        "Built-in mGBA (libmgba {}): {} \"{}\" runs, MgbaLink v1 on {}.",
        MgbaCore::library_version(), m_game_code, m_game_title, address()
    ));
    VirtualClock* clock = ClockThread::expect();
    m_thread = PoolThread([this, clock]{
        ClockThread clock_thread(clock);
        run_loop();
    });
}
MgbaBuiltIn::~MgbaBuiltIn(){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_stopping = true;
    }
    m_cv.notify_all();
    if (m_thread.joinable()){
        m_thread.join();
    }
    if (m_server){
        m_server->remove_listener(*this);
        m_server.reset();
    }
    std::lock_guard<Mutex> lg(m_lock);
    m_client.reset();
    //  Closing the core writes the game's own save.
    m_core.reset();
    m_aside.reset();
}

std::string MgbaBuiltIn::address() const{
    if (!m_options.listen){
        return "this program";
    }
    return "127.0.0.1:" + std::to_string(m_port);
}

std::string MgbaBuiltIn::listen(){
    //  First the ports in a row from "first_port". Windows can reserve whole
    //  blocks of ports (Hyper-V, WSL, Docker: bind() then fails with WSA
    //  error 10013), so after those a few random ports below Windows' own
    //  range for outgoing connections (49152 and up). The video source
    //  finds the emulator by its address, so any port will do.
    std::vector<uint32_t> ports;
    for (uint32_t c = 0; c < m_options.port_tries; c++){
        const uint32_t port = (uint32_t)m_options.first_port + c;
        if (port <= 65535){
            ports.push_back(port);
        }
    }
    std::mt19937 rng{std::random_device{}()};
    for (uint32_t c = 0; c < m_options.random_port_tries; c++){
        ports.push_back(20000 + rng() % 12000);
    }
    std::string last_error;
    for (const uint32_t port : ports){
        {
            std::lock_guard<Mutex> lg(m_lock);
            m_listen_result.reset();
        }
        m_server->start("127.0.0.1", (uint16_t)port);
        std::unique_lock<Mutex> lg(m_lock);
        m_cv.wait_for(lg, std::chrono::seconds(10), [this]{ return m_listen_result.has_value(); });
        if (m_listen_result && m_listen_result->empty()){
            m_port = (uint16_t)port;
            return std::string();
        }
        last_error = m_listen_result ? *m_listen_result : "no answer";
    }
    return std::format(
        "no free port in {}..{} or {} other ports ({}).",
        m_options.first_port, m_options.first_port + m_options.port_tries - 1,
        m_options.random_port_tries, last_error
    );
}


MgbaBuiltIn::Lock::Lock(const MgbaBuiltIn& emulator)
    : m_lock(emulator.m_lock, std::defer_lock)
{
    emulator.m_waiting++;
    const uint64_t before = emulator.m_driven_frames.load();
    m_lock.lock();
    emulator.m_waiting--;
    emulator.m_longest_wait = std::max(emulator.m_longest_wait, emulator.m_driven_frames.load() - before);
}

MgbaBuiltIn::Frame MgbaBuiltIn::latest_frame() const{
    const Lock lg(*this);
    return m_latest;
}
uint64_t MgbaBuiltIn::frames_run() const{
    const Lock lg(*this);
    return m_frames_run;
}
uint64_t MgbaBuiltIn::longest_wait() const{
    const Lock lg(*this);
    return m_longest_wait;
}
void MgbaBuiltIn::set_speed(double speed){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_options.speed = speed < 0 ? 0 : speed;
        m_reset_clock = true;
    }
    m_cv.notify_all();
}

//  "core" and the game that runs change places. The frame numbers go on: the
//  controller's keys and its grant are for the frames to come.
void MgbaBuiltIn::take_place_locked(std::unique_ptr<MgbaCore>& core){
    core->count_from(m_core->frame());
    std::swap(m_core, core);
    m_pending.clear();
    m_held.reset();
    m_reset_clock = true;
}
std::string MgbaBuiltIn::set_aside(const std::string& save_path){
    if (m_options.rom_path.empty()){
        return "The game is not in a file.";
    }
    if (save_path.empty()){
        return "No file for the save.";
    }
    //  Loaded before the lock is taken: the game that runs goes on meanwhile.
    std::unique_ptr<MgbaCore> core = std::make_unique<MgbaCore>();
    const std::string error = core->load_rom_file(m_options.rom_path, save_path);
    if (!error.empty()){
        return error;
    }
    {
        std::lock_guard<Mutex> lg(m_lock);
        if (m_aside){
            return "The game is already put aside.";
        }
        if (core->game_code() != m_game_code){
            return "The game file is not the game that runs any more.";
        }
        take_place_locked(core);
        m_aside = std::move(core);
    }
    m_cv.notify_all();
    m_logger.log("Built-in mGBA: the game that ran is put aside; the same game starts anew, with a save of its own.");
    return std::string();
}
void MgbaBuiltIn::bring_back(){
    std::unique_ptr<MgbaCore> lent;
    {
        std::lock_guard<Mutex> lg(m_lock);
        if (!m_aside){
            return;
        }
        take_place_locked(m_aside);
        lent = std::move(m_aside);
    }
    m_cv.notify_all();
    m_logger.log("Built-in mGBA: the game that was put aside goes on where it was.");
}
bool MgbaBuiltIn::is_set_aside() const{
    std::lock_guard<Mutex> lg(m_lock);
    return (bool)m_aside;
}

std::string MgbaBuiltIn::put_back_save(const std::vector<uint8_t>& save, std::vector<uint8_t>& before){
    if (!ok() || m_options.rom_path.empty()){
        return "The game is not in a file.";
    }
    const std::string& rom = m_options.rom_path;
    const std::string save_path = m_options.save_path.empty() ? MgbaCore::default_save_path(rom) : m_options.save_path;
    const auto write = [](const std::string& path, const std::vector<uint8_t>& bytes){
        std::ofstream file(utf8_path(path), std::ios::binary | std::ios::trunc);
        file.write(reinterpret_cast<const char*>(bytes.data()), (std::streamsize)bytes.size());
        file.close();
        return !file.fail();
    };
    //  First beside the game that runs: whether the game file is still there,
    //  and takes this save.
    {
        const std::string trial_path = save_path + ".trial";
        std::string error;
        if (!write(trial_path, save)){
            error = "Cannot write in the folder of the save.";
        }else{
            MgbaCore trial;
            error = trial.load_rom_file(rom, trial_path);
            if (error.empty() && trial.game_code() != m_game_code){
                error = "The game file is not the game that runs any more.";
            }
        }
        std::error_code ec;
        std::filesystem::remove(utf8_path(trial_path), ec);
        if (!error.empty()){
            return error;
        }
    }
    {
        std::lock_guard<Mutex> lg(m_lock);
        if (m_driven || m_aside){
            return "A program plays this game now.";
        }
        before = m_core->save_data();
        const uint64_t frame = m_core->frame();
        //  The game lets go of its save before the file is written.
        const auto start = [&](const std::vector<uint8_t>& bytes){
            m_core = std::make_unique<MgbaCore>();
            if (!write(save_path, bytes)){
                return std::string("Cannot write the save ") + save_path + ".";
            }
            return m_core->load_rom_file(rom, save_path);
        };
        const std::string error = start(save);
        if (!error.empty()){
            //  Back to what it was.
            if (!start(before).empty()){
                (void)m_core->load_rom_file(rom, save_path);
            }
        }
        m_core->count_from(frame);
        m_pending.clear();
        m_held.reset();
        m_reset_clock = true;
        if (!error.empty()){
            return error;
        }
    }
    m_cv.notify_all();
    m_logger.log("Built-in mGBA: an older save was put back; the game starts anew with it.");
    return std::string();
}


std::unique_ptr<MgbaBuiltIn::Drive> MgbaBuiltIn::drive(){
    if (!ok()){
        return nullptr;
    }
    {
        const Lock lg(*this);
        if (m_driven){
            return nullptr;
        }
        m_driven = true;
        m_held.reset();
        m_pending.clear();
    }
    return std::unique_ptr<Drive>(new Drive(*this));
}
MgbaBuiltIn::Drive::Drive(MgbaBuiltIn& emulator)
    : m_emulator(emulator)
    , m_first(emulator.latest_frame().number)
    , m_start(std::chrono::steady_clock::now())
{}
MgbaBuiltIn::Drive::~Drive(){
    {
        const Lock lg(m_emulator);
        m_emulator.m_core->skip_pictures(0);
        m_emulator.m_core->set_keys(0);
        m_emulator.m_core->count_from(number());
        m_emulator.m_held.reset();
        m_emulator.m_pending.clear();
        m_emulator.m_reset_clock = true;
        m_emulator.m_driven = false;
    }
    m_emulator.m_cv.notify_all();
}
//  The frame that a console would be at by now.
uint64_t MgbaBuiltIn::Drive::number() const{
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - m_start).count();
    return m_first + (seconds > 0 ? (uint64_t)(seconds * MgbaCore::FRAMES_PER_SECOND) : 0);
}
void MgbaBuiltIn::Drive::run(uint16_t keys, uint32_t frames){
    MgbaBuiltIn& emulator = m_emulator;
    for (uint32_t c = 0; c < frames; c++){
        while (emulator.m_waiting.load() > 0){
            std::this_thread::yield();
        }
        std::lock_guard<Mutex> lg(emulator.m_lock);
        MgbaCore& core = *emulator.m_core;
        core.set_keys(keys);
        core.run_frame();
        emulator.m_frames_run++;
        emulator.m_driven_frames++;
        const uint64_t now = number();
        core.count_from(now);
        Frame& latest = emulator.m_latest;
        if (now > latest.number || !latest.pixels){
            auto pixels = std::make_shared<std::vector<uint32_t>>(latest.width * latest.height);
            core.copy_frame(pixels->data());
            latest.number = now;
            latest.pixels = std::move(pixels);
        }
    }
}
std::vector<uint8_t> MgbaBuiltIn::Drive::read(uint32_t address, size_t bytes, int bank) const{
    const Lock lg(m_emulator);
    return m_emulator.m_core->read_bank(address, bytes, bank);
}
void MgbaBuiltIn::Drive::reset(){
    const Lock lg(m_emulator);
    m_emulator.m_core->reset();
    m_emulator.m_core->count_from(number());
}
void MgbaBuiltIn::Drive::skip_pictures(int frames){
    const Lock lg(m_emulator);
    m_emulator.m_core->skip_pictures(frames);
}
std::vector<uint8_t> MgbaBuiltIn::Drive::state() const{
    const Lock lg(m_emulator);
    return m_emulator.m_core->save_state_bytes();
}
bool MgbaBuiltIn::Drive::set_state(const std::vector<uint8_t>& state){
    const Lock lg(m_emulator);
    const bool ok = m_emulator.m_core->load_state_bytes(state);
    m_emulator.m_core->count_from(number());
    return ok;
}


void MgbaBuiltIn::run_loop(){
    WallClock next = current_time();
    std::unique_lock<Mutex> lg(m_lock);
    while (!m_stopping){
        if (m_driven){
            //  A program runs the frames.
            m_stalled = false;
            m_reset_clock = true;
            m_cv.wait_for(lg, std::chrono::milliseconds(50));
            continue;
        }
        const uint64_t frame = m_core->frame();

        //  Paced: hold at the granted frame until a later GRANT.
        const bool has_client = m_client || m_local_client;
        if (m_grant && has_client && frame >= *m_grant){
            if (!m_stalled){
                m_stalled = true;
                m_stall_start = current_time();
            }else if (
                m_options.stall_limit.count() > 0 &&
                current_time() - m_stall_start > m_options.stall_limit
            ){
                m_logger.log(std::format(
                    "Built-in mGBA: no GRANT for {} s; dropping the grant and running free.",
                    m_options.stall_limit.count()
                ), COLOR_ORANGE);
                m_grant.reset();
                m_stalled = false;
                m_reset_clock = true;
                continue;
            }
            m_cv.wait_for(lg, std::chrono::milliseconds(50));
            continue;
        }
        m_stalled = false;

        apply_due_locked(frame);
        m_core->set_keys(m_held.value_or(0));
        m_core->run_frame();
        m_frames_run++;

        auto pixels = std::make_shared<std::vector<uint32_t>>(m_latest.width * m_latest.height);
        m_core->copy_frame(pixels->data());
        m_latest.number = m_core->frame();
        m_latest.pixels = std::move(pixels);

        //  Free running (no client, or no GRANT yet): keep to the console's own
        //  speed times "speed". Paced, the client's grants set the speed.
        const bool paced = m_grant && has_client;
        if (paced || m_options.speed <= 0){
            m_reset_clock = true;
            if (m_options.speed <= 0 && !paced){
                //  Let the socket threads in between frames.
                lg.unlock();
                std::this_thread::yield();
                lg.lock();
            }
            continue;
        }
        const WallClock now = current_time();
        if (m_reset_clock || now - next > std::chrono::milliseconds(250)){
            //  Late by more than a few frames (a slow computer, a pause):
            //  start again from now instead of rushing to catch up.
            m_reset_clock = false;
            next = now;
        }
        next += std::chrono::duration_cast<WallDuration>(
            std::chrono::duration<double>(1.0 / (MgbaCore::FRAMES_PER_SECOND * m_options.speed))
        );
        const WallClock after = current_time();
        if (next > after){
            m_cv.wait_for(lg, next - after, [this]{ return m_stopping || m_reset_clock; });
        }
    }
}

void MgbaBuiltIn::apply_due_locked(uint64_t frame){
    while (!m_pending.empty() && m_pending.front().frame <= frame){
        const KeysEntry entry = m_pending.front();
        m_pending.pop_front();
        if (!m_held || *m_held != entry.mask){
            m_applied_frame = frame;
            m_applied_mask = entry.mask;
        }
        m_held = entry.mask;
    }
}

void MgbaBuiltIn::drop_client_locked(const std::string& reason){
    if (!m_client && !m_local_client){
        return;
    }
    m_logger.log("Built-in mGBA: client disconnected (" + reason + "); keys released, running free.");
    m_client.reset();
    m_local_client = false;
    m_inbuf.clear();
    m_grant.reset();
    m_pending.clear();
    m_held.reset();
    m_reset_clock = true;
    m_cv.notify_all();
}


std::string MgbaBuiltIn::frame_path(const std::string& asked) const{
    if (!m_options.frame_path.empty()){
        return m_options.frame_path;
    }
    if (asked.ends_with(".png")){
        return asked;
    }
    std::error_code ec;
    std::filesystem::path dir = std::filesystem::temp_directory_path(ec);
    if (ec){
        dir = ".";
    }
    return path_utf8(dir / std::format("aiplaysall-mgba-{}.png", m_port));
}


std::string MgbaBuiltIn::handle_line_locked(std::string_view line, bool& bye){
    std::vector<std::string_view> words = split_words(line);
    if (words.empty()){
        return std::string();
    }
    const std::string_view cmd = words[0];
    const uint64_t cur = m_core->frame();

    if (cmd == "HELLO"){
        if (words.size() < 2 || words[1] != "1"){
            return "ERR version 1";
        }
        return std::format("OK 1 {} builtin-{} paced", m_game_code, MgbaCore::library_version());
    }
    if (cmd == "GRANT"){
        std::optional<uint64_t> f = words.size() >= 2 ? to_int(words[1]) : std::nullopt;
        if (!f){
            return "ERR usage GRANT <frame>";
        }
        if (*f >= KeySender::RUN_ON_GRANT){
            //  The goodbye of the controller: run on by itself. As a grant it
            //  is never reached, and the loop would run flat out without ever
            //  letting go of the lock.
            m_grant.reset();
            m_reset_clock = true;
        }else{
            m_grant = *f;
            //  Somebody is there: the limit on a stall counts from here. (A
            //  program that thinks says "GRANT 0" every few seconds.)
            m_stalled = false;
        }
        m_cv.notify_all();
        return std::format("OK {}", cur);
    }
    if (cmd == "KEYS"){
        std::optional<uint64_t> f = words.size() >= 3 ? to_int(words[1]) : std::nullopt;
        std::optional<uint64_t> mask = words.size() >= 3 ? to_int(words[2]) : std::nullopt;
        if (!f || !mask || *mask > KEY_MASK_MAX){
            return "ERR usage KEYS <frame> <mask 0..1023>";
        }
        auto iter = m_pending.end();
        while (iter != m_pending.begin() && std::prev(iter)->frame > *f){
            --iter;
        }
        m_pending.insert(iter, KeysEntry{*f, (uint16_t)*mask});
        if (*f < cur){
            apply_due_locked(cur);
            return std::format("LATE {}", cur - *f);
        }
        return "OK";
    }
    if (cmd == "FRAME"){
        const std::string path = frame_path(rest_of_line(line));
        if (!write_png(path, m_latest)){
            return "ERR internal cannot write " + path;
        }
        return std::format("FRAME {} {} {} {}", m_latest.number, m_latest.width, m_latest.height, path);
    }
    if (cmd == "SAVE" || cmd == "LOAD"){
        const std::string file = rest_of_line(line);
        if (file.empty()){
            return std::format("ERR usage {} <file>", cmd);
        }
        if (cmd == "SAVE"){
            if (!m_core->save_state(file).empty()){
                return "ERR save failed";
            }
            return std::format("OK {}", cur);
        }
        if (!m_core->load_state(file).empty()){
            return "ERR load failed";
        }
        m_pending.clear();
        const uint64_t loaded = m_core->frame();
        if (m_grant){
            m_grant = loaded;
        }
        return std::format("OK {}", loaded);
    }
    if (cmd == "RESET"){
        m_pending.clear();
        m_core->reset();
        if (m_grant){
            m_grant = m_core->frame();
        }
        return "OK";
    }
    if (cmd == "READ"){
        //  (Of a bank of a Game Boy game: MgbaLink::banked_address().)
        std::optional<uint64_t> address = words.size() >= 3 ? to_number(words[1]) : std::nullopt;
        std::optional<uint64_t> length = words.size() >= 3 ? to_int(words[2]) : std::nullopt;
        if (!address || !length || *length < 1 || *length > READ_MAX || *address + *length > 0x100000000ull){
            return std::format("ERR usage READ <address> <length 1..{}>", READ_MAX);
        }
        std::vector<uint8_t> data = m_core->read((uint32_t)*address, (size_t)*length);
        std::string reply = "OK ";
        reply.reserve(3 + 2 * data.size());
        static const char HEX[] = "0123456789ABCDEF";
        for (uint8_t byte : data){
            reply += HEX[byte >> 4];
            reply += HEX[byte & 15];
        }
        return reply;
    }
    if (cmd == "BYE"){
        bye = true;
        return "OK BYE";
    }
    if (cmd == "STATUS"){
        return std::format(
            "OK frame={} keys={} read_frame={} read_keys={} applied_frame={} applied_mask={} grant={} mode=paced",
            cur, m_core->keys(),
            cur, m_core->keys(),
            opt_text(m_applied_frame),
            m_applied_mask ? std::to_string(*m_applied_mask) : std::string("-"),
            opt_text(m_grant)
        );
    }
    return std::format("ERR unknown {}", cmd);
}

std::string MgbaBuiltIn::command(std::string_view line){
    const Lock lg(*this);
    bool bye = false;
    std::string reply = handle_line_locked(line, bye);
    if (bye && m_local_client){
        drop_client_locked("BYE");
    }
    return reply;
}
bool MgbaBuiltIn::attach_local_client(){
    const Lock lg(*this);
    if (m_client || m_local_client){
        return false;
    }
    m_local_client = true;
    m_grant.reset();
    m_pending.clear();
    m_held.reset();
    m_logger.log("Built-in mGBA: client connected (in this program).");
    return true;
}
std::vector<uint8_t> MgbaBuiltIn::save_data() const{
    const Lock lg(*this);
    return m_core->save_data();
}
std::vector<uint8_t> MgbaBuiltIn::players_save_data() const{
    const Lock lg(*this);
    return (m_aside ? m_aside : m_core)->save_data();
}
std::vector<uint8_t> MgbaBuiltIn::read_memory(uint32_t address, size_t bytes) const{
    const Lock lg(*this);
    return m_core->read(address, bytes);
}


void MgbaBuiltIn::on_listen_finished(const std::string& error_message){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_listen_result = error_message;
    }
    m_cv.notify_all();
}
void MgbaBuiltIn::on_connect(AbstractServerSocket::ConnectionPtr connection){
    {
        const Lock lg(*this);
        if (!m_local_client){
            m_client = std::move(connection);
            m_inbuf.clear();
            m_grant.reset();
            m_pending.clear();
            m_held.reset();
            m_logger.log("Built-in mGBA: client connected.");
            return;
        }
    }
    const std::string busy = "ERR busy\n";
    connection->send(busy.data(), busy.size(), std::chrono::seconds(5));
    connection->close();
}
void MgbaBuiltIn::on_receive_data(AbstractServerSocket::ConnectionPtr connection, const void* data, size_t bytes){
    std::vector<std::string> replies;
    bool bye = false;
    bool too_long = false;
    {
        const Lock lg(*this);
        if (m_client != connection){
            return;
        }
        m_inbuf.append(static_cast<const char*>(data), bytes);
        size_t start = 0;
        while (!bye){
            const size_t nl = m_inbuf.find('\n', start);
            if (nl == std::string::npos){
                break;
            }
            std::string_view line(m_inbuf.data() + start, nl - start);
            if (!line.empty() && line.back() == '\r'){
                line.remove_suffix(1);
            }
            std::string reply = handle_line_locked(line, bye);
            if (!reply.empty()){
                replies.emplace_back(std::move(reply));
            }
            start = nl + 1;
        }
        m_inbuf.erase(0, start);
        if (m_inbuf.size() > MAX_LINE){
            too_long = true;
        }
    }
    for (const std::string& reply : replies){
        const std::string line = reply + "\n";
        connection->send(line.data(), line.size(), std::chrono::seconds(5));
    }
    if (bye || too_long){
        connection->close();
        const Lock lg(*this);
        if (m_client == connection){
            drop_client_locked(bye ? "BYE" : "line too long");
        }
    }
}
void MgbaBuiltIn::on_disconnect(AbstractServerSocket::ConnectionPtr connection, const std::string& error_message){
    const Lock lg(*this);
    if (m_client == connection){
        drop_client_locked(error_message.empty() ? std::string("end of stream") : error_message);
    }
}



namespace{

struct BuiltInHolder{
    Mutex lock;
    std::shared_ptr<MgbaBuiltIn> running;
    std::unique_ptr<SaveBackupWatch> backups;
};
BuiltInHolder& holder(){
    static BuiltInHolder instance;
    return instance;
}

}  // namespace

std::shared_ptr<MgbaBuiltIn> builtin_mgba(const std::string& rom_path, const std::string& save_path){
    BuiltInHolder& h = holder();
    std::lock_guard<Mutex> lg(h.lock);
    if (h.running && h.running->ok() && h.running->rom_path() == rom_path){
        return h.running;
    }
    //  One game at a time: stop the one that runs (its save is written).
    h.backups.reset();
    h.running.reset();
    MgbaBuiltIn::Options options;
    options.rom_path = rom_path;
    options.save_path = save_path;
    //  The virtual clock waits for the threads of the socket, and those are
    //  never idle.
    options.listen = virtual_clock() == nullptr;
    //  It outlives the program page that asked for it, so it does not log with
    //  the logger of that page.
    auto emulator = std::make_shared<MgbaBuiltIn>(global_logger_tagged(), GlobalThreadPools::unlimited_normal(), std::move(options));
    if (emulator->ok()){
        h.running = emulator;
        //  (Not in a run with the virtual clock, which is no game of the player.)
        if (virtual_clock() == nullptr){
            h.backups = std::make_unique<SaveBackupWatch>(emulator);
        }
    }
    return emulator;
}
std::shared_ptr<MgbaBuiltIn> running_builtin_mgba(){
    BuiltInHolder& h = holder();
    std::lock_guard<Mutex> lg(h.lock);
    return h.running;
}
void stop_builtin_mgba(){
    std::shared_ptr<MgbaBuiltIn> running;
    std::unique_ptr<SaveBackupWatch> backups;
    {
        BuiltInHolder& h = holder();
        std::lock_guard<Mutex> lg(h.lock);
        backups = std::move(h.backups);
        running = std::move(h.running);
    }
    backups.reset();
    running.reset();
}



//
//  Tests: a tiny made-up game for each console, written here (no Nintendo
//  code or picture). It writes "AIPL" to the console's memory and then, in a
//  loop, the keys as the console reads them (4 bytes on, pressed = 0), a
//  counter (8 bytes on), and its picture: one color while A is held, another
//  if not.
//

namespace{

//  The Game Boy Advance: "AIPL" at 0x02000000, and the top-left pixel green
//  while A is held, red if not.
std::vector<uint8_t> make_test_rom_gba(){
    std::vector<uint8_t> rom(0x400, 0);
    auto put32 = [&](size_t at, uint32_t word){
        rom[at + 0] = (uint8_t)(word >> 0);
        rom[at + 1] = (uint8_t)(word >> 8);
        rom[at + 2] = (uint8_t)(word >> 16);
        rom[at + 3] = (uint8_t)(word >> 24);
    };
    put32(0x00, 0xEA00002E);    //  b 0xC0
    const char title[] = "AIPLAYSALL  AIPT01";
    for (size_t c = 0; c < 18; c++){
        rom[0xA0 + c] = (uint8_t)title[c];
    }
    rom[0xB2] = 0x96;
    uint8_t check = 0;
    for (size_t c = 0xA0; c < 0xBD; c++){
        check = (uint8_t)(check - rom[c]);
    }
    rom[0xBD] = (uint8_t)(check - 0x19);
    //  Assembled with arm-none-eabi-as from:
    //      mov r0, #0x04000000;  ldr r1, =0x0403;  strh r1, [r0]
    //      mov r2, #0x02000000;  ldr r3, =0x4C504941;  str r3, [r2]
    //      mov r4, #0x06000000;  mov r6, #0;  ldr r7, =0x04000130
    //  loop:
    //      ldrh r8, [r7];  strh r8, [r2, #4];  add r6, r6, #1;  str r6, [r2, #8]
    //      tst r8, #1;  moveq r9, #0x03E0;  movne r9, #0x001F;  strh r9, [r4];  b loop
    //      .pool
    const uint32_t code[] = {
        0xE3A00301, 0xE59F103C, 0xE1C010B0, 0xE3A02402, 0xE59F3034, 0xE5823000,
        0xE3A04406, 0xE3A06000, 0xE59F7028, 0xE1D780B0, 0xE1C280B4, 0xE2866001,
        0xE5826008, 0xE3180001, 0x03A09E3E, 0x13A0901F, 0xE1C490B0, 0xEAFFFFF6,
        0x00000403, 0x4C504941, 0x04000130,
    };
    for (size_t c = 0; c < sizeof(code) / sizeof(code[0]); c++){
        put32(0xC0 + 4 * c, code[c]);
    }
    return rom;
}

//  The Game Boy, and with "color" the Game Boy Color: "AIPL" at 0xC000, and the
//  whole screen black while A is held, white if not. It writes an "S" to the
//  cartridge's memory, which a battery keeps (the game's own save). "code"
//  false: the title goes on where a later game has its code, as in the first
//  games.
std::vector<uint8_t> make_test_rom_gb(bool color, bool code){
    std::vector<uint8_t> rom(0x8000, 0);
    //  nop;  jp $0150
    const uint8_t entry[] = {0x00, 0xC3, 0x50, 0x01};
    std::copy(std::begin(entry), std::end(entry), rom.begin() + 0x100);
    //  The four bytes by which libmgba knows a Game Boy game.
    const uint8_t mark[] = {0xCE, 0xED, 0x66, 0x66};
    std::copy(std::begin(mark), std::end(mark), rom.begin() + 0x104);
    const std::string title = code ? std::string("AIPLAYSALL\0AIPG", 15) : "AIPLAYSALL TWO";
    std::copy(title.begin(), title.end(), rom.begin() + 0x134);
    rom[0x143] = color ? 0xC0 : 0x00;
    rom[0x147] = 0x1B;      //  A cartridge with 8 KB of memory and a battery.
    rom[0x149] = 0x02;
    rom[0x14B] = 0x33;
    uint8_t check = 0;
    for (size_t c = 0x134; c < 0x14D; c++){
        check = (uint8_t)(check - rom[c] - 1);
    }
    rom[0x14D] = check;
    const uint8_t program[] = {
        0x3E, 0x0A, 0xEA, 0x00, 0x00,   //      ld a, $0A;  ld ($0000), a      (the cartridge's memory on)
        0x3E, 0x53, 0xEA, 0x00, 0xA0,   //      ld a, "S";  ld ($A000), a
        0x21, 0x00, 0xC0,               //      ld hl, $C000
        0x3E, 0x41, 0x22,               //      ld a, "A";  ld (hl+), a
        0x3E, 0x49, 0x22,               //      ld a, "I";  ld (hl+), a
        0x3E, 0x50, 0x22,               //      ld a, "P";  ld (hl+), a
        0x3E, 0x4C, 0x22,               //      ld a, "L";  ld (hl+), a
        0x11, 0x00, 0x00,               //      ld de, 0
        0x3E, 0x10, 0xE0, 0x00,         //  loop:  ld a, $10;  ldh ($00), a    (the buttons, not the d-pad)
        0xF0, 0x00, 0xF0, 0x00,         //      ldh a, ($00);  ldh a, ($00)
        0xEA, 0x04, 0xC0, 0x47,         //      ld ($C004), a;  ld b, a
        0x13,                           //      inc de
        0x7B, 0xEA, 0x08, 0xC0,         //      ld a, e;  ld ($C008), a
        0x7A, 0xEA, 0x09, 0xC0,         //      ld a, d;  ld ($C009), a
        0x0E, 0x00,                     //      ld c, $00                      (white)
        0xCB, 0x40, 0x20, 0x02,         //      bit 0, b;  jr nz, +2
        0x0E, 0xFF,                     //      ld c, $FF                      (black)
        0x79, 0xE0, 0x47,               //      ld a, c;  ldh ($47), a         (the Game Boy's palette)
        0x3E, 0x80, 0xE0, 0x68,         //      ld a, $80;  ldh ($68), a       (the Game Boy Color's first color)
        0x79, 0x2F,                     //      ld a, c;  cpl
        0xE0, 0x69, 0xE0, 0x69,         //      ldh ($69), a;  ldh ($69), a
        0x18, 0xD4,                     //      jr loop
    };
    std::copy(std::begin(program), std::end(program), rom.begin() + 0x150);
    return rom;
}

uint32_t read32(const std::vector<uint8_t>& data, size_t at){
    return (uint32_t)data[at] | ((uint32_t)data[at + 1] << 8) | ((uint32_t)data[at + 2] << 16) | ((uint32_t)data[at + 3] << 24);
}

//  What a made-up game shows, and where.
struct TestGame{
    std::string console;
    std::vector<uint8_t> rom;
    std::string code;
    std::string title;
    size_t width;
    size_t height;
    //  Where "AIPL" is; the keys and the counter come after it.
    uint32_t memory;
    //  The bits of the keys there (A is bit 0).
    uint32_t key_bits;
    //  0xRRGGBB of the top-left pixel ("whole_screen": of every pixel).
    uint32_t color_free;
    uint32_t color_held;
    bool whole_screen;
};

bool is_color(uint32_t pixel, uint32_t color){
    for (int shift = 0; shift < 24; shift += 8){
        const int difference = (int)((pixel >> shift) & 0xff) - (int)((color >> shift) & 0xff);
        if (difference < -0x40 || difference > 0x40){
            return false;
        }
    }
    return true;
}

//  How long the tests below wait for an answer or for a frame. Long: it is only
//  there for what never comes. On Windows the threads of the pool have a low
//  priority, so on a computer with work for every core an answer can take longer
//  than the 5 seconds that a connection waits by itself.
constexpr std::chrono::seconds TEST_PATIENCE(60);

class Test_MgbaBuiltIn : public UnitTest{
public:
    explicit Test_MgbaBuiltIn(TestGame game)
        : UnitTest("AIPlaysAll::MgbaBuiltIn - libmgba runs a made-up " + game.console +
            " game: keys, memory, picture, grant, save state, MgbaLink over TCP")
        , m_game(std::move(game))
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        auto wait_for = [](auto&& condition){
            const WallClock deadline = current_time() + TEST_PATIENCE;
            while (!condition()){
                if (current_time() > deadline){
                    return false;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            return true;
        };
        auto shows = [&](const MgbaBuiltIn::Frame& frame, uint32_t color){
            if (!frame.pixels || frame.pixels->size() != m_game.width * m_game.height){
                return false;
            }
            return m_game.whole_screen
                ? std::all_of(frame.pixels->begin(), frame.pixels->end(), [&](uint32_t pixel){ return is_color(pixel, color); })
                : is_color((*frame.pixels)[0], color);
        };

        MgbaBuiltIn::Options options;
        options.rom_bytes = m_game.rom;
        std::mt19937 rng{std::random_device{}()};
        //  Below 49152: Windows hands out ports from there for outgoing
        //  connections, and reserves blocks of them (WSA error 10013).
        options.first_port = (uint16_t)(20000 + rng() % 12000);
        options.port_tries = 10;
        const double speed = 4.0;
        options.speed = speed;
        MgbaBuiltIn emulator(logger, GlobalThreadPools::unlimited_normal(), std::move(options));
        if (!emulator.ok()){
            return UnitTestResult("The built-in mGBA did not start: " + emulator.error());
        }
        check(emulator.game_code() == m_game.code, "game code " + m_game.code + ", got " + emulator.game_code());
        check(emulator.game_title() == m_game.title, "game title " + m_game.title + ", got " + emulator.game_title());
        check(wait_for([&]{ return emulator.frames_run() >= 10; }), "10 frames run");

        //  In the program itself.
        const std::string read_magic = std::format("READ 0x{:08x} 4", m_game.memory);
        check(emulator.command("HELLO 1").starts_with("OK 1 " + m_game.code + " builtin-"), "HELLO: " + emulator.command("HELLO 1"));
        check(emulator.command("HELLO 2") == "ERR version 1", "HELLO 2");
        check(emulator.command("NOPE") == "ERR unknown NOPE", "unknown command");
        check(emulator.command(read_magic) == "OK 4149504C", "READ magic: " + emulator.command(read_magic));
        check(emulator.command("READ 0 0").starts_with("ERR usage READ"), "READ 0 bytes");
        check(emulator.command("KEYS 1 2000").starts_with("ERR usage KEYS"), "KEYS out of range");

        //  The picture while A is not held.
        MgbaBuiltIn::Frame frame = emulator.latest_frame();
        check(frame.width == m_game.width && frame.height == m_game.height,
            std::format("a picture of {} x {}, got {} x {}", m_game.width, m_game.height, frame.width, frame.height));
        check(shows(frame, m_game.color_free),
            std::format("the picture is {:06x}, got {:08x}", m_game.color_free, frame.pixels ? (*frame.pixels)[0] : 0));

        {
            //  FRAME: the picture as a PNG, for a client in another program.
            std::optional<FrameReply> reply = parse_frame_reply(emulator.command("FRAME"));
            check(reply && reply->width == m_game.width && reply->height == m_game.height, "FRAME reply");
            if (reply){
                std::error_code ec;
                check(std::filesystem::file_size(utf8_path(reply->path), ec) > 100 && !ec, "FRAME wrote a PNG");
                std::filesystem::remove(utf8_path(reply->path), ec);
            }

            //  In the file that the client names, as bridge.lua does.
            const std::string asked = path_utf8(
                std::filesystem::temp_directory_path() / std::format("aiplaysall mgba test {}.png", emulator.port())
            );
            reply = parse_frame_reply(emulator.command("FRAME " + asked));
            check(reply && reply->path == asked, "FRAME with a path");
            std::error_code ec;
            check(std::filesystem::remove(utf8_path(asked), ec) && !ec, "FRAME wrote the PNG where it was asked to");
            check(
                emulator.command("FRAME " + asked + "/no such folder.png").starts_with("ERR"),
                "FRAME says that it could not write the PNG"
            );
            reply = parse_frame_reply(emulator.command("FRAME " + asked + ".txt"));
            check(reply && reply->path != asked + ".txt", "FRAME writes over no other file than a PNG");
            if (reply){
                std::filesystem::remove(utf8_path(reply->path), ec);
            }
        }

        //  Through the socket, as the program's video source and controller do.
        Connection connection(logger, GlobalThreadPools::unlimited_normal(), "127.0.0.1", emulator.port(), TEST_PATIENCE);
        try{
            HelloReply hello = connection.open();
            check(hello.game_code == m_game.code && hello.mode == "paced" && hello.bridge_version.starts_with("builtin-"), "HELLO over TCP");

            std::vector<uint8_t> memory = connection.read_memory(m_game.memory, 12);
            check(memory.size() == 12 && read32(memory, 0) == 0x4C504941, "READ over TCP: the magic");
            check(memory.size() == 12 && (read32(memory, 4) & m_game.key_bits) == m_game.key_bits, "no key held");
            const uint32_t counter = memory.size() == 12 ? read32(memory, 8) : 0;
            check(counter > 0, "the game's counter runs");

            //  Hold A from now on.
            const uint64_t now = emulator.latest_frame().number;
            connection.keys(now, 1);
            check(wait_for([&]{
                std::vector<uint8_t> keys = connection.read_memory(m_game.memory + 4, 2);
                return keys.size() == 2 && (keys[0] & 1) == 0;
            }), "A held: the game reads it");
            check(wait_for([&]{ return shows(emulator.latest_frame(), m_game.color_held); }),
                std::format("A held: the picture is {:06x}", m_game.color_held));
            connection.keys(emulator.latest_frame().number, 0);

            //  A GRANT for a frame that has already run holds the game where
            //  it is. (Free running, the game can be past "now + 5" before a
            //  GRANT gets there over TCP, so the test first holds it still.)
            connection.command("GRANT 0");
            const uint64_t held = emulator.latest_frame().number;
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            check(emulator.latest_frame().number == held, std::format("holds at an old grant: {}, at {}", held, emulator.latest_frame().number));

            //  Paced: runs to the grant, then waits there.
            const uint64_t grant = held + 5;
            connection.command(std::format("GRANT {}", grant));
            check(wait_for([&]{ return emulator.latest_frame().number == grant; }), "runs to the grant");
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            check(emulator.latest_frame().number == grant, std::format("waits at the grant {}, at {}", grant, emulator.latest_frame().number));

            //  A save state, and back to it. (mGBA keeps counting frames
            //  across a LOAD, as in bridge.lua; the game's memory goes back.)
            const uint32_t counter_at = m_game.memory + 8;
            const std::filesystem::path state = std::filesystem::temp_directory_path() / std::format("aiplaysall-mgba-test-{}.ss0", emulator.port());
            const std::string state_text = path_utf8(state);
            std::optional<uint64_t> saved = parse_ok_frame_reply(connection.command("SAVE " + state_text));
            check(saved && *saved == grant, "SAVE at the grant");
            const uint32_t counter_saved = read32(connection.read_memory(counter_at, 4), 0);
            connection.command(std::format("GRANT {}", grant + 30));
            check(wait_for([&]{ return emulator.latest_frame().number == grant + 30; }), "runs on to a later grant");
            const uint32_t counter_later = read32(connection.read_memory(counter_at, 4), 0);
            check(counter_later != counter_saved, "the game's counter moved on");
            std::optional<uint64_t> loaded = parse_ok_frame_reply(connection.command("LOAD " + state_text));
            check(loaded.has_value(), "LOAD");
            //  Held at the loaded frame until the next GRANT: nothing runs.
            const uint32_t counter_loaded = read32(connection.read_memory(counter_at, 4), 0);
            check(counter_loaded == counter_saved, std::format("LOAD: the game's memory as saved ({} = {})", counter_loaded, counter_saved));
            std::error_code ec;
            std::filesystem::remove(state, ec);

            //  The goodbye of the controller: the game runs on at its own
            //  speed, and the emulator still answers. (By the clock: 200 ms are
            //  more on a busy computer.)
            const uint64_t run_on = emulator.frames_run();
            const WallClock run_on_at = current_time();
            connection.command(std::format("GRANT {}", KeySender::RUN_ON_GRANT));
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            check(wait_for([&]{ return emulator.frames_run() > run_on; }), "runs on after the last grant");
            const uint64_t ran = emulator.frames_run() - run_on;
            const double seconds = std::chrono::duration<double>(current_time() - run_on_at).count();
            check((double)ran <= seconds * 60 * speed + 2, std::format("runs on after the last grant: {} frames in {} seconds", ran, seconds));

            connection.close();
        }catch (Exception& e){
            check(false, "over TCP: " + e.message());
        }

        //  Without a client it runs free again.
        const uint64_t before = emulator.frames_run();
        check(wait_for([&]{ return emulator.frames_run() > before + 5; }), "runs free after BYE");

        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }

private:
    const TestGame m_game;
};

//  A game from a file: its own save lands next to it as .sav.
class Test_MgbaBuiltIn_File : public UnitTest{
public:
    Test_MgbaBuiltIn_File()
        : UnitTest("AIPlaysAll::MgbaBuiltIn - a Game Boy game from a file, with its save next to it")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::mt19937 rng{std::random_device{}()};
        const std::filesystem::path folder = std::filesystem::temp_directory_path() / std::format("aiplaysall-mgba-test-{}", rng());
        std::filesystem::create_directory(folder);
        //  (A name that is not plain ASCII, as "Pokemon" with its accent is not.)
        const std::filesystem::path rom_path = folder / std::filesystem::path(u8"Gam\u00e9.gbc");
        {
            const std::vector<uint8_t> rom = make_test_rom_gb(true, true);
            std::ofstream file(rom_path, std::ios::binary);
            file.write(reinterpret_cast<const char*>(rom.data()), (std::streamsize)rom.size());
        }
        std::string error;
        {
            MgbaBuiltIn::Options options;
            options.rom_path = path_utf8(rom_path);
            options.first_port = (uint16_t)(20000 + rng() % 12000);
            options.speed = 0;
            const MgbaBuiltIn emulator(logger, GlobalThreadPools::unlimited_normal(), std::move(options));
            error = emulator.error();
            const WallClock deadline = current_time() + TEST_PATIENCE;
            while (error.empty() && emulator.frames_run() < 10 && current_time() < deadline){
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        }
        std::string save;
        {
            std::ifstream file(folder / std::filesystem::path(u8"Gam\u00e9.sav"), std::ios::binary);
            save.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        }
        std::error_code ec;
        std::filesystem::remove_all(folder, ec);
        if (!error.empty()){
            return UnitTestResult("The game did not start: " + error);
        }
        if (save.size() != 0x2000 || save[0] != 'S'){
            return UnitTestResult(std::format("The save has {} bytes, or not what the game wrote.", save.size()));
        }
        return UnitTestResult(true);
    }
};

//  The player's game is put aside for another run of the same game, and comes
//  back as it was: its memory, its save, and frame numbers that only go up.
class Test_MgbaBuiltIn_Aside : public UnitTest{
public:
    Test_MgbaBuiltIn_Aside()
        : UnitTest("AIPlaysAll::MgbaBuiltIn - the game is put aside and comes back where it was")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        std::mt19937 rng{std::random_device{}()};
        const std::filesystem::path folder = std::filesystem::temp_directory_path() / std::format("aiplaysall-mgba-test-{}", rng());
        std::filesystem::create_directory(folder);
        const std::filesystem::path rom_path = folder / "Game.gba";
        {
            const std::vector<uint8_t> rom = make_test_rom_gba();
            std::ofstream file(rom_path, std::ios::binary);
            file.write(reinterpret_cast<const char*>(rom.data()), (std::streamsize)rom.size());
        }
        {
            MgbaBuiltIn::Options options;
            options.rom_path = path_utf8(rom_path);
            options.first_port = (uint16_t)(20000 + rng() % 12000);
            options.speed = 0;
            MgbaBuiltIn emulator(logger, GlobalThreadPools::unlimited_normal(), std::move(options));
            auto wait_for = [](auto&& condition){
                const WallClock deadline = current_time() + TEST_PATIENCE;
                while (!condition()){
                    if (current_time() > deadline){
                        return false;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                }
                return true;
            };
            //  The game's own counter ("OK <4 bytes, the lowest first>").
            auto counter = [&]{
                const std::string reply = emulator.command("READ 0x02000008 4");
                uint32_t value = 0;
                for (size_t c = 0; c < 4 && reply.size() == 11; c++){
                    value |= (uint32_t)std::stoul(reply.substr(3 + 2 * c, 2), nullptr, 16) << (8 * c);
                }
                return value;
            };
            check(emulator.ok(), "starts: " + emulator.error());
            emulator.bring_back();
            check(!emulator.is_set_aside(), "nothing to bring back");
            check(wait_for([&]{ return emulator.frames_run() > 100; }), "runs");

            //  With a controller, whose grant holds both games still: what is
            //  read then does not depend on how busy the computer is.
            MgbaLink::Connection connection(logger, GlobalThreadPools::unlimited_normal(), "127.0.0.1", emulator.port(), TEST_PATIENCE);
            try{
                connection.open();
                connection.command("GRANT 0");
                const uint64_t held = emulator.latest_frame().number;
                const uint32_t before = counter();

                const std::string error = emulator.set_aside(path_utf8(folder / "Other.sav"));
                check(error.empty() && emulator.is_set_aside(), "put aside: " + error);
                check(!emulator.set_aside(path_utf8(folder / "Third.sav")).empty(), "not twice");
                const uint32_t anew = counter();
                check(anew < before, std::format("starts anew: {}, the player's game had {}", anew, before));
                connection.command(std::format("GRANT {}", held + 20));
                check(wait_for([&]{ return emulator.latest_frame().number == held + 20; }), "the frame numbers go on");
                const uint32_t other = counter();
                check(other > anew && other != before, "the other run counts by itself");

                emulator.bring_back();
                check(!emulator.is_set_aside(), "brought back");
                const uint32_t back = counter();
                check(back == before, std::format("where it was: {}, now {}", before, back));
                connection.command(std::format("GRANT {}", held + 40));
                check(wait_for([&]{ return emulator.latest_frame().number == held + 40; }), "runs on");
                check(counter() > back, "the player's game goes on");
                connection.close();
            }catch (Exception& e){
                check(false, "over TCP: " + e.message());
            }
        }
        std::error_code ec;
        check(std::filesystem::exists(folder / "Other.sav", ec), "the other run has a save of its own");
        std::filesystem::remove_all(folder, ec);
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};

//  An older save is put back while the game runs: the game starts anew with it,
//  in the emulator and in its file.
class Test_MgbaBuiltIn_PutBack : public UnitTest{
public:
    Test_MgbaBuiltIn_PutBack()
        : UnitTest("AIPlaysAll::MgbaBuiltIn - an older save is put back, and the game starts anew with it")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        std::mt19937 rng{std::random_device{}()};
        const std::filesystem::path folder = std::filesystem::temp_directory_path() / std::format("aiplaysall-mgba-test-{}", rng());
        std::filesystem::create_directory(folder);
        const std::filesystem::path rom_path = folder / "Game.gbc";
        {
            const std::vector<uint8_t> rom = make_test_rom_gb(true, true);
            std::ofstream file(rom_path, std::ios::binary);
            file.write(reinterpret_cast<const char*>(rom.data()), (std::streamsize)rom.size());
        }
        std::vector<uint8_t> older(0x2000, 0xFF);
        older[0x100] = 0x42;
        {
            MgbaBuiltIn::Options options;
            options.rom_path = path_utf8(rom_path);
            options.listen = false;
            options.speed = 0;
            MgbaBuiltIn emulator(logger, GlobalThreadPools::unlimited_normal(), std::move(options));
            check(emulator.ok(), "starts: " + emulator.error());
            auto wait_for = [](auto&& condition){
                const WallClock deadline = current_time() + TEST_PATIENCE;
                while (!condition()){
                    if (current_time() > deadline){
                        return false;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                }
                return true;
            };
            //  (The game writes an "S" at the start of its save.)
            auto saved = [&]{
                const std::vector<uint8_t> save = emulator.save_data();
                return save.size() >= older.size() && save[0] == 'S';
            };
            check(wait_for([&]{ return emulator.frames_run() > 100 && saved(); }), "the game saves");
            const uint64_t frame = emulator.latest_frame().number;

            std::vector<uint8_t> before;
            {
                const std::unique_ptr<MgbaBuiltIn::Drive> drive = emulator.drive();
                check(!emulator.put_back_save(older, before).empty() && before.empty(), "not while a program plays it");
            }
            const std::string error = emulator.put_back_save(older, before);
            check(error.empty(), "put back: " + error);
            check(before.size() >= older.size() && before[0] == 'S' && before[0x100] != 0x42, "the save that was there");
            check(emulator.save_data()[0x100] == 0x42, "the older save is in the game");
            check(wait_for(saved), "the game runs with it");
            check(emulator.save_data()[0x100] == 0x42, "and keeps it");
            check(wait_for([&]{ return emulator.latest_frame().number > frame + 20; }), "the frame numbers go on");

            //  (Windows does not let go of a file that is open.)
            std::error_code ec;
            if (std::filesystem::remove(rom_path, ec) && !ec){
                std::vector<uint8_t> now;
                check(!emulator.put_back_save(before, now).empty(), "not without the game file");
                check(emulator.save_data()[0x100] == 0x42, "then the save stays");
            }
        }
        std::ifstream file(folder / "Game.sav", std::ios::binary);
        const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        file.close();
        check(bytes.size() >= older.size() && bytes[0] == 'S' && bytes[0x100] == 0x42, "the file has it too");
        std::error_code ec;
        check(!std::filesystem::exists(folder / "Game.sav.trial", ec), "nothing is left behind");
        std::filesystem::remove_all(folder, ec);
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};

//  A program plays the game itself, much faster than a console, while the
//  controller's grants go on: both notice nothing of each other.
class Test_MgbaBuiltIn_Drive : public UnitTest{
public:
    Test_MgbaBuiltIn_Drive()
        : UnitTest("AIPlaysAll::MgbaBuiltIn - a program plays the game itself, faster than the console")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        std::mt19937 rng{std::random_device{}()};
        MgbaBuiltIn::Options options;
        options.rom_bytes = make_test_rom_gb(true, true);
        options.first_port = (uint16_t)(20000 + rng() % 12000);
        MgbaBuiltIn emulator(logger, GlobalThreadPools::unlimited_normal(), std::move(options));
        if (!emulator.ok()){
            return UnitTestResult("The built-in mGBA did not start: " + emulator.error());
        }
        MgbaLink::Connection connection(logger, GlobalThreadPools::unlimited_normal(), "127.0.0.1", emulator.port(), TEST_PATIENCE);
        try{
            connection.open();
            const uint64_t first = emulator.latest_frame().number;
            connection.command(std::format("GRANT {}", first + 3));
            uint64_t last = 0;
            {
                const WallClock start = current_time();
                const std::unique_ptr<MgbaBuiltIn::Drive> drive = emulator.drive();
                check(drive != nullptr, "drives");
                check(emulator.drive() == nullptr, "only one at a time");
                if (!drive){
                    return UnitTestResult(failures);
                }
                //  (What was granted ran at once, not at the speed of a console.)
                const uint64_t driven_from = emulator.latest_frame().number;
                last = driven_from;
                const uint64_t before = emulator.frames_run();
                drive->run(0, 60);
                check(emulator.frames_run() == before + 60, "exactly as many frames as asked, whatever the grant");
                const std::vector<uint8_t> state = drive->state();
                const std::vector<uint8_t> counter = drive->read(0xC008, 2);
                check((drive->read(0xC004, 1)[0] & 1) == 1, "no key held");
                drive->run(1, 200);
                check((drive->read(0xC004, 1)[0] & 1) == 0, "A held");
                const std::vector<uint8_t> later = drive->read(0xC008, 2);
                check(later != counter, "the game's counter runs");
                check(drive->set_state(state), "back to a moment with A");
                drive->skip_pictures(7);
                drive->run(1, 200);
                check(drive->read(0xC008, 2) == later, "the same frames again, without all the pictures");
                //  Meanwhile the client gets its answers, and the picture goes on
                //  no faster than on a console.
                bool answers = true;
                bool forward = true;
                for (int c = 0; c < 20; c++){
                    drive->run(0, 10);
                    const std::string reply = connection.command(std::format("GRANT {}", first + 3 + c));
                    answers &= reply.starts_with("OK ");
                    const uint64_t now = emulator.latest_frame().number;
                    forward &= now >= last;
                    last = now;
                }
                const double seconds = std::chrono::duration<double>(current_time() - start).count();
                check(answers, "the client is answered");
                check(forward, "the pictures go forward");
                check((double)(last - driven_from) <= seconds * 60,
                    std::format("{} pictures in {} seconds", last - driven_from, seconds));
                check(drive->set_state(state), "back to a moment");
                check(drive->read(0xC008, 2) == counter, "the game's memory as it was then");
                check(!drive->set_state(std::vector<uint8_t>(10)), "not to something else");
                drive->reset();
                check(drive->read(0xC000, 4, 0) == std::vector<uint8_t>(4, 0) || drive->read(0xC008, 2) != counter, "a reset");
                last = emulator.latest_frame().number;
            }
            //  The controller has it again.
            connection.command(std::format("GRANT {}", last + 40));
            const WallClock deadline = current_time() + TEST_PATIENCE;
            while (emulator.latest_frame().number != last + 40 && current_time() < deadline){
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            check(emulator.latest_frame().number == last + 40, std::format("runs to the grant {}, at {}", last + 40, emulator.latest_frame().number));
            connection.close();
        }catch (Exception& e){
            check(false, "over TCP: " + e.message());
        }
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};

//  Clients come and go while a program plays the game flat out.
class Test_MgbaBuiltIn_DriveClients : public UnitTest{
public:
    Test_MgbaBuiltIn_DriveClients()
        : UnitTest("AIPlaysAll::MgbaBuiltIn - clients connect and leave while a program plays the game")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        std::mt19937 rng{std::random_device{}()};
        MgbaBuiltIn::Options options;
        options.rom_bytes = make_test_rom_gb(true, true);
        options.first_port = (uint16_t)(20000 + rng() % 12000);
        MgbaBuiltIn emulator(logger, GlobalThreadPools::unlimited_normal(), std::move(options));
        if (!emulator.ok()){
            return UnitTestResult("The built-in mGBA did not start: " + emulator.error());
        }
        const std::unique_ptr<MgbaBuiltIn::Drive> drive = emulator.drive();
        if (!drive){
            return UnitTestResult("The game cannot be driven.");
        }
        std::atomic<bool> done{false};
        PoolThread player([&]{
            while (!done.load()){
                drive->run(0, 50);
            }
        });
        //  (Long: only for a client that never gets in.)
        auto wait_for = [](auto&& condition){
            const WallClock deadline = current_time() + std::chrono::seconds(60);
            while (!condition()){
                if (current_time() > deadline){
                    return false;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            return true;
        };
        const WallClock start = current_time();
        const uint64_t before = emulator.frames_run();
        const int ROUNDS = 10;
        for (int c = 0; c < ROUNDS && failures.empty(); c++){
            //  A client in this program, as soon as the one over the socket is
            //  gone. A second one is refused until it has said goodbye.
            check(wait_for([&]{ return emulator.attach_local_client(); }), "a client in this program");
            check(!emulator.attach_local_client(), "only one of them");
            check(emulator.command("BYE") == "OK BYE", "its goodbye");

            //  And one over the socket. (The server lets nobody in until the
            //  connection of the one before is taken down.)
            check(wait_for([&]{
                try{
                    MgbaLink::Connection connection(logger, GlobalThreadPools::unlimited_normal(), "127.0.0.1", emulator.port());
                    connection.open();
                    const bool ok = connection.command("STATUS").starts_with("OK frame=");
                    connection.close();
                    return ok;
                }catch (Exception&){
                    return false;
                }
            }), "a client over the socket is answered");
        }
        const double seconds = std::chrono::duration<double>(current_time() - start).count();
        const uint64_t frames = emulator.frames_run() - before;
        const uint64_t longest_wait = emulator.longest_wait();
        done = true;
        player.join();
        logger.log(std::format("{} rounds in {:.3f} s, {} frames, the longest wait {} frames", ROUNDS, seconds, frames, longest_wait));
        //  Not in seconds: on a computer with something else to do on every
        //  core, each thread here waits for its turn on the processor again
        //  and again, and that says nothing about who gets the game.
        check(longest_wait <= 1, std::format("nobody waits for more than the frame that runs: {} frames", longest_wait));
        check(frames > 0, "the game goes on meanwhile");
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};

//  The controller's side holds the game while somebody thinks: past the limit on
//  a stall nothing runs, the next keys last as many frames as they always do,
//  and a save state brings the game back to where it was.
class Test_MgbaBuiltIn_StandsStill : public UnitTest{
public:
    Test_MgbaBuiltIn_StandsStill()
        : UnitTest("AIPlaysAll::MgbaBuiltIn - the game stands still while somebody thinks, and goes on with the next keys")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        ThreadPool& thread_pool = GlobalThreadPools::unlimited_normal();
        std::mt19937 rng{std::random_device{}()};
        MgbaBuiltIn::Options options;
        options.rom_bytes = make_test_rom_gb(true, true);
        options.listen = false;
        //  (The limit on a stall stays what it is in the program. One that is
        //  shorter than the 5 seconds between two "GRANT 0" lets go of the game
        //  on a busy computer, where the 700 ms below take longer than that.)
        MgbaBuiltIn emulator(logger, thread_pool, std::move(options));
        if (!emulator.ok() || !emulator.attach_local_client()){
            return UnitTestResult("The built-in mGBA did not start: " + emulator.error());
        }
        const std::filesystem::path state = std::filesystem::temp_directory_path() / std::format("aiplaysall-mgba-still-{}.ss0", rng());
        try{
            const std::string address = "the built-in mGBA";
            LinkRegistry registry;
            auto connection = std::make_shared<Connection>(
                logger, thread_pool, address,
                [&](std::string_view line){ return emulator.command(line); }
            );
            connection->open();
            check(connection->reads_banks(), "it reads banks");
            LinkRegistry::Publication publication = registry.publish(address, connection);
            KeySender sender(logger, thread_pool, registry, address);
            auto frame_now = [&]{
                return parse_ok_frame_reply(connection->command("SAVE " + path_utf8(state))).value_or(0);
            };
            //  The frames that a press of A lasts, by the emulator's own word.
            auto press = [&](std::chrono::milliseconds duration){
                const uint64_t start = frame_now();
                sender.push(nullptr, 1, duration);
                sender.push(nullptr, 0, std::chrono::milliseconds(100));
                sender.wait_for_all(nullptr);
                const std::string log = sender.input_log_text();
                //  "<frame> 1\n<frame> 0\n": the last two lines.
                std::vector<uint64_t> frames;
                for (std::string_view rest = log; !rest.empty();){
                    const size_t end = rest.find('\n');
                    frames.emplace_back(to_int(rest.substr(0, rest.find(' '))).value_or(0));
                    rest.remove_prefix(end == std::string_view::npos ? rest.size() : end + 1);
                }
                const size_t count = frames.size();
                return count < 2
                    ? std::pair<uint64_t, uint64_t>(0, 0)
                    : std::pair<uint64_t, uint64_t>(frames[count - 2] - start, frames[count - 1] - frames[count - 2]);
            };

            check(!sender.is_standing_still(), "it runs at first");
            check(sender.stand_still() && sender.is_standing_still(), "it stands still");
            const uint64_t held = frame_now();
            const std::vector<uint8_t> counter = connection->read_memory(0xC008, 2);
            //  Somebody thinks. (Nothing else is said to the emulator meanwhile
            //  than what the sender says by itself.)
            std::this_thread::sleep_for(std::chrono::milliseconds(700));
            check(frame_now() == held, std::format("no frame ran: {}, now {}", held, frame_now()));
            check(connection->read_memory(0xC008, 2) == counter, "the game's counter stands still");

            //  5 frames and a bit: exactly 5, and they begin two frames on,
            //  however busy the computer is.
            const auto [begins, lasts] = press(std::chrono::milliseconds(90));
            check(begins == 2, std::format("the press begins {} frames on", begins));
            check(lasts == 5, std::format("the press lasts {} frames", lasts));
            check(!sender.is_standing_still(), "it goes on with the keys");

            //  Again, from the same place: a save state.
            sender.stand_still();
            sender.save_state(path_utf8(state));
            const std::vector<uint8_t> saved = connection->read_memory(0xC008, 2);
            press(std::chrono::milliseconds(90));
            sender.stand_still();
            check(connection->read_memory(0xC008, 2) != saved, "the game went on");
            sender.jump(JumpCommand::load_state(path_utf8(state)));
            check(sender.is_standing_still(), "it stands still after going back");
            check(connection->read_memory(0xC008, 2) == saved, "it is back where it was");

            //  A bank of the ROM by its number: the second half of this game of
            //  32 kB, and what is not there.
            check(connection->read_memory(banked_address(0, 0x4134), 4) == std::vector<uint8_t>{'A', 'I', 'P', 'L'}, "bank 0 of the ROM");
            check(connection->read_memory(banked_address(1, 0x4134), 4) == std::vector<uint8_t>(4, 0), "bank 1 of the ROM");
            check(connection->read_memory(banked_address(99, 0x4000), 2) == std::vector<uint8_t>(2, 0xff), "no such bank");

            sender.run_on();
            check(!sender.is_standing_still(), "it runs on");
            const uint64_t from = emulator.frames_run();
            const WallClock deadline = current_time() + TEST_PATIENCE;
            while (emulator.frames_run() < from + 5 && current_time() < deadline){
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            check(emulator.frames_run() >= from + 5, "frames run again");
        }catch (Exception& e){
            check(false, e.message());
        }
        std::error_code ec;
        std::filesystem::remove(state, ec);

        //  A client that says nothing any more does not hold the game for ever.
        MgbaBuiltIn::Options short_options;
        short_options.rom_bytes = make_test_rom_gb(true, true);
        short_options.listen = false;
        short_options.stall_limit = std::chrono::seconds(1);
        MgbaBuiltIn left_alone(logger, thread_pool, std::move(short_options));
        if (left_alone.ok() && left_alone.attach_local_client()){
            left_alone.command("GRANT 0");
            const uint64_t from = left_alone.frames_run();
            const WallClock deadline = current_time() + std::chrono::seconds(30);
            while (left_alone.frames_run() < from + 5 && current_time() < deadline){
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            check(left_alone.frames_run() >= from + 5, "the limit on a stall lets it go");
        }else{
            check(false, "the built-in mGBA that is left alone did not start: " + left_alone.error());
        }
        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};

//  A file that is no game: an error that says so, and nothing runs.
class Test_MgbaBuiltIn_NoGame : public UnitTest{
public:
    Test_MgbaBuiltIn_NoGame()
        : UnitTest("AIPlaysAll::MgbaBuiltIn - a file that is no game")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        MgbaBuiltIn::Options options;
        options.rom_bytes = std::vector<uint8_t>(0x8000, 0x55);
        const MgbaBuiltIn emulator(logger, GlobalThreadPools::unlimited_normal(), std::move(options));
        if (emulator.ok() || emulator.error().find("not a Game Boy") == std::string::npos){
            return UnitTestResult("Expected an error, got \"" + emulator.error() + "\".");
        }
        return UnitTestResult(true);
    }
};

}  // namespace


void add_tests_MgbaBuiltIn(UnitTestDatabase& database){
    database.add<Test_MgbaBuiltIn>(TestGame{
        "Game Boy Advance", make_test_rom_gba(), "AIPT", "AIPLAYSALL",
        240, 160, 0x02000000, 0x3ff, 0xff0000, 0x00ff00, false,
    });
    database.add<Test_MgbaBuiltIn>(TestGame{
        "Game Boy", make_test_rom_gb(false, true), "AIPG", "AIPLAYSALL",
        160, 144, 0xC000, 0x0f, 0xffffff, 0x000000, true,
    });
    database.add<Test_MgbaBuiltIn>(TestGame{
        "Game Boy Color", make_test_rom_gb(true, true), "AIPG", "AIPLAYSALL",
        160, 144, 0xC000, 0x0f, 0xffffff, 0x000000, true,
    });
    database.add<Test_MgbaBuiltIn>(TestGame{
        "Game Boy (without a game code)", make_test_rom_gb(false, false), "????", "AIPLAYSALL TWO",
        160, 144, 0xC000, 0x0f, 0xffffff, 0x000000, true,
    });
    database.add<Test_MgbaBuiltIn_File>();
    database.add<Test_MgbaBuiltIn_Aside>();
    database.add<Test_MgbaBuiltIn_PutBack>();
    database.add<Test_MgbaBuiltIn_StandsStill>();
    database.add<Test_MgbaBuiltIn_Drive>();
    database.add<Test_MgbaBuiltIn_DriveClients>();
    database.add<Test_MgbaBuiltIn_NoGame>();
}


}
}
