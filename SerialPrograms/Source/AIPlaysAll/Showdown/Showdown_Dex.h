/*  AIPlaysAll Pokemon Showdown: the data of the games
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The species, moves, items, abilities and types of the nine generations and of
 *  Pokemon Champions, and the sets that the Pokemon of Showdown's random teams
 *  have. It comes from Pokemon Showdown (MIT, see CREDITS.md), written to
 *  Resources/showdown/ by SerialPrograms/Tools/ShowdownData/make_data.js.
 *
 *  No Qt in this header.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Showdown_Dex_H
#define PokemonAutomation_AIPlaysAll_Showdown_Dex_H

#include <stddef.h>
#include <stdint.h>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include "Showdown_Names.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{


//  In the order of dex.json.
enum class Type : uint8_t{
    NORMAL, FIRE, WATER, ELECTRIC, GRASS, ICE, FIGHTING, POISON, GROUND, FLYING,
    PSYCHIC, BUG, ROCK, GHOST, DRAGON, DARK, STEEL, FAIRY, STELLAR,
    NONE,
};
constexpr size_t TYPES = 20;

enum Stat{
    ATK, DEF, SPA, SPD, SPE, ACC, EVA,
};
constexpr size_t STATS = 7;

enum class Status : uint8_t{
    NONE, BRN, PAR, SLP, FRZ, PSN, TOX,
};

enum class Weather : uint8_t{
    NONE, SUN, RAIN, SAND, HAIL, SNOW, HARSH_SUN, HEAVY_RAIN, STRONG_WINDS,
};
enum class Terrain : uint8_t{
    NONE, ELECTRIC, GRASSY, MISTY, PSYCHIC,
};

//  What lies on a side of the field.
enum class SideCondition : uint8_t{
    NONE, REFLECT, LIGHT_SCREEN, AURORA_VEIL, SAFEGUARD, MIST, TAILWIND, LUCKY_CHANT,
    STEALTH_ROCK, SPIKES, TOXIC_SPIKES, STICKY_WEB, OTHER,
};
constexpr size_t SIDE_CONDITIONS = 12;

//  What a Pokemon has as long as it stays in.
enum class Volatile : uint8_t{
    NONE,
    CONFUSION, FLINCH, SUBSTITUTE, LEECH_SEED, TRAPPED_BY_MOVE, MUST_RECHARGE, LOCKED_MOVE,
    PROTECT, KINGS_SHIELD, SPIKY_SHIELD, BANEFUL_BUNKER, OBSTRUCT, SILK_TRAP, BURNING_BULWARK, MAX_GUARD, ENDURE,
    TAUNT, ENCORE, DISABLE, TORMENT, HEAL_BLOCK, YAWN, CURSE, NIGHTMARE, ATTRACT,
    FOCUS_ENERGY, DRAGON_CHEER, CHARGE, AQUA_RING, INGRAIN, MAGNET_RISE, SMACK_DOWN, SALT_CURE, SYRUP_BOMB,
    TAR_SHOT, DESTINY_BOND, ROOST, GLAIVE_RUSH, OCTOLOCK, NO_RETREAT, THROAT_CHOP, IMPRISON,
    MAGIC_COAT, MINIMIZE, DEFENSE_CURL, STOCKPILE, FORESIGHT, GASTRO_ACID, POWER_TRICK, BIDE, RAGE, UPROAR,
    REFLECT, LIGHT_SCREEN, MIST,        //  Of generation 1, on the Pokemon itself.
    //  Not of the data: what the battle needs besides.
    TRAPPED, PERISH, FLASH_FIRE, UNBURDEN, SLOW_START, CHARGING, DYNAMAX, TRUANT, CHOICE_LOCK, TRANSFORMED,
    PROTOSYNTHESIS, QUARK_DRIVE,
    OTHER,
    COUNT,
};
static_assert((size_t)Volatile::COUNT <= 128);


//  What a hit does besides its damage.
struct Effect{
    bool any = false;
    bool has_boosts = false;
    int8_t boosts[STATS] = {};
    Status status = Status::NONE;
    Volatile volatile_status = Volatile::NONE;
    SideCondition side = SideCondition::NONE;
    Weather weather = Weather::NONE;
    Terrain terrain = Terrain::NONE;
};
struct Secondary{
    uint8_t chance = 100;
    Effect foe;
    Effect self;
};

enum class Category : uint8_t{
    PHYSICAL, SPECIAL, STATUS,
};
enum class Target : uint8_t{
    FOE, SELF, FOE_SIDE, OWN_SIDE, ALL,
};
enum MoveFlag : uint32_t{
    F_CONTACT       = 1 << 0,
    F_PROTECT       = 1 << 1,
    F_SOUND         = 1 << 2,
    F_PUNCH         = 1 << 3,
    F_BITE          = 1 << 4,
    F_BULLET        = 1 << 5,
    F_POWDER        = 1 << 6,
    F_PULSE         = 1 << 7,
    F_SLICING       = 1 << 8,
    F_WIND          = 1 << 9,
    F_RECHARGE      = 1 << 10,
    F_CHARGE        = 1 << 11,
    F_HEAL          = 1 << 12,
    F_DEFROST       = 1 << 13,
    F_REFLECTABLE   = 1 << 14,
    F_BYPASS_SUB    = 1 << 15,
    F_GRAVITY       = 1 << 16,
    F_DANCE         = 1 << 17,
    F_FUTURE        = 1 << 18,
    F_FAIL_ENCORE   = 1 << 19,
    F_NO_SLEEPTALK  = 1 << 20,
    F_FAIL_COPYCAT  = 1 << 21,
    //  Not one of Showdown's flags.
    F_STALLING      = 1 << 24,  //  Protect and the like: fails more often when repeated
    F_SLEEP_USABLE  = 1 << 25,
    F_BREAKS_PROTECT = 1 << 26,
    F_IGNORE_ABILITY = 1 << 27,
    F_IGNORE_DEFENSIVE = 1 << 28,
    F_IGNORE_EVASION = 1 << 29,
    F_THAWS_TARGET  = 1 << 30,
};

struct Move{
    bool exists = false;
    M id = M::NONE;
    std::string name;
    Type type = Type::NONE;
    Category category = Category::PHYSICAL;
    Target target = Target::FOE;
    int16_t power = 0;
    uint8_t accuracy = 0;       //  0: cannot miss
    uint8_t pp = 0;             //  With PP Ups.
    int8_t priority = 0;
    uint32_t flags = 0;
    int8_t crit_ratio = 1;
    int8_t will_crit = -1;      //  0: never, 1: always
    uint8_t hits_least = 1, hits_most = 1;
    bool multi_accuracy = false;
    uint8_t drain[2] = {0, 1};
    uint8_t recoil[2] = {0, 1};
    uint8_t heal[2] = {0, 1};
    uint8_t self_destruct = 0;  //  1: always, 2: if it hits
    bool ohko = false;
    int16_t fixed_damage = 0;   //  -1: the level
    enum class Pivot : uint8_t{
        NONE, YES, BATON_PASS, SHED_TAIL,
    } pivot = Pivot::NONE;
    bool drags = false;
    bool crash = false;
    bool half_recoil = false;   //  Mind Blown, Steel Beam, Chloroblast
    bool ignores_immunity = false;
    int8_t offense = -1;        //  Another stat than its category has: Body Press
    int8_t defense = -1;        //  Psyshock
    bool foes_offense = false;  //  Foul Play
    bool sheer_force = false;
    bool is_z = false;
    bool is_max = false;
    int16_t z_power = 0;
    int16_t max_power = 0;
    int8_t z_boosts[STATS] = {};
    Effect effect;
    Effect self;
    std::vector<Secondary> secondaries;

    bool has(MoveFlag flag) const{ return (flags & flag) != 0; }
    bool status() const{ return category == Category::STATUS; }
};

struct Species{
    bool exists = false;
    std::string id;
    std::string name;
    Type types[2] = {Type::NONE, Type::NONE};
    uint8_t hp = 0;
    uint8_t stats[5] = {};
    int weight = 0;             //  hectograms
    bool nfe = false;           //  It can still evolve.
    bool mega = false;
    I needs_item = I::NONE;     //  The Mega Stone, the plate...
    std::vector<A> abilities;
    uint16_t base = 0;          //  Of a forme: the species. Else itself.
    uint8_t gender = 0;         //  'N' for none, or 0.
};

struct Item{
    bool exists = false;
    std::string name;
    bool berry = false;
    bool choice = false;
    bool z_crystal = false;
    Type type = Type::NONE;     //  Of a plate, a memory, a drive or a Z-Crystal.
    M z_move = M::NONE;         //  A Z-Move of one Pokemon,
    M z_from = M::NONE;         //  and the move it takes the place of.
    int16_t fling = 0;
    Type boosts = Type::NONE;   //  Charcoal, a plate: the moves of this type
    Type gem = Type::NONE;
    Type resists = Type::NONE;  //  A berry against this type.
    //  The species it turns into another: a number of species(), and the Mega.
    std::vector<std::pair<uint16_t, uint16_t>> mega;
};

struct Ability{
    bool exists = false;
    std::string name;
    bool breakable = false;     //  Mold Breaker goes through it.
    bool cannot_suppress = false;
};

struct Nature{
    int8_t plus = -1, minus = -1;
};


//  A set that Pokemon of a species have.
struct KnownSet{
    uint32_t times = 1;         //  How often it was seen.
    uint8_t level = 100;
    std::vector<M> moves;
    A ability = A::NONE;
    I item = I::NONE;
    Type tera = Type::NONE;
    uint8_t evs[6] = {};        //  HP first
    uint8_t ivs[6] = {};
    Nature nature;
    bool gigantamax = false;
};


//  One generation. "table": 1 to 9, and 10 for Pokemon Champions.
class Dex{
public:
    static constexpr int CHAMPIONS = 10;

    //  Loads it the first time (some tens of milliseconds). Throws an
    //  InternalProgramError when the data is not there.
    static std::shared_ptr<const Dex> get(int table);

    int table() const{ return m_table; }
    //  The rules: 9 for Champions.
    int gen() const{ return m_table == CHAMPIONS ? 9 : m_table; }
    bool champions() const{ return m_table == CHAMPIONS; }

    const Move& move(M id) const{ return m_moves[(size_t)id]; }
    const Item& item(I id) const{ return m_items[(size_t)id]; }
    const Ability& ability(A id) const{ return m_abilities[(size_t)id]; }
    const Species& species(uint16_t id) const{ return m_species[id]; }
    size_t species_count() const{ return m_species.size(); }
    size_t move_count() const{ return m_moves.size(); }
    size_t item_count() const{ return m_items.size(); }

    //  By the name or the id, whatever the capitals and the spaces. 0 / NONE: there is none.
    uint16_t find_species(const std::string& name) const;
    M find_move(const std::string& name) const;
    I find_item(const std::string& name) const;
    A find_ability(const std::string& name) const;
    static Type find_type(const std::string& name);
    static const char* type_name(Type type);
    static Nature find_nature(const std::string& name);

    //  In halves: 0, 1, 2 (neutral) or 4.
    int effectiveness(Type attack, Type defend) const{ return m_chart[(size_t)attack][(size_t)defend]; }

    //  "random": of the random battles. Otherwise what players use, as far as that
    //  is known, and else those of the random battles. Never null, may be empty.
    const std::vector<KnownSet>& sets(uint16_t species, bool random) const;
    //  The species that random teams have.
    const std::vector<uint16_t>& random_species() const{ return m_random_species; }

    //  HP first. As the games calculate them.
    void stats(uint16_t species, int level, const uint8_t evs[6], const uint8_t ivs[6], Nature nature, uint16_t out[6]) const;

private:
    struct Loader;
    int m_table = 9;
    std::vector<Move> m_moves;
    std::vector<Item> m_items;
    std::vector<Ability> m_abilities;
    std::vector<Species> m_species;
    std::unordered_map<std::string, uint16_t> m_species_ids, m_move_ids, m_item_ids, m_ability_ids;
    int m_chart[TYPES][TYPES] = {};
    std::vector<std::vector<KnownSet>> m_random, m_usual;
    std::vector<uint16_t> m_random_species;
};

//  Small letters and digits only: how Showdown compares names.
std::string to_showdown_id(const std::string& name);



}
}
}
#endif
