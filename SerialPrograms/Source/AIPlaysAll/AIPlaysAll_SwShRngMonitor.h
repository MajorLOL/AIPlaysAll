/*  AIPlaysAll: the RNG of Sword/Shield, watched on a modded Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  ONLY FOR A MODDED SWITCH: custom firmware with sys-botbase 3
 *  (https://github.com/PokemonAutomation/sys-botbase-cpp, a separate project,
 *  GPL-3.0).
 *  Most people have a Switch that is not modded: for them this program is not
 *  needed. Pokemon Automation's own Seed Finder finds the RNG of Sword/Shield
 *  without a mod, from Orbeetle's animations on the capture card.
 *
 *  What it does: it reads the state of the game's main RNG (Xoroshiro128+,
 *  the one the overworld encounters use) from memory a few times a second,
 *  and logs how many advances went by since the start and in the last moment
 *  (what an action such as closing the menu takes). With a target it says how
 *  far there is to go and stops when the target is reached or passed. Only
 *  memory is read: nothing is written and no button is pressed. It does not
 *  predict the encounters themselves: that is what owoow does (LegoFigure11,
 *  GPL-3.0, https://github.com/LegoFigure11/owoow). Not at the same moment:
 *  sys-botbase 3 talks to one program at a time.
 *
 *  Where the numbers come from (facts, no code is taken over): the place of
 *  the RNG state in the heap (0x4C2AAC18, 16 bytes) and the title IDs are the
 *  ones owoow reads; the place of the trainer data next to it matches
 *  SysBot.NET. They are for version 1.3.2, the last version of the game.
 *
 *  Experimental: checked with states that the tests make themselves; not
 *  tried on a Switch yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SwShRngMonitor_H
#define PokemonAutomation_AIPlaysAll_SwShRngMonitor_H

#include <stddef.h>
#include <stdint.h>
#include <memory>
#include <string>
#include <vector>

namespace PokemonAutomation{
    class PanelDescriptor;
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace SwShRng{


constexpr uint64_t MAIN_RNG_OFFSET = 0x4C2AAC18;     //  "peek": from the heap
constexpr size_t MAIN_RNG_SIZE = 16;
const char* const SWORD_ID = "0100ABF008968000";
const char* const SHIELD_ID = "01008DB008C2C000";
const char* const KNOWN_VERSION = "1.3.2";

bool title_fits(const std::string& title_id);

struct State{
    uint64_t s0 = 0;
    uint64_t s1 = 0;
    bool operator==(const State& x) const{ return s0 == x.s0 && s1 == x.s1; }
    bool operator!=(const State& x) const{ return !(*this == x); }
};

//  16 bytes, little endian: s0, then s1. False when there are not 16.
bool state_from_bytes(const std::vector<uint8_t>& bytes, State& state);
//  "0123456789ABCDEF 0123456789ABCDEF", as RNG tools take a seed.
std::string state_text(const State& state);

//  How many advances take "from" to "to": at most "max_advances". False when
//  "to" is further than that (or not on the way at all: the game was
//  restarted).
bool advances_between(const State& from, const State& to, uint64_t max_advances, uint64_t& advances);

//  The state "advances" steps after "state" (for the tests).
State advance(const State& state, uint64_t advances);

//  The checks of everything above. Empty: all fine; otherwise one line for
//  each check that failed.
std::string run_checks();


std::unique_ptr<PanelDescriptor> make_RngMonitor();

void add_tests_SwShRngMonitor(UnitTestDatabase& database);



}
}
}
#endif
