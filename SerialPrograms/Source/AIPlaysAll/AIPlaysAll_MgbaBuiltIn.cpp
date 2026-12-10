/*  AIPlaysAll: mGBA built into the program (experimental)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <charconv>
#include <fstream>
#include <filesystem>
#include <format>
#include <iterator>
#include <random>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Sockets/ServerSocket.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "miniz-3.1.1/miniz.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "Controllers/MgbaLink/MgbaLink_Connection.h"
#include "Controllers/MgbaLink/MgbaLink_Protocol.h"
#include "AIPlaysAll_MgbaCore.h"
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
bool write_png(const std::string& path, const std::vector<uint32_t>* pixels){
    const size_t w = MgbaCore::WIDTH;
    const size_t h = MgbaCore::HEIGHT;
    std::vector<uint8_t> rgba(w * h * 4, 0);
    for (size_t c = 0; c < w * h; c++){
        const uint32_t p = pixels != nullptr ? (*pixels)[c] : 0xff000000u;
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
        m_error = "No game chosen. Under Video Input, pick \"Built-in mGBA\" again and choose your .gba file.";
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

    m_server = std::make_unique<ServerSocket>(thread_pool);
    m_server->add_listener(*this);
    m_error = listen();
    if (!m_error.empty()){
        m_logger.log("Built-in mGBA: " + m_error, COLOR_RED);
        m_server->remove_listener(*this);
        m_server.reset();
        return;
    }
    m_logger.log(std::format(
        "Built-in mGBA (libmgba {}): {} \"{}\" runs, MgbaLink v1 on {}.",
        MgbaCore::library_version(), m_game_code, m_game_title, address()
    ));
    m_thread = std::thread([this]{ run_loop(); });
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
}

std::string MgbaBuiltIn::address() const{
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


MgbaBuiltIn::Frame MgbaBuiltIn::latest_frame() const{
    std::lock_guard<Mutex> lg(m_lock);
    return m_latest;
}
uint64_t MgbaBuiltIn::frames_run() const{
    std::lock_guard<Mutex> lg(m_lock);
    return m_frames_run;
}
void MgbaBuiltIn::set_speed(double speed){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_options.speed = speed < 0 ? 0 : speed;
        m_reset_clock = true;
    }
    m_cv.notify_all();
}


void MgbaBuiltIn::run_loop(){
    WallClock next = current_time();
    std::unique_lock<Mutex> lg(m_lock);
    while (!m_stopping){
        const uint64_t frame = m_core->frame();

        //  Paced: hold at the granted frame until a later GRANT.
        if (m_grant && m_client && frame >= *m_grant){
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

        auto pixels = std::make_shared<std::vector<uint32_t>>(MgbaCore::WIDTH * MgbaCore::HEIGHT);
        m_core->copy_frame(pixels->data());
        m_latest.number = m_core->frame();
        m_latest.pixels = std::move(pixels);

        //  Free running (no client, or no GRANT yet): keep to the GBA's own
        //  speed times "speed". Paced, the client's grants set the speed.
        const bool paced = m_grant && m_client;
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
    if (!m_client){
        return;
    }
    m_logger.log("Built-in mGBA: client disconnected (" + reason + "); keys released, running free.");
    m_client.reset();
    m_inbuf.clear();
    m_grant.reset();
    m_pending.clear();
    m_held.reset();
    m_reset_clock = true;
    m_cv.notify_all();
}


std::string MgbaBuiltIn::frame_path() const{
    if (!m_options.frame_path.empty()){
        return m_options.frame_path;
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
        m_grant = *f;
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
        const std::string path = frame_path();
        if (!write_png(path, m_latest.pixels.get())){
            return "ERR internal cannot write " + path;
        }
        return std::format("FRAME {} {} {} {}", m_latest.number, MgbaCore::WIDTH, MgbaCore::HEIGHT, path);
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
    std::lock_guard<Mutex> lg(m_lock);
    bool bye = false;
    return handle_line_locked(line, bye);
}


void MgbaBuiltIn::on_listen_finished(const std::string& error_message){
    {
        std::lock_guard<Mutex> lg(m_lock);
        m_listen_result = error_message;
    }
    m_cv.notify_all();
}
void MgbaBuiltIn::on_connect(AbstractServerSocket::ConnectionPtr connection){
    std::lock_guard<Mutex> lg(m_lock);
    m_client = std::move(connection);
    m_inbuf.clear();
    m_grant.reset();
    m_pending.clear();
    m_held.reset();
    m_logger.log("Built-in mGBA: client connected.");
}
void MgbaBuiltIn::on_connect_rejected(){
    m_logger.log("Built-in mGBA: refused a second client (one program at a time).", COLOR_ORANGE);
}
void MgbaBuiltIn::on_receive_data(AbstractServerSocket::ConnectionPtr connection, const void* data, size_t bytes){
    std::vector<std::string> replies;
    bool bye = false;
    bool too_long = false;
    {
        std::lock_guard<Mutex> lg(m_lock);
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
        std::lock_guard<Mutex> lg(m_lock);
        if (m_client == connection){
            drop_client_locked(bye ? "BYE" : "line too long");
        }
    }
}
void MgbaBuiltIn::on_disconnect(AbstractServerSocket::ConnectionPtr connection, const std::string& error_message){
    std::lock_guard<Mutex> lg(m_lock);
    if (m_client == connection){
        drop_client_locked(error_message.empty() ? std::string("end of stream") : error_message);
    }
}



namespace{

struct BuiltInHolder{
    Mutex lock;
    std::shared_ptr<MgbaBuiltIn> running;
};
BuiltInHolder& holder(){
    static BuiltInHolder instance;
    return instance;
}

}  // namespace

std::shared_ptr<MgbaBuiltIn> builtin_mgba(Logger& logger, const std::string& rom_path){
    BuiltInHolder& h = holder();
    std::lock_guard<Mutex> lg(h.lock);
    if (h.running && h.running->ok() && h.running->rom_path() == rom_path){
        return h.running;
    }
    //  One game at a time: stop the one that runs (its save is written).
    h.running.reset();
    MgbaBuiltIn::Options options;
    options.rom_path = rom_path;
    auto emulator = std::make_shared<MgbaBuiltIn>(logger, GlobalThreadPools::unlimited_normal(), std::move(options));
    if (emulator->ok()){
        h.running = emulator;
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
    {
        BuiltInHolder& h = holder();
        std::lock_guard<Mutex> lg(h.lock);
        running = std::move(h.running);
    }
    running.reset();
}



//
//  Tests: a tiny made-up game, written here (no Nintendo code or picture).
//  It turns the screen on, writes "AIPL" to 0x02000000 and then, in a loop,
//  the keys as the GBA reads them (0x02000004, pressed = 0), a counter
//  (0x02000008), and the top-left pixel: green while A is held, red if not.
//

namespace{

std::vector<uint8_t> make_test_rom(){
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

uint32_t read32(const std::vector<uint8_t>& data, size_t at){
    return (uint32_t)data[at] | ((uint32_t)data[at + 1] << 8) | ((uint32_t)data[at + 2] << 16) | ((uint32_t)data[at + 3] << 24);
}

class Test_MgbaBuiltIn : public UnitTest{
public:
    Test_MgbaBuiltIn()
        : UnitTest("AIPlaysAll::MgbaBuiltIn - libmgba runs a made-up game: keys, memory, picture, grant, save state, MgbaLink over TCP")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        auto wait_for = [](auto&& condition){
            const WallClock deadline = current_time() + std::chrono::seconds(10);
            while (!condition()){
                if (current_time() > deadline){
                    return false;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            return true;
        };

        MgbaBuiltIn::Options options;
        options.rom_bytes = make_test_rom();
        std::mt19937 rng{std::random_device{}()};
        //  Below 49152: Windows hands out ports from there for outgoing
        //  connections, and reserves blocks of them (WSA error 10013).
        options.first_port = (uint16_t)(20000 + rng() % 12000);
        options.port_tries = 10;
        options.speed = 4.0;
        MgbaBuiltIn emulator(logger, GlobalThreadPools::unlimited_normal(), std::move(options));
        if (!emulator.ok()){
            return UnitTestResult("The built-in mGBA did not start: " + emulator.error());
        }
        check(emulator.game_code() == "AIPT", "game code AIPT, got " + emulator.game_code());
        check(wait_for([&]{ return emulator.frames_run() >= 10; }), "10 frames run");

        //  In the program itself.
        check(emulator.command("HELLO 1").starts_with("OK 1 AIPT builtin-"), "HELLO: " + emulator.command("HELLO 1"));
        check(emulator.command("HELLO 2") == "ERR version 1", "HELLO 2");
        check(emulator.command("NOPE") == "ERR unknown NOPE", "unknown command");
        check(emulator.command("READ 0x02000000 4") == "OK 4149504C", "READ magic: " + emulator.command("READ 0x02000000 4"));
        check(emulator.command("READ 0 0").starts_with("ERR usage READ"), "READ 0 bytes");
        check(emulator.command("KEYS 1 2000").starts_with("ERR usage KEYS"), "KEYS out of range");

        //  Red while A is not held.
        MgbaBuiltIn::Frame frame = emulator.latest_frame();
        check(frame.pixels && ((*frame.pixels)[0] & 0x00ffffff) > 0x00c00000 && ((*frame.pixels)[0] & 0x0000ff00) < 0x4000,
            std::format("top-left pixel red, got {:08x}", frame.pixels ? (*frame.pixels)[0] : 0));

        {
            //  FRAME: the picture as a PNG, for a client in another program.
            std::optional<FrameReply> reply = parse_frame_reply(emulator.command("FRAME"));
            check(reply && reply->width == 240 && reply->height == 160, "FRAME reply");
            if (reply){
                std::error_code ec;
                check(std::filesystem::file_size(utf8_path(reply->path), ec) > 100 && !ec, "FRAME wrote a PNG");
                std::filesystem::remove(utf8_path(reply->path), ec);
            }
        }

        //  Through the socket, as the program's video source and controller do.
        Connection connection(logger, GlobalThreadPools::unlimited_normal(), "127.0.0.1", emulator.port());
        try{
            HelloReply hello = connection.open();
            check(hello.game_code == "AIPT" && hello.mode == "paced" && hello.bridge_version.starts_with("builtin-"), "HELLO over TCP");

            std::vector<uint8_t> memory = connection.read_memory(0x02000000, 12);
            check(memory.size() == 12 && read32(memory, 0) == 0x4C504941, "READ over TCP: the magic");
            check(memory.size() == 12 && (read32(memory, 4) & 0x3ff) == 0x3ff, "no key held");
            const uint32_t counter = memory.size() == 12 ? read32(memory, 8) : 0;
            check(counter > 0, "the game's counter runs");

            //  Hold A from now on.
            const uint64_t now = emulator.latest_frame().number;
            connection.keys(now, 1);
            check(wait_for([&]{
                std::vector<uint8_t> keys = connection.read_memory(0x02000004, 2);
                return keys.size() == 2 && (keys[0] & 1) == 0;
            }), "A held: the game reads it");
            check(wait_for([&]{
                MgbaBuiltIn::Frame f = emulator.latest_frame();
                return f.pixels && ((*f.pixels)[0] & 0x0000ff00) > 0x0000c000 && ((*f.pixels)[0] & 0x00ff0000) < 0x00400000;
            }), "A held: the top-left pixel is green");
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
            const std::filesystem::path state = std::filesystem::temp_directory_path() / std::format("aiplaysall-mgba-test-{}.ss0", emulator.port());
            const std::string state_text = path_utf8(state);
            std::optional<uint64_t> saved = parse_ok_frame_reply(connection.command("SAVE " + state_text));
            check(saved && *saved == grant, "SAVE at the grant");
            const uint32_t counter_saved = read32(connection.read_memory(0x02000008, 4), 0);
            connection.command(std::format("GRANT {}", grant + 30));
            check(wait_for([&]{ return emulator.latest_frame().number == grant + 30; }), "runs on to a later grant");
            const uint32_t counter_later = read32(connection.read_memory(0x02000008, 4), 0);
            check(counter_later != counter_saved, "the game's counter moved on");
            std::optional<uint64_t> loaded = parse_ok_frame_reply(connection.command("LOAD " + state_text));
            check(loaded.has_value(), "LOAD");
            //  Held at the loaded frame until the next GRANT: nothing runs.
            const uint32_t counter_loaded = read32(connection.read_memory(0x02000008, 4), 0);
            check(counter_loaded == counter_saved, std::format("LOAD: the game's memory as saved ({} = {})", counter_loaded, counter_saved));
            std::error_code ec;
            std::filesystem::remove(state, ec);

            connection.close();
        }catch (Exception& e){
            check(false, "over TCP: " + e.message());
        }

        //  Without a client it runs free again.
        const uint64_t before = emulator.frames_run();
        check(wait_for([&]{ return emulator.frames_run() > before + 5; }), "runs free after BYE");

        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};

}  // namespace


void add_tests_MgbaBuiltIn(UnitTestDatabase& database){
    database.add<Test_MgbaBuiltIn>();
}


}
}
