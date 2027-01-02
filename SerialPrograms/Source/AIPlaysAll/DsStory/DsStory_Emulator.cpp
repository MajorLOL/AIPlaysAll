/*  AIPlaysAll Auto Story of the DS games: the DS emulator inside the program
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <mutex>
#include <system_error>
#include <type_traits>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/Filesystem/FileIO.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "DsStory_Emulator.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#else
#include <dlfcn.h>
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{


using namespace Libretro;


namespace{

uint32_t read_u16(const uint8_t* bytes){
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8);
}
uint32_t read_u32(const uint8_t* bytes){
    return read_u16(bytes) | (read_u16(bytes + 2) << 16);
}

//  Up to "most" bytes. Empty: not there, or not to be read.
std::vector<uint8_t> read_file(const std::string& path, size_t most = SIZE_MAX){
    std::vector<uint8_t> ret;
    FileIO file(path, FileMode::READ | FileMode::BINARY);
    if (!file.is_open() || !file.seek(0, SEEK_END)){
        return ret;
    }
    const int64_t bytes = file.tell();
    if (bytes <= 0 || !file.seek(0, SEEK_SET)){
        return ret;
    }
    ret.resize(std::min((size_t)bytes, most));
    ret.resize(file.read(ret.data(), ret.size()));
    return ret;
}

bool starts_with(const std::vector<uint8_t>& bytes, const char* text, size_t length){
    return bytes.size() >= length && memcmp(bytes.data(), text, length) == 0;
}
bool is_packed(const std::vector<uint8_t>& bytes){
    return starts_with(bytes, "PK\x03\x04", 4) || starts_with(bytes, "7z\xbc\xaf", 4) || starts_with(bytes, "Rar!", 4);
}

bool is_plain(const std::string& text){
    return std::all_of(text.begin(), text.end(), [](char c){ return (unsigned char)c < 0x80; });
}

//  The path for a core. On Windows melonDS and DeSmuME open files with a path in
//  the old code page, where "Pokémon" does not come through. Windows usually has
//  a second, plain name for such a file or folder. Empty: not here.
std::string path_for_core(const std::string& path){
#ifdef _WIN32
    if (!is_plain(path)){
        const std::wstring wide = Filesystem::Path(path).stdpath().wstring();
        std::wstring plain((size_t)GetShortPathNameW(wide.c_str(), nullptr, 0), L'\0');
        if (plain.empty()){
            return std::string();
        }
        plain.resize((size_t)GetShortPathNameW(wide.c_str(), plain.data(), (DWORD)plain.size()));
        const std::string ret = Filesystem::Path(std::filesystem::path(plain)).string();
        return is_plain(ret) ? ret : std::string();
    }
#endif
    return path;
}

}



//
//  The library
//

namespace{

//  What the first bytes say about whose library it is. Empty: this computer's,
//  or nothing to say about it.
std::string whose_library(const std::vector<uint8_t>& head){
#if defined(_WIN32)
    const std::string here = "Windows";
#elif defined(__APPLE__)
    const std::string here = "macOS";
#else
    const std::string here = "Linux";
#endif
#if defined(_M_ARM64) || defined(__aarch64__)
    const std::string processor_here = "ARM, 64-bit";
#else
    const std::string processor_here = "x86, 64-bit";
#endif

    std::string system;
    std::string processor = "another processor";
    if (head.size() >= 0x40 && starts_with(head, "MZ", 2)){
        const size_t at = read_u32(head.data() + 0x3c);
        if (at + 6 > head.size() || memcmp(head.data() + at, "PE\0\0", 4) != 0){
            return std::string();
        }
        system = "Windows";
        switch (read_u16(head.data() + at + 4)){
        case 0x8664: processor = "x86, 64-bit"; break;
        case 0x014c: processor = "x86, 32-bit"; break;
        case 0xaa64: processor = "ARM, 64-bit"; break;
        }
    }else if (head.size() >= 20 && starts_with(head, "\x7f" "ELF", 4)){
        system = "Linux";
        switch (read_u16(head.data() + 18)){
        case 0x3e: processor = "x86, 64-bit"; break;
        case 0x03: processor = "x86, 32-bit"; break;
        case 0xb7: processor = "ARM, 64-bit"; break;
        case 0x28: processor = "ARM, 32-bit"; break;
        }
    }else if (head.size() >= 8 && starts_with(head, "\xcf\xfa\xed\xfe", 4)){
        system = "macOS";
        switch (read_u32(head.data() + 4)){
        case 0x01000007: processor = "x86, 64-bit"; break;
        case 0x0100000c: processor = "ARM, 64-bit"; break;
        }
    }else{
        //  Not a library, or one of a Mac for more than one processor. Loading
        //  it tells.
        return std::string();
    }
    if (system == here && processor == processor_here){
        return std::string();
    }
    return "It is for " + system + " (" + processor + "), and this is " + here + " (" + processor_here + ").";
}


class LoadedLibrary final : public LibretroLibrary{
public:
    LoadedLibrary(Logger& logger, const std::string& path){
        const std::string intro = "The emulator core \"" + path + "\" ";
        if (path.empty()){
            throw UserSetupError(
                logger,
                "Choose the file of the emulator core first: a libretro core of melonDS, melonDS DS or DeSmuME."
            );
        }
        if (!Filesystem::is_regular_file(path)){
            throw UserSetupError(logger, intro + "is not there. Choose the file again.");
        }
        const std::vector<uint8_t> head = read_file(path, 0x1000);
        if (is_packed(head)){
            throw UserSetupError(logger, intro + "is still packed. Unpack it, and choose the file that comes out.");
        }
        const std::string whose = whose_library(head);
        if (!whose.empty()){
            throw UserSetupError(logger, intro + "does not work on this computer. " + whose);
        }

        const std::string why = open(Filesystem::absolute(path));
        if (m_handle == nullptr){
            throw UserSetupError(logger, intro + "cannot be loaded: " + why);
        }

        const char* missing = nullptr;
        auto find = [&](auto& function, const char* name){
            void* address = find_function(name);
            if (address == nullptr && missing == nullptr){
                missing = name;
            }
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(address);
        };
        find(api.api_version,               "retro_api_version");
        find(api.set_environment,           "retro_set_environment");
        find(api.set_video_refresh,         "retro_set_video_refresh");
        find(api.set_audio_sample,          "retro_set_audio_sample");
        find(api.set_audio_sample_batch,    "retro_set_audio_sample_batch");
        find(api.set_input_poll,            "retro_set_input_poll");
        find(api.set_input_state,           "retro_set_input_state");
        find(api.init,                      "retro_init");
        find(api.deinit,                    "retro_deinit");
        find(api.get_system_info,           "retro_get_system_info");
        find(api.get_system_av_info,        "retro_get_system_av_info");
        find(api.load_game,                 "retro_load_game");
        find(api.unload_game,               "retro_unload_game");
        find(api.run,                       "retro_run");
        find(api.reset,                     "retro_reset");
        find(api.serialize_size,            "retro_serialize_size");
        find(api.serialize,                 "retro_serialize");
        find(api.unserialize,               "retro_unserialize");
        find(api.get_memory_data,           "retro_get_memory_data");
        find(api.get_memory_size,           "retro_get_memory_size");
        if (missing != nullptr){
            close();
            throw UserSetupError(
                logger,
                intro + "is not a libretro core (it has no \"" + missing + "\"). "
                "The emulators' own programs do not work here, only their libretro cores."
            );
        }
    }
    ~LoadedLibrary(){
        close();
    }

private:
#ifdef _WIN32
    std::string open(const Filesystem::Path& path){
        //  The folder of the core is searched too, for the libraries that came
        //  with it. That needs the whole path, with backslashes.
        std::wstring name = path.stdpath().wstring();
        std::replace(name.begin(), name.end(), L'/', L'\\');

        //  No box of Windows itself about a missing library.
        DWORD mode = 0;
        SetThreadErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX, &mode);
        m_handle = LoadLibraryExW(
            name.c_str(), nullptr,
            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS
        );
        const DWORD error = GetLastError();
        SetThreadErrorMode(mode, nullptr);

        switch (error){
        case ERROR_BAD_EXE_FORMAT:
            return "it is not a library for this computer (it must be a .dll for 64-bit Windows).";
        case ERROR_MOD_NOT_FOUND:
            return
                "it needs another .dll that is not there. If other .dll files came with the core, put them in the same folder.";
        default:
            return "Windows says error " + std::to_string(error) + ".";
        }
    }
    void* find_function(const char* name) const{
        return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(m_handle), name));
    }
    void close(){
        if (m_handle != nullptr){
            FreeLibrary(static_cast<HMODULE>(m_handle));
            m_handle = nullptr;
        }
    }
#else
    std::string open(const Filesystem::Path& path){
        m_handle = dlopen(path.string().c_str(), RTLD_NOW | RTLD_LOCAL);
        const char* error = m_handle == nullptr ? dlerror() : nullptr;
        return error == nullptr ? std::string() : std::string(error);
    }
    void* find_function(const char* name) const{
        return dlsym(m_handle, name);
    }
    void close(){
        if (m_handle != nullptr){
            dlclose(m_handle);
            m_handle = nullptr;
        }
    }
#endif

    void* m_handle = nullptr;
};

}

std::unique_ptr<LibretroLibrary> load_library(Logger& logger, const std::string& path){
    return std::make_unique<LoadedLibrary>(logger, path);
}



//
//  The picture for others
//

void PictureFeed::put(const std::vector<uint32_t>& picture){
    LockGuard<Mutex> lg(m_lock);
    m_picture = picture;
    m_serial++;
}
bool PictureFeed::newer(uint64_t& serial, std::vector<uint32_t>& picture) const{
    LockGuard<Mutex> lg(m_lock);
    if (serial == m_serial){
        return false;
    }
    serial = m_serial;
    picture = m_picture;
    return true;
}
std::vector<uint32_t> PictureFeed::latest() const{
    LockGuard<Mutex> lg(m_lock);
    return m_picture;
}
void PictureFeed::clear(){
    LockGuard<Mutex> lg(m_lock);
    m_picture.clear();
    m_serial++;
}



//
//  The save of the cartridge
//

namespace{

//  A chip that nothing was written on, or that was wiped.
bool is_blank(const std::vector<uint8_t>& save){
    return
        std::all_of(save.begin(), save.end(), [](uint8_t byte){ return byte == 0xff; }) ||
        std::all_of(save.begin(), save.end(), [](uint8_t byte){ return byte == 0x00; });
}

//  How many looks a save that goes on changing may wait.
constexpr int MOST_LOOKS = 10;

}

std::vector<uint8_t> CartridgeSave::without_footer(std::vector<uint8_t> file){
    //  The bytes of the chip, a line of text, six numbers, and this mark.
    static const std::string END = "|-DESMUME SAVE-|";
    static const std::string LINE = "|<--Snip above here";
    static constexpr size_t MOST_FOOTER = 256;
    static constexpr size_t SMALLER_FLASH = 256 * 1024;
    static constexpr size_t LARGEST_FLASH = 512 * 1024;

    if (file.size() < END.size() || memcmp(file.data() + file.size() - END.size(), END.data(), END.size()) != 0){
        return file;
    }
    const auto from = file.end() - (ptrdiff_t)std::min(file.size(), MOST_FOOTER);
    const auto line = std::search(from, file.end(), LINE.begin(), LINE.end());
    if (line != file.end()){
        file.erase(line, file.end());
        //  DeSmuME's file only grows as far as the game wrote. The larger chips
        //  of flash are of 256 or 512 KB, and it is always the larger one here.
        if (file.size() > SMALLER_FLASH / 2 && file.size() < LARGEST_FLASH){
            file.resize(LARGEST_FLASH, 0xff);
        }
    }
    return file;
}

CartridgeSave::CartridgeSave(Logger& logger, const std::string& rom_path, const std::string& folder, StartSave start)
    : m_logger(logger)
    , m_start(start)
{
    const Filesystem::Path rom = Filesystem::absolute(rom_path);
    const Filesystem::Path ours = folder.empty()
        ? rom.parent_path() / Filesystem::Path("AIPlaysAll")
        : Filesystem::absolute(folder);
    const std::string name = rom.stem().string();
    m_file = (ours / Filesystem::Path(name + ".sav")).string();
    m_core_folder = (ours / Filesystem::Path("core")).string();

    std::string error;
    try{
        Filesystem::create_directories(m_core_folder);
    }catch (const std::exception& e){
        error = e.what();
    }
    if (!Filesystem::is_directory(m_core_folder)){
        throw UserSetupError(
            logger,
            "The save of the game cannot be kept in \"" + ours.string() + "\". Choose another folder for it. " + error
        );
    }

    if (start == StartSave::BLANK){
        //  The old one is put away once the core took the game: game_started().
        return;
    }
    if (Filesystem::exists(m_file)){
        m_disk = read_file(m_file);
        if (m_disk.empty() && Filesystem::file_size(m_file) != 0){
            //  Going on would start a new game and write it over this one.
            throw UserSetupError(logger, "The save \"" + m_file + "\" cannot be read.");
        }
    }
    if (!m_disk.empty()){
        m_logger.log("The save of the game: " + m_file);
        keep_backups();
        m_seen = m_disk;
        return;
    }

    //  The player's own, of another emulator. Only read.
    Filesystem::Path theirs = rom;
    for (const char* extension : {".sav", ".dsv"}){
        theirs.replace_extension(Filesystem::Path(extension));
        std::vector<uint8_t> save = without_footer(read_file(theirs.string()));
        if (save.empty() || is_blank(save)){
            continue;
        }
        if (!write(m_file, save)){
            throw UserSetupError(logger, "The save of the game cannot be written to \"" + m_file + "\".");
        }
        m_disk = std::move(save);
        m_logger.log("Goes on with a copy of the save \"" + theirs.string() + "\": " + m_file);
        break;
    }
    m_seen = m_disk;
}

void CartridgeSave::game_started(){
    if (m_start != StartSave::BLANK || !Filesystem::exists(m_file)){
        return;
    }
    const Filesystem::Path file = m_file;
    const std::string away =
        (file.parent_path() / Filesystem::Path(file.stem().string() + " " + now_to_filestring() + ".sav")).string();
    std::error_code ec;
    Filesystem::rename(m_file, away, ec);
    if (ec){
        throw UserSetupError(
            m_logger,
            "The save \"" + m_file + "\" cannot be put away for a new game: " + ec.message()
        );
    }
    m_logger.log("A new cartridge. The save that there was is now: " + away);
}

void CartridgeSave::keep_backups(){
    //  Often nothing was saved since the last start. Then the older ones stay.
    if (read_file(m_file + ".bak") == m_disk){
        return;
    }
    std::error_code ec;
    if (Filesystem::exists(m_file + ".bak2")){
        Filesystem::rename(m_file + ".bak2", m_file + ".bak3", ec);
    }
    if (Filesystem::exists(m_file + ".bak")){
        Filesystem::rename(m_file + ".bak", m_file + ".bak2", ec);
    }
    if (!write(m_file + ".bak", m_disk)){
        throw UserSetupError(m_logger, "No copy of the save can be made: \"" + m_file + ".bak\".");
    }
}

bool CartridgeSave::write(const std::string& path, const std::vector<uint8_t>& bytes){
    const Filesystem::Path beside = Filesystem::unique_temp_path(path);
    bool good = false;
    {
        FileIO file(beside, FileMode::WRITE | FileMode::BINARY);
        good = file.is_open() && file.write(bytes.data(), bytes.size()) == bytes.size() && file.flush();
    }
    if (good){
        std::error_code ec;
        Filesystem::rename(beside, path, ec);
        good = !ec;
    }
    if (!good){
        Filesystem::remove_no_throw(beside);
        //  It is tried again and again.
        if (!m_failing){
            m_logger.log("The save of the game cannot be written to: " + path, COLOR_RED);
        }
    }
    m_failing = !good;
    return good;
}

void CartridgeSave::give_to_core(const std::string& name){
    m_core_sav = (Filesystem::Path(m_core_folder) / Filesystem::Path(name + ".sav")).string();
    m_core_dsv = (Filesystem::Path(m_core_folder) / Filesystem::Path(name + ".dsv")).string();
    remove_core_files();
    if (!m_disk.empty() && !write(m_core_sav, m_disk)){
        throw UserSetupError(m_logger, "The emulator cannot be given the save, in \"" + m_core_folder + "\".");
    }
}
std::vector<uint8_t> CartridgeSave::written_by_core() const{
    //  DeSmuME reads a .sav only when it has no .dsv yet, and writes a .dsv.
    std::vector<uint8_t> save = without_footer(read_file(m_core_dsv));
    return save.empty() ? read_file(m_core_sav) : save;
}
void CartridgeSave::remove_core_files(){
    Filesystem::remove_no_throw(m_core_sav);
    Filesystem::remove_no_throw(m_core_dsv);
}

bool CartridgeSave::look(std::vector<uint8_t> now, bool at_once){
    if (now.empty() || now == m_seen){
        m_waiting.clear();
        m_waited = 0;
        return true;
    }
    if (!at_once && now != m_waiting && m_waited < MOST_LOOKS){
        m_waiting = std::move(now);
        m_waited++;
        return true;
    }
    m_waiting.clear();
    m_waited = 0;

    if (is_blank(now)){
        if (!is_blank(m_disk)){
            m_logger.log("The cartridge was wiped. The save on the disk stays as it is: " + m_file, COLOR_RED);
        }
    }else if (now != m_disk){
        if (!write(m_file, now)){
            return false;
        }
        m_logger.log("The game saved: " + m_file);
        m_disk = now;
    }
    m_seen = std::move(now);
    return true;
}



//
//  The options of the cores
//

namespace{

//  Our answers to the options of the cores, the first that the core knows. The
//  rest stays as the core has it.
//   -  the two screens above each other without a gap, 1:1, and the touch as a
//      place in that picture, without a cursor in it;
//   -  drawn by the processor: there is no window for a graphics card here;
//   -  the BIOS files that are in the core, an English DS, right into the game;
//   -  no microphone, no network, no cards with files;
//   -  "fast memory" lets a wrong address of the game be a crash that the core
//      catches. In a program that reports its own crashes that is asking for it.
const std::map<std::string, std::vector<std::string>>& wanted_options(){
    static const std::map<std::string, std::vector<std::string>> OPTIONS{
        //  melonDS. "melonds_use_fw_settings" disabled: the language below counts.
        {"melonds_console_mode",                {"DS", "ds"}},
        {"melonds_boot_directly",               {"enabled"}},
        {"melonds_use_fw_settings",             {"disabled"}},
        {"melonds_language",                    {"English"}},
        {"melonds_randomize_mac_address",       {"disabled"}},
        {"melonds_dsi_sdcard",                  {"disabled"}},
        {"melonds_threaded_renderer",           {"enabled"}},
        {"melonds_opengl_renderer",             {"disabled"}},
        {"melonds_audio_interpolation",         {"None", "disabled"}},
        {"melonds_touch_mode",                  {"Touch", "touch"}},
        {"melonds_screen_layout",               {"Top/Bottom"}},
        {"melonds_screen_gap",                  {"0"}},
        {"melonds_jit_fast_memory",             {"disabled"}},

        //  melonDS DS, where it is not the same.
        {"melonds_boot_mode",                   {"direct"}},
        {"melonds_sysfile_mode",                {"builtin"}},
        {"melonds_firmware_language",           {"en"}},
        {"melonds_firmware_username",           {"melonDS DS"}},
        {"melonds_network_mode",                {"disabled"}},
        {"melonds_mic_input",                   {"silence", "Blow Noise"}},
        {"melonds_render_mode",                 {"software"}},
        {"melonds_number_of_screen_layouts",    {"1"}},
        {"melonds_screen_layout1",              {"top-bottom"}},
        {"melonds_show_cursor",                 {"disabled"}},
        {"melonds_homebrew_sdcard",             {"disabled"}},
        {"melonds_solar_sensor_host_sensor",    {"disabled"}},
        {"melonds_show_unsupported_features",   {"disabled"}},
        {"melonds_show_bios_warnings",          {"disabled"}},
        {"melonds_show_current_layout",         {"disabled"}},
        {"melonds_show_mic_state",              {"disabled"}},
        {"melonds_show_camera_state",           {"disabled"}},
        {"melonds_show_lid_state",              {"disabled"}},
        {"melonds_show_brightness_state",       {"disabled"}},
        {"melonds_show_sensor_reading",         {"disabled"}},
        {"melonds_show_pointer_coordinates",    {"disabled"}},

        //  DeSmuME.
        {"desmume_use_external_bios",           {"disabled"}},
        {"desmume_boot_into_bios",              {"disabled"}},
        {"desmume_firmware_language",           {"English"}},
        {"desmume_opengl_mode",                 {"disabled"}},
        {"desmume_internal_resolution",         {"256x192"}},
        {"desmume_screens_layout",              {"top/bottom"}},
        {"desmume_screens_gap",                 {"0"}},
        {"desmume_pointer_mouse",               {"enabled"}},
        {"desmume_pointer_type",                {"touch"}},
        {"desmume_pointer_device_l",            {"none"}},
        {"desmume_pointer_device_r",            {"none"}},
        {"desmume_input_rotation",              {"0"}},
        {"desmume_frameskip",                   {"0"}},
        {"desmume_num_cores",                   {"2"}},
        {"desmume_load_to_memory",              {"enabled"}},
    };
    return OPTIONS;
}
const std::map<std::string, std::vector<std::string>>& jit_options(bool on){
    static const std::map<std::string, std::vector<std::string>> ON{
        {"melonds_jit_enable",  {"enabled"}},
        {"desmume_cpu_mode",    {"jit"}},
    };
    static const std::map<std::string, std::vector<std::string>> OFF{
        {"melonds_jit_enable",  {"disabled"}},
        {"desmume_cpu_mode",    {"interpreter"}},
    };
    return on ? ON : OFF;
}

}

void DsEmulator::choose_option(const char* key, const std::vector<std::string>& values, const char* preset){
    std::string answer = preset != nullptr ? preset : values.empty() ? std::string() : values.front();

    const auto& jit = jit_options(m_options.jit);
    const auto& all = wanted_options();
    auto wanted = jit.find(key);
    bool known = wanted != jit.end();
    if (!known){
        wanted = all.find(key);
        known = wanted != all.end();
    }
    if (known){
        const auto choice = std::find_if(wanted->second.begin(), wanted->second.end(), [&](const std::string& value){
            return values.empty() || std::find(values.begin(), values.end(), value) != values.end();
        });
        if (choice != wanted->second.end()){
            answer = *choice;
        }else{
            m_logger.log(
                m_core_name + ": the option \"" + key + "\" has no \"" + wanted->second.front() + "\", so it stays \"" + answer + "\".",
                COLOR_ORANGE
            );
        }
    }

    //  The core may still hold the text of the last time.
    std::string& now = m_core_options[key];
    if (now != answer){
        now = std::move(answer);
    }
}
template <typename Definition>
void DsEmulator::choose_options(const Definition* definitions){
    for (; definitions != nullptr && definitions->key != nullptr; definitions++){
        std::vector<std::string> values;
        for (const OptionValue& value : definitions->values){
            if (value.value == nullptr){
                break;
            }
            values.emplace_back(value.value);
        }
        choose_option(definitions->key, values, definitions->default_value);
    }
}
void DsEmulator::choose_options(const Variable* variables){
    for (; variables != nullptr && variables->key != nullptr; variables++){
        std::vector<std::string> values;
        if (variables->value != nullptr){
            const std::string text = variables->value;
            size_t from = text.find(';');
            from = from == std::string::npos ? 0 : text.find_first_not_of(' ', from + 1);
            while (from != std::string::npos){
                const size_t to = text.find('|', from);
                values.emplace_back(text.substr(from, to == std::string::npos ? to : to - from));
                from = to == std::string::npos ? to : to + 1;
            }
        }
        choose_option(variables->key, values, nullptr);
    }
}



//
//  What the core calls
//

std::atomic<DsEmulator*> DsEmulator::s_current{nullptr};

//  Nothing may be thrown through the core: that is another program's code. It
//  is thrown on once the core is back.
struct DsEmulator::Callbacks{
    template <typename Result, typename Lambda>
    static Result guard(Result otherwise, Lambda&& lambda) noexcept{
        DsEmulator* emulator = s_current.load(std::memory_order_acquire);
        if (emulator == nullptr){
            return otherwise;
        }
        try{
            return lambda(*emulator);
        }catch (...){
            if (!emulator->m_thrown){
                emulator->m_thrown = std::current_exception();
            }
            return otherwise;
        }
    }

    static bool environment(unsigned command, void* data){
        return guard(false, [&](DsEmulator& emulator){ return emulator.environment(command, data); });
    }
    static void video(const void* data, unsigned width, unsigned height, size_t pitch){
        guard(false, [&](DsEmulator& emulator){
            emulator.got_picture(data, width, height, pitch);
            return true;
        });
    }
    static size_t audio_batch(const int16_t* data, size_t frames){
        return guard(frames, [&](DsEmulator& emulator){
            if (emulator.m_options.on_audio && data != nullptr && frames != 0){
                emulator.m_options.on_audio(data, frames);
            }
            return frames;
        });
    }
    static void audio_sample(int16_t left, int16_t right){
        const int16_t both[2] = {left, right};
        audio_batch(both, 1);
    }
    static void input_poll(){}
    static int16_t input_state(unsigned port, unsigned device, unsigned index, unsigned id){
        if (port != 0){
            return 0;
        }
        return guard((int16_t)0, [&](DsEmulator& emulator){ return emulator.input_state(device, index, id); });
    }

    //  The cores also call this from threads of their own.
    static void log(int level, const char* format, ...){
        char text[1024];
        va_list arguments;
        va_start(arguments, format);
        vsnprintf(text, sizeof(text), format, arguments);
        va_end(arguments);

        DsEmulator* emulator = s_current.load(std::memory_order_acquire);
        if (emulator == nullptr || level < (int)LogLevelOfCore::INFO){
            return;
        }
        //  A core that complains about every picture would fill the disk.
        static constexpr uint32_t MOST_LINES = 1000;
        const uint32_t line = emulator->m_logged.fetch_add(1, std::memory_order_relaxed);
        if (line > MOST_LINES){
            return;
        }
        std::string message = text;
        while (!message.empty() && (message.back() == '\n' || message.back() == '\r')){
            message.pop_back();
        }
        if (message.empty()){
            return;
        }
        if (line == MOST_LINES){
            message = "(the rest of what it says is left out)";
        }
        try{
            emulator->m_logger.log(
                "Emulator core: " + message,
                level >= (int)LogLevelOfCore::PROBLEM ? COLOR_RED :
                level == (int)LogLevelOfCore::WARNING ? COLOR_ORANGE : COLOR_GRAY
            );
        }catch (...){}
    }
};

void DsEmulator::said(const char* text){
    if (text == nullptr || text[0] == '\0'){
        return;
    }
    m_last_message = text;
    m_logger.log("Emulator core: " + m_last_message, COLOR_ORANGE);
}

bool DsEmulator::environment(unsigned command, void* data){
    switch (command){
    case ENV_GET_INPUT_BITMASKS:
    case ENV_SET_PERFORMANCE_LEVEL:
    case ENV_SET_INPUT_DESCRIPTORS:
    case ENV_SET_SUPPORT_NO_GAME:
    case ENV_SET_SUBSYSTEM_INFO:
    case ENV_SET_CONTROLLER_INFO:
    case ENV_SET_MEMORY_MAPS:
    case ENV_SET_GEOMETRY:
    case ENV_SET_SERIALIZATION_QUIRKS:
    case ENV_SET_CORE_OPTIONS_DISPLAY:
        //  Good to know, but nothing for us.
        return true;
    case ENV_SHUTDOWN:
        m_gave_up = true;
        return true;
    }

    if (data == nullptr){
        return false;
    }
    switch (command){
    case ENV_GET_CAN_DUPE:
        *static_cast<bool*>(data) = true;
        return true;

    case ENV_SET_PIXEL_FORMAT:{
        const PixelFormat format = *static_cast<const PixelFormat*>(data);
        switch (format){
        case PixelFormat::XRGB1555:
        case PixelFormat::XRGB8888:
        case PixelFormat::RGB565:
            m_format = format;
            return true;
        }
        return false;
    }
    case ENV_SET_SYSTEM_AV_INFO:
        m_audio_rate = static_cast<const SystemAvInfo*>(data)->timing.sample_rate;
        return true;

    case ENV_GET_SYSTEM_DIRECTORY:
        *static_cast<const char**>(data) = m_system_folder.c_str();
        return true;
    case ENV_GET_SAVE_DIRECTORY:
        *static_cast<const char**>(data) = m_save_folder.c_str();
        return true;
    case ENV_GET_USERNAME:
        //  The name in the settings of the DS. The game does not ask for it.
        *static_cast<const char**>(data) = "Player";
        return true;
    case ENV_GET_LANGUAGE:
        *static_cast<unsigned*>(data) = LANGUAGE_ENGLISH;
        return true;

    case ENV_GET_CORE_OPTIONS_VERSION:
        *static_cast<unsigned*>(data) = 2;
        return true;
    case ENV_SET_VARIABLES:
        choose_options(static_cast<const Variable*>(data));
        return true;
    case ENV_SET_CORE_OPTIONS:
        choose_options(static_cast<const OptionV1*>(data));
        return true;
    case ENV_SET_CORE_OPTIONS_INTL:
        choose_options(static_cast<const OptionsV1Intl*>(data)->us);
        return true;
    case ENV_SET_CORE_OPTIONS_V2:
        choose_options(static_cast<const OptionsV2*>(data)->definitions);
        return true;
    case ENV_SET_CORE_OPTIONS_V2_INTL:{
        const OptionsV2* us = static_cast<const OptionsV2Intl*>(data)->us;
        if (us != nullptr){
            choose_options(us->definitions);
        }
        return true;
    }
    case ENV_GET_VARIABLE:{
        Variable& variable = *static_cast<Variable*>(data);
        variable.value = nullptr;
        if (variable.key == nullptr){
            return false;
        }
        const auto option = m_core_options.find(variable.key);
        if (option == m_core_options.end()){
            return false;
        }
        variable.value = option->second.c_str();
        return true;
    }
    case ENV_GET_VARIABLE_UPDATE:
        //  Ours never change.
        *static_cast<bool*>(data) = false;
        return true;

    case ENV_GET_LOG_INTERFACE:
        static_cast<LogInterface*>(data)->log = &Callbacks::log;
        return true;
    case ENV_GET_MESSAGE_INTERFACE_VERSION:
        *static_cast<unsigned*>(data) = 1;
        return true;
    case ENV_SET_MESSAGE:
        said(static_cast<const Message*>(data)->text);
        return true;
    case ENV_SET_MESSAGE_EXT:
        said(static_cast<const MessageExt*>(data)->text);
        return true;
    }

    //  Among them ENV_SET_HW_RENDER: a graphics card, a microphone, rumble, a
    //  network, sensors, files through us.
    return false;
}

int16_t DsEmulator::input_state(unsigned device, unsigned index, unsigned id) const{
    if (index != 0){
        return 0;
    }
    if (device == DEVICE_JOYPAD){
        if (id == JOYPAD_MASK){
            return (int16_t)m_joypad;
        }
        return id < 16 ? (int16_t)((m_joypad >> id) & 1) : (int16_t)0;
    }
    if (device != DEVICE_POINTER || !m_touch){
        return 0;
    }

    //  The middle of the pixel, as a part of the whole picture: the cores round
    //  down (and one of them reckons with fractions).
    auto position = [](unsigned pixel, unsigned scale, unsigned all){
        const int64_t middle = 2 * (int64_t)pixel + scale;
        return (int16_t)std::clamp<int64_t>(middle * 0x8000 / all - 0x8000, -0x7fff, 0x7fff);
    };
    switch (id){
    case POINTER_X:
        return position(m_layout.bottom_x + (unsigned)m_touch->x * m_layout.scale, m_layout.scale, m_layout.width);
    case POINTER_Y:
        return position(m_layout.bottom_y + (unsigned)m_touch->y * m_layout.scale, m_layout.scale, m_layout.height);
    case POINTER_PRESSED:
    case POINTER_COUNT:
        return 1;
    }
    return 0;
}

//  In a picture of this size.
bool DsEmulator::find_layout(unsigned width, unsigned height, Layout& layout){
    constexpr unsigned SCREEN_WIDTH = (unsigned)WIDTH;
    constexpr unsigned SCREEN_HEIGHT = (unsigned)HEIGHT / 2;

    layout.width = width;
    layout.height = height;
    layout.top_x = 0;

    //  Above each other, perhaps with a gap.
    if (width != 0 && width % SCREEN_WIDTH == 0){
        const unsigned scale = width / SCREEN_WIDTH;
        const unsigned screen = scale * SCREEN_HEIGHT;
        if (height >= 2 * screen && height < 3 * screen){
            layout.scale = scale;
            layout.bottom_x = 0;
            layout.bottom_y = height - screen;
            return true;
        }
    }
    //  Beside each other.
    if (height != 0 && height % SCREEN_HEIGHT == 0){
        const unsigned scale = height / SCREEN_HEIGHT;
        const unsigned screen = scale * SCREEN_WIDTH;
        if (width >= 2 * screen && width < 3 * screen){
            layout.scale = scale;
            layout.bottom_x = width - screen;
            layout.bottom_y = 0;
            return true;
        }
    }
    return false;
}

void DsEmulator::got_picture(const void* data, unsigned width, unsigned height, size_t pitch){
    if (data == nullptr){
        //  The same as the last one.
        return;
    }
    if (width != m_layout.width || height != m_layout.height){
        Layout layout;
        if (!find_layout(width, height, layout)){
            m_strange_picture = std::to_string(width) + " x " + std::to_string(height);
            return;
        }
        m_layout = layout;
    }

    //  Five bits to eight, and six to eight.
    auto five = [](uint32_t value){ return (value << 3) | (value >> 2); };
    auto six = [](uint32_t value){ return (value << 2) | (value >> 4); };

    const uint8_t* const bytes = static_cast<const uint8_t*>(data);
    const unsigned scale = m_layout.scale;
    for (unsigned r = 0; r < HEIGHT; r++){
        const bool bottom = r >= HEIGHT / 2;
        const unsigned x = bottom ? m_layout.bottom_x : m_layout.top_x;
        const unsigned y = bottom ? m_layout.bottom_y + (r - (unsigned)HEIGHT / 2) * scale : r * scale;
        const uint8_t* row = bytes + (size_t)(y + scale / 2) * pitch;
        uint32_t* out = m_picture.data() + r * WIDTH;
        const unsigned first = x + scale / 2;
        switch (m_format){
        case PixelFormat::XRGB8888:{
            const uint32_t* pixels = reinterpret_cast<const uint32_t*>(row) + first;
            for (size_t c = 0; c < WIDTH; c++){
                out[c] = pixels[c * scale] | 0xff000000;
            }
            break;
        }
        case PixelFormat::RGB565:{
            const uint16_t* pixels = reinterpret_cast<const uint16_t*>(row) + first;
            for (size_t c = 0; c < WIDTH; c++){
                const uint32_t pixel = pixels[c * scale];
                out[c] = 0xff000000 | (five(pixel >> 11) << 16) | (six((pixel >> 5) & 63) << 8) | five(pixel & 31);
            }
            break;
        }
        case PixelFormat::XRGB1555:{
            const uint16_t* pixels = reinterpret_cast<const uint16_t*>(row) + first;
            for (size_t c = 0; c < WIDTH; c++){
                const uint32_t pixel = pixels[c * scale];
                out[c] = 0xff000000 | (five((pixel >> 10) & 31) << 16) | (five((pixel >> 5) & 31) << 8) | five(pixel & 31);
            }
            break;
        }
        }
    }
}



//
//  The emulator
//

namespace{

//  Where the DS keeps a copy of the first bytes of the cartridge, from the start
//  of the game on.
constexpr size_t HEADER_IN_RAM = 0x3ffe00;
constexpr size_t HEADER_COMPARED = 16;          //  the title and the game code
constexpr uint64_t HEADER_WITHIN = 120;         //  pictures

constexpr size_t MOST_ROM_BYTES = 0x20000000;

//  In front of our own states: a core that gets the state of another one is
//  free to crash.
constexpr const char* STATE_MARK = "AIPlaysAll DS state 1";

constexpr std::chrono::milliseconds LOOK_AT_SAVE_EVERY(500);

}

void DsEmulator::fail(const std::string& message){
    throw UserSetupError(m_logger, message);
}

DsEmulator::DsEmulator(Logger& logger, DsEmulatorOptions options)
    : m_logger(logger)
    , m_options(std::move(options))
    , m_feed(m_options.feed ? m_options.feed : std::make_shared<PictureFeed>())
    , m_picture(WIDTH * HEIGHT, 0xff000000)
    , m_speed(m_options.speed)
{
    DsEmulator* nobody = nullptr;
    if (!s_current.compare_exchange_strong(nobody, this)){
        fail("The DS emulator is already running in another program. Stop that one first: there can be one at a time.");
    }
    try{
        start();
    }catch (...){
        close();
        throw;
    }
}
DsEmulator::~DsEmulator(){
    close();
}

void DsEmulator::check_game(){
    const std::string& path = m_options.rom_path;
    const std::string intro = "The game \"" + path + "\" ";
    if (path.empty()){
        fail("Choose the file of the game first: a .nds file.");
    }
    if (!Filesystem::is_regular_file(path)){
        fail(intro + "is not there. Choose the file again.");
    }
    if (Filesystem::file_size(path) > MOST_ROM_BYTES){
        fail(intro + "is not a game of the DS: it is too large.");
    }
    m_rom = read_file(path);
    if (is_packed(m_rom)){
        fail(intro + "is still packed. Unpack it, and choose the .nds file that comes out.");
    }

    //  The header has where in the file the program of the game is.
    auto inside = [&](size_t offset_at, size_t bytes_at){
        const uint64_t from = read_u32(m_rom.data() + offset_at);
        const uint64_t bytes = read_u32(m_rom.data() + bytes_at);
        return from >= 0x100 && bytes != 0 && from + bytes <= m_rom.size();
    };
    if (m_rom.size() < 0x200 || !inside(0x20, 0x2c) || !inside(0x30, 0x3c)){
        fail(intro + "is not a game of the DS, or a part of the file is missing.");
    }
    if (m_rom[0x12] == 3){
        fail(intro + "is only for the DSi. This emulator is a DS.");
    }
    for (size_t c = 0x0c; c < 0x10; c++){
        const char letter = (char)m_rom[c];
        m_game_code += letter > ' ' && letter < 0x7f ? letter : '-';
    }
    m_header.assign(m_rom.begin(), m_rom.begin() + HEADER_COMPARED);
}

void DsEmulator::start(){
    if (m_options.api){
        m_api = *m_options.api;
    }else{
        m_library = load_library(m_logger, m_options.core_path);
        m_api = m_library->api;
    }
    const std::string core = m_options.core_path.empty() ? "" : " \"" + m_options.core_path + "\"";

    const unsigned version = m_api.api_version();
    if (version != API_VERSION){
        fail(
            "The emulator core" + core + " is made for another version of the libretro interface (" +
            std::to_string(version) + ") than this program (" + std::to_string(API_VERSION) + "). "
            "Look for a newer AIPlaysAll, or take an older core."
        );
    }

    SystemInfo info{};
    m_api.get_system_info(&info);
    const std::string library = info.library_name == nullptr ? "" : info.library_name;
    m_core_name = library + (info.library_version == nullptr ? "" : std::string(" ") + info.library_version);
    const std::string extensions = "|" + std::string(info.valid_extensions == nullptr ? "" : info.valid_extensions) + "|";
    if (extensions.find("|nds|") == std::string::npos){
        fail(
            "The emulator core" + core + " (" + m_core_name + ") is not for the DS. "
            "Take the libretro core of melonDS, melonDS DS or DeSmuME."
        );
    }
    m_writes_save_late = library == "melonDS";

    check_game();
    m_logger.log("DS emulator: " + m_core_name + ", game " + m_game_code);

    m_save = std::make_unique<CartridgeSave>(
        m_logger, m_options.rom_path, m_options.save_folder, m_options.start_save
    );
    std::string system = m_options.system_folder;
    if (system.empty()){
        system = (Filesystem::Path(m_save->core_folder()) / Filesystem::Path("system")).string();
        Filesystem::create_directories(system);
    }

    //  The cores give their save the name of the game's file. One that takes the
    //  game from memory gets a name that always works.
    std::string game = m_save->core_folder() + "/game.nds";
    if (info.need_fullpath){
        game = path_for_core(Filesystem::absolute(m_options.rom_path).string());
        m_rom.clear();
        m_rom.shrink_to_fit();
    }
    m_system_folder = path_for_core(system);
    m_save_folder = path_for_core(m_save->core_folder());
    if (game.empty() || m_save_folder.empty() || m_system_folder.empty()){
        fail(
            library + " cannot open files with a letter like \"\xc3\xa9\" in the name or the folder: \"" +
            (game.empty() ? m_options.rom_path : m_save->core_folder()) +
            "\". Give them a plain name, or put them in another folder."
        );
    }
    m_save->give_to_core(Filesystem::Path(game).stem().string());

    m_api.set_environment(&Callbacks::environment);
    m_api.set_video_refresh(&Callbacks::video);
    m_api.set_audio_sample(&Callbacks::audio_sample);
    m_api.set_audio_sample_batch(&Callbacks::audio_batch);
    m_api.set_input_poll(&Callbacks::input_poll);
    m_api.set_input_state(&Callbacks::input_state);
    m_api.init();
    m_initialized = true;

    GameInfo rom{};
    rom.path = game.c_str();
    rom.data = m_rom.empty() ? nullptr : m_rom.data();
    rom.size = m_rom.size();
    m_loaded = m_api.load_game(&rom);
    if (!m_loaded || m_gave_up){
        fail(
            m_core_name + " does not take the game \"" + m_options.rom_path + "\"." +
            (m_last_message.empty() ? "" : " It says: " + m_last_message)
        );
    }

    SystemAvInfo av{};
    m_api.get_system_av_info(&av);
    m_audio_rate = av.timing.sample_rate;

    find_ram();
    put_save_in_core();
    m_save->game_started();

    const Clock::time_point now = Clock::now();
    m_next_frame = now;
    m_next_put = now;
    m_next_look = now + LOOK_AT_SAVE_EVERY;
    m_measured_at = now;
}

void DsEmulator::close() noexcept{
    try{
        if (m_loaded){
            if (m_writes_save_late && !m_gave_up){
                m_api.reset();
            }
            look_at_save(true);
        }
    }catch (...){}
    try{
        if (m_loaded){
            m_loaded = false;
            m_api.unload_game();
        }
        if (m_initialized){
            m_initialized = false;
            m_api.deinit();
        }
        if (m_save){
            m_save->remove_core_files();
        }
    }catch (...){}
    m_ram = nullptr;
    m_library.reset();

    DsEmulator* self = this;
    s_current.compare_exchange_strong(self, nullptr);
}


void DsEmulator::find_ram(){
    const size_t bytes = m_api.get_memory_size(MEMORY_SYSTEM_RAM);
    const void* data = m_api.get_memory_data(MEMORY_SYSTEM_RAM);
    m_ram = nullptr;
    if (data == nullptr || bytes < RAM_BYTES){
        fail(
            m_core_name + " does not show the memory of the DS (" + std::to_string(bytes) + " bytes), "
            "and the program reads the game from it. Take a newer core, or another one."
        );
    }
    m_ram = static_cast<const uint8_t*>(data);
}


void DsEmulator::put_save_in_core(){
    const size_t bytes = m_api.get_memory_size(MEMORY_SAVE_RAM);
    void* data = m_api.get_memory_data(MEMORY_SAVE_RAM);
    m_save_in_memory = data != nullptr && bytes != 0;
    if (m_save_in_memory){
        const std::vector<uint8_t>& save = m_save->on_disk();
        if (!save.empty() && save.size() != bytes){
            m_logger.log(
                "The save has " + std::to_string(save.size()) + " bytes, the cartridge " + std::to_string(bytes) + ".",
                COLOR_ORANGE
            );
        }
        //  A new chip is all ones; the core has zeros there.
        memset(data, 0xff, bytes);
        if (!save.empty()){
            memcpy(data, save.data(), std::min(bytes, save.size()));
        }
    }
    m_save->set_seen(save_of_core());
}
std::vector<uint8_t> DsEmulator::save_of_core() const{
    if (!m_save_in_memory){
        return m_save->written_by_core();
    }
    if (!m_loaded){
        return {};
    }
    const size_t bytes = m_api.get_memory_size(MEMORY_SAVE_RAM);
    const uint8_t* data = static_cast<const uint8_t*>(m_api.get_memory_data(MEMORY_SAVE_RAM));
    return data == nullptr ? std::vector<uint8_t>() : std::vector<uint8_t>(data, data + bytes);
}
void DsEmulator::look_at_save(bool at_once){
    if (m_save){
        m_save->look(save_of_core(), at_once);
    }
}
void DsEmulator::write_save(){
    look_at_save(true);
}


void DsEmulator::pace(){
    const double speed = m_speed.load(std::memory_order_relaxed);
    if (!(speed > 0)){
        return;
    }
    const Clock::duration picture = std::chrono::duration_cast<Clock::duration>(
        std::chrono::duration<double>(1 / (FRAMES_PER_SECOND * speed))
    );
    m_next_frame += picture;

    //  A computer that was busy for a moment catches up; one that is too slow, or
    //  a program that thought for a while, does not get a game that races on.
    const Clock::time_point now = Clock::now();
    if (m_next_frame + std::chrono::milliseconds(100) < now){
        m_next_frame = now;
        return;
    }
    //  And coming from "as fast as it can" there is nothing to wait for.
    m_next_frame = std::min(m_next_frame, now + picture);

    std::unique_lock<Mutex> lock(m_wait_lock);
    while (Clock::now() < m_next_frame){
        m_wait.wait_until(lock, m_next_frame);
    }
}
void DsEmulator::measure(){
    m_measured_frames++;
    const Clock::time_point now = Clock::now();
    const std::chrono::duration<double> passed = now - m_measured_at;
    if (passed.count() >= 1){
        m_measured.store((double)m_measured_frames / passed.count(), std::memory_order_relaxed);
        m_measured_at = now;
        m_measured_frames = 0;
    }
}


void DsEmulator::frame(uint16_t buttons, std::optional<Touch> touch){
    if (m_options.on_frame){
        m_options.on_frame();
    }
    if (m_gave_up){
        fail(m_core_name + " stopped by itself." + (m_last_message.empty() ? "" : " It says: " + m_last_message));
    }

    static constexpr std::pair<Button, Joypad> BUTTONS[] = {
        {BUTTON_A,      JOYPAD_A},
        {BUTTON_B,      JOYPAD_B},
        {BUTTON_X,      JOYPAD_X},
        {BUTTON_Y,      JOYPAD_Y},
        {BUTTON_L,      JOYPAD_L},
        {BUTTON_R,      JOYPAD_R},
        {BUTTON_START,  JOYPAD_START},
        {BUTTON_SELECT, JOYPAD_SELECT},
        {BUTTON_UP,     JOYPAD_UP},
        {BUTTON_DOWN,   JOYPAD_DOWN},
        {BUTTON_LEFT,   JOYPAD_LEFT},
        {BUTTON_RIGHT,  JOYPAD_RIGHT},
    };
    m_joypad = 0;
    for (const auto& [button, joypad] : BUTTONS){
        if (buttons & button){
            m_joypad |= 1u << joypad;
        }
    }
    m_touch = touch;
    if (m_touch){
        m_touch->x = std::clamp(m_touch->x, 0, (int)WIDTH - 1);
        m_touch->y = std::clamp(m_touch->y, 0, (int)HEIGHT / 2 - 1);
    }

    m_api.run();
    m_frames++;

    if (m_thrown){
        std::rethrow_exception(std::exchange(m_thrown, nullptr));
    }
    if (!m_strange_picture.empty()){
        fail(
            m_core_name + " gives a picture of " + std::exchange(m_strange_picture, "") +
            ", without the two screens above each other. Take a newer core, or another one."
        );
    }
    if (!m_ram_checked && !m_header.empty()){
        if (memcmp(m_ram + HEADER_IN_RAM, m_header.data(), m_header.size()) == 0){
            m_ram_checked = true;
        }else if (m_frames >= HEADER_WITHIN){
            m_ram_checked = true;
            m_logger.log(
                m_core_name + ": the header of the game is not where it belongs in the memory. "
                "What the program reads of the game may be wrong.",
                COLOR_RED
            );
        }
    }

    const Clock::time_point now = Clock::now();
    if (now >= m_next_put){
        static constexpr Clock::duration EVERY = std::chrono::duration_cast<Clock::duration>(std::chrono::microseconds(16667));
        m_feed->put(m_picture);
        m_next_put = std::max(m_next_put + EVERY, now - EVERY);
    }
    if (now >= m_next_look){
        look_at_save(false);
        m_next_look = now + LOOK_AT_SAVE_EVERY;
    }
    measure();
    pace();
}


std::vector<uint8_t> DsEmulator::save_state(){
    const size_t bytes = m_api.serialize_size();
    if (bytes == 0){
        return {};
    }
    std::vector<uint8_t> state(bytes);
    if (!m_api.serialize(state.data(), state.size())){
        m_logger.log(m_core_name + " cannot save the state of the DS now.", COLOR_RED);
        return {};
    }

    //  DeSmuME gives 12 MB of which the end is empty.
    while (!state.empty() && state.back() == 0){
        state.pop_back();
    }
    const std::string head =
        std::string(STATE_MARK) + "\n" + m_core_name + "\n" + m_game_code + "\n" + std::to_string(bytes) + "\n";
    std::vector<uint8_t> ret;
    ret.reserve(head.size() + state.size());
    ret.insert(ret.end(), head.begin(), head.end());
    ret.insert(ret.end(), state.begin(), state.end());
    return ret;
}
bool DsEmulator::load_state(const std::vector<uint8_t>& state){
    size_t at = 0;
    auto line = [&]{
        const auto from = state.begin() + (ptrdiff_t)at;
        const auto to = std::find(from, state.begin() + (ptrdiff_t)std::min(state.size(), at + 200), (uint8_t)'\n');
        at = std::min(state.size(), (size_t)(to - state.begin()) + 1);
        return std::string(from, to);
    };
    const bool ours = line() == STATE_MARK && line() == m_core_name && line() == m_game_code;
    const std::string size = line();
    size_t bytes = 0;
    for (char digit : size){
        if (digit < '0' || digit > '9' || bytes > MOST_ROM_BYTES){
            bytes = 0;
            break;
        }
        bytes = bytes * 10 + (size_t)(digit - '0');
    }
    if (!ours || bytes < state.size() - at || bytes > MOST_ROM_BYTES){
        m_logger.log("This state is of another core or another game: not loaded.", COLOR_RED);
        return false;
    }

    std::vector<uint8_t> raw(bytes);
    std::copy(state.begin() + (ptrdiff_t)at, state.end(), raw.begin());
    const bool good = m_api.unserialize(raw.data(), raw.size());
    find_ram();
    if (!good){
        m_logger.log(m_core_name + " cannot load this state.", COLOR_RED);
    }
    return good;
}


void DsEmulator::reset(){
    m_api.reset();
    if (m_writes_save_late){
        //  The first time it wrote what the game saved last, but started the DS
        //  with the save from before that.
        m_api.reset();
    }
    find_ram();
    look_at_save(true);
}



}
}
}
