/*  AIPlaysAll Auto Story of the DS games: the facts of battles
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the fourth generation's moves, Pokemon and items do: as much of it as a
 *  battle needs. The tables are those of Pokemon Platinum; Diamond, Pearl,
 *  HeartGold and SoulSilver have the same moves and almost the same Pokemon.
 *  What is not the same there follows from BattleRules.
 *  Numbers are the game's own everywhere, as DsStory_Memory gives them. Qt-free.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_DsStory_BattleData_H
#define PokemonAutomation_AIPlaysAll_DsStory_BattleData_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <string>
#include <vector>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace DsStory{


//
//  Of which game
//

enum class BattleGame : uint8_t{
    PLATINUM,
    DIAMOND_PEARL,
};
//  By its name in a story file: "diamond".
BattleGame battle_game(const std::string& name);

//  Everything below is about this game as long as this lives, on the thread that
//  made it. Without one: Platinum.
class BattleRules{
public:
    explicit BattleRules(BattleGame game);
    ~BattleRules();
    BattleRules(const BattleRules&) = delete;
    void operator=(const BattleRules&) = delete;

private:
    const BattleGame m_before;
};


//
//  Types
//

enum Type : uint8_t{
    TYPE_NORMAL     = 0,
    TYPE_FIGHTING   = 1,
    TYPE_FLYING     = 2,
    TYPE_POISON     = 3,
    TYPE_GROUND     = 4,
    TYPE_ROCK       = 5,
    TYPE_BUG        = 6,
    TYPE_GHOST      = 7,
    TYPE_STEEL      = 8,
    TYPE_MYSTERY    = 9,        //  Curse. Nothing is weak to it
    TYPE_FIRE       = 10,
    TYPE_WATER      = 11,
    TYPE_GRASS      = 12,
    TYPE_ELECTRIC   = 13,
    TYPE_PSYCHIC    = 14,
    TYPE_ICE        = 15,
    TYPE_DRAGON     = 16,
    TYPE_DARK       = 17,
    TYPES           = 18,
};
const char* type_name(uint8_t type);

//  Of one type against one type: 0, 5, 10 or 20 (tenths).
int type_chart(uint8_t attack, uint8_t defense);


//
//  Moves
//

enum class MoveClass : uint8_t{ PHYSICAL, SPECIAL, STATUS };

//  Whom a move is for, seen from its user.
enum class MoveRange : uint8_t{
    ONE,                //  any one other Pokemon, the partner too
    SPECIAL,            //  Counter, Metronome, Protect-like ones: the game finds the target
    RANDOM,             //  a foe that the game chooses: Thrash, Outrage
    BOTH_FOES,          //  Rock Slide, Blizzard
    ALL_OTHERS,         //  Earthquake, Surf, Explosion: the partner too
    SELF,
    OWN_SIDE,
    FIELD,
    FOE_SIDE,           //  Spikes
    PARTNER,
    SELF_OR_PARTNER,
};

//  What a move does beside its damage. Only those that something asks about.
enum class MoveEffect : uint16_t{
    HIT = 0,
    SLEEP = 1,
    POISON_HIT = 2,
    DRAIN = 3,
    BURN_HIT = 4,
    FREEZE_HIT = 5,
    PARALYZE_HIT = 6,
    EXPLOSION = 7,
    DREAM_EATER = 8,
    ATTACK_UP = 10,
    DEFENSE_UP = 11,
    SP_ATTACK_UP = 13,
    EVASION_UP = 16,
    NEVER_MISSES = 17,
    ATTACK_DOWN = 18,
    DEFENSE_DOWN = 19,
    SPEED_DOWN = 20,
    ACCURACY_DOWN = 23,
    EVASION_DOWN = 24,
    HAZE = 25,
    BIDE = 26,
    THRASH = 27,
    ROAR = 28,
    MULTI_HIT = 29,
    FLINCH_HIT = 31,
    RECOVER = 32,
    TOXIC = 33,
    LIGHT_SCREEN = 35,
    TRI_ATTACK = 36,
    REST = 37,
    ONE_HIT_KO = 38,
    RAZOR_WIND = 39,            //  charges, high critical rate
    HALVE_HP = 40,
    FIXED_40 = 41,
    BIND = 42,
    HIGH_CRITICAL = 43,
    HIT_TWICE = 44,
    JUMP_KICK = 45,
    FOCUS_ENERGY = 47,
    RECOIL_QUARTER = 48,
    CONFUSE = 49,
    ATTACK_UP_2 = 50,
    DEFENSE_UP_2 = 51,
    SPEED_UP_2 = 52,
    SP_ATTACK_UP_2 = 53,
    SP_DEFENSE_UP_2 = 54,
    TRANSFORM = 57,
    ATTACK_DOWN_2 = 58,
    DEFENSE_DOWN_2 = 59,
    SPEED_DOWN_2 = 60,
    SP_DEFENSE_DOWN_2 = 62,
    REFLECT = 65,
    POISON = 66,
    PARALYZE = 67,
    ATTACK_DOWN_HIT = 68,
    DEFENSE_DOWN_HIT = 69,
    SPEED_DOWN_HIT = 70,
    SP_ATTACK_DOWN_HIT = 71,
    SP_DEFENSE_DOWN_HIT = 72,
    ACCURACY_DOWN_HIT = 73,
    SKY_ATTACK = 75,
    CONFUSE_HIT = 76,
    TWINEEDLE = 77,
    VITAL_THROW = 78,
    SUBSTITUTE = 79,
    RECHARGE = 80,
    RAGE = 81,
    LEECH_SEED = 84,
    SPLASH = 85,
    DISABLE = 86,
    FIXED_LEVEL = 87,
    PSYWAVE = 88,
    COUNTER = 89,
    ENCORE = 90,
    SNORE = 92,
    LOCK_ON = 94,
    SLEEP_TALK = 97,
    DESTINY_BOND = 98,
    FLAIL = 99,
    FALSE_SWIPE = 101,
    HEAL_BELL = 102,
    QUICK_ATTACK = 103,
    TRIPLE_KICK = 104,
    MEAN_LOOK = 106,
    NIGHTMARE = 107,
    CURSE = 109,
    PROTECT = 111,
    SPIKES = 112,
    PERISH_SONG = 114,
    SANDSTORM = 115,
    ENDURE = 116,
    ROLLOUT = 117,
    SWAGGER = 118,
    FURY_CUTTER = 119,
    ATTRACT = 120,
    RETURN = 121,
    PRESENT = 122,
    FRUSTRATION = 123,
    SAFEGUARD = 124,
    FLAME_WHEEL = 125,
    MAGNITUDE = 126,
    BATON_PASS = 127,
    PURSUIT = 128,
    RAPID_SPIN = 129,
    FIXED_20 = 130,
    MORNING_SUN = 132,
    HIDDEN_POWER = 135,
    RAIN_DANCE = 136,
    SUNNY_DAY = 137,
    DEFENSE_UP_HIT = 138,
    ATTACK_UP_HIT = 139,
    ALL_UP_HIT = 140,
    BELLY_DRUM = 142,
    PSYCH_UP = 143,
    MIRROR_COAT = 144,
    SKULL_BASH = 145,
    TWISTER = 146,
    EARTHQUAKE = 147,
    FUTURE_SIGHT = 148,
    GUST = 149,
    STOMP = 150,
    SOLAR_BEAM = 151,
    THUNDER = 152,
    TELEPORT = 153,
    BEAT_UP = 154,
    FLY = 155,
    DEFENSE_CURL = 156,
    FAKE_OUT = 158,
    UPROAR = 159,
    STOCKPILE = 160,
    SPIT_UP = 161,
    SWALLOW = 162,
    HAIL = 164,
    TORMENT = 165,
    FLATTER = 166,
    WILL_O_WISP = 167,
    MEMENTO = 168,
    FACADE = 169,
    FOCUS_PUNCH = 170,
    SMELLING_SALT = 171,
    CHARGE = 174,
    TAUNT = 175,
    HELPING_HAND = 176,
    WISH = 179,
    INGRAIN = 181,
    SUPERPOWER = 182,
    REVENGE = 185,
    BRICK_BREAK = 186,
    YAWN = 187,
    KNOCK_OFF = 188,
    ENDEAVOR = 189,
    ERUPTION = 190,
    WEIGHT = 196,               //  Low Kick, Grass Knot
    RECOIL_THIRD = 198,
    BLAZE_KICK = 200,
    POISON_FANG = 202,
    WEATHER_BALL = 203,
    OVERHEAT = 204,
    TICKLE = 205,
    COSMIC_POWER = 206,
    SKY_UPPERCUT = 207,
    BULK_UP = 208,
    POISON_TAIL = 209,
    CALM_MIND = 211,
    DRAGON_DANCE = 212,
    ROOST = 214,
    GRAVITY = 215,
    WAKE_UP_SLAP = 217,
    HAMMER_ARM = 218,
    GYRO_BALL = 219,
    HEALING_WISH = 220,
    BRINE = 221,
    NATURAL_GIFT = 222,
    FEINT = 223,
    PLUCK = 224,
    TAILWIND = 225,
    METAL_BURST = 227,
    U_TURN = 228,
    CLOSE_COMBAT = 229,
    PAYBACK = 230,
    ASSURANCE = 231,
    EMBARGO = 232,
    FLING = 233,
    TRUMP_CARD = 235,
    HEAL_BLOCK = 236,
    WRING_OUT = 237,
    GASTRO_ACID = 239,
    ME_FIRST = 241,
    PUNISHMENT = 245,
    LAST_RESORT = 246,
    SUCKER_PUNCH = 248,
    TOXIC_SPIKES = 249,
    AQUA_RING = 251,
    MAGNET_RISE = 252,
    FLARE_BLITZ = 253,
    STRUGGLE = 254,
    DIVE = 255,
    DIG = 256,
    SURF = 257,
    DEFOG = 258,
    TRICK_ROOM = 259,
    BLIZZARD = 260,
    WHIRLPOOL = 261,
    VOLT_TACKLE = 262,
    BOUNCE = 263,
    STEALTH_ROCK = 266,
    CHATTER = 267,
    JUDGMENT = 268,
    RECOIL_HALF = 269,
    SEED_FLARE = 271,
    SHADOW_FORCE = 272,
    FIRE_FANG = 273,
    ICE_FANG = 274,
    THUNDER_FANG = 275,
    CHARGE_BEAM = 276,
};

struct MoveFacts{
    static constexpr uint8_t CONTACT = 1 << 0;
    static constexpr uint8_t PROTECT = 1 << 1;      //  Protect stops it

    const char* name;
    uint8_t type;
    MoveClass category;
    uint8_t power;              //  1: something else decides
    uint8_t accuracy;           //  0: it doesn't miss
    uint8_t pp;
    int8_t priority;
    uint16_t effect;            //  MoveEffect
    uint8_t chance;             //  of what it does beside the damage, 0: always
    MoveRange range;
    uint8_t flags;

    bool is(MoveEffect wanted) const{ return effect == (uint16_t)wanted; }
};
//  Of a number that isn't a move: one that does nothing.
const MoveFacts& move_facts(uint16_t move);
const char* move_name(uint16_t move);

namespace Move{
    constexpr uint16_t CUT = 15;
    constexpr uint16_t FLY = 19;
    constexpr uint16_t SURF = 57;
    constexpr uint16_t STRENGTH = 70;
    constexpr uint16_t SOLAR_BEAM = 76;
    constexpr uint16_t THUNDER_WAVE = 86;
    constexpr uint16_t WATERFALL = 127;
    constexpr uint16_t STRUGGLE = 165;
    constexpr uint16_t ROCK_SMASH = 249;
    constexpr uint16_t WHIRLPOOL = 250;
    constexpr uint16_t ROCK_CLIMB = 431;
    constexpr uint16_t DEFOG = 432;
}

//  Those of a hidden machine can't be forgotten. Defog is one in Sinnoh and
//  Whirlpool in Johto, so both count.
bool is_hidden_machine_move(uint16_t move);
//  Has to be charged for a turn (or comes down in the second one).
bool takes_two_turns(const MoveFacts& facts);
bool is_punch(uint16_t move);       //  Iron Fist
bool is_sound(uint16_t move);       //  Soundproof
//  Not possible while Gravity is on.
bool needs_air(uint16_t move);


//
//  Pokemon
//

enum class GrowthRate : uint8_t{ MEDIUM_FAST, ERRATIC, FLUCTUATING, MEDIUM_SLOW, FAST, SLOW };

//  In the order of the game: HP, Attack, Defense, Speed, Sp. Attack, Sp. Defense.
using SixStats = std::array<uint8_t, 6>;

struct SpeciesFacts{
    const char* name;
    std::array<uint8_t, 2> types;
    SixStats base;
    std::array<uint8_t, 2> abilities;   //  the second one 0: there is only one
    GrowthRate growth;
    uint8_t catch_rate;
    uint8_t experience;
    uint8_t gender_ratio;       //  0 only male, 254 only female, 255 neither
    uint16_t weight;            //  tenths of a kilogram
    uint16_t evolves_into;      //  by its level alone, 0 not that way
    uint8_t evolves_at;
    uint16_t first_move;        //  where its moves start in the table of all
};
struct FormFacts{
    uint16_t species;
    uint8_t form;
    std::array<uint8_t, 2> types;
    SixStats base;
};
const SpeciesFacts& species_facts(uint16_t species);
const char* species_name(uint16_t species);
SixStats base_stats(uint16_t species, uint8_t form);
std::array<uint8_t, 2> base_types(uint16_t species, uint8_t form);
//  What becomes this by its level. 0: nothing does.
uint16_t evolves_from(uint16_t species);
//  Whether both belong to one line of evolutions by level.
bool same_line(uint16_t species, uint16_t other);

struct LevelMove{
    uint8_t level;
    uint16_t move;
};
std::vector<LevelMove> level_moves(uint16_t species);

//  Points for this level, and the level for these points.
uint32_t experience_for(GrowthRate rate, int level);
int level_of(GrowthRate rate, uint32_t experience);

//  The six stats that a Pokemon gets. "nature" 0 to 24.
std::array<uint16_t, 6> stats_of(const SixStats& base, int level, const std::array<uint8_t, 6>& ivs, uint8_t nature, const std::array<uint8_t, 6>& evs = {});


//
//  Abilities. Only those that something asks about.
//

namespace Ability{
    constexpr uint8_t SPEED_BOOST = 3;
    constexpr uint8_t BATTLE_ARMOR = 4;
    constexpr uint8_t STURDY = 5;
    constexpr uint8_t DAMP = 6;
    constexpr uint8_t LIMBER = 7;
    constexpr uint8_t SAND_VEIL = 8;
    constexpr uint8_t STATIC = 9;
    constexpr uint8_t VOLT_ABSORB = 10;
    constexpr uint8_t WATER_ABSORB = 11;
    constexpr uint8_t OBLIVIOUS = 12;
    constexpr uint8_t CLOUD_NINE = 13;
    constexpr uint8_t COMPOUND_EYES = 14;
    constexpr uint8_t INSOMNIA = 15;
    constexpr uint8_t IMMUNITY = 17;
    constexpr uint8_t FLASH_FIRE = 18;
    constexpr uint8_t SHIELD_DUST = 19;
    constexpr uint8_t OWN_TEMPO = 20;
    constexpr uint8_t SUCTION_CUPS = 21;
    constexpr uint8_t INTIMIDATE = 22;
    constexpr uint8_t SHADOW_TAG = 23;
    constexpr uint8_t ROUGH_SKIN = 24;
    constexpr uint8_t WONDER_GUARD = 25;
    constexpr uint8_t LEVITATE = 26;
    constexpr uint8_t EFFECT_SPORE = 27;
    constexpr uint8_t CLEAR_BODY = 29;
    constexpr uint8_t NATURAL_CURE = 30;
    constexpr uint8_t SERENE_GRACE = 32;
    constexpr uint8_t SWIFT_SWIM = 33;
    constexpr uint8_t CHLOROPHYLL = 34;
    constexpr uint8_t HUGE_POWER = 37;
    constexpr uint8_t POISON_POINT = 38;
    constexpr uint8_t INNER_FOCUS = 39;
    constexpr uint8_t MAGMA_ARMOR = 40;
    constexpr uint8_t WATER_VEIL = 41;
    constexpr uint8_t MAGNET_PULL = 42;
    constexpr uint8_t SOUNDPROOF = 43;
    constexpr uint8_t RAIN_DISH = 44;
    constexpr uint8_t SAND_STREAM = 45;
    constexpr uint8_t PRESSURE = 46;
    constexpr uint8_t THICK_FAT = 47;
    constexpr uint8_t EARLY_BIRD = 48;
    constexpr uint8_t FLAME_BODY = 49;
    constexpr uint8_t RUN_AWAY = 50;
    constexpr uint8_t KEEN_EYE = 51;
    constexpr uint8_t HYPER_CUTTER = 52;
    constexpr uint8_t TRUANT = 54;
    constexpr uint8_t HUSTLE = 55;
    constexpr uint8_t PLUS = 57;
    constexpr uint8_t MINUS = 58;
    constexpr uint8_t SHED_SKIN = 61;
    constexpr uint8_t GUTS = 62;
    constexpr uint8_t MARVEL_SCALE = 63;
    constexpr uint8_t LIQUID_OOZE = 64;
    constexpr uint8_t OVERGROW = 65;
    constexpr uint8_t BLAZE = 66;
    constexpr uint8_t TORRENT = 67;
    constexpr uint8_t SWARM = 68;
    constexpr uint8_t ROCK_HEAD = 69;
    constexpr uint8_t DROUGHT = 70;
    constexpr uint8_t ARENA_TRAP = 71;
    constexpr uint8_t VITAL_SPIRIT = 72;
    constexpr uint8_t WHITE_SMOKE = 73;
    constexpr uint8_t PURE_POWER = 74;
    constexpr uint8_t SHELL_ARMOR = 75;
    constexpr uint8_t AIR_LOCK = 76;
    constexpr uint8_t TANGLED_FEET = 77;
    constexpr uint8_t MOTOR_DRIVE = 78;
    constexpr uint8_t RIVALRY = 79;
    constexpr uint8_t STEADFAST = 80;
    constexpr uint8_t SNOW_CLOAK = 81;
    constexpr uint8_t HEATPROOF = 85;
    constexpr uint8_t SIMPLE = 86;
    constexpr uint8_t DRY_SKIN = 87;
    constexpr uint8_t DOWNLOAD = 88;
    constexpr uint8_t IRON_FIST = 89;
    constexpr uint8_t POISON_HEAL = 90;
    constexpr uint8_t ADAPTABILITY = 91;
    constexpr uint8_t SKILL_LINK = 92;
    constexpr uint8_t SOLAR_POWER = 94;
    constexpr uint8_t QUICK_FEET = 95;
    constexpr uint8_t NORMALIZE = 96;
    constexpr uint8_t SNIPER = 97;
    constexpr uint8_t MAGIC_GUARD = 98;
    constexpr uint8_t NO_GUARD = 99;
    constexpr uint8_t STALL = 100;
    constexpr uint8_t TECHNICIAN = 101;
    constexpr uint8_t KLUTZ = 103;
    constexpr uint8_t MOLD_BREAKER = 104;
    constexpr uint8_t SUPER_LUCK = 105;
    constexpr uint8_t AFTERMATH = 106;
    constexpr uint8_t UNAWARE = 109;
    constexpr uint8_t TINTED_LENS = 110;
    constexpr uint8_t FILTER = 111;
    constexpr uint8_t SLOW_START = 112;
    constexpr uint8_t SCRAPPY = 113;
    constexpr uint8_t ICE_BODY = 115;
    constexpr uint8_t SOLID_ROCK = 116;
    constexpr uint8_t SNOW_WARNING = 117;
    constexpr uint8_t RECKLESS = 120;
    constexpr uint8_t FLOWER_GIFT = 122;
}
const char* ability_name(uint8_t ability);


//
//  Items
//

namespace Hold{
    constexpr uint8_t NONE = 0;
    constexpr uint8_t HEAL_HP = 1;              //  Oran Berry, Berry Juice: at half
    constexpr uint8_t GRISEOUS_ORB = 2;
    constexpr uint8_t ADAMANT_ORB = 3;
    constexpr uint8_t LUSTROUS_ORB = 4;
    constexpr uint8_t CURE_PARALYSIS = 5;
    constexpr uint8_t CURE_SLEEP = 6;
    constexpr uint8_t CURE_POISON = 7;
    constexpr uint8_t CURE_BURN = 8;
    constexpr uint8_t CURE_FREEZE = 9;
    constexpr uint8_t CURE_CONFUSION = 11;
    constexpr uint8_t CURE_ALL = 12;
    constexpr uint8_t HEAL_PERCENT = 13;        //  Sitrus Berry
    constexpr uint8_t RESIST_FIRST = 19;        //  Occa Berry (Fire) and so on: resists a type ...
    constexpr uint8_t RESIST_LAST = 34;
    constexpr uint8_t RESIST_NORMAL = 35;
    constexpr uint8_t ACCURACY_DOWN = 48;       //  Bright Powder
    constexpr uint8_t MACHO_BRACE = 50;
    constexpr uint8_t QUICK_CLAW = 52;
    constexpr uint8_t CHOICE_BAND = 55;
    constexpr uint8_t KINGS_ROCK = 56;
    constexpr uint8_t SOUL_DEW = 60;
    constexpr uint8_t DEEP_SEA_TOOTH = 61;
    constexpr uint8_t DEEP_SEA_SCALE = 62;
    constexpr uint8_t SMOKE_BALL = 63;
    constexpr uint8_t FOCUS_BAND = 65;
    constexpr uint8_t SCOPE_LENS = 67;
    constexpr uint8_t LEFTOVERS = 69;
    constexpr uint8_t LIGHT_BALL = 71;
    constexpr uint8_t SHELL_BELL = 88;
    constexpr uint8_t LUCKY_PUNCH = 89;
    constexpr uint8_t METAL_POWDER = 90;
    constexpr uint8_t THICK_CLUB = 91;
    constexpr uint8_t STICK = 92;
    constexpr uint8_t WIDE_LENS = 93;
    constexpr uint8_t MUSCLE_BAND = 94;
    constexpr uint8_t WISE_GLASSES = 95;
    constexpr uint8_t EXPERT_BELT = 96;
    constexpr uint8_t LIGHT_CLAY = 97;
    constexpr uint8_t LIFE_ORB = 98;
    constexpr uint8_t POWER_HERB = 99;
    constexpr uint8_t TOXIC_ORB = 100;
    constexpr uint8_t FLAME_ORB = 101;
    constexpr uint8_t QUICK_POWDER = 102;
    constexpr uint8_t FOCUS_SASH = 103;
    constexpr uint8_t ZOOM_LENS = 104;
    constexpr uint8_t METRONOME = 105;
    constexpr uint8_t IRON_BALL = 106;
    constexpr uint8_t LAGGING_TAIL = 107;
    constexpr uint8_t BLACK_SLUDGE = 109;
    constexpr uint8_t CHOICE_SCARF = 115;
    constexpr uint8_t POWER_ITEMS_FIRST = 117;  //  Power Bracer and so on: half the speed
    constexpr uint8_t POWER_ITEMS_LAST = 122;
    constexpr uint8_t CHOICE_SPECS = 125;
}

struct ItemFacts{
    //  "pockets": where the battle's own bag shows it, as bits of
    //  BattleState::bag_pocket.
    static constexpr uint8_t POCKET_HP = 1 << 0;
    static constexpr uint8_t POCKET_STATUS = 1 << 1;
    static constexpr uint8_t POCKET_BALLS = 1 << 2;
    static constexpr uint8_t POCKET_BATTLE = 1 << 3;

    static constexpr uint8_t CURES_SLEEP = 1 << 0;
    static constexpr uint8_t CURES_POISON = 1 << 1;
    static constexpr uint8_t CURES_BURN = 1 << 2;
    static constexpr uint8_t CURES_FREEZE = 1 << 3;
    static constexpr uint8_t CURES_PARALYSIS = 1 << 4;
    static constexpr uint8_t CURES_CONFUSION = 1 << 5;
    static constexpr uint8_t CURES_INFATUATION = 1 << 6;
    static constexpr uint8_t REVIVES = 1 << 7;

    static constexpr uint8_t BOOSTS_ATTACK = 1 << 0;
    static constexpr uint8_t BOOSTS_DEFENSE = 1 << 1;
    static constexpr uint8_t BOOSTS_SPEED = 1 << 2;
    static constexpr uint8_t BOOSTS_SP_ATTACK = 1 << 3;
    static constexpr uint8_t BOOSTS_SP_DEFENSE = 1 << 4;
    static constexpr uint8_t BOOSTS_ACCURACY = 1 << 5;
    static constexpr uint8_t BOOSTS_CRITICAL = 1 << 6;
    static constexpr uint8_t GUARDS_STATS = 1 << 7;

    const char* name;
    uint16_t price;
    uint8_t hold;               //  what it does for its holder: Hold
    uint8_t hold_power;
    uint8_t pockets;
    int16_t hp;                 //  -1 all, -2 half, -3 a quarter
    uint8_t cures;
    int8_t pp;                  //  of one move, -1 all; 100 more: of all moves
    uint8_t boosts;

    bool revives() const{ return (cures & REVIVES) != 0; }
    bool is_ball() const{ return (pockets & POCKET_BALLS) != 0; }
    //  Elixir and Max Elixir: the game doesn't ask which move.
    bool fills_all_moves() const{ return pp > 50; }
    int filled_pp() const{ return pp == -1 || pp == 99 ? 99 : pp % 100; }
};
const ItemFacts& item_facts(uint16_t item);
const char* item_name(uint16_t item);
//  How many HP it gives back to one that has so many at most.
int healed_hp(const ItemFacts& facts, int max_hp);
//  TM01 to TM92 and HM01 to HM08. 0: no machine.
uint16_t machine_move(uint16_t item);
uint16_t machine_of(uint16_t move);
//  Flamethrower with a Charcoal: the type that the item makes stronger. TYPES: none.
uint8_t strengthened_type(uint8_t hold);

namespace Item{
    constexpr uint16_t MASTER_BALL = 1;
    constexpr uint16_t ULTRA_BALL = 2;
    constexpr uint16_t GREAT_BALL = 3;
    constexpr uint16_t POKE_BALL = 4;
    constexpr uint16_t SAFARI_BALL = 5;
    constexpr uint16_t NET_BALL = 6;
    constexpr uint16_t DIVE_BALL = 7;
    constexpr uint16_t NEST_BALL = 8;
    constexpr uint16_t REPEAT_BALL = 9;
    constexpr uint16_t TIMER_BALL = 10;
    constexpr uint16_t LUXURY_BALL = 11;
    constexpr uint16_t PREMIER_BALL = 12;
    constexpr uint16_t DUSK_BALL = 13;
    constexpr uint16_t HEAL_BALL = 14;
    constexpr uint16_t QUICK_BALL = 15;
    constexpr uint16_t CHERISH_BALL = 16;
    constexpr uint16_t POTION = 17;
    constexpr uint16_t FULL_RESTORE = 23;
    constexpr uint16_t MAX_POTION = 24;
    constexpr uint16_t HYPER_POTION = 25;
    constexpr uint16_t SUPER_POTION = 26;
    constexpr uint16_t FULL_HEAL = 27;
    constexpr uint16_t REVIVE = 28;
    constexpr uint16_t MAX_REVIVE = 29;
    constexpr uint16_t X_ATTACK = 57;
    constexpr uint16_t X_DEFENSE = 58;
    constexpr uint16_t X_SPEED = 59;
    constexpr uint16_t X_ACCURACY = 60;
    constexpr uint16_t X_SPECIAL = 61;
    constexpr uint16_t X_SP_DEF = 62;
}


}
}
}
#endif
