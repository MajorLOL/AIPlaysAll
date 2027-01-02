/*  AIPlaysAll: mGBA's cores for the Game Boy, Game Boy Color and Game Boy
 *  Advance, built into the program
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A thin C++ wrapper over libmgba (mGBA 0.11, Mozilla Public License 2.0,
 *  https://mgba.io/, source fetched by SerialPrograms/cmake/Mgba.cmake). This
 *  is the only file that includes mGBA's headers. Only the two cores are built
 *  (no scripting, no debugger). The game itself says which of them it needs.
 *
 *  Not thread-safe: one thread at a time (AIPlaysAll_MgbaBuiltIn holds a lock
 *  around every call). Qt-free.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_MgbaCore_H
#define PokemonAutomation_AIPlaysAll_MgbaCore_H

#include <stdint.h>
#include <memory>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{


class MgbaCore{
public:
    //  The picture of the Game Boy Advance, and of the Game Boy (Color).
    static constexpr size_t GBA_WIDTH = 240;
    static constexpr size_t GBA_HEIGHT = 160;
    static constexpr size_t GB_WIDTH = 160;
    static constexpr size_t GB_HEIGHT = 144;

    //  GBA frame rate: 16.78 MHz / 280,896 cycles per frame. The Game Boy's is
    //  the same: 4.19 MHz / 70,224.
    static constexpr double FRAMES_PER_SECOND = 59.7275;

public:
    MgbaCore();
    ~MgbaCore();
    MgbaCore(const MgbaCore&) = delete;
    MgbaCore& operator=(const MgbaCore&) = delete;

    //  The version of libmgba this program was built with ("0.10.5").
    static std::string library_version();

    //  Where the save of this game goes when nothing else is said: next to the
    //  game with the extension .sav, as mGBA does.
    static std::string default_save_path(const std::string& rom_path){
        const size_t dot = rom_path.find_last_of('.');
        const size_t slash = rom_path.find_last_of("/\\");
        return dot != std::string::npos && (slash == std::string::npos || dot > slash)
            ? rom_path.substr(0, dot) + ".sav"
            : rom_path + ".sav";
    }

    //  Loads the game in "rom_path" (UTF-8), of any of the three (by what is in
    //  the file, not by its extension). The cartridge's own save (the
    //  battery save the game writes in its menu) is kept in "save_path"; empty
    //  = default_save_path(). Then resets.
    //  Returns an empty string on success, otherwise what went wrong.
    std::string load_rom_file(const std::string& rom_path, const std::string& save_path);

    //  Loads a game from memory, with a save that only lives in memory. For
    //  the tests (a made-up game, never a real one).
    std::string load_rom_bytes(std::vector<uint8_t> rom);

    bool loaded() const;

    //  The picture of the game that is loaded (without one: the GBA's).
    size_t width() const;
    size_t height() const;

    //  The cartridge's game code without "AGB-", "DMG-" or "CGB-" (FireRed US:
    //  "BPRE", Gold US: "AAUE"); "????" if it has none (Red, Blue and Yellow).
    std::string game_code() const;
    std::string game_title() const;

    //  The number of frames finished since the game was loaded.
    uint64_t frame() const;
    //  Counts on from "frame" instead: for a game that takes the place of
    //  another one, whose clients go by the frame number.
    void count_from(uint64_t frame);

    //  GBA KEYINPUT bits, pressed = 1: A=1, B=2, Select=4, Start=8, Right=16,
    //  Left=32, Up=64, Down=128, R=256, L=512. (The Game Boy has the first
    //  eight; R and L do nothing there.)
    void set_keys(uint16_t mask);
    uint16_t keys() const;

    //  Runs one frame.
    void run_frame();
    //  Draws the picture of one frame only, and not of the "frames" after it:
    //  for a game that runs much faster than it is looked at. The game itself
    //  notices nothing. 0: every frame, as at the start.
    void skip_pictures(int frames);

    //  The last finished frame, width() x height(), 0xAARRGGBB (alpha 0xff), row
    //  by row.
    void copy_frame(uint32_t* pixels) const;

    //  Reads "bytes" bytes of the console's memory map from "address" without
    //  side effects (no I/O register reads that change anything). Of a Game Boy
    //  game also of one bank (MgbaLink::banked_address()); the cartridge's
    //  save RAM is 0xff while the game has it switched off.
    std::vector<uint8_t> read(uint32_t address, size_t bytes) const;
    //  The same of a Game Boy Color, whose memory from 0xD000 has seven banks:
    //  this one, whichever the game has switched to at this moment.
    std::vector<uint8_t> read_bank(uint32_t address, size_t bytes, int bank) const;

    //  Save states (everything, including the cartridge save), as mGBA's
    //  own (flag 31). Empty string on success.
    std::string save_state(const std::string& file);
    std::string load_state(const std::string& file);
    //  The same in memory, without the cartridge's save: for a program that goes
    //  back to one moment again and again. Empty, or false: it cannot be done.
    std::vector<uint8_t> save_state_bytes();
    bool load_state_bytes(const std::vector<uint8_t>& state);

    //  The cartridge's save as it is now (what is, or will be, in the file).
    //  Empty: none (yet).
    std::vector<uint8_t> save_data() const;

    void reset();

private:
    struct Data;
    std::unique_ptr<Data> m_data;
};


}
}
#endif
