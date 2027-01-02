/*  AIPlaysAll Auto Story of the DS games: the DS emulator inside the program
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A small host for a libretro core of the DS: melonDS, melonDS DS or DeSmuME.
 *  The player gives the file of the core and the file of the game; neither is
 *  part of AIPlaysAll. No BIOS files are needed, the cores have their own.
 *
 *  One game at a time in one program: a core is a library with one DS in it.
 *  Everything happens on the thread that calls frame(), except where it says
 *  "any thread". Qt-free; the picture on the page is DsStory_Screen.h.
 *
 *      DsEmulatorOptions options;
 *      options.core_path = CORE;
 *      options.rom_path = GAME;
 *      options.on_frame = [&]{ scope.throw_if_cancelled(); };
 *      options.feed = SCREEN.feed();
 *      DsEmulator ds(logger, std::move(options));
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DsStory_Emulator_H
#define PokemonAutomation_AIPlaysAll_DsStory_Emulator_H

#include <stddef.h>
#include <stdint.h>
#include <atomic>
#include <chrono>
#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Concurrency/Mutex.h"
#include "AIPlaysAll/AIPlaysAll_PreciseWait.h"
#include "DsStory_Console.h"
#include "DsStory_Libretro.h"

namespace PokemonAutomation{

class Logger;
class UnitTestDatabase;

namespace AIPlaysAll{
namespace DsStory{


//
//  The library
//

//  The functions of a core. From the player's file (load_library()), or
//  pretend ones in the tests.
struct LibretroApi{
    unsigned    (*api_version)() = nullptr;
    void        (*set_environment)(Libretro::EnvironmentCallback) = nullptr;
    void        (*set_video_refresh)(Libretro::VideoCallback) = nullptr;
    void        (*set_audio_sample)(Libretro::AudioSampleCallback) = nullptr;
    void        (*set_audio_sample_batch)(Libretro::AudioBatchCallback) = nullptr;
    void        (*set_input_poll)(Libretro::InputPollCallback) = nullptr;
    void        (*set_input_state)(Libretro::InputStateCallback) = nullptr;
    void        (*init)() = nullptr;
    void        (*deinit)() = nullptr;
    void        (*get_system_info)(Libretro::SystemInfo*) = nullptr;
    void        (*get_system_av_info)(Libretro::SystemAvInfo*) = nullptr;
    bool        (*load_game)(const Libretro::GameInfo*) = nullptr;
    void        (*unload_game)() = nullptr;
    void        (*run)() = nullptr;
    void        (*reset)() = nullptr;
    size_t      (*serialize_size)() = nullptr;
    bool        (*serialize)(void* data, size_t bytes) = nullptr;
    bool        (*unserialize)(const void* data, size_t bytes) = nullptr;
    void*       (*get_memory_data)(unsigned id) = nullptr;
    size_t      (*get_memory_size)(unsigned id) = nullptr;
};

//  Holds the library open.
class LibretroLibrary{
public:
    virtual ~LibretroLibrary() = default;
    LibretroApi api;
};

//  Opens the file (UTF-8). Throws UserSetupError with what the player can do
//  about it: no such file, still packed, not for this computer, not a core.
std::unique_ptr<LibretroLibrary> load_library(Logger& logger, const std::string& path);



//
//  The picture for others
//

//  The newest picture, for the page of the program: any thread. It is made
//  before the emulator and stays after it.
class PictureFeed{
public:
    void put(const std::vector<uint32_t>& picture);
    //  Fills "picture" and "serial" when there is a newer one than "serial"
    //  (0: none seen yet).
    bool newer(uint64_t& serial, std::vector<uint32_t>& picture) const;
    //  Empty: none yet.
    std::vector<uint32_t> latest() const;
    //  Back to "none yet".
    void clear();

private:
    mutable Mutex m_lock;
    uint64_t m_serial = 0;
    std::vector<uint32_t> m_picture;
};



//
//  The save of the cartridge
//

enum class StartSave{
    //  Goes on with the save that there is.
    KEEP,
    //  A cartridge that nobody played yet, for a new game. (The games of
    //  generation 4 refuse to save a new game over somebody else's.) The save
    //  that there was is put away under a name with the date, not deleted.
    BLANK,
};

//  The save as an ordinary .sav (the bytes of the chip), which every emulator
//  and every tool reads.
//
//  Where it is: in a folder of our own, not next to the game. Next to the game
//  is where the player's own emulator keeps theirs, and a story that starts a
//  new game would go right over it. Instead: the first time, a save next to the
//  game (<game>.sav of melonDS and most others, <game>.dsv of DeSmuME) is
//  copied, and the original is only ever read. From then on ours counts, also
//  when the player's is newer: it is the one that the story knows. To start from
//  the player's again, delete ours.
//
//  Nothing gets lost:
//   -  as it was at each start it is kept as .sav.bak, the two before that as
//      .bak2 and .bak3;
//   -  it is written to a file beside it that then takes its place, so a crash
//      halfway leaves the old one;
//   -  a chip that was wiped is never written over a save.
//
//  Two of the cores (melonDS and DeSmuME) write a file of their own while the
//  game saves. They get the folder "core" in ours for that, filled anew at
//  every start.
class CartridgeSave{
public:
    //  "folder" empty: "AIPlaysAll" next to the game.
    CartridgeSave(Logger& logger, const std::string& rom_path, const std::string& folder, StartSave start);

    //  The .sav.
    const std::string& file() const{ return m_file; }
    //  For the core. Without a slash at the end.
    const std::string& core_folder() const{ return m_core_folder; }
    //  The save as it is on the disk. Empty: a new cartridge.
    const std::vector<uint8_t>& on_disk() const{ return m_disk; }

    //  The core took the game. Only now a save makes room for a new cartridge.
    void game_started();

    //  Puts the save in the core's folder as <name>.sav, where the core finds
    //  it, and nothing else.
    void give_to_core(const std::string& name);
    //  What the core wrote there. Empty: nothing (yet).
    std::vector<uint8_t> written_by_core() const;
    //  Removes what is there. Ours has it all.
    void remove_core_files();

    //  From here on this counts as what is on the disk already.
    void set_seen(std::vector<uint8_t> now){ m_seen = std::move(now); }
    //  The save as it is now. Writes it if it is new and stood still since the
    //  look before (a game writes a save over many pictures), or at once with
    //  "at_once". False: it could not be written.
    bool look(std::vector<uint8_t> now, bool at_once);

    //  Without what DeSmuME puts behind it in its .dsv.
    static std::vector<uint8_t> without_footer(std::vector<uint8_t> file);

private:
    void keep_backups();
    bool write(const std::string& path, const std::vector<uint8_t>& bytes);

    Logger& m_logger;
    const StartSave m_start;
    std::string m_file;
    std::string m_core_folder;
    std::string m_core_sav;
    std::string m_core_dsv;
    std::vector<uint8_t> m_disk;        //  what is in m_file
    std::vector<uint8_t> m_seen;        //  what the last look saw and is dealt with
    std::vector<uint8_t> m_waiting;     //  seen once
    int m_waited = 0;
    bool m_failing = false;
};



//
//  The emulator
//

struct DsEmulatorOptions{
    //  The file of the core, or its functions (for the tests; "core_path" is
    //  not used then). All paths are UTF-8.
    std::string core_path;
    std::optional<LibretroApi> api;
    std::string rom_path;

    //  Where the save goes: see CartridgeSave.
    std::string save_folder;
    StartSave start_save = StartSave::KEEP;

    //  Where the core looks for BIOS files. Empty: an empty folder in the save
    //  folder, so that it uses its own, the same for everybody.
    std::string system_folder;

    //  1: as fast as a DS. 2: twice that. 0: as fast as this computer can.
    double speed = 1;

    //  Translates the program of the game to that of this computer. Much
    //  faster; off only to find out if a fault is the core's.
    bool jit = true;

    //  At the start of every frame(). Throws to stop the program.
    std::function<void()> on_frame;
    //  Sound: pairs of left and right, audio_rate() pairs a second. On the
    //  thread of frame(). Without it the sound is dropped.
    std::function<void(const int16_t* samples, size_t pairs)> on_audio;
    //  Gets the picture, at most sixty times a second. None: one of its own.
    std::shared_ptr<PictureFeed> feed;
};


class DsEmulator final : public DsConsole{
public:
    //  Of a DS: 33.513982 MHz / (355 x 263 x 6 cycles).
    static constexpr double FRAMES_PER_SECOND = 59.8261;

    //  Loads the core and the game and starts it. Throws UserSetupError, with
    //  a text for the player.
    DsEmulator(Logger& logger, DsEmulatorOptions options);
    //  Writes the save and lets go of the game and the core.
    ~DsEmulator();
    DsEmulator(const DsEmulator&) = delete;
    DsEmulator& operator=(const DsEmulator&) = delete;

public:
    //  Throws what options.on_frame throws, or UserSetupError when the core
    //  gave up.
    virtual void frame(uint16_t buttons = BUTTON_NONE, std::optional<Touch> touch = std::nullopt) override;

    //  Counts on over reset() and load_state().
    virtual uint64_t frames() const override{ return m_frames; }

    //  One of the cores has it somewhere else after reset(): ask again then.
    virtual const uint8_t* ram() const override{ return m_ram; }

    virtual std::vector<uint32_t> picture() const override{ return m_picture; }

    //  With the save of the cartridge as it was. Only for the same core (and
    //  the same version of it).
    virtual std::vector<uint8_t> save_state() override;
    virtual bool load_state(const std::vector<uint8_t>& state) override;

    //  The save of the cartridge stays.
    virtual void reset() override;

public:
    //  The last picture without a copy, until the next frame().
    const std::vector<uint32_t>& last_picture() const{ return m_picture; }

    //  Any thread: a copy of a picture that is at most 1/60 of a second old.
    std::vector<uint32_t> latest_picture() const{ return m_feed->latest(); }
    //  Any thread: see options.speed.
    void set_speed(double speed){ m_speed.store(speed, std::memory_order_relaxed); }
    //  Any thread: pictures a second, over the last second or so. 0: not yet.
    double pictures_per_second() const{ return m_measured.load(std::memory_order_relaxed); }

    //  Writes the save of the cartridge now, instead of when it stood still.
    //  (melonDS itself gives it away only some 3 seconds after the game wrote.)
    void write_save();
    //  The .sav.
    const std::string& save_file() const{ return m_save->file(); }

    //  "melonDS 0.9.3"
    const std::string& core_name() const{ return m_core_name; }
    //  The four letters of the cartridge: "CPUE".
    const std::string& game_code() const{ return m_game_code; }
    double audio_rate() const{ return m_audio_rate; }


private:
    //  Where the two screens are in the picture of the core.
    struct Layout{
        unsigned width = (unsigned)WIDTH;
        unsigned height = (unsigned)HEIGHT;
        unsigned scale = 1;
        unsigned top_x = 0;
        unsigned bottom_x = 0;
        unsigned bottom_y = (unsigned)HEIGHT / 2;
    };
    static bool find_layout(unsigned width, unsigned height, Layout& layout);

    [[noreturn]] void fail(const std::string& message);
    void check_game();
    void start();
    void close() noexcept;

    void find_ram();
    void put_save_in_core();
    std::vector<uint8_t> save_of_core() const;
    void look_at_save(bool at_once);
    void pace();
    void measure();

    //  The functions that the core calls. They are plain functions of C, so
    //  they find the emulator through s_current.
    struct Callbacks;
    bool environment(unsigned command, void* data);
    void choose_option(const char* key, const std::vector<std::string>& values, const char* preset);
    template <typename Definition>
    void choose_options(const Definition* definitions);
    void choose_options(const Libretro::Variable* variables);
    void said(const char* text);
    void got_picture(const void* data, unsigned width, unsigned height, size_t pitch);
    int16_t input_state(unsigned device, unsigned index, unsigned id) const;

private:
    static std::atomic<DsEmulator*> s_current;

    Logger& m_logger;
    DsEmulatorOptions m_options;
    std::unique_ptr<LibretroLibrary> m_library;
    LibretroApi m_api;
    std::unique_ptr<CartridgeSave> m_save;
    std::shared_ptr<PictureFeed> m_feed;

    std::string m_core_name;
    //  melonDS: what the game saved is written some seconds later, and forgotten
    //  when the game is closed before that, unless it is reset first.
    bool m_writes_save_late = false;
    //  melonDS DS: the save is in its memory, not in a file.
    bool m_save_in_memory = false;
    std::string m_game_code;
    std::string m_system_folder;        //  as the core gets them
    std::string m_save_folder;
    //  The cores go on looking at it while they run.
    std::vector<uint8_t> m_rom;
    double m_audio_rate = 0;

    bool m_initialized = false;
    bool m_loaded = false;
    bool m_gave_up = false;             //  the core asked to be closed
    std::exception_ptr m_thrown;        //  by us, while the core called us
    std::string m_last_message;         //  what the core last told the player
    std::atomic<uint32_t> m_logged{0};

    //  Key and value.
    std::map<std::string, std::string> m_core_options;

    uint64_t m_frames = 0;
    const uint8_t* m_ram = nullptr;
    //  The first bytes of the game, to see that the memory is the right one.
    std::vector<uint8_t> m_header;
    bool m_ram_checked = false;
    uint32_t m_joypad = 0;
    std::optional<Touch> m_touch;

    Libretro::PixelFormat m_format = Libretro::PixelFormat::XRGB1555;
    Layout m_layout;
    std::string m_strange_picture;      //  the size of one that we have no use for
    std::vector<uint32_t> m_picture;

    std::atomic<double> m_speed;
    std::atomic<double> m_measured{0};
    using Clock = std::chrono::steady_clock;
    Mutex m_wait_lock;
    PreciseWait m_wait;
    Clock::time_point m_next_frame;
    Clock::time_point m_next_put;
    Clock::time_point m_next_look;
    Clock::time_point m_measured_at;
    uint64_t m_measured_frames = 0;
};


void add_tests_DsStoryEmulator(UnitTestDatabase& database);


}
}
}
#endif
