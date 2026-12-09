/*  AIPlaysAll: the Game Boy Advance core of mGBA, built into the program
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A thin C++ wrapper over libmgba (mGBA 0.10, Mozilla Public License 2.0,
 *  https://mgba.io/, source fetched by SerialPrograms/cmake/Mgba.cmake). This
 *  is the only file that includes mGBA's headers. Only the GBA core is built
 *  (no Game Boy, no scripting, no debugger).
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
    static constexpr size_t WIDTH = 240;
    static constexpr size_t HEIGHT = 160;

    //  GBA frame rate: 16.78 MHz / 280,896 cycles per frame.
    static constexpr double FRAMES_PER_SECOND = 59.7275;

public:
    MgbaCore();
    ~MgbaCore();
    MgbaCore(const MgbaCore&) = delete;
    MgbaCore& operator=(const MgbaCore&) = delete;

    //  The version of libmgba this program was built with ("0.10.5").
    static std::string library_version();

    //  Loads the game in "rom_path" (UTF-8). The cartridge's own save (the
    //  battery save the game writes in its menu) is kept in "save_path"; empty
    //  = next to the game with the extension .sav, as mGBA does. Then resets.
    //  Returns an empty string on success, otherwise what went wrong.
    std::string load_rom_file(const std::string& rom_path, const std::string& save_path);

    //  Loads a game from memory, with a save that only lives in memory. For
    //  the tests (a made-up game, never a real one).
    std::string load_rom_bytes(std::vector<uint8_t> rom);

    bool loaded() const;

    //  The cartridge's game code without "AGB-" (FireRed US: "BPRE"); "????"
    //  if it has none.
    std::string game_code() const;
    std::string game_title() const;

    //  The number of frames finished since the game was loaded.
    uint64_t frame() const;

    //  GBA KEYINPUT bits, pressed = 1: A=1, B=2, Select=4, Start=8, Right=16,
    //  Left=32, Up=64, Down=128, R=256, L=512.
    void set_keys(uint16_t mask);
    uint16_t keys() const;

    //  Runs one frame.
    void run_frame();

    //  The last finished frame, 240 x 160, 0xAARRGGBB (alpha 0xff), row by row.
    void copy_frame(uint32_t* pixels) const;

    //  Reads "bytes" bytes of the GBA's memory map from "address" without
    //  side effects (no I/O register reads that change anything).
    std::vector<uint8_t> read(uint32_t address, size_t bytes) const;

    //  Save states (everything, including the cartridge save), as mGBA's
    //  own (flag 31). Empty string on success.
    std::string save_state(const std::string& file);
    std::string load_state(const std::string& file);

    void reset();

private:
    struct Data;
    std::unique_ptr<Data> m_data;
};


}
}
#endif
