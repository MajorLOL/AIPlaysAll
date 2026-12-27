/*  AIPlaysAll: mGBA's cores for the Game Boy, Game Boy Color and Game Boy
 *  Advance, built into the program
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */


#ifndef AIPLAYSALL_MGBA

//  Built with -DAIPLAYSALL_MGBA=OFF: no libmgba in this build.
#include "AIPlaysAll_MgbaCore.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

namespace{
const char* const NOT_BUILT = "This build has no built-in mGBA (it was built with AIPLAYSALL_MGBA=OFF).";
}

struct MgbaCore::Data{};
MgbaCore::MgbaCore() : m_data(std::make_unique<Data>()) {}
MgbaCore::~MgbaCore() = default;
std::string MgbaCore::library_version(){ return std::string(); }
std::string MgbaCore::load_rom_file(const std::string&, const std::string&){ return NOT_BUILT; }
std::string MgbaCore::load_rom_bytes(std::vector<uint8_t>){ return NOT_BUILT; }
bool MgbaCore::loaded() const{ return false; }
size_t MgbaCore::width() const{ return GBA_WIDTH; }
size_t MgbaCore::height() const{ return GBA_HEIGHT; }
std::string MgbaCore::game_code() const{ return "????"; }
std::string MgbaCore::game_title() const{ return std::string(); }
uint64_t MgbaCore::frame() const{ return 0; }
void MgbaCore::count_from(uint64_t){}
void MgbaCore::set_keys(uint16_t){}
uint16_t MgbaCore::keys() const{ return 0; }
void MgbaCore::run_frame(){}
void MgbaCore::skip_pictures(int){}
void MgbaCore::copy_frame(uint32_t* pixels) const{
    for (size_t c = 0; c < GBA_WIDTH * GBA_HEIGHT; c++){
        pixels[c] = 0xff000000u;
    }
}
std::vector<uint8_t> MgbaCore::read(uint32_t, size_t bytes) const{ return std::vector<uint8_t>(bytes, 0); }
std::vector<uint8_t> MgbaCore::read_bank(uint32_t, size_t bytes, int) const{ return std::vector<uint8_t>(bytes, 0); }
std::string MgbaCore::save_state(const std::string&){ return NOT_BUILT; }
std::string MgbaCore::load_state(const std::string&){ return NOT_BUILT; }
std::vector<uint8_t> MgbaCore::save_state_bytes(){ return std::vector<uint8_t>(); }
bool MgbaCore::load_state_bytes(const std::vector<uint8_t>&){ return false; }
std::vector<uint8_t> MgbaCore::save_data() const{ return std::vector<uint8_t>(); }
void MgbaCore::reset(){}

}
}

#else

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <algorithm>
#include <mutex>

//  libmgba is linked as a static library: no DLL import on Windows.
#ifndef BUILD_STATIC
#define BUILD_STATIC
#endif

//  The configuration libmgba was built with (which cores, debugger or not):
//  it decides the layout of struct mCore, so it comes first.
#include <mgba/flags.h>
//  (0.11.0 forgets this one in flags.h: Mgba.cmake passes it on.)
#if !defined(ENABLE_VFS) || !defined(ENABLE_DIRECTORIES)
#error "libmgba was built with ENABLE_VFS and ENABLE_DIRECTORIES; without them struct mCore is another one here."
#endif
#include <mgba/core/config.h>
#include <mgba/core/core.h>
#include <mgba/core/log.h>
#include <mgba/core/serialize.h>
#include <mgba/core/version.h>
#include <mgba-util/vfs.h>

#include "AIPlaysAll_MgbaCore.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

//  libmgba writes its messages (an odd DMA, a save type it switched to) to the
//  console unless it is given a logger. They mean nothing to a player, so
//  they are dropped.
void drop_log(mLogger*, int, mLogLevel, const char*, va_list){}
mLogger SILENT_LOGGER{drop_log, nullptr};

void silence_libmgba(){
    static std::once_flag once;
    std::call_once(once, []{ mLogSetDefaultLogger(&SILENT_LOGGER); });
}

const char* console_name(mPlatform platform){
    return platform == mPLATFORM_GB ? "Game Boy" : "Game Boy Advance";
}

//  A game code is four letters and digits. The first Game Boy games have the
//  end of their title in its place ("POKEMON YELLOW": "LOW").
bool is_game_code(const std::string& text){
    return text.size() == 4 && std::all_of(text.begin(), text.end(), [](char ch){
        return (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9');
    });
}

}


struct MgbaCore::Data{
    mCore* core = nullptr;
    bool config_ready = false;
    bool loaded = false;
    //  libmgba draws into this (width x height).
    std::vector<mColor> video;
    size_t width = GBA_WIDTH;
    size_t height = GBA_HEIGHT;
    //  A game loaded from memory: the core reads from it while it runs.
    std::vector<uint8_t> rom;
    //  Added to the core's own count of frames.
    uint64_t frame_base = 0;

    void close(){
        if (core == nullptr){
            return;
        }
        if (loaded){
            core->unloadROM(core);
            loaded = false;
        }
        if (config_ready){
            mCoreConfigDeinit(&core->config);
            config_ready = false;
        }
        core->deinit(core);
        core = nullptr;
    }
    //  Starts the core that plays the game in "vf".
    std::string open(VFile* vf){
        close();
        silence_libmgba();
        const mPlatform platform = mCoreIsCompatible(vf);
        if (platform != mPLATFORM_GBA && platform != mPLATFORM_GB){
            return "not a Game Boy, Game Boy Color or Game Boy Advance game.";
        }
        core = mCoreCreate(platform);
        if (core == nullptr){
            return std::string("libmgba has no ") + console_name(platform) + " core.";
        }
        if (!core->init(core)){
            core = nullptr;
            return std::string("libmgba could not start its ") + console_name(platform) + " core.";
        }
        //  Its own defaults only: no mGBA settings from the user's disk.
        mCoreInitConfig(core, nullptr);
        config_ready = true;
        //  No BIOS file: mGBA's own replacement of the BIOS, which starts the
        //  game at once (as mGBA does without a BIOS).
        mCoreConfigSetDefaultIntValue(&core->config, "useBios", 0);
        mCoreConfigSetDefaultIntValue(&core->config, "skipBios", 1);
        //  Skip the game's idle loops when found (faster, same result).
        mCoreConfigSetDefaultValue(&core->config, "idleOptimization", "detect");
        //  The picture of the game alone, without the border that a Super Game
        //  Boy draws around it (that picture would be 256 x 224).
        mCoreConfigSetDefaultIntValue(&core->config, "sgb.borders", 0);
        mCoreLoadConfig(core);

        width = platform == mPLATFORM_GB ? GB_WIDTH : GBA_WIDTH;
        height = platform == mPLATFORM_GB ? GB_HEIGHT : GBA_HEIGHT;
        unsigned core_width = 0;
        unsigned core_height = 0;
        //  (Before a game is loaded this is the size without a border.)
        core->currentVideoSize(core, &core_width, &core_height);
        if (core_width != width || core_height != height){
            close();
            return "libmgba's picture is not " + std::to_string(width) + " x " + std::to_string(height) + ".";
        }
        video.assign(width * height, 0);
        core->setVideoBuffer(core, video.data(), width);
        return std::string();
    }
};


MgbaCore::MgbaCore()
    : m_data(std::make_unique<Data>())
{}
MgbaCore::~MgbaCore(){
    m_data->close();
}

std::string MgbaCore::library_version(){
    return projectVersion != nullptr ? std::string(projectVersion) : std::string();
}

std::string MgbaCore::load_rom_file(const std::string& rom_path, const std::string& save_path){
    VFile* vf = VFileOpen(rom_path.c_str(), O_RDONLY);
    if (vf == nullptr){
        m_data->close();
        return "Cannot open the game file " + rom_path + ".";
    }
    const std::string error = m_data->open(vf);
    if (!error.empty()){
        vf->close(vf);
        return rom_path + ": " + error;
    }
    if (!m_data->core->loadROM(m_data->core, vf)){
        vf->close(vf);
        m_data->close();
        return "libmgba could not load the game " + rom_path + ".";
    }
    m_data->loaded = true;

    std::string save = save_path;
    if (save.empty()){
        const size_t dot = rom_path.find_last_of('.');
        const size_t slash = rom_path.find_last_of("/\\");
        save = (dot != std::string::npos && (slash == std::string::npos || dot > slash))
            ? rom_path.substr(0, dot) + ".sav"
            : rom_path + ".sav";
    }
    if (!mCoreLoadSaveFile(m_data->core, save.c_str(), false)){
        m_data->close();
        return "Cannot open or make the save file " + save + ".";
    }
    m_data->core->reset(m_data->core);
    return std::string();
}

std::string MgbaCore::load_rom_bytes(std::vector<uint8_t> rom){
    //  (The game that ran reads from "rom" until it is closed.)
    m_data->close();
    m_data->rom = std::move(rom);
    VFile* vf = VFileFromConstMemory(m_data->rom.data(), m_data->rom.size());
    if (vf == nullptr){
        return "libmgba could not read the game from memory.";
    }
    const std::string error = m_data->open(vf);
    if (!error.empty()){
        vf->close(vf);
        return "The game in memory: " + error;
    }
    if (!m_data->core->loadROM(m_data->core, vf)){
        vf->close(vf);
        m_data->close();
        return "libmgba could not load the game from memory.";
    }
    m_data->loaded = true;
    m_data->core->reset(m_data->core);
    return std::string();
}

bool MgbaCore::loaded() const{
    return m_data->loaded;
}
size_t MgbaCore::width() const{
    return m_data->width;
}
size_t MgbaCore::height() const{
    return m_data->height;
}

std::string MgbaCore::game_code() const{
    if (!m_data->loaded){
        return "????";
    }
    mGameInfo info{};
    m_data->core->getGameInfo(m_data->core, &info);
    const std::string text(info.code, strnlen(info.code, sizeof(info.code)));
    if (m_data->core->platform(m_data->core) == mPLATFORM_GBA){
        return text.empty() ? "????" : text;
    }
    return is_game_code(text) ? text : "????";
}
std::string MgbaCore::game_title() const{
    if (!m_data->loaded){
        return "";
    }
    mGameInfo info{};
    m_data->core->getGameInfo(m_data->core, &info);
    std::string text(info.title, strnlen(info.title, sizeof(info.title)));
    if (m_data->core->platform(m_data->core) == mPLATFORM_GB && game_code() == "????"){
        //  mGBA cuts the title off where the game code goes ("POKEMON YEL");
        //  without a code there is more of it.
        text.clear();
        for (uint8_t ch : read(0x134, 16)){
            if (ch < 0x20 || ch > 0x7e){
                break;
            }
            text += (char)ch;
        }
    }
    while (!text.empty() && text.back() == ' '){
        text.pop_back();
    }
    return text;
}

uint64_t MgbaCore::frame() const{
    return m_data->loaded ? m_data->frame_base + m_data->core->frameCounter(m_data->core) : 0;
}
void MgbaCore::count_from(uint64_t frame){
    if (m_data->loaded){
        m_data->frame_base = frame - m_data->core->frameCounter(m_data->core);
    }
}

void MgbaCore::set_keys(uint16_t mask){
    if (m_data->loaded){
        m_data->core->setKeys(m_data->core, mask & 0x3ff);
    }
}
uint16_t MgbaCore::keys() const{
    return m_data->loaded ? (uint16_t)(m_data->core->getKeys(m_data->core) & 0x3ff) : 0;
}

void MgbaCore::run_frame(){
    if (m_data->loaded){
        m_data->core->runFrame(m_data->core);
    }
}
void MgbaCore::skip_pictures(int frames){
    if (m_data->loaded){
        mCore* const core = m_data->core;
        mCoreConfigSetIntValue(&core->config, "frameskip", frames);
        core->reloadConfigOption(core, "frameskip", nullptr);
    }
}

void MgbaCore::copy_frame(uint32_t* pixels) const{
    const std::vector<mColor>& video = m_data->video;
    for (size_t c = 0; c < m_data->width * m_data->height; c++){
#ifdef COLOR_16_BIT
        //  Not used by this build (32-bit colour), kept for completeness.
        const uint32_t x = video[c];
        const uint32_t r = ((x >> 0) & 0x1f) << 3;
        const uint32_t g = ((x >> 5) & 0x1f) << 3;
        const uint32_t b = ((x >> 10) & 0x1f) << 3;
#else
        //  libmgba's 32-bit colour has red in the low byte (XBGR8).
        const uint32_t x = video.empty() ? 0 : video[c];
        const uint32_t r = (x >> 0) & 0xff;
        const uint32_t g = (x >> 8) & 0xff;
        const uint32_t b = (x >> 16) & 0xff;
#endif
        pixels[c] = 0xff000000u | (r << 16) | (g << 8) | b;
    }
}

std::vector<uint8_t> MgbaCore::read(uint32_t address, size_t bytes) const{
    return read_bank(address, bytes, -1);
}
std::vector<uint8_t> MgbaCore::read_bank(uint32_t address, size_t bytes, int bank) const{
    std::vector<uint8_t> ret(bytes, 0);
    if (!m_data->loaded){
        return ret;
    }
    int segment = bank;
    if (segment < 0 && address > 0xffff && m_data->core->platform(m_data->core) == mPLATFORM_GB){
        //  A bank by its number (MgbaLink::banked_address()).
        segment = (int)(address >> 16) - 1;
        address &= 0xffff;
    }
    for (size_t c = 0; c < bytes; c++){
        ret[c] = (uint8_t)m_data->core->rawRead8(m_data->core, (uint32_t)(address + c), segment);
    }
    return ret;
}

std::string MgbaCore::save_state(const std::string& file){
    if (!m_data->loaded){
        return "No game is loaded.";
    }
    VFile* vf = VFileOpen(file.c_str(), O_CREAT | O_TRUNC | O_RDWR);
    if (vf == nullptr){
        return "Cannot write " + file + ".";
    }
    const bool ok = mCoreSaveStateNamed(m_data->core, vf, SAVESTATE_ALL);
    vf->close(vf);
    return ok ? std::string() : "libmgba could not save the state to " + file + ".";
}
std::string MgbaCore::load_state(const std::string& file){
    if (!m_data->loaded){
        return "No game is loaded.";
    }
    VFile* vf = VFileOpen(file.c_str(), O_RDONLY);
    if (vf == nullptr){
        return "Cannot open " + file + ".";
    }
    const bool ok = mCoreLoadStateNamed(m_data->core, vf, SAVESTATE_ALL);
    vf->close(vf);
    return ok ? std::string() : "libmgba could not load the state " + file + ".";
}
std::vector<uint8_t> MgbaCore::save_state_bytes(){
    std::vector<uint8_t> state;
    if (m_data->loaded){
        state.resize(m_data->core->stateSize(m_data->core));
        if (!m_data->core->saveState(m_data->core, state.data())){
            state.clear();
        }
    }
    return state;
}
bool MgbaCore::load_state_bytes(const std::vector<uint8_t>& state){
    return m_data->loaded &&
        state.size() == m_data->core->stateSize(m_data->core) &&
        m_data->core->loadState(m_data->core, state.data());
}

std::vector<uint8_t> MgbaCore::save_data() const{
    std::vector<uint8_t> ret;
    if (!m_data->loaded){
        return ret;
    }
    void* data = nullptr;
    const size_t bytes = m_data->core->savedataClone(m_data->core, &data);
    if (data != nullptr){
        ret.assign((const uint8_t*)data, (const uint8_t*)data + bytes);
        free(data);
    }
    return ret;
}

void MgbaCore::reset(){
    if (m_data->loaded){
        m_data->core->reset(m_data->core);
    }
}


}
}

#endif
