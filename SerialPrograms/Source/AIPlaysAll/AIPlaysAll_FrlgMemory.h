/*  AIPlaysAll: what FireRed and LeafGreen keep in memory (mGBA only)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  On mGBA the program can read the game's RAM ("READ" of bridge.lua 0.2,
 *  mGBA/PROTOCOL.md) instead of guessing it from the picture: the team, the
 *  Pokemon of a battle (shiny or not, without waiting for the sparkle), the
 *  badges, the Pokedex and the money. Only reads; nothing is written.
 *
 *  The layout is the game's own (Gen 3), written here from public
 *  descriptions: Bulbapedia's "Pokemon data structure (Generation III)" and
 *  "Save data structure (Generation III)", and the struct offsets of the
 *  pret/pokefirered disassembly. No code of PKHeX (GPLv3) is used.
 *
 *  Where things are in RAM differs per version. The party is looked for at
 *  the addresses known for FireRed and LeafGreen and only used when its
 *  first Pokemon's checksum is right; the save blocks are found through
 *  their pointers and only used when they look like FireRed/LeafGreen's.
 *  Tested on made-up memory only (unit tests); not yet on a real mGBA.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_FrlgMemory_H
#define PokemonAutomation_AIPlaysAll_FrlgMemory_H

#include <stdint.h>
#include <array>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace PokemonAutomation{
class UnitTestDatabase;
namespace AIPlaysAll{
namespace FrlgMemory{


//  A Pokemon of the party (100 bytes in memory).
constexpr size_t PARTY_MON_BYTES = 100;
constexpr size_t PARTY_SIZE = 6;
constexpr size_t PARTY_BYTES = PARTY_MON_BYTES * PARTY_SIZE;

struct PartyMon{
    uint32_t pid = 0;
    uint32_t ot_id = 0;             //  Low 16 bits: trainer ID; high: secret ID.
    std::string nickname;           //  As the game shows it (Western letters).
    uint16_t species = 0;           //  The game's own number (not the Pokedex).
    uint16_t national = 0;          //  National Pokedex number; 0 if unknown.
    uint16_t item = 0;
    std::array<uint16_t, 4> moves{};
    uint32_t ivs_egg_ability = 0;   //  IVs 5 bits each, bit 30 egg, bit 31 ability.
    uint32_t status = 0;
    uint8_t level = 0;
    uint16_t hp = 0;
    uint16_t max_hp = 0;

    bool is_egg() const{
        return (ivs_egg_ability >> 30) & 1;
    }
    //  Gen 3: (TID xor SID xor PID high xor PID low) < 8.
    bool is_shiny() const;
};

//  The game's species number to the National Pokedex (1-251 are the same;
//  Hoenn's are in another order). 0 for no Pokemon, the egg, or the unused
//  numbers 252-276.
uint16_t national_dex(uint16_t species);

//  Text of the game in the Western character set; 0xFF ends it. A letter
//  this does not know becomes '?'.
std::string decode_text(const uint8_t* data, size_t bytes);

//  One party slot of 100 bytes. Nothing if the slot is empty or its checksum
//  is wrong (then it is not a Pokemon, or the address is wrong).
std::optional<PartyMon> decode_party_mon(const uint8_t* data);

//  The Pokemon of a party of 600 bytes, up to the first empty slot.
std::vector<PartyMon> decode_party(const std::vector<uint8_t>& bytes);


//  What the save blocks say about the game so far.
struct Progress{
    uint8_t badges = 0;             //  Bit 0: Boulder Badge ... bit 7: Earth Badge.
    uint16_t owned = 0;             //  Pokedex: caught.
    uint16_t seen = 0;
    uint32_t money = 0;
    bool national_dex = false;
};

//  Offsets inside the save blocks (pret/pokefirered include/global.h).
constexpr uint32_t SB2_POKEDEX_NATIONAL_MAGIC = 0x018 + 0x03;   //  0xB9 when unlocked.
constexpr uint32_t SB2_POKEDEX_OWNED = 0x018 + 0x10;
constexpr uint32_t SB2_POKEDEX_SEEN = 0x018 + 0x44;
constexpr uint32_t SB2_DEX_FLAG_BYTES = 52;
constexpr uint32_t SB2_GAME_FLAG = 0x0AC;                       //  1 in FireRed/LeafGreen.
constexpr uint32_t SB2_ENCRYPTION_KEY = 0xF20;
constexpr uint32_t SB1_MONEY = 0x290;
constexpr uint32_t SB1_FLAGS = 0xEE0;
constexpr uint32_t BADGE_FLAG_BYTE = 0x820 / 8;                 //  FLAG_BADGE01_GET .. 08.

//  "sb2_head": the first 0xB0 bytes of SaveBlock2; "key": its encryption
//  key; "money": SaveBlock1's money as stored; "badge_byte": the byte of
//  the badge flags. Nothing if SaveBlock2 does not look like FRLG's.
std::optional<Progress> decode_progress(
    const std::vector<uint8_t>& sb2_head,
    uint32_t key,
    uint32_t money,
    uint8_t badge_byte
);


//  Reads "bytes" bytes of GBA memory from "address"; throws if it cannot.
using ReadMemory = std::function<std::vector<uint8_t>(uint32_t address, size_t bytes)>;

//  The party addresses known for FireRed and LeafGreen.
const std::vector<uint32_t>& party_address_candidates();
//  Where the pointer to SaveBlock1 is (IWRAM), per language of the game. The
//  pointer to SaveBlock2 comes right after it.
constexpr uint32_t SAVE_BLOCK_POINTERS_ENGLISH = 0x03005008;
constexpr uint32_t SAVE_BLOCK_POINTERS_EUROPEAN = 0x03004F58;   //  French, German, Italian, Spanish.
constexpr uint32_t SAVE_BLOCK_POINTERS_JAPANESE = 0x03005048;

//  Everything the program reads of a game at one time.
struct Snapshot{
    std::optional<uint32_t> party_address; //  Not found: the team is empty or the version unknown.
    std::vector<PartyMon> team;
    std::vector<PartyMon> opponents;        //  The party before the player's (a battle's).
    std::optional<Progress> progress;
};

//  Finds the party (trying "known_party" first, when given) and reads
//  everything. Throws what "read" throws.
Snapshot read_snapshot(const ReadMemory& read, std::optional<uint32_t> known_party = std::nullopt);

//  National Pokedex number -> a name ("pidgey"). Empty: "Pokemon #n".
using SpeciesNamer = std::function<std::string(uint16_t national)>;
//  The names from the program's resources.
std::string species_slug(uint16_t national);

//  For AI Plays: one sentence per part, the opponents only when "in_battle"
//  (they stay in memory after a battle). Empty if nothing was found.
std::string describe(const Snapshot& snapshot, bool in_battle, const SpeciesNamer& namer = species_slug);


void add_tests_FrlgMemory(UnitTestDatabase& database);


}
}
}
#endif
