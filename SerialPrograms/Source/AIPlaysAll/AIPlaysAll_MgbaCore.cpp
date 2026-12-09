/*  AIPlaysAll: the Game Boy Advance core of mGBA, built into the program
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
std::string MgbaCore::game_code() const{ return "????"; }
std::string MgbaCore::game_title() const{ return std::string(); }
uint64_t MgbaCore::frame() const{ return 0; }
void MgbaCore::set_keys(uint16_t){}
uint16_t MgbaCore::keys() const{ return 0; }
void MgbaCore::run_frame(){}
void MgbaCore::copy_frame(uint32_t* pixels) const{
    for (size_t c = 0; c < WIDTH * HEIGHT; c++){
        pixels[c] = 0xff000000u;
    }
}
std::vector<uint8_t> MgbaCore::read(uint32_t, size_t bytes) const{ return std::vector<uint8_t>(bytes, 0); }
std::string MgbaCore::save_state(const std::string&){ return NOT_BUILT; }
std::string MgbaCore::load_state(const std::string&){ return NOT_BUILT; }
void MgbaCore::reset(){}

}
}

#else

#include <stdarg.h>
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

}


struct MgbaCore::Data{
    mCore* core = nullptr;
    bool config_ready = false;
    bool loaded = false;
    //  libmgba draws into this (color_t, 240 x 160).
    std::vector<color_t> video;
    //  A game loaded from memory: the core reads from it while it runs.
    std::vector<uint8_t> rom;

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
    std::string open(){
        close();
        silence_libmgba();
        core = mCoreCreate(mPLATFORM_GBA);
        if (core == nullptr){
            return "libmgba has no Game Boy Advance core.";
        }
        if (!core->init(core)){
            core = nullptr;
            return "libmgba could not start its Game Boy Advance core.";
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
        mCoreLoadConfig(core);

        unsigned width = 0;
        unsigned height = 0;
        core->desiredVideoDimensions(core, &width, &height);
        if (width != WIDTH || height != HEIGHT){
            close();
            return "libmgba's picture is not 240 x 160.";
        }
        video.assign(WIDTH * HEIGHT, 0);
        core->setVideoBuffer(core, video.data(), WIDTH);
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
    std::string error = m_data->open();
    if (!error.empty()){
        return error;
    }
    VFile* vf = VFileOpen(rom_path.c_str(), O_RDONLY);
    if (vf == nullptr){
        m_data->close();
        return "Cannot open the game file " + rom_path + ".";
    }
    if (mCoreIsCompatible(vf) != mPLATFORM_GBA){
        vf->close(vf);
        m_data->close();
        return rom_path + " is not a Game Boy Advance game.";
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
    std::string error = m_data->open();
    if (!error.empty()){
        return error;
    }
    m_data->rom = std::move(rom);
    VFile* vf = VFileFromConstMemory(m_data->rom.data(), m_data->rom.size());
    if (vf == nullptr || !m_data->core->loadROM(m_data->core, vf)){
        if (vf != nullptr){
            vf->close(vf);
        }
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

std::string MgbaCore::game_code() const{
    if (!m_data->loaded){
        return "????";
    }
    char code[16] = {};
    m_data->core->getGameCode(m_data->core, code);
    std::string text(code, strnlen(code, sizeof(code) - 1));
    if (text.starts_with("AGB-")){
        text = text.substr(4);
    }
    return text.empty() ? "????" : text;
}
std::string MgbaCore::game_title() const{
    if (!m_data->loaded){
        return "";
    }
    char title[32] = {};
    m_data->core->getGameTitle(m_data->core, title);
    std::string text(title, strnlen(title, sizeof(title) - 1));
    while (!text.empty() && text.back() == ' '){
        text.pop_back();
    }
    return text;
}

uint64_t MgbaCore::frame() const{
    return m_data->loaded ? m_data->core->frameCounter(m_data->core) : 0;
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

void MgbaCore::copy_frame(uint32_t* pixels) const{
    const std::vector<color_t>& video = m_data->video;
    for (size_t c = 0; c < WIDTH * HEIGHT; c++){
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
    std::vector<uint8_t> ret(bytes, 0);
    if (!m_data->loaded){
        return ret;
    }
    for (size_t c = 0; c < bytes; c++){
        ret[c] = (uint8_t)m_data->core->rawRead8(m_data->core, (uint32_t)(address + c), -1);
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

void MgbaCore::reset(){
    if (m_data->loaded){
        m_data->core->reset(m_data->core);
    }
}


}
}

#endif
