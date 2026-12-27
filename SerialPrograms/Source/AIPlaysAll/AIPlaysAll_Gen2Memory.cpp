/*  AIPlaysAll: what Pokemon Gold, Silver and Crystal keep in memory (mGBA only)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <format>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "Pokemon/Resources/Pokemon_PokemonSlugs.h"
#include "AIPlaysAll_Gen2Memory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Gen2Memory{


const char* version_name(Version version){
    switch (version){
    case Version::GOLD:     return "Gold";
    case Version::SILVER:   return "Silver";
    case Version::CRYSTAL:  return "Crystal";
    }
    return "?";
}


namespace{

uint16_t u16_at(const std::vector<uint8_t>& data, size_t at){
    return (uint16_t)((data[at] << 8) | data[at + 1]);
}

//  The last letter of a game code. Empty: English.
std::string language_of(char letter){
    switch (letter){
    case 'E':
    case 'U':   return "";
    case 'D':   return "German";
    case 'F':   return "French";
    case 'I':   return "Italian";
    case 'S':   return "Spanish";
    case 'J':   return "Japanese";
    case 'K':   return "Korean";
    default:    return "unknown";
    }
}

}

Cartridge read_cartridge(const std::vector<uint8_t>& header){
    Cartridge ret;
    if (header.size() < HEADER_BYTES){
        ret.problem = "There is no Game Boy game.";
        return ret;
    }
    //  The title, and in the last four of its places the code of the game.
    const size_t TITLE_BYTES = 11;
    for (size_t c = 0; c < TITLE_BYTES + 4; c++){
        const uint8_t ch = header[c];
        if (ch < 0x20 || ch > 0x7E){
            if (c < TITLE_BYTES){
                //  A shorter title is filled up.
                continue;
            }
            ret.code.clear();
            break;
        }
        (c < TITLE_BYTES ? ret.title : ret.code) += (char)ch;
    }
    ret.revision = header[0x14C - HEADER_ADDRESS];
    ret.checksum = u16_at(header, 0x14E - HEADER_ADDRESS);

    const std::string family = ret.code.substr(0, 3);
    std::optional<Version> version;
    if (ret.title == "POKEMON_GLD" && family == "AAU"){
        version = Version::GOLD;
    }else if (ret.title == "POKEMON_SLV" && family == "AAX"){
        version = Version::SILVER;
    }else if (ret.title == "PM_CRYSTAL" && family == "BYT"){
        version = Version::CRYSTAL;
    }
    if (!version){
        ret.problem =
            "The game is not Pokemon Gold, Silver or Crystal: it calls itself \"" + ret.title + "\"" +
            (ret.code.empty() ? "" : " (" + ret.code + ")") + ".";
        return ret;
    }
    //  Gold and Silver were not made anew for Australia, Crystal was (BYTU).
    const char letter = ret.code[3];
    const std::string language = letter == 'U' && *version != Version::CRYSTAL
        ? std::string("unknown")
        : language_of(letter);
    if (!language.empty()){
        ret.problem = std::format(
            "This is Pokemon {} in another language than English ({}, {}). Its memory looks different, so only the "
            "English games work here.",
            version_name(*version), ret.code, language
        );
        return ret;
    }
    uint8_t sum = 0;
    for (size_t c = 0; c < 0x14D - HEADER_ADDRESS; c++){
        sum = (uint8_t)(sum - header[c] - 1);
    }
    if (sum != header[0x14D - HEADER_ADDRESS]){
        ret.problem = std::format(
            "The game file says that it is Pokemon {}, but its header is damaged: a console would not start it.",
            version_name(*version)
        );
        return ret;
    }
    ret.version = version;
    return ret;
}


const Addresses& addresses(Version version){
    //  The same in Gold and Silver.
    static const Addresses GOLD_SILVER{
        0xDA22, 0xDA2A, 0xDB8C,     //  party
        0xD116, 0xD0EF, 0xCB0C,     //  battle
        0xDC40, 0xDC77, 0xDC57, 0xDC90, 0xDCC6,     //  Day Care
        0xD1EB,                     //  play time
        0xD205, 0xDA00, 0xCEE0,     //  direction, map, menu
        0xD573, 0xD57C, 0xDBE4, 0xDC04,             //  money, badges, Pokedex
    };
    //  The same in both English revisions and in the Australian one.
    static const Addresses CRYSTAL{
        0xDCD7, 0xDCDF, 0xDE41,
        0xD22D, 0xD206, 0xC62C,
        0xDEF5, 0xDF2C, 0xDF0C, 0xDF45, 0xDF7B,
        0xD4C4,
        0xD4DE, 0xDCB5, 0xCFA9,
        0xD84E, 0xD857, 0xDE99, 0xDEB9,
    };
    return version == Version::CRYSTAL ? CRYSTAL : GOLD_SILVER;
}


uint8_t Dvs::hp() const{
    return (uint8_t)(((attack & 1) << 3) | ((defense & 1) << 2) | ((speed & 1) << 1) | (special & 1));
}
bool Dvs::is_shiny() const{
    return defense == 10 && speed == 10 && special == 10 && (attack & 2) != 0;
}
bool Dvs::is_perfect() const{
    return attack == 15 && defense == 15 && speed == 15 && special == 15;
}
std::string Dvs::words() const{
    return std::format("Attack {}, Defense {}, Speed {}, Special {}", attack, defense, speed, special);
}
Dvs decode_dvs(uint8_t first, uint8_t second){
    Dvs dvs;
    dvs.attack = (uint8_t)(first >> 4);
    dvs.defense = (uint8_t)(first & 15);
    dvs.speed = (uint8_t)(second >> 4);
    dvs.special = (uint8_t)(second & 15);
    return dvs;
}

Gender gender_of(uint8_t species, const Dvs& dvs){
    //  The game compares the Attack and the Speed together, 0x00 to 0xFF, with
    //  0x1F, 0x3F, 0x7F or 0xBF. That is always a whole number of Attacks.
    uint8_t females = 8;
    switch (species){
    case 29: case 30: case 31:          //  Nidoran (female), Nidorina, Nidoqueen
    case 113: case 242:                 //  Chansey, Blissey
    case 115: case 241:                 //  Kangaskhan, Miltank
    case 124: case 238:                 //  Jynx, Smoochum
        return Gender::FEMALE;
    case 32: case 33: case 34:          //  Nidoran (male), Nidorino, Nidoking
    case 106: case 107: case 236: case 237:     //  Hitmonlee, Hitmonchan, Tyrogue, Hitmontop
    case 128:                           //  Tauros
        return Gender::MALE;
    case 81: case 82:                   //  Magnemite, Magneton
    case 100: case 101:                 //  Voltorb, Electrode
    case 120: case 121:                 //  Staryu, Starmie
    case 132:                           //  Ditto
    case 137: case 233:                 //  Porygon, Porygon2
    case 144: case 145: case 146:       //  Articuno, Zapdos, Moltres
    case 150: case 151:                 //  Mewtwo, Mew
    case 201:                           //  Unown
    case 243: case 244: case 245:       //  Raikou, Entei, Suicune
    case 249: case 250: case 251:       //  Lugia, Ho-Oh, Celebi
        return Gender::NONE;
    case 1: case 2: case 3:             //  The starters
    case 4: case 5: case 6:
    case 7: case 8: case 9:
    case 152: case 153: case 154:
    case 155: case 156: case 157:
    case 158: case 159: case 160:
    case 133: case 134: case 135: case 136: case 196: case 197:     //  Eevee and what it becomes
    case 138: case 139: case 140: case 141: case 142:   //  The fossils
    case 143:                           //  Snorlax
    case 175: case 176:                 //  Togepi, Togetic
        females = 2;
        break;
    case 58: case 59:                   //  Growlithe, Arcanine
    case 63: case 64: case 65:          //  Abra, Kadabra, Alakazam
    case 66: case 67: case 68:          //  Machop, Machoke, Machamp
    case 125: case 239:                 //  Electabuzz, Elekid
    case 126: case 240:                 //  Magmar, Magby
        females = 4;
        break;
    case 35: case 36: case 173:         //  Clefairy, Clefable, Cleffa
    case 37: case 38:                   //  Vulpix, Ninetales
    case 39: case 40: case 174:         //  Jigglypuff, Wigglytuff, Igglybuff
    case 209: case 210:                 //  Snubbull, Granbull
    case 222:                           //  Corsola
        females = 12;
        break;
    }
    return dvs.attack < females ? Gender::FEMALE : Gender::MALE;
}


std::string decode_text(const uint8_t* data, size_t bytes){
    std::string text;
    for (size_t c = 0; c < bytes && data[c] != 0x50; c++){
        const uint8_t ch = data[c];
        if (ch >= 0x80 && ch <= 0x99){
            text += (char)('A' + (ch - 0x80));
        }else if (ch >= 0xA0 && ch <= 0xB9){
            text += (char)('a' + (ch - 0xA0));
        }else if (ch >= 0xF6){
            text += (char)('0' + (ch - 0xF6));
        }else{
            switch (ch){
            case 0x7F:  text += ' '; break;
            case 0x9A:  text += '('; break;
            case 0x9B:  text += ')'; break;
            case 0x9C:  text += ':'; break;
            case 0x9D:  text += ';'; break;
            case 0x9E:  text += '['; break;
            case 0x9F:  text += ']'; break;
            case 0xD0:  text += "'d"; break;
            case 0xD1:  text += "'l"; break;
            case 0xD2:  text += "'m"; break;
            case 0xD3:  text += "'r"; break;
            case 0xD4:  text += "'s"; break;
            case 0xD5:  text += "'t"; break;
            case 0xD6:  text += "'v"; break;
            case 0xE0:  text += '\''; break;
            case 0xE1:  text += "PK"; break;
            case 0xE2:  text += "MN"; break;
            case 0xE3:  text += '-'; break;
            case 0xE6:  text += '?'; break;
            case 0xE7:  text += '!'; break;
            case 0xE8:
            case 0xF2:  text += '.'; break;
            case 0xE9:  text += '&'; break;
            case 0xEA:  text += "\xC3\xA9"; break;      //  e with an accent
            case 0xEF:  text += "\xE2\x99\x82"; break;  //  male sign
            case 0xF1:  text += "\xC3\x97"; break;      //  times
            case 0xF3:  text += '/'; break;
            case 0xF4:  text += ','; break;
            case 0xF5:  text += "\xE2\x99\x80"; break;  //  female sign
            default:    text += '?';
            }
        }
    }
    return text;
}

std::optional<BattleMon> decode_battle_mon(const std::vector<uint8_t>& data){
    if (data.size() < BATTLE_MON_BYTES){
        return std::nullopt;
    }
    BattleMon mon;
    mon.species = data[0];
    mon.item = data[1];
    std::copy(data.begin() + 2, data.begin() + 6, mon.moves.begin());
    mon.dvs = decode_dvs(data[6], data[7]);
    mon.level = data[13];
    mon.status = data[14];
    mon.hp = u16_at(data, 16);
    mon.max_hp = u16_at(data, 18);
    if (
        mon.species == 0 || mon.species > LAST_SPECIES ||
        mon.level == 0 || mon.level > 100 ||
        mon.max_hp == 0 || mon.hp > mon.max_hp
    ){
        return std::nullopt;
    }
    return mon;
}


namespace{

std::optional<PartyMon> decode_party_mon(uint8_t listed, const uint8_t* data, const uint8_t* nickname){
    PartyMon mon;
    mon.species = data[0];
    mon.egg = listed == SPECIES_EGG;
    if (mon.species == 0 || mon.species > LAST_SPECIES || (!mon.egg && listed != mon.species)){
        return std::nullopt;
    }
    mon.item = data[1];
    std::copy(data + 2, data + 6, mon.moves.begin());
    mon.dvs = decode_dvs(data[21], data[22]);
    mon.level = data[31];
    mon.status = data[32];
    mon.hp = (uint16_t)((data[34] << 8) | data[35]);
    mon.max_hp = (uint16_t)((data[36] << 8) | data[37]);
    if (mon.level == 0 || mon.level > 100 || mon.hp > mon.max_hp){
        return std::nullopt;
    }
    mon.nickname = decode_text(nickname, NAME_BYTES);
    return mon;
}

uint16_t count_bits(const std::vector<uint8_t>& data){
    uint16_t count = 0;
    for (size_t bit = 0; bit < LAST_SPECIES && bit / 8 < data.size(); bit++){
        count = (uint16_t)(count + ((data[bit / 8] >> (bit % 8)) & 1));
    }
    return count;
}

}  // namespace

bool bank_1_is_in(const ReadMemory& read){
    //  The register that picks the bank; 0 means 1 as well.
    const std::vector<uint8_t> bank = read(0xFF70, 1);
    return !bank.empty() && (bank[0] & 7) <= 1;
}

std::optional<std::vector<PartyMon>> read_party(const ReadMemory& read, const Addresses& where){
    //  The count, six species and the end of the list.
    const std::vector<uint8_t> list = read(where.party_count, PARTY_SIZE + 2);
    if (list.size() < PARTY_SIZE + 2 || list[0] > PARTY_SIZE){
        return std::nullopt;
    }
    const size_t count = list[0];
    std::vector<PartyMon> party;
    if (count == 0){
        return party;
    }
    if (list[1 + count] != 0xFF){
        return std::nullopt;
    }
    const std::vector<uint8_t> mons = read(where.party_mons, count * PARTY_MON_BYTES);
    const std::vector<uint8_t> names = read(where.party_nicknames, count * NAME_BYTES);
    if (mons.size() < count * PARTY_MON_BYTES || names.size() < count * NAME_BYTES){
        return std::nullopt;
    }
    for (size_t slot = 0; slot < count; slot++){
        std::optional<PartyMon> mon = decode_party_mon(
            list[1 + slot], mons.data() + slot * PARTY_MON_BYTES, names.data() + slot * NAME_BYTES
        );
        if (!mon){
            return std::nullopt;
        }
        party.push_back(std::move(*mon));
    }
    return party;
}

uint64_t read_play_time(const ReadMemory& read, const Addresses& where){
    const std::vector<uint8_t> time = read(where.game_time_hours, 5);
    if (time.size() < 5){
        return 0;
    }
    return (((uint64_t)u16_at(time, 0) * 60 + time[2]) * 60 + time[3]) * 60 + time[4];
}

Place read_place(const ReadMemory& read, const Addresses& where){
    Place place;
    const std::vector<uint8_t> map = read(where.map_group, 4);
    const std::vector<uint8_t> direction = read(where.player_direction, 1);
    if (map.size() >= 4){
        place.map_group = map[0];
        place.map_number = map[1];
        place.y = map[2];
        place.x = map[3];
    }
    if (!direction.empty()){
        place.facing = (Place::Facing)((direction[0] >> 2) & 3);
    }
    return place;
}

std::optional<Snapshot> read_snapshot(const ReadMemory& read, const Addresses& where){
    std::optional<std::vector<PartyMon>> party = read_party(read, where);
    if (!party){
        return std::nullopt;
    }
    Snapshot ret;
    ret.team = std::move(*party);
    const std::vector<uint8_t> mode = read(where.battle_mode, 1);
    ret.battle_mode = mode.empty() || mode[0] > 2 ? (uint8_t)0 : mode[0];
    if (ret.battle_mode != 0){
        ret.own = decode_battle_mon(read(where.battle_mon, BATTLE_MON_BYTES));
        ret.enemy = decode_battle_mon(read(where.enemy_mon, BATTLE_MON_BYTES));
    }
    ret.place = read_place(read, where);
    ret.play_time = read_play_time(read, where);
    const std::vector<uint8_t> badges = read(where.johto_badges, 2);
    const std::vector<uint8_t> money = read(where.money, 3);
    if (badges.size() >= 2){
        ret.progress.johto_badges = badges[0];
        ret.progress.kanto_badges = badges[1];
    }
    if (money.size() >= 3){
        ret.progress.money = ((uint32_t)money[0] << 16) | ((uint32_t)money[1] << 8) | money[2];
    }
    ret.progress.caught = count_bits(read(where.pokedex_caught, 32));
    ret.progress.seen = count_bits(read(where.pokedex_seen, 32));
    return ret;
}


std::string species_name(uint16_t number){
    try{
        const std::vector<std::string>& slugs = Pokemon::NATIONAL_DEX_SLUGS();
        if (number >= 1 && number <= slugs.size()){
            const std::string& slug = slugs[number - 1];
            const Pokemon::PokemonNames* names = Pokemon::get_pokemon_name_nothrow(slug);
            return names != nullptr ? names->display_name() : slug;
        }
    }catch (...){
        //  The names could not be loaded: the number is used.
    }
    return std::string();
}

namespace{

const char* const JOHTO_BADGES[8] = {
    "Zephyr", "Hive", "Plain", "Fog", "Mineral", "Storm", "Glacier", "Rising",
};
const char* const KANTO_BADGES[8] = {
    "Boulder", "Cascade", "Thunder", "Rainbow", "Soul", "Marsh", "Volcano", "Earth",
};

std::string name_of(uint8_t species, const SpeciesNamer& namer){
    const std::string name = namer ? namer(species) : std::string();
    return name.empty() ? std::format("Pokemon #{}", species) : name;
}
std::string condition(uint8_t level, uint16_t hp, uint16_t max_hp, uint8_t status, const Dvs& dvs){
    std::string text = std::format(" Lv {}, {}/{} HP", level, hp, max_hp);
    if (hp == 0){
        text += ", fainted";
    }else if (status & 0x07){
        text += ", asleep";
    }else if (status & 0x08){
        text += ", poisoned";
    }else if (status & 0x10){
        text += ", burned";
    }else if (status & 0x20){
        text += ", frozen";
    }else if (status & 0x40){
        text += ", paralyzed";
    }
    if (dvs.is_shiny()){
        text += ", SHINY";
    }
    return text;
}
std::string badges_text(uint8_t badges, const char* const (&names)[8], const char* region){
    std::string list;
    int count = 0;
    for (int c = 0; c < 8; c++){
        if (badges & (1 << c)){
            list += (list.empty() ? "" : ", ") + std::string(names[c]);
            count++;
        }
    }
    return std::format("{} of 8 in {}{}", count, region, list.empty() ? "" : " (" + list + ")");
}

}  // namespace

std::string describe(const Snapshot& snapshot, const SpeciesNamer& namer){
    std::string team;
    for (const PartyMon& mon : snapshot.team){
        team += team.empty() ? "" : "; ";
        if (mon.egg){
            team += "an egg";
            continue;
        }
        const std::string species = name_of(mon.species, namer);
        team += mon.nickname.empty() ? species : mon.nickname + " (" + species + ")";
        team += condition(mon.level, mon.hp, mon.max_hp, mon.status, mon.dvs);
    }
    std::string text = team.empty()
        ? std::string("You have no Pokemon yet (from the game's memory).")
        : "Your team (from the game's memory): " + team + ".";
    if (snapshot.battle_mode != 0){
        text += snapshot.battle_mode == 1 ? " In a battle with a wild Pokemon" : " In a battle with a trainer";
        if (snapshot.enemy){
            const BattleMon& enemy = *snapshot.enemy;
            text += ": " + name_of(enemy.species, namer) +
                condition(enemy.level, enemy.hp, enemy.max_hp, enemy.status, enemy.dvs);
        }
        text += ".";
        if (snapshot.own){
            const BattleMon& own = *snapshot.own;
            text += " Yours in the battle: " + name_of(own.species, namer) +
                condition(own.level, own.hp, own.max_hp, own.status, Dvs{}) + ".";
        }
    }
    const char* const FACING[4] = {"down", "up", "left", "right"};
    text += std::format(
        " Badges: {}, {}. Pokedex: {} caught, {} seen. Money: {}. Place: map {}.{}, x {}, y {}, facing {}.",
        badges_text(snapshot.progress.johto_badges, JOHTO_BADGES, "Johto"),
        badges_text(snapshot.progress.kanto_badges, KANTO_BADGES, "Kanto"),
        snapshot.progress.caught, snapshot.progress.seen, snapshot.progress.money,
        snapshot.place.map_group, snapshot.place.map_number, snapshot.place.x, snapshot.place.y,
        FACING[snapshot.place.facing & 3]
    );
    return text;
}



//
//  Tests
//

namespace{

std::vector<uint8_t> make_header(const std::string& title, const std::string& code, uint8_t revision){
    std::vector<uint8_t> header(HEADER_BYTES, 0);
    std::copy(title.begin(), title.end(), header.begin());
    std::copy(code.begin(), code.end(), header.begin() + 11);
    header[0x143 - HEADER_ADDRESS] = 0x80;
    header[0x14C - HEADER_ADDRESS] = revision;
    uint8_t sum = 0;
    for (size_t c = 0; c < 0x14D - HEADER_ADDRESS; c++){
        sum = (uint8_t)(sum - header[c] - 1);
    }
    header[0x14D - HEADER_ADDRESS] = sum;
    return header;
}

std::string test_namer(uint16_t number){
    switch (number){
    case 152:   return "Chikorita";
    case 161:   return "Sentret";
    }
    return std::string();
}

class Test_Gen2Memory : public UnitTest{
public:
    Test_Gen2Memory()
        : UnitTest("AIPlaysAll::Gen2Memory - Gold, Silver and Crystal: the cartridge, shinies, the party and words for AI Plays")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        //  Every pair of bytes that a Pokemon can have.
        size_t shinies = 0;
        size_t perfect = 0;
        std::string attacks;
        for (uint32_t value = 0; value < 65536; value++){
            const Dvs dvs = decode_dvs((uint8_t)(value >> 8), (uint8_t)value);
            if (dvs.is_shiny()){
                shinies++;
                attacks += std::format("{:04X} ", value);
            }
            perfect += dvs.is_perfect() ? 1 : 0;
        }
        check(shinies == 8, std::format("8 shinies of the 65536, got {}", shinies));
        check(attacks == "2AAA 3AAA 6AAA 7AAA AAAA BAAA EAAA FAAA ", "which: " + attacks);
        check(perfect == 1, "one perfect one");
        check(decode_dvs(0xEA, 0xAA).words() == "Attack 14, Defense 10, Speed 10, Special 10", "words: " + decode_dvs(0xEA, 0xAA).words());
        check(decode_dvs(0xFF, 0xFF).hp() == 15 && decode_dvs(0x10, 0x01).hp() == 9, "the HP DV");

        //  How many species have so many females among the sixteen Attacks.
        size_t species_by_females[17] = {};
        size_t without = 0;
        for (uint8_t species = 1; species <= LAST_SPECIES; species++){
            size_t females = 0;
            for (uint8_t attack = 0; attack < 16; attack++){
                females += gender_of(species, Dvs{attack, 0, 0, 0}) == Gender::FEMALE ? 1 : 0;
            }
            if (gender_of(species, Dvs{}) == Gender::NONE){
                without++;
            }else{
                species_by_females[females]++;
            }
        }
        check(
            species_by_females[0] == 8 && species_by_females[2] == 32 && species_by_females[4] == 12 &&
            species_by_females[8] == 158 && species_by_females[12] == 11 && species_by_females[16] == 9 && without == 21,
            "the species by their share of females"
        );
        check(gender_of(130, decode_dvs(0xEA, 0xAA)) == Gender::MALE, "the red Gyarados is a male");
        check(gender_of(130, decode_dvs(0x7F, 0xFF)) == Gender::FEMALE, "the last female of an even species");
        check(
            gender_of(152, decode_dvs(0x1F, 0xFF)) == Gender::FEMALE && gender_of(152, decode_dvs(0x2A, 0xAA)) == Gender::MALE,
            "a shiny Chikorita is always a male"
        );

        //  The cartridge.
        struct Expected{
            const char* title;
            const char* code;
            uint8_t revision;
            std::optional<Version> version;
            const char* problem;
        };
        const Expected GAMES[] = {
            {"POKEMON_GLD", "AAUE", 0, Version::GOLD, ""},
            {"POKEMON_SLV", "AAXE", 0, Version::SILVER, ""},
            {"PM_CRYSTAL", "BYTE", 0, Version::CRYSTAL, ""},
            {"PM_CRYSTAL", "BYTE", 1, Version::CRYSTAL, ""},
            {"PM_CRYSTAL", "BYTU", 0, Version::CRYSTAL, ""},
            {"POKEMON_GLD", "AAUD", 0, std::nullopt, "German"},
            {"POKEMON_SLV", "AAXK", 0, std::nullopt, "Korean"},
            {"PM_CRYSTAL", "BYTJ", 0, std::nullopt, "Japanese"},
            {"PM_CRYSTAL", "BYTX", 0, std::nullopt, "unknown"},
            {"POKEMON RED", "", 0, std::nullopt, "not Pokemon Gold"},
            {"POKEMON_GLD", "BYTE", 0, std::nullopt, "not Pokemon Gold"},
        };
        for (const Expected& game : GAMES){
            const Cartridge cartridge = read_cartridge(make_header(game.title, game.code, game.revision));
            check(cartridge.version == game.version, std::format("{} {}: which game", game.title, game.code));
            check(cartridge.title == game.title && cartridge.code == game.code && cartridge.revision == game.revision,
                "the header: " + cartridge.title + " " + cartridge.code);
            check(cartridge.problem.empty() == cartridge.version.has_value() && cartridge.problem.find(game.problem) != std::string::npos,
                std::format("{} {}: {}", game.title, game.code, cartridge.problem));
        }
        {
            std::vector<uint8_t> header = make_header("POKEMON_GLD", "AAUE", 0);
            header[0x14D - HEADER_ADDRESS]++;
            const Cartridge cartridge = read_cartridge(header);
            check(!cartridge.version && cartridge.problem.find("damaged") != std::string::npos, "a damaged header");
            check(!read_cartridge(std::vector<uint8_t>(3)).version, "no header");
        }

        //  The two layouts agree where the games do: the same distances.
        const Addresses& gold = addresses(Version::GOLD);
        const Addresses& crystal = addresses(Version::CRYSTAL);
        check(&gold == &addresses(Version::SILVER), "Gold and Silver are the same");
        for (const Addresses* where : {&gold, &crystal}){
            check(where->party_mons == where->party_count + 1 + PARTY_SIZE + 1, "the party after its list");
            check(where->party_nicknames == where->party_mons + PARTY_SIZE * (PARTY_MON_BYTES + NAME_BYTES), "the names after the party and its trainers");
            check(where->day_care_lady == where->breed_mon_1 + BOX_MON_BYTES, "the lady after the man's Pokemon");
            check(where->breed_mon_1 == where->day_care_man + 1 + 2 * NAME_BYTES, "the man's Pokemon after its names");
            check(where->egg_mon == where->breed_mon_2 + BOX_MON_BYTES + 2 * NAME_BYTES, "the egg after the lady's Pokemon");
            check(where->pokedex_seen == where->pokedex_caught + 32, "seen after caught");
            check(where->johto_badges > where->money, "badges after the money");
        }
        //  In the saved part of the memory the two differ by the same distance
        //  from the party on.
        check(crystal.party_count - gold.party_count == crystal.egg_mon - gold.egg_mon, "from the party to the egg");
        check(crystal.map_group - gold.map_group == crystal.party_count - gold.party_count, "from the map to the party");

        //  A made-up memory for each layout.
        for (const Version version : {Version::GOLD, Version::CRYSTAL}){
            const std::string name = std::string(version_name(version)) + ": ";
            const Addresses& where = addresses(version);
            std::vector<uint8_t> memory(0x10000, 0);
            auto place = [&](uint32_t address, const std::vector<uint8_t>& bytes){
                std::copy(bytes.begin(), bytes.end(), memory.begin() + address);
            };
            const ReadMemory read = [&](uint32_t address, size_t bytes){
                return std::vector<uint8_t>(memory.begin() + address, memory.begin() + address + bytes);
            };
            memory[0xFF70] = 0xF8;
            check(bank_1_is_in(read), name + "bank 0 is bank 1");
            memory[0xFF70] = 0xFD;
            check(!bank_1_is_in(read), name + "another bank");

            check(read_party(read, where).has_value() && read_party(read, where)->empty(), name + "no Pokemon yet");
            //  A Chikorita and an egg with a Sentret in it.
            place(where.party_count, {2, 152, SPECIES_EGG, 0xFF});
            std::vector<uint8_t> first(PARTY_MON_BYTES, 0);
            first[0] = 152;
            first[1] = 173;
            first[2] = 33;
            first[21] = 0xAA;
            first[22] = 0xAA;
            first[31] = 5;
            first[32] = 0x40;
            first[35] = 12;
            first[37] = 20;
            place(where.party_mons, first);
            std::vector<uint8_t> second(PARTY_MON_BYTES, 0);
            second[0] = 161;
            second[21] = 0x12;
            second[22] = 0x34;
            second[31] = 5;
            place(where.party_mons + PARTY_MON_BYTES, second);
            //  "Leaf 1", "EGG"
            place(where.party_nicknames, {0x8B, 0xA4, 0xA0, 0xA5, 0x7F, 0xF7, 0x50});
            place(where.party_nicknames + NAME_BYTES, {0x84, 0x86, 0x86, 0x50});
            const std::optional<std::vector<PartyMon>> party = read_party(read, where);
            check(party && party->size() == 2, name + "a party of two");
            if (party && party->size() == 2){
                const PartyMon& mon = (*party)[0];
                check(mon.species == 152 && !mon.egg && mon.nickname == "Leaf 1" && mon.item == 173 && mon.moves[0] == 33 &&
                    mon.level == 5 && mon.hp == 12 && mon.max_hp == 20 && mon.dvs.is_shiny(), name + "the first");
                const PartyMon& egg = (*party)[1];
                check(egg.egg && egg.species == 161 && egg.dvs == decode_dvs(0x12, 0x34), name + "the egg");
            }

            //  A battle.
            memory[where.battle_mode] = 1;
            std::vector<uint8_t> enemy(BATTLE_MON_BYTES, 0);
            enemy[0] = 161;
            enemy[6] = 0x3A;
            enemy[7] = 0xAB;
            place(where.enemy_mon, enemy);
            std::optional<Snapshot> snapshot = read_snapshot(read, where);
            check(snapshot && !snapshot->enemy, name + "the other side is not there before its level is");
            enemy[13] = 3;
            enemy[17] = 14;
            enemy[19] = 15;
            place(where.enemy_mon, enemy);
            place(where.game_time_hours, {0x01, 0x02, 3, 4, 5});
            place(where.map_group, {24, 3, 9, 13});
            memory[where.player_direction] = 0x0C;
            place(where.money, {0x01, 0x02, 0x03});
            place(where.johto_badges, {0x03, 0x00});
            place(where.pokedex_caught, {0x0B});
            place(where.pokedex_seen, {0xFF});
            snapshot = read_snapshot(read, where);
            check(snapshot.has_value(), name + "a snapshot");
            if (snapshot){
                check(snapshot->play_time == ((258ull * 60 + 3) * 60 + 4) * 60 + 5, name + "the play time");
                const std::string words = describe(*snapshot, test_namer);
                check(words ==
                    "Your team (from the game's memory): Leaf 1 (Chikorita) Lv 5, 12/20 HP, paralyzed, SHINY; an egg. "
                    "In a battle with a wild Pokemon: Sentret Lv 3, 14/15 HP. "
                    "Badges: 2 of 8 in Johto (Zephyr, Hive), 0 of 8 in Kanto. Pokedex: 3 caught, 8 seen. Money: 66051. "
                    "Place: map 24.3, x 13, y 9, facing right.",
                    name + "words: " + words
                );
            }

            //  What is no party.
            memory[where.party_count] = 7;
            check(!read_party(read, where), name + "seven Pokemon");
            memory[where.party_count] = 1;
            check(!read_party(read, where), name + "the list does not end where it should");
            place(where.party_count, {2, 153, SPECIES_EGG, 0xFF});
            check(!read_party(read, where), name + "the list says another species");
        }

        return failures.empty() ? UnitTestResult(true) : UnitTestResult(failures);
    }
};

}  // namespace

void add_tests_Gen2Memory(UnitTestDatabase& database){
    database.add<Test_Gen2Memory>();
}


}
}
}
