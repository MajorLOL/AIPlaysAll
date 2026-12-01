/*  AIPlaysAll TAS movies (.r08 and .r16m)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The files that console verification of a TAS plays on a real NES or SNES
 *  (runs.tas.bot, the TAStm32 and TASLink replay devices): the inputs of
 *  every frame, as the dump scripts of BizHawk and FCEUX write them. Read
 *  here so that a run can be checked and shown before a replay device plays
 *  it; AIPlaysAll cannot play one yet: that needs the TAStm32 (or TASLink) as
 *  a controller, which is not built (docs/roadmap, section 3).
 *
 *  The layout, as TASLink's own replay script reads it
 *  (scripts/streaming/TASLink.py, micro500/TASLink; no code of it is here):
 *
 *    - .r08: 2 bytes a frame, the NES's port 1, then port 2.
 *    - .r16m: 16 bytes a frame, 8 for port 1, then 8 for port 2: the four
 *      controllers of a multitap on a port, 2 bytes each. A plain
 *      controller is the first 2 bytes of its port.
 *    - A bit that is 1 is a button that is pressed (the replay device
 *      inverts it for the console's lines).
 *
 *  The order of the buttons in a byte is that of the controllers' own shift
 *  registers, first bit read first (the highest): on the NES A, B, Select,
 *  Start, Up, Down, Left, Right; on the SNES (two bytes, the first one
 *  first) B, Y, Select, Start, Up, Down, Left, Right, A, X, L, R and four
 *  that are always 0. The order is the one the consoles read; that the
 *  dump scripts write it this way has not been checked against a file of a
 *  verified run yet.
 *
 *  No Qt and no controller: tested (add_tests_TasMovie()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_TasMovie_H
#define PokemonAutomation_AIPlaysAll_TasMovie_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


enum class TasSystem : uint8_t{
    NES,    //  .r08
    SNES,   //  .r16m
};

//  A movie: for each frame, the buttons of every controller in it, as a
//  bit mask in the order of the header (bit 15 for the SNES's B, bit 7 for
//  the NES's A).
struct TasMovie{
    TasSystem system = TasSystem::NES;
    //  Controllers a frame: 2 on the NES, 8 on the SNES (two multitaps).
    size_t controllers = 0;
    //  frames * controllers masks, frame after frame.
    std::vector<uint16_t> pads;

    size_t frames() const{
        return controllers == 0 ? 0 : pads.size() / controllers;
    }
    uint16_t pad(size_t frame, size_t controller) const{
        return pads[frame * controllers + controller];
    }
};

//  Reads a movie from the bytes of a file. "error" says what is wrong
//  when it returns false: a size that is not whole frames, or no frames.
bool read_tas_movie(TasSystem system, const std::vector<uint8_t>& bytes, TasMovie& movie, std::string& error);

//  The system of a file by its extension (".r08", ".r16m"); false for
//  another one.
bool tas_system_of(const std::string& path, TasSystem& system);

//  The names of the buttons in a mask: "A + Up + Right", "nothing".
std::string tas_buttons(TasSystem system, uint16_t mask);

//  What a movie is: its frames, how long it runs on an NTSC console, and
//  for each controller how many frames press something.
std::string describe_tas_movie(const TasMovie& movie);

void add_tests_TasMovie(UnitTestDatabase& database);



}
}
#endif
