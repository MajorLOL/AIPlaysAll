/*  RSE Egg Core
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonRSE_EggCore.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace Pokemon;


namespace{

//  How often each method comes, in the order of EGG_METHODS. An estimate of players who breed on a GBA: 85 to 90%
//  normal.
const double METHOD_SHARES[] = {0.86, 0.07, 0.07};

bool egg_comes(uint16_t roll, AdvEggCompatibility compatibility){
    const uint32_t percent = roll * 100u / 65535u;
    switch (compatibility){
    case AdvEggCompatibility::low:
        return percent < 20;
    case AdvEggCompatibility::medium:
        return percent < 50;
    case AdvEggCompatibility::high:
        return percent < 70;
    }
    return false;
}

//  Never 0: that means "no egg".
uint16_t low_half(uint16_t number){
    return static_cast<uint16_t>(number % 0xfffe + 1);
}

//  The IVs in the order of the game: HP, Attack, Defense, Speed, Sp. Atk, Sp. Def.
using GameIVs = std::array<uint8_t, 6>;
GameIVs game_order(const AdvIVs& ivs){
    return {ivs.hp, ivs.attack, ivs.defense, ivs.speed, ivs.spatk, ivs.spdef};
}
AdvIVs from_game_order(const GameIVs& ivs){
    AdvIVs ret;
    ret.hp = ivs[0];
    ret.attack = ivs[1];
    ret.defense = ivs[2];
    ret.speed = ivs[3];
    ret.spatk = ivs[4];
    ret.spdef = ivs[5];
    return ret;
}

//  The stats that come from a parent. The game means to take each stat off the list once it was drawn, but it takes
//  another one off: in Emerald the first, then the second; in Ruby and Sapphire the one in the place with the number
//  of the stat. So one stat can be drawn twice.
std::array<uint8_t, 3> inherited_stats(RngStream& numbers, bool emerald){
    std::array<uint8_t, 6> list{0, 1, 2, 3, 4, 5};
    std::array<uint8_t, 3> ret{};
    for (uint8_t c = 0; c < 3; c++){
        ret[c] = list[numbers.next() % (6 - c)];
        //  The last place keeps what it had.
        for (size_t place = emerald ? c : ret[c]; place + 1 < 6; place++){
            list[place] = list[place + 1];
        }
    }
    return ret;
}

}   //  namespace


const char* egg_method_name(EggMethod method){
    switch (method){
    case EggMethod::NORMAL:
        return "Normal";
    case EggMethod::SPLIT:
        return "Split";
    case EggMethod::ALTERNATE:
        return "Alternate";
    }
    return "";
}

int iv_total(const AdvIVs& ivs){
    return ivs.hp + ivs.attack + ivs.defense + ivs.spatk + ivs.spdef + ivs.speed;
}
double egg_method_share(EggMethod method){
    return METHOD_SHARES[static_cast<size_t>(method)];
}

std::string egg_text(uint32_t pid, int16_t gender_threshold, const RngFilters& wanted){
    const AdvPokemonResult egg = egg_result(pid, AdvIVs{});
    std::string ret = nature_to_string(egg.nature);
    const AdvGender gender = gender_from_gender_value(egg.gender, gender_threshold);
    if (gender != AdvGender::Any){
        ret += ", " + gender_to_string(gender);
    }
    ret += egg.ability == AdvAbility::Zero ? ", first ability" : ", second ability";
    if ((wanted.tid != 0 || wanted.sid != 0) && is_shiny(egg.pid, wanted.tid, wanted.sid)){
        ret += ", shiny";
    }
    return ret;
}

std::string ivs_text(const AdvIVs& ivs){
    std::string ret;
    for (uint8_t iv : {ivs.hp, ivs.attack, ivs.defense, ivs.spatk, ivs.spdef, ivs.speed}){
        ret += (ret.empty() ? "" : "/") + std::to_string(iv);
    }
    return ret;
}


std::optional<uint32_t> emerald_egg_pid(uint32_t advance, int calibration, AdvEggCompatibility compatibility){
    if (advance == 0){
        return std::nullopt;
    }
    //  The roll is the number before the one that the tools count.
    const uint32_t roll = rng_state(EMERALD_SEED, advance);
    if (!egg_comes(rng_output(roll), compatibility)){
        return std::nullopt;
    }
    return (static_cast<uint32_t>(emerald_egg_high(advance, calibration)) << 16) | low_half(rng_output(rng_next(roll)));
}
uint16_t emerald_egg_high(uint32_t advance, int calibration){
    const uint16_t timer = static_cast<uint16_t>(static_cast<int64_t>(advance) - calibration);
    return rng_output(rng_next(timer));
}
std::optional<uint16_t> ruby_sapphire_egg_low(uint16_t seed, uint32_t advance, AdvEggCompatibility compatibility){
    const uint32_t roll = rng_next(rng_state(seed, advance));
    if (!egg_comes(rng_output(roll), compatibility)){
        return std::nullopt;
    }
    return low_half(rng_output(rng_next(roll)));
}
uint16_t ruby_sapphire_egg_high(uint16_t seed, uint32_t advance){
    return rng_output(rng_next(rng_state(seed, advance)));
}

AdvIVs egg_ivs(RseGame game, uint16_t seed, uint32_t advance, EggMethod method, const EggParents& parents){
    RngStream numbers(rng_state(seed, advance));
    const bool emerald = game == RseGame::EMERALD;
    if (!emerald){
        //  The high half of the PID, and the interrupt after it.
        numbers.skip(method == EggMethod::SPLIT ? 1 : 2);
    }
    const uint16_t first = numbers.next();
    if (method == EggMethod::SPLIT){
        numbers.skip(1);
    }
    const uint16_t second = numbers.next();
    numbers.skip(method == EggMethod::ALTERNATE ? 2 : 1);

    GameIVs ivs{
        static_cast<uint8_t>(first & 31), static_cast<uint8_t>((first >> 5) & 31), static_cast<uint8_t>((first >> 10) & 31),
        static_cast<uint8_t>(second & 31), static_cast<uint8_t>((second >> 5) & 31), static_cast<uint8_t>((second >> 10) & 31),
    };
    const std::array<uint8_t, 3> stats = inherited_stats(numbers, emerald);
    const GameIVs a = game_order(parents.a);
    const GameIVs b = game_order(parents.b);
    for (uint8_t stat : stats){
        ivs[stat] = numbers.next() % 2 == 0 ? a[stat] : b[stat];
    }
    return from_game_order(ivs);
}

AdvPokemonResult egg_result(uint32_t pid, const AdvIVs& ivs){
    AdvPokemonResult ret{};
    ret.pid = pid;
    ret.gender = static_cast<uint8_t>(pid & 0xff);
    ret.nature = static_cast<AdvNature>(pid % 25);
    ret.ability = (pid & 1) == 0 ? AdvAbility::Zero : AdvAbility::One;
    ret.ivs = ivs;
    return ret;
}

std::optional<bool> egg_species_bit(const std::string& species){
    if (species == "nidoran-f" || species == "illumise"){
        return false;
    }
    if (species == "nidoran-m" || species == "volbeat"){
        return true;
    }
    return std::nullopt;
}
bool has_species_bit(uint32_t pid, const std::optional<bool>& bit){
    return !bit || *bit == ((pid & 0x8000) != 0);
}


////////////////////////////////////////////////////////////////////////////////////////////
//  Searching.

std::vector<HeldEgg> search_held(
    const RngFilters& wanted, int16_t gender_threshold, AdvEggCompatibility compatibility,
    int base_calibration, int most_bags, uint32_t bag_pictures,
    uint32_t first_advance, uint32_t last_advance, size_t max_results,
    const std::optional<bool>& species_bit
){
    RngFilters pid_only = wanted;
    pid_only.min_ivs = AdvIVs{};
    std::vector<HeldEgg> ret;
    for (uint32_t advance = std::max<uint32_t>(first_advance, 1); advance <= last_advance && ret.size() < max_results; advance++){
        for (int bags = 0; bags <= most_bags; bags++){
            if (advance < first_advance + static_cast<uint32_t>(bags) * bag_pictures){
                break;
            }
            const int calibration = base_calibration + CALIBRATION_PER_BAG * bags;
            const std::optional<uint32_t> pid = emerald_egg_pid(advance, calibration, compatibility);
            //  The bag does not change this half.
            if (!pid || !has_species_bit(*pid, species_bit)){
                break;
            }
            if (passes(egg_result(*pid, AdvIVs{}), pid_only, gender_threshold)){
                ret.emplace_back(HeldEgg{advance, bags, calibration, *pid});
                break;
            }
        }
    }
    return ret;
}

static bool high_enough(const AdvIVs& ivs, const AdvIVs& min){
    return ivs.hp >= min.hp && ivs.attack >= min.attack && ivs.defense >= min.defense
        && ivs.spatk >= min.spatk && ivs.spdef >= min.spdef && ivs.speed >= min.speed;
}

std::vector<PickupEgg> search_pickup(
    const AdvIVs& min_ivs, const EggParents& parents,
    uint32_t first_advance, uint32_t last_advance, size_t max_results
){
    //  Good with every method, with the usual one, with a rare one.
    auto grade = [](const PickupEgg& egg){
        return egg.chance > 0.99 ? 2 : egg.chance >= METHOD_SHARES[0] ? 1 : 0;
    };
    auto better = [&](const PickupEgg& x, const PickupEgg& y){
        if (grade(x) != grade(y)){
            return grade(x) > grade(y);
        }
        return x.total != y.total ? x.total > y.total : x.advance < y.advance;
    };
    std::vector<PickupEgg> ret;
    for (uint32_t advance = first_advance; advance <= last_advance; advance++){
        PickupEgg egg;
        egg.advance = advance;
        for (size_t c = 0; c < 3; c++){
            egg.ivs[c] = egg_ivs(RseGame::EMERALD, EMERALD_SEED, advance, EGG_METHODS[c], parents);
            if (high_enough(egg.ivs[c], min_ivs)){
                egg.chance += METHOD_SHARES[c];
            }
            egg.total += METHOD_SHARES[c] * iv_total(egg.ivs[c]);
        }
        if (egg.chance <= 0){
            continue;
        }
        const auto place = std::upper_bound(ret.begin(), ret.end(), egg, better);
        if (place == ret.end() && ret.size() >= max_results){
            continue;
        }
        ret.insert(place, egg);
        if (ret.size() > max_results){
            ret.pop_back();
        }
    }
    return ret;
}

std::vector<SplitEgg> search_ruby_sapphire(
    uint16_t seed, const RngFilters& wanted, int16_t gender_threshold, const EggParents& parents,
    uint32_t first_advance, uint32_t last_advance, size_t max_results,
    const std::optional<bool>& species_bit
){
    //  Enough of each to find a shiny one among all pairs, and no more than a second of work.
    const size_t MOST_PICKUPS = 4000;
    const size_t MOST_HELDS = 40000;

    struct Pickup{
        uint32_t advance;
        uint16_t high;
        AdvIVs ivs;
        int total;
    };
    std::vector<Pickup> pickups;
    for (uint32_t advance = first_advance; advance <= last_advance; advance++){
        const AdvIVs ivs = egg_ivs(RseGame::RUBY, seed, advance, EggMethod::NORMAL, parents);
        if (high_enough(ivs, wanted.min_ivs)){
            pickups.emplace_back(Pickup{advance, ruby_sapphire_egg_high(seed, advance), ivs, iv_total(ivs)});
        }
    }
    std::stable_sort(pickups.begin(), pickups.end(), [](const Pickup& x, const Pickup& y){ return x.total > y.total; });
    if (pickups.size() > MOST_PICKUPS){
        pickups.resize(MOST_PICKUPS);
    }

    struct Held{
        uint32_t advance;
        uint16_t low;
    };
    std::vector<Held> helds;
    for (uint32_t advance = first_advance; advance <= last_advance && helds.size() < MOST_HELDS; advance++){
        const std::optional<uint16_t> low = ruby_sapphire_egg_low(seed, advance, parents.compatibility);
        if (low && has_species_bit(*low, species_bit)){
            helds.emplace_back(Held{advance, *low});
        }
    }

    std::vector<SplitEgg> ret;
    for (const Pickup& pickup : pickups){
        for (const Held& held : helds){
            const uint32_t pid = (static_cast<uint32_t>(pickup.high) << 16) | held.low;
            if (wanted.shiny && !is_shiny(pid, wanted.tid, wanted.sid)){
                continue;
            }
            const AdvPokemonResult pokemon = egg_result(pid, pickup.ivs);
            if (passes(pokemon, wanted, gender_threshold)){
                ret.emplace_back(SplitEgg{held.advance, pickup.advance, pokemon});
                break;
            }
        }
        if (ret.size() >= max_results){
            break;
        }
    }
    return ret;
}



////////////////////////////////////////////////////////////////////////////////////////////
//  Tests

namespace{

class Test_EggCore : public UnitTest{
public:
    Test_EggCore()
        : UnitTest("PokemonRSE::Rng - Eggs")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  Emerald: eggs that players published, with the advance and the calibration.
        const struct{
            uint32_t advance;
            int calibration;
            uint32_t pid;
        } EMERALD[] = {
            {2001, 0, 0x1f0bc372},
            {2001, 1, 0xdd45c372},
            {549, 20, 0xeac8d069},
            {799, 19, 0x6837e307},
            {93877, 77, 0xee43cbbd},
        };
        for (const auto& egg : EMERALD){
            const std::optional<uint32_t> pid = emerald_egg_pid(egg.advance, egg.calibration, AdvEggCompatibility::medium);
            if (!pid || *pid != egg.pid){
                return "Emerald, advance " + std::to_string(egg.advance) + ": PID " + (pid ? std::to_string(*pid) : "none");
            }
        }

        //  Places in Emerald where every method gives almost the same egg, also published. From state to state: the
        //  advance of a public seed. 0: from the parents.
        const struct{
            uint16_t seed;
            uint32_t advance;
            const char* ivs;
        } PLACES[] = {
            {0x8e94, 71600, "31/0/31/0/0/31"},
            {0xad91, 241717, "31/0/31/0/0/31"},
            {0xbcde, 53663, "31/0/31/0/0/30"},
            {0x0fff, 56116, "30/0/30/0/30/0"},
            {0x4c19, 233406, "31/0/30/31/0/0"},
        };
        for (const auto& place : PLACES){
            for (EggMethod method : EGG_METHODS){
                const std::string ivs = ivs_text(egg_ivs(RseGame::EMERALD, place.seed, place.advance, method, EggParents{}));
                if (ivs != place.ivs){
                    return std::string("Emerald, ") + egg_method_name(method) + ", advance " + std::to_string(place.advance) + ": " + ivs;
                }
            }
        }

        //  Two eggs from a Sapphire with a dry battery. The values of the parents that are not known are 1.
        const struct{
            uint32_t held;
            uint32_t pickup;
            uint32_t pid;
            const char* nature;
            const char* ivs;
        } SAPPHIRE[] = {
            {1219, 7290, 0x0c6f2ad9, "Relaxed", "21/31/4/31/14/3"},
            {1211, 7281, 0xb8e52a64, "Modest", "31/25/26/31/31/31"},
        };
        EggParents parents;
        parents.a.hp = parents.a.attack = parents.a.spatk = parents.a.speed = 1;
        parents.a.defense = 4;
        parents.a.spdef = 31;
        parents.b.hp = parents.b.attack = parents.b.spatk = parents.b.speed = 31;
        parents.b.defense = parents.b.spdef = 1;
        parents.compatibility = AdvEggCompatibility::medium;
        for (const auto& egg : SAPPHIRE){
            const std::optional<uint16_t> low = ruby_sapphire_egg_low(DRY_BATTERY_SEED, egg.held, parents.compatibility);
            if (!low){
                return "Sapphire, advance " + std::to_string(egg.held) + ": no egg";
            }
            const uint32_t pid = (static_cast<uint32_t>(ruby_sapphire_egg_high(DRY_BATTERY_SEED, egg.pickup)) << 16) | *low;
            const AdvPokemonResult result = egg_result(
                pid, egg_ivs(RseGame::SAPPHIRE, DRY_BATTERY_SEED, egg.pickup, EggMethod::NORMAL, parents)
            );
            if (pid != egg.pid || nature_to_string(result.nature) != egg.nature || ivs_text(result.ivs) != egg.ivs){
                return "Sapphire, advance " + std::to_string(egg.held) + ": " + ivs_text(result.ivs);
            }
        }

        //  The searches give what they promise.
        RngFilters wanted;
        wanted.shiny = true;
        wanted.tid = 43004;
        wanted.sid = 4161;
        wanted.gender = AdvGender::Female;
        wanted.min_ivs.hp = 25;
        wanted.min_ivs.speed = 31;
        parents.a.speed = 31;
        const std::vector<HeldEgg> helds = search_held(
            wanted, 126, AdvEggCompatibility::high, 18, 20, 200, 1000, 60000, 5
        );
        if (helds.empty()){
            return std::string("No shiny egg in Emerald.");
        }
        for (const HeldEgg& egg : helds){
            const std::optional<uint32_t> pid = emerald_egg_pid(egg.advance, 18 + 3 * egg.bags, AdvEggCompatibility::high);
            if (!pid || *pid != egg.pid || !is_shiny(egg.pid, 43004, 4161) || (egg.pid & 0xff) > 126 ||
                egg.advance < 1000 + 200 * static_cast<uint32_t>(egg.bags)
            ){
                return "A wrong egg at advance " + std::to_string(egg.advance);
            }
        }
        const std::vector<PickupEgg> pickups = search_pickup(wanted.min_ivs, parents, 1000, 60000, 10);
        if (pickups.size() != 10 || pickups[0].chance < 0.99){
            return std::string("No pickup that is good with every method.");
        }
        for (size_t c = 0; c < pickups.size(); c++){
            const AdvIVs ivs = egg_ivs(RseGame::EMERALD, EMERALD_SEED, pickups[c].advance, EggMethod::NORMAL, parents);
            if (ivs.speed != 31 || ivs.hp < 25 || (c > 0 && pickups[c].chance > pickups[c - 1].chance + 0.001)){
                return "A wrong pickup at advance " + std::to_string(pickups[c].advance);
            }
        }
        const std::vector<SplitEgg> eggs = search_ruby_sapphire(DRY_BATTERY_SEED, wanted, 126, parents, 1000, 40000, 5);
        if (eggs.empty()){
            return std::string("No shiny egg in Ruby.");
        }
        for (const SplitEgg& egg : eggs){
            const uint32_t pid =
                (static_cast<uint32_t>(ruby_sapphire_egg_high(DRY_BATTERY_SEED, egg.pickup_advance)) << 16) |
                ruby_sapphire_egg_low(DRY_BATTERY_SEED, egg.held_advance, parents.compatibility).value_or(0);
            if (pid != egg.pokemon.pid || !passes(egg.pokemon, wanted, 126)){
                return "A wrong egg in Ruby at advance " + std::to_string(egg.held_advance);
            }
        }

        //  A Nidoran or an Illumise has two kinds of eggs.
        for (const char* species : {"nidoran-f", "nidoran-m", "illumise", "volbeat"}){
            const std::optional<bool> bit = egg_species_bit(species);
            const bool male = std::string(species) == "nidoran-m" || std::string(species) == "volbeat";
            if (!bit || *bit != male){
                return std::string("The wrong kind of egg for ") + species;
            }
            const std::vector<HeldEgg> kinds = search_held(
                RngFilters(), 126, AdvEggCompatibility::high, 18, 0, 0, 1000, 60000, 20, bit
            );
            const std::vector<SplitEgg> pairs = search_ruby_sapphire(
                DRY_BATTERY_SEED, RngFilters(), 126, parents, 1000, 2000, 5, bit
            );
            if (kinds.size() != 20 || pairs.size() != 5){
                return std::string("Too few eggs for ") + species;
            }
            for (const HeldEgg& egg : kinds){
                if (((egg.pid & 0x8000) != 0) != male){
                    return std::string("An egg of the other kind for ") + species;
                }
            }
            for (const SplitEgg& egg : pairs){
                if (((egg.pokemon.pid & 0x8000) != 0) != male){
                    return std::string("An egg of the other kind in Ruby for ") + species;
                }
            }
        }
        if (egg_species_bit("pikachu")){
            return std::string("Pikachu has one kind of egg.");
        }
        return true;
    }
};

}   //  namespace

void add_tests_EggCore(UnitTestDatabase& database){
    database.add<Test_EggCore>();
}



}
}
}
