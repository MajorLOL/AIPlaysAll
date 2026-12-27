/*  AIPlaysAll Legends: Arceus Seed Finder (by hand, or read from a modded Switch)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The search is a port of Pokemon Automation's PLA-SeedFinder
 *  (https://github.com/PokemonAutomation/Experimental, PLA-SeedFinder,
 *  2022, by Mysticial), BSD 3-Clause License:
 *
 *      Copyright (c) 2022, Pokemon Automation
 *      All rights reserved.
 *
 *      Redistribution and use in source and binary forms, with or without
 *      modification, are permitted provided that the following conditions
 *      are met:
 *      1. Redistributions of source code must retain the above copyright
 *         notice, this list of conditions and the following disclaimer.
 *      2. Redistributions in binary form must reproduce the above copyright
 *         notice, this list of conditions and the following disclaimer in
 *         the documentation and/or other materials provided with the
 *         distribution.
 *      3. Neither the name of the copyright holder nor the names of its
 *         contributors may be used to endorse or promote products derived
 *         from this software without specific prior written permission.
 *      THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 *      "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 *      LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 *      A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 *      HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 *      SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 *      LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 *      DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 *      THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 *      (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 *      OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 *  A wild Pokemon of Legends: Arceus is made from one 64-bit seed with
 *  Xoroshiro128+ (the second word 0x82A2B175229D6A5B): the EC, a made-up
 *  trainer ID, the PID (once for each shiny roll, the last one stays), then
 *  0 to 5 IVs set to 31 and the other IVs. The first number is the EC, so
 *  the lower 32 bits of the seed follow from the EC and only the upper 32
 *  bits are searched: 2^32 seeds, each with up to 32 rolls for the PID.
 *  Every seed that gives the PID is then checked against the IVs.
 *
 *  A shiny (AIPlaysAll's addition): the game changes the upper 16 bits of its
 *  PID. The lower 16 bits, and that the last roll was a shiny one, still leave
 *  only a few hundred seeds; the IVs then tell which one it is.
 *
 *  The Pokemon can be typed in, or read from a box of a modded Switch with
 *  sys-botbase (TCP, port 6000 by default). The place of box 1 slot 1 is
 *  the pointer that PKHeX-Plugins (LiveHeX, MIT) uses for each version of
 *  the game; the Pokemon in a box is stored as 0x168 encrypted bytes
 *  (PA8). Only the protocol and those numbers are used here, no code.
 *
 *  Experimental: the search is checked against Pokemon made by the same
 *  generator in the unit tests; reading from a Switch is not tried on one
 *  yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_LASeedFinder_H
#define PokemonAutomation_AIPlaysAll_LASeedFinder_H

#include <stddef.h>
#include <stdint.h>
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace PokemonAutomation{
    class PanelDescriptor;
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace LegendsArceus{


//  The second word of the generator of each Pokemon.
constexpr uint64_t XOROSHIRO_S1 = 0x82A2B175229D6A5B;

//  The IVs in the order the game makes them: HP, Attack, Defense,
//  Sp. Atk, Sp. Def, Speed. -1: not known (not checked).
struct Stats{
    uint32_t ec = 0;
    uint32_t pid = 0;
    int ivs[6] = {-1, -1, -1, -1, -1, -1};

    //  For the search: this Pokemon is shiny. The game then writes a new upper
    //  half in its PID, so that it is a shiny for its real trainer. Only the
    //  lower half of the PID is looked at, and that the made-up trainer ID
    //  made it a shiny.
    bool shiny = false;
    //  Of generate(): the made-up trainer ID.
    uint32_t made_up_id = 0;
};

//  Whether a PID is shiny for a trainer ID (TID and SID).
bool is_shiny(uint32_t pid, uint32_t id32);

//  What the seed makes, with "rolls" PIDs (the last one stays) and
//  "guaranteed_ivs" IVs of 31.
Stats generate(uint64_t seed, size_t rolls, int guaranteed_ivs);

struct SeedMatch{
    uint64_t seed = 0;
    uint8_t rolls = 0;
    uint8_t guaranteed_ivs = 0;
};

//  All seeds that make this EC and PID within 1 to "max_rolls" rolls
//  (at most 32) and whose IVs fit "wanted.ivs" with 0 to 5 IVs of 31.
//  "threads" 0: as many as the computer has. "progress" (may be empty) is
//  called now and then with the part done (0 to 1), from one of the
//  threads; "stop" (may be null) ends the search early when it turns true.
std::vector<SeedMatch> find_seeds(
    const Stats& wanted, uint8_t max_rolls, size_t threads,
    const std::function<void(double)>& progress,
    const std::atomic<bool>* stop
);

//  Only the upper 32 bits from "first_upper", "count" of them (for the
//  tests: the whole search takes a while).
std::vector<SeedMatch> find_seeds_in(
    const Stats& wanted, uint8_t max_rolls,
    uint64_t first_upper, uint64_t count, size_t threads,
    const std::function<void(double)>& progress,
    const std::atomic<bool>* stop
);


//  ---- A Pokemon in a box (PA8, 0x168 bytes)

constexpr size_t PA8_STORED_SIZE = 0x168;

//  Decrypts and unshuffles in place. False (with "error") when the size is
//  wrong or the checksum does not fit: then it is no Pokemon of this game.
bool decrypt_pa8(std::vector<uint8_t>& data, std::string& error);
//  The other way (for the tests).
void encrypt_pa8(std::vector<uint8_t>& data);

struct BoxPokemon{
    bool empty = true;
    uint16_t species = 0;       //  National Pokedex number
    uint32_t ec = 0;
    uint32_t pid = 0;
    uint32_t id32 = 0;          //  the trainer's TID and SID
    int ivs[6] = {};            //  HP, Atk, Def, SpA, SpD, Spe
    bool shiny = false;
    bool alpha = false;
};
//  From decrypted bytes.
BoxPokemon read_pa8(const std::vector<uint8_t>& decrypted);


//  Its numbers for the search.
Stats stats_of(const BoxPokemon& pokemon);
//  "EC 0123ABCD, PID 0123ABCD, IVs HP 31 Atk ...", with "shiny".
std::string stats_text(const Stats& stats);


//  ---- The last find of a hunt
//  A hunt that can read the memory of the Switch (the Burmy Hunter) keeps
//  what it found in a file in the settings folder, and the Seed Finder can
//  start from it.

struct LastFind{
    std::string name;           //  "Burmy"
    Stats stats;
};
std::string last_find_file();
//  False with "error" when it did not work.
bool save_last_find(const std::string& path, const LastFind& find, std::string& error);
bool load_last_find(const std::string& path, LastFind& find, std::string& error);


//  ---- sys-botbase

//  The game's title ID.
const char* const TITLE_ID = "01001F5010DFA000";

//  The jump from the start of the game's code to the pointer of the boxes,
//  for the version of the game ("1.1.1"); 0 when it is not known.
uint64_t box_pointer_for_version(const std::string& version);

//  "192.168.1.90:6000" or "192.168.1.90" (port 6000).
bool split_address(const std::string& text, std::string& host, uint16_t& port);

//  The bytes of a hex reply of sys-botbase ("0A1B..."); false if it is not
//  hex or has an odd length.
bool parse_hex_reply(const std::string& line, std::vector<uint8_t>& bytes);


std::unique_ptr<PanelDescriptor> make_SeedFinder();

void add_tests_LASeedFinder(UnitTestDatabase& database);



}
}
}
#endif
