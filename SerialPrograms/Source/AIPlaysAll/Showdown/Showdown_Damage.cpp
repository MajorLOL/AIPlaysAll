/*  AIPlaysAll Pokemon Showdown: a battle in the head, the damage of a move
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The order of the steps and the rounding are those of Pokemon Showdown
 *  (sim/battle-actions.ts and the mods of the older generations).
 *
 */

#include <algorithm>
#include "Showdown_Battle.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{


namespace{

int modify(int value, uint32_t modifier){
    return (int)(((int64_t)value * modifier + 2047) >> 12);
}

//  The modifiers of one step are multiplied first and used at once.
struct Chain{
    int value;
    uint32_t modifier = 4096;

    explicit Chain(int p_value) : value(p_value){}
    void times(uint32_t part, uint32_t whole = 4096){
        const uint32_t next = whole == 4096 ? part : part * 4096 / whole;
        modifier = (uint32_t)(((uint64_t)modifier * next + 2048) >> 12);
    }
    //  Some do not wait for the others.
    void now(uint32_t part, uint32_t whole){
        value = modify(value, part * 4096 / whole);
    }
    int result() const{ return modifier == 4096 ? value : modify(value, modifier); }
};

bool pinched(const Mon& mon, int whole){
    return mon.hp * 3 <= whole;
}

}


int Damage::at(int roll) const{
    if (fixed >= 0){
        return fixed;
    }
    if (types == 0){
        return 0;
    }
    int damage = base;
    if (gen <= 2){
        return damage > 1 ? damage * (217 + roll) / 255 : damage;
    }
    if (gen != 3){
        damage = damage * (85 + roll) / 100;
    }
    if (stab != 4096){
        damage = modify(damage, stab);
    }
    for (int c = 8; c < types; c *= 2){
        damage *= 2;
    }
    for (int c = types; c < 8; c *= 2){
        damage /= 2;
    }
    if (halved){
        damage = modify(damage, 2048);
    }
    if (gen == 5 && damage == 0){
        damage = 1;
    }
    if (last != 4096){
        damage = modify(damage, last);
    }
    if (gen == 3){
        damage = damage * (85 + roll) / 100;
    }
    return std::max(damage, 1);
}


//  ---- Reading ----

A Battle::ability(int side) const{
    const Active& active = s->sides[side].active;
    const A own = active.ability;
    if (own == A::NONE || m_gen < 3){
        return A::NONE;
    }
    if (active.has(Volatile::GASTRO_ACID)){
        return A::NONE;
    }
    if (m_gen >= 8 && own != A::neutralizinggas && s->sides[1 - side].active.ability == A::neutralizinggas &&
        s->sides[1 - side].mon().hp > 0 && !m_dex.ability(own).cannot_suppress
    ){
        return A::NONE;
    }
    return own;
}

A Battle::foe_ability(int side) const{
    const A foe = ability(1 - side);
    if (s->mold && m_dex.ability(foe).breakable && item(1 - side) != I::abilityshield){
        return A::NONE;
    }
    return foe;
}

I Battle::item(int side) const{
    const I own = s->sides[side].mon().item;
    if (own == I::NONE || s->magic_room > 0){
        return I::NONE;
    }
    if (s->sides[side].active.ability == A::klutz && ability(side) == A::klutz){
        return I::NONE;
    }
    return own;
}

Weather Battle::weather() const{
    if (s->weather == Weather::NONE){
        return Weather::NONE;
    }
    for (int side = 0; side < 2; side++){
        const A own = ability(side);
        if ((own == A::cloudnine || own == A::airlock) && s->sides[side].mon().hp > 0){
            return Weather::NONE;
        }
    }
    return s->weather;
}

void Battle::types_of(int side, Type out[3]) const{
    const Active& active = s->sides[side].active;
    const Mon& mon = s->sides[side].mon();
    out[0] = active.types[0];
    out[1] = active.types[1];
    out[2] = active.extra_type;
    if (mon.terastallized && mon.build->tera != Type::STELLAR){
        out[0] = mon.build->tera;
        out[1] = out[2] = Type::NONE;
    }else if (active.has(Volatile::ROOST)){
        if (out[1] == Type::FLYING){
            out[1] = Type::NONE;
        }
        if (out[0] == Type::FLYING){
            out[0] = out[1] == Type::NONE ? (m_gen >= 5 ? Type::NORMAL : Type::NONE) : out[1];
            out[1] = Type::NONE;
        }
    }
}

bool Battle::has_type(int side, Type type) const{
    Type types[3];
    types_of(side, types);
    return types[0] == type || types[1] == type || types[2] == type;
}

bool Battle::grounded(State& state, int side){
    s = &state;
    const Active& active = state.sides[side].active;
    if (state.gravity > 0 || active.has(Volatile::INGRAIN) || active.has(Volatile::SMACK_DOWN) || item(side) == I::ironball){
        return true;
    }
    return !has_type(side, Type::FLYING) && ability(side) != A::levitate && active.magnet_rise == 0 && item(side) != I::airballoon;
}

int Battle::boosted(int stat, int boost) const{
    if (m_gen <= 2){
        static const int LOWER[] = {100, 66, 50, 40, 33, 28, 25};
        const int value = boost >= 0 ? stat * (2 + boost) / 2 : stat * LOWER[-boost] / 100;
        return std::clamp(value, 1, 999);
    }
    return boost >= 0 ? stat * (2 + boost) / 2 : stat * 2 / (2 - boost);
}

int Battle::max_hp(int side) const{
    const int hp = s->sides[side].mon().build->max_hp;
    return s->sides[side].active.dynamax > 0 && hp > 1 ? hp * 2 : hp;
}

int Battle::base_hp(int side) const{
    return s->sides[side].mon().build->max_hp;
}

int Battle::weight(int side) const{
    int value = m_dex.species(s->sides[side].active.species).weight;
    const A own = ability(side);
    if (own == A::heavymetal){
        value *= 2;
    }else if (own == A::lightmetal){
        value /= 2;
    }
    if (item(side) == I::floatstone){
        value /= 2;
    }
    return std::max(value, 1);
}

int Battle::speed(State& state, int side){
    s = &state;
    const Active& active = state.sides[side].active;
    const Mon& mon = state.sides[side].mon();
    int speed = boosted(active.stats[SPE], active.boosts[SPE]);
    if (m_gen == 1){
        for (int c = 0; c < active.slowed; c++){
            speed /= 4;
        }
        return std::max(1, speed);
    }
    if (m_gen == 2){
        return mon.status == Status::PAR ? std::max(1, speed / 4) : speed;
    }
    Chain chain(speed);
    const A own = ability(side);
    const Weather sky = weather();
    switch (own){
    case A::chlorophyll:
        if (sky == Weather::SUN || sky == Weather::HARSH_SUN) chain.times(8192);
        break;
    case A::swiftswim:
        if (sky == Weather::RAIN || sky == Weather::HEAVY_RAIN) chain.times(8192);
        break;
    case A::sandrush:
        if (sky == Weather::SAND) chain.times(8192);
        break;
    case A::slushrush:
        if (sky == Weather::HAIL || sky == Weather::SNOW) chain.times(8192);
        break;
    case A::surgesurfer:
        if (state.terrain == Terrain::ELECTRIC) chain.times(8192);
        break;
    case A::unburden:
        if (active.has(Volatile::UNBURDEN) && mon.item == I::NONE) chain.times(8192);
        break;
    case A::quickfeet:
        if (mon.status != Status::NONE) chain.times(6144);
        break;
    case A::slowstart:
        if (active.slow_start > 0) chain.times(2048);
        break;
    default:
        break;
    }
    if (active.best_stat == SPE + 1){
        chain.times(6144);
    }
    switch (item(side)){
    case I::choicescarf:
        if (active.dynamax == 0) chain.times(6144);
        break;
    case I::ironball:
    case I::machobrace:
        chain.times(2048);
        break;
    case I::quickpowder:
        if (m_dex.species(active.species).id == "ditto") chain.times(8192);
        break;
    default:
        break;
    }
    if (state.sides[side].conditions[(size_t)SideCondition::TAILWIND] > 0){
        chain.times(8192);
    }
    const bool slow = mon.status == Status::PAR && own != A::quickfeet;
    if (slow && m_gen <= 4){
        chain.times(1024);
    }
    speed = chain.result();
    if (slow && m_gen >= 5){
        speed = m_gen >= 7 ? speed / 2 : speed / 4;
    }
    speed = std::min(speed, 10000);
    return state.trick_room > 0 ? 10000 - speed : speed;
}


//  ---- The move as it is used ----

Use Battle::prepare(int side, M id, bool special){
    const Move& move = m_dex.move(id);
    const Active& active = s->sides[side].active;
    const Mon& mon = s->sides[side].mon();
    Use use;
    use.move = &move;
    use.id = id;
    use.type = move.type;
    use.category = move.category;
    use.power = move.power;
    use.flags = move.flags;
    const A own = ability(side);

    switch (id){
    case M::weatherball:
        switch (weather()){
        case Weather::SUN: case Weather::HARSH_SUN: use.type = Type::FIRE; break;
        case Weather::RAIN: case Weather::HEAVY_RAIN: use.type = Type::WATER; break;
        case Weather::SAND: use.type = Type::ROCK; break;
        case Weather::HAIL: case Weather::SNOW: use.type = Type::ICE; break;
        default: break;
        }
        break;
    case M::terrainpulse:
        if (grounded(*s, side)){
            use.type =
                s->terrain == Terrain::ELECTRIC ? Type::ELECTRIC : s->terrain == Terrain::GRASSY ? Type::GRASS :
                s->terrain == Terrain::MISTY ? Type::FAIRY : s->terrain == Terrain::PSYCHIC ? Type::PSYCHIC : use.type;
        }
        break;
    case M::judgment:
    case M::multiattack:
    case M::technoblast:
        if (m_dex.item(item(side)).type != Type::NONE){
            use.type = m_dex.item(item(side)).type;
        }
        break;
    case M::revelationdance:{
        Type types[3];
        types_of(side, types);
        use.type = types[0];
        break;
    }
    case M::ivycudgel:
        if (active.types[1] != Type::NONE){
            use.type = active.types[1];
        }
        break;
    case M::ragingbull:
        if (active.types[1] != Type::NONE){
            use.type = active.types[1];
        }
        break;
    case M::aurawheel:
        if (active.hangry){
            use.type = Type::DARK;
        }
        break;
    case M::naturalgift:
        break;
    case M::terablast:
        if (mon.terastallized){
            use.type = mon.build->tera;
        }
        break;
    case M::terastarstorm:
        if (mon.terastallized && m_dex.species(active.species).id == "terapagosstellar"){
            use.type = Type::STELLAR;
        }
        break;
    default:
        break;
    }
    if (own == A::normalize && id != M::terablast && !move.is_z){
        use.changed_type = use.type != Type::NORMAL || m_gen >= 7;
        use.type = Type::NORMAL;
    }else if (use.type == Type::NORMAL && use.category != Category::STATUS && !(id == M::terablast && mon.terastallized)){
        const Type changed =
            own == A::pixilate ? Type::FAIRY : own == A::aerilate ? Type::FLYING : own == A::refrigerate ? Type::ICE :
            own == A::galvanize ? Type::ELECTRIC : own == A::dragonize ? Type::DRAGON : Type::NONE;
        if (changed != Type::NONE && id != M::weatherball && id != M::judgment && id != M::multiattack && id != M::struggle){
            use.type = changed;
            use.changed_type = true;
        }
    }
    if (own == A::liquidvoice && move.has(F_SOUND)){
        use.type = Type::WATER;
    }
    if (id == M::struggle){
        use.type = m_gen == 1 ? Type::NORMAL : Type::NONE;
    }

    //  The better of Attack and Special Attack.
    if (id == M::photongeyser || id == M::lightthatburnsthesky || (id == M::terablast && mon.terastallized) || (id == M::terastarstorm && use.type == Type::STELLAR)){
        if (boosted(active.stats[ATK], active.boosts[ATK]) > boosted(active.stats[SPA], active.boosts[SPA])){
            use.category = Category::PHYSICAL;
        }
    }
    if (id == M::shellsidearm){
        const Active& foe = s->sides[1 - side].active;
        const int physical = boosted(active.stats[ATK], active.boosts[ATK]) * 1000 / std::max(1, boosted(foe.stats[DEF], foe.boosts[DEF]));
        const int spec = boosted(active.stats[SPA], active.boosts[SPA]) * 1000 / std::max(1, boosted(foe.stats[SPD], foe.boosts[SPD]));
        if (physical > spec){
            use.category = Category::PHYSICAL;
            use.flags |= F_CONTACT;
        }
    }
    if (own == A::longreach || (item(side) == I::punchingglove && use.has(F_PUNCH)) || item(side) == I::protectivepads){
        use.flags &= ~(uint32_t)F_CONTACT;
    }

    if (special && active.dynamax == 0 && m_gen == 7){
        const Item& crystal = m_dex.item(mon.item);
        if (crystal.z_crystal){
            use.z = true;
            if (use.category != Category::STATUS){
                use.power = move.z_power;
                if (crystal.z_move != M::NONE && crystal.z_from == id){
                    const Move& z = m_dex.move(crystal.z_move);
                    use.move = &z;
                    use.id = crystal.z_move;
                    use.power = z.power;
                    use.category = z.category;
                    use.type = z.type;
                }else{
                    use.id = M::NONE;
                }
                use.flags = 0;
            }
        }
    }
    if (active.dynamax > 0 && !move.is_max && id != M::struggle){
        use.max = true;
        if (use.category != Category::STATUS){
            use.power = move.max_power;
            use.id = M::NONE;           //  What the move itself does is gone.
        }
        use.flags = use.category == Category::STATUS ? (uint32_t)F_STALLING : 0;
    }
    return use;
}


int Battle::effectiveness(State& state, int side, const Use& use){
    s = &state;
    const int foe = 1 - side;
    Type types[3];
    types_of(foe, types);
    const Mon& target = state.sides[foe].mon();
    if (use.type == Type::STELLAR){
        return target.terastallized ? 16 : 8;
    }
    if (use.type == Type::NONE){
        return 8;
    }
    int result = 1;
    int count = 0;
    const Active& active = state.sides[foe].active;
    const bool on_ground = use.type == Type::GROUND && types[0] != Type::NONE && (use.id == M::thousandarrows || grounded(state, foe));
    const A own = ability(side);
    for (const Type type : types){
        if (type == Type::NONE){
            continue;
        }
        int one = m_dex.effectiveness(use.type, type);
        if (one == 0){
            const bool seen = type == Type::GHOST && (own == A::scrappy || own == A::mindseye || active.has(Volatile::FORESIGHT));
            const bool down = type == Type::FLYING && on_ground;
            const bool eye = type == Type::DARK && active.has(Volatile::FORESIGHT) && use.type == Type::PSYCHIC;
            if (seen || down || eye || item(foe) == I::ringtarget || use.move->ignores_immunity){
                one = 2;
            }else{
                return 0;
            }
        }
        if (use.id == M::freezedry && type == Type::WATER){
            one = 4;
        }
        if (use.id == M::thousandarrows && type == Type::FLYING){
            return 8;
        }
        if (use.id == M::flyingpress){
            one = one * m_dex.effectiveness(Type::FLYING, type) / 2;
        }
        if (state.weather == Weather::STRONG_WINDS && type == Type::FLYING && one == 4){
            one = 2;
        }
        result *= one;
        count++;
    }
    for (; count < 3; count++){
        result *= 2;
    }
    if (use.type == Type::FIRE && active.has(Volatile::TAR_SHOT)){
        result *= 2;
    }
    if (result > 4 && foe_ability(side) == A::terashell && target.hp >= max_hp(foe)){
        result = 4;
    }
    return result;
}


bool Battle::immune(int side, const Use& use){
    const int foe = 1 - side;
    const A own = foe_ability(side);
    const bool status = use.category == Category::STATUS;
    if (own != A::NONE){
        bool stopped = false;
        switch (own){
        case A::levitate: stopped = !status && use.type == Type::GROUND && use.id != M::thousandarrows && !grounded(*s, foe); break;
        case A::flashfire: case A::wellbakedbody: stopped = use.type == Type::FIRE; break;
        case A::waterabsorb: case A::dryskin: stopped = use.type == Type::WATER; break;
        case A::stormdrain: stopped = m_gen >= 5 && use.type == Type::WATER; break;
        case A::voltabsorb: case A::motordrive: stopped = use.type == Type::ELECTRIC && !(m_gen <= 3 && status); break;
        case A::lightningrod: stopped = m_gen >= 5 && use.type == Type::ELECTRIC; break;
        case A::sapsipper: stopped = use.type == Type::GRASS; break;
        case A::eartheater: stopped = use.type == Type::GROUND; break;
        case A::soundproof: stopped = use.has(F_SOUND); break;
        case A::bulletproof: stopped = use.has(F_BULLET); break;
        case A::overcoat: stopped = m_gen >= 6 && use.has(F_POWDER); break;
        case A::windrider: stopped = use.has(F_WIND); break;
        case A::goodasgold: stopped = status; break;
        case A::wonderguard: stopped = !status && use.id != M::struggle && use.type != Type::NONE && effectiveness(*s, side, use) <= 8; break;
        case A::telepathy: break;
        case A::sturdy: stopped = use.move->ohko; break;
        default: break;
        }
        if (stopped){
            return true;
        }
    }
    if (use.has(F_POWDER) && m_gen >= 6 && (has_type(foe, Type::GRASS) || item(foe) == I::safetygoggles)){
        return true;
    }
    if (status){
        //  Thunder Wave is the one status move that the chart of types stops.
        return use.id == M::thunderwave && effectiveness(*s, side, use) == 0;
    }
    if (use.type == Type::GROUND && use.id != M::thousandarrows && m_gen >= 3 && !grounded(*s, foe)){
        return !(foe_ability(side) == A::NONE && ability(foe) == A::levitate && !has_type(foe, Type::FLYING) &&
            s->sides[foe].active.magnet_rise == 0 && item(foe) != I::airballoon);
    }
    if (use.id == M::dreameater && s->sides[foe].mon().status != Status::SLP){
        return true;
    }
    return effectiveness(*s, side, use) == 0;
}


int Battle::accuracy(int side, const Use& use){
    const Move& move = *use.move;
    const int foe = 1 - side;
    if (use.z || use.max){
        return -1;
    }
    const Active& active = s->sides[side].active;
    const Active& target = s->sides[foe].active;
    if (move.ohko){
        const int levels = s->sides[side].mon().build->level - s->sides[foe].mon().build->level;
        return levels < 0 ? 0 : 30 + levels;
    }
    int value = move.accuracy == 0 ? -1 : move.accuracy;
    const Weather sky = weather();
    switch (use.id){
    case M::thunder: case M::hurricane: case M::bleakwindstorm: case M::wildboltstorm: case M::sandsearstorm:
        if (sky == Weather::RAIN || sky == Weather::HEAVY_RAIN){
            value = -1;
        }else if ((sky == Weather::SUN || sky == Weather::HARSH_SUN) && (use.id == M::thunder || use.id == M::hurricane)){
            value = 50;
        }
        break;
    case M::blizzard:
        if (m_gen >= 4 && (sky == Weather::HAIL || sky == Weather::SNOW)){
            value = -1;
        }
        break;
    case M::toxic:
        if (m_gen >= 6 && has_type(side, Type::POISON)){
            value = -1;
        }
        break;
    default:
        break;
    }
    if (value < 0){
        return -1;
    }
    const A own = ability(side);
    const A other = foe_ability(side);
    if (own == A::noguard || ability(foe) == A::noguard){
        return -1;
    }
    if (m_gen <= 2){
        //  Out of 255, and even a sure move misses once in 256 in generation 1.
        int chance = value * 255 / 100;
        const auto step = [&](int boost){
            static const int LOWER[] = {100, 66, 50, 40, 33, 28, 25};
            static const int LOWER2[] = {100, 75, 60, 50, 43, 36, 33};
            chance = boost >= 0 ? chance * (m_gen == 1 ? 2 + boost : 3 + boost) / (m_gen == 1 ? 2 : 3) : chance * (m_gen == 1 ? LOWER : LOWER2)[-boost] / 100;
            chance = std::clamp(chance, 1, 255);
        };
        step(active.boosts[ACC]);
        step(-target.boosts[EVA]);
        if (item(foe) == I::brightpowder){
            chance = std::max(0, chance - 20);
        }
        return std::max(1, chance * 100 / (m_gen == 1 ? 256 : 255));
    }

    int stage = other == A::unaware ? 0 : active.boosts[ACC];
    const bool sees = own == A::unaware || ((own == A::keeneye || own == A::mindseye || own == A::illuminate) && m_gen >= 6) ||
        use.has(F_IGNORE_EVASION) || target.has(Volatile::FORESIGHT);
    if (!sees){
        stage -= target.boosts[EVA];
    }
    stage = std::clamp(stage, -6, 6);
    value = stage >= 0 ? value * (3 + stage) / 3 : value * 3 / (3 - stage);
    Chain chain(value * 16);
    if (own == A::compoundeyes) chain.times(5325);
    if (own == A::victorystar) chain.times(4506);
    if (own == A::hustle && use.category == Category::PHYSICAL) chain.times(3277);
    if (item(side) == I::widelens) chain.times(4505);
    if (other == A::sandveil && sky == Weather::SAND) chain.times(3277);
    if (other == A::snowcloak && (sky == Weather::HAIL || sky == Weather::SNOW)) chain.times(3277);
    if (other == A::tangledfeet && target.has(Volatile::CONFUSION)) chain.times(2048);
    if (item(foe) == I::brightpowder || item(foe) == I::laxincense) chain.times(3686);
    if (s->gravity > 0) chain.times(6840);
    if (other == A::wonderskin && use.category == Category::STATUS){
        return std::min(50, chain.result() / 16);
    }
    return std::min(100, chain.result() / 16);
}


int Battle::critical_stage(int side, const Use& use) const{
    const Active& active = s->sides[side].active;
    int stage = use.move->crit_ratio;
    if (active.has(Volatile::FOCUS_ENERGY)) stage += m_gen == 2 ? 1 : 2;
    if (active.has(Volatile::DRAGON_CHEER)) stage += active.types[0] == Type::DRAGON || active.types[1] == Type::DRAGON ? 2 : 1;
    if (ability(side) == A::superluck) stage++;
    switch (item(side)){
    case I::scopelens: case I::razorclaw:
        stage++;
        break;
    case I::leek: case I::stick:
        if (m_dex.species(m_dex.species(active.species).base).id == "farfetchd" || m_dex.species(active.species).id == "sirfetchd") stage += 2;
        break;
    case I::luckypunch:
        if (m_dex.species(active.species).id == "chansey") stage += 2;
        break;
    default:
        break;
    }
    return stage;
}

double Battle::critical_chance(int side, const Use& use) const{
    const int foe = 1 - side;
    if (use.move->will_crit == 0 || use.category == Category::STATUS){
        return 0;
    }
    if (m_gen >= 3){
        const A other = foe_ability(side);
        if (other == A::shellarmor || other == A::battlearmor || s->sides[foe].conditions[(size_t)SideCondition::LUCKY_CHANT] > 0){
            return 0;
        }
    }
    if (use.move->will_crit == 1){
        return 1;
    }
    if (ability(side) == A::merciless && (s->sides[foe].mon().status == Status::PSN || s->sides[foe].mon().status == Status::TOX)){
        return 1;
    }
    if (m_gen == 1){
        int chance = m_dex.species(s->sides[side].mon().build->species).stats[SPE] / 2;
        chance = s->sides[side].active.has(Volatile::FOCUS_ENERGY) ? chance / 2 : std::clamp(chance * 2, 1, 255);
        chance = use.move->crit_ratio >= 2 ? std::clamp(chance * 4, 1, 255) : chance / 2;
        return chance / 256.0;
    }
    const int stage = critical_stage(side, use);
    if (stage <= 0){
        return 0;
    }
    if (m_gen == 2){
        static const int OF_256[] = {0, 17, 32, 64, 85, 128};
        return OF_256[std::min(stage, 5)] / 256.0;
    }
    if (m_gen <= 5){
        static const int ONE_IN[] = {0, 16, 8, 4, 3, 2};
        return 1.0 / ONE_IN[std::min(stage, 5)];
    }
    static const int ONE_IN[] = {0, 24, 8, 2, 1};
    return stage == 1 && m_gen == 6 ? 1.0 / 16 : 1.0 / ONE_IN[std::min(stage, 4)];
}


bool Battle::goes_through_abilities(int side, const Move& move) const{
    const A name = ability(side);
    return name == A::moldbreaker || name == A::teravolt || name == A::turboblaze || move.has(F_IGNORE_ABILITY) ||
        (name == A::myceliummight && move.status());
}


//  ---- The power ----

//  0: the move does nothing.
int Battle::base_power(int side, const Use& use){
    const int foe = 1 - side;
    const Mon& mon = s->sides[side].mon();
    const Mon& target = s->sides[foe].mon();
    const Active& active = s->sides[side].active;
    const Active& other = s->sides[foe].active;
    int power = use.power;
    if (use.z || use.max){
        return power;
    }
    const bool foe_waits = s->todo[foe] < SWITCH_1 || s->todo[foe] == FORCED;
    const auto by_weight = [&](int weight){
        return weight >= 2000 ? 120 : weight >= 1000 ? 100 : weight >= 500 ? 80 : weight >= 250 ? 60 : weight >= 100 ? 40 : 20;
    };
    switch (use.id){
    case M::acrobatics: return mon.item == I::NONE || m_dex.item(item(side)).gem == use.type ? power * 2 : power;
    case M::assurance: return other.hurt ? power * 2 : power;
    case M::avalanche: case M::revenge: return active.hurt_physical + active.hurt_special > 0 ? power * 2 : power;
    case M::boltbeak: case M::fishiousrend: return other.fresh || foe_waits ? power * 2 : power;
    case M::payback:
        return other.moved || (m_gen == 4 && other.fresh) ? power * 2 : power;
    case M::pursuit: return use.pursuit ? power * 2 : power;
    case M::eruption: case M::waterspout: case M::dragonenergy: return std::max(1, power * mon.hp / max_hp(side));
    case M::flail: case M::reversal:{
        const int ratio = std::max(mon.hp * 48 / max_hp(side), 1);
        return ratio < 2 ? 200 : ratio < 5 ? 150 : ratio < 10 ? 100 : ratio < 17 ? 80 : ratio < 33 ? 40 : 20;
    }
    case M::wringout: case M::crushgrip: return std::max(1, 120 * target.hp / max_hp(foe));
    case M::hardpress: return std::max(1, 100 * target.hp / max_hp(foe));
    case M::return_: case M::frustration:  return 102;
    case M::grassknot: case M::lowkick:
        return m_gen >= 3 || use.id == M::grassknot ? by_weight(weight(foe)) : power;
    case M::heatcrash: case M::heavyslam:{
        const int ratio = weight(side) / weight(foe);
        return ratio >= 5 ? 120 : ratio >= 4 ? 100 : ratio >= 3 ? 80 : ratio >= 2 ? 60 : 40;
    }
    case M::gyroball:{
        const int fast = speed(*s, foe), slow = speed(*s, side);
        const int one = s->trick_room > 0 ? 10000 - fast : fast, two = s->trick_room > 0 ? 10000 - slow : slow;
        return std::min(150, 25 * one / std::max(1, two) + 1);
    }
    case M::electroball:{
        const int fast = speed(*s, side), slow = speed(*s, foe);
        const int one = s->trick_room > 0 ? 10000 - fast : fast, two = s->trick_room > 0 ? 10000 - slow : slow;
        static const int POWERS[] = {40, 60, 80, 120, 150};
        return POWERS[std::min(one / std::max(1, two), 4)];
    }
    case M::hex: case M::infernalparade: return target.status != Status::NONE || ability(foe) == A::comatose ? power * 2 : power;
    case M::storedpower: case M::powertrip:{
        int up = 0;
        for (const int8_t boost : active.boosts){
            up += std::max<int>(0, boost);
        }
        return power + 20 * up;
    }
    case M::punishment:{
        int up = 0;
        for (const int8_t boost : other.boosts){
            up += std::max<int>(0, boost);
        }
        return std::min(200, 60 + 20 * up);
    }
    case M::ragefist: return std::min(350, 50 + 50 * mon.times_hit);
    case M::lastrespects:{
        int fallen = 0;
        for (const Mon& one : s->sides[side].team){
            fallen += one.build != nullptr && one.hp == 0 ? 1 : 0;
        }
        return 50 + 50 * fallen;
    }
    case M::risingvoltage: return s->terrain == Terrain::ELECTRIC && grounded(*s, foe) ? power * 2 : power;
    case M::rollout: case M::iceball:
        return (power << std::min<int>(active.rolls, 4)) * (active.has(Volatile::DEFENSE_CURL) ? 2 : 1);
    case M::furycutter: return std::min(m_gen >= 6 ? 160 : 160, power << std::min<int>(active.rolls, 4));
    case M::stompingtantrum: case M::temperflare: return active.failed ? power * 2 : power;
    case M::terablast: return mon.terastallized && mon.build->tera == Type::STELLAR ? 100 : power;
    case M::tripleaxel: case M::triplekick: return power * use.hit;
    case M::wakeupslap: return target.status == Status::SLP ? power * 2 : power;
    case M::smellingsalts: return target.status == Status::PAR ? power * 2 : power;
    case M::watershuriken: return m_dex.species(active.species).id == "greninjaash" ? power + 5 : power;
    case M::weatherball: return weather() == Weather::NONE || weather() == Weather::STRONG_WINDS ? power : power * 2;
    case M::terrainpulse: return s->terrain != Terrain::NONE && grounded(*s, side) ? power * 2 : power;
    case M::beatup: return m_gen >= 5 ? m_dex.species(mon.build->species).stats[ATK] / 10 + 5 : power;
    case M::magnitude: return 70;
    case M::present: return 50;
    case M::echoedvoice: return power;
    case M::spitup: return 100 * active.stockpile;
    case M::trumpcard: return 40;
    case M::fling: return m_dex.item(item(side)).fling;
    case M::naturalgift: return m_gen >= 6 ? 80 : 60;
    case M::grasspledge: case M::firepledge: case M::waterpledge: return power;
    default: return power;
    }
}


Damage Battle::calculate(int side, const Use& use, bool critical){
    const int foe = 1 - side;
    const Move& move = *use.move;
    const Active& active = s->sides[side].active;
    const Active& other = s->sides[foe].active;
    const Mon& mon = s->sides[side].mon();
    const Mon& target = s->sides[foe].mon();
    Damage out;
    out.gen = m_gen;

    //  A number of its own.
    if (move.ohko){
        out.fixed = target.hp;
        return out;
    }
    if (move.fixed_damage != 0){
        out.fixed = move.fixed_damage < 0 ? mon.build->level : move.fixed_damage;
        return out;
    }
    if (!use.z && !use.max){
        switch (use.id){
        case M::superfang: case M::naturesmadness: case M::ruination:
            out.fixed = std::max(1, target.hp / 2);
            return out;
        case M::finalgambit: out.fixed = mon.hp; return out;
        case M::endeavor: out.fixed = std::max(0, target.hp - mon.hp); return out;
        case M::psywave: out.fixed = std::max(1, mon.build->level * (m_gen <= 2 ? 75 : 100) / 100); return out;
        case M::counter: out.fixed = active.hurt_physical * 2; return out;
        case M::mirrorcoat: out.fixed = active.hurt_special * 2; return out;
        case M::metalburst: case M::comeuppance: out.fixed = std::max(active.hurt_physical, active.hurt_special) * 3 / 2; return out;
        default: break;
        }
    }
    if (use.id == M::guardianofalola){
        out.fixed = std::max(1, target.hp * 3 / 4);
        return out;
    }
    if (m_gen <= 2){
        return calculate_old(side, use, critical);
    }

    int power = base_power(side, use);
    if (power <= 0){
        out.fixed = 0;
        return out;
    }
    const A own = ability(side);
    const A theirs = foe_ability(side);
    const I held = item(side);
    const Item& held_data = m_dex.item(held);
    const Weather sky = weather();
    const bool sun = sky == Weather::SUN || sky == Weather::HARSH_SUN;
    const bool rain = sky == Weather::RAIN || sky == Weather::HEAVY_RAIN;
    const int whole = max_hp(side);
    const bool physical = use.category == Category::PHYSICAL;
    const bool contact = use.has(F_CONTACT);
    const int types = effectiveness(*s, side, use);

    //  -- The power
    {
        Chain chain(power);
        const int first = power;
        if (use.changed_type && own != A::normalize) chain.times(m_gen >= 7 ? 4915 : 5325);
        if (use.changed_type && own == A::normalize && m_gen >= 7) chain.times(4915);
        switch (own){
        case A::technician: if (first <= 60) chain.times(6144); break;
        case A::toughclaws: if (contact) chain.times(5325); break;
        case A::strongjaw: if (use.has(F_BITE)) chain.times(6144); break;
        case A::megalauncher: if (use.has(F_PULSE)) chain.times(6144); break;
        case A::sharpness: if (use.has(F_SLICING)) chain.times(6144); break;
        case A::ironfist: if (use.has(F_PUNCH)) chain.times(4915); break;
        case A::reckless: if (move.recoil[0] > 0 || move.crash) chain.times(4915); break;
        case A::sheerforce: if (move.sheer_force && !use.max && !use.z) chain.times(5325); break;
        case A::punkrock: if (use.has(F_SOUND)) chain.times(5325); break;
        case A::sandforce:
            if (sky == Weather::SAND && (use.type == Type::ROCK || use.type == Type::GROUND || use.type == Type::STEEL)) chain.times(5325);
            break;
        case A::analytic: if (other.moved || s->todo[foe] == PASS) chain.times(5325); break;
        case A::toxicboost: if (physical && (mon.status == Status::PSN || mon.status == Status::TOX)) chain.times(6144); break;
        case A::flareboost: if (!physical && mon.status == Status::BRN) chain.times(6144); break;
        case A::steelyspirit: if (use.type == Type::STEEL) chain.times(6144); break;
        case A::rivalry:
            if (mon.build->gender != 'N' && target.build->gender != 'N' && mon.build->gender != 0){
                chain.times(mon.build->gender == target.build->gender ? 5120 : 3072);
            }
            break;
        case A::supremeoverlord:{
            static const uint32_t POWERS[] = {4096, 4506, 4915, 5325, 5734, 6144};
            int fallen = 0;
            for (const Mon& one : s->sides[side].team){
                fallen += one.build != nullptr && one.hp == 0 ? 1 : 0;
            }
            chain.times(POWERS[std::min(fallen, 5)]);
            break;
        }
        default: break;
        }
        const auto aura = [&](A name, Type type){
            if (use.type == type && (own == name || ability(foe) == name)){
                chain.times(own == A::aurabreak || ability(foe) == A::aurabreak ? 3072 : 5448);
            }
        };
        aura(A::fairyaura, Type::FAIRY);
        aura(A::darkaura, Type::DARK);
        if (m_gen <= 4){
            //  In generation 3 and 4 these work on the power.
            const bool low = pinched(mon, whole);
            if ((own == A::blaze && use.type == Type::FIRE) || (own == A::torrent && use.type == Type::WATER) ||
                (own == A::overgrow && use.type == Type::GRASS) || (own == A::swarm && use.type == Type::BUG)
            ){
                if (low) chain.times(6144);
            }
            if (theirs == A::thickfat && (use.type == Type::FIRE || use.type == Type::ICE)) chain.times(2048);
        }
        if (theirs == A::dryskin && use.type == Type::FIRE) chain.times(5120);
        if (theirs == A::heatproof && use.type == Type::FIRE && m_gen <= 8) chain.times(2048);

        if (held != I::NONE){
            const uint16_t kind = m_dex.species(active.species).base;
            const std::string& name = m_dex.species(kind).id;
            if (m_gen >= 4 && held_data.boosts == use.type && held_data.boosts != Type::NONE) chain.times(4915);
            if (held_data.gem == use.type && held_data.gem != Type::NONE && !use.z && !use.max) chain.times(m_gen == 5 ? 6144 : 5325);
            switch (held){
            case I::muscleband: if (physical) chain.times(4505); break;
            case I::wiseglasses: if (!physical) chain.times(4505); break;
            case I::punchingglove: if (use.has(F_PUNCH)) chain.times(4506); break;
            case I::adamantorb: case I::adamantcrystal:
                if (name == "dialga" && (use.type == Type::STEEL || use.type == Type::DRAGON)) chain.times(4915);
                break;
            case I::lustrousorb: case I::lustrousglobe:
                if (name == "palkia" && (use.type == Type::WATER || use.type == Type::DRAGON)) chain.times(4915);
                break;
            case I::griseousorb: case I::griseouscore:
                if (name == "giratina" && (use.type == Type::GHOST || use.type == Type::DRAGON)) chain.times(4915);
                break;
            case I::souldew:
                if (m_gen >= 7 && (name == "latios" || name == "latias") && (use.type == Type::PSYCHIC || use.type == Type::DRAGON)) chain.times(4915);
                break;
            case I::wellspringmask: case I::hearthflamemask: case I::cornerstonemask:
                if (name == "ogerpon") chain.times(4915);
                break;
            case I::lightball: if (m_gen == 4 && name == "pikachu") chain.times(8192); break;
            default: break;
            }
        }
        switch (use.id){
        case M::facade: if (mon.status != Status::NONE && mon.status != Status::SLP) chain.times(8192); break;
        case M::knockoff: if (m_gen >= 6 && removable(foe)) chain.times(6144); break;
        case M::venoshock: case M::barbbarrage:
            if (target.status == Status::PSN || target.status == Status::TOX) chain.times(8192);
            break;
        case M::brine: if (target.hp * 2 <= max_hp(foe)) chain.times(8192); break;
        case M::solarbeam: case M::solarblade:
            if (rain || sky == Weather::SAND || sky == Weather::HAIL || sky == Weather::SNOW) chain.times(2048);
            break;
        case M::expandingforce: if (s->terrain == Terrain::PSYCHIC && grounded(*s, side)) chain.times(6144); break;
        case M::mistyexplosion: if (s->terrain == Terrain::MISTY && grounded(*s, side)) chain.times(6144); break;
        case M::psyblade: if (s->terrain == Terrain::ELECTRIC) chain.times(6144); break;
        case M::gravapple: if (s->gravity > 0) chain.times(6144); break;
        case M::collisioncourse: case M::electrodrift: if (types > 8) chain.times(5461); break;
        case M::lashout: if (active.dropped) chain.times(8192); break;
        case M::retaliate: if (s->sides[side].fainted_last_turn) chain.times(8192); break;
        default: break;
        }
        if (active.has(Volatile::CHARGE) && use.type == Type::ELECTRIC) chain.times(8192);
        if (s->terrain != Terrain::NONE && !use.z){
            const uint32_t more = m_gen >= 8 ? 5325 : 6144;
            if (grounded(*s, side)){
                if ((s->terrain == Terrain::ELECTRIC && use.type == Type::ELECTRIC) || (s->terrain == Terrain::GRASSY && use.type == Type::GRASS) ||
                    (s->terrain == Terrain::PSYCHIC && use.type == Type::PSYCHIC)
                ){
                    chain.times(more);
                }
            }
            if (grounded(*s, foe)){
                if (s->terrain == Terrain::MISTY && use.type == Type::DRAGON) chain.times(2048);
                if (s->terrain == Terrain::GRASSY && (use.id == M::earthquake || use.id == M::bulldoze || use.id == M::magnitude)) chain.times(2048);
            }
        }
        power = std::max(1, chain.result());
    }
    if (mon.terastallized && power < 60 && move.priority <= 0 && move.hits_most <= 1 && move.power != 0 &&
        (mon.build->tera == Type::STELLAR ? !active.used_stellar[(size_t)use.type] : has_type(side, use.type))
    ){
        power = 60;
    }

    //  -- Attack and Defense
    const int user = move.foes_offense ? foe : side;
    const Active& attacker = s->sides[user].active;
    const int with = move.offense >= 0 ? move.offense : physical ? (int)ATK : (int)SPA;
    int against = move.defense >= 0 ? move.defense : physical ? (int)DEF : (int)SPD;
    int up = attacker.boosts[with];
    int down = other.boosts[against];
    if (theirs == A::unaware) up = 0;
    if (own == A::unaware) down = 0;
    if (critical){
        up = std::max(up, 0);
        down = std::min(down, 0);
    }
    if (use.has(F_IGNORE_DEFENSIVE)) down = 0;
    const int shield = s->wonder_room > 0 ? (against == DEF ? (int)SPD : (int)DEF) : against;
    int attack, defense;
    {
        Chain chain(boosted(attacker.stats[with], up));
        const bool low = pinched(mon, whole);
        switch (own){
        case A::hugepower: case A::purepower: if (physical) chain.times(8192); break;
        case A::hustle: if (physical) chain.now(3, 2); break;
        case A::guts: if (physical && mon.status != Status::NONE) chain.times(6144); break;
        case A::blaze: if (use.type == Type::FIRE && low && m_gen >= 5) chain.times(6144); break;
        case A::torrent: if (use.type == Type::WATER && low && m_gen >= 5) chain.times(6144); break;
        case A::overgrow: if (use.type == Type::GRASS && low && m_gen >= 5) chain.times(6144); break;
        case A::swarm: if (use.type == Type::BUG && low && m_gen >= 5) chain.times(6144); break;
        case A::flashfire: if (use.type == Type::FIRE && active.has(Volatile::FLASH_FIRE) && m_gen >= 5) chain.times(6144); break;
        case A::gorillatactics: if (physical && active.dynamax == 0) chain.times(6144); break;
        case A::solarpower: if (!physical && sun) chain.times(6144); break;
        case A::defeatist: if (mon.hp * 2 <= whole) chain.times(2048); break;
        case A::slowstart: if (physical && active.slow_start > 0) chain.times(2048); break;
        case A::transistor: if (use.type == Type::ELECTRIC) chain.times(m_gen >= 9 ? 5325 : 6144); break;
        case A::dragonsmaw: if (use.type == Type::DRAGON) chain.times(6144); break;
        case A::rockypayload: if (use.type == Type::ROCK) chain.times(6144); break;
        case A::steelworker: if (use.type == Type::STEEL) chain.times(6144); break;
        case A::waterbubble: if (use.type == Type::WATER) chain.times(8192); break;
        case A::stakeout: if (other.fresh) chain.times(8192); break;
        case A::orichalcumpulse: if (physical && sun) chain.times(5461); break;
        case A::hadronengine: if (!physical && s->terrain == Terrain::ELECTRIC) chain.times(5461); break;
        case A::flowergift: if (physical && sun) chain.times(6144); break;
        default: break;
        }
        if (active.best_stat == (physical ? ATK : SPA) + 1) chain.times(5325);
        if (ability(foe) == A::tabletsofruin && physical && own != A::tabletsofruin && !s->mold) chain.times(3072);
        if (ability(foe) == A::vesselofruin && !physical && own != A::vesselofruin && !s->mold) chain.times(3072);
        if (theirs == A::thickfat && (use.type == Type::FIRE || use.type == Type::ICE) && m_gen >= 5) chain.times(2048);
        if (theirs == A::heatproof && use.type == Type::FIRE && m_gen >= 9) chain.times(2048);
        if (theirs == A::waterbubble && use.type == Type::FIRE) chain.times(2048);
        if (theirs == A::purifyingsalt && use.type == Type::GHOST) chain.times(2048);
        switch (held){
        case I::choiceband: if (physical && active.dynamax == 0) chain.times(6144); break;
        case I::choicespecs: if (!physical && active.dynamax == 0) chain.times(6144); break;
        case I::lightball:
            if (m_gen != 4 && (!physical || m_gen >= 5) && m_dex.species(m_dex.species(active.species).base).id == "pikachu") chain.times(8192);
            break;
        case I::thickclub:{
            const std::string& name = m_dex.species(m_dex.species(active.species).base).id;
            if (physical && (name == "marowak" || name == "cubone")) chain.times(8192);
            break;
        }
        case I::deepseatooth: if (!physical && m_dex.species(active.species).id == "clamperl") chain.times(8192); break;
        case I::souldew:
            if (m_gen <= 6 && !physical && (m_dex.species(active.species).id == "latios" || m_dex.species(active.species).id == "latias")) chain.times(6144);
            break;
        default:
            if (m_gen == 3 && held_data.boosts == use.type && held_data.boosts != Type::NONE) chain.times(4505);
            break;
        }
        attack = std::max(1, chain.result());
    }
    {
        Chain chain(boosted(other.stats[shield], down));
        const bool def = against == DEF;
        if (sky == Weather::SAND && !def && m_gen >= 4 && has_type(foe, Type::ROCK)) chain.now(3, 2);
        if (sky == Weather::SNOW && def && has_type(foe, Type::ICE)) chain.now(3, 2);
        switch (theirs){
        case A::furcoat: if (def) chain.times(8192); break;
        case A::marvelscale: if (def && target.status != Status::NONE) chain.times(6144); break;
        case A::grasspelt: if (def && s->terrain == Terrain::GRASSY) chain.times(6144); break;
        case A::flowergift: if (!def && sun) chain.times(6144); break;
        default: break;
        }
        if (other.best_stat == against + 1) chain.times(5325);
        if (own == A::swordofruin && def && ability(foe) != A::swordofruin) chain.times(3072);
        if (own == A::beadsofruin && !def && ability(foe) != A::beadsofruin) chain.times(3072);
        switch (item(foe)){
        case I::eviolite: if (m_dex.species(other.species).nfe) chain.times(6144); break;
        case I::assaultvest: if (!def) chain.times(6144); break;
        case I::metalpowder: if ((def || m_gen <= 3) && m_dex.species(other.species).id == "ditto") chain.times(8192); break;
        case I::deepseascale: if (!def && m_dex.species(other.species).id == "clamperl") chain.times(8192); break;
        case I::souldew:
            if (m_gen <= 6 && !def && (m_dex.species(other.species).id == "latios" || m_dex.species(other.species).id == "latias")) chain.times(6144);
            break;
        default: break;
        }
        defense = std::max(1, chain.result());
    }
    if (m_gen <= 4 && move.self_destruct == 1 && against == DEF){
        defense = std::max(1, defense / 2);
    }

    const int level = mon.build->level;
    int damage = (int)((int64_t)(2 * level / 5 + 2) * power * attack / defense / 50);

    const Side& behind = s->sides[foe];
    const bool screens = !critical && !(own == A::infiltrator && m_gen >= 5) && use.id != M::brickbreak && use.id != M::psychicfangs && use.id != M::ragingbull;
    const bool screened = screens && (
        behind.conditions[(size_t)(physical ? SideCondition::REFLECT : SideCondition::LIGHT_SCREEN)] > 0 ||
        behind.conditions[(size_t)SideCondition::AURORA_VEIL] > 0
    );
    uint32_t sky_modifier = 4096;
    if (use.id == M::hydrosteam && sun) sky_modifier = 6144;
    else if ((rain && use.type == Type::WATER) || (sun && use.type == Type::FIRE)) sky_modifier = 6144;
    else if ((rain && use.type == Type::FIRE) || (sun && use.type == Type::WATER)) sky_modifier = 2048;
    if (item(foe) == I::utilityumbrella) sky_modifier = 4096;

    const bool burned = mon.status == Status::BRN && physical && own != A::guts && !(m_gen >= 6 && use.id == M::facade);
    Chain last(0);

    if (m_gen <= 4){
        if (burned) damage = modify(damage, 2048);
        if (screened) damage = modify(damage, 2048);
        if (own == A::flashfire && use.type == Type::FIRE && active.has(Volatile::FLASH_FIRE)) damage = modify(damage, 6144);
        if (sky_modifier != 4096) damage = modify(damage, sky_modifier);
        if (m_gen == 3 && physical && damage == 0) damage = 1;
        damage += 2;
        if (critical) damage *= 2;
        if (critical && own == A::sniper) last.times(6144);
        if (m_gen == 4){
            if (held == I::lifeorb) damage = damage * 13 / 10;
            if (held == I::metronome && active.rolls > 0) damage = damage * (10 + std::min<int>(active.rolls, 10)) / 10;
        }
    }else{
        damage += 2;
        if (sky_modifier != 4096) damage = modify(damage, sky_modifier);
        if (critical) damage = m_gen >= 6 ? damage * 3 / 2 : damage * 2;
        out.halved = burned;
        if (screened) last.times(2048);
        if (own == A::sniper && critical) last.times(6144);
    }
    out.base = damage;
    out.types = types;

    //  -- Same type
    if (use.type != Type::NONE){
        const bool born = active.types[0] == use.type || active.types[1] == use.type || active.extra_type == use.type;
        const bool same = born || (mon.terastallized ? mon.build->tera == use.type && use.type != Type::STELLAR : has_type(side, use.type));
        const bool adaptable = own == A::adaptability;
        if (mon.terastallized && mon.build->tera == Type::STELLAR){
            const bool first = !active.used_stellar[(size_t)use.type] || m_dex.species(active.species).id == "terapagosstellar";
            out.stab = first ? (same ? 8192 : 4915) : (same ? 6144 : 4096);
        }else if (mon.terastallized && mon.build->tera == use.type){
            out.stab = born ? (adaptable ? 9216 : 8192) : (adaptable ? 8192 : 6144);
        }else if (same){
            out.stab = adaptable && !(mon.terastallized) ? 8192 : 6144;
        }
        if (own == A::protean || own == A::libero){
            if (m_gen <= 8 || !active.changed){
                out.stab = std::max(out.stab, (uint32_t)6144);
            }
        }
    }

    //  -- The last modifiers
    if (types < 8 && own == A::tintedlens) last.times(8192);
    if (types > 8){
        if (theirs == A::filter || theirs == A::solidrock || ability(foe) == A::prismarmor) last.times(3072);
        if (own == A::neuroforce) last.times(5120);
        if (held == I::expertbelt) last.times(4915);
    }
    if ((theirs == A::multiscale || ability(foe) == A::shadowshield) && target.hp >= max_hp(foe)) last.times(2048);
    if (theirs == A::fluffy){
        if (contact) last.times(2048);
        if (use.type == Type::FIRE) last.times(8192);
    }
    if (theirs == A::punkrock && use.has(F_SOUND)) last.times(2048);
    if (theirs == A::icescales && !physical) last.times(2048);
    if (m_gen >= 5 && held == I::lifeorb) last.times(5324);
    if (m_gen >= 5 && held == I::metronome) last.times(4096 + 819 * (uint32_t)std::min<int>(active.rolls, 5));
    {
        const Type resisted = m_dex.item(item(foe)).resists;
        if (resisted != Type::NONE && resisted == use.type && (types > 8 || resisted == Type::NORMAL) && ability(side) != A::unnerve){
            last.times(ability(foe) == A::ripen ? 1024 : 2048);
        }
    }
    if (other.has(Volatile::GLAIVE_RUSH)) last.times(8192);
    if (other.has(Volatile::MINIMIZE)){
        switch (use.id){
        case M::stomp: case M::bodyslam: case M::steamroller: case M::dragonrush: case M::heatcrash: case M::heavyslam:
        case M::flyingpress: case M::supercellslam:
            last.times(8192);
            break;
        default:
            break;
        }
    }
    if (other.dynamax > 0 && (use.id == M::dynamaxcannon || use.id == M::behemothblade || use.id == M::behemothbash)) last.times(8192);
    out.last = last.modifier;
    return out;
}


//  Generation 1 and 2.
Damage Battle::calculate_old(int side, const Use& use, bool critical){
    const int foe = 1 - side;
    const Move& move = *use.move;
    const Mon& mon = s->sides[side].mon();
    const Active& active = s->sides[side].active;
    const Active& other = s->sides[foe].active;
    Damage out;
    out.gen = m_gen;
    if (use.id == M::present){
        out.fixed = 60;
        return out;
    }
    const int power = std::max(1, base_power(side, use));
    const bool physical = use.category == Category::PHYSICAL;
    const int with = physical ? (int)ATK : (int)SPA;
    const int against = physical ? (int)DEF : (int)SPD;
    int level = mon.build->level;
    const bool burned = mon.status == Status::BRN && physical;
    int attack, defense;
    const std::string& name = m_dex.species(active.species).id;

    if (m_gen == 1){
        if (critical){
            attack = mon.build->stats[with];
            defense = s->sides[foe].mon().build->stats[against];
            if (active.has(Volatile::TRANSFORMED)) attack = active.stats[with];
            level *= 2;
        }else{
            attack = boosted(active.stats[with], active.boosts[with]);
            for (int c = 0; c < active.weakened && physical; c++) attack = std::max(1, attack / 2);
            defense = boosted(other.stats[against], other.boosts[against]);
            if (other.has(physical ? Volatile::REFLECT : Volatile::LIGHT_SCREEN)) defense *= 2;
        }
        level &= 255;
    }else{
        const bool plain_stats = critical && active.boosts[with] <= other.boosts[against];
        attack = boosted(active.stats[with], plain_stats ? 0 : active.boosts[with]);
        if (burned && !plain_stats) attack /= 2;
        attack = std::clamp(attack, 1, 999);
        defense = boosted(other.stats[against], plain_stats ? 0 : other.boosts[against]);
        if (!plain_stats && s->sides[foe].conditions[(size_t)(physical ? SideCondition::REFLECT : SideCondition::LIGHT_SCREEN)] > 0) defense *= 2;
        if ((name == "marowak" || name == "cubone") && mon.item == I::thickclub && physical) attack *= 2;
        if (name == "pikachu" && mon.item == I::lightball && !physical) attack *= 2;
        if (s->sides[foe].mon().item == I::metalpowder && m_dex.species(other.species).id == "ditto") defense = defense * 3 / 2;
    }
    if (attack >= 256 || defense >= 256){
        attack = std::max(1, (attack / 4) & 255);
        defense = std::max(1, (defense / 4) & 255);
    }
    if (move.self_destruct == 1 && physical){
        defense = std::max(1, defense / 2);
    }
    int damage = (int)((int64_t)(2 * level / 5 + 2) * power * attack / defense / 50);
    const bool same = use.type != Type::NONE && has_type(side, use.type);

    if (m_gen == 1){
        damage = std::min(damage, 997) + 2;
        if (same) damage += damage / 2;
        out.types = effectiveness(*s, side, use);
        Type types[3];
        types_of(foe, types);
        for (const Type type : types){
            if (type != Type::NONE){
                damage = damage * m_dex.effectiveness(use.type, type) / 2;
            }
        }
    }else{
        if (critical) damage *= 2;
        const Type more = m_dex.item(mon.item).boosts;
        if (more != Type::NONE && more == use.type) damage = damage * 11 / 10;
        damage = std::clamp(damage, 1, 997) + 2;
        const Weather sky = s->weather;
        if ((use.type == Type::WATER && sky == Weather::RAIN) || (use.type == Type::FIRE && sky == Weather::SUN)){
            damage = damage * 3 / 2;
        }else if (((use.type == Type::FIRE || use.id == M::solarbeam) && sky == Weather::RAIN) || (use.type == Type::WATER && sky == Weather::SUN)){
            damage /= 2;
        }
        if (same) damage += damage / 2;
        out.types = effectiveness(*s, side, use);
        for (int c = out.types; c != 8 && c != 0; ){
            if (c > 8){
                damage *= 2;
                c /= 2;
            }else{
                damage /= 2;
                c *= 2;
            }
        }
        damage = std::max(damage, 1);
    }
    out.base = damage;
    return out;
}



}
}
}
