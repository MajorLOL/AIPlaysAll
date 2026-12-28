/*  AIPlaysAll Pokemon Showdown: a battle in the head, what the moves do
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Most of it comes from the data (Showdown_Dex); this file has the order of the
 *  steps and the moves and abilities that do more than the data says.
 *
 */

#include <algorithm>
#include <utility>
#include "Showdown_Battle.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{


namespace{

uint8_t& on_side(Side& side, SideCondition c){
    return side.conditions[(size_t)c];
}

void clear_hazards(Side& side){
    on_side(side, SideCondition::STEALTH_ROCK) = 0;
    on_side(side, SideCondition::SPIKES) = 0;
    on_side(side, SideCondition::TOXIC_SPIKES) = 0;
    on_side(side, SideCondition::STICKY_WEB) = 0;
}

void add_side_condition(Side& side, SideCondition c, bool long_screens, int gen = 9){
    uint8_t& now = on_side(side, c);
    switch (c){
    case SideCondition::SPIKES: now = (uint8_t)std::min(now + 1, gen == 2 ? 1 : 3); break;
    case SideCondition::TOXIC_SPIKES: now = (uint8_t)std::min(now + 1, 2); break;
    case SideCondition::STEALTH_ROCK:
    case SideCondition::STICKY_WEB: now = 1; break;
    case SideCondition::REFLECT:
    case SideCondition::LIGHT_SCREEN:
    case SideCondition::AURORA_VEIL: if (now == 0) now = long_screens ? (uint8_t)8 : (uint8_t)5; break;
    case SideCondition::TAILWIND: if (now == 0) now = 4; break;
    case SideCondition::NONE:
    case SideCondition::OTHER: break;
    default: if (now == 0) now = 5; break;
    }
}

}


//  True: it can use its move.
bool Battle::before_move(int side, M id){
    Side& own = s->sides[side];
    Active& active = own.active;
    Mon& mon = own.mon();
    const Move& move = m_dex.move(id);
    const A name = ability(side);
    const auto stopped = [&]{
        active.locked = M::NONE;
        active.clear(Volatile::CHARGING);
        active.clear(Volatile::LOCKED_MOVE);
        active.hidden = false;
        active.stall = 0;
        active.failed = true;
        return false;
    };
    active.clear(Volatile::GLAIVE_RUSH);
    if (id != M::destinybond || m_gen <= 6){
        active.clear(Volatile::DESTINY_BOND);
    }

    if (mon.status == Status::SLP){
        const uint8_t step = name == A::earlybird ? (uint8_t)2 : (uint8_t)1;
        mon.status_turns = mon.status_turns > step ? (uint8_t)(mon.status_turns - step) : (uint8_t)0;
        if (mon.status_turns == 0){
            cure(side);
            if (m_gen == 1){
                return stopped();
            }
        }else if (!move.has(F_SLEEP_USABLE)){
            return stopped();
        }
    }else if (mon.status == Status::FRZ){
        const bool thaws = move.has(F_DEFROST) && !(id == M::burnup && !has_type(side, Type::FIRE));
        if (thaws){
            cure(side);
        }else if (m_dex.champions()){
            if (mon.status_turns > 0) mon.status_turns--;
            if (mon.status_turns == 0 || m_random.chance(1, 4)) cure(side);
            else return stopped();
        }else if (m_gen >= 3 && m_random.chance(1, 5)){
            cure(side);
        }else{
            return stopped();
        }
    }
    if (name == A::truant){
        if (active.has(Volatile::TRUANT)){
            if (m_gen >= 5) active.clear(Volatile::TRUANT);
            return stopped();
        }
        if (m_gen >= 5) active.set(Volatile::TRUANT);
    }
    if (active.has(Volatile::FLINCH)){
        return stopped();
    }
    if (m_gen == 1 && s->sides[1 - side].active.has(Volatile::TRAPPED_BY_MOVE) && s->sides[1 - side].active.locked != M::NONE){
        return stopped();
    }
    //  Chosen before it was forbidden.
    if (active.dynamax == 0 && id != M::struggle){
        if (active.taunt > 0 && move.status()) return stopped();
        if (active.disable > 0 && active.disabled == id) return stopped();
        if (active.throat_chop > 0 && move.has(F_SOUND)) return stopped();
        if (active.heal_block > 0 && move.has(F_HEAL)) return stopped();
    }
    if (active.confusion > 0){
        if (--active.confusion == 0){
            active.clear(Volatile::CONFUSION);
        }else if (m_gen >= 7 ? m_random.chance(33, 100) : m_random.chance(1, 2)){
            //  40 power, by its own Attack, and nothing helps or hinders.
            const int attack = std::max(1, boosted(active.stats[ATK], active.boosts[ATK]));
            const int defense = std::max(1, boosted(active.stats[DEF], active.boosts[DEF]));
            const int amount = (2 * mon.build->level / 5 + 2) * 40 * attack / defense / 50 + 2;
            hurt(side, std::max(1, amount * (every_roll ? 85 + m_random.below(16) : 92) / 100), Cause::SELF);
            return stopped();
        }
    }
    if (active.has(Volatile::ATTRACT) && m_random.chance(1, 2)){
        return stopped();
    }
    if (mon.status == Status::PAR && (m_dex.champions() ? m_random.chance(1, 8) : m_random.chance(1, 4))){
        return stopped();
    }
    return true;
}


void Battle::do_move(int side, uint8_t choice){
    Side& own = s->sides[side];
    Active& active = own.active;
    const uint8_t own_slot = active.slot;
    if (own.mon().hp == 0){
        return;
    }
    if (choice == FORCED){
        if (active.has(Volatile::MUST_RECHARGE)){
            active.clear(Volatile::MUST_RECHARGE);
            active.moved = true;
            return;
        }
        if (active.locked != M::NONE){
            const M id = active.locked;
            const bool can = before_move(side, id);
            active.moved = true;
            if (can){
                use_move(side, id, false, false);
            }
            return;
        }
        const bool can = before_move(side, M::struggle);
        active.moved = true;
        if (can){
            use_move(side, M::struggle, false, false);
        }
        return;
    }
    int slot = choice & 3;
    const bool special = choice >= SPECIAL_1;
    if (active.encore > 0 && active.encored != M::NONE && !special){
        for (int c = 0; c < 4; c++){
            if (active.moves[c] == active.encored) slot = c;
        }
    }
    const M id = active.moves[slot];
    if (id == M::NONE){
        return;
    }
    const bool can = before_move(side, id);
    if (!can){
        active.moved = true;
        return;
    }
    uint8_t& pp = *pp_of(side, slot);
    pp = pp > 0 ? (uint8_t)(pp - 1) : (uint8_t)0;
    const Target target = m_dex.move(id).target;
    if (pp > 0 && ability(1 - side) == A::pressure && target != Target::SELF && target != Target::OWN_SIDE && (id != M::curse || has_type(side, Type::GHOST))){
        pp--;
    }
    const bool charged = active.has(Volatile::CHARGE);
    use_move(side, id, special, false);
    if (charged && own.active.slot == own_slot && id != M::charge && m_dex.move(id).type == Type::ELECTRIC){
        own.active.clear(Volatile::CHARGE);
    }
    //  (It may have been dragged out, or Baton Pass waits.)
    own.active.moved = true;
    const int foe = 1 - side;
    if (m_dex.move(id).has(F_DANCE) && !own.active.failed && ability(foe) == A::dancer && s->sides[foe].mon().hp > 0 && !s->sides[foe].active.hidden){
        use_move(foe, id, false, true);
    }
}


//  Something the foe has stops the move altogether.
bool Battle::blocked(int side, const Use& use){
    const int foe = 1 - side;
    Active& target = s->sides[foe].active;
    const bool status = use.category == Category::STATUS;
    const bool prankster = ability(side) == A::prankster && status && m_gen >= 7;
    if (prankster && has_type(foe, Type::DARK)){
        return true;
    }
    int order = use.z || use.max ? 0 : use.move->priority;
    if (prankster) order++;
    if (use.id == M::grassyglide && s->terrain == Terrain::GRASSY && grounded(*s, side)) order++;
    if (ability(side) == A::galewings && use.type == Type::FLYING && (m_gen <= 6 || s->sides[side].mon().hp == max_hp(side))) order++;
    if (ability(side) == A::triage && use.has(F_HEAL)) order += 3;
    if (order > 0){
        if (s->terrain == Terrain::PSYCHIC && grounded(*s, foe)) return true;
        const A name = foe_ability(side);
        if (name == A::queenlymajesty || name == A::dazzling || name == A::armortail) return true;
    }

    if (target.has(Volatile::MAX_GUARD)){
        return true;
    }
    if (use.move->has(F_BREAKS_PROTECT)){
        for (const Volatile v : {
            Volatile::PROTECT, Volatile::KINGS_SHIELD, Volatile::SPIKY_SHIELD, Volatile::BANEFUL_BUNKER, Volatile::OBSTRUCT, Volatile::SILK_TRAP,
            Volatile::BURNING_BULWARK,
        }){
            target.clear(v);
        }
        return false;
    }
    if (!use.has(F_PROTECT) && !use.z && !use.max){
        return false;
    }
    const bool contact = use.has(F_CONTACT);
    if (contact && ability(side) == A::unseenfist){
        return false;
    }
    if (target.has(Volatile::PROTECT)){
        return true;
    }
    if (target.has(Volatile::SPIKY_SHIELD)){
        if (contact) hurt(side, std::max(1, base_hp(side) / 8), Cause::INDIRECT);
        return true;
    }
    if (target.has(Volatile::BANEFUL_BUNKER)){
        if (contact) give_status(side, Status::PSN, foe);
        return true;
    }
    if (status){
        return false;
    }
    if (target.has(Volatile::KINGS_SHIELD)){
        if (contact) boost(side, ATK, m_gen >= 8 ? -1 : -2, foe);
        return true;
    }
    if (target.has(Volatile::OBSTRUCT)){
        if (contact) boost(side, DEF, -2, foe);
        return true;
    }
    if (target.has(Volatile::SILK_TRAP)){
        if (contact) boost(side, SPE, -1, foe);
        return true;
    }
    if (target.has(Volatile::BURNING_BULWARK)){
        if (contact) give_status(side, Status::BRN, foe);
        return true;
    }
    return false;
}


//  The foe's ability takes the move in.
void Battle::absorb(int side, const Use& use){
    const int foe = 1 - side;
    switch (foe_ability(side)){
    case A::waterabsorb: case A::dryskin:
        if (use.type == Type::WATER) heal(foe, base_hp(foe) / 4);
        break;
    case A::voltabsorb: if (use.type == Type::ELECTRIC) heal(foe, base_hp(foe) / 4); break;
    case A::eartheater: if (use.type == Type::GROUND) heal(foe, base_hp(foe) / 4); break;
    case A::flashfire: if (use.type == Type::FIRE) s->sides[foe].active.set(Volatile::FLASH_FIRE); break;
    case A::wellbakedbody: if (use.type == Type::FIRE) boost(foe, DEF, 2, foe); break;
    case A::stormdrain: if (use.type == Type::WATER) boost(foe, SPA, 1, foe); break;
    case A::lightningrod: if (use.type == Type::ELECTRIC) boost(foe, SPA, 1, foe); break;
    case A::motordrive: if (use.type == Type::ELECTRIC) boost(foe, SPE, 1, foe); break;
    case A::sapsipper: if (use.type == Type::GRASS) boost(foe, ATK, 1, foe); break;
    case A::windrider: if (use.has(F_WIND)) boost(foe, ATK, 1, foe); break;
    default: break;
    }
}

void Battle::crash(int side){
    hurt(side, base_hp(side) / 2, Cause::INDIRECT);
}


//  What a move does to one Pokemon ("to"): from the move itself, or a side effect.
void Battle::apply(int from, int to, const Effect& effect, bool secondary){
    if (!effect.any){
        return;
    }
    if (effect.has_boosts){
        boost(to, effect.boosts, from);
    }
    if (effect.status != Status::NONE){
        give_status(to, effect.status, from);
    }
    if (effect.volatile_status != Volatile::NONE){
        give_volatile(to, effect.volatile_status, from, secondary);
    }
    if (effect.side != SideCondition::NONE){
        add_side_condition(s->sides[to], effect.side, item(from) == I::lightclay);
    }
    if (effect.weather != Weather::NONE){
        set_weather(effect.weather, from, false);
    }
    if (effect.terrain != Terrain::NONE){
        set_terrain(effect.terrain, from);
    }
}

void Battle::max_move_effect(int side, const Use& use){
    const int foe = 1 - side;
    switch (use.type){
    case Type::NORMAL: boost(foe, SPE, -1, side); break;
    case Type::FIRE: set_weather(Weather::SUN, side, false); break;
    case Type::WATER: set_weather(Weather::RAIN, side, false); break;
    case Type::ELECTRIC: set_terrain(Terrain::ELECTRIC, side); break;
    case Type::GRASS: set_terrain(Terrain::GRASSY, side); break;
    case Type::ICE: set_weather(Weather::HAIL, side, false); break;
    case Type::FIGHTING: boost(side, ATK, 1, side); break;
    case Type::POISON: boost(side, SPA, 1, side); break;
    case Type::GROUND: boost(side, SPD, 1, side); break;
    case Type::FLYING: boost(side, SPE, 1, side); break;
    case Type::PSYCHIC: set_terrain(Terrain::PSYCHIC, side); break;
    case Type::BUG: boost(foe, SPA, -1, side); break;
    case Type::ROCK: set_weather(Weather::SAND, side, false); break;
    case Type::GHOST: boost(foe, DEF, -1, side); break;
    case Type::DRAGON: boost(foe, ATK, -1, side); break;
    case Type::DARK: boost(foe, SPD, -1, side); break;
    case Type::STEEL: boost(side, DEF, 1, side); break;
    case Type::FAIRY: set_terrain(Terrain::MISTY, side); break;
    default: break;
    }
}

void Battle::z_effect(int side, const Use& use){
    Active& active = s->sides[side].active;
    for (size_t c = 0; c < STATS; c++){
        active.boosts[c] = (int8_t)std::clamp(active.boosts[c] + use.move->z_boosts[c], -6, 6);
    }
}


void Battle::use_move(int side, M id, bool special, bool called, bool pursuit){
    const int foe = 1 - side;
    Side& own = s->sides[side];
    Active& active = own.active;
    Mon& mon = own.mon();
    Use use = prepare(side, id, special);
    use.pursuit = pursuit;
    const Move& move = *use.move;
    if (!called){
        active.rolls = active.last_move == id && !active.failed ? (uint8_t)std::min(active.rolls + 1, 20) : (uint8_t)0;
        active.last_move = id;
    }
    active.acts = (uint8_t)std::min(active.acts + 1, 200);
    active.failed = false;
    if (!use.has(F_STALLING) && id != M::endure){
        active.stall = 0;
    }
    if (!called && active.dynamax == 0 && id != M::struggle && (m_dex.item(item(side)).choice || ability(side) == A::gorillatactics)){
        active.choice = id;
    }
    s->mold = goes_through_abilities(side, move);
    struct Unmold{
        State& state;
        ~Unmold(){ state.mold = false; }
    } unmold{*s};

    if (use.z && move.status()){
        z_effect(side, use);
    }

    //  Moves of two turns
    if (use.has(F_CHARGE) && !use.z && !use.max){
        if (active.locked == id && active.has(Volatile::CHARGING)){
            active.locked = M::NONE;
            active.clear(Volatile::CHARGING);
            active.hidden = false;
        }else{
            const Weather sky = weather();
            const bool sun = sky == Weather::SUN || sky == Weather::HARSH_SUN;
            const bool rain = sky == Weather::RAIN || sky == Weather::HEAVY_RAIN;
            bool now = ((id == M::solarbeam || id == M::solarblade) && sun) || (id == M::electroshot && rain);
            if (id == M::meteorbeam || id == M::electroshot) boost(side, SPA, 1, side);
            if (id == M::skullbash) boost(side, DEF, 1, side);
            if (!now && item(side) == I::powerherb){
                lose_item(side, true);
                now = true;
            }
            if (!now){
                active.locked = id;
                active.set(Volatile::CHARGING);
                active.hidden = id == M::fly || id == M::dig || id == M::dive || id == M::bounce || id == M::phantomforce || id == M::shadowforce;
                return;
            }
        }
    }

    {
        const A name = ability(side);
        if (name == A::stancechange && mon.build->other != nullptr && !active.has(Volatile::TRANSFORMED)){
            if (use.category != Category::STATUS && active.species == mon.build->species){
                change_forme(side, mon.build->other, false);
            }else if (id == M::kingsshield && active.species != mon.build->species){
                change_forme(side, mon.build, false);
            }
        }
    }

    const auto change_type = [&]{
        const A name = ability(side);
        if ((name == A::protean || name == A::libero) && (m_gen <= 8 || !active.changed) && use.type != Type::NONE && !mon.terastallized &&
            id != M::struggle && !(active.types[0] == use.type && active.types[1] == Type::NONE)
        ){
            active.types[0] = use.type;
            active.types[1] = active.extra_type = Type::NONE;
            active.changed = true;
        }
    };

    const bool aims_at_foe = use.max ? use.category != Category::STATUS : move.target == Target::FOE;
    if (aims_at_foe && s->sides[foe].mon().hp == 0){
        active.failed = true;
        if (move.self_destruct == 1 && m_gen <= 4){
            mon.hp = 0;
            s->last_down = (int8_t)side;
        }
        return;
    }
    if (use.category == Category::STATUS){
        if (use.max){
            use.id = M::maxguard;
        }
        change_type();
        status_move(side, use);
        return;
    }

    //  Why an attack can fail
    bool fails = false;
    const uint8_t theirs = s->todo[foe];
    switch (id){
    case M::fakeout: case M::firstimpression: fails = !use.z && !use.max && active.acts > 1; break;
    case M::suckerpunch: case M::thunderclap:
        fails = !use.z && !use.max && !(theirs < SWITCH_1 && !m_dex.move(s->sides[foe].active.moves[theirs & 3]).status()) && !(theirs == FORCED && s->sides[foe].active.locked != M::NONE);
        break;
    case M::upperhand:
        fails = !(theirs < SWITCH_1 && priority(foe, theirs) > 0 && !m_dex.move(s->sides[foe].active.moves[theirs & 3]).status());
        break;
    case M::focuspunch: fails = !use.z && !use.max && active.hurt_physical + active.hurt_special > 0; break;
    case M::poltergeist: fails = s->sides[foe].mon().item == I::NONE; break;
    case M::snore: fails = mon.status != Status::SLP; break;
    case M::lastresort: fails = active.acts < 3; break;
    case M::burnup: fails = !has_type(side, Type::FIRE); break;
    case M::doubleshock: fails = !has_type(side, Type::ELECTRIC); break;
    case M::steelroller: fails = s->terrain == Terrain::NONE; break;
    case M::hyperspacefury: fails = m_dex.species(active.species).id != "hoopaunbound"; break;
    case M::naturalgift: fails = !m_dex.item(item(side)).berry; break;
    case M::fling: fails = m_dex.item(item(side)).fling == 0; break;
    case M::counter: fails = active.hurt_physical == 0; break;
    case M::mirrorcoat: fails = active.hurt_special == 0; break;
    case M::metalburst: case M::comeuppance: fails = active.hurt_physical + active.hurt_special == 0; break;
    default: break;
    }
    {
        const Weather sky = weather();
        if ((sky == Weather::HARSH_SUN && use.type == Type::WATER) || (sky == Weather::HEAVY_RAIN && use.type == Type::FIRE)) fails = true;
        const A damp = ability(foe);
        if ((move.self_destruct == 1 || move.half_recoil) && (damp == A::damp || ability(side) == A::damp) && id != M::steelbeam && id != M::chloroblast) fails = true;
    }
    if (use.has(F_FUTURE) && !use.max){
        Side& there = s->sides[foe];
        if (there.future == 0 && !fails){
            there.future = 3;
            there.future_from = active.slot;
            there.future_move = id;
        }else{
            active.failed = true;
        }
        return;
    }
    if (fails){
        active.failed = true;
        active.locked = M::NONE;
        return;
    }

    change_type();

    //  The damage a Pokemon does to itself in any case
    const bool sacrifice = move.self_destruct == 1;

    //  Does it reach the foe?
    bool reaches = true;
    const Active& target = s->sides[foe].active;
    if (target.hidden && ability(side) != A::noguard && ability(foe) != A::noguard){
        const M there = target.locked;
        reaches =
            there == M::dig ? id == M::earthquake || id == M::magnitude : there == M::dive ? id == M::surf || id == M::whirlpool :
            there == M::fly || there == M::bounce ? id == M::gust || id == M::twister || id == M::thunder || id == M::hurricane || id == M::skyuppercut || id == M::thousandarrows :
            false;
    }
    if (reaches && blocked(side, use)){
        reaches = false;
        if ((use.z || use.max) && !target.has(Volatile::MAX_GUARD)){
            //  A quarter goes through; that is not worth a rule of its own.
            hurt(foe, calculate(side, use, false).at(8) / 4, Cause::MOVE);
            if (use.max) max_move_effect(side, use);
        }
    }
    if (reaches && immune(side, use)){
        absorb(side, use);
        reaches = false;
    }
    if (reaches){
        const int hit = accuracy(side, use);
        if (hit >= 0 && (plain ? hit < 50 : m_random.below(100) >= hit)){
            reaches = false;
            if (item(side) == I::blunderpolicy){
                lose_item(side, true);
                boost(side, SPE, 2, side);
            }
        }
    }
    if (!reaches){
        active.failed = true;
        active.rolls = 0;
        if (move.crash) crash(side);
        if (sacrifice){
            mon.hp = 0;
            s->last_down = (int8_t)side;
        }
        if (move.half_recoil) hurt(side, (base_hp(side) + 1) / 2, Cause::INDIRECT);
        if (active.has(Volatile::LOCKED_MOVE)){
            rampage(side);
        }
        return;
    }
    hit_with(side, use);
    if (sacrifice && s->sides[side].mon().hp > 0){
        //  (Whoever went down last wins when it was the last of both.)
        const int8_t last = s->last_down;
        s->sides[side].mon().hp = 0;
        s->last_down = s->sides[foe].mon().hp == 0 ? last : (int8_t)side;
    }
}


void Battle::hit_with(int side, Use& use){
    const int foe = 1 - side;
    const Move& move = *use.move;
    Side& own = s->sides[side];
    Side& there = s->sides[foe];
    Active& active = own.active;
    Mon& mon = own.mon();
    const uint8_t own_slot = active.slot;
    const uint8_t foe_slot = there.active.slot;

    int hits = 1;
    if (!use.z && !use.max){
        if (move.hits_most > 1){
            const bool dice = item(side) == I::loadeddice;
            if (move.hits_least == move.hits_most){
                hits = move.hits_most;
                if (hits == 10 && dice) hits = 4 + m_random.below(7);
            }else if (ability(side) == A::skilllink){
                hits = move.hits_most;
            }else if (dice){
                hits = 4 + m_random.below(2);
            }else if (plain){
                hits = 3;
            }else if (m_gen >= 5){
                const int luck = m_random.below(20);
                hits = luck < 7 ? 2 : luck < 14 ? 3 : luck < 17 ? 4 : 5;
            }else{
                const int luck = m_random.below(8);
                hits = luck < 3 ? 2 : luck < 6 ? 3 : luck < 7 ? 4 : 5;
            }
        }else if (use.id == M::beatup){
            hits = std::max(1, living(side));
        }else if (ability(side) == A::parentalbond && !use.has(F_CHARGE) && move.self_destruct == 0 && !move.ohko){
            hits = 2;
        }
    }

    if (ability(side) == A::gulpmissile && (use.id == M::surf || use.id == M::dive) && active.catch_of == 0){
        active.catch_of = mon.hp * 2 > max_hp(side) ? (uint8_t)1 : (uint8_t)2;
    }

    //  Screens go before the hit.
    if (use.id == M::brickbreak || use.id == M::psychicfangs || use.id == M::ragingbull){
        for (const SideCondition c : {SideCondition::REFLECT, SideCondition::LIGHT_SCREEN, SideCondition::AURORA_VEIL}){
            on_side(there, c) = 0;
        }
    }
    if (use.id == M::spectralthief){
        for (size_t c = 0; c < STATS; c++){
            if (there.active.boosts[c] > 0){
                boost(side, (Stat)c, there.active.boosts[c], side);
                there.active.boosts[c] = 0;
            }
        }
    }

    const Item& held = m_dex.item(item(side));
    const bool gem = held.gem != Type::NONE && held.gem == use.type && !use.z && !use.max;
    const bool force = ability(side) == A::sheerforce && move.sheer_force && !use.z && !use.max;
    const bool bypass = !there.active.has(Volatile::SUBSTITUTE) || (m_gen >= 6 && (use.has(F_SOUND) || use.has(F_BYPASS_SUB))) ||
        (m_gen >= 6 && ability(side) == A::infiltrator);
    int total = 0;
    bool on_substitute = false;
    const int types = effectiveness(*s, side, use);
    const double critical = critical_chance(side, use);
    for (int c = 0; c < hits; c++){
        use.hit = (uint8_t)(c + 1);
        if (c > 0 && move.multi_accuracy && item(side) != I::loadeddice){
            const int hit = accuracy(side, use);
            if (hit >= 0 && !plain && m_random.below(100) >= hit) break;
        }
        const bool crit = critical >= 1 || (critical > 0 && !plain && m_random.unit() < critical);
        Damage damage = calculate(side, use, crit);
        if (ability(side) == A::parentalbond && c == 1 && damage.fixed < 0){
            damage.last = damage.last / (m_gen == 6 ? 2 : 4);
        }
        Mon& target = there.mon();
        Active& victim = there.active;
        int amount = 0;
        if (!bypass && victim.has(Volatile::SUBSTITUTE)){
            amount = std::min(roll(damage, victim.substitute), (int)victim.substitute);
            victim.substitute = (uint16_t)(victim.substitute - amount);
            on_substitute = true;
            total += amount;
            if (victim.substitute == 0){
                victim.clear(Volatile::SUBSTITUTE);
                if (m_gen == 1){
                    active.clear(Volatile::MUST_RECHARGE);
                }
            }
            if (m_gen >= 5){
                drain(side, use, amount);
            }
            for (const Secondary& secondary : move.secondaries){
                if (!force && !use.max && !use.z && secondary.self.any && (secondary.chance >= 100 || m_random.below(100) < secondary.chance)) apply(side, side, secondary.self, true);
            }
            continue;
        }
        on_substitute = false;
        const int whole = max_hp(foe);
        amount = roll(damage, target.hp);
        //  What keeps it up
        const A name = foe_ability(side);
        if (name == A::disguise && !target.ability_used && amount > 0){
            target.ability_used = true;
            hurt(foe, m_gen >= 8 ? std::max(1, whole / 8) : 0, Cause::SELF);
            continue;
        }
        if (name == A::iceface && !target.ability_used && use.category == Category::PHYSICAL && amount > 0){
            target.ability_used = true;
            if (target.build->other != nullptr) change_forme(foe, target.build->other, true);
            continue;
        }
        bool sash = false;
        if (amount >= target.hp && target.hp > 0){
            if (use.id == M::falseswipe || victim.has(Volatile::ENDURE)){
                amount = target.hp - 1;
            }else if (target.hp == whole){
                if (name == A::sturdy && m_gen >= 5) amount = target.hp - 1;
                else if (item(foe) == I::focussash){ amount = target.hp - 1; sash = true; }
            }
            if (amount >= target.hp && item(foe) == I::focusband && m_random.chance(1, 10)) amount = target.hp - 1;
        }
        //  The berry against this type
        const Type resisted = m_dex.item(item(foe)).resists;
        if (resisted != Type::NONE && resisted == use.type && (types > 8 || resisted == Type::NORMAL) && ability(side) != A::unnerve && amount > 0){
            lose_item(foe, true);
        }
        const int before = target.hp;
        const int lost = hurt(foe, amount, Cause::MOVE);
        if (sash) lose_item(foe, true);
        total += lost;
        if (lost > 0){
            drain(side, use, lost);
            uint16_t& kind = use.category == Category::PHYSICAL ? victim.hurt_physical : victim.hurt_special;
            kind = (uint16_t)std::min(65535, kind + lost);
            target.times_hit = (uint8_t)std::min(target.times_hit + 1, 6);
            if (before * 2 > whole && target.hp * 2 <= whole && target.hp > 0){
                if (name == A::berserk) boost(foe, SPA, 1, foe);
                if (name == A::angershell){
                    const int8_t angry[STATS] = {1, -1, 1, -1, 1, 0, 0};
                    boost(foe, angry, foe);
                }
            }
            if (crit && name == A::angerpoint && target.hp > 0) boost(foe, ATK, 12, foe);
            touched(side, use);
        }
        //  Side effects
        if (!force && target.hp > 0 && there.active.slot == foe_slot){
            const bool dust = name == A::shielddust || item(foe) == I::covertcloak;
            const int times = ability(side) == A::serenegrace ? 2 : 1;
            for (const Secondary& secondary : move.secondaries){
                if (use.max || use.z) break;
                if (m_gen == 1 && secondary.foe.status != Status::NONE && has_type(foe, use.type)) continue;
                const int chance = secondary.chance * times;
                if (chance < 100 && (plain ? chance < 30 : m_random.below(100) >= chance)) continue;
                if (!dust) apply(side, foe, secondary.foe, true);
                if (mon.hp > 0) apply(side, side, secondary.self, true);
            }
        }else if (!force && target.hp == 0 && !use.max && !use.z){
            for (const Secondary& secondary : move.secondaries){
                if (secondary.self.any && (secondary.chance >= 100 || m_random.below(100) < secondary.chance)) apply(side, side, secondary.self, true);
            }
        }
        if (target.hp == 0 || mon.hp == 0 || there.active.slot != foe_slot) break;
        if (mon.status == Status::SLP && use.id != M::snore && use.id != M::sleeptalk) break;
    }
    if (gem) lose_item(side, true);
    if (use.type == Type::ELECTRIC) s->sides[side].active.clear(Volatile::CHARGE);
    if (own.active.slot != own_slot) return;
    after_hit(side, use, total, on_substitute);
}


//  Giga Drain and the like: some of what the foe lost.
void Battle::drain(int side, const Use& use, int dealt){
    const Move& move = *use.move;
    if (move.drain[0] == 0 || dealt <= 0 || use.z || use.max || s->sides[side].mon().hp == 0){
        return;
    }
    int amount = std::max(1, (dealt * move.drain[0] + (m_gen >= 5 ? move.drain[1] / 2 : 0)) / move.drain[1]);
    if (item(side) == I::bigroot) amount = amount * 13 / 10;
    if (ability(1 - side) == A::liquidooze) hurt(side, amount, Cause::INDIRECT);
    else heal(side, amount);
}


//  What the ability and the item of who was hit do, for each hit.
void Battle::touched(int side, const Use& use){
    const int foe = 1 - side;
    Side& there = s->sides[foe];
    Mon& target = there.mon();
    Active& victim = there.active;
    const bool contact = use.has(F_CONTACT);
    const bool alive = target.hp > 0;
    const bool physical = use.category == Category::PHYSICAL;
    const A name = foe_ability(side);
    const auto often = [&](int percent){ return plain ? percent >= 50 : m_random.below(100) < percent; };
    if (name == A::gulpmissile && victim.catch_of > 0){
        const uint8_t prey = victim.catch_of;
        victim.catch_of = 0;
        hurt(side, std::max(1, base_hp(side) / 4), Cause::INDIRECT);
        if (prey == 1) boost(side, DEF, -1, foe);
        else give_status(side, Status::PAR, foe);
    }
    if (contact && alive && s->todo[foe] < SWITCH_1 && victim.moves[s->todo[foe] & 3] == M::beakblast && victim.dynamax == 0){
        give_status(side, Status::BRN, foe);        //  It is heating up.
    }
    switch (name){
    case A::roughskin: case A::ironbarbs:
        if (contact) hurt(side, std::max(1, base_hp(side) / (m_gen <= 3 ? 16 : 8)), Cause::INDIRECT);
        break;
    case A::static_: if (contact && often(30)) give_status(side, Status::PAR, foe); break;
    case A::flamebody: if (contact && often(30)) give_status(side, Status::BRN, foe); break;
    case A::cutecharm: if (contact && often(30)) give_volatile(side, Volatile::ATTRACT, foe, true); break;
    case A::poisonpoint: if (contact && often(30)) give_status(side, Status::PSN, foe); break;
    case A::effectspore:
        if (contact && often(30) && !(m_gen >= 6 && has_type(side, Type::GRASS))){
            const int luck = m_random.below(3);
            give_status(side, luck == 0 ? Status::SLP : luck == 1 ? Status::PAR : Status::PSN, foe);
        }
        break;
    case A::gooey: case A::tanglinghair: if (contact) boost(side, SPE, -1, foe); break;
    case A::aftermath: if (contact && !alive) hurt(side, std::max(1, base_hp(side) / 4), Cause::INDIRECT); break;
    case A::innardsout: if (!alive) hurt(side, victim.hurt_physical + victim.hurt_special, Cause::INDIRECT); break;
    case A::mummy: case A::lingeringaroma: if (contact) replace_ability(side, name); break;
    case A::wanderingspirit:
        if (contact){
            const A other = s->sides[side].active.ability;
            if (!m_dex.ability(other).cannot_suppress){
                replace_ability(side, name);
                replace_ability(foe, other);
            }
        }
        break;
    case A::cursedbody: if (often(30) && !use.max) give_volatile(side, Volatile::DISABLE, foe, true); break;
    case A::weakarmor:
        if (physical && alive){
            const int8_t weak[STATS] = {0, -1, 0, 0, (int8_t)(m_gen >= 7 ? 2 : 1), 0, 0};
            boost(foe, weak, foe);
        }
        break;
    case A::stamina: if (alive) boost(foe, DEF, 1, foe); break;
    case A::justified: if (use.type == Type::DARK && alive) boost(foe, ATK, 1, foe); break;
    case A::rattled: if ((use.type == Type::DARK || use.type == Type::BUG || use.type == Type::GHOST) && alive) boost(foe, SPE, 1, foe); break;
    case A::thermalexchange: if (use.type == Type::FIRE && alive) boost(foe, ATK, 1, foe); break;
    case A::steamengine: if ((use.type == Type::FIRE || use.type == Type::WATER) && alive) boost(foe, SPE, 6, foe); break;
    case A::watercompaction: if (use.type == Type::WATER && alive) boost(foe, DEF, 2, foe); break;
    case A::cottondown: boost(side, SPE, -1, foe); break;
    case A::electromorphosis: if (alive) victim.set(Volatile::CHARGE); break;
    case A::windpower: if (use.has(F_WIND) && alive) victim.set(Volatile::CHARGE); break;
    case A::seedsower: set_terrain(Terrain::GRASSY, foe); break;
    case A::sandspit: set_weather(Weather::SAND, foe, false); break;
    case A::toxicdebris: if (physical) add_side_condition(s->sides[side], SideCondition::TOXIC_SPIKES, false); break;
    case A::colorchange:
        if (alive && use.type != Type::NONE && !target.terastallized){
            victim.types[0] = use.type;
            victim.types[1] = Type::NONE;
        }
        break;
    default:
        break;
    }
    switch (ability(side)){
    case A::poisontouch: if (contact && alive && often(30)) give_status(foe, Status::PSN, side); break;
    case A::toxicchain: if (alive && often(30)) give_status(foe, Status::TOX, side); break;
    case A::stench: if (alive && often(10)) give_volatile(foe, Volatile::FLINCH, side, true); break;
    default: break;
    }
    switch (item(foe)){
    case I::rockyhelmet: if (contact) hurt(side, std::max(1, base_hp(side) / 6), Cause::INDIRECT); break;
    case I::airballoon: lose_item(foe, false); break;
    case I::weaknesspolicy:
        if (alive && effectiveness(*s, side, use) > 8){
            lose_item(foe, true);
            const int8_t both[STATS] = {2, 0, 2, 0, 0, 0, 0};
            boost(foe, both, foe);
        }
        break;
    case I::absorbbulb: if (alive && use.type == Type::WATER){ lose_item(foe, true); boost(foe, SPA, 1, foe); } break;
    case I::cellbattery: if (alive && use.type == Type::ELECTRIC){ lose_item(foe, true); boost(foe, ATK, 1, foe); } break;
    case I::snowball: if (alive && use.type == Type::ICE){ lose_item(foe, true); boost(foe, ATK, 1, foe); } break;
    case I::luminousmoss: if (alive && use.type == Type::WATER){ lose_item(foe, true); boost(foe, SPD, 1, foe); } break;
    case I::keeberry: if (alive && physical){ lose_item(foe, true); boost(foe, DEF, 1, foe); } break;
    case I::marangaberry: if (alive && !physical){ lose_item(foe, true); boost(foe, SPD, 1, foe); } break;
    case I::enigmaberry: if (alive && effectiveness(*s, side, use) > 8){ lose_item(foe, true); heal(foe, base_hp(foe) / 4); } break;
    case I::jabocaberry: if (physical){ lose_item(foe, true); hurt(side, base_hp(side) / 8, Cause::INDIRECT); } break;
    case I::rowapberry: if (!physical){ lose_item(foe, true); hurt(side, base_hp(side) / 8, Cause::INDIRECT); } break;
    default: break;
    }
}


void Battle::after_hit(int side, const Use& use, int dealt, bool on_substitute){
    const int foe = 1 - side;
    const Move& move = *use.move;
    Side& own = s->sides[side];
    Side& there = s->sides[foe];
    Active& active = own.active;
    Active& victim = there.active;
    Mon& mon = own.mon();
    Mon& target = there.mon();
    const bool down = target.hp == 0;
    const bool force = ability(side) == A::sheerforce && move.sheer_force && !use.z && !use.max;
    const bool normal = !use.z && !use.max;

    if (normal && move.recoil[0] > 0 && dealt > 0 && use.id != M::struggle){
        hurt(side, std::max(1, (dealt * move.recoil[0] + (m_gen >= 5 ? move.recoil[1] / 2 : 0)) / move.recoil[1]), Cause::RECOIL);
    }
    if (use.id == M::struggle){
        hurt(side, std::max(1, m_gen >= 4 ? (base_hp(side) + (m_gen >= 5 ? 2 : 0)) / 4 : dealt / (m_gen == 1 ? 2 : 4)), Cause::SELF);
    }
    if (normal && move.half_recoil) hurt(side, (base_hp(side) + 1) / 2, Cause::INDIRECT);
    if (use.id == M::finalgambit || (move.self_destruct == 2)){
        mon.hp = 0;
        if (!down) s->last_down = (int8_t)side;
    }
    if (down && victim.has(Volatile::DESTINY_BOND) && active.dynamax == 0 && mon.hp > 0){
        mon.hp = 0;
        s->last_down = (int8_t)side;
    }
    if (use.max){
        max_move_effect(side, use);
    }
    if (mon.terastallized && mon.build->tera == Type::STELLAR && use.type != Type::NONE){
        active.used_stellar[(size_t)use.type] = true;
    }
    if ((use.type == Type::FIRE || move.has(F_THAWS_TARGET)) && target.status == Status::FRZ && !down && !on_substitute){
        cure(foe);
    }
    if (m_gen == 1 && move.self.volatile_status == Volatile::MUST_RECHARGE && down){
        //  No rest after a KO.
    }else if (mon.hp > 0 && normal && !(use.id == M::diamondstorm && m_gen >= 7 && (plain || m_random.chance(1, 2)))){
        apply(side, side, move.self, false);
    }

    if (down && mon.hp > 0){
        switch (ability(side)){
        case A::moxie: case A::chillingneigh: case A::asoneglastrier: boost(side, ATK, 1, side); break;
        case A::grimneigh: case A::asonespectrier: case A::soulheart: boost(side, SPA, 1, side); break;
        case A::beastboost:{
            int best = 0;
            for (int c = 1; c < 5; c++){
                if (active.stats[c] > active.stats[best]) best = c;
            }
            boost(side, (Stat)best, 1, side);
            break;
        }
        case A::battlebond:
            if (m_gen >= 9 && !mon.ability_used){
                mon.ability_used = true;
                const int8_t bond[STATS] = {1, 0, 1, 0, 1, 0, 0};
                boost(side, bond, side);
            }else if (m_gen <= 8 && mon.build->other != nullptr){
                change_forme(side, mon.build->other, true);
            }
            break;
        default: break;
        }
        if (use.id == M::fellstinger) boost(side, ATK, m_gen >= 7 ? 3 : 2, side);
    }

    //  The moves that do more
    const bool safe = foe_ability(side) == A::shielddust || item(foe) == I::covertcloak || force;   //  From side effects.
    if (normal && !on_substitute){
        switch (use.id){
        case M::knockoff:
            if (removable(foe) && !(ability(foe) == A::stickyhold && !down)) lose_item(foe, false);
            break;
        case M::thief: case M::covet:
            if (mon.item == I::NONE && removable(foe) && ability(foe) != A::stickyhold && mon.hp > 0){
                const I taken = target.item;
                lose_item(foe, false);
                mon.item = taken;
            }
            break;
        case M::bugbite: case M::pluck: case M::incinerate:
            if (m_dex.item(target.item).berry && ability(foe) != A::stickyhold) lose_item(foe, false);
            break;
        case M::clearsmog:
            for (int8_t& value : victim.boosts) value = 0;
            break;
        case M::smackdown: case M::thousandarrows:
            if (!down && !grounded(*s, foe)) victim.set(Volatile::SMACK_DOWN);
            break;
        case M::throatchop: if (!down && !safe) give_volatile(foe, Volatile::THROAT_CHOP, side, true); break;
        case M::wakeupslap: if (target.status == Status::SLP && !down) cure(foe); break;
        case M::smellingsalts: if (target.status == Status::PAR && !down) cure(foe); break;
        case M::sparklingaria: if (target.status == Status::BRN && !down) cure(foe); break;
        case M::spiritshackle: case M::anchorshot: case M::thousandwaves: if (!down && !safe) victim.set(Volatile::TRAPPED); break;
        case M::alluringvoice: if (!down && !safe && victim.raised) give_volatile(foe, Volatile::CONFUSION, side, true); break;
        case M::burningjealousy: if (!down && !safe && victim.raised) give_status(foe, Status::BRN, side); break;
        case M::triattack:
            if (!down && !safe && !plain && m_random.chance(20, 100) && move.secondaries.empty()){
                const int luck = m_random.below(3);
                give_status(foe, luck == 0 ? Status::BRN : luck == 1 ? Status::PAR : Status::FRZ, side);
            }
            break;
        case M::direclaw:
            if (!down && !safe && !plain && m_random.chance(m_dex.champions() ? 30 : 50, 100)){
                const int luck = m_random.below(3);
                give_status(foe, luck == 0 ? Status::PSN : luck == 1 ? Status::PAR : Status::SLP, side);
            }
            break;
        case M::coreenforcer: if (!down && victim.moved) victim.set(Volatile::GASTRO_ACID); break;
        case M::spitup: active.stockpile = 0; break;
        default: break;
        }
        if (move.effect.volatile_status == Volatile::TRAPPED_BY_MOVE && !down){
            give_volatile(foe, Volatile::TRAPPED_BY_MOVE, side, true);
        }else if (move.effect.any && !down){
            apply(side, foe, move.effect, true);
        }
    }
    if (normal && mon.hp > 0){
        switch (use.id){
        case M::rapidspin: case M::mortalspin:
            if (!(force && m_gen >= 5)){
                clear_hazards(own);
                active.bound = 0;
                active.clear(Volatile::LEECH_SEED);
            }
            break;
        case M::stoneaxe: add_side_condition(there, SideCondition::STEALTH_ROCK, false); break;
        case M::ceaselessedge: add_side_condition(there, SideCondition::SPIKES, false); break;
        case M::icespinner: case M::steelroller:
            s->terrain = Terrain::NONE;
            boosted_by_field(0);
            boosted_by_field(1);
            break;
        case M::burnup:
        case M::doubleshock:
            for (Type& type : active.types){
                if (type == use.type) type = Type::NONE;
            }
            if (active.types[0] == Type::NONE) std::swap(active.types[0], active.types[1]);
            break;
        case M::relicsong:
            if (mon.build->other != nullptr) change_forme(side, active.species == mon.build->species ? mon.build->other : mon.build, false);
            break;
        case M::fling: lose_item(side, true); break;
        case M::naturalgift: lose_item(side, true); break;
        default: break;
        }
    }

    //  Outrage and the like
    if (active.has(Volatile::LOCKED_MOVE) && active.locked == use.id && mon.hp > 0){
        rampage(side);
    }
    if (use.id == M::rollout || use.id == M::iceball){
        active.locked = active.rolls >= 4 ? M::NONE : use.id;
    }
    if (m_gen == 1 && move.self.volatile_status == Volatile::TRAPPED_BY_MOVE && mon.hp > 0){
        if (active.locked == M::NONE && !down){
            active.locked = use.id;
            const int luck = m_random.below(8);
            active.locked_turns = (uint8_t)(luck < 3 ? 1 : luck < 6 ? 2 : luck < 7 ? 3 : 4);
            active.set(Volatile::TRAPPED_BY_MOVE);
        }else if (down || active.locked_turns <= 1){
            active.locked = M::NONE;
            active.clear(Volatile::TRAPPED_BY_MOVE);
        }else{
            active.locked_turns--;
        }
    }

    //  The items of the user
    if (mon.hp > 0 && item(side) == I::lifeorb && !force && !(on_substitute && m_gen <= 4) && use.category != Category::STATUS){
        hurt(side, std::max(1, base_hp(side) / 10), Cause::INDIRECT);
    }
    if (mon.hp > 0 && item(side) == I::shellbell && dealt > 0) heal(side, std::max(1, dealt / 8));
    if (mon.hp > 0 && item(side) == I::throatspray && use.has(F_SOUND)){
        lose_item(side, true);
        boost(side, SPA, 1, side);
    }
    if (!down && dealt > 0 && !on_substitute && (item(side) == I::kingsrock || item(side) == I::razorfang) && m_random.chance(10, 100)){
        give_volatile(foe, Volatile::FLINCH, side, true);
    }

    //  Who goes out
    if (normal && move.drags && !down && !on_substitute && mon.hp > 0){
        drag(foe);
        return;
    }
    if (!down && dealt > 0 && !on_substitute && mon.hp > 0 && !force){
        if (item(foe) == I::redcard){
            lose_item(foe, true);
            drag(side);
            return;
        }
        if (item(foe) == I::ejectbutton && has_living_bench(foe) && m_pivot < 0){
            lose_item(foe, true);
            ask_pivot(foe, Move::Pivot::YES);
            return;
        }
        if (ability(foe) == A::pickpocket && use.has(F_CONTACT) && target.item == I::NONE && removable(side)){
            const I taken = mon.item;
            lose_item(side, false);
            target.item = taken;
        }
        if (ability(side) == A::magician && mon.item == I::NONE && removable(foe)){
            const I taken = target.item;
            lose_item(foe, false);
            mon.item = taken;
        }
    }
    if (normal && move.pivot != Move::Pivot::NONE && mon.hp > 0 && m_pivot < 0){
        ask_pivot(side, Move::Pivot::YES);
    }
}


//  Another turn of Outrage. After the last one the Pokemon is confused.
void Battle::rampage(int side){
    Active& active = s->sides[side].active;
    if (active.locked_turns > 0){
        active.locked_turns--;
        return;
    }
    active.locked = M::NONE;
    active.clear(Volatile::LOCKED_MOVE);
    give_volatile(side, Volatile::CONFUSION, side, false);
}


void Battle::status_move(int side, Use& use){
    const int foe = 1 - side;
    const Move& move = *use.move;
    Side& own = s->sides[side];
    Side& there = s->sides[foe];
    Active& active = own.active;
    Active& target = there.active;
    Mon& mon = own.mon();
    Mon& victim = there.mon();
    const int whole = max_hp(side);
    const bool sun = weather() == Weather::SUN || weather() == Weather::HARSH_SUN;
    const auto fail = [&]{ active.failed = true; };

    //  Protect and the like
    if (use.has(F_STALLING) || use.id == M::endure || use.id == M::maxguard){
        const int one_in = m_gen >= 6 ? 3 : 2;
        int whole_chance = 1;
        for (int c = 0; c < std::min<int>(active.stall, 6); c++) whole_chance *= one_in;
        const bool last = !(s->todo[foe] < SWITCH_1 || s->todo[foe] == FORCED);
        if ((plain ? active.stall > 0 : !m_random.chance(1, whole_chance)) || last){
            active.stall = 0;
            fail();
            return;
        }
        active.stall++;
        switch (use.id){
        case M::maxguard: active.set(Volatile::MAX_GUARD); break;
        case M::kingsshield: active.set(Volatile::KINGS_SHIELD); break;
        case M::spikyshield: active.set(Volatile::SPIKY_SHIELD); break;
        case M::banefulbunker: active.set(Volatile::BANEFUL_BUNKER); break;
        case M::obstruct: active.set(Volatile::OBSTRUCT); break;
        case M::silktrap: active.set(Volatile::SILK_TRAP); break;
        case M::burningbulwark: active.set(Volatile::BURNING_BULWARK); break;
        case M::endure: active.set(Volatile::ENDURE); break;
        default: active.set(Volatile::PROTECT); break;
        }
        return;
    }

    const bool aimed = move.target == Target::FOE && !(use.id == M::curse && !has_type(side, Type::GHOST));
    if (aimed || move.target == Target::FOE_SIDE){
        const bool passes = target.hidden && use.id != M::toxic && ability(side) != A::noguard && move.target == Target::FOE;
        if (passes || (move.target == Target::FOE && blocked(side, use))){
            fail();
            return;
        }
        const bool bounces = move.has(F_REFLECTABLE) && !s->mold && (ability(foe) == A::magicbounce || target.has(Volatile::MAGIC_COAT));
        if (bounces){
            active.moved = true;
            const int back = move.target == Target::FOE ? accuracy(foe, use) : -1;
            if (back >= 0 && !plain && m_random.below(100) >= back){
                //  It missed.
            }else if (move.target == Target::FOE_SIDE){
                add_side_condition(own, move.effect.side, false);
            }else if (move.drags){
                drag(side);
            }else if (move.effect.any){
                apply(foe, side, move.effect, false);
            }
            fail();
            return;
        }
    }
    if (aimed){
        if (immune(side, use)){
            absorb(side, use);
            fail();
            return;
        }
        const bool doll = target.has(Volatile::SUBSTITUTE) && !(use.has(F_BYPASS_SUB) || (use.has(F_SOUND) && m_gen >= 6)) &&
            !(m_gen >= 6 && ability(side) == A::infiltrator);
        //  In generation 1 it stops only poison, confusion and what lowers a stat.
        const bool past = m_gen == 1 && !move.effect.has_boosts && move.effect.status != Status::PSN && move.effect.status != Status::TOX &&
            move.effect.volatile_status != Volatile::CONFUSION;
        if (doll && !past && use.id != M::transform && !move.drags){
            fail();
            return;
        }
        const int hit = accuracy(side, use);
        if (hit >= 0 && (plain ? hit < 50 : m_random.below(100) >= hit)){
            fail();
            return;
        }
    }

    switch (use.id){
    //  -- For itself
    case M::rest:
        if (mon.hp >= whole || ability(side) == A::insomnia || ability(side) == A::vitalspirit || ability(side) == A::comatose || ability(side) == A::purifyingsalt ||
            (s->terrain == Terrain::ELECTRIC && grounded(*s, side)) || (s->terrain == Terrain::MISTY && grounded(*s, side)) || (mon.status == Status::SLP && m_gen != 2)
        ){
            fail();
            return;
        }
        mon.status = Status::SLP;
        mon.status_turns = m_gen == 1 ? (uint8_t)2 : (uint8_t)3;
        mon.rested = true;
        heal(side, whole);
        eat_check(side);
        return;
    case M::substitute:{
        const int cost = whole / 4;
        if (active.has(Volatile::SUBSTITUTE) || mon.hp <= cost || whole == 1){
            fail();
            return;
        }
        mon.hp = (uint16_t)(mon.hp - cost);
        active.set(Volatile::SUBSTITUTE);
        active.substitute = (uint16_t)(cost + (m_gen == 1 ? 1 : 0));
        active.bound = 0;
        eat_check(side);
        return;
    }
    case M::recover: case M::softboiled:
        if (m_gen == 1){
            if (mon.hp >= whole || (whole - mon.hp) % 256 == 255) fail();
            else heal(side, whole / 2);
            return;
        }
        break;
    case M::bellydrum:
        if (mon.hp * 2 <= whole || active.boosts[ATK] >= 6){
            if (m_gen == 2 && active.boosts[ATK] < 6) boost(side, ATK, 2, side);
            fail();
            return;
        }
        hurt(side, whole / 2, Cause::SELF);
        boost(side, ATK, 12, side);
        return;
    case M::filletaway:
        if (mon.hp * 2 <= whole){
            fail();
            return;
        }
        hurt(side, whole / 2, Cause::SELF);
        {
            const int8_t list[STATS] = {2, 0, 2, 0, 2, 0, 0};
            boost(side, list, side);
        }
        return;
    case M::clangoroussoul:
        if (mon.hp <= whole * 33 / 100){
            fail();
            return;
        }
        hurt(side, whole * 33 / 100, Cause::SELF);
        {
            const int8_t list[STATS] = {1, 1, 1, 1, 1, 0, 0};
            boost(side, list, side);
        }
        return;
    case M::curse:
        if (has_type(side, Type::GHOST)){
            if (victim.hp == 0 || target.has(Volatile::CURSE)){
                fail();
                return;
            }
            hurt(side, std::max(1, whole / 2), Cause::SELF);
            target.set(Volatile::CURSE);
        }else{
            const int8_t list[STATS] = {1, 1, 0, 0, -1, 0, 0};
            boost(side, list, side);
        }
        return;
    case M::growth:{
        const int more = sun && m_gen >= 5 ? 2 : 1;
        const int8_t list[STATS] = {(int8_t)(m_gen >= 5 ? more : 0), 0, (int8_t)more, 0, 0, 0, 0};
        boost(side, list, side);
        return;
    }
    case M::moonlight: case M::morningsun: case M::synthesis:{
        const Weather sky = weather();
        const int amount = sun ? whole * 2 / 3 : sky == Weather::NONE || sky == Weather::STRONG_WINDS ? whole / 2 : whole / 4;
        if (mon.hp >= whole) fail();
        heal(side, amount);
        return;
    }
    case M::shoreup:
        if (mon.hp >= whole) fail();
        heal(side, weather() == Weather::SAND ? whole * 2 / 3 : whole / 2);
        return;
    case M::wish:
        if (own.wish > 0){
            fail();
            return;
        }
        own.wish = 2;
        own.wish_hp = (uint16_t)(whole / 2);
        return;
    case M::aromatherapy: case M::healbell:
        for (Mon& one : own.team){
            one.status = Status::NONE;
            one.status_turns = 0;
            one.rested = false;
        }
        return;
    case M::junglehealing: case M::lunarblessing:
        cure(side);
        heal(side, whole / 4);
        return;
    case M::refresh:
        if (mon.status == Status::NONE || mon.status == Status::SLP || mon.status == Status::FRZ) fail();
        else cure(side);
        return;
    case M::takeheart:{
        cure(side);
        const int8_t list[STATS] = {0, 0, 1, 1, 0, 0, 0};
        boost(side, list, side);
        return;
    }
    case M::purify: cure(foe); heal(side, whole / 2); return;
    case M::healingwish: case M::lunardance:
        if (!has_living_bench(side)){
            fail();
            return;
        }
        mon.hp = 0;
        s->last_down = (int8_t)side;
        own.healing_wish = true;
        own.lunar_dance = use.id == M::lunardance;
        return;
    case M::revivalblessing:{
        Mon* best = nullptr;
        for (Mon& one : own.team){
            if (one.build != nullptr && one.hp == 0 && (best == nullptr || one.build->level * 2 + one.build->stats[SPE] > best->build->level * 2 + best->build->stats[SPE])) best = &one;
        }
        if (best == nullptr){
            fail();
            return;
        }
        best->hp = (uint16_t)std::max(1, best->build->max_hp / 2);
        best->status = Status::NONE;
        return;
    }
    case M::recycle:
        if (mon.item != I::NONE || mon.used_item == I::NONE) fail();
        else{
            mon.item = mon.used_item;
            mon.used_item = I::NONE;
            eat_check(side);
        }
        return;
    case M::conversion:
        if (active.moves[0] != M::NONE){
            active.types[0] = m_dex.move(active.moves[0]).type;
            active.types[1] = Type::NONE;
        }
        if (use.z){
            const int8_t list[STATS] = {1, 1, 1, 1, 1, 0, 0};
            boost(side, list, side);
        }
        return;
    case M::noretreat:
        if (active.has(Volatile::NO_RETREAT)){
            fail();
            return;
        }
        active.set(Volatile::NO_RETREAT);
        {
            const int8_t list[STATS] = {1, 1, 1, 1, 1, 0, 0};
            boost(side, list, side);
        }
        return;
    case M::destinybond:
        if (active.has(Volatile::DESTINY_BOND)){    //  Not twice in a row.
            active.clear(Volatile::DESTINY_BOND);
            fail();
        }else{
            active.set(Volatile::DESTINY_BOND);
        }
        return;
    case M::magiccoat: active.set(Volatile::MAGIC_COAT); return;
    case M::snatch: case M::imprison: active.set(use.id == M::imprison ? Volatile::IMPRISON : Volatile::OTHER); return;
    case M::sleeptalk:{
        if (mon.status != Status::SLP){
            fail();
            return;
        }
        M list[4];
        int count = 0;
        for (const M id : active.moves){
            if (id != M::NONE && id != M::sleeptalk && !m_dex.move(id).has(F_NO_SLEEPTALK) && !m_dex.move(id).has(F_CHARGE)) list[count++] = id;
        }
        if (count == 0) fail();
        else use_move(side, list[plain ? 0 : m_random.below(count)], false, true);
        return;
    }
    case M::batonpass: case M::teleport: case M::shedtail: case M::chillyreception:
        if (use.id == M::chillyreception) set_weather(Weather::SNOW, side, false);
        if (!has_living_bench(side) || (use.id == M::teleport && m_gen <= 7)){
            fail();
            return;
        }
        if (use.id == M::shedtail){
            if (mon.hp * 2 <= whole || active.has(Volatile::SUBSTITUTE)){
                fail();
                return;
            }
            hurt(side, (whole + 1) / 2, Cause::SELF);
            active.set(Volatile::SUBSTITUTE);
            active.substitute = (uint16_t)(whole / 4);
        }
        ask_pivot(side, move.pivot == Move::Pivot::NONE ? Move::Pivot::YES : move.pivot);
        return;
    case M::tidyup:
        clear_hazards(own);
        clear_hazards(there);
        active.clear(Volatile::SUBSTITUTE);
        target.clear(Volatile::SUBSTITUTE);
        active.substitute = target.substitute = 0;
        {
            const int8_t list[STATS] = {1, 0, 0, 0, 1, 0, 0};
            boost(side, list, side);
        }
        return;
    case M::autotomize: boost(side, SPE, 2, side); return;
    case M::splash: case M::celebrate: case M::holdhands: case M::happyhour: return;
    case M::copycat: case M::mirrormove: case M::mefirst: case M::metronome: case M::naturepower: case M::assist:{
        M other = M::NONE;
        if (use.id == M::naturepower) other = M::triattack;
        else if (use.id == M::mefirst){
            const uint8_t theirs = s->todo[foe];
            if (theirs < SWITCH_1 && !m_dex.move(target.moves[theirs & 3]).status()) other = target.moves[theirs & 3];
        }else if (use.id != M::metronome && use.id != M::assist) other = target.last_move;
        if (other == M::NONE || other == use.id || m_dex.move(other).has(F_FAIL_COPYCAT) || other == M::copycat || other == M::mirrormove || other == M::sleeptalk) fail();
        else use_move(side, other, false, true);
        return;
    }
    case M::perishsong:
        for (int c = 0; c < 2; c++){
            Active& any = s->sides[c].active;
            if (any.perish == 0 && ability(c) != A::soundproof) any.perish = 4;
        }
        return;
    case M::haze:
        for (Side& any : s->sides){
            for (int8_t& value : any.active.boosts) value = 0;
        }
        if (m_gen == 1){
            victim.status = Status::NONE;
            active.confusion = target.confusion = 0;
            for (const Volatile v : {Volatile::LEECH_SEED, Volatile::REFLECT, Volatile::LIGHT_SCREEN, Volatile::CONFUSION, Volatile::FOCUS_ENERGY, Volatile::MIST}){
                active.clear(v);
                target.clear(v);
            }
            if (mon.status == Status::TOX) mon.status = Status::PSN;
        }
        return;
    case M::trickroom: s->trick_room = s->trick_room > 0 ? (uint8_t)0 : (uint8_t)5; return;
    case M::gravity: if (s->gravity == 0) s->gravity = 5; else fail(); return;
    case M::magicroom: s->magic_room = s->magic_room > 0 ? (uint8_t)0 : (uint8_t)5; return;
    case M::wonderroom: s->wonder_room = s->wonder_room > 0 ? (uint8_t)0 : (uint8_t)5; return;
    case M::courtchange:
        for (size_t c = 0; c < SIDE_CONDITIONS; c++) std::swap(own.conditions[c], there.conditions[c]);
        return;
    case M::auroraveil:
        if (weather() != Weather::HAIL && weather() != Weather::SNOW) fail();
        else add_side_condition(own, SideCondition::AURORA_VEIL, item(side) == I::lightclay);
        return;

    //  -- Against the other
    case M::painsplit:{
        const int each = std::max(1, (mon.hp + victim.hp) / 2);
        mon.hp = (uint16_t)std::min(whole, each);
        victim.hp = (uint16_t)std::min(max_hp(foe), each);
        eat_check(foe);
        return;
    }
    case M::strengthsap:{
        const int amount = boosted(target.stats[ATK], target.boosts[ATK]);
        if (target.boosts[ATK] <= -6){
            fail();
            return;
        }
        boost(foe, ATK, -1, side);
        if (ability(foe) == A::liquidooze) hurt(side, amount, Cause::INDIRECT);
        else heal(side, amount);
        return;
    }
    case M::partingshot:{
        const int8_t list[STATS] = {-1, 0, -1, 0, 0, 0, 0};
        const bool did = boost(foe, list, side);
        if (did && has_living_bench(side)) ask_pivot(side, Move::Pivot::YES);
        else if (!did) fail();
        return;
    }
    case M::memento:{
        const int8_t list[STATS] = {-2, 0, -2, 0, 0, 0, 0};
        boost(foe, list, side);
        mon.hp = 0;
        s->last_down = (int8_t)side;
        return;
    }
    case M::defog:
        if (!target.has(Volatile::SUBSTITUTE)) boost(foe, EVA, -1, side);
        clear_hazards(there);
        for (const SideCondition c : {SideCondition::REFLECT, SideCondition::LIGHT_SCREEN, SideCondition::AURORA_VEIL, SideCondition::SAFEGUARD, SideCondition::MIST}) on_side(there, c) = 0;
        if (m_gen >= 6) clear_hazards(own);
        if (m_gen >= 8) s->terrain = Terrain::NONE;
        return;
    case M::roar: case M::whirlwind:
        //  In generation 2 only as the last one of the turn.
        if (m_gen == 1 || !has_living_bench(foe) || (m_gen == 2 && s->todo[foe] != PASS)) fail();
        else drag(foe);
        return;
    case M::trick: case M::switcheroo:{
        const bool stuck = ability(foe) == A::stickyhold || (mon.item != I::NONE && !removable(side)) || (victim.item != I::NONE && !removable(foe));
        if (stuck || (mon.item == I::NONE && victim.item == I::NONE)){
            fail();
            return;
        }
        std::swap(mon.item, victim.item);
        active.choice = target.choice = M::NONE;
        eat_check(side);
        eat_check(foe);
        return;
    }
    case M::corrosivegas: if (removable(foe)) lose_item(foe, false); else fail(); return;
    case M::transform: transform(side); return;
    case M::reflecttype:
        active.types[0] = target.types[0];
        active.types[1] = target.types[1];
        return;
    case M::soak:
        if (victim.terastallized) fail();
        else{
            target.types[0] = Type::WATER;
            target.types[1] = target.extra_type = Type::NONE;
        }
        return;
    case M::skillswap:{
        const A one = active.ability, two = target.ability;
        if (m_dex.ability(one).cannot_suppress || m_dex.ability(two).cannot_suppress){
            fail();
            return;
        }
        active.ability = two;
        target.ability = one;
        return;
    }
    case M::heartswap:
        for (size_t c = 0; c < STATS; c++) std::swap(active.boosts[c], target.boosts[c]);
        return;
    case M::psychup:
        for (size_t c = 0; c < STATS; c++) active.boosts[c] = target.boosts[c];
        return;
    case M::topsyturvy:
        for (int8_t& value : target.boosts) value = (int8_t)-value;
        return;
    case M::psychoshift:
        if (mon.status == Status::NONE || !give_status(foe, mon.status, side)) fail();
        else cure(side);
        return;
    case M::block: case M::meanlook: case M::spiderweb:
        if (m_gen >= 6 && has_type(foe, Type::GHOST)) fail();
        else target.set(Volatile::TRAPPED);
        return;
    case M::spite:
        for (int slot = 0; slot < 4; slot++){
            if (target.moves[slot] == target.last_move && target.last_move != M::NONE){
                uint8_t& pp = *pp_of(foe, slot);
                pp = pp > 4 ? (uint8_t)(pp - 4) : (uint8_t)0;
            }
        }
        return;
    case M::mimic: case M::disable: case M::encore: break;
    case M::toxicthread:
        give_status(foe, Status::PSN, side);
        boost(foe, SPE, -1, side);
        return;
    case M::venomdrench:
        if (victim.status == Status::PSN || victim.status == Status::TOX){
            const int8_t list[STATS] = {-1, 0, -1, 0, -1, 0, 0};
            boost(foe, list, side);
        }else fail();
        return;
    case M::swallow:
        heal(side, active.stockpile == 0 ? 0 : active.stockpile == 1 ? whole / 4 : active.stockpile == 2 ? whole / 2 : whole);
        active.stockpile = 0;
        return;
    case M::acupressure: boost(side, (Stat)m_random.below(5), 2, side); return;
    case M::gastroacid: target.set(Volatile::GASTRO_ACID); return;
    case M::worryseed: replace_ability(foe, A::insomnia); return;
    case M::simplebeam: replace_ability(foe, A::simple); return;
    case M::entrainment: replace_ability(foe, active.ability); return;
    case M::darkvoid: if (m_gen >= 7 && m_dex.species(active.species).id != "darkrai"){ fail(); return; } break;
    default: break;
    }

    //  -- What the data says
    const int to = move.target == Target::FOE || move.target == Target::FOE_SIDE ? foe : side;
    if (move.heal[0] > 0){
        const int patient = move.target == Target::FOE ? foe : side;
        if (s->sides[patient].mon().hp >= max_hp(patient)){
            fail();
            return;
        }else{
            heal(patient, m_gen >= 5 ? (max_hp(patient) * move.heal[0] + move.heal[1] - 1) / move.heal[1] : base_hp(patient) * move.heal[0] / move.heal[1]);
        }
    }
    if (move.effect.any){
        const Effect& effect = move.effect;
        bool did = false;
        if (effect.has_boosts && boost(to, effect.boosts, side)){
            did = true;
            if (m_gen == 1){
                //  What a status does to the foe's stats is done once more.
                target.slowed = (uint8_t)std::min(target.slowed + (victim.status == Status::PAR ? 1 : 0), 8);
                target.weakened = (uint8_t)std::min(target.weakened + (victim.status == Status::BRN ? 1 : 0), 8);
            }
        }
        if (effect.status != Status::NONE) did = give_status(to, effect.status, side) || did;
        if (effect.volatile_status != Volatile::NONE) did = give_volatile(to, effect.volatile_status, side, false) || did;
        if (effect.side != SideCondition::NONE){
            Side& where = move.target == Target::FOE_SIDE ? there : own;
            const uint8_t before = on_side(where, effect.side);
            add_side_condition(where, effect.side, item(side) == I::lightclay, m_gen);
            did = did || on_side(where, effect.side) != before;
        }
        if (effect.weather != Weather::NONE){
            did = did || s->weather != effect.weather;
            set_weather(effect.weather == Weather::HAIL && m_gen >= 9 ? Weather::SNOW : effect.weather, side, false);
        }
        if (effect.terrain != Terrain::NONE){
            did = did || s->terrain != effect.terrain;
            set_terrain(effect.terrain, side);
        }
        if (!did) fail();
    }
    if (move.self.any){
        apply(side, side, move.self, false);
    }
    if (move.pivot != Move::Pivot::NONE && has_living_bench(side) && m_pivot < 0){
        ask_pivot(side, move.pivot);
    }
}



}
}
}
