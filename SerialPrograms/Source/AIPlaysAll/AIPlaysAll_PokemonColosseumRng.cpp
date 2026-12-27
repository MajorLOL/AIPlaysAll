/*  AIPlaysAll Pokemon Colosseum: the random number generator
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <bit>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <set>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "AIPlaysAll_DragonQuestMonsters.h"
#include "AIPlaysAll_PokemonColosseumRng.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

constexpr uint32_t RNG_MULTIPLY = 0x343FD;
constexpr uint32_t RNG_ADD = 0x269EC3;

//  A new game: this many numbers go by between the name and the Trainer ID.
constexpr uint32_t BEFORE_TRAINER_ID = 1000;

//  The name screen: with a number below this one it takes four more.
constexpr uint32_t NAME_JUMP_BELOW = 0x199A;

constexpr int UMBREON_LEVEL = 26;
constexpr int ESPEON_LEVEL = 25;

//  The Plusle of Duking.
constexpr const char* TRADE_SLUG = "plusle-trade";
constexpr uint32_t TRADE_TRAINER_ID = 37149;
constexpr int TRADE_LEVEL = 13;

//  The state after a fixed number of steps, for loops.
class Jump{
public:
    explicit Jump(uint32_t steps)
        : m_add(xd_rng_advance(0, steps))
        , m_multiply(xd_rng_advance(1, steps) - m_add)
    {}
    uint32_t operator()(uint32_t state) const{ return state * m_multiply + m_add; }

private:
    uint32_t m_add;
    uint32_t m_multiply;
};

uint32_t next_number(uint32_t& state){
    state = state * RNG_MULTIPLY + RNG_ADD;
    return state >> 16;
}

bool near_miss(uint32_t pid, uint32_t trainer){
    return ((pid >> 16) ^ (pid & 0xffff) ^ trainer) < 8;
}


//
//  The tables below are made from PokemonCoRNGLibrary and
//  PokemonStandardLibrary by yatsuna827 (MIT).
//

struct SpeciesData{
    const char* name;
    //  Female when the lowest byte of the PID is less than this. 0x12C: it has
    //  no gender.
    uint32_t female_below;
    XdStats base;
};

//  Which gender a Pokemon of a fixed team has to have.
enum Want : uint8_t{ N, M, F };
constexpr uint32_t GENDERLESS = 0x12C;

enum Species : uint8_t{
    BLAZIKEN, VILEPLUME, LANTURN, GLALIE, GRANBULL, BANETTE, ENTEI, GOLEM, MUK, TORKOAL, MANECTRIC,
    TENTACRUEL, SWAMPERT, ALAKAZAM, LUDICOLO, WALREIN, GOLDUCK, EXPLOUD, RAIKOU, NINETALES,
    WEEZING, SHUCKLE, ARMALDO, XATU, MEGANIUM, TYPHLOSION, FERALIGATR, ESPEON, UMBREON, PINSIR,
    SUICUNE, AMPHAROS, CLAYDOL, STANTLER, PORYGON2, DONPHAN, METAGROSS, CRADILY, MACHAMP, SKARMORY,
    RHYDON, HARIYAMA, HERACROSS, WOBBUFFET, MILOTIC, DODRIO, CACTURNE, SABLEYE, CAMERUPT, SWALOT,
    ABSOL, GRUMPIG, RAICHU, SHIFTRY, ELECTRODE, BELLOSSOM, GOREBYSS, MAGNETON, MILTANK, WAILORD,
    ZANGOOSE, HOUNDOOM, SHARPEDO, GARDEVOIR, SLAKING, GYARADOS, AGGRON, CORSOLA, SKIPLOOM, MACHOKE,
    PLUSLE, BEAUTIFLY, LINOONE, KADABRA, MAWILE, DUSTOX, SWELLOW, GROVYLE, MARSHTOMP, MINUN,
    ARIADOS, RHYHORN, HOUNDOUR, CORPHISH, SNORUNT, GRIMER, PSYDUCK, MAGNEMITE, CYNDAQUIL, LARVITAR,
    CHIMECHO, DODUO, ABRA, TREECKO, VOLTORB, STARYU, DELIBIRD, FLAAFFY, SPOINK, SWABLU, TENTACOOL,
    NUMEL, BAYLEEF, QUILAVA, CROCONAW, MURKROW, MEDICHAM, SEALEO, CASTFORM, NATU, WAILMER, METANG,
    SHELGON, MIGHTYENA, PICHU, MAKUHITA, POOCHYENA, DUSKULL, SEEDOT, ZIGZAGOON, MARILL, ZUBAT,
    BARBOACH, SLUGMA, LEDYBA, SKITTY, WYNAUT, SWINUB, SENTRET, HOOTHOOT, KIRLIA, WINGULL,
    JIGGLYPUFF, MEDITITE, SPHEAL, MAREEP, GEODUDE, SPINARAK, ELECTRIKE, VULPIX, SLAKOTH, PINECO,
    SHUPPET, HORSEA, SHROOMISH, WHISMUR, SURSKIT, PIKACHU, SANDSHREW, MACHOP, TOTODILE, NINCADA,
    ARON, LUVDISC, NOCTOWL, QUAGSIRE, MISDREAVUS, FURRET, YANMA, REMORAID, MANTINE, QWILFISH,
    DUNSPARCE, SUDOWOODO, HITMONTOP, LEDIAN, TEDDIURSA, GLIGAR, PILOSWINE, SNEASEL, AIPOM,
    CARVANHA, NUZLEAF, FORRETRESS, VIBRAVA, SUNFLORA, MASQUERAIN, TROPIUS, TYRANITAR, SMEARGLE,
    URSARING, TOGETIC, GULPIN, TOGEPI, STEELIX, SCIZOR,
    SPECIES
};

//  Base stats: HP, Attack, Defense, Sp. Atk, Sp. Def, Speed.
const std::array<SpeciesData, SPECIES> SPECIES_DATA{{
    {"Blaziken", 0x1F, {{80, 120, 70, 110, 70, 80}}},
    {"Vileplume", 0x7F, {{75, 80, 85, 100, 90, 50}}},
    {"Lanturn", 0x7F, {{125, 58, 58, 76, 76, 67}}},
    {"Glalie", 0x7F, {{80, 80, 80, 80, 80, 80}}},
    {"Granbull", 0xBF, {{90, 120, 75, 60, 60, 45}}},
    {"Banette", 0x7F, {{64, 115, 65, 83, 63, 65}}},
    {"Entei", 0x12C, {{115, 115, 85, 90, 75, 100}}},
    {"Golem", 0x7F, {{80, 110, 130, 55, 65, 45}}},
    {"Muk", 0x7F, {{105, 105, 75, 65, 100, 50}}},
    {"Torkoal", 0x7F, {{70, 85, 140, 85, 70, 20}}},
    {"Manectric", 0x7F, {{70, 75, 60, 105, 60, 105}}},
    {"Tentacruel", 0x7F, {{80, 70, 65, 80, 120, 100}}},
    {"Swampert", 0x1F, {{100, 110, 90, 85, 90, 60}}},
    {"Alakazam", 0x3F, {{55, 50, 45, 135, 85, 120}}},
    {"Ludicolo", 0x7F, {{80, 70, 70, 90, 100, 70}}},
    {"Walrein", 0x7F, {{110, 80, 90, 95, 90, 65}}},
    {"Golduck", 0x7F, {{80, 82, 78, 95, 80, 85}}},
    {"Exploud", 0x7F, {{104, 91, 63, 91, 63, 68}}},
    {"Raikou", 0x12C, {{90, 85, 75, 115, 100, 115}}},
    {"Ninetales", 0xBF, {{73, 76, 75, 81, 100, 100}}},
    {"Weezing", 0x7F, {{65, 90, 120, 85, 70, 60}}},
    {"Shuckle", 0x7F, {{20, 10, 230, 10, 230, 5}}},
    {"Armaldo", 0x1F, {{75, 125, 100, 70, 80, 45}}},
    {"Xatu", 0x7F, {{65, 75, 70, 95, 70, 95}}},
    {"Meganium", 0x1F, {{80, 82, 100, 83, 100, 80}}},
    {"Typhlosion", 0x1F, {{78, 84, 78, 109, 85, 100}}},
    {"Feraligatr", 0x1F, {{85, 105, 100, 79, 83, 78}}},
    {"Espeon", 0x1F, {{65, 65, 60, 130, 95, 110}}},
    {"Umbreon", 0x1F, {{95, 65, 110, 60, 130, 65}}},
    {"Pinsir", 0x7F, {{65, 125, 100, 55, 70, 85}}},
    {"Suicune", 0x12C, {{100, 75, 115, 90, 115, 85}}},
    {"Ampharos", 0x7F, {{90, 75, 75, 115, 90, 55}}},
    {"Claydol", 0x12C, {{60, 70, 105, 70, 120, 75}}},
    {"Stantler", 0x7F, {{73, 95, 62, 85, 65, 85}}},
    {"Porygon2", 0x12C, {{85, 80, 90, 105, 95, 60}}},
    {"Donphan", 0x7F, {{90, 120, 120, 60, 60, 50}}},
    {"Metagross", 0x12C, {{80, 135, 130, 95, 90, 70}}},
    {"Cradily", 0x1F, {{86, 81, 97, 81, 107, 43}}},
    {"Machamp", 0x3F, {{90, 130, 80, 65, 85, 55}}},
    {"Skarmory", 0x7F, {{65, 80, 140, 40, 70, 70}}},
    {"Rhydon", 0x7F, {{105, 130, 120, 45, 45, 40}}},
    {"Hariyama", 0x3F, {{144, 120, 60, 40, 60, 50}}},
    {"Heracross", 0x7F, {{80, 125, 75, 40, 95, 85}}},
    {"Wobbuffet", 0x7F, {{190, 33, 58, 33, 58, 33}}},
    {"Milotic", 0x7F, {{95, 60, 79, 100, 125, 81}}},
    {"Dodrio", 0x7F, {{60, 110, 70, 60, 60, 100}}},
    {"Cacturne", 0x7F, {{70, 115, 60, 115, 60, 55}}},
    {"Sableye", 0x7F, {{50, 75, 75, 65, 65, 50}}},
    {"Camerupt", 0x7F, {{70, 100, 70, 105, 75, 40}}},
    {"Swalot", 0x7F, {{100, 73, 83, 73, 83, 55}}},
    {"Absol", 0x7F, {{65, 130, 60, 75, 60, 75}}},
    {"Grumpig", 0x7F, {{80, 45, 65, 90, 110, 80}}},
    {"Raichu", 0x7F, {{60, 90, 55, 90, 80, 100}}},
    {"Shiftry", 0x7F, {{90, 100, 60, 90, 60, 80}}},
    {"Electrode", 0x12C, {{60, 50, 70, 80, 80, 140}}},
    {"Bellossom", 0x7F, {{75, 80, 85, 90, 100, 50}}},
    {"Gorebyss", 0x7F, {{55, 84, 105, 114, 75, 52}}},
    {"Magneton", 0x12C, {{50, 60, 95, 120, 70, 70}}},
    {"Miltank", 0x100, {{95, 80, 105, 40, 70, 100}}},
    {"Wailord", 0x7F, {{170, 90, 45, 90, 45, 60}}},
    {"Zangoose", 0x7F, {{73, 115, 60, 60, 60, 90}}},
    {"Houndoom", 0x7F, {{75, 90, 50, 110, 80, 95}}},
    {"Sharpedo", 0x7F, {{70, 120, 40, 95, 40, 95}}},
    {"Gardevoir", 0x7F, {{68, 65, 65, 125, 115, 80}}},
    {"Slaking", 0x7F, {{150, 160, 100, 95, 65, 100}}},
    {"Gyarados", 0x7F, {{95, 125, 79, 60, 100, 81}}},
    {"Aggron", 0x7F, {{70, 110, 180, 60, 60, 50}}},
    {"Corsola", 0xBF, {{55, 55, 85, 65, 85, 35}}},
    {"Skiploom", 0x7F, {{55, 45, 50, 45, 65, 80}}},
    {"Machoke", 0x3F, {{80, 100, 70, 50, 60, 45}}},
    {"Plusle", 0x7F, {{60, 50, 40, 85, 75, 95}}},
    {"Beautifly", 0x7F, {{60, 70, 50, 90, 50, 65}}},
    {"Linoone", 0x7F, {{78, 70, 61, 50, 61, 100}}},
    {"Kadabra", 0x3F, {{40, 35, 30, 120, 70, 105}}},
    {"Mawile", 0x7F, {{50, 85, 85, 55, 55, 50}}},
    {"Dustox", 0x7F, {{60, 50, 70, 50, 90, 65}}},
    {"Swellow", 0x7F, {{60, 85, 60, 50, 50, 125}}},
    {"Grovyle", 0x1F, {{50, 65, 45, 85, 65, 95}}},
    {"Marshtomp", 0x1F, {{70, 85, 70, 60, 70, 50}}},
    {"Minun", 0x7F, {{60, 40, 50, 75, 85, 95}}},
    {"Ariados", 0x7F, {{70, 90, 70, 60, 60, 40}}},
    {"Rhyhorn", 0x7F, {{80, 85, 95, 30, 30, 25}}},
    {"Houndour", 0x7F, {{45, 60, 30, 80, 50, 65}}},
    {"Corphish", 0x7F, {{43, 80, 65, 50, 35, 35}}},
    {"Snorunt", 0x7F, {{50, 50, 50, 50, 50, 50}}},
    {"Grimer", 0x7F, {{80, 80, 50, 40, 50, 25}}},
    {"Psyduck", 0x7F, {{50, 52, 48, 65, 50, 55}}},
    {"Magnemite", 0x12C, {{25, 35, 70, 95, 55, 45}}},
    {"Cyndaquil", 0x1F, {{39, 52, 43, 60, 50, 65}}},
    {"Larvitar", 0x7F, {{50, 64, 50, 45, 50, 41}}},
    {"Chimecho", 0x7F, {{65, 50, 70, 95, 80, 65}}},
    {"Doduo", 0x7F, {{35, 85, 45, 35, 35, 75}}},
    {"Abra", 0x3F, {{25, 20, 15, 105, 55, 90}}},
    {"Treecko", 0x1F, {{40, 45, 35, 65, 55, 70}}},
    {"Voltorb", 0x12C, {{40, 30, 50, 55, 55, 100}}},
    {"Staryu", 0x12C, {{30, 45, 55, 70, 55, 85}}},
    {"Delibird", 0x7F, {{45, 55, 45, 65, 45, 75}}},
    {"Flaaffy", 0x7F, {{70, 55, 55, 80, 60, 45}}},
    {"Spoink", 0x7F, {{60, 25, 35, 70, 80, 60}}},
    {"Swablu", 0x7F, {{45, 40, 60, 40, 75, 50}}},
    {"Tentacool", 0x7F, {{40, 40, 35, 50, 100, 70}}},
    {"Numel", 0x7F, {{60, 60, 40, 65, 45, 35}}},
    {"Bayleef", 0x1F, {{60, 62, 80, 63, 80, 60}}},
    {"Quilava", 0x1F, {{58, 64, 58, 80, 65, 80}}},
    {"Croconaw", 0x1F, {{65, 80, 80, 59, 63, 58}}},
    {"Murkrow", 0x7F, {{60, 85, 42, 85, 42, 91}}},
    {"Medicham", 0x7F, {{60, 60, 75, 60, 75, 80}}},
    {"Sealeo", 0x7F, {{90, 60, 70, 75, 70, 45}}},
    {"Castform", 0x7F, {{70, 70, 70, 70, 70, 70}}},
    {"Natu", 0x7F, {{40, 50, 45, 70, 45, 70}}},
    {"Wailmer", 0x7F, {{130, 70, 35, 70, 35, 60}}},
    {"Metang", 0x12C, {{60, 75, 100, 55, 80, 50}}},
    {"Shelgon", 0x7F, {{65, 95, 100, 60, 50, 50}}},
    {"Mightyena", 0x7F, {{70, 90, 70, 60, 60, 70}}},
    {"Pichu", 0x7F, {{20, 40, 15, 35, 35, 60}}},
    {"Makuhita", 0x3F, {{72, 60, 30, 20, 30, 25}}},
    {"Poochyena", 0x7F, {{35, 55, 35, 30, 30, 35}}},
    {"Duskull", 0x7F, {{20, 40, 90, 30, 90, 25}}},
    {"Seedot", 0x7F, {{40, 40, 50, 30, 30, 30}}},
    {"Zigzagoon", 0x7F, {{38, 30, 41, 30, 41, 60}}},
    {"Marill", 0x7F, {{70, 20, 50, 20, 50, 40}}},
    {"Zubat", 0x7F, {{40, 45, 35, 30, 40, 55}}},
    {"Barboach", 0x7F, {{50, 48, 43, 46, 41, 60}}},
    {"Slugma", 0x7F, {{40, 40, 40, 70, 40, 20}}},
    {"Ledyba", 0x7F, {{40, 20, 30, 40, 80, 55}}},
    {"Skitty", 0xBF, {{50, 45, 45, 35, 35, 50}}},
    {"Wynaut", 0x7F, {{95, 23, 48, 23, 48, 23}}},
    {"Swinub", 0x7F, {{50, 50, 40, 30, 30, 50}}},
    {"Sentret", 0x7F, {{35, 46, 34, 35, 45, 20}}},
    {"Hoothoot", 0x7F, {{60, 30, 30, 36, 56, 50}}},
    {"Kirlia", 0x7F, {{38, 35, 35, 65, 55, 50}}},
    {"Wingull", 0x7F, {{40, 30, 30, 55, 30, 85}}},
    {"Jigglypuff", 0xBF, {{115, 45, 20, 45, 25, 20}}},
    {"Meditite", 0x7F, {{30, 40, 55, 40, 55, 60}}},
    {"Spheal", 0x7F, {{70, 40, 50, 55, 50, 25}}},
    {"Mareep", 0x7F, {{55, 40, 40, 65, 45, 35}}},
    {"Geodude", 0x7F, {{40, 80, 100, 30, 30, 20}}},
    {"Spinarak", 0x7F, {{40, 60, 40, 40, 40, 30}}},
    {"Electrike", 0x7F, {{40, 45, 40, 65, 40, 65}}},
    {"Vulpix", 0xBF, {{38, 41, 40, 50, 65, 65}}},
    {"Slakoth", 0x7F, {{60, 60, 60, 35, 35, 30}}},
    {"Pineco", 0x7F, {{50, 65, 90, 35, 35, 15}}},
    {"Shuppet", 0x7F, {{44, 75, 35, 63, 33, 45}}},
    {"Horsea", 0x7F, {{30, 40, 70, 70, 25, 60}}},
    {"Shroomish", 0x7F, {{60, 40, 60, 40, 60, 35}}},
    {"Whismur", 0x7F, {{64, 51, 23, 51, 23, 28}}},
    {"Surskit", 0x7F, {{40, 30, 32, 50, 52, 65}}},
    {"Pikachu", 0x7F, {{35, 55, 30, 50, 40, 90}}},
    {"Sandshrew", 0x7F, {{50, 75, 85, 20, 30, 40}}},
    {"Machop", 0x3F, {{70, 80, 50, 35, 35, 35}}},
    {"Totodile", 0x1F, {{50, 65, 64, 44, 48, 43}}},
    {"Nincada", 0x7F, {{31, 45, 90, 30, 30, 40}}},
    {"Aron", 0x7F, {{50, 70, 100, 40, 40, 30}}},
    {"Luvdisc", 0xBF, {{43, 30, 55, 40, 65, 97}}},
    {"Noctowl", 0x7F, {{100, 50, 50, 76, 96, 70}}},
    {"Quagsire", 0x7F, {{95, 85, 85, 65, 65, 35}}},
    {"Misdreavus", 0x7F, {{60, 60, 60, 85, 85, 85}}},
    {"Furret", 0x7F, {{85, 76, 64, 45, 55, 90}}},
    {"Yanma", 0x7F, {{65, 65, 45, 75, 45, 95}}},
    {"Remoraid", 0x7F, {{35, 65, 35, 65, 35, 65}}},
    {"Mantine", 0x7F, {{65, 40, 70, 80, 140, 70}}},
    {"Qwilfish", 0x7F, {{65, 95, 75, 55, 55, 85}}},
    {"Dunsparce", 0x7F, {{100, 70, 70, 65, 65, 45}}},
    {"Sudowoodo", 0x7F, {{70, 100, 115, 30, 65, 30}}},
    {"Hitmontop", 0x00, {{50, 95, 95, 35, 110, 70}}},
    {"Ledian", 0x7F, {{55, 35, 50, 55, 110, 85}}},
    {"Teddiursa", 0x7F, {{60, 80, 50, 50, 50, 40}}},
    {"Gligar", 0x7F, {{65, 75, 105, 35, 65, 85}}},
    {"Piloswine", 0x7F, {{100, 100, 80, 60, 60, 50}}},
    {"Sneasel", 0x7F, {{55, 95, 55, 35, 75, 115}}},
    {"Aipom", 0x7F, {{55, 70, 55, 40, 55, 85}}},
    {"Carvanha", 0x7F, {{45, 90, 20, 65, 20, 65}}},
    {"Nuzleaf", 0x7F, {{70, 70, 40, 60, 40, 60}}},
    {"Forretress", 0x7F, {{75, 90, 140, 60, 60, 40}}},
    {"Vibrava", 0x7F, {{50, 70, 50, 50, 50, 70}}},
    {"Sunflora", 0x7F, {{75, 75, 55, 105, 85, 30}}},
    {"Masquerain", 0x7F, {{70, 60, 62, 80, 82, 60}}},
    {"Tropius", 0x7F, {{99, 68, 83, 72, 87, 51}}},
    {"Tyranitar", 0x7F, {{100, 134, 110, 95, 100, 61}}},
    {"Smeargle", 0x7F, {{55, 20, 35, 20, 45, 75}}},
    {"Ursaring", 0x7F, {{90, 130, 75, 75, 75, 55}}},
    {"Togetic", 0x1F, {{55, 40, 85, 80, 105, 40}}},
    {"Gulpin", 0x7F, {{70, 43, 53, 43, 53, 40}}},
    {"Togepi", 0x1F, {{35, 20, 65, 40, 65, 20}}},
    {"Steelix", 0x7F, {{75, 85, 200, 55, 65, 30}}},
    {"Scizor", 0x7F, {{70, 130, 100, 55, 80, 65}}},
}};

struct Lock{
    Species species;
    Want gender;
    int nature;
};

struct Shadow{
    ColosseumTarget target;
    Species species;
    //  The Pokemon of its trainer that are made before it.
    std::vector<Lock> before;
    //  From an e-card: always the same, without IVs.
    bool fixed;
    Lock lock;
};

//  [rank][team][place in the team]
const std::array<std::array<std::array<Lock, 6>, 8>, 4> RENTAL_TEAMS{{
    //  Ultimate
    {{
        {{{BLAZIKEN, M, 22}, {VILEPLUME, F, 21}, {LANTURN, F, 15}, {GLALIE, M, 19}, {GRANBULL, M, 4}, {BANETTE, F, 4}}},
        {{{ENTEI, N, 11}, {GOLEM, F, 8}, {MUK, M, 1}, {TORKOAL, M, 16}, {MANECTRIC, F, 16}, {TENTACRUEL, M, 12}}},
        {{{SWAMPERT, M, 2}, {ALAKAZAM, F, 16}, {LUDICOLO, M, 15}, {WALREIN, F, 18}, {GOLDUCK, M, 15}, {EXPLOUD, F, 3}}},
        {{{RAIKOU, N, 16}, {NINETALES, F, 19}, {WEEZING, F, 3}, {SHUCKLE, F, 22}, {ARMALDO, M, 3}, {XATU, M, 24}}},
        {{{MEGANIUM, M, 17}, {TYPHLOSION, M, 16}, {FERALIGATR, M, 15}, {ESPEON, M, 19}, {UMBREON, M, 5}, {PINSIR, F, 4}}},
        {{{SUICUNE, N, 15}, {AMPHAROS, F, 17}, {CLAYDOL, N, 1}, {STANTLER, M, 3}, {PORYGON2, N, 19}, {DONPHAN, F, 3}}},
        {{{METAGROSS, N, 1}, {CRADILY, M, 8}, {MACHAMP, M, 3}, {SKARMORY, F, 1}, {RHYDON, F, 3}, {HARIYAMA, M, 3}}},
        {{{HERACROSS, F, 3}, {WOBBUFFET, M, 10}, {MILOTIC, F, 15}, {DODRIO, M, 3}, {CACTURNE, F, 15}, {SABLEYE, M, 3}}},
    }},
    //  Hard
    {{
        {{{CAMERUPT, M, 8}, {LANTURN, F, 24}, {VILEPLUME, F, 23}, {SWALOT, M, 6}, {ABSOL, F, 5}, {STANTLER, F, 18}}},
        {{{GRUMPIG, F, 4}, {HARIYAMA, M, 15}, {GRANBULL, F, 1}, {BANETTE, M, 3}, {TORKOAL, M, 11}, {RAICHU, M, 22}}},
        {{{SHIFTRY, M, 5}, {ELECTRODE, N, 7}, {EXPLOUD, M, 8}, {TENTACRUEL, M, 24}, {GOLEM, F, 21}, {GLALIE, M, 6}}},
        {{{BELLOSSOM, F, 23}, {RHYDON, M, 20}, {GOREBYSS, M, 21}, {WEEZING, F, 6}, {MAGNETON, N, 23}, {ALAKAZAM, M, 7}}},
        {{{CRADILY, M, 4}, {PINSIR, F, 5}, {ARMALDO, M, 20}, {MILTANK, F, 7}, {CLAYDOL, N, 22}, {WAILORD, F, 23}}},
        {{{DONPHAN, F, 21}, {GOLDUCK, M, 13}, {ZANGOOSE, M, 2}, {AMPHAROS, F, 8}, {HERACROSS, M, 5}, {HOUNDOOM, M, 7}}},
        {{{MUK, F, 18}, {SHARPEDO, M, 20}, {NINETALES, F, 24}, {PORYGON2, N, 8}, {MACHAMP, M, 5}, {GARDEVOIR, F, 8}}},
        {{{SLAKING, F, 14}, {GYARADOS, M, 8}, {AGGRON, M, 9}, {WALREIN, M, 7}, {MANECTRIC, F, 17}, {CACTURNE, F, 23}}},
    }},
    //  Normal
    {{
        {{{CORSOLA, F, 22}, {SKIPLOOM, M, 8}, {MACHOKE, M, 2}, {PLUSLE, M, 2}, {BEAUTIFLY, M, 16}, {LINOONE, F, 15}}},
        {{{KADABRA, M, 22}, {MAWILE, M, 4}, {DUSTOX, F, 23}, {SWELLOW, F, 22}, {GROVYLE, M, 9}, {MARSHTOMP, M, 6}}},
        {{{MINUN, F, 6}, {ARIADOS, M, 5}, {RHYHORN, F, 0}, {HOUNDOUR, M, 22}, {CORPHISH, M, 3}, {WOBBUFFET, M, 14}}},
        {{{SNORUNT, F, 12}, {GRIMER, F, 5}, {PSYDUCK, F, 11}, {MAGNEMITE, N, 19}, {CYNDAQUIL, M, 7}, {LARVITAR, M, 7}}},
        {{{CHIMECHO, F, 8}, {DODUO, F, 13}, {ABRA, M, 14}, {TREECKO, M, 24}, {VOLTORB, N, 14}, {STARYU, N, 10}}},
        {{{DELIBIRD, F, 23}, {FLAAFFY, F, 22}, {SPOINK, M, 3}, {SWABLU, F, 4}, {TENTACOOL, M, 2}, {NUMEL, M, 1}}},
        {{{BAYLEEF, M, 5}, {QUILAVA, M, 15}, {CROCONAW, M, 20}, {MURKROW, F, 2}, {MEDICHAM, F, 8}, {SEALEO, F, 16}}},
        {{{CASTFORM, F, 18}, {NATU, F, 11}, {WAILMER, F, 5}, {METANG, N, 11}, {SHELGON, M, 21}, {MIGHTYENA, M, 6}}},
    }},
    //  Easy
    {{
        {{{PICHU, M, 8}, {MAKUHITA, M, 12}, {POOCHYENA, M, 1}, {DUSKULL, F, 23}, {SEEDOT, F, 15}, {ZIGZAGOON, F, 11}}},
        {{{MARILL, F, 19}, {ZUBAT, M, 22}, {BARBOACH, M, 16}, {SLUGMA, F, 18}, {LEDYBA, M, 3}, {SKITTY, F, 8}}},
        {{{WYNAUT, M, 9}, {SWINUB, F, 21}, {SENTRET, M, 2}, {HOOTHOOT, F, 23}, {KIRLIA, F, 22}, {WINGULL, F, 3}}},
        {{{JIGGLYPUFF, F, 13}, {MEDITITE, M, 12}, {SPHEAL, M, 10}, {MAREEP, F, 17}, {GEODUDE, M, 19}, {SPINARAK, M, 0}}},
        {{{ELECTRIKE, M, 15}, {VULPIX, F, 5}, {SLAKOTH, M, 7}, {PINECO, M, 2}, {SHUPPET, F, 18}, {HORSEA, M, 24}}},
        {{{SHROOMISH, M, 22}, {WHISMUR, F, 1}, {SNORUNT, F, 17}, {SURSKIT, F, 14}, {PIKACHU, M, 0}, {SANDSHREW, F, 6}}},
        {{{CYNDAQUIL, M, 20}, {ABRA, M, 10}, {DODUO, F, 11}, {MACHOP, M, 2}, {TOTODILE, M, 6}, {SWABLU, F, 17}}},
        {{{SPOINK, F, 14}, {GRIMER, M, 0}, {NINCADA, M, 12}, {ARON, F, 1}, {LUVDISC, F, 9}, {HOUNDOUR, M, 2}}},
    }},
}};

//  Two trainers come back after the story if their Shadow Pokemon was not snagged
//  before, and then it is made without the others before it (CoSearch).
const std::vector<Shadow>& shadows(){
    static const std::vector<Shadow> SHADOWS{
        {{"absol", "Absol", 48, ColosseumPlace::AFTER_BATTLES, 4, true, false}, ABSOL, {}, false, {}},
        {{"aipom", "Aipom", 43, ColosseumPlace::QUIET, 4, false, false}, AIPOM, {}, false, {}},
        {{"ariados", "Ariados", 43, ColosseumPlace::NOISY, 4, false, false}, ARIADOS, {}, false, {}},
        {{"bayleef", "Bayleef", 30, ColosseumPlace::QUIET, 4, false, false}, BAYLEEF, {}, false, {}},
        {{"croconaw", "Croconaw", 30, ColosseumPlace::QUIET, 4, false, false}, CROCONAW, {}, false, {}},
        {{"delibird", "Delibird", 45, ColosseumPlace::QUIET, 4, false, false}, DELIBIRD, {}, false, {}},
        {{"dunsparce", "Dunsparce", 33, ColosseumPlace::QUIET, 4, true, false}, DUNSPARCE, {}, false, {}},
        {{"entei", "Entei", 40, ColosseumPlace::QUIET, 4, true, false}, ENTEI, {}, false, {}},
        {{"flaaffy", "Flaaffy", 30, ColosseumPlace::NOISY, 4, false, false}, FLAAFFY, {}, false, {}},
        {{"forretress", "Forretress", 43, ColosseumPlace::QUIET, 4, false, false}, FORRETRESS, {}, false, {}},
        {{"furret", "Furret", 33, ColosseumPlace::NOISY, 4, false, false}, FURRET, {}, false, {}},
        {{"gligar", "Gligar", 43, ColosseumPlace::QUIET, 4, true, false}, GLIGAR, {{TEDDIURSA, M, 12}, {JIGGLYPUFF, F, 6}, {SHROOMISH, M, 18}}, false, {}},
        {{"granbull", "Granbull", 43, ColosseumPlace::NOISY, 4, false, false}, GRANBULL, {}, false, {}},
        {{"heracross", "Heracross", 45, ColosseumPlace::QUIET, 4, false, false}, HERACROSS, {{MASQUERAIN, M, 0}, {ARIADOS, F, 0}}, false, {}},
        {{"heracross-after-story", "Heracross (after the story)", 45, ColosseumPlace::QUIET, 4, false, false}, HERACROSS, {}, false, {}},
        {{"hitmontop", "Hitmontop", 38, ColosseumPlace::QUIET, 4, false, false}, HITMONTOP, {}, false, {}},
        {{"houndoom", "Houndoom", 48, ColosseumPlace::AFTER_BATTLES, 4, false, false}, HOUNDOOM, {}, false, {}},
        {{"ledian", "Ledian", 40, ColosseumPlace::QUIET, 4, false, false}, LEDIAN, {}, false, {}},
        {{"makuhita", "Makuhita", 30, ColosseumPlace::AFTER_BATTLES, 4, false, false}, MAKUHITA, {{DUSKULL, M, 24}, {SPINARAK, F, 0}}, false, {}},
        {{"mantine", "Mantine", 33, ColosseumPlace::QUIET, 4, false, false}, MANTINE, {}, false, {}},
        {{"mareep", "Mareep", 37, ColosseumPlace::QUIET, 4, false, true}, MAREEP, {{SKITTY, F, 4}, {QWILFISH, F, 10}, {DUSKULL, F, 12}}, true, {MAREEP, F, 16}},
        {{"meditite", "Meditite", 33, ColosseumPlace::NOISY, 4, false, false}, MEDITITE, {}, false, {}},
        {{"metagross", "Metagross", 50, ColosseumPlace::AFTER_BATTLES, 4, false, false}, METAGROSS, {}, false, {}},
        {{"miltank", "Miltank", 48, ColosseumPlace::QUIET, 4, true, false}, MILTANK, {}, false, {}},
        {{"misdreavus", "Misdreavus", 30, ColosseumPlace::NOISY, 4, false, false}, MISDREAVUS, {}, false, {}},
        {{"murkrow", "Murkrow", 43, ColosseumPlace::QUIET, 4, false, false}, MURKROW, {{CARVANHA, M, 6}, {NUZLEAF, F, 12}, {HOUNDOUR, M, 18}}, false, {}},
        {{"murkrow-after-story", "Murkrow (after the story)", 43, ColosseumPlace::QUIET, 4, false, false}, MURKROW, {}, false, {}},
        {{"noctowl", "Noctowl", 30, ColosseumPlace::NOISY, 4, false, false}, NOCTOWL, {}, false, {}},
        {{"piloswine", "Piloswine", 43, ColosseumPlace::QUIET, 4, true, false}, PILOSWINE, {}, false, {}},
        {{"quagsire", "Quagsire", 30, ColosseumPlace::NOISY, 4, false, false}, QUAGSIRE, {}, false, {}},
        {{"quilava", "Quilava", 30, ColosseumPlace::QUIET, 4, false, false}, QUILAVA, {}, false, {}},
        {{"qwilfish", "Qwilfish", 33, ColosseumPlace::NOISY, 4, false, false}, QWILFISH, {}, false, {}},
        {{"raikou", "Raikou", 40, ColosseumPlace::NOISY, 4, false, false}, RAIKOU, {}, false, {}},
        {{"remoraid", "Remoraid", 20, ColosseumPlace::QUIET, 4, true, false}, REMORAID, {}, false, {}},
        {{"scizor", "Scizor", 50, ColosseumPlace::QUIET, 4, false, true}, SCIZOR, {{MURKROW, F, 13}, {CLAYDOL, N, 2}, {STEELIX, M, 3}}, true, {SCIZOR, M, 11}},
        {{"shuckle", "Shuckle", 45, ColosseumPlace::AFTER_BATTLES, 4, false, false}, SHUCKLE, {}, false, {}},
        {{"skarmory", "Skarmory", 47, ColosseumPlace::QUIET, 4, false, false}, SKARMORY, {}, false, {}},
        {{"skiploom", "Skiploom", 30, ColosseumPlace::NOISY, 4, false, false}, SKIPLOOM, {}, false, {}},
        {{"slugma", "Slugma", 30, ColosseumPlace::NOISY, 4, false, false}, SLUGMA, {}, false, {}},
        {{"smeargle", "Smeargle", 45, ColosseumPlace::QUIET, 4, false, false}, SMEARGLE, {}, false, {}},
        {{"sneasel", "Sneasel", 43, ColosseumPlace::QUIET, 4, true, false}, SNEASEL, {}, false, {}},
        {{"stantler", "Stantler", 43, ColosseumPlace::QUIET, 4, true, false}, STANTLER, {}, false, {}},
        {{"sudowoodo", "Sudowoodo", 35, ColosseumPlace::QUIET, 4, false, false}, SUDOWOODO, {}, false, {}},
        {{"suicune", "Suicune", 40, ColosseumPlace::QUIET, 4, false, false}, SUICUNE, {}, false, {}},
        {{"sunflora", "Sunflora", 45, ColosseumPlace::QUIET, 4, false, false}, SUNFLORA, {}, false, {}},
        {{"swablu", "Swablu", 33, ColosseumPlace::NOISY, 4, false, false}, SWABLU, {}, false, {}},
        {{"togepi", "Togepi", 20, ColosseumPlace::QUIET, 4, false, true}, TOGEPI, {{SABLEYE, M, 23}, {GRIMER, M, 8}, {GULPIN, M, 24}}, true, {TOGEPI, F, 22}},
        {{"togetic", "Togetic", 20, ColosseumPlace::QUIET, 4, false, false}, TOGETIC, {}, false, {}},
        {{"tropius", "Tropius", 49, ColosseumPlace::AFTER_BATTLES, 4, false, false}, TROPIUS, {}, false, {}},
        {{"tyranitar", "Tyranitar", 55, ColosseumPlace::QUIET, 15434, true, false}, TYRANITAR, {}, false, {}},
        {{"ursaring", "Ursaring", 45, ColosseumPlace::QUIET, 4, false, false}, URSARING, {{MACHOKE, F, 20}, {MARSHTOMP, M, 16}, {SHIFTRY, F, 21}}, false, {}},
        {{"vibrava", "Vibrava", 43, ColosseumPlace::NOISY, 4, false, false}, VIBRAVA, {}, false, {}},
        {{"yanma", "Yanma", 33, ColosseumPlace::QUIET, 5, true, false}, YANMA, {}, false, {}},
    };
    return SHADOWS;
}

struct Slot{
    uint8_t species = 0;
    int level = 0;
    Want gender = N;
    int nature = -1;            //  -1: any.
    bool no_ivs = false;
};

int gender_of(uint32_t pid, uint32_t female_below){
    if (female_below == GENDERLESS){
        return 0;
    }
    return (pid & 0xff) < female_below ? 2 : 1;
}

bool allowed(uint32_t pid, uint32_t female_below, Want gender, int nature){
    if (nature >= 0 && (int)(pid % 25) != nature){
        return false;
    }
    return gender == N || gender_of(pid, female_below) == (int)gender;
}

//  The order in which the games of the GameCube make a Pokemon.
struct RawPokemon{
    uint32_t pid;
    uint32_t ivs1;
    uint32_t ivs2;
    uint32_t ability;
};
RawPokemon make_raw(uint32_t& state, uint32_t female_below, Want gender, int nature, uint32_t trainer){
    RawPokemon ret;
    //  A PID that is not used.
    next_number(state);
    next_number(state);
    ret.ivs1 = next_number(state);
    ret.ivs2 = next_number(state);
    ret.ability = next_number(state) & 1;
    while (true){
        const uint32_t high = next_number(state);
        const uint32_t low = next_number(state);
        ret.pid = (high << 16) | low;
        if (allowed(ret.pid, female_below, gender, nature) && !near_miss(ret.pid, trainer)){
            return ret;
        }
    }
}
void skip(uint32_t& state, const Lock& lock, uint32_t trainer){
    make_raw(state, SPECIES_DATA[lock.species].female_below, lock.gender, lock.nature, trainer);
}

XdStats stats_of(const XdStats& base, const XdStats& ivs, int nature, int level){
    //  Attack, Defense, Speed, Sp. Atk, Sp. Def: the order of the natures.
    static constexpr size_t ORDER[5] = {1, 2, 5, 3, 4};
    XdStats ret;
    ret[0] = (ivs[0] + 2 * base[0]) * level / 100 + 10 + level;
    for (size_t c = 1; c < 6; c++){
        ret[c] = (ivs[c] + 2 * base[c]) * level / 100 + 5;
    }
    const size_t up = ORDER[nature / 5];
    const size_t down = ORDER[nature % 5];
    if (up != down){
        ret[up] = ret[up] * 110 / 100;
        ret[down] = ret[down] * 90 / 100;
    }
    return ret;
}

ColosseumPokemon make_pokemon(uint32_t& state, const Slot& slot, uint32_t trainer){
    const SpeciesData& species = SPECIES_DATA[slot.species];
    const RawPokemon raw = make_raw(state, species.female_below, slot.gender, slot.nature, trainer);
    ColosseumPokemon ret;
    ret.pid = raw.pid;
    ret.nature = (int)(raw.pid % 25);
    ret.gender = gender_of(raw.pid, species.female_below);
    ret.ability = (int)raw.ability;
    if (!slot.no_ivs){
        ret.ivs = {{
            (int)(raw.ivs1 & 31), (int)((raw.ivs1 >> 5) & 31), (int)((raw.ivs1 >> 10) & 31),
            (int)((raw.ivs2 >> 5) & 31), (int)((raw.ivs2 >> 10) & 31), (int)(raw.ivs2 & 31),
        }};
    }
    ret.stats = stats_of(species.base, ret.ivs, ret.nature, slot.level);
    return ret;
}

}   //  namespace


//
//  Battle Now
//

const std::string& colosseum_rank_name(ColosseumRank rank){
    static const std::array<std::string, COLOSSEUM_RANKS> NAMES{"Ultimate", "Hard", "Normal", "Easy"};
    return NAMES[(size_t)rank];
}

const std::array<std::string, 3>& colosseum_trainers(){
    static const std::array<std::string, 3> NAMES{"Wes", "Seth", "Thomas"};
    return NAMES;
}

std::array<std::string, 6> colosseum_team(ColosseumRank rank, int team){
    std::array<std::string, 6> ret;
    for (size_t c = 0; c < ret.size(); c++){
        ret[c] = SPECIES_DATA[RENTAL_TEAMS[(size_t)rank][(size_t)team][c].species].name;
    }
    return ret;
}

std::string colosseum_team_text(ColosseumRank rank, const ColosseumTeam& team){
    std::string ret = colosseum_trainers()[(size_t)team.trainer] + " with ";
    const std::array<std::string, 6> names = colosseum_team(rank, team.team);
    for (size_t c = 0; c < names.size(); c++){
        ret += (c == 0 ? "" : ", ") + names[c];
    }
    return ret;
}
std::string colosseum_team_short(ColosseumRank rank, const ColosseumTeam& team){
    return colosseum_trainers()[(size_t)team.trainer] + " " + colosseum_team(rank, team.team)[0];
}

ColosseumRoll colosseum_roll(uint32_t state, ColosseumRank rank){
    const auto& teams = RENTAL_TEAMS[(size_t)rank];
    const uint32_t start = state;
    ColosseumRoll ret;

    ret.opponent = (int)(next_number(state) & 7);
    do{
        ret.seen.team = (int)(next_number(state) & 7);
    }while (ret.seen.team == ret.opponent);

    uint32_t trainer = next_number(state);
    trainer ^= next_number(state);
    for (const Lock& lock : teams[(size_t)ret.opponent]){
        skip(state, lock, trainer);
    }

    ret.seen.trainer = (int)(next_number(state) % 3);
    trainer = next_number(state);
    trainer ^= next_number(state);
    for (const Lock& lock : teams[(size_t)ret.seen.team]){
        skip(state, lock, trainer);
    }

    ret.end = state;
    ret.steps = xd_rng_steps(start, state);
    return ret;
}


namespace{

//  The words of a text, in small letters. A digit that looks like a letter is
//  taken for that letter.
std::vector<std::string> words_of(const std::string& text){
    std::vector<std::string> ret(1);
    for (char ch : text){
        if (ch >= 'A' && ch <= 'Z'){
            ch = (char)(ch - 'A' + 'a');
        }
        switch (ch){
        case '0':   ch = 'o'; break;
        case '5':   ch = 's'; break;
        case '1':   ch = 'l'; break;
        default:    break;
        }
        if (ch >= 'a' && ch <= 'z'){
            ret.back() += ch;
        }else if (!ret.back().empty()){
            ret.emplace_back();
        }
    }
    if (ret.back().empty()){
        ret.pop_back();
    }
    return ret;
}

//  One letter was read as another one, at most.
bool nearly(const std::string& word, const std::string& name){
    if (word.size() != name.size()){
        return false;
    }
    size_t wrong = 0;
    for (size_t c = 0; c < word.size(); c++){
        wrong += word[c] != name[c];
    }
    return wrong <= 1;
}

//  0 to 2, -1: none, -2: more than one.
int trainer_in(const std::string& text){
    static const std::vector<std::string> NAMES{"wes", "seth", "thomas"};
    int ret = -1;
    for (const std::string& word : words_of(text)){
        for (size_t c = 0; c < NAMES.size(); c++){
            //  "Wes's" without the sign is "wess". And only the longest name may
            //  have a wrong letter.
            if (word == NAMES[c] || word == NAMES[c] + "s" || (c == 2 && nearly(word, NAMES[c]))){
                if (ret >= 0 && ret != (int)c){
                    return -2;
                }
                ret = (int)c;
            }
        }
    }
    return ret;
}

//  How many of the names of each team are in the text.
std::array<int, 8> teams_in(const std::string& text, ColosseumRank rank, bool only_first){
    static const std::vector<std::u32string> NAMES = []{
        std::vector<std::u32string> ret;
        for (const SpeciesData& species : SPECIES_DATA){
            ret.emplace_back(OCR::normalize_utf32(species.name));
        }
        return ret;
    }();
    const std::u32string letters = OCR::normalize_utf32(text);
    std::array<int, 8> ret{};
    for (size_t team = 0; team < ret.size(); team++){
        for (const Lock& lock : RENTAL_TEAMS[(size_t)rank][team]){
            ret[team] += count_words(letters, NAMES[lock.species]) > 0;
            if (only_first){
                break;
            }
        }
    }
    return ret;
}

}   //  namespace

ColosseumTeamRead colosseum_read_team(const std::string& text, ColosseumRank rank){
    ColosseumTeamRead ret;
    ret.trainer = std::max(trainer_in(text), -1);
    const std::array<int, 8> names = teams_in(text, rank, false);
    const size_t best = (size_t)(std::max_element(names.begin(), names.end()) - names.begin());
    int others = 0;
    for (size_t c = 0; c < names.size(); c++){
        others += c == best ? 0 : names[c];
    }
    ret.names = names[best];
    if (names[best] >= 2 && (others == 0 || (names[best] >= 5 && others == 1))){
        ret.team = (int)best;
    }
    return ret;
}

std::string colosseum_typed_teams(std::vector<ColosseumTeam>& teams, const std::string& typed){
    teams.clear();
    std::vector<std::string> parts(1);
    for (char ch : typed){
        if (ch == ',' || ch == ';' || ch == '\n' || ch == '/'){
            parts.emplace_back();
        }else{
            parts.back() += ch;
        }
    }
    for (std::string& part : parts){
        if (words_of(part).empty()){
            continue;
        }
        part.erase(0, part.find_first_not_of(' '));
        ColosseumTeam team;
        team.trainer = trainer_in(part);
        if (team.trainer < 0){
            return "\"" + part + "\" does not have one trainer: Wes, Seth or Thomas.";
        }
        const std::array<int, 8> names = teams_in(part, ColosseumRank::ULTIMATE, false);
        if (std::count_if(names.begin(), names.end(), [](int count){ return count > 0; }) != 1){
            return "\"" + part + "\" does not have a Pokemon of one team of Ultimate.";
        }
        team.team = (int)(std::max_element(names.begin(), names.end()) - names.begin());
        teams.emplace_back(team);
    }
    return "";
}


//
//  Finding the state
//

namespace{

//  Teams that end on the same state have the same future, and only one state in
//  seven is the end of a team at all. So the circle is walked from the back to
//  the front, and for every place it is remembered where each of the eight teams
//  would end if it began there: for the last Pokemon of the team that follows
//  from the PID at this place, or is the same as two places further; and for the
//  Pokemon before it from the one after it. Then one look at a team is a few
//  lookups instead of a thousand steps.
//
//  Left out here: the one time in eight thousand in which a Pokemon is made again
//  because it would have been shiny. What is found is checked with
//  colosseum_roll(), and after such a team the ones that follow still fit.
class TeamWalk{
public:
    static constexpr size_t POKEMON = 48;

    //  By nature and by the group of the lowest byte of the PID: is it right for
    //  Pokemon "slot * 8 + team"? 0xffff if it is.
    struct Tables{
        std::array<std::array<std::array<uint16_t, POKEMON>, 5>, 25> right{};
        //  The same of the last Pokemon only, as a bit for each team.
        std::array<std::array<uint8_t, 5>, 25> last{};
        std::array<uint8_t, 256> group{};

        Tables(){
            static constexpr std::array<uint32_t, 5> LIMITS{0x1F, 0x3F, 0x7F, 0xBF, 0x100};
            for (uint32_t low = 0; low < 256; low++){
                group[low] = (uint8_t)(std::upper_bound(LIMITS.begin(), LIMITS.end(), low) - LIMITS.begin());
            }
            for (size_t team = 0; team < 8; team++){
                for (size_t slot = 0; slot < 6; slot++){
                    const Lock& lock = RENTAL_TEAMS[0][team][slot];
                    for (uint32_t part = 0; part < 5; part++){
                        const uint32_t low = part == 0 ? 0 : LIMITS[part - 1];
                        if (allowed(low, SPECIES_DATA[lock.species].female_below, lock.gender, -1)){
                            right[(size_t)lock.nature][part][slot * 8 + team] = 0xffff;
                            if (slot == 5){
                                last[(size_t)lock.nature][part] |= (uint8_t)(1 << team);
                            }
                        }
                    }
                }
            }
        }
    };

    TeamWalk(const std::vector<ColosseumTeam>& teams, size_t fewest)
        : m_numbers(RING)
        , m_ends(RING)
        , m_fits(RING)
        , m_top((uint32_t)1 << (teams.size() - 1))
        , m_report(0)
    {
        for (size_t c = 0; c < teams.size(); c++){
            m_codes[(size_t)(teams[c].trainer * 8 + teams[c].team)] |= (uint32_t)1 << c;
            if (c >= 1 && teams.size() - c + 1 >= fewest){
                m_report |= (uint32_t)1 << c;
                m_before[(size_t)teams[c - 1].team] |= (uint32_t)1 << c;
            }
        }
    }

    //  Adds the states on these places of the circle that are the end of one
    //  team and from which the following ones fit.
    void walk(uint32_t first, uint32_t count, std::vector<uint32_t>& found){
        static const Tables TABLES;
        //  Backwards: the multiplier's inverse.
        static const uint32_t BACK_ADD = xd_rng_advance(0, 0xffffffff);
        static const uint32_t BACK_MULTIPLY = xd_rng_advance(1, 0xffffffff) - BACK_ADD;

        uint32_t place = first + count + AHEAD;
        uint32_t state = xd_rng_advance(0, place + 1);
        uint32_t after = state >> 16;
        std::fill(m_numbers.begin(), m_numbers.end(), (uint16_t)0);
        std::memset(m_rows, 0, sizeof(m_rows));
        std::fill(m_ends.begin(), m_ends.end(), std::array<uint16_t, 8>{});
        std::fill(m_fits.begin(), m_fits.end(), 0);

        for (uint32_t left = count + AHEAD; left > 0; left--, place--){
            //  "state": on the place after this one.
            const uint32_t state_after = state;
            state = state * BACK_MULTIPLY + BACK_ADD;
            const uint32_t number = state >> 16;
            const uint32_t pid = (number << 16) | after;
            after = number;
            m_numbers[place & MASK] = (uint16_t)number;

            const uint32_t nature = pid % 25;
            const uint32_t group = TABLES.group[pid & 0xff];
            step(
                m_rows[place & 7], m_rows[(place + 2) & 7], m_rows[(place + 7) & 7] + 8,
                TABLES.right[nature][group].data()
            );
            //  What the last Pokemon of a team finds "after it": the place itself.
            std::fill_n(m_rows[place & 7] + POKEMON, 8, (uint16_t)(place - 6));
            std::memcpy(m_ends[place & MASK].data(), m_rows[place & 7], sizeof(m_ends[0]));

            const uint32_t last = TABLES.last[nature][group];
            if (last == 0){
                continue;
            }
            const uint32_t fits = fits_from(place + 1);
            m_fits[(place + 1) & MASK] = fits;
            if ((fits & m_report) && left <= count){
                uint32_t wanted = 0;
                for (uint32_t bits = last; bits != 0; bits &= bits - 1){
                    wanted |= m_before[(size_t)std::countr_zero(bits)];
                }
                if (fits & wanted){
                    found.emplace_back(state_after);
                }
            }
        }
    }

private:
    //  Where does a team end when the PIDs of each of its Pokemon are tried from
    //  this place on? "same": two places further. "next": for the Pokemon after
    //  it, which begins seven places further. No branches: this is most of the
    //  work, and compilers do eight of them at once.
    static void step(
        uint16_t* __restrict row, const uint16_t* __restrict same,
        const uint16_t* __restrict next, const uint16_t* __restrict right
    ){
        for (size_t c = 0; c < POKEMON; c++){
            row[c] = (uint16_t)((next[c] & right[c]) | (same[c] & ~right[c]));
        }
    }

    //  Bit k: from this place on, all teams from number k to the last one fit.
    uint32_t fits_from(uint32_t place) const{
        const uint32_t opponent = m_numbers[(place + 1) & MASK] & 7;
        uint32_t at = place + 2;
        uint32_t team = m_numbers[at & MASK] & 7;
        while (team == opponent){
            at++;
            team = m_numbers[at & MASK] & 7;
            if (at - place > 100){
                return 0;
            }
        }
        //  Two numbers for the opponent, then six Pokemon: the first PID that
        //  counts begins six numbers after the place before them.
        const uint32_t middle = end_of(at + 2, opponent);
        const uint32_t trainer = m_numbers[(middle + 1) & MASK] % 3;
        const uint32_t codes = m_codes[trainer * 8 + team];
        if (codes == 0){
            return 0;
        }
        const uint32_t end = end_of(middle + 3, team);
        return codes & ((m_fits[end & MASK] >> 1) | m_top);
    }
    uint32_t end_of(uint32_t place, uint32_t team) const{
        const uint16_t end = m_ends[(place + 6) & MASK][team];
        return place + (uint16_t)(end - (uint16_t)place);
    }

private:
    //  The longest team that was seen in tests took 6000 steps.
    static constexpr uint32_t RING = 0x4000;
    static constexpr uint32_t MASK = RING - 1;
    //  Sixteen teams of 1100 steps, and room.
    static constexpr uint32_t AHEAD = 0x7000;

    std::vector<uint16_t> m_numbers;
    std::vector<std::array<uint16_t, 8>> m_ends;
    std::vector<uint32_t> m_fits;
    uint16_t m_rows[8][POKEMON + 8];

    std::array<uint32_t, 24> m_codes{};
    std::array<uint32_t, 8> m_before{};
    uint32_t m_top;
    uint32_t m_report;
};

//  How many of the last teams fit when this is the state after one of them?
ColosseumFound check_found(const std::vector<ColosseumTeam>& teams, size_t fewest, uint32_t state){
    static const Jump BACK(0xffffffff);
    //  The state may be in front of any of them: the longest way first.
    for (size_t from = 1; from < teams.size() && teams.size() - from + 1 >= fewest; from++){
        uint32_t end = state;
        size_t c = from;
        for (; c < teams.size(); c++){
            const ColosseumRoll roll = colosseum_roll(end);
            if (roll.seen != teams[c]){
                break;
            }
            end = roll.end;
        }
        if (c < teams.size()){
            continue;
        }
        //  Is there a state from which the team before it ends here?
        uint32_t start = state;
        for (uint32_t steps = 1; steps < 12000; steps++){
            start = BACK(start);
            const ColosseumRoll roll = colosseum_roll(start);
            if (roll.end == state && roll.seen == teams[from - 1]){
                return {end, teams.size() - from + 1};
            }
        }
        if (teams.size() - from >= fewest){
            return {end, teams.size() - from};
        }
    }
    return {};
}

}   //  namespace

ColosseumStates colosseum_find_state(
    const std::vector<ColosseumTeam>& teams,
    const OrreSearchProgress& progress, size_t threads,
    std::optional<std::pair<uint32_t, uint32_t>> part
){
    if (teams.size() < 2 || teams.size() > COLOSSEUM_MOST_TEAMS){
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "The search needs 2 to 16 teams.");
    }
    const size_t fewest = std::min(teams.size(), COLOSSEUM_FEWEST_TEAMS);
    const uint32_t first = part ? part->first : 0;
    const uint32_t pieces = part ? part->second : COLOSSEUM_PIECES;
    constexpr uint32_t SIZE = (uint32_t)(((uint64_t)1 << 32) / COLOSSEUM_PIECES);

    //  orre_search_blocks() has 65536 blocks: one in sixteen does a piece.
    constexpr uint32_t EVERY = 0x10000 / COLOSSEUM_PIECES;
    const OrreSeeds seeds = orre_search_blocks(
        [&](uint16_t block, std::vector<uint32_t>& found){
            if (block % EVERY != 0 || block / EVERY >= pieces){
                return;
            }
            TeamWalk(teams, fewest).walk((first + block / EVERY) * SIZE, SIZE, found);
        },
        progress, 100000, threads
    );

    ColosseumStates ret;
    ret.complete = seeds.complete;
    if (!ret.complete){
        return ret;
    }
    std::map<uint32_t, size_t> states;
    for (uint32_t seed : seeds.seeds){
        const ColosseumFound found = check_found(teams, fewest, seed);
        if (found.fits > 0){
            size_t& fits = states[found.state];
            fits = std::max(fits, found.fits);
        }
    }
    for (const auto& [state, fits] : states){
        ret.states.emplace_back(ColosseumFound{state, fits});
    }
    std::stable_sort(ret.states.begin(), ret.states.end(), [](const ColosseumFound& a, const ColosseumFound& b){
        return a.fits > b.fits;
    });
    return ret;
}


//
//  Pokemon
//

bool ColosseumPokemon::shiny(uint16_t trainer_id, uint16_t secret_id) const{
    return near_miss(pid, (uint32_t)(trainer_id ^ secret_id));
}
std::string ColosseumPokemon::to_str() const{
    std::string ret = xd_nature_names()[(size_t)nature];
    if (gender != 0){
        ret += gender == 1 ? ", male" : ", female";
    }
    ret += ", IVs ";
    for (size_t c = 0; c < ivs.size(); c++){
        ret += (c == 0 ? "" : "/") + std::to_string(ivs[c]);
    }
    return ret;
}

bool ColosseumWish::fits(const ColosseumPokemon& pokemon) const{
    if (nature >= 0 && pokemon.nature != nature){
        return false;
    }
    for (size_t c = 0; c < min_ivs.size(); c++){
        if (pokemon.ivs[c] < min_ivs[c]){
            return false;
        }
    }
    return true;
}

bool colosseum_typed_numbers(XdStats& numbers, const std::string& typed, int empty){
    numbers.fill(empty);
    size_t count = 0;
    bool in_number = false;
    for (char ch : typed){
        if (ch >= '0' && ch <= '9'){
            if (!in_number){
                if (count == numbers.size()){
                    return false;
                }
                numbers[count] = 0;
                count++;
            }
            in_number = true;
            int& number = numbers[count - 1];
            number = number * 10 + (ch - '0');
            if (number > 999){
                return false;
            }
        }else{
            in_number = false;
            if (ch != ' ' && ch != '/' && ch != ',' && ch != ';' && ch != '-'){
                return false;
            }
        }
    }
    return count == 0 || count == numbers.size();
}


//
//  A new game
//

ColosseumNewGame colosseum_new_game(uint32_t state){
    static const Jump BEFORE(BEFORE_TRAINER_ID);
    ColosseumNewGame ret;
    state = BEFORE(state);
    ret.trainer_id = (uint16_t)next_number(state);
    ret.secret_id = (uint16_t)next_number(state);
    const uint32_t trainer = (uint32_t)(ret.trainer_id ^ ret.secret_id);
    ret.umbreon = make_pokemon(state, {UMBREON, UMBREON_LEVEL, M, -1, false}, trainer);
    ret.espeon = make_pokemon(state, {ESPEON, ESPEON_LEVEL, M, -1, false}, trainer);
    return ret;
}

uint32_t colosseum_name_screen_step(uint32_t state){
    static const Jump FOUR(4);
    return next_number(state) < NAME_JUMP_BELOW ? FOUR(state) : state;
}

bool colosseum_name_screen_reaches(uint32_t state){
    static const Jump BACK_ONE(0u - 1);
    static const Jump BACK_FOUR(0u - 4);
    static const Jump BACK_FIVE(0u - 5);
    //  Backwards over all ways into this state. Each one either stops or gets
    //  longer; a way of this length can be walked from anywhere.
    std::vector<uint32_t> ways{state};
    for (int c = 0; c < 100 && !ways.empty(); c++){
        std::vector<uint32_t> longer;
        for (uint32_t at : ways){
            //  One step: with the number that is in this state itself.
            if ((at >> 16) >= NAME_JUMP_BELOW){
                longer.emplace_back(BACK_ONE(at));
            }
            //  Five: the small number was the first of them.
            if ((BACK_FOUR(at) >> 16) < NAME_JUMP_BELOW){
                longer.emplace_back(BACK_FIVE(at));
            }
        }
        std::sort(longer.begin(), longer.end());
        longer.erase(std::unique(longer.begin(), longer.end()), longer.end());
        ways = std::move(longer);
    }
    return !ways.empty();
}

bool ColosseumNewGameWish::fits(const ColosseumNewGame& game) const{
    //  (The list last: it can be long.)
    return umbreon.fits(game.umbreon) && espeon.fits(game.espeon) && (
        trainer_ids.empty() || std::find(trainer_ids.begin(), trainer_ids.end(), game.trainer_id) != trainer_ids.end()
    );
}

bool ColosseumStarterSeen::known() const{
    return nature >= 0 || std::any_of(numbers.begin(), numbers.end(), [](int number){ return number >= 0; });
}
bool ColosseumStarterSeen::fits(const ColosseumPokemon& pokemon) const{
    if (nature >= 0 && pokemon.nature != nature){
        return false;
    }
    const XdStats& real = numbers_are_ivs ? pokemon.ivs : pokemon.stats;
    for (size_t c = 0; c < numbers.size(); c++){
        if (numbers[c] >= 0 && numbers[c] != real[c]){
            return false;
        }
    }
    return true;
}

std::vector<ColosseumNewGame> colosseum_secret_ids(
    uint16_t trainer_id, const ColosseumStarterSeen& umbreon, const ColosseumStarterSeen& espeon
){
    static const Jump BACK(0u - (BEFORE_TRAINER_ID + 1));
    std::vector<ColosseumNewGame> ret;
    for (uint32_t low = 0; low < 0x10000; low++){
        const uint32_t state = BACK(((uint32_t)trainer_id << 16) | low);
        const ColosseumNewGame game = colosseum_new_game(state);
        if (umbreon.fits(game.umbreon) && espeon.fits(game.espeon) && colosseum_name_screen_reaches(state)){
            ret.emplace_back(game);
        }
    }
    std::sort(ret.begin(), ret.end(), [](const ColosseumNewGame& a, const ColosseumNewGame& b){
        return a.secret_id < b.secret_id;
    });
    return ret;
}


//
//  Shadow Pokemon, and the one that is traded
//

const std::vector<ColosseumTarget>& colosseum_targets(){
    static const std::vector<ColosseumTarget> TARGETS = []{
        std::vector<ColosseumTarget> ret;
        for (const Shadow& shadow : shadows()){
            ret.emplace_back(shadow.target);
        }
        ColosseumTarget trade;
        trade.slug = TRADE_SLUG;
        trade.name = "Plusle (trade)";
        trade.level = TRADE_LEVEL;
        trade.trade = true;
        ret.emplace_back(std::move(trade));
        return ret;
    }();
    return TARGETS;
}

const ColosseumTarget& colosseum_target(const std::string& slug){
    for (const ColosseumTarget& target : colosseum_targets()){
        if (target.slug == slug){
            return target;
        }
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "There is no such target: " + slug);
}

namespace{

//  Makes one of them, for many states in a row.
class TargetMaker{
public:
    explicit TargetMaker(const std::string& slug){
        for (const Shadow& shadow : shadows()){
            if (shadow.target.slug == slug){
                m_shadow = &shadow;
                m_slot = {(uint8_t)shadow.species, shadow.target.level, N, -1, false};
                if (shadow.fixed){
                    m_slot.gender = shadow.lock.gender;
                    m_slot.nature = shadow.lock.nature;
                    m_slot.no_ivs = true;
                }
                return;
            }
        }
        if (slug != TRADE_SLUG){
            throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "There is no such target: " + slug);
        }
        m_slot = {PLUSLE, TRADE_LEVEL, N, -1, false};
    }

    ColosseumPokemon operator()(uint32_t state) const{
        if (m_shadow == nullptr){
            return make_pokemon(state, m_slot, TRADE_TRAINER_ID);
        }
        //  The trainer's own two IDs: his Pokemon are never shiny for him.
        uint32_t trainer = next_number(state);
        trainer ^= next_number(state);
        for (const Lock& lock : m_shadow->before){
            skip(state, lock, trainer);
        }
        return make_pokemon(state, m_slot, trainer);
    }

private:
    const Shadow* m_shadow = nullptr;
    Slot m_slot;
};

}   //  namespace

ColosseumPokemon colosseum_target_pokemon(const std::string& slug, uint32_t state){
    return TargetMaker(slug)(state);
}


//
//  The way to a wanted state
//

uint32_t colosseum_snag_list(uint32_t state){
    static const Jump FIVE(5);
    state = FIVE(state);
    //  A Pokemon for the trainer 00000/00000: made again, twice at most, when it
    //  is shiny.
    for (int c = 0; c < 3; c++){
        uint32_t value = next_number(state);
        value ^= next_number(state);
        if (value >= 8){
            break;
        }
    }
    return state;
}

namespace{

//  Steps from here on are looked at one by one. Further away than this from the
//  target, Ultimate is chosen every time.
constexpr uint32_t EXACT_STEPS = 14000;
//  Another try with more room when there is no way.
constexpr uint32_t MORE_EXACT_STEPS = 40000;
//  A team takes about this many steps.
constexpr uint32_t STEPS_PER_LOOK = 1100;
//  The player opens the Snag List by hand.
constexpr double SECONDS_PER_SNAG_LIST = 5;
constexpr int MOST_SNAG_LISTS = 40;
//  So many targets are compared.
constexpr size_t COMPARED_TARGETS = 6;

constexpr uint16_t NO_WAY = 0xffff;

struct Way{
    std::vector<ColosseumRank> looks;
    uint32_t state = 0;
    uint32_t steps = 0;
};

//  All the places that can be reached with looks at teams from "state", up to
//  "length" steps away. "goal(steps)" is what still has to happen there, in
//  seconds, or less than zero: this place is no good. The fastest one.
std::optional<Way> find_way(
    uint32_t state, uint32_t length, double seconds_per_look, size_t most_looks,
    const std::function<double(uint32_t steps)>& goal
){
    struct Place{
        uint16_t looks = NO_WAY;
        uint8_t rank = 0;
        uint32_t from = 0;
    };
    std::vector<Place> places(length + 1);
    places[0].looks = 0;
    std::optional<uint32_t> best;
    double best_time = 0;
    uint32_t at = state;
    for (uint32_t steps = 0; steps <= length; steps++){
        const uint16_t looks = places[steps].looks;
        if (looks != NO_WAY){
            const double rest = goal(steps);
            const double time = rest + seconds_per_look * looks;
            if (rest >= 0 && (!best || time < best_time)){
                best = steps;
                best_time = time;
            }
            for (size_t rank = 0; rank < COLOSSEUM_RANKS && looks < most_looks; rank++){
                const uint32_t next = steps + colosseum_roll(at, (ColosseumRank)rank).steps;
                if (next <= length && looks + 1 < places[next].looks){
                    places[next] = {(uint16_t)(looks + 1), (uint8_t)rank, steps};
                }
            }
        }
        next_number(at);
    }
    if (!best){
        return std::nullopt;
    }
    Way ret;
    ret.steps = *best;
    ret.state = xd_rng_advance(state, *best);
    for (uint32_t steps = *best; steps != 0; steps = places[steps].from){
        ret.looks.emplace_back((ColosseumRank)places[steps].rank);
    }
    std::reverse(ret.looks.begin(), ret.looks.end());
    return ret;
}

//  "goal" gets how far the place is from the target.
std::optional<Way> way_to(
    uint32_t state, uint32_t distance, uint32_t room, double seconds_per_look, size_t most_looks,
    const std::function<double(uint32_t steps_to_target)>& goal
){
    //  The first part of it with Ultimate only.
    Way start;
    start.state = state;
    while (distance - start.steps > room){
        const ColosseumRoll roll = colosseum_roll(start.state);
        start.looks.emplace_back(ColosseumRank::ULTIMATE);
        start.state = roll.end;
        start.steps += roll.steps;
        if (start.looks.size() > most_looks || start.steps > distance){
            return std::nullopt;
        }
    }
    const uint32_t left = distance - start.steps;
    std::optional<Way> rest = find_way(
        start.state, left, seconds_per_look, most_looks - start.looks.size(),
        [&](uint32_t steps){ return goal(left - steps); }
    );
    if (!rest){
        return std::nullopt;
    }
    rest->looks.insert(rest->looks.begin(), start.looks.begin(), start.looks.end());
    rest->steps += start.steps;
    return rest;
}

}   //  namespace

ColosseumPlanner::ColosseumPlanner(size_t most_looks, double seconds_per_look)
    : m_most_looks(std::min<size_t>(most_looks, 60000))
    , m_seconds_per_look(std::max(seconds_per_look, 0.1))
{}

std::optional<ColosseumPlan> ColosseumPlanner::new_game(
    uint32_t state, const ColosseumNewGameWish& wish,
    uint32_t min_steps, uint32_t max_steps, int parity,
    const Alive& alive
) const{
    static const Jump TO_TRAINER_ID(BEFORE_TRAINER_ID + 1);
    std::vector<bool> wanted(0x10000, wish.trainer_ids.empty());
    for (uint16_t id : wish.trainer_ids){
        wanted[id] = true;
    }

    std::optional<ColosseumPlan> best;
    double best_time = 0;
    size_t compared = 0;
    //  A step on the name screen is 1.4 on average.
    const uint32_t name_room = max_steps * 3 / 2 + 200;
    const uint32_t furthest = (uint32_t)m_most_looks * STEPS_PER_LOOK + name_room;

    uint32_t at = state;
    uint32_t trainer = TO_TRAINER_ID(state);
    for (uint32_t distance = 0; distance <= furthest; distance++, next_number(at), next_number(trainer)){
        if (alive && distance % 0x4000 == 0 && !alive()){
            return std::nullopt;
        }
        if (distance < min_steps || !wanted[trainer >> 16]){
            continue;
        }
        const ColosseumNewGame game = colosseum_new_game(at);
        if (!wish.fits(game) || !colosseum_name_screen_reaches(at)){
            continue;
        }
        //  The way to one of them takes a moment.
        if (alive && !alive()){
            return std::nullopt;
        }

        //  From every place before it: after how many steps of the name screen
        //  does it come?
        const uint32_t length = std::min(distance, name_room);
        std::vector<uint32_t> name_steps(length + 1, 0);
        std::vector<bool> on_the_way(length + 1, false);
        on_the_way[0] = true;
        uint32_t before = xd_rng_advance(at, 0u - length);
        std::vector<bool> jumps(length + 1, false);
        for (uint32_t c = length; c > 0; c--){
            jumps[c] = next_number(before) < NAME_JUMP_BELOW;
        }
        for (uint32_t c = 1; c <= length; c++){
            const uint32_t step = jumps[c] ? 5 : 1;
            if (step <= c && on_the_way[c - step]){
                on_the_way[c] = true;
                name_steps[c] = name_steps[c - step] + 1;
            }
        }
        const std::optional<Way> way = way_to(
            state, distance, name_room + EXACT_STEPS, m_seconds_per_look, m_most_looks,
            [&](uint32_t steps_to_target) -> double{
                if (steps_to_target > length || !on_the_way[steps_to_target]){
                    return -1;
                }
                const uint32_t steps = name_steps[steps_to_target];
                if (steps < min_steps || steps > max_steps || (parity >= 0 && (steps & 1) != (uint32_t)parity)){
                    return -1;
                }
                return (double)steps / COLOSSEUM_NAME_STEPS_PER_SECOND;
            }
        );
        if (!way){
            continue;
        }
        const uint32_t steps = name_steps[distance - way->steps];
        const double time = (double)way->looks.size() * m_seconds_per_look + (double)steps / COLOSSEUM_NAME_STEPS_PER_SECOND;
        if (!best || time < best_time){
            best.emplace();
            best->looks = way->looks;
            best->menu = way->state;
            best->name_steps = steps;
            best->new_game = game;
            best->target = at;
            best_time = time;
        }
        compared++;
        if (compared >= COMPARED_TARGETS){
            break;
        }
    }
    return best;
}

std::optional<ColosseumPlan> ColosseumPlanner::pokemon(
    uint32_t state, const ColosseumTargetWish& wish, int64_t steps,
    const Alive& alive
) const{
    if (wish.shiny && !colosseum_target(wish.slug).can_be_shiny()){
        return std::nullopt;
    }
    const TargetMaker make(wish.slug);
    const uint32_t furthest = (uint32_t)m_most_looks * STEPS_PER_LOOK;

    std::optional<ColosseumPlan> best;
    double best_time = 0;
    size_t compared = 0;
    //  "at": where the Pokemon is made. "distance": to the A on the trainer.
    uint32_t at = xd_rng_advance(state, (uint32_t)steps);
    for (uint32_t distance = 0; distance <= furthest; distance++, next_number(at)){
        if (alive && distance % 0x4000 == 0 && !alive()){
            return std::nullopt;
        }
        const ColosseumPokemon pokemon = make(at);
        if ((wish.shiny && !pokemon.shiny(wish.trainer_id, wish.secret_id)) || !wish.wish.fits(pokemon)){
            continue;
        }
        if (alive && !alive()){
            return std::nullopt;
        }

        //  From every place before it: how often the Snag List has to be opened.
        std::optional<Way> way;
        std::vector<int> lists;
        for (uint32_t room : {EXACT_STEPS, MORE_EXACT_STEPS}){
            const uint32_t length = std::min(distance, (uint32_t)MOST_SNAG_LISTS * 12);
            lists.assign(length + 1, -1);
            lists[0] = 0;
            uint32_t before = xd_rng_advance(at, 0u - (uint32_t)steps - length);
            std::vector<uint32_t> list_steps(length + 1);
            for (uint32_t c = length; c > 0; c--){
                list_steps[c] = xd_rng_steps(before, colosseum_snag_list(before));
                next_number(before);
            }
            for (uint32_t c = 1; c <= length; c++){
                if (list_steps[c] <= c && lists[c - list_steps[c]] >= 0 && lists[c - list_steps[c]] < MOST_SNAG_LISTS){
                    lists[c] = lists[c - list_steps[c]] + 1;
                }
            }
            way = way_to(
                state, distance, room, m_seconds_per_look, m_most_looks,
                [&](uint32_t steps_to_target) -> double{
                    if (steps_to_target > length || lists[steps_to_target] < 0){
                        return -1;
                    }
                    return lists[steps_to_target] * SECONDS_PER_SNAG_LIST;
                }
            );
            if (way || distance <= room){
                break;
            }
        }
        if (!way){
            continue;
        }
        const int snag_list = lists[distance - way->steps];
        const double time = (double)way->looks.size() * m_seconds_per_look + snag_list * SECONDS_PER_SNAG_LIST;
        if (!best || time < best_time){
            best.emplace();
            best->looks = way->looks;
            best->menu = way->state;
            best->snag_list = snag_list;
            best->pokemon = pokemon;
            best->target = at;
            best_time = time;
        }
        compared++;
        if (compared >= COMPARED_TARGETS){
            break;
        }
    }
    return best;
}


//
//  How far off was it?
//

namespace{

void closest_first(std::vector<int>& off){
    std::stable_sort(off.begin(), off.end(), [](int a, int b){ return std::abs(a) < std::abs(b); });
}

}   //  namespace

std::vector<int> colosseum_new_game_off(uint32_t menu, uint32_t name_steps, uint16_t trainer_id, uint32_t range){
    static const Jump TO_TRAINER_ID(BEFORE_TRAINER_ID + 1);
    std::vector<int> ret;
    uint32_t state = menu;
    for (uint32_t steps = 0; steps <= name_steps + range; steps++){
        if (steps + range >= name_steps && (TO_TRAINER_ID(state) >> 16) == trainer_id){
            ret.emplace_back((int)steps - (int)name_steps);
        }
        state = colosseum_name_screen_step(state);
    }
    closest_first(ret);
    return ret;
}

std::vector<int> colosseum_pokemon_off(
    const std::string& slug, uint32_t target, const XdStats& stats, int gender, uint32_t range
){
    const TargetMaker make(slug);
    std::vector<int> ret;
    uint32_t state = xd_rng_advance(target, 0u - range);
    for (int off = -(int)range; off <= (int)range; off++, next_number(state)){
        const ColosseumPokemon pokemon = make(state);
        bool fits = gender < 0 || pokemon.gender == gender;
        for (size_t c = 0; c < stats.size() && fits; c++){
            fits = stats[c] < 0 || stats[c] == pokemon.stats[c];
        }
        if (fits){
            ret.emplace_back(off);
        }
    }
    closest_first(ret);
    return ret;
}


//
//  Tests
//

namespace{

class Checker{
public:
    void operator()(bool condition, const std::string& what){
        if (!condition){
            m_failures += (m_failures.empty() ? "" : "\n") + what;
        }
    }
    UnitTestResult result() const{
        if (m_failures.empty()){
            return true;
        }
        return m_failures;
    }

private:
    std::string m_failures;
};

std::vector<ColosseumTeam> teams_of(const std::vector<int>& codes){
    std::vector<ColosseumTeam> ret;
    for (int code : codes){
        ret.emplace_back(ColosseumTeam{code / 8, code % 8});
    }
    return ret;
}

//  The teams that come after a state.
std::vector<ColosseumTeam> teams_after(uint32_t& state, size_t count){
    std::vector<ColosseumTeam> ret;
    for (size_t c = 0; c < count; c++){
        const ColosseumRoll roll = colosseum_roll(state);
        ret.emplace_back(roll.seen);
        state = roll.end;
    }
    return ret;
}

std::string all_names(ColosseumRank rank, int team){
    std::string ret;
    for (const std::string& name : colosseum_team(rank, team)){
        ret += name + "\n";
    }
    return ret;
}


class Test_PokemonColosseumRng_Pokemon : public UnitTest{
public:
    Test_PokemonColosseumRng_Pokemon()
        : UnitTest("AIPlaysAll::PokemonColosseumRng - Shadow Pokemon and new games")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checker check;

        //  From the tests of PokemonCoRNGLibrary.
        const ColosseumPokemon murkrow = colosseum_target_pokemon("murkrow", 0xDEADFACE);
        check(murkrow.pid == 0x1DAFA6DD && murkrow.ivs == XdStats{{0, 12, 7, 11, 24, 28}}, "Murkrow: " + murkrow.to_str());
        const ColosseumPokemon makuhita = colosseum_target_pokemon("makuhita", 0x1C71CE9B);
        check(makuhita.pid == 0xDFAD0343 && makuhita.ivs == XdStats{{2, 19, 16, 1, 24, 29}}, "Makuhita: " + makuhita.to_str());
        const ColosseumPokemon scizor = colosseum_target_pokemon("scizor", 0xCAFE0123);
        check(scizor.nature == 11 && scizor.ivs == XdStats{} && scizor.gender == 1, "Scizor: " + scizor.to_str());
        for (uint32_t state : {0xBEEF01E6u, 0x00910032u, 0x3E8CE03Cu, 0xE343D096u, 0x01EED3C0u, 0x6693003Au, 0xF4822084u}){
            const ColosseumPokemon heracross = colosseum_target_pokemon("heracross", state);
            check(heracross.ivs == XdStats{{26, 30, 10, 11, 26, 7}}, "Heracross: " + heracross.to_str());
        }

        //  The formula of the games, by hand: Makuhita (base 72/60/30/20/30/25)
        //  at level 30, Docile.
        check(makuhita.stats == XdStats{{83, 46, 27, 17, 30, 28}}, "stats");

        //  ID 2003 / 49205 is a real pair, and players could never hit it.
        const uint32_t missed = xd_rng_advance(0xF20043E2, 0u - 1000);
        check(colosseum_new_game(missed).trainer_id == 2003 && colosseum_new_game(missed).secret_id == 49205, "ID 2003");
        check(!colosseum_name_screen_reaches(missed), "ID 2003 cannot be reached");
        //  What one player got in three tries that began at the same state.
        const uint32_t first = xd_rng_advance(0xD008F2AB, 0u - 1001);
        for (const auto& [steps, trainer_id, secret_id] : {
            std::array<uint32_t, 3>{0, 53256, 51330}, {4, 65412, 13265}, {12, 24066, 477},
        }){
            const uint32_t state = xd_rng_advance(first, steps);
            const ColosseumNewGame game = colosseum_new_game(state);
            check(game.trainer_id == trainer_id && game.secret_id == secret_id, "ID " + std::to_string(trainer_id));
            check(colosseum_name_screen_reaches(state), "ID " + std::to_string(trainer_id) + " can be reached");
        }

        //  From five places in a row, everything that the name screen can stop on
        //  has come by after some time.
        {
            constexpr uint32_t LENGTH = 3000;
            std::vector<bool> passed(LENGTH + 5);
            for (uint32_t start = 0; start < 5; start++){
                uint32_t at = xd_rng_advance(0x2468ACE0, start);
                for (uint32_t steps = start; steps < passed.size();){
                    passed[steps] = true;
                    const uint32_t next = colosseum_name_screen_step(at);
                    steps += xd_rng_steps(at, next);
                    at = next;
                }
            }
            size_t wrong = 0;
            size_t never = 0;
            for (uint32_t steps = 1000; steps < LENGTH; steps++){
                const bool reached = colosseum_name_screen_reaches(xd_rng_advance(0x2468ACE0, steps));
                wrong += reached != passed[steps];
                never += !reached;
            }
            check(wrong == 0, "the name screen: " + std::to_string(wrong) + " states wrong");
            check(never > 100 && never < 1000, "never reached there: " + std::to_string(never));
        }

        //  What can be shiny, and what cannot.
        size_t shadows_shiny = 0;
        size_t others_shiny = 0;
        uint32_t state = 0x12345678;
        for (int c = 0; c < 200000; c++){
            next_number(state);
            const ColosseumNewGame game = colosseum_new_game(state);
            others_shiny += game.umbreon.shiny(game.trainer_id, game.secret_id);
            others_shiny += game.espeon.shiny(game.trainer_id, game.secret_id);
            others_shiny += game.umbreon.gender != 1 || game.espeon.gender != 1;
            others_shiny += colosseum_target_pokemon("plusle-trade", state).shiny(37149, 0);
            shadows_shiny += colosseum_target_pokemon("dunsparce", state).shiny(12345, 54321);
        }
        check(others_shiny == 0, "Umbreon, Espeon and Plusle are never shiny, and the first two are male");
        check(shadows_shiny >= 8 && shadows_shiny <= 50, "one Shadow Pokemon in 8192 is shiny: " + std::to_string(shadows_shiny));
        check(!colosseum_target("plusle-trade").can_be_shiny() && colosseum_target("tyranitar").can_be_shiny(), "can_be_shiny()");

        //  The Secret ID of a save.
        const ColosseumNewGame game = colosseum_new_game(first);
        ColosseumStarterSeen umbreon{game.umbreon.nature, game.umbreon.stats, false};
        ColosseumStarterSeen espeon{game.espeon.nature, game.espeon.stats, false};
        std::vector<ColosseumNewGame> saves = colosseum_secret_ids(game.trainer_id, umbreon, espeon);
        check(saves.size() == 1 && saves[0].secret_id == 51330, "the Secret ID from the stats: " + std::to_string(saves.size()));
        umbreon = {game.umbreon.nature, {{-1, -1, -1, -1, -1, -1}}, false};
        espeon = {game.espeon.nature, {{-1, -1, -1, -1, -1, -1}}, false};
        saves = colosseum_secret_ids(game.trainer_id, umbreon, espeon);
        check(saves.size() > 20 && saves.size() < 200, "from the natures only: " + std::to_string(saves.size()));
        check(
            std::any_of(saves.begin(), saves.end(), [](const ColosseumNewGame& save){ return save.secret_id == 51330; }),
            "the right one is one of them"
        );

        //  Everything on the list can be made.
        std::set<std::string> slugs;
        for (const ColosseumTarget& target : colosseum_targets()){
            check(slugs.insert(target.slug).second, "twice: " + target.slug);
            const ColosseumPokemon pokemon = colosseum_target_pokemon(target.slug, 0x31415926);
            check(pokemon.stats[0] > target.level + 10, target.slug);
        }
        check(slugs.size() == 54, "the number of targets: " + std::to_string(slugs.size()));
        return check.result();
    }
};


class Test_PokemonColosseumRng_State : public UnitTest{
public:
    Test_PokemonColosseumRng_State()
        : UnitTest("AIPlaysAll::PokemonColosseumRng - the state from the teams of Battle Now")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checker check;
        auto hex = [](const ColosseumStates& found){
            std::string ret = found.complete ? "" : "not complete ";
            for (const ColosseumFound& state : found.states){
                ret += std::to_string(state.state) + " (" + std::to_string(state.fits) + ") ";
            }
            return ret;
        };
        auto is = [](const ColosseumStates& found, uint32_t state, size_t fits){
            return found.complete && found.states.size() == 1 && found.states[0].state == state && found.states[0].fits == fits;
        };

        //  From the tests of PokemonCOSeedDataBaseAPI. All of them end in the
        //  first piece of the circle; the whole circle takes too long here.
        const std::pair<uint32_t, uint32_t> PART{0, 1};
        for (const auto& [codes, state] : std::vector<std::pair<std::vector<int>, uint32_t>>{
            {{11, 16, 13, 13, 23, 10, 10}, 0x3956FB2C}, {{20, 0, 15, 14, 21, 14, 18}, 0x3956FB2C},
            {{16, 15, 23, 3, 1, 10, 10}, 0x3956FB2C}, {{3, 15, 15, 4, 5, 14, 18}, 0x3956FB2C},
            {{17, 22, 4, 5, 14, 18, 8}, 0xD003DFFB}, {{13, 9, 15, 21, 19, 4, 6}, 0xD9825EF0},
            {{5, 18, 12, 13, 22, 2, 23}, 0x948113DD}, {{23, 5, 22, 7, 10, 12, 21}, 0x01196E55},
        }){
            const ColosseumStates found = colosseum_find_state(teams_of(codes), nullptr, 1, PART);
            check(is(found, state, 7), "published: " + hex(found));
        }

        //  Round trips, from different places in one piece.
        for (uint32_t c = 0; c < 6; c++){
            uint32_t state = xd_rng_advance(0, (77u << 20) + c * 170000);
            const std::vector<ColosseumTeam> teams = teams_after(state, 9);
            const ColosseumStates found = colosseum_find_state(teams, nullptr, 1, std::make_pair(77u, 1u));
            check(is(found, state, 9), "round trip: " + hex(found));

            //  One was read wrong: the ones after it still say it. (And now and
            //  then the wrong team could have ended there too.)
            std::vector<ColosseumTeam> wrong = teams;
            wrong[1].team = (wrong[1].team + 1) % 8;
            const ColosseumStates rest = colosseum_find_state(wrong, nullptr, 1, std::make_pair(77u, 1u));
            check(is(rest, state, 7) || is(rest, state, 8), "one was read wrong: " + hex(rest));
            wrong = teams;
            wrong[6].trainer = (wrong[6].trainer + 1) % 3;
            check(colosseum_find_state(wrong, nullptr, 1, std::make_pair(77u, 1u)).states.empty(), "too late to be read wrong");
        }

        //  It can be stopped.
        const ColosseumStates stopped = colosseum_find_state(
            teams_of({1, 2, 3, 4, 5, 6, 7}), [](double){ return false; }, 1
        );
        check(!stopped.complete, "stopped");

        //  Reading a team.
        for (size_t rank = 0; rank < COLOSSEUM_RANKS; rank++){
            for (int team = 0; team < 8; team++){
                const ColosseumTeamRead read = colosseum_read_team("SETH\n" + all_names((ColosseumRank)rank, team), (ColosseumRank)rank);
                check(read.trainer == 1 && read.team == team && read.names == 6, "a team as it is: " + std::to_string(team));
            }
        }
        ColosseumTeamRead read = colosseum_read_team("TH0MAS METAGR0SS Lv.50\nCRADILY Lv.50 x~ MACHAMP 5K4RM0RY RHYD0N");
        check(read.trainer == 2 && read.team == 6, "with wrong letters");
        check(!colosseum_read_team("WES\nMETAGROSS").certain(), "one name is not enough");
        check(!colosseum_read_team("WES\nMETAGROSS\nCRADILY\nENTEI\nGOLEM").certain(), "two teams at once");
        check(!colosseum_read_team("WES SETH\nMETAGROSS\nCRADILY\nMACHAMP").certain(), "two trainers");
        check(!colosseum_read_team("West of here\nMETAGROSS\nCRADILY\nMACHAMP").certain(), "no trainer");
        check(!colosseum_read_team("Ultimate Hard Normal Easy Cancel").certain(), "another screen");

        std::vector<ColosseumTeam> typed;
        check(
            colosseum_typed_teams(typed, "Wes Metagross, seth entei;Thomas  Heracross\n").empty() &&
            typed == std::vector<ColosseumTeam>{{0, 6}, {1, 1}, {2, 7}},
            "teams that were typed"
        );
        check(!colosseum_typed_teams(typed, "Wes Metagross, Entei").empty(), "typed without a trainer");
        check(!colosseum_typed_teams(typed, "Wes Pikachu").empty(), "typed with another Pokemon");
        check(colosseum_typed_teams(typed, " ").empty() && typed.empty(), "nothing typed");

        XdStats numbers;
        check(colosseum_typed_numbers(numbers, "31/0/20/0/0/31", -1) && numbers == XdStats{{31, 0, 20, 0, 0, 31}}, "six numbers");
        check(colosseum_typed_numbers(numbers, "", 0) && numbers == XdStats{}, "no numbers");
        check(!colosseum_typed_numbers(numbers, "31/31", 0), "two numbers");
        check(!colosseum_typed_numbers(numbers, "1/2/3/4/5/6/7", 0), "seven numbers");
        check(!colosseum_typed_numbers(numbers, "a/2/3/4/5/6", 0), "a letter");
        return check.result();
    }
};


class Test_PokemonColosseumRng_Plan : public UnitTest{
public:
    Test_PokemonColosseumRng_Plan()
        : UnitTest("AIPlaysAll::PokemonColosseumRng - the way to a state")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Checker check;
        const ColosseumPlanner planner(400, 5);
        auto follow = [](uint32_t state, const ColosseumPlan& plan){
            for (ColosseumRank rank : plan.looks){
                state = colosseum_roll(state, rank).end;
            }
            return state;
        };

        for (uint32_t state : {0x00000000u, 0xDEADBEEFu, 0x31415926u}){
            //  A new game with one of three Trainer IDs.
            ColosseumNewGameWish wish;
            wish.trainer_ids = {1, 7777, 25000};
            for (int parity : {-1, 0, 1}){
                const std::optional<ColosseumPlan> plan = planner.new_game(state, wish, 1800, 7200, parity);
                check((bool)plan, "there is a new game");
                if (!plan){
                    continue;
                }
                uint32_t at = follow(state, *plan);
                check(at == plan->menu, "the teams lead to the menu");
                check(plan->name_steps >= 1800 && plan->name_steps <= 7200, "the time on the name screen");
                check(parity < 0 || (int)(plan->name_steps & 1) == parity, "only every second step");
                for (uint32_t c = 0; c < plan->name_steps; c++){
                    at = colosseum_name_screen_step(at);
                }
                check(at == plan->target, "and the name screen to the target");
                const ColosseumNewGame game = colosseum_new_game(at);
                check(wish.fits(game) && game.secret_id == plan->new_game.secret_id, "the new game: " + std::to_string(game.trainer_id));
                logger.log("ID " + std::to_string(game.trainer_id) + ": " + std::to_string(plan->looks.size()) + " teams, " + std::to_string(plan->name_steps) + " steps");

                //  Three steps too late, and what came says so.
                at = colosseum_name_screen_step(colosseum_name_screen_step(colosseum_name_screen_step(at)));
                const std::vector<int> off = colosseum_new_game_off(plan->menu, plan->name_steps, colosseum_new_game(at).trainer_id);
                check(!off.empty() && off[0] == 3, "three steps too late");
            }

            //  A shiny Shadow Pokemon.
            for (const char* slug : {"dunsparce", "gligar", "tyranitar"}){
                ColosseumTargetWish target;
                target.slug = slug;
                target.shiny = true;
                target.trainer_id = 12345;
                target.secret_id = 54321;
                const int64_t steps = colosseum_target(slug).steps;
                const std::optional<ColosseumPlan> plan = planner.pokemon(state, target, steps);
                check((bool)plan, std::string("there is a shiny ") + slug);
                if (!plan){
                    continue;
                }
                uint32_t at = follow(state, *plan);
                check(at == plan->menu, "the teams lead to the menu");
                for (int c = 0; c < plan->snag_list; c++){
                    at = colosseum_snag_list(at);
                }
                at = xd_rng_advance(at, (uint32_t)steps);
                check(at == plan->target, "and the Snag List to the target");
                const ColosseumPokemon pokemon = colosseum_target_pokemon(slug, at);
                check(pokemon.shiny(12345, 54321), "it is shiny");
                logger.log(std::string("Shiny ") + slug + ": " + std::to_string(plan->looks.size()) + " teams, " + std::to_string(plan->snag_list) + " times the Snag List");

                const ColosseumPokemon other = colosseum_target_pokemon(slug, xd_rng_advance(at, 4));
                const std::vector<int> off = colosseum_pokemon_off(slug, at, other.stats, other.gender);
                check(std::find(off.begin(), off.end(), 4) != off.end(), "four steps later");
            }
        }

        //  With a nature and IVs.
        ColosseumTargetWish target;
        target.slug = "skarmory";
        target.wish.nature = 8;
        target.wish.min_ivs = {{0, 20, 20, 0, 0, 0}};
        const std::optional<ColosseumPlan> plan = planner.pokemon(0x2468ACE0, target, 4);
        check(plan && plan->pokemon.nature == 8 && plan->pokemon.ivs[1] >= 20 && plan->pokemon.ivs[2] >= 20, "a nature and IVs");

        //  What there is not.
        target.slug = "plusle-trade";
        target.shiny = true;
        check(!planner.pokemon(0, target, 4), "a shiny Plusle");
        check(!ColosseumPlanner(3, 5).pokemon(0, {"dunsparce", {3, {{31, 31, 31, 31, 31, 31}}}, false, 0, 0}, 4), "too far away");
        check(!planner.new_game(0, {{1}, {}, {}}, 1800, 7200, -1, []{ return false; }), "stopped");

        //  The Snag List.
        check(xd_rng_steps(0x1234, colosseum_snag_list(0x1234)) == 7, "seven steps");
        return check.result();
    }
};

}   //  namespace

void add_tests_PokemonColosseumRng(UnitTestDatabase& database){
    database.add<Test_PokemonColosseumRng_Pokemon>();
    database.add<Test_PokemonColosseumRng_State>();
    database.add<Test_PokemonColosseumRng_Plan>();
}



}
}
