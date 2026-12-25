/*  AIPlaysAll: the boxes of Scarlet/Violet and Legends: Z-A, read from a modded Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  ONLY FOR A MODDED SWITCH: custom firmware with sys-botbase 3
 *  (https://github.com/PokemonAutomation/sys-botbase-cpp, a separate project,
 *  GPL-3.0).
 *  Most people have a Switch that is not modded: for them this program is not
 *  needed, and nothing else depends on it. Every other program keeps working
 *  from the picture of the capture card.
 *
 *  What it does: like LiveHeX, it reads the boxes from the running game's
 *  memory and lists every Pokemon in them (species, nickname, level, nature,
 *  IVs, shiny, alpha, Tera type), in the log and in a CSV file. Only memory is
 *  read: nothing is written and nothing is pressed.
 *
 *  Where the numbers come from (facts, no code is taken over):
 *  - The place of box 1, slot 1 for each version of the game: PKHeX-Plugins
 *    (LiveHeX, MIT, https://github.com/architdate/PKHeX-Plugins, and the fork
 *    of pifopi with Legends: Z-A and Scarlet/Violet 4.0.0). For Scarlet/Violet
 *    3.0.x and 4.0.0 the sources give more than one pointer; each is tried
 *    and the one whose Pokemon decrypt is used.
 *  - The title IDs and a second pointer for Scarlet/Violet 4.0.0: SysBot.NET.
 *  - The layout of a Pokemon (PK9/PA9, 0x148 bytes, encrypted and shuffled
 *    like every game since Generation 8): public documentation of the format.
 *
 *  Experimental: checked against Pokemon that the tests encrypt themselves;
 *  not tried on a Switch yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SwitchBoxes_H
#define PokemonAutomation_AIPlaysAll_SwitchBoxes_H

#include <stddef.h>
#include <stdint.h>
#include <memory>
#include <string>
#include <vector>

namespace PokemonAutomation{
    class PanelDescriptor;
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace SwitchBoxes{


enum class Game{
    SCARLET_VIOLET,
    LEGENDS_ZA,
};

const char* game_name(Game game);

//  The title ID ("0100A3D008C5C000") is one of this game.
bool title_fits(Game game, const std::string& title_id);
std::string title_ids_text(Game game);

constexpr size_t BOX_COUNT = 32;
constexpr size_t SLOTS_PER_BOX = 30;

//  A Pokemon: 0x148 bytes, then 0x10 of party stats (with the level).
constexpr size_t STORED_SIZE = 0x148;
constexpr size_t READ_SIZE = 0x158;

//  From one slot to the next in memory: 0x158 in Scarlet/Violet, 0x198 in
//  Legends: Z-A (0x40 more of its own after each Pokemon).
size_t slot_stride(Game game);

//  The pointers to box 1, slot 1 for "version" ("4.0.0"), as sys-botbase's
//  pointerAll takes them (see SysBot::PointerChain): more than one when the
//  sources differ. Empty: the version is not known.
std::vector<std::vector<uint64_t>> box_pointers(Game game, const std::string& version);
std::string known_versions(Game game);


//  All zero: nothing was ever in the slot.
bool is_blank(const std::vector<uint8_t>& data);

//  Decrypts and unshuffles in place (0x148 bytes, and the party stats when
//  there are 0x158). Data that is already decrypted stays as it is. False
//  (with "error") when the checksum does not fit.
bool decrypt(std::vector<uint8_t>& data, std::string& error);
//  The other way (for the tests).
void encrypt(std::vector<uint8_t>& data);


struct Mon{
    bool empty = true;
    uint16_t species_id = 0;    //  as the game keeps it
    uint16_t national = 0;      //  National Pokedex number; 0: not known here
    uint8_t form = 0;
    std::string nickname;       //  UTF-8; the species name when not nicknamed
    bool nicknamed = false;
    bool egg = false;
    bool shiny = false;
    bool alpha = false;         //  Legends: Z-A
    uint8_t gender = 2;         //  0 male, 1 female, 2 none
    uint8_t nature = 0;
    int level = 0;              //  0: not known
    uint32_t ec = 0;
    uint32_t pid = 0;
    uint32_t id32 = 0;
    int ivs[6] = {};            //  HP, Atk, Def, SpA, SpD, Spe
    int tera = -1;              //  Scarlet/Violet: type index, 99 Stellar; -1: none
    uint16_t held_item = 0;
    uint16_t moves[4] = {};
};

//  From decrypted bytes.
Mon read_mon(Game game, const std::vector<uint8_t>& data);

const char* nature_name(uint8_t nature);
const char* type_name(int type);
const char* gender_text(uint8_t gender);
//  The trainer ID as the games since Generation 7 show it (6 digits).
uint32_t shown_tid(uint32_t id32);

std::string ivs_text(const int ivs[6]);
//  One line of the CSV file, and its header.
std::string csv_header();
std::string csv_line(size_t box, size_t slot, const Mon& mon, const std::string& species_name);

//  The checks of everything above that needs no Switch. Empty: all fine;
//  otherwise one line for each check that failed.
std::string run_checks();


std::unique_ptr<PanelDescriptor> make_BoxReader(Game game);

void add_tests_SwitchBoxes(UnitTestDatabase& database);



}
}
}
#endif
