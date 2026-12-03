/*  AIPlaysAll: the boxes of Scarlet/Violet and Legends: Z-A, read from a modded Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The part without a Switch, Qt or the program: the versions and pointers,
 *  decrypting a Pokemon and reading it, and the checks of all that. What is
 *  where and where the numbers come from: see AIPlaysAll_SwitchBoxes.h.
 *
 */

#include <cstring>
#include "AIPlaysAll_SwitchBoxes.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace SwitchBoxes{



//  ---------------------------------------------------------------------
//  The games
//  ---------------------------------------------------------------------

namespace{

const char* const SCARLET_ID = "0100A3D008C5C000";
const char* const VIOLET_ID = "01008F6008C5E000";
const char* const LEGENDS_ZA_ID = "0100F43008C44000";

struct VersionPointers{
    const char* version;
    std::vector<std::vector<uint64_t>> pointers;
};

//  [[[main+A]+B]+C] = {A, B, C, 0}; [[[[main+A]+B]+C]+D] = {A, B, C, D, 0}.
const std::vector<VersionPointers>& sv_versions(){
    static const std::vector<VersionPointers> list{
        {"1.0.1", {{0x42DA8E8, 0x128, 0x9B0, 0}}},
        {"1.1.0", {{0x4384B18, 0x128, 0x9B0, 0}}},
        {"1.2.0", {{0x44A98C8, 0x130, 0x9B0, 0}}},
        {"1.3.0", {{0x44BFBA8, 0x130, 0x9B0, 0}}},
        {"1.3.1", {{0x44BFBA8, 0x130, 0x9B0, 0}}},
        {"1.3.2", {{0x44C1C18, 0x130, 0x9B0, 0}}},
        {"2.0.1", {{0x4622A30, 0x198, 0x30, 0x9D0, 0}}},
        {"2.0.2", {{0x4623A30, 0x198, 0x30, 0x9D0, 0}}},
        //  PKHeX-Plugins and its fork differ here: both are tried.
        {"3.0.0", {{0x47350D8, 0x1C0, 0x30, 0x9D0, 0}, {0x4741FA0, 0x198, 0x30, 0x9D0, 0}}},
        {"3.0.1", {{0x47350D8, 0x1C0, 0x30, 0x9D0, 0}, {0x4741FA0, 0x198, 0x30, 0x9D0, 0}}},
        //  The fork of PKHeX-Plugins, and SysBot.NET's longer way to the same place.
        {"4.0.0", {{0x47350D8, 0x1C0, 0x30, 0x9D0, 0}, {0x47350D8, 0xD8, 0x8, 0xB8, 0x30, 0x9D0, 0}}},
    };
    return list;
}
const std::vector<VersionPointers>& za_versions(){
    static const std::vector<VersionPointers> list{
        {"1.0.1", {{0x5F0B250, 0xB0, 0x978, 0}}},
        {"1.0.2", {{0x5F0C250, 0xB0, 0x978, 0}}},
        {"1.0.3", {{0x5F0E250, 0xB0, 0x978, 0}}},
        {"2.0.0", {{0x6105710, 0xB0, 0x978, 0}}},
        {"2.0.1", {{0x610A710, 0xB0, 0x978, 0}}},
        {"2.0.2", {{0x610A710, 0xB0, 0x978, 0}}},
    };
    return list;
}
const std::vector<VersionPointers>& versions(Game game){
    return game == Game::LEGENDS_ZA ? za_versions() : sv_versions();
}

}


const char* game_name(Game game){
    switch (game){
    case Game::SCARLET_VIOLET:
        return "Scarlet/Violet";
    case Game::LEGENDS_ZA:
        return "Legends: Z-A";
    }
    return "?";
}

bool title_fits(Game game, const std::string& title_id){
    switch (game){
    case Game::SCARLET_VIOLET:
        return title_id == SCARLET_ID || title_id == VIOLET_ID;
    case Game::LEGENDS_ZA:
        return title_id == LEGENDS_ZA_ID;
    }
    return false;
}
std::string title_ids_text(Game game){
    switch (game){
    case Game::SCARLET_VIOLET:
        return std::string(SCARLET_ID) + " or " + VIOLET_ID;
    case Game::LEGENDS_ZA:
        return LEGENDS_ZA_ID;
    }
    return "";
}

size_t slot_stride(Game game){
    return game == Game::LEGENDS_ZA ? 0x198 : 0x158;
}

std::vector<std::vector<uint64_t>> box_pointers(Game game, const std::string& version){
    for (const VersionPointers& item : versions(game)){
        if (version == item.version){
            return item.pointers;
        }
    }
    return {};
}
std::string known_versions(Game game){
    std::string text;
    const std::vector<VersionPointers>& list = versions(game);
    for (size_t c = 0; c < list.size(); c++){
        text += (c == 0 ? "" : (c + 1 == list.size() ? " and " : ", "));
        text += list[c].version;
    }
    return text;
}



//  ---------------------------------------------------------------------
//  Decrypting
//  ---------------------------------------------------------------------

namespace{

constexpr size_t BLOCK = 0x50;

//  For shuffle "sv", block i of the plain data is stored at place
//  ORDER[sv][i] (the same table in every game since Generation 4).
const uint8_t ORDER[24][4] = {
    {0, 1, 2, 3}, {0, 1, 3, 2}, {0, 2, 1, 3}, {0, 3, 1, 2}, {0, 2, 3, 1}, {0, 3, 2, 1},
    {1, 0, 2, 3}, {1, 0, 3, 2}, {2, 0, 1, 3}, {3, 0, 1, 2}, {2, 0, 3, 1}, {3, 0, 2, 1},
    {1, 2, 0, 3}, {1, 3, 0, 2}, {2, 1, 0, 3}, {3, 1, 0, 2}, {2, 3, 0, 1}, {3, 2, 0, 1},
    {1, 2, 3, 0}, {1, 3, 2, 0}, {2, 1, 3, 0}, {3, 1, 2, 0}, {2, 3, 1, 0}, {3, 2, 1, 0},
};

uint16_t get16(const std::vector<uint8_t>& data, size_t at){
    return (uint16_t)(data[at] | (data[at + 1] << 8));
}
uint32_t get32(const std::vector<uint8_t>& data, size_t at){
    return (uint32_t)data[at] | ((uint32_t)data[at + 1] << 8) | ((uint32_t)data[at + 2] << 16) | ((uint32_t)data[at + 3] << 24);
}

//  XOR from "begin" to "end" with the numbers of the LCG, seeded with the EC.
void crypt(std::vector<uint8_t>& data, size_t begin, size_t end, uint32_t seed){
    for (size_t at = begin; at + 1 < end; at += 2){
        seed = 0x41C64E6D * seed + 0x00006073;
        const uint16_t x = (uint16_t)(seed >> 16);
        data[at] ^= (uint8_t)(x & 0xff);
        data[at + 1] ^= (uint8_t)(x >> 8);
    }
}

uint16_t checksum(const std::vector<uint8_t>& data){
    uint16_t sum = 0;
    for (size_t at = 8; at + 1 < STORED_SIZE; at += 2){
        sum = (uint16_t)(sum + get16(data, at));
    }
    return sum;
}

size_t shuffle_of(uint32_t ec){
    return ((ec >> 13) & 31) % 24;
}

//  Two places that are always 0 in a decrypted Pokemon of this format.
bool looks_plain(const std::vector<uint8_t>& data){
    return get16(data, 0x70) == 0 && get16(data, 0x110) == 0 && checksum(data) == get16(data, 6);
}

}


bool is_blank(const std::vector<uint8_t>& data){
    for (uint8_t byte : data){
        if (byte != 0){
            return false;
        }
    }
    return true;
}

bool decrypt(std::vector<uint8_t>& data, std::string& error){
    if (data.size() < STORED_SIZE){
        error = "the Pokemon is " + std::to_string(data.size()) + " bytes, not " + std::to_string(STORED_SIZE);
        return false;
    }
    if (looks_plain(data)){
        return true;
    }
    const uint32_t ec = get32(data, 0);
    crypt(data, 8, STORED_SIZE, ec);
    if (data.size() >= READ_SIZE){
        crypt(data, STORED_SIZE, READ_SIZE, ec);
    }
    const size_t sv = shuffle_of(ec);
    const std::vector<uint8_t> stored(data);
    for (size_t block = 0; block < 4; block++){
        std::memcpy(data.data() + 8 + block * BLOCK, stored.data() + 8 + ORDER[sv][block] * BLOCK, BLOCK);
    }
    if (checksum(data) != get16(data, 6)){
        error = "the checksum does not fit";
        return false;
    }
    return true;
}

void encrypt(std::vector<uint8_t>& data){
    if (data.size() < STORED_SIZE){
        data.resize(STORED_SIZE);
    }
    const uint32_t ec = get32(data, 0);
    const size_t sv = shuffle_of(ec);
    const std::vector<uint8_t> plain(data);
    for (size_t block = 0; block < 4; block++){
        std::memcpy(data.data() + 8 + ORDER[sv][block] * BLOCK, plain.data() + 8 + block * BLOCK, BLOCK);
    }
    crypt(data, 8, STORED_SIZE, ec);
    if (data.size() >= READ_SIZE){
        crypt(data, STORED_SIZE, READ_SIZE, ec);
    }
}



//  ---------------------------------------------------------------------
//  Reading
//  ---------------------------------------------------------------------

namespace{

//  The games of Generation 9 number the species as the National Pokedex up to
//  916; after that their own order, which is not kept here.
constexpr uint16_t FIRST_OWN_SPECIES_ID = 917;

void append_utf8(std::string& out, uint32_t code){
    if (code < 0x80){
        out += (char)code;
    }else if (code < 0x800){
        out += (char)(0xC0 | (code >> 6));
        out += (char)(0x80 | (code & 0x3F));
    }else if (code < 0x10000){
        out += (char)(0xE0 | (code >> 12));
        out += (char)(0x80 | ((code >> 6) & 0x3F));
        out += (char)(0x80 | (code & 0x3F));
    }else{
        out += (char)(0xF0 | (code >> 18));
        out += (char)(0x80 | ((code >> 12) & 0x3F));
        out += (char)(0x80 | ((code >> 6) & 0x3F));
        out += (char)(0x80 | (code & 0x3F));
    }
}

//  UTF-16, at most "chars" of them, up to the first 0.
std::string read_text(const std::vector<uint8_t>& data, size_t at, size_t chars){
    std::string out;
    for (size_t c = 0; c < chars; c++){
        uint32_t unit = get16(data, at + 2 * c);
        if (unit == 0){
            break;
        }
        if (0xD800 <= unit && unit < 0xDC00 && c + 1 < chars){
            const uint32_t low = get16(data, at + 2 * (c + 1));
            if (0xDC00 <= low && low < 0xE000){
                unit = 0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00);
                c++;
            }
        }
        append_utf8(out, unit);
    }
    return out;
}

}


Mon read_mon(Game game, const std::vector<uint8_t>& data){
    Mon mon;
    if (data.size() < STORED_SIZE){
        return mon;
    }
    mon.species_id = get16(data, 0x08);
    mon.empty = mon.species_id == 0;
    if (mon.empty){
        return mon;
    }
    mon.national = mon.species_id < FIRST_OWN_SPECIES_ID ? mon.species_id : 0;
    mon.ec = get32(data, 0x00);
    mon.held_item = get16(data, 0x0A);
    mon.id32 = get32(data, 0x0C);
    mon.pid = get32(data, 0x1C);
    mon.nature = data[0x20];
    mon.gender = (uint8_t)((data[0x22] >> 1) & 3);
    mon.alpha = game == Game::LEGENDS_ZA && data[0x23] != 0;
    mon.form = data[0x24];
    mon.nickname = read_text(data, 0x58, 13);
    for (size_t c = 0; c < 4; c++){
        mon.moves[c] = get16(data, 0x72 + 2 * c);
    }
    //  Kept as HP, Atk, Def, Spe, SpA, SpD; given as HP, Atk, Def, SpA, SpD, Spe.
    const uint32_t iv32 = get32(data, 0x8C);
    mon.ivs[0] = (int)((iv32 >> 0) & 31);
    mon.ivs[1] = (int)((iv32 >> 5) & 31);
    mon.ivs[2] = (int)((iv32 >> 10) & 31);
    mon.ivs[5] = (int)((iv32 >> 15) & 31);
    mon.ivs[3] = (int)((iv32 >> 20) & 31);
    mon.ivs[4] = (int)((iv32 >> 25) & 31);
    mon.egg = ((iv32 >> 30) & 1) != 0;
    mon.nicknamed = ((iv32 >> 31) & 1) != 0;
    if (game == Game::SCARLET_VIOLET){
        const uint8_t original = data[0x94];
        const uint8_t chosen = data[0x95];
        //  0x13: the Tera type was not changed.
        mon.tera = chosen != 0x13 ? chosen : original;
    }
    const uint32_t xor_value = (mon.pid >> 16) ^ (mon.pid & 0xffff) ^ (mon.id32 >> 16) ^ (mon.id32 & 0xffff);
    mon.shiny = xor_value < 16;
    if (data.size() >= READ_SIZE){
        const int level = data[0x148];
        if (1 <= level && level <= 100){
            mon.level = level;
        }
    }
    return mon;
}

const char* nature_name(uint8_t nature){
    static const char* const NAMES[25] = {
        "Hardy", "Lonely", "Brave", "Adamant", "Naughty",
        "Bold", "Docile", "Relaxed", "Impish", "Lax",
        "Timid", "Hasty", "Serious", "Jolly", "Naive",
        "Modest", "Mild", "Quiet", "Bashful", "Rash",
        "Calm", "Gentle", "Sassy", "Careful", "Quirky",
    };
    return nature < 25 ? NAMES[nature] : "?";
}

const char* type_name(int type){
    static const char* const NAMES[18] = {
        "Normal", "Fighting", "Flying", "Poison", "Ground", "Rock",
        "Bug", "Ghost", "Steel", "Fire", "Water", "Grass",
        "Electric", "Psychic", "Ice", "Dragon", "Dark", "Fairy",
    };
    if (type == 99){
        return "Stellar";
    }
    return 0 <= type && type < 18 ? NAMES[type] : "";
}

const char* gender_text(uint8_t gender){
    switch (gender){
    case 0: return "male";
    case 1: return "female";
    default: return "";
    }
}

uint32_t shown_tid(uint32_t id32){
    return id32 % 1000000;
}

std::string ivs_text(const int ivs[6]){
    static const char* const NAMES[6] = {"HP", "Atk", "Def", "SpA", "SpD", "Spe"};
    std::string text;
    for (size_t c = 0; c < 6; c++){
        text += (c == 0 ? "" : " ") + std::string(NAMES[c]) + " " + std::to_string(ivs[c]);
    }
    return text;
}


namespace{

std::string csv_field(const std::string& text){
    if (text.find_first_of(",\"\r\n") == std::string::npos){
        return text;
    }
    std::string out = "\"";
    for (char ch : text){
        if (ch == '"'){
            out += '"';
        }
        out += ch;
    }
    return out + "\"";
}

std::string hex32(uint32_t value){
    static const char DIGITS[] = "0123456789ABCDEF";
    std::string text(8, '0');
    for (int c = 7; c >= 0; c--){
        text[(size_t)c] = DIGITS[value & 15];
        value >>= 4;
    }
    return text;
}

}

std::string csv_header(){
    return "box,slot,species,dex,form,nickname,level,shiny,alpha,egg,gender,nature,"
           "hp,atk,def,spa,spd,spe,tera,ec,pid,tid,held_item,move1,move2,move3,move4";
}

std::string csv_line(size_t box, size_t slot, const Mon& mon, const std::string& species_name){
    std::string line;
    line += std::to_string(box) + "," + std::to_string(slot) + ",";
    line += csv_field(species_name) + ",";
    line += (mon.national != 0 ? std::to_string(mon.national) : std::string()) + ",";
    line += std::to_string(mon.form) + ",";
    line += csv_field(mon.nickname) + ",";
    line += (mon.level != 0 ? std::to_string(mon.level) : std::string()) + ",";
    line += std::string(mon.shiny ? "yes" : "") + ",";
    line += std::string(mon.alpha ? "yes" : "") + ",";
    line += std::string(mon.egg ? "yes" : "") + ",";
    line += std::string(gender_text(mon.gender)) + ",";
    line += std::string(nature_name(mon.nature)) + ",";
    for (size_t c = 0; c < 6; c++){
        line += std::to_string(mon.ivs[c]) + ",";
    }
    line += std::string(type_name(mon.tera)) + ",";
    line += hex32(mon.ec) + "," + hex32(mon.pid) + ",";
    line += std::to_string(shown_tid(mon.id32)) + ",";
    line += std::to_string(mon.held_item);
    for (size_t c = 0; c < 4; c++){
        line += "," + std::to_string(mon.moves[c]);
    }
    return line;
}



//  ---------------------------------------------------------------------
//  Checks
//  ---------------------------------------------------------------------

namespace{

void put16(std::vector<uint8_t>& data, size_t at, uint16_t value){
    data[at] = (uint8_t)value;
    data[at + 1] = (uint8_t)(value >> 8);
}
void put32(std::vector<uint8_t>& data, size_t at, uint32_t value){
    put16(data, at, (uint16_t)value);
    put16(data, at + 2, (uint16_t)(value >> 16));
}

//  A Pokemon as the game keeps it, decrypted.
std::vector<uint8_t> make_plain(uint32_t ec, uint16_t species, const std::u16string& nickname){
    std::vector<uint8_t> data(READ_SIZE);
    put32(data, 0x00, ec);
    put16(data, 0x08, species);
    put16(data, 0x0A, 1);                       //  a held item
    put32(data, 0x0C, 0x5678'1234);             //  TID16 0x1234, SID16 0x5678
    put32(data, 0x1C, 0x1111'2222);             //  PID
    data[0x20] = 3;                             //  Adamant
    data[0x22] = 1 << 1;                        //  female
    data[0x23] = 1;                             //  alpha (Legends: Z-A)
    data[0x24] = 2;                             //  form
    for (size_t c = 0; c < nickname.size() && c < 12; c++){
        put16(data, 0x58 + 2 * c, (uint16_t)nickname[c]);
    }
    put16(data, 0x72, 33);                      //  Tackle
    put16(data, 0x74, 45);
    const uint32_t iv32 = 1u | (2u << 5) | (3u << 10) | (6u << 15) | (4u << 20) | (5u << 25) | (1u << 31);
    put32(data, 0x8C, iv32);
    data[0x94] = 9;                             //  Tera type Fire...
    data[0x95] = 0x13;                          //  ...not changed
    for (size_t at = 0x30; at < 0x58; at++){    //  something in every block
        data[at] = (uint8_t)(at * 5);
    }
    for (size_t at = 0xB0; at < 0xC0; at++){
        data[at] = (uint8_t)(at * 7);
    }
    for (size_t at = 0x120; at < 0x140; at++){
        data[at] = (uint8_t)(at * 3);
    }
    data[0x148] = 57;                           //  level
    put16(data, 6, checksum(data));
    return data;
}

}

std::string run_checks(){
    std::string failures;
    auto check = [&](bool ok, const std::string& what){
        if (!ok){
            failures += what + "\n";
        }
    };

    //  Encrypted and back, for each shuffle.
    for (uint32_t sv = 0; sv < 32; sv++){
        const uint32_t ec = (sv << 13) | 0x9A000123u;
        const std::vector<uint8_t> plain = make_plain(ec, 25, u"P\u00EDka");
        std::vector<uint8_t> data(plain);
        encrypt(data);
        check(data != plain, "encrypted differs, shuffle " + std::to_string(sv));
        std::string error;
        check(decrypt(data, error), "decrypts, shuffle " + std::to_string(sv) + ": " + error);
        check(data == plain, "back as it was, shuffle " + std::to_string(sv));
    }

    //  What is read.
    {
        std::vector<uint8_t> data = make_plain(0x12345678, 25, u"P\u00EDka");
        std::vector<uint8_t> sealed(data);
        encrypt(sealed);
        std::string error;
        check(decrypt(sealed, error), "decrypts: " + error);
        const Mon sv = read_mon(Game::SCARLET_VIOLET, sealed);
        check(!sv.empty && sv.species_id == 25 && sv.national == 25, "species");
        check(sv.nickname == "P\xC3\xADka", "nickname in UTF-8: " + sv.nickname);
        check(sv.nicknamed && !sv.egg, "nicknamed, not an egg");
        check(sv.ec == 0x12345678 && sv.pid == 0x11112222 && shown_tid(sv.id32) == 0x56781234u % 1000000, "EC, PID, TID");
        check(sv.nature == 3 && std::string(nature_name(sv.nature)) == "Adamant", "nature");
        check(sv.gender == 1 && sv.form == 2 && sv.held_item == 1, "gender, form, item");
        check(sv.moves[0] == 33 && sv.moves[1] == 45 && sv.moves[2] == 0, "moves");
        check(
            sv.ivs[0] == 1 && sv.ivs[1] == 2 && sv.ivs[2] == 3 && sv.ivs[3] == 4 && sv.ivs[4] == 5 && sv.ivs[5] == 6,
            "IVs in the order HP Atk Def SpA SpD Spe: " + ivs_text(sv.ivs)
        );
        check(sv.tera == 9 && std::string(type_name(sv.tera)) == "Fire", "Tera type");
        check(!sv.alpha, "no alpha in Scarlet/Violet");
        check(sv.level == 57, "level from the party stats");
        check(!sv.shiny, "not shiny");
        const Mon za = read_mon(Game::LEGENDS_ZA, sealed);
        check(za.alpha && za.tera == -1, "alpha and no Tera type in Legends: Z-A");

        //  A changed Tera type, Stellar.
        data[0x95] = 99;
        check(read_mon(Game::SCARLET_VIOLET, data).tera == 99 && std::string(type_name(99)) == "Stellar", "Stellar");

        //  Shiny: PID and trainer ID the same.
        std::vector<uint8_t> shiny = make_plain(0x1, 1, u"");
        put32(shiny, 0x1C, 0x5678'1234);
        check(read_mon(Game::SCARLET_VIOLET, shiny).shiny, "shiny");

        //  Not decrypted again when it already is.
        std::vector<uint8_t> plain = make_plain(0x0BADF00D, 150, u"Mew");
        const std::vector<uint8_t> copy(plain);
        check(decrypt(plain, error) && plain == copy, "already decrypted stays");

        //  A broken one is refused.
        std::vector<uint8_t> broken = make_plain(0x0BADF00D, 150, u"Mew");
        encrypt(broken);
        broken[0x40] ^= 1;
        check(!decrypt(broken, error), "a broken one is refused");

        //  Too short.
        std::vector<uint8_t> short_one(0x100);
        check(!decrypt(short_one, error), "too short");
    }

    //  Empty slots: all zero, and an encrypted empty one.
    {
        std::vector<uint8_t> blank(READ_SIZE);
        check(is_blank(blank), "blank");
        std::vector<uint8_t> empty(READ_SIZE);
        put32(empty, 0, 0x00ABCDEF);
        encrypt(empty);
        check(!is_blank(empty), "an encrypted empty one is not blank");
        std::string error;
        check(decrypt(empty, error) && read_mon(Game::SCARLET_VIOLET, empty).empty, "an encrypted empty one is empty");
    }

    //  A species of Generation 9's own order: no Pokedex number here.
    {
        const std::vector<uint8_t> data = make_plain(0x42, 1000, u"Sprigatito");
        const Mon mon = read_mon(Game::SCARLET_VIOLET, data);
        check(mon.species_id == 1000 && mon.national == 0 && mon.nickname == "Sprigatito", "own species order");
        const Mon low = read_mon(Game::SCARLET_VIOLET, make_plain(0x42, 916, u""));
        check(low.national == 916, "916 is the Pokedex number");
    }

    //  Versions, pointers, title IDs.
    {
        check(box_pointers(Game::LEGENDS_ZA, "2.0.2") == std::vector<std::vector<uint64_t>>{{0x610A710, 0xB0, 0x978, 0}}, "Z-A 2.0.2");
        check(box_pointers(Game::LEGENDS_ZA, "1.0.1").size() == 1 && box_pointers(Game::LEGENDS_ZA, "1.0.1")[0][0] == 0x5F0B250, "Z-A 1.0.1");
        check(box_pointers(Game::SCARLET_VIOLET, "4.0.0").size() == 2, "SV 4.0.0: two to try");
        check(box_pointers(Game::SCARLET_VIOLET, "1.0.1")[0] == std::vector<uint64_t>{0x42DA8E8, 0x128, 0x9B0, 0}, "SV 1.0.1");
        check(box_pointers(Game::SCARLET_VIOLET, "9.9.9").empty(), "an unknown version");
        check(box_pointers(Game::SCARLET_VIOLET, "2.0.2").size() == 1, "SV 2.0.2");
        for (Game game : {Game::SCARLET_VIOLET, Game::LEGENDS_ZA}){
            for (const VersionPointers& item : versions(game)){
                for (const std::vector<uint64_t>& chain : item.pointers){
                    check(chain.size() >= 3 && chain.back() == 0, std::string(game_name(game)) + " " + item.version + ": ends in the slot");
                }
            }
        }
        check(title_fits(Game::SCARLET_VIOLET, "0100A3D008C5C000") && title_fits(Game::SCARLET_VIOLET, "01008F6008C5E000"), "SV title IDs");
        check(title_fits(Game::LEGENDS_ZA, "0100F43008C44000") && !title_fits(Game::LEGENDS_ZA, "0100A3D008C5C000"), "Z-A title ID");
        check(known_versions(Game::LEGENDS_ZA) == "1.0.1, 1.0.2, 1.0.3, 2.0.0, 2.0.1 and 2.0.2", "known versions: " + known_versions(Game::LEGENDS_ZA));
        check(slot_stride(Game::SCARLET_VIOLET) == 0x158 && slot_stride(Game::LEGENDS_ZA) == 0x198, "slot strides");
    }

    //  CSV.
    {
        Mon mon = read_mon(Game::SCARLET_VIOLET, make_plain(0x12345678, 25, u"A,\"b\""));
        const std::string line = csv_line(3, 7, mon, "Pikachu");
        check(line.rfind("3,7,Pikachu,25,2,\"A,\"\"b\"\"\",57,,,,female,Adamant,1,2,3,4,5,6,Fire,12345678,11112222,", 0) == 0, "CSV line: " + line);
        size_t header_commas = 0;
        size_t line_commas = 0;
        for (char ch : csv_header()){
            if (ch == ','){
                header_commas++;
            }
        }
        mon.nickname = "Pika";
        for (char ch : csv_line(1, 1, mon, "Pikachu")){
            if (ch == ','){
                line_commas++;
            }
        }
        check(header_commas == line_commas, "as many columns as the header");
    }

    return failures;
}



}
}
}
