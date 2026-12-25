/*  AIPlaysAll: what FireRed and LeafGreen keep in memory (mGBA only)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <format>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Pokemon/Resources/Pokemon_PokemonSlugs.h"
#include "AIPlaysAll_FrlgMemory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace FrlgMemory{


namespace{

uint16_t u16_at(const uint8_t* data){
    return (uint16_t)(data[0] | (data[1] << 8));
}
uint32_t u32_at(const uint8_t* data){
    return (uint32_t)data[0] | ((uint32_t)data[1] << 8) | ((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24);
}
void put_u16(uint8_t* data, uint16_t value){
    data[0] = (uint8_t)(value & 0xFF);
    data[1] = (uint8_t)(value >> 8);
}
void put_u32(uint8_t* data, uint32_t value){
    for (int i = 0; i < 4; i++){
        data[i] = (uint8_t)((value >> (8 * i)) & 0xFF);
    }
}

//  The order of the four 12-byte parts of the data, by PID % 24:
//  G = growth, A = attacks, E = EVs and condition, M = misc.
const char* const ORDERS[24] = {
    "GAEM", "GAME", "GEAM", "GEMA", "GMAE", "GMEA",
    "AGEM", "AGME", "AEGM", "AEMG", "AMGE", "AMEG",
    "EGAM", "EGMA", "EAGM", "EAMG", "EMGA", "EMAG",
    "MGAE", "MGEA", "MAGE", "MAEG", "MEGA", "MEAG",
};
size_t part_offset(uint32_t pid, char part){
    const char* order = ORDERS[pid % 24];
    for (size_t i = 0; i < 4; i++){
        if (order[i] == part){
            return i * 12;
        }
    }
    return 0;
}

//  The game's numbers 277 to 411 (Treecko ... Chimecho) in the National
//  Pokedex (pret/pokefirered, sSpeciesToNationalPokedexNum).
const uint16_t HOENN_NATIONAL[135] = {
    252, 253, 254, 255, 256, 257, 258, 259, 260, 261, 262, 263, 264, 265, 266, 267, 268, 269, 270,
    271, 272, 273, 274, 275, 290, 291, 292, 276, 277, 285, 286, 327, 278, 279, 283, 284, 320, 321,
    300, 301, 352, 343, 344, 299, 324, 302, 339, 340, 370, 341, 342, 349, 350, 318, 319, 328, 329,
    330, 296, 297, 309, 310, 322, 323, 363, 364, 365, 331, 332, 361, 362, 337, 338, 298, 325, 326,
    311, 312, 303, 307, 308, 333, 334, 360, 355, 356, 315, 287, 288, 289, 316, 317, 357, 293, 294,
    295, 366, 367, 368, 359, 353, 354, 336, 335, 369, 304, 305, 306, 351, 313, 314, 345, 346, 347,
    348, 280, 281, 282, 371, 372, 373, 374, 375, 376, 377, 378, 379, 382, 383, 384, 380, 381, 385,
    386, 358,
};

const char* const BADGE_NAMES[8] = {
    "Boulder", "Cascade", "Thunder", "Rainbow", "Soul", "Marsh", "Volcano", "Earth",
};

uint16_t count_bits(const uint8_t* data, size_t first_bits){
    uint16_t count = 0;
    for (size_t bit = 0; bit < first_bits; bit++){
        count = (uint16_t)(count + ((data[bit / 8] >> (bit % 8)) & 1));
    }
    return count;
}

bool in_ewram(uint32_t address, size_t bytes){
    return address >= 0x02000000 && (uint64_t)address + bytes <= 0x02040000;
}

}  // namespace



bool PartyMon::is_shiny() const{
    const uint32_t value = (ot_id & 0xFFFF) ^ (ot_id >> 16) ^ (pid & 0xFFFF) ^ (pid >> 16);
    return value < 8;
}

uint16_t national_dex(uint16_t species){
    if (species >= 1 && species <= 251){
        return species;
    }
    if (species >= 277 && species <= 411){
        return HOENN_NATIONAL[species - 277];
    }
    return 0;
}

std::string decode_text(const uint8_t* data, size_t bytes){
    std::string text;
    for (size_t i = 0; i < bytes; i++){
        const uint8_t c = data[i];
        if (c == 0xFF){
            break;
        }
        if (c >= 0xBB && c <= 0xD4){
            text += (char)('A' + (c - 0xBB));
        }else if (c >= 0xD5 && c <= 0xEE){
            text += (char)('a' + (c - 0xD5));
        }else if (c >= 0xA1 && c <= 0xAA){
            text += (char)('0' + (c - 0xA1));
        }else{
            switch (c){
            case 0x00: text += ' '; break;
            case 0xAB: text += '!'; break;
            case 0xAC: text += '?'; break;
            case 0xAD: text += '.'; break;
            case 0xAE: text += '-'; break;
            case 0xB0: text += "..."; break;
            case 0xB4: text += '\''; break;
            case 0xB5: text += "\xE2\x99\x82"; break;  //  male sign
            case 0xB6: text += "\xE2\x99\x80"; break;  //  female sign
            case 0xB8: text += ','; break;
            case 0xBA: text += '/'; break;
            case 0xF0: text += ':'; break;
            default: text += '?';
            }
        }
    }
    return text;
}

std::optional<PartyMon> decode_party_mon(const uint8_t* data){
    PartyMon mon;
    mon.pid = u32_at(data + 0x00);
    mon.ot_id = u32_at(data + 0x04);
    if (mon.pid == 0 && mon.ot_id == 0){
        return std::nullopt;
    }
    //  The 48 bytes of data are xor'ed with PID xor OT ID, 4 bytes at a time;
    //  the checksum is the sum of their 16-bit words.
    uint8_t plain[48];
    const uint32_t key = mon.pid ^ mon.ot_id;
    for (size_t i = 0; i < 48; i += 4){
        put_u32(plain + i, u32_at(data + 0x20 + i) ^ key);
    }
    uint16_t sum = 0;
    for (size_t i = 0; i < 48; i += 2){
        sum = (uint16_t)(sum + u16_at(plain + i));
    }
    if (sum != u16_at(data + 0x1C)){
        return std::nullopt;
    }
    const uint8_t* growth = plain + part_offset(mon.pid, 'G');
    const uint8_t* attacks = plain + part_offset(mon.pid, 'A');
    const uint8_t* misc = plain + part_offset(mon.pid, 'M');
    mon.species = u16_at(growth + 0);
    if (mon.species == 0 || mon.species > 412){
        return std::nullopt;
    }
    mon.national = national_dex(mon.species);
    mon.item = u16_at(growth + 2);
    for (size_t i = 0; i < 4; i++){
        mon.moves[i] = u16_at(attacks + 2 * i);
    }
    mon.ivs_egg_ability = u32_at(misc + 4);
    mon.nickname = decode_text(data + 0x08, 10);
    mon.status = u32_at(data + 0x50);
    mon.level = data[0x54];
    mon.hp = u16_at(data + 0x56);
    mon.max_hp = u16_at(data + 0x58);
    if (mon.level > 100 || mon.hp > mon.max_hp){
        return std::nullopt;
    }
    return mon;
}

std::vector<PartyMon> decode_party(const std::vector<uint8_t>& bytes){
    std::vector<PartyMon> party;
    for (size_t slot = 0; slot < PARTY_SIZE && (slot + 1) * PARTY_MON_BYTES <= bytes.size(); slot++){
        std::optional<PartyMon> mon = decode_party_mon(bytes.data() + slot * PARTY_MON_BYTES);
        if (!mon){
            break;
        }
        party.push_back(std::move(*mon));
    }
    return party;
}

std::optional<Progress> decode_progress(
    const std::vector<uint8_t>& sb2_head,
    uint32_t key,
    uint32_t money,
    uint8_t badge_byte
){
    if (sb2_head.size() < SB2_GAME_FLAG + 2){
        return std::nullopt;
    }
    //  Set TRUE and FALSE by FireRed/LeafGreen's new game; the gender is
    //  0 or 1. Anything else: these are not FRLG's save blocks.
    if (sb2_head[SB2_GAME_FLAG] != 1 || sb2_head[SB2_GAME_FLAG + 1] != 0 || sb2_head[0x08] > 1){
        return std::nullopt;
    }
    Progress progress;
    progress.badges = badge_byte;
    progress.owned = count_bits(sb2_head.data() + SB2_POKEDEX_OWNED, 386);
    progress.seen = count_bits(sb2_head.data() + SB2_POKEDEX_SEEN, 386);
    progress.money = money ^ key;
    progress.national_dex = sb2_head[SB2_POKEDEX_NATIONAL_MAGIC] == 0xB9;
    if (progress.money > 999999){
        return std::nullopt;
    }
    return progress;
}


const std::vector<uint32_t>& party_address_candidates(){
    //  gPlayerParty: 0x02024284 in every language but Japanese, which has it
    //  at 0x020241E4. FireRed and LeafGreen have the same addresses.
    static const std::vector<uint32_t> CANDIDATES{0x02024284, 0x020241E4};
    return CANDIDATES;
}

//  Nothing if "pointer" is not where this game keeps its save block pointers:
//  another language has something else there.
static std::optional<Progress> read_progress(const ReadMemory& read, uint32_t pointer){
    std::vector<uint8_t> pointers = read(pointer, 8);
    if (pointers.size() != 8){
        return std::nullopt;
    }
    const uint32_t sb1 = u32_at(pointers.data());
    const uint32_t sb2 = u32_at(pointers.data() + 4);
    if (!in_ewram(sb1, SB1_FLAGS + BADGE_FLAG_BYTE + 1) || !in_ewram(sb2, SB2_ENCRYPTION_KEY + 4)){
        return std::nullopt;
    }
    std::vector<uint8_t> head = read(sb2, SB2_GAME_FLAG + 2);
    std::vector<uint8_t> key = read(sb2 + SB2_ENCRYPTION_KEY, 4);
    std::vector<uint8_t> money = read(sb1 + SB1_MONEY, 4);
    std::vector<uint8_t> badges = read(sb1 + SB1_FLAGS + BADGE_FLAG_BYTE, 1);
    if (key.size() != 4 || money.size() != 4 || badges.size() != 1){
        return std::nullopt;
    }
    return decode_progress(head, u32_at(key.data()), u32_at(money.data()), badges[0]);
}

Snapshot read_snapshot(const ReadMemory& read, std::optional<uint32_t> known_party){
    Snapshot snapshot;
    std::vector<uint32_t> candidates;
    if (known_party){
        candidates.push_back(*known_party);
    }
    for (uint32_t address : party_address_candidates()){
        if (address != known_party){
            candidates.push_back(address);
        }
    }
    for (uint32_t address : candidates){
        //  The opponents' party (gEnemyParty) lies right before the player's.
        std::vector<uint8_t> both = read(address - (uint32_t)PARTY_BYTES, 2 * PARTY_BYTES);
        if (both.size() != 2 * PARTY_BYTES){
            continue;
        }
        std::vector<uint8_t> player(both.begin() + PARTY_BYTES, both.end());
        std::vector<PartyMon> team = decode_party(player);
        if (team.empty()){
            continue;
        }
        snapshot.party_address = address;
        snapshot.team = std::move(team);
        snapshot.opponents = decode_party(std::vector<uint8_t>(both.begin(), both.begin() + PARTY_BYTES));
        break;
    }

    for (uint32_t pointer : {
        SAVE_BLOCK_POINTERS_ENGLISH, SAVE_BLOCK_POINTERS_EUROPEAN, SAVE_BLOCK_POINTERS_JAPANESE
    }){
        snapshot.progress = read_progress(read, pointer);
        if (snapshot.progress){
            break;
        }
    }
    return snapshot;
}


std::string species_slug(uint16_t national){
    try{
        const std::vector<std::string>& slugs = Pokemon::NATIONAL_DEX_SLUGS();
        if (national >= 1 && national <= slugs.size()){
            return slugs[national - 1];
        }
    }catch (...){
        //  The names could not be loaded: the number is used.
    }
    return std::string();
}

namespace{

std::string mon_words(const PartyMon& mon, const SpeciesNamer& namer){
    if (mon.is_egg()){
        return "an egg";
    }
    std::string species = namer ? namer(mon.national) : std::string();
    if (species.empty()){
        species = std::format("Pokemon #{}", mon.national != 0 ? mon.national : mon.species);
    }
    std::string text = mon.nickname.empty() ? species : mon.nickname + " (" + species + ")";
    text += std::format(" Lv {}, {}/{} HP", mon.level, mon.hp, mon.max_hp);
    if (mon.hp == 0){
        text += ", fainted";
    }else if ((mon.status & 0x7) != 0){
        text += ", asleep";
    }else if (mon.status & 0x80){
        text += ", badly poisoned";
    }else if (mon.status & 0x08){
        text += ", poisoned";
    }else if (mon.status & 0x10){
        text += ", burned";
    }else if (mon.status & 0x20){
        text += ", frozen";
    }else if (mon.status & 0x40){
        text += ", paralyzed";
    }
    if (mon.is_shiny()){
        text += ", SHINY";
    }
    return text;
}

std::string party_words(const std::vector<PartyMon>& party, const SpeciesNamer& namer){
    std::string text;
    for (const PartyMon& mon : party){
        text += (text.empty() ? "" : "; ") + mon_words(mon, namer);
    }
    return text;
}

}  // namespace

std::string describe(const Snapshot& snapshot, bool in_battle, const SpeciesNamer& namer){
    std::string text;
    if (!snapshot.team.empty()){
        text += "Your team (from the game's memory): " + party_words(snapshot.team, namer) + ".";
    }
    if (in_battle && !snapshot.opponents.empty()){
        text += std::string(text.empty() ? "" : " ") + "The other side of the battle: " +
            party_words(snapshot.opponents, namer) + ".";
    }
    if (snapshot.progress){
        const Progress& progress = *snapshot.progress;
        std::string badges;
        int count = 0;
        for (int i = 0; i < 8; i++){
            if (progress.badges & (1 << i)){
                badges += std::string(badges.empty() ? "" : ", ") + BADGE_NAMES[i];
                count++;
            }
        }
        text += std::string(text.empty() ? "" : " ") + std::format(
            "Badges: {} of 8{}. Pokedex: {} caught, {} seen{}. Money: {}.",
            count, badges.empty() ? "" : " (" + badges + ")",
            progress.owned, progress.seen,
            progress.national_dex ? " (National Pokedex)" : "",
            progress.money
        );
    }
    return text;
}



//  ---- Tests: a Pokemon is written the way the game stores it, then read.
namespace{

struct TestMon{
    uint32_t pid;
    uint32_t ot_id;
    uint16_t species;
    uint8_t level;
    uint16_t hp;
    uint16_t max_hp;
    uint32_t status = 0;
    uint32_t ivs = 0;
};

std::vector<uint8_t> encode(const TestMon& mon, bool break_checksum = false){
    std::vector<uint8_t> data(PARTY_MON_BYTES, 0);
    put_u32(data.data() + 0x00, mon.pid);
    put_u32(data.data() + 0x04, mon.ot_id);
    //  "PIDGEY" in the game's letters.
    const uint8_t name[] = {0xCA, 0xC3, 0xBE, 0xC1, 0xBF, 0xD3, 0xFF};
    for (size_t i = 0; i < sizeof(name); i++){
        data[0x08 + i] = name[i];
    }
    uint8_t plain[48] = {};
    put_u16(plain + part_offset(mon.pid, 'G'), mon.species);
    put_u16(plain + part_offset(mon.pid, 'G') + 2, 13);      //  an item
    put_u16(plain + part_offset(mon.pid, 'A'), 33);          //  Tackle
    put_u32(plain + part_offset(mon.pid, 'M') + 4, mon.ivs);
    uint16_t sum = 0;
    for (size_t i = 0; i < 48; i += 2){
        sum = (uint16_t)(sum + u16_at(plain + i));
    }
    put_u16(data.data() + 0x1C, (uint16_t)(sum + (break_checksum ? 1 : 0)));
    const uint32_t key = mon.pid ^ mon.ot_id;
    for (size_t i = 0; i < 48; i += 4){
        put_u32(data.data() + 0x20 + i, u32_at(plain + i) ^ key);
    }
    put_u32(data.data() + 0x50, mon.status);
    data[0x54] = mon.level;
    put_u16(data.data() + 0x56, mon.hp);
    put_u16(data.data() + 0x58, mon.max_hp);
    return data;
}

std::string test_namer(uint16_t national){
    switch (national){
    case 16: return "pidgey";
    case 252: return "treecko";
    case 358: return "chimecho";
    }
    return std::string();
}

class Test_FrlgMemory : public UnitTest{
public:
    Test_FrlgMemory()
        : UnitTest("AIPlaysAll::FrlgMemory - Gen 3 party, save blocks and words for AI Plays")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        check(national_dex(16) == 16, "Kanto keeps its number");
        check(national_dex(277) == 252, "Treecko");
        check(national_dex(411) == 358, "Chimecho");
        check(national_dex(260) == 0, "an unused number");
        check(national_dex(412) == 0, "the egg");

        //  Every order of the parts: PIDs 0..23 (and the same mon reads back).
        for (uint32_t pid = 0x1000; pid < 0x1000 + 24; pid++){
            std::vector<uint8_t> data = encode({pid, 0x00020001, 16, 5, 10, 20});
            std::optional<PartyMon> mon = decode_party_mon(data.data());
            check(mon && mon->species == 16 && mon->level == 5 && mon->hp == 10 && mon->item == 13 && mon->moves[0] == 33,
                std::format("order {}", pid % 24));
        }
        {
            std::vector<uint8_t> data = encode({0x1234, 0x5678, 16, 5, 10, 20}, true);
            check(!decode_party_mon(data.data()), "a wrong checksum is not a Pokemon");
            std::vector<uint8_t> empty(PARTY_MON_BYTES, 0);
            check(!decode_party_mon(empty.data()), "an empty slot");
        }
        {
            //  Shiny: TID 0, SID 0, PID 0x00070000 -> 7 < 8.
            std::optional<PartyMon> mon = decode_party_mon(encode({0x00070000, 0, 16, 3, 12, 12}).data());
            check(mon && mon->is_shiny(), "shiny");
            mon = decode_party_mon(encode({0x00080000, 0, 16, 3, 12, 12}).data());
            check(mon && !mon->is_shiny(), "not shiny at 8");
        }
        {
            std::optional<PartyMon> mon = decode_party_mon(encode({0x2222, 0x3333, 16, 5, 10, 20, 0, 1u << 30}).data());
            check(mon && mon->is_egg(), "egg bit");
        }

        //  A made-up GBA memory with FireRed's layout.
        std::vector<uint8_t> ewram(0x40000, 0);
        std::vector<uint8_t> iwram(0x8000, 0);
        auto place = [&](uint32_t address, const std::vector<uint8_t>& bytes){
            for (size_t i = 0; i < bytes.size(); i++){
                ewram[address - 0x02000000 + i] = bytes[i];
            }
        };
        const uint32_t party = 0x02024284;
        place(party, encode({0x00070000, 0, 277, 7, 20, 22}));
        place(party + 100, encode({0x9999, 0x12345678, 16, 3, 0, 12}));
        place(party - 600, encode({0x4444, 0x5555, 16, 2, 11, 13, 0x08}));
        const uint32_t sb1 = 0x0202552C;
        const uint32_t sb2 = 0x02024588 + 0x1000;
        auto place_pointers = [&](uint32_t address){
            std::fill(iwram.begin(), iwram.end(), (uint8_t)0);
            put_u32(iwram.data() + (address - 0x03000000), sb1);
            put_u32(iwram.data() + (address + 4 - 0x03000000), sb2);
        };
        place_pointers(SAVE_BLOCK_POINTERS_ENGLISH);
        ewram[sb2 - 0x02000000 + SB2_GAME_FLAG] = 1;
        ewram[sb2 - 0x02000000 + SB2_POKEDEX_OWNED] = 0x0B;     //  #1, #2, #4
        ewram[sb2 - 0x02000000 + SB2_POKEDEX_SEEN] = 0xFF;
        put_u32(ewram.data() + (sb2 - 0x02000000 + SB2_ENCRYPTION_KEY), 0xA5A5A5A5);
        put_u32(ewram.data() + (sb1 - 0x02000000 + SB1_MONEY), 3000 ^ 0xA5A5A5A5);
        ewram[sb1 - 0x02000000 + SB1_FLAGS + BADGE_FLAG_BYTE] = 0x03;
        size_t reads = 0;
        ReadMemory read = [&](uint32_t address, size_t bytes){
            reads++;
            std::vector<uint8_t> out;
            for (size_t i = 0; i < bytes; i++){
                const uint32_t a = address + (uint32_t)i;
                if (a >= 0x02000000 && a < 0x02040000){
                    out.push_back(ewram[a - 0x02000000]);
                }else if (a >= 0x03000000 && a < 0x03008000){
                    out.push_back(iwram[a - 0x03000000]);
                }else{
                    out.push_back(0);
                }
            }
            return out;
        };
        Snapshot snapshot = read_snapshot(read);
        check(snapshot.party_address == party, "the party found");
        check(snapshot.team.size() == 2, std::format("team of 2, not {}", snapshot.team.size()));
        check(snapshot.opponents.size() == 1, "one opponent");
        check(snapshot.progress.has_value(), "save blocks found");
        if (snapshot.progress){
            check(snapshot.progress->money == 3000, std::format("money {}", snapshot.progress->money));
            check(snapshot.progress->owned == 3 && snapshot.progress->seen == 8, "Pokedex counts");
            check(snapshot.progress->badges == 3, "two badges");
        }
        //  The other languages of the game have the pointers elsewhere.
        for (uint32_t pointers : {SAVE_BLOCK_POINTERS_EUROPEAN, SAVE_BLOCK_POINTERS_JAPANESE}){
            place_pointers(pointers);
            const Snapshot other = read_snapshot(read);
            check(other.progress && other.progress->money == 3000 && other.progress->badges == 3,
                std::format("save blocks found by the pointers at {:#010x}", pointers));
        }
        place_pointers(0x03006000);
        check(!read_snapshot(read).progress, "no save blocks by pointers at an unknown place");
        place_pointers(SAVE_BLOCK_POINTERS_ENGLISH);
        ewram[sb2 - 0x02000000 + SB2_GAME_FLAG] = 0;
        check(!read_snapshot(read).progress, "save blocks that are not FRLG's");
        ewram[sb2 - 0x02000000 + SB2_GAME_FLAG] = 1;
        const std::string words = describe(snapshot, true, test_namer);
        check(words ==
            "Your team (from the game's memory): PIDGEY (treecko) Lv 7, 20/22 HP, SHINY; PIDGEY (pidgey) Lv 3, 0/12 HP, fainted. "
            "The other side of the battle: PIDGEY (pidgey) Lv 2, 11/13 HP, poisoned. "
            "Badges: 2 of 8 (Boulder, Cascade). Pokedex: 3 caught, 8 seen. Money: 3000.",
            "words: " + words
        );
        check(describe(snapshot, false, test_namer).find("other side") == std::string::npos, "no opponents out of battle");

        //  The Japanese address, and a known address tried first.
        std::fill(ewram.begin(), ewram.end(), (uint8_t)0);
        std::fill(iwram.begin(), iwram.end(), (uint8_t)0);
        place(0x020241E4, encode({0x1111, 0x2222, 16, 9, 30, 30}));
        snapshot = read_snapshot(read);
        check(snapshot.party_address == 0x020241E4u, "the Japanese party found");
        check(!snapshot.progress, "no save blocks without their pointers");
        reads = 0;
        snapshot = read_snapshot(read, 0x020241E4u);
        //  One read for the party, and one for each place of the pointers.
        check(reads == 4 && snapshot.team.size() == 1, "the known address first");

        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};

}  // namespace

void add_tests_FrlgMemory(UnitTestDatabase& database){
    database.add<Test_FrlgMemory>();
}


}
}
}
