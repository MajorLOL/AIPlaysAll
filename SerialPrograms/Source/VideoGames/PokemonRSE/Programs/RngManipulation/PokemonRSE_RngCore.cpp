/*  RSE RNG Core
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <map>
#include "PokemonRSE_RngCore.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace Pokemon;



uint32_t rng_skip(uint32_t state, int64_t advances){
    //  A step is x -> a * x + c. Two of those in a row are one again, so the steps can be doubled. Going back is going
    //  on by what is left of the 2^32.
    uint32_t left = static_cast<uint32_t>(static_cast<uint64_t>(advances) & 0xffffffff);
    uint32_t a = 0x41c64e6d;
    uint32_t c = 0x6073;
    while (left != 0){
        if (left & 1){
            state = state * a + c;
        }
        c = c * a + c;
        a = a * a;
        left >>= 1;
    }
    return state;
}

uint32_t rng_distance(uint32_t from, uint32_t to){
    //  Bit n of the state only depends on the bits below it, and 2^n steps always turn bit n over while they leave
    //  those below it alone: from the lowest bit up, each bit of the distance follows.
    uint32_t a = 0x41c64e6d;
    uint32_t c = 0x6073;
    uint32_t distance = 0;
    for (uint32_t bit = 1; bit != 0 && from != to; bit <<= 1){
        if ((from ^ to) & bit){
            from = from * a + c;
            distance |= bit;
        }
        c = c * a + c;
        a = a * a;
    }
    return distance;
}


uint16_t clock_seed(uint32_t days, uint8_t hour, uint8_t minute){
    const uint32_t minutes = days * 24 * 60 + hour * 60u + minute;
    return static_cast<uint16_t>((minutes >> 16) ^ (minutes & 0xffff));
}

uint32_t load_save_advances(RseGame game, bool tv_programs){
    return (game == RseGame::EMERALD ? 3 : 0) + (tv_programs ? 1 : 0);
}


static AdvPokemonResult make_pokemon(uint32_t pid, uint16_t iv_word0, uint16_t iv_word1){
    AdvIVs ivs;
    ivs.hp      = static_cast<uint8_t>((iv_word0 >>  0) & 31);
    ivs.attack  = static_cast<uint8_t>((iv_word0 >>  5) & 31);
    ivs.defense = static_cast<uint8_t>((iv_word0 >> 10) & 31);
    ivs.speed   = static_cast<uint8_t>((iv_word1 >>  0) & 31);
    ivs.spatk   = static_cast<uint8_t>((iv_word1 >>  5) & 31);
    ivs.spdef   = static_cast<uint8_t>((iv_word1 >> 10) & 31);
    return {
        pid,
        static_cast<uint8_t>(pid & 0xff),
        static_cast<AdvNature>(pid % 25),
        static_cast<AdvAbility>(pid & 1),
        ivs
    };
}

AdvPokemonResult method1_pokemon(uint32_t state){
    RngStream rng(state);
    const uint32_t pid = rng.next32();
    const uint16_t iv_word0 = rng.next();
    const uint16_t iv_word1 = rng.next();
    return make_pokemon(pid, iv_word0, iv_word1);
}

AdvShinyType shiny_type(uint32_t pid, uint16_t tid, uint16_t sid){
    const uint16_t value = shiny_value(pid, tid, sid);
    if (value == 0){
        return AdvShinyType::Square;
    }
    return value < 8 ? AdvShinyType::Star : AdvShinyType::Normal;
}


AdvPokemonResult roamer_pokemon(uint32_t state, RseGame game){
    AdvPokemonResult ret = method1_pokemon(state);
    if (game != RseGame::EMERALD){
        const uint8_t hp = ret.ivs.hp;
        const uint8_t attack = ret.ivs.attack & 7;
        ret.ivs = AdvIVs();
        ret.ivs.hp = hp;
        ret.ivs.attack = attack;
    }
    return ret;
}



////////////////////////////////////////////////////////////////////////////////////////////
//  Wild Pokemon.

//  "poochyena 2-3,wurmple 2"
static std::vector<WildSlot> parse_slots(const std::string& text){
    std::vector<WildSlot> ret;
    size_t start = 0;
    while (start < text.size()){
        const size_t end = std::min(text.find(',', start), text.size());
        const std::string part = text.substr(start, end - start);
        const size_t space = part.find(' ');
        const size_t dash = part.find('-', space);
        WildSlot slot;
        slot.species = part.substr(0, space);
        slot.min_level = static_cast<uint8_t>(std::stoi(part.substr(space + 1)));
        slot.max_level = dash == std::string::npos
            ? slot.min_level
            : static_cast<uint8_t>(std::stoi(part.substr(dash + 1)));
        ret.emplace_back(std::move(slot));
        start = end + 1;
    }
    return ret;
}

std::vector<WildPlace> wild_places(RseGame game, WildKind kind){
    const uint8_t bit = game == RseGame::RUBY ? 1 : game == RseGame::SAPPHIRE ? 2 : 4;
    std::vector<WildPlace> ret;
    for (const RngData::Place& place : RngData::PLACES){
        if (place.kind == kind && (place.games & bit)){
            ret.emplace_back(WildPlace{place.name, place.kind, place.rate, parse_slots(place.slots)});
        }
    }
    return ret;
}

uint8_t wild_slot(WildKind kind, uint16_t number){
    //  Where each slot ends, out of 100.
    static constexpr uint8_t GRASS[]     = {20, 40, 50, 60, 70, 80, 85, 90, 94, 98, 99, 100};
    static constexpr uint8_t WATER[]     = {60, 90, 95, 99, 100};
    static constexpr uint8_t OLD_ROD[]   = {70, 100};
    static constexpr uint8_t GOOD_ROD[]  = {60, 80, 100};
    static constexpr uint8_t SUPER_ROD[] = {40, 80, 95, 99, 100};
    const uint8_t* ends = GRASS;
    switch (kind){
    case WildKind::GRASS:       ends = GRASS;       break;
    case WildKind::WATER:
    case WildKind::ROCK_SMASH:  ends = WATER;       break;
    case WildKind::OLD_ROD:     ends = OLD_ROD;     break;
    case WildKind::GOOD_ROD:    ends = GOOD_ROD;    break;
    case WildKind::SUPER_ROD:   ends = SUPER_ROD;   break;
    }
    const uint8_t roll = static_cast<uint8_t>(number % 100);
    uint8_t slot = 0;
    while (roll >= ends[slot]){
        slot++;
    }
    return slot;
}

WildMethod usual_method(RseGame game){
    return game == RseGame::EMERALD ? WildMethod::H2 : WildMethod::H1;
}
uint32_t max_rejected_pids(RseGame game){
    return game == RseGame::EMERALD ? 95 : 210;
}

WildPokemon wild_pokemon(
    uint32_t state, const WildPlace& place, WildMethod method,
    std::optional<AdvNature> synchronize
){
    WildPokemon ret;
    RngStream rng(state);
    if (place.kind == WildKind::ROCK_SMASH && rng.next() % 2880 >= place.rate * 16){
        ret.end_state = rng.state();
        return ret;
    }
    ret.appears = true;
    ret.slot = wild_slot(place.kind, rng.next());
    const WildSlot& slot = place.slots[ret.slot];
    ret.level = static_cast<uint8_t>(slot.min_level + rng.next() % (slot.max_level - slot.min_level + 1));

    uint32_t nature;
    if (synchronize && rng.next() % 2 == 0){
        nature = static_cast<uint32_t>(*synchronize);
    }else{
        nature = rng.next() % 25;
    }

    uint32_t pid = rng.next32();
    while (pid % 25 != nature){
        ret.rejected_pids++;
        pid = rng.next32();
    }

    if (method == WildMethod::H2){
        rng.skip(1);
    }
    const uint16_t iv_word0 = rng.next();
    if (method == WildMethod::H4){
        rng.skip(1);
    }
    const uint16_t iv_word1 = rng.next();
    ret.pokemon = make_pokemon(pid, iv_word0, iv_word1);
    ret.end_state = rng.state();
    return ret;
}


const SpeciesFacts* species_facts(const std::string& slug){
    static const std::map<std::string, SpeciesFacts> FACTS = []{
        std::map<std::string, SpeciesFacts> ret;
        for (const RngData::Species& item : RngData::SPECIES){
            ret[item.slug] = {item.catch_rate, item.water_or_bug, item.common, item.rare};
        }
        return ret;
    }();
    auto iter = FACTS.find(slug);
    return iter == FACTS.end() ? nullptr : &iter->second;
}

HeldItem held_item(uint32_t end_state, uint32_t delay, const SpeciesFacts& species){
    if (species.common_item == species.rare_item){
        return species.common_item.empty() ? HeldItem::NONE : HeldItem::COMMON;
    }
    const uint32_t roll = rng_output(rng_skip(end_state, delay)) % 100;
    if (roll < 45){
        return HeldItem::NONE;
    }
    if (roll < 95){
        return species.common_item.empty() ? HeldItem::NONE : HeldItem::COMMON;
    }
    return species.rare_item.empty() ? HeldItem::NONE : HeldItem::RARE;
}



////////////////////////////////////////////////////////////////////////////////////////////
//  Searching.

bool passes(const AdvPokemonResult& pokemon, const RngFilters& filters, int16_t gender_threshold){
    if (filters.shiny && !is_shiny(pokemon.pid, filters.tid, filters.sid)){
        return false;
    }
    if (!filters.natures.empty() &&
        std::find(filters.natures.begin(), filters.natures.end(), pokemon.nature) == filters.natures.end()
    ){
        return false;
    }
    if (filters.gender != AdvGender::Any){
        const AdvGender gender = gender_from_gender_value(pokemon.gender, gender_threshold);
        if (gender != AdvGender::Any && gender != filters.gender){
            return false;
        }
    }
    if (filters.ability != AdvAbility::Any && filters.ability != pokemon.ability){
        return false;
    }
    const AdvIVs& ivs = pokemon.ivs;
    const AdvIVs& min = filters.min_ivs;
    return ivs.hp >= min.hp && ivs.attack >= min.attack && ivs.defense >= min.defense
        && ivs.spatk >= min.spatk && ivs.spdef >= min.spdef && ivs.speed >= min.speed;
}

std::vector<RngTarget> search_method1(
    uint16_t seed, const RngFilters& filters, int16_t gender_threshold,
    uint32_t min_advance, uint32_t max_advance, size_t max_results
){
    std::vector<RngTarget> ret;
    uint32_t state = rng_state(seed, min_advance);
    for (uint64_t advance = min_advance; advance <= max_advance && ret.size() < max_results; advance++){
        RngTarget target;
        target.pokemon = method1_pokemon(state);
        if (passes(target.pokemon, filters, gender_threshold)){
            target.advance = static_cast<uint32_t>(advance);
            ret.emplace_back(target);
        }
        state = rng_next(state);
    }
    return ret;
}

std::vector<RngTarget> search_wild(
    RseGame game, uint16_t seed, const WildPlace& place, WildMethod method,
    std::optional<AdvNature> synchronize,
    const RngFilters& filters, int16_t gender_threshold,
    uint32_t min_advance, uint32_t max_advance, size_t max_results
){
    std::vector<RngTarget> ret;
    const SpeciesFacts* facts = filters.species.empty() ? nullptr : species_facts(filters.species);
    uint32_t state = rng_state(seed, min_advance);
    for (uint64_t advance = min_advance; advance <= max_advance && ret.size() < max_results; advance++, state = rng_next(state)){
        const WildPokemon wild = wild_pokemon(state, place, method, synchronize);
        if (!wild.appears || wild.rejected_pids > max_rejected_pids(game)){
            continue;
        }
        if (!filters.species.empty() && place.slots[wild.slot].species != filters.species){
            continue;
        }
        if (!passes(wild.pokemon, filters, gender_threshold)){
            continue;
        }
        RngTarget target;
        if (facts != nullptr){
            target.item = held_item(wild.end_state, filters.item_delay, *facts);
        }
        if (filters.item != HeldItem::NONE && target.item != filters.item){
            continue;
        }
        target.advance = static_cast<uint32_t>(advance);
        target.pokemon = wild.pokemon;
        target.slot = wild.slot;
        target.level = wild.level;
        target.rejected_pids = wild.rejected_pids;
        ret.emplace_back(target);
    }
    return ret;
}


static bool in_range(uint8_t iv, const IvRange& range){
    return (range.low < 0 || iv >= range.low) && (range.high < 0 || iv <= range.high);
}

bool fits_reading(const AdvPokemonResult& pokemon, const AdvRngFilters& reading, int16_t gender_threshold){
    if (reading.nature != AdvNature::Any && reading.nature != pokemon.nature){
        return false;
    }
    if (reading.gender != AdvGender::Any){
        const AdvGender gender = gender_from_gender_value(pokemon.gender, gender_threshold);
        if (gender != AdvGender::Any && gender != reading.gender){
            return false;
        }
    }
    if (reading.ability != AdvAbility::Any && reading.ability != pokemon.ability){
        return false;
    }
    return in_range(pokemon.ivs.hp,      reading.ivs.hp)
        && in_range(pokemon.ivs.attack,  reading.ivs.attack)
        && in_range(pokemon.ivs.defense, reading.ivs.defense)
        && in_range(pokemon.ivs.spatk,   reading.ivs.spatk)
        && in_range(pokemon.ivs.spdef,   reading.ivs.spdef)
        && in_range(pokemon.ivs.speed,   reading.ivs.speed);
}

bool fits_wild_reading(
    uint32_t state, const WildPlace& place, std::optional<AdvNature> synchronize,
    const AdvRngFilters& reading, int16_t gender_threshold
){
    for (WildMethod method : {WildMethod::H1, WildMethod::H2, WildMethod::H4}){
        const WildPokemon wild = wild_pokemon(state, place, method, synchronize);
        //  Slot, level and PID are the same for all three.
        if (!wild.appears){
            return false;
        }
        if (!reading.species.empty() && place.slots[wild.slot].species != reading.species){
            return false;
        }
        if (reading.level != 0 && reading.level != wild.level){
            return false;
        }
        if (fits_reading(wild.pokemon, reading, gender_threshold)){
            return true;
        }
    }
    return false;
}



////////////////////////////////////////////////////////////////////////////////////////////
//  Catching.

static uint32_t integer_sqrt(uint32_t x){
    uint32_t ret = 0;
    while ((ret + 1) * (ret + 1) <= x){
        ret++;
    }
    return ret;
}

uint32_t catch_threshold(
    const SpeciesFacts& species, uint8_t level, Ball ball,
    uint32_t hp, uint32_t max_hp, bool underwater, bool caught_before, uint32_t turn
){
    uint32_t tenths = 10;
    switch (ball){
    case Ball::MASTER:
        return 65536;
    case Ball::POKE:
    case Ball::LUXURY:
    case Ball::PREMIER:
        break;
    case Ball::GREAT:
        tenths = 15;
        break;
    case Ball::ULTRA:
        tenths = 20;
        break;
    case Ball::NET:
        tenths = species.water_or_bug ? 30 : 10;
        break;
    case Ball::NEST:
        tenths = level < 30 ? 40u - level : 10;
        break;
    case Ball::DIVE:
        tenths = underwater ? 35 : 10;
        break;
    case Ball::REPEAT:
        tenths = caught_before ? 30 : 10;
        break;
    case Ball::TIMER:
        tenths = std::min<uint32_t>(turn + 10, 40);
        break;
    }
    const uint32_t odds = (species.catch_rate * tenths / 10) * (max_hp * 3 - hp * 2) / (3 * max_hp);
    if (odds > 254){
        return 65536;
    }
    if (odds == 0){
        return 0;
    }
    return 1048560 / integer_sqrt(integer_sqrt(16711680 / odds));
}

int ball_shakes(uint32_t state, uint32_t threshold){
    if (threshold >= 65536){
        return 4;
    }
    RngStream rng(state);
    int shakes = 0;
    while (shakes < 4 && rng.next() < threshold){
        shakes++;
    }
    return shakes;
}
double catch_chance(uint32_t threshold){
    const double one = static_cast<double>(std::min<uint32_t>(threshold, 65536)) / 65536;
    return one * one * one * one;
}



}
}
}
