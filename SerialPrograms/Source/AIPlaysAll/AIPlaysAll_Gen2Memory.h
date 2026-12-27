/*  AIPlaysAll: what Pokemon Gold, Silver and Crystal keep in memory (mGBA only)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  In mGBA the program can read the memory of the Game Boy Color instead of
 *  guessing from the picture: the team, the Pokemon of a battle (shiny or not,
 *  before it is even on the screen), the egg that waits at the Day Care, where
 *  the player stands, the badges, the Pokedex and the money. Only reads; nothing
 *  is written.
 *
 *  Which game it is comes from the header of the cartridge. Gold and Silver have
 *  one layout, Crystal has another. Only the English games are known here: the
 *  other languages are refused with a message, not guessed at.
 *
 *  Where it comes from (CREDITS.md): the addresses, the layouts and the rules
 *  are facts about the games, taken from the disassemblies pret/pokegold and
 *  pret/pokecrystal (their symbol files, and the constants). No code of them is
 *  used.
 *
 *  The memory from 0xD000 up has seven banks. What is read here is all in bank 1,
 *  and Crystal has another one switched in for a moment now and then. A reader
 *  that can pick the bank (MgbaBuiltIn::Drive::read()) takes bank 1; one that
 *  cannot asks bank_1_is_in() first.
 *
 *  Tested on made-up memory and on a made-up game (unit tests); not with one of
 *  the real games.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Gen2Memory_H
#define PokemonAutomation_AIPlaysAll_Gen2Memory_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace PokemonAutomation{
class UnitTestDatabase;
namespace AIPlaysAll{
namespace Gen2Memory{


//
//  The cartridge
//

enum class Version{
    GOLD,
    SILVER,
    CRYSTAL,
};
const char* version_name(Version version);

//  The header of a Game Boy cartridge from its title up to its checksums.
constexpr uint32_t HEADER_ADDRESS = 0x0134;
constexpr size_t HEADER_BYTES = 0x1C;

struct Cartridge{
    //  Nothing: a game that this file does not know. "problem" says why, for the
    //  user.
    std::optional<Version> version;
    std::string problem;

    std::string title;              //  "POKEMON_GLD", "PM_CRYSTAL"
    std::string code;               //  "AAUE", "BYTE"
    uint8_t revision = 0;           //  1: the second English Crystal.
    uint16_t checksum = 0;          //  Of the whole game: for the log.
};
//  "header": HEADER_BYTES from HEADER_ADDRESS.
Cartridge read_cartridge(const std::vector<uint8_t>& header);


//
//  Where things are
//

//  The names are those of the disassemblies without the "w" in front.
struct Addresses{
    uint16_t party_count;           //  Then the species, 0xFF at the end.
    uint16_t party_mons;            //  6 x 48 bytes
    uint16_t party_nicknames;       //  6 x 11 bytes
    uint16_t battle_mode;           //  0: no battle, 1: wild, 2: a trainer
    uint16_t enemy_mon;             //  32 bytes
    uint16_t battle_mon;            //  32 bytes: the player's
    uint16_t day_care_man;          //  Bits: see DAY_CARE_...
    uint16_t day_care_lady;
    uint16_t breed_mon_1;           //  32 bytes, as in a box
    uint16_t breed_mon_2;
    uint16_t egg_mon;               //  32 bytes: the egg that is to come
    uint16_t game_time_hours;       //  2 bytes, the high one first; then minutes, seconds, frames
    uint16_t player_direction;      //  0: down, 4: up, 8: left, 12: right
    uint16_t map_group;             //  Then the number, y and x.
    uint16_t menu_cursor_y;         //  1 is the first. Then x.
    uint16_t money;                 //  3 bytes, the high one first
    uint16_t johto_badges;          //  Then Kanto's.
    uint16_t pokedex_caught;        //  32 bytes
    uint16_t pokedex_seen;          //  32 bytes
};
const Addresses& addresses(Version version);

constexpr size_t PARTY_SIZE = 6;
constexpr size_t PARTY_MON_BYTES = 48;
constexpr size_t BOX_MON_BYTES = 32;
constexpr size_t BATTLE_MON_BYTES = 32;
constexpr size_t NAME_BYTES = 11;

//  In the list of the party: an egg. (The Pokemon in it is in its own data.)
constexpr uint8_t SPECIES_EGG = 0xFD;
constexpr uint8_t LAST_SPECIES = 251;
constexpr uint8_t DITTO = 132;
constexpr uint8_t EGG_LEVEL = 5;

constexpr uint8_t DAY_CARE_HAS_MON = 1 << 0;            //  The man's and the lady's.
constexpr uint8_t DAY_CARE_COMPATIBLE = 1 << 5;         //  The man's: an egg can come.
constexpr uint8_t DAY_CARE_HAS_EGG = 1 << 6;            //  The man's: it is there.


//
//  Pokemon
//

//  0 to 15 each. Special is of both Special Attack and Special Defense.
struct Dvs{
    uint8_t attack = 0;
    uint8_t defense = 0;
    uint8_t speed = 0;
    uint8_t special = 0;

    //  The lowest bit of each of the four.
    uint8_t hp() const;
    //  Defense, Speed and Special 10, and Attack 2, 3, 6, 7, 10, 11, 14 or 15:
    //  8 of the 65,536.
    bool is_shiny() const;
    bool is_perfect() const;
    bool operator==(const Dvs& other) const = default;
    //  "Attack 10, Defense 10, Speed 10, Special 10"
    std::string words() const;
};
//  The two bytes: Attack and Defense, Speed and Special.
Dvs decode_dvs(uint8_t first, uint8_t second);

enum class Gender : uint8_t{
    MALE,
    FEMALE,
    NONE,
};
//  In these games the gender of a Pokemon follows from its Attack DV: the lowest
//  ones are female, and how many of the sixteen that are depends on the species.
//  (pret/pokecrystal: GetGender in engine/pokemon/mon_stats.asm, the GENDER_...
//  in constants/pokemon_data_constants.asm and data/pokemon/base_stats/; the
//  same in pret/pokegold.)
Gender gender_of(uint8_t species, const Dvs& dvs);

struct PartyMon{
    uint8_t species = 0;            //  Its number in the National Pokedex, also of an egg.
    bool egg = false;
    std::string nickname;
    uint8_t item = 0;
    std::array<uint8_t, 4> moves{};
    Dvs dvs;
    uint8_t level = 0;
    uint8_t status = 0;             //  Bits 0-2: turns asleep; 3 poison, 4 burn, 5 frozen, 6 paralyzed.
    uint16_t hp = 0;
    uint16_t max_hp = 0;
};

struct BattleMon{
    uint8_t species = 0;
    uint8_t item = 0;
    std::array<uint8_t, 4> moves{};
    Dvs dvs;
    uint8_t level = 0;
    uint8_t status = 0;
    uint16_t hp = 0;
    uint16_t max_hp = 0;
};

//  Text of the English games; 0x50 ends it. What this does not know becomes '?'.
std::string decode_text(const uint8_t* data, size_t bytes);

//  A Pokemon in battle, from its 32 bytes. Nothing while the game still makes
//  it: the level and the HP come after the DVs.
std::optional<BattleMon> decode_battle_mon(const std::vector<uint8_t>& data);


//
//  Reading
//

//  Reads so many bytes of the Game Boy's memory from an address; throws if it
//  cannot. (The same as FrlgMemory's.)
using ReadMemory = std::function<std::vector<uint8_t>(uint32_t address, size_t bytes)>;

//  Whether bank 1 is the one that is switched in from 0xD000 (see above).
bool bank_1_is_in(const ReadMemory& read);

//  The party. Nothing if what is there is no party: another game behind the same
//  header, or the game is just changing it. An empty one (before the first
//  Pokemon) is a party.
std::optional<std::vector<PartyMon>> read_party(const ReadMemory& read, const Addresses& where);

//  The play time in frames. It runs only once the save is loaded and the player
//  can walk; at 999:59:59 it stops for good.
uint64_t read_play_time(const ReadMemory& read, const Addresses& where);
constexpr uint64_t MOST_PLAY_TIME = (999ull * 3600 + 59 * 60 + 59) * 60;

struct Place{
    uint8_t map_group = 0;
    uint8_t map_number = 0;
    uint8_t x = 0;
    uint8_t y = 0;
    enum Facing : uint8_t{ DOWN, UP, LEFT, RIGHT } facing = DOWN;
};
Place read_place(const ReadMemory& read, const Addresses& where);

struct Progress{
    uint8_t johto_badges = 0;       //  Bit 0: Zephyr Badge ... bit 7: Rising Badge.
    uint8_t kanto_badges = 0;       //  Bit 0: Boulder Badge ... bit 7: Earth Badge.
    uint16_t caught = 0;
    uint16_t seen = 0;
    uint32_t money = 0;
};

//  All of it, at one moment.
struct Snapshot{
    std::vector<PartyMon> team;
    uint8_t battle_mode = 0;        //  0: no battle, 1: wild, 2: a trainer
    std::optional<BattleMon> own;   //  In a battle: who fights.
    std::optional<BattleMon> enemy;
    Place place;
    Progress progress;
    uint64_t play_time = 0;
};
//  Nothing if the party is not one (see read_party()).
std::optional<Snapshot> read_snapshot(const ReadMemory& read, const Addresses& where);

//  For an AI that plays: the team, the battle, the badges, the Pokedex, the
//  money and the place in a few sentences. "namer": the name of a species by its
//  number; empty: "Pokemon #n".
using SpeciesNamer = std::function<std::string(uint16_t number)>;
//  The names from the program's resources, as they are shown ("Mr. Mime").
std::string species_name(uint16_t number);
std::string describe(const Snapshot& snapshot, const SpeciesNamer& namer = species_name);


void add_tests_Gen2Memory(UnitTestDatabase& database);


}
}
}
#endif
