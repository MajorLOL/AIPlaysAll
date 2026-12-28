/*  AIPlaysAll Pokemon Showdown: a battle in the head, the turns
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The damage is in Showdown_Damage.cpp, what the moves do in Showdown_Moves.cpp.
 *
 */

#include <algorithm>
#include "Showdown_Battle.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Showdown{


namespace{

constexpr uint8_t FOREVER = 255;

bool is_switch(uint8_t choice){
    return choice >= SWITCH_1 && choice < PASS;
}
bool is_move(uint8_t choice){
    return choice < SWITCH_1 || choice == FORCED;
}
void count_down(uint8_t& turns){
    if (turns > 0 && turns != FOREVER){
        turns--;
    }
}

}


Build* Builds::add(uint16_t species, const KnownSet& set, uint8_t gender, const uint16_t* stats){
    const Species& data = m_dex.species(species);
    Build build;
    build.species = species;
    build.level = set.level;
    build.gender = data.gender == 'N' ? (uint8_t)'N' : gender;
    build.ability = set.ability;
    build.item = set.item;
    build.types[0] = data.types[0];
    build.types[1] = data.types[1];
    build.tera = set.tera;
    build.gigantamax = set.gigantamax;
    const std::string& name = m_dex.species(data.base).id;
    build.no_dynamax = name == "zacian" || name == "zamazenta" || name == "eternatus";
    uint16_t made[6];
    m_dex.stats(species, set.level, set.evs, set.ivs, set.nature, made);
    if (stats != nullptr){
        for (int c = 0; c < 6; c++){
            if (stats[c] != 0){
                made[c] = stats[c];
            }
        }
    }
    build.max_hp = made[0];
    for (int c = 0; c < 5; c++){
        build.stats[c] = made[c + 1];
    }
    for (size_t c = 0; c < 4 && c < set.moves.size(); c++){
        build.moves[c] = set.moves[c];
        build.pp[c] = m_dex.move(set.moves[c]).pp;
    }
    m_all.push_back(build);
    return &m_all.back();
}

const Build* Builds::make(uint16_t species, const KnownSet& set, uint8_t gender, const uint16_t* stats){
    Build* build = add(species, set, gender, stats);
    const Species& data = m_dex.species(species);
    const std::string& name = data.id;

    //  The same Pokemon in another forme: its stats differ by what the base stats do.
    const auto forme = [&](uint16_t other) -> Build*{
        if (other == 0){
            return nullptr;
        }
        const Species& next = m_dex.species(other);
        //  What is known of its stats may not be what the set gives: only the difference counts.
        uint16_t now[6], then[6], known[6];
        m_dex.stats(species, set.level, set.evs, set.ivs, set.nature, now);
        m_dex.stats(other, set.level, set.evs, set.ivs, set.nature, then);
        known[0] = data.hp == 1 ? (uint16_t)1 : (uint16_t)std::max(1, build->max_hp + then[0] - now[0]);
        for (int c = 0; c < 5; c++){
            known[c + 1] = (uint16_t)std::max(1, build->stats[c] + then[c + 1] - now[c + 1]);
        }
        KnownSet same = set;
        if (next.abilities.size() == 1 || next.mega){
            same.ability = next.abilities.empty() ? set.ability : next.abilities[0];
        }
        return add(other, same, gender, known);
    };

    const Item& item = m_dex.item(set.item);
    for (const auto& mega : item.mega){
        if (mega.first == species || mega.first == data.base){
            build->mega = forme(mega.second);
        }
    }
    if (name == "rayquaza" && !item.z_crystal && (m_dex.gen() == 6 || m_dex.gen() == 7)){
        for (const M move : set.moves){
            if (move == M::dragonascent){
                build->mega = forme(m_dex.find_species("rayquazamega"));
            }
        }
    }
    if ((name == "necrozmaduskmane" || name == "necrozmadawnwings") && set.item == I::ultranecroziumz){
        build->mega = forme(m_dex.find_species("necrozmaultra"));
    }

    struct Change{
        const char* from;
        const char* to;
    };
    static const Change CHANGES[] = {
        {"aegislash", "aegislashblade"}, {"palafin", "palafinhero"}, {"eiscue", "eiscuenoice"}, {"meloetta", "meloettapirouette"},
        {"ogerpon", "ogerpontealtera"}, {"ogerponwellspring", "ogerponwellspringtera"}, {"ogerponhearthflame", "ogerponhearthflametera"},
        {"ogerponcornerstone", "ogerponcornerstonetera"}, {"terapagos", "terapagosterastal"}, {"terapagosterastal", "terapagosstellar"},
        {"greninjabond", "greninjaash"}, {"darmanitan", "darmanitanzen"}, {"darmanitangalar", "darmanitangalarzen"}, {"wishiwashi", "wishiwashischool"},
        {"minior", "miniormeteor"}, {"zygarde", "zygardecomplete"}, {"zygarde10", "zygardecomplete"}, {"kyogre", "kyogreprimal"}, {"groudon", "groudonprimal"},
    };
    const bool minior = m_dex.species(data.base).id == "minior" && name != "miniormeteor";    //  In all its colors.
    for (const Change& change : CHANGES){
        if (name != change.from && !(minior && change.from == std::string("minior"))){
            continue;
        }
        const uint16_t to = m_dex.find_species(change.to);
        const bool needs_orb = name == "kyogre" || name == "groudon";
        if (to == 0 || (needs_orb && m_dex.species(to).needs_item != set.item)){
            continue;
        }
        Build* other = forme(to);
        build->other = other;
        if (name == "eiscue"){
            other->other = build;
        }
        if (name == "terapagos"){
            //  And from there to the last one.
            const uint16_t last = m_dex.find_species("terapagosstellar");
            if (last != 0){
                other->other = forme(last);
            }
        }
    }
    return build;
}


int Battle::living(int side) const{
    int count = 0;
    for (const Mon& mon : s->sides[side].team){
        count += mon.build != nullptr && mon.hp > 0 ? 1 : 0;
    }
    return count;
}
bool Battle::has_living_bench(int side) const{
    const Side& own = s->sides[side];
    for (int slot = 0; slot < 6; slot++){
        if (slot != own.active.slot && own.team[slot].build != nullptr && own.team[slot].hp > 0){
            return true;
        }
    }
    return false;
}

uint8_t* Battle::pp_of(int side, int slot){
    Side& own = s->sides[side];
    return own.active.has(Volatile::TRANSFORMED) ? &own.active.copied_pp[slot] : &own.mon().pp[slot];
}

bool Battle::removable(int side) const{
    const Mon& mon = s->sides[side].mon();
    if (mon.item == I::NONE){
        return false;
    }
    const Item& item = m_dex.item(mon.item);
    if (item.z_crystal || !item.mega.empty()){
        return false;
    }
    //  A plate of Arceus, the Rusted Sword, a mask, an Orb of its own.
    const Species& species = m_dex.species(mon.build->species);
    if (species.needs_item == mon.item || (item.type != Type::NONE && (m_dex.species(species.base).id == "arceus" || m_dex.species(species.base).id == "silvally"))){
        return false;
    }
    switch (mon.item){
    case I::boosterenergy: case I::rustedsword: case I::rustedshield: case I::griseouscore: case I::adamantcrystal: case I::lustrousglobe:
    case I::wellspringmask: case I::hearthflamemask: case I::cornerstonemask: case I::blueorb: case I::redorb:
        return false;
    default:
        return true;
    }
}


//  ---- What can be chosen ----

bool Battle::can_switch(State& state, int side){
    s = &state;
    const Active& active = state.sides[side].active;
    if (!has_living_bench(side)){
        return false;
    }
    if (item(side) == I::shedshell || (m_gen >= 6 && has_type(side, Type::GHOST))){
        return true;
    }
    if (active.bound > 0 && m_gen >= 2){
        return false;
    }
    if (active.has(Volatile::TRAPPED) || active.has(Volatile::INGRAIN) || active.has(Volatile::NO_RETREAT) || active.has(Volatile::OCTOLOCK)){
        return false;
    }
    if (state.sides[1 - side].mon().hp == 0){
        return true;
    }
    switch (ability(1 - side)){
    case A::shadowtag: return m_gen >= 4 && ability(side) == A::shadowtag;
    case A::arenatrap: return !grounded(state, side);
    case A::magnetpull: return !has_type(side, Type::STEEL);
    default: return true;
    }
}

bool Battle::usable(int side, int slot, bool special){
    const Side& own = s->sides[side];
    const Active& active = own.active;
    const M id = active.moves[slot];
    if (id == M::NONE || *pp_of(side, slot) == 0){
        return false;
    }
    const Move& move = m_dex.move(id);
    if (active.disable > 0 && active.disabled == id) return false;
    if (active.dynamax > 0) return !(active.taunt > 0 && move.status());
    if (active.encore > 0 && active.encored != id) return false;
    if (special) return true;
    if (active.taunt > 0 && move.status()) return false;
    if (active.choice != M::NONE && active.choice != id && std::count(active.moves, active.moves + 4, active.choice) > 0){
        if (m_dex.item(item(side)).choice || ability(side) == A::gorillatactics) return false;
    }
    if (item(side) == I::assaultvest && move.status() && id != M::mefirst) return false;
    if (active.has(Volatile::TORMENT) && active.last_move == id) return false;
    if (active.throat_chop > 0 && move.has(F_SOUND)) return false;
    if (active.heal_block > 0 && move.has(F_HEAL)) return false;
    if (s->gravity > 0 && move.has(F_GRAVITY)) return false;
    if ((id == M::gigatonhammer || id == M::bloodmoon) && active.last_move == id) return false;
    if (m_dex.champions() && (id == M::fakeout || id == M::firstimpression) && active.acts > 0) return false;
    if (s->sides[1 - side].active.has(Volatile::IMPRISON)){
        for (const M theirs : s->sides[1 - side].active.moves){
            if (theirs == id) return false;
        }
    }
    return true;
}

size_t Battle::choices(const State& state, int side, uint8_t out[MAX_CHOICES]){
    //  (Reading only: nothing below changes it.)
    State& now = const_cast<State&>(state);
    s = &now;
    size_t count = 0;
    const Side& own = state.sides[side];
    if (state.phase == Phase::END || (state.choosers >> side & 1) == 0){
        out[count++] = PASS;
        return count;
    }
    const auto add_switches = [&]{
        for (int slot = 0; slot < 6; slot++){
            if (slot != own.active.slot && own.team[slot].build != nullptr && own.team[slot].hp > 0){
                out[count++] = (uint8_t)(SWITCH_1 + slot);
            }
        }
    };
    if (state.phase != Phase::CHOOSE){
        add_switches();
        if (count == 0){
            out[count++] = PASS;
        }
        return count;
    }
    const Active& active = own.active;
    if (active.has(Volatile::MUST_RECHARGE) || (active.locked != M::NONE && active.dynamax == 0)){
        out[count++] = FORCED;
        return count;
    }
    const Mon& mon = own.mon();
    for (int slot = 0; slot < 4; slot++){
        if (usable(side, slot, false)){
            out[count++] = (uint8_t)slot;
        }
    }
    if (count == 0){
        out[count++] = FORCED;
    }
    const bool can_mega = !own.mega_used && mon.build->mega != nullptr && !active.has(Volatile::TRANSFORMED);
    const bool can_tera = m_gen == 9 && !own.tera_used && mon.build->tera != Type::NONE && !can_mega;
    const bool can_dynamax = m_gen == 8 && !own.dynamax_used && active.dynamax == 0 && !mon.build->no_dynamax;
    const Item& held = m_dex.item(mon.item);
    const bool can_z = m_gen == 7 && !own.z_used && held.z_crystal;
    if (can_mega || can_tera || can_dynamax || can_z){
        for (int slot = 0; slot < 4; slot++){
            if (!usable(side, slot, can_dynamax || can_z)){
                continue;
            }
            const M id = active.moves[slot];
            if (can_z && !can_mega){
                if (held.z_from != M::NONE ? held.z_from != id : held.type != m_dex.move(id).type){
                    continue;
                }
            }
            out[count++] = (uint8_t)(SPECIAL_1 + slot);
        }
    }
    if (can_switch(now, side)){
        add_switches();
    }
    return count;
}


//  ---- The order ----

int Battle::priority(int side, uint8_t choice){
    const Active& active = s->sides[side].active;
    if (choice == FORCED){
        return active.locked != M::NONE ? m_dex.move(active.locked).priority : 0;
    }
    const M id = active.moves[choice & 3];
    const Move& move = m_dex.move(id);
    const bool special = choice >= SPECIAL_1;
    if (active.dynamax > 0 || (special && m_gen == 8)){
        return move.status() ? 4 : 0;
    }
    if (special && m_gen == 7 && !move.status() && s->sides[side].mon().build->mega == nullptr){
        return 0;
    }
    int value = move.priority;
    switch (ability(side)){
    case A::prankster: if (move.status()) value++; break;
    case A::galewings:
        if (move.type == Type::FLYING && (m_gen <= 6 || s->sides[side].mon().hp == max_hp(side))) value++;
        break;
    case A::triage: if (move.has(F_HEAL)) value += 3; break;
    default: break;
    }
    if (id == M::grassyglide && s->terrain == Terrain::GRASSY && grounded(*s, side)) value++;
    return value;
}

//  "own" is the choice of "side", "other" of its foe. Both are moves.
bool Battle::moves_first(int side, uint8_t own, uint8_t other){
    const int foe = 1 - side;
    const int first = priority(side, own), second = priority(foe, other);
    if (first != second){
        return first > second;
    }
    //  Within the same priority: 1 sooner, -1 later.
    const auto part = [&](int who, uint8_t choice){
        const Mon& mon = s->sides[who].mon();
        const I held = item(who);
        if (held == I::custapberry && mon.hp * 4 <= max_hp(who)) return 1;
        if (held == I::quickclaw && m_gen >= 2 && !plain && m_random.chance(1, 5)) return 1;
        if (held == I::laggingtail || held == I::fullincense) return -1;
        const A name = ability(who);
        if (name == A::stall) return -1;
        if (name == A::quickdraw && !plain && m_random.chance(3, 10)) return 1;
        if (name == A::myceliummight && choice < SWITCH_1 && m_dex.move(s->sides[who].active.moves[choice & 3]).status()) return -1;
        return 0;
    };
    const int one = part(side, own), two = part(foe, other);
    if (one != two){
        return one > two;
    }
    const int fast = speed(*s, side), slow = speed(*s, foe);
    if (fast != slow){
        return fast > slow;
    }
    return plain ? side == 0 : m_random.chance(1, 2);
}

bool Battle::moves_first(State& state, int side){
    s = &state;
    return speed(state, side) > speed(state, 1 - side);
}


//  ---- The turn ----

void Battle::play(State& state, uint8_t first, uint8_t second){
    s = &state;
    m_pivot = -1;
    const uint8_t chosen[2] = {first, second};
    switch (state.phase){
    case Phase::CHOOSE:
        state.todo[0] = first;
        state.todo[1] = second;
        state.started = state.late = false;
        run();
        return;
    case Phase::PIVOT:{
        const int side = state.choosers == 1 ? 0 : 1;
        state.phase = Phase::CHOOSE;
        state.choosers = 3;
        if (is_switch(chosen[side])){
            const bool pass_on = state.pivot == Move::Pivot::BATON_PASS;
            const bool shed_tail = state.pivot == Move::Pivot::SHED_TAIL;
            switch_out(side);
            switch_in(side, chosen[side] - SWITCH_1, pass_on, shed_tail);
            if (m_gen == 2 && state.sides[side].mon().hp > 0){
                hurt_by_status(side);
            }
        }
        if (settle() || wait_for_pivot()){
            return;
        }
        run();
        return;
    }
    case Phase::REPLACE:{
        const uint8_t who = state.choosers;
        state.phase = Phase::CHOOSE;
        for (int side = 0; side < 2; side++){
            if ((who >> side & 1) != 0 && is_switch(chosen[side])){
                put(side, chosen[side] - SWITCH_1);
            }
        }
        const int begin = who == 3 && speed(state, 1) > speed(state, 0) ? 1 : 0;
        for (int c = 0; c < 2; c++){
            const int side = begin ^ c;
            if ((who >> side & 1) != 0 && is_switch(chosen[side])){
                arrive(side);
            }
        }
        if (settle() || wait_for_pivot()){
            return;
        }
        //  Up to generation 3 the new one is there before the turn is over.
        run();
        return;
    }
    case Phase::END:
        return;
    }
}

//  Somebody goes out in the middle of the turn: True when there is something to choose.
bool Battle::wait_for_pivot(){
    if (m_pivot < 0){
        return false;
    }
    const int side = m_pivot;
    m_pivot = -1;
    if (s->sides[side].mon().hp == 0 || !has_living_bench(side)){
        return false;
    }
    s->phase = Phase::PIVOT;
    s->choosers = (uint8_t)(1 << side);
    return true;
}

void Battle::run(){
    while (!s->late){
        int next;
        if (!s->started){
            const bool one = is_switch(s->todo[0]), two = is_switch(s->todo[1]);
            if (!one && !two){
                s->started = true;
                const int begin = speed(*s, 1) > speed(*s, 0) ? 1 : 0;
                gimmicks(begin);
                gimmicks(1 - begin);
                continue;
            }
            next = one && two ? (speed(*s, 1) > speed(*s, 0) ? 1 : 0) : one ? 0 : 1;
        }else{
            const bool one = is_move(s->todo[0]), two = is_move(s->todo[1]);
            if (!one && !two){
                break;
            }
            next = one && two ? (moves_first(0, s->todo[0], s->todo[1]) ? 0 : 1) : one ? 0 : 1;
        }
        const uint8_t choice = s->todo[next];
        s->todo[next] = PASS;
        if (is_move(choice)){
            for (int side = 0; side < 2; side++){
                if ((side == next || is_move(s->todo[side])) && item(side) == I::custapberry && s->sides[side].mon().hp * 4 <= max_hp(side)){
                    lose_item(side, true);
                }
            }
        }
        if (is_switch(choice)){
            //  Pursuit hits who goes out.
            const int foe = 1 - next;
            const uint8_t theirs = s->todo[foe];
            if (theirs < SWITCH_1 && s->sides[foe].active.moves[theirs & 3] == M::pursuit && s->sides[foe].mon().hp > 0 && s->sides[next].mon().hp > 0){
                s->todo[foe] = PASS;
                if (before_move(foe, M::pursuit)){
                    uint8_t& pp = *pp_of(foe, theirs & 3);
                    pp = pp > 0 ? (uint8_t)(pp - 1) : (uint8_t)0;
                    use_move(foe, M::pursuit, false, false, true);
                }
                s->sides[foe].active.moved = true;
                if (settle()){
                    return;
                }
            }
            if (s->sides[next].mon().hp > 0){
                switch_out(next);
                switch_in(next, choice - SWITCH_1);
                if (m_gen == 2 && s->sides[next].mon().hp > 0){
                    hurt_by_status(next);
                }
            }
        }else{
            m_pivot = -1;
            do_move(next, choice);
            if (m_gen <= 2 && s->sides[next].mon().hp > 0 && s->sides[1 - next].mon().hp > 0){
                hurt_by_status(next);
            }
        }
        if (settle()){
            return;
        }
        if (m_gen <= 3 && (s->sides[0].mon().hp == 0 || s->sides[1].mon().hp == 0)){
            //  The moves that are left are off, and the next Pokemon comes in at once.
            //  In generation 1 the turn is over as well.
            for (uint8_t& left : s->todo){
                if (m_gen != 2 || is_move(left)) left = PASS;
            }
            s->late = m_gen == 1;
            if (!is_switch(s->todo[0]) && !is_switch(s->todo[1])){
                end_turn();
                return;
            }
        }
        if (wait_for_pivot()){
            return;
        }
    }
    if (!s->late){
        s->late = true;
        residual();
        if (settle() || wait_for_pivot()){
            return;
        }
    }
    end_turn();
}

bool Battle::settle(){
    for (int side = 0; side < 2; side++){
        if (s->sides[side].mon().hp == 0){
            strong_weather();
            s->todo[side] = PASS;
            s->sides[side].fainted_now = true;
            if (s->sides[side].active.dynamax > 0){
                s->sides[side].active.dynamax = 0;
            }
        }
    }
    if (s->sides[0].mon().hp > 0 && s->sides[1].mon().hp > 0){
        return false;
    }
    const bool one = living(0) > 0, two = living(1) > 0;
    if (one && two){
        return false;
    }
    s->winner = one ? (int8_t)0 : two ? (int8_t)1 : m_gen > 4 && s->last_down >= 0 ? s->last_down : (int8_t)2;
    s->phase = Phase::END;
    s->choosers = 0;
    return true;
}

void Battle::end_turn(){
    uint8_t gone = 0;
    for (int side = 0; side < 2; side++){
        if (s->sides[side].mon().hp == 0){
            gone |= (uint8_t)(1 << side);
        }
    }
    s->todo[0] = s->todo[1] = PASS;
    s->started = false;
    if (gone != 0){
        s->phase = Phase::REPLACE;
        s->choosers = gone;
        return;
    }
    for (Side& side : s->sides){
        Active& active = side.active;
        active.hurt = active.moved = active.dropped = active.raised = active.fresh = false;
        active.hurt_physical = active.hurt_special = 0;
        side.fainted_last_turn = side.fainted_now;
        side.fainted_now = false;
    }
    s->late = false;
    s->turn++;
    s->phase = Phase::CHOOSE;
    s->choosers = 3;
}

void Battle::gimmicks(int side){
    const uint8_t choice = s->todo[side];
    if (choice < SPECIAL_1 || choice >= SWITCH_1){
        return;
    }
    Side& own = s->sides[side];
    Mon& mon = own.mon();
    if (mon.hp == 0){
        return;
    }
    if (!own.mega_used && mon.build->mega != nullptr){
        own.mega_used = true;
        s->todo[side] = (uint8_t)(choice - SPECIAL_1);
        change_forme(side, mon.build->mega, true);
        abilities_in(side);
    }else if (m_gen == 9){
        own.tera_used = true;
        mon.terastallized = true;
        s->todo[side] = (uint8_t)(choice - SPECIAL_1);
        own.active.extra_type = Type::NONE;
        const std::string& name = m_dex.species(m_dex.species(mon.build->species).base).id;
        if (name == "ogerpon" || name == "terapagos"){
            if (mon.build->other != nullptr){
                const int more = mon.build->other->max_hp - mon.build->max_hp;
                change_forme(side, mon.build->other, true);
                mon.hp = (uint16_t)std::clamp((int)mon.hp + more, 1, (int)mon.build->max_hp);
                abilities_in(side);
            }
        }
    }else if (m_gen == 8){
        own.dynamax_used = true;
        own.active.dynamax = 3;
        own.active.choice = M::NONE;
        if (mon.build->max_hp > 1){
            mon.hp = (uint16_t)(mon.hp * 2);
        }
        own.active.locked = M::NONE;
        own.active.clear(Volatile::LOCKED_MOVE);
    }else if (m_gen == 7){
        own.z_used = true;
    }
}


void Battle::hurt_by_status(int side){
    Side& own = s->sides[side];
    Mon& mon = own.mon();
    const int whole = base_hp(side);
    const A name = ability(side);
    if (mon.status == Status::PSN || mon.status == Status::TOX){
        if (mon.status == Status::TOX && mon.status_turns < 15){
            mon.status_turns++;
        }
        if (name == A::poisonheal){
            heal(side, std::max(1, whole / 8));
        }else if (mon.status == Status::PSN){
            hurt(side, std::max(1, whole / (m_gen == 1 ? 16 : 8)), Cause::INDIRECT);
        }else{
            hurt(side, std::max(1, whole / 16) * mon.status_turns, Cause::INDIRECT);
        }
    }else if (mon.status == Status::BRN){
        const int part = m_gen >= 7 || m_gen == 1 ? 16 : 8;
        hurt(side, std::max(1, whole / part / (name == A::heatproof ? 2 : 1)), Cause::INDIRECT);
    }
    if (own.active.has(Volatile::LEECH_SEED) && m_gen <= 2 && mon.hp > 0){
        const int taken = hurt(side, std::max(1, whole / (m_gen == 1 ? 16 : 8)), Cause::INDIRECT);
        heal(1 - side, taken);
    }
}


void Battle::residual(){
    //  The weather
    if (s->weather != Weather::NONE){
        if (s->weather_turns != FOREVER && s->weather_turns > 0 && --s->weather_turns == 0){
            s->weather = Weather::NONE;
            boosted_by_field(0);
            boosted_by_field(1);
        }
        const Weather sky = weather();
        for (int side = 0; side < 2 && sky != Weather::NONE; side++){
            if (s->sides[side].mon().hp == 0){
                continue;
            }
            const A name = ability(side);
            const int whole = base_hp(side);
            const bool covered = (name == A::overcoat) || item(side) == I::safetygoggles;
            if (sky == Weather::SAND){
                const bool safe = has_type(side, Type::ROCK) || has_type(side, Type::GROUND) || has_type(side, Type::STEEL) ||
                    name == A::sandveil || name == A::sandrush || name == A::sandforce;
                if (!safe && !covered){
                    hurt(side, std::max(1, whole / (m_gen == 2 ? 8 : 16)), Cause::INDIRECT);
                }
            }else if (sky == Weather::HAIL || sky == Weather::SNOW){
                if (name == A::icebody){
                    heal(side, std::max(1, whole / 16));
                }else if (sky == Weather::HAIL && !has_type(side, Type::ICE) && name != A::snowcloak && name != A::slushrush && !covered){
                    hurt(side, std::max(1, whole / 16), Cause::INDIRECT);
                }
            }else if (sky == Weather::RAIN || sky == Weather::HEAVY_RAIN){
                if (name == A::raindish) heal(side, std::max(1, whole / 16));
                if (name == A::dryskin) heal(side, std::max(1, whole / 8));
                if (name == A::hydration && s->sides[side].mon().status != Status::NONE) cure(side);
            }else if (sky == Weather::SUN || sky == Weather::HARSH_SUN){
                if (name == A::solarpower || name == A::dryskin) hurt(side, std::max(1, whole / 8), Cause::INDIRECT);
            }
        }
    }

    const int begin = speed(*s, 1) > speed(*s, 0) ? 1 : 0;
    const int order[2] = {begin, 1 - begin};

    for (const int side : order){
        Side& own = s->sides[side];
        if (own.future > 0 && --own.future == 0){
            //  From somebody who may be gone by now.
            Side& sender = s->sides[1 - side];
            const Mon& from = sender.team[own.future_from];
            if (own.mon().hp > 0 && from.build != nullptr){
                const Active kept = sender.active;
                Active alone;
                alone.slot = own.future_from;
                for (int c = 0; c < 5; c++){
                    alone.stats[c] = from.build->stats[c];
                }
                alone.species = from.build->species;
                alone.types[0] = from.build->types[0];
                alone.types[1] = from.build->types[1];
                if (own.future_from == kept.slot){
                    alone = kept;
                }
                sender.active = alone;
                const Use use = prepare(1 - side, own.future_move, false);
                const int types = effectiveness(*s, 1 - side, use);
                int amount = 0;
                if (types > 0 || m_gen <= 4){
                    Damage hit = calculate(1 - side, use, false);
                    if (m_gen <= 4){
                        hit.types = 8;
                    }
                    amount = roll(hit, own.mon().hp);
                }
                sender.active = kept;
                hurt(side, amount, Cause::INDIRECT);
            }
        }
        if (own.wish > 0 && --own.wish == 0 && own.mon().hp > 0){
            heal(side, own.wish_hp);
        }
    }

    for (const int side : order){
        Side& own = s->sides[side];
        if (own.mon().hp == 0){
            continue;
        }
        const int whole = base_hp(side);
        if (s->terrain == Terrain::GRASSY && grounded(*s, side)){
            heal(side, std::max(1, whole / 16));
        }
        const A name = ability(side);
        if (name == A::shedskin && m_random.chance(3, 10)){
            cure(side);
        }
        const I held = item(side);
        if (held == I::leftovers || (held == I::blacksludge && has_type(side, Type::POISON))){
            heal(side, std::max(1, whole / 16));
        }else if (held == I::blacksludge){
            hurt(side, std::max(1, whole / 8), Cause::INDIRECT);
        }
        if (m_gen <= 3){
            m_meal = true;
            eat_check(side);
            m_meal = false;
        }
        if (own.active.has(Volatile::AQUA_RING)) heal(side, std::max(1, whole / 16));
        if (own.active.has(Volatile::INGRAIN)) heal(side, std::max(1, whole / 16));
    }
    if (m_gen >= 3){
        for (const int side : order){
            Side& own = s->sides[side];
            if (own.mon().hp == 0 || !own.active.has(Volatile::LEECH_SEED) || s->sides[1 - side].mon().hp == 0){
                continue;
            }
            const int taken = hurt(side, std::max(1, base_hp(side) / 8), Cause::INDIRECT);
            if (ability(side) == A::liquidooze){
                hurt(1 - side, taken, Cause::INDIRECT);
            }else{
                heal(1 - side, item(1 - side) == I::bigroot ? taken * 13 / 10 : taken);
            }
        }
        for (const int side : order){
            if (s->sides[side].mon().hp > 0){
                hurt_by_status(side);
            }
        }
    }
    for (const int side : order){
        Side& own = s->sides[side];
        Active& active = own.active;
        Mon& mon = own.mon();
        if (mon.hp == 0){
            continue;
        }
        const int whole = base_hp(side);
        if (active.has(Volatile::NIGHTMARE)){
            if (mon.status == Status::SLP) hurt(side, std::max(1, whole / 4), Cause::INDIRECT);
            else active.clear(Volatile::NIGHTMARE);
        }
        if (active.has(Volatile::CURSE)) hurt(side, std::max(1, whole / 4), Cause::INDIRECT);
        if (active.bound > 0 && m_gen >= 2){
            if (--active.bound > 0 && s->sides[1 - side].mon().hp > 0){
                hurt(side, std::max(1, whole / (m_gen >= 6 ? 8 : 16)), Cause::INDIRECT);
            }else{
                active.bound = 0;
            }
        }
        if (active.has(Volatile::SALT_CURE)){
            const bool more = has_type(side, Type::WATER) || has_type(side, Type::STEEL);
            hurt(side, std::max(1, whole / (more ? 4 : 8)), Cause::INDIRECT);
        }
        if (active.syrup > 0){
            active.syrup--;
            boost(side, SPE, -1, 1 - side);
        }
        if (active.has(Volatile::OCTOLOCK)){
            boost(side, DEF, -1, 1 - side);
            boost(side, SPD, -1, 1 - side);
        }
        if (ability(1 - side) == A::baddreams && mon.status == Status::SLP) hurt(side, std::max(1, whole / 8), Cause::INDIRECT);
        if (mon.hp == 0){
            continue;
        }

        count_down(active.taunt);
        count_down(active.throat_chop);
        count_down(active.heal_block);
        count_down(active.magnet_rise);
        if (!active.fresh) count_down(active.slow_start);
        if (active.encore > 0 && (--active.encore == 0 || (active.encored != M::NONE && [&]{
            for (int slot = 0; slot < 4; slot++){
                if (active.moves[slot] == active.encored) return *pp_of(side, slot) == 0;
            }
            return true;
        }()))){
            active.encore = 0;
            active.encored = M::NONE;
        }
        if (active.disable > 0 && --active.disable == 0) active.disabled = M::NONE;
        if (active.yawn > 0 && --active.yawn == 0) give_status(side, Status::SLP, 1 - side);
        if (active.has(Volatile::CHARGE) && m_gen <= 8 && active.last_move != M::charge) active.clear(Volatile::CHARGE);
        if (active.perish > 0 && --active.perish == 0){
            mon.hp = 0;
            s->last_down = (int8_t)side;
            continue;
        }
        if (active.dynamax > 0 && --active.dynamax == 0 && mon.build->max_hp > 1){
            mon.hp = (uint16_t)((mon.hp + 1) / 2);
        }

        forme_by_hp(side);
        switch (ability(side)){
        case A::speedboost:
            if (!active.fresh || active.moved) boost(side, SPE, 1, side);
            break;
        case A::moody:{
            const int up = m_random.below(5), down = m_random.below(5);
            boost(side, (Stat)up, 2, side);
            if (down != up) boost(side, (Stat)down, -1, side);
            break;
        }
        case A::harvest:
            if (mon.item == I::NONE && m_dex.item(mon.used_item).berry && (weather() == Weather::SUN || m_random.chance(1, 2))){
                mon.item = mon.used_item;
                mon.used_item = I::NONE;
                eat_check(side);
            }
            break;
        case A::hungerswitch:
            if (!mon.terastallized) active.hangry = !active.hangry;
            break;
        case A::truant:
            if (m_gen <= 4){
                if (active.has(Volatile::TRUANT)) active.clear(Volatile::TRUANT);
                else if (m_gen == 3 || !active.fresh) active.set(Volatile::TRUANT);
            }
            break;
        default:
            break;
        }
        if (mon.status == Status::NONE){
            if (item(side) == I::flameorb) give_status(side, Status::BRN, side);
            else if (item(side) == I::toxicorb) give_status(side, Status::TOX, side);
        }
        if (m_gen == 2 && mon.status == Status::FRZ && m_random.chance(25, 256)){
            mon.status = Status::NONE;
        }
        if (item(side) == I::stickybarb) hurt(side, std::max(1, whole / 8), Cause::INDIRECT);
        if (mon.hp > 0 && active.has(Volatile::LOCKED_MOVE) && (!active.moved || mon.status == Status::SLP)){
            //  It was stopped: over, without the confusion.
            active.clear(Volatile::LOCKED_MOVE);
            active.locked = M::NONE;
        }
    }

    for (Side& own : s->sides){
        for (const SideCondition c : {
            SideCondition::REFLECT, SideCondition::LIGHT_SCREEN, SideCondition::AURORA_VEIL, SideCondition::SAFEGUARD, SideCondition::MIST,
            SideCondition::TAILWIND, SideCondition::LUCKY_CHANT,
        }){
            count_down(own.conditions[(size_t)c]);
        }
    }
    if (s->terrain != Terrain::NONE && s->terrain_turns != FOREVER && --s->terrain_turns == 0){
        s->terrain = Terrain::NONE;
        boosted_by_field(0);
        boosted_by_field(1);
    }
    for (Side& side : s->sides){
        Active& active = side.active;
        for (const Volatile v : {
            Volatile::FLINCH, Volatile::PROTECT, Volatile::KINGS_SHIELD, Volatile::SPIKY_SHIELD, Volatile::BANEFUL_BUNKER, Volatile::OBSTRUCT,
            Volatile::SILK_TRAP, Volatile::BURNING_BULWARK, Volatile::MAX_GUARD, Volatile::ENDURE, Volatile::ROOST, Volatile::MAGIC_COAT,
        }){
            active.clear(v);
        }
    }
    count_down(s->trick_room);
    count_down(s->gravity);
    count_down(s->magic_room);
    count_down(s->wonder_room);
}


//  ---- Coming and going ----

void Battle::put(int side, int slot){
    Side& own = s->sides[side];
    Mon& mon = own.team[slot];
    const Build& build = *mon.build;
    Active active;
    active.slot = (uint8_t)slot;
    active.ability = build.ability;
    active.species = build.species;
    for (int c = 0; c < 5; c++){
        active.stats[c] = build.stats[c];
    }
    for (int c = 0; c < 4; c++){
        active.moves[c] = build.moves[c];
    }
    active.types[0] = build.types[0];
    active.types[1] = build.types[1];
    active.fresh = true;
    if (mon.status == Status::TOX){
        mon.status_turns = 0;
    }
    if (m_gen == 1){
        active.slowed = mon.status == Status::PAR ? 1 : 0;
        active.weakened = mon.status == Status::BRN ? 1 : 0;
    }
    own.active = active;
    //  What the one before it did to the other ends with it.
    Active& foe = s->sides[1 - side].active;
    foe.bound = 0;
    foe.clear(Volatile::TRAPPED);
    foe.clear(Volatile::ATTRACT);
    foe.clear(Volatile::OCTOLOCK);
    strong_weather();
}

void Battle::put_in(State& state, int side, int slot){
    s = &state;
    put(side, slot);
}

void Battle::look_like(State& state, int side, const Build* build){
    s = &state;
    change_forme(side, build, false);
}

void Battle::start(State& state){
    s = &state;
    const int begin = speed(state, 1) > speed(state, 0) ? 1 : 0;
    abilities_in(begin);
    abilities_in(1 - begin);
}

void Battle::switch_out(int side){
    Side& own = s->sides[side];
    Active& active = own.active;
    Mon& mon = own.mon();
    if (mon.hp == 0){
        return;
    }
    if (active.dynamax > 0){
        active.dynamax = 0;
        if (mon.build->max_hp > 1){
            mon.hp = (uint16_t)((mon.hp + 1) / 2);
        }
    }
    const A name = ability(side);
    if (name == A::regenerator){
        mon.hp = (uint16_t)std::min<int>(mon.build->max_hp, mon.hp + mon.build->max_hp / 3);
    }else if (name == A::naturalcure){
        mon.status = Status::NONE;
        mon.status_turns = 0;
    }else if (name == A::zerotohero && mon.build->other != nullptr && !active.has(Volatile::TRANSFORMED)){
        mon.build = mon.build->other;
    }
    if (m_gen <= 2 && mon.status == Status::TOX){
        mon.status = Status::PSN;
    }
}

void Battle::switch_in(int side, int slot, bool pass_on, bool shed_tail){
    Side& own = s->sides[side];
    const Active before = own.active;
    put(side, slot);
    if (pass_on){
        Active& active = own.active;
        for (size_t c = 0; c < STATS; c++){
            active.boosts[c] = before.boosts[c];
        }
        active.substitute = before.substitute;
        active.confusion = before.confusion;
        active.perish = before.perish;
        active.magnet_rise = before.magnet_rise;
        for (const Volatile v : {
            Volatile::SUBSTITUTE, Volatile::LEECH_SEED, Volatile::CONFUSION, Volatile::FOCUS_ENERGY, Volatile::AQUA_RING, Volatile::INGRAIN,
            Volatile::CURSE, Volatile::GASTRO_ACID, Volatile::PERISH, Volatile::TRAPPED,
        }){
            if (before.has(v)){
                active.set(v);
            }
        }
    }else if (shed_tail && before.has(Volatile::SUBSTITUTE)){
        own.active.set(Volatile::SUBSTITUTE);
        own.active.substitute = before.substitute;
    }
    arrive(side);
}

void Battle::arrive(int side){
    Side& own = s->sides[side];
    Mon& mon = own.mon();
    if (own.healing_wish && (mon.hp < mon.build->max_hp || mon.status != Status::NONE || m_gen <= 7)){
        own.healing_wish = false;
        mon.hp = mon.build->max_hp;
        mon.status = Status::NONE;
        mon.status_turns = 0;
        if (own.lunar_dance){
            own.lunar_dance = false;
            for (int c = 0; c < 4; c++){
                mon.pp[c] = mon.build->pp[c];
            }
        }
    }
    hazards(side);
    if (mon.hp > 0){
        if (m_gen == 3 && own.active.ability == A::truant){
            own.active.set(Volatile::TRUANT);
        }
        abilities_in(side);
        eat_check(side);
    }
}

void Battle::hazards(int side){
    Side& own = s->sides[side];
    if (item(side) == I::heavydutyboots){
        return;
    }
    const int whole = max_hp(side);
    const bool down = grounded(*s, side);
    uint8_t* lies = own.conditions;
    if (lies[(size_t)SideCondition::STEALTH_ROCK] > 0){
        Type types[3];
        types_of(side, types);
        int part = m_dex.effectiveness(Type::ROCK, types[0]) * m_dex.effectiveness(Type::ROCK, types[1]);
        hurt(side, std::max(1, whole * part / 32), Cause::INDIRECT);
    }
    if (!down){
        return;
    }
    if (const int layers = lies[(size_t)SideCondition::SPIKES]; layers > 0 && own.mon().hp > 0){
        static const int PARTS[] = {0, 3, 4, 6};
        hurt(side, std::max(1, whole * PARTS[std::min(layers, 3)] / 24), Cause::INDIRECT);
    }
    if (const int layers = lies[(size_t)SideCondition::TOXIC_SPIKES]; layers > 0 && own.mon().hp > 0){
        if (has_type(side, Type::POISON)){
            lies[(size_t)SideCondition::TOXIC_SPIKES] = 0;
        }else if (m_gen != 4 || ability(side) != A::magicguard){
            give_status(side, layers >= 2 ? Status::TOX : Status::PSN, 1 - side, true);
        }
    }
    if (lies[(size_t)SideCondition::STICKY_WEB] > 0 && own.mon().hp > 0){
        boost(side, SPE, -1, 1 - side);
    }
}


void Battle::change_forme(int side, const Build* build, bool for_good){
    Side& own = s->sides[side];
    Active& active = own.active;
    const Mon& mon = own.mon();
    if (build == nullptr){
        return;
    }
    active.species = build->species;
    active.types[0] = build->types[0];
    active.types[1] = build->types[1];
    active.ability = build->ability;
    for (int c = 0; c < 5; c++){
        active.stats[c] = build->stats[c];
    }
    if (for_good){
        const int more = (int)build->max_hp - (int)mon.build->max_hp;
        own.mon().build = build;
        if (more != 0 && mon.hp > 0){
            own.mon().hp = (uint16_t)std::max(1, (int)mon.hp + more);
        }
    }
}

void Battle::transform(int side){
    Side& own = s->sides[side];
    const Active& foe = s->sides[1 - side].active;
    if (s->sides[1 - side].mon().hp == 0 || foe.has(Volatile::SUBSTITUTE) || foe.has(Volatile::TRANSFORMED)){
        return;
    }
    Active& active = own.active;
    active.set(Volatile::TRANSFORMED);
    active.species = foe.species;
    active.types[0] = foe.types[0];
    active.types[1] = foe.types[1];
    active.extra_type = foe.extra_type;
    for (int c = 0; c < 5; c++){
        active.stats[c] = foe.stats[c];
    }
    for (size_t c = 0; c < STATS; c++){
        active.boosts[c] = foe.boosts[c];
    }
    for (int c = 0; c < 4; c++){
        active.moves[c] = foe.moves[c];
        active.copied_pp[c] = foe.moves[c] == M::NONE ? (uint8_t)0 : (uint8_t)5;
    }
    active.ability = foe.ability;
}


void Battle::boosted_by_field(int side){
    Active& active = s->sides[side].active;
    if (s->sides[side].mon().hp == 0){
        return;
    }
    const A name = ability(side);
    if (name != A::protosynthesis && name != A::quarkdrive){
        active.best_stat = 0;
        return;
    }
    const bool by_field = name == A::protosynthesis ? weather() == Weather::SUN : s->terrain == Terrain::ELECTRIC;
    if (by_field ? active.best_stat != 0 : active.has(Volatile::PROTOSYNTHESIS)){
        return;
    }
    if (!by_field){
        if (item(side) != I::boosterenergy){
            active.best_stat = 0;
            return;
        }
        lose_item(side, true);
        active.set(Volatile::PROTOSYNTHESIS);       //  By the item: until it goes out.
    }
    int best = 0, most = -1;
    for (int c = 0; c < 5; c++){
        const int value = boosted(active.stats[c], active.boosts[c]);
        if (value > most){
            most = value;
            best = c;
        }
    }
    active.best_stat = (uint8_t)(best + 1);
}

//  Some change with how much HP they have.
void Battle::forme_by_hp(int side){
    Side& own = s->sides[side];
    Mon& mon = own.mon();
    if (mon.hp == 0 || mon.build->other == nullptr || own.active.has(Volatile::TRANSFORMED)){
        return;
    }
    const int whole = max_hp(side);
    bool other;
    switch (ability(side)){
    case A::powerconstruct:
        if (mon.hp * 2 <= whole) change_forme(side, mon.build->other, true);
        return;
    case A::zenmode: other = mon.hp * 2 <= whole; break;
    case A::schooling: other = mon.hp * 4 > whole && mon.build->level >= 20; break;
    case A::shieldsdown: other = mon.hp * 2 > whole; break;
    default: return;
    }
    const Build* now = other ? mon.build->other : mon.build;
    if (own.active.species != now->species){
        change_forme(side, now, false);
    }
}

void Battle::abilities_in(int side){
    const int foe = 1 - side;
    Side& own = s->sides[side];
    Active& active = own.active;
    Mon& mon = own.mon();
    if (mon.hp == 0){
        return;
    }
    if (mon.build->other != nullptr && m_dex.species(mon.build->other->species).mega){
        change_forme(side, mon.build->other, true);     //  Primal Reversion
    }
    forme_by_hp(side);
    ice_face(side);
    const bool alone = s->sides[foe].mon().hp == 0;
    if (ability(side) == A::trace && !alone){
        const A other = s->sides[foe].active.ability;
        if (other != A::NONE && other != A::trace && !m_dex.ability(other).cannot_suppress && item(side) != I::abilityshield){
            active.ability = other;
            if (m_gen == 3){
                return;         //  It does its work only from the next time on.
            }
        }
    }
    switch (ability(side)){
    case A::intimidate:
        if (!alone && !s->sides[foe].active.has(Volatile::SUBSTITUTE)){
            const A other = ability(foe);
            const bool calm = m_gen >= 8 && (other == A::innerfocus || other == A::oblivious || other == A::owntempo || other == A::scrappy);
            if (other == A::guarddog){
                boost(foe, ATK, 1, foe);
            }else if (!calm){
                boost(foe, ATK, -1, side);
                if (other == A::rattled && m_gen >= 8) boost(foe, SPE, 1, foe);
            }
        }
        break;
    case A::drizzle: set_weather(Weather::RAIN, side, m_gen <= 5); break;
    case A::drought: case A::orichalcumpulse: set_weather(Weather::SUN, side, m_gen <= 5); break;
    case A::sandstream: set_weather(Weather::SAND, side, m_gen <= 5); break;
    case A::snowwarning: set_weather(m_gen >= 9 ? Weather::SNOW : Weather::HAIL, side, m_gen <= 5); break;
    case A::primordialsea: s->weather = Weather::HEAVY_RAIN; s->weather_turns = FOREVER; break;
    case A::desolateland: s->weather = Weather::HARSH_SUN; s->weather_turns = FOREVER; break;
    case A::deltastream: s->weather = Weather::STRONG_WINDS; s->weather_turns = FOREVER; break;
    case A::electricsurge: case A::hadronengine: set_terrain(Terrain::ELECTRIC, side); break;
    case A::grassysurge: set_terrain(Terrain::GRASSY, side); break;
    case A::mistysurge: set_terrain(Terrain::MISTY, side); break;
    case A::psychicsurge: set_terrain(Terrain::PSYCHIC, side); break;
    case A::download:
        if (!alone){
            const Active& other = s->sides[foe].active;
            const bool attack = boosted(other.stats[DEF], other.boosts[DEF]) < boosted(other.stats[SPD], other.boosts[SPD]);
            boost(side, attack ? ATK : SPA, 1, side);
        }
        break;
    case A::intrepidsword:
        if (m_gen <= 8 || !mon.ability_used){
            mon.ability_used = true;
            boost(side, ATK, 1, side);
        }
        break;
    case A::dauntlessshield:
        if (m_gen <= 8 || !mon.ability_used){
            mon.ability_used = true;
            boost(side, DEF, 1, side);
        }
        break;
    case A::embodyaspectteal: if (!mon.ability_used){ mon.ability_used = true; boost(side, SPE, 1, side); } break;
    case A::embodyaspecthearthflame: if (!mon.ability_used){ mon.ability_used = true; boost(side, ATK, 1, side); } break;
    case A::embodyaspectwellspring: if (!mon.ability_used){ mon.ability_used = true; boost(side, SPD, 1, side); } break;
    case A::embodyaspectcornerstone: if (!mon.ability_used){ mon.ability_used = true; boost(side, DEF, 1, side); } break;
    case A::terashift:
        if (mon.build->other != nullptr && !mon.terastallized && m_dex.species(mon.build->species).id == "terapagos"){
            change_forme(side, mon.build->other, true);
        }
        break;
    case A::teraformzero:
        s->weather = Weather::NONE;
        s->terrain = Terrain::NONE;
        break;
    case A::supersweetsyrup:
        if (!mon.ability_used && !alone){
            mon.ability_used = true;
            boost(foe, EVA, -1, side);
        }
        break;
    case A::windrider:
        if (own.conditions[(size_t)SideCondition::TAILWIND] > 0) boost(side, ATK, 1, side);
        break;
    case A::screencleaner:
        for (Side& any : s->sides){
            any.conditions[(size_t)SideCondition::REFLECT] = any.conditions[(size_t)SideCondition::LIGHT_SCREEN] = any.conditions[(size_t)SideCondition::AURORA_VEIL] = 0;
        }
        break;
    case A::slowstart: active.slow_start = 5; break;
    case A::imposter: if (!active.has(Volatile::TRANSFORMED)) transform(side); break;
    default: break;
    }
    boosted_by_field(side);
    if (!alone){
        boosted_by_field(foe);
    }
    //  The seeds
    const I held = item(side);
    const bool seeded =
        (held == I::electricseed && s->terrain == Terrain::ELECTRIC) || (held == I::grassyseed && s->terrain == Terrain::GRASSY) ||
        (held == I::mistyseed && s->terrain == Terrain::MISTY) || (held == I::psychicseed && s->terrain == Terrain::PSYCHIC);
    if (seeded){
        lose_item(side, true);
        boost(side, held == I::electricseed || held == I::grassyseed ? DEF : SPD, 1, side);
    }
}


//  Eiscue gets its Ice Face back in the snow.
void Battle::ice_face(int side){
    Mon& mon = s->sides[side].mon();
    if (mon.build == nullptr || mon.hp == 0 || !mon.ability_used || ability(side) != A::iceface || (s->weather != Weather::HAIL && s->weather != Weather::SNOW)){
        return;
    }
    mon.ability_used = false;
    if (m_dex.species(mon.build->species).id == "eiscuenoice"){
        change_forme(side, mon.build->other, true);
    }
}

void Battle::set_weather(Weather sky, int side, bool lasting){
    if (s->weather == sky && !(lasting && s->weather_turns != FOREVER) && !(m_gen == 2 && sky != Weather::SAND)){
        return;
    }
    if (s->weather == Weather::HARSH_SUN || s->weather == Weather::HEAVY_RAIN || s->weather == Weather::STRONG_WINDS){
        return;
    }
    s->weather = sky;
    const I held = item(side);
    const bool longer =
        (sky == Weather::SUN && held == I::heatrock) || (sky == Weather::RAIN && held == I::damprock) || (sky == Weather::SAND && held == I::smoothrock) ||
        ((sky == Weather::HAIL || sky == Weather::SNOW) && held == I::icyrock);
    s->weather_turns = lasting ? FOREVER : longer ? (uint8_t)8 : (uint8_t)5;
    ice_face(0);
    ice_face(1);
    boosted_by_field(0);
    boosted_by_field(1);
}
void Battle::strong_weather(){
    const A from =
        s->weather == Weather::HARSH_SUN ? A::desolateland : s->weather == Weather::HEAVY_RAIN ? A::primordialsea :
        s->weather == Weather::STRONG_WINDS ? A::deltastream : A::NONE;
    if (from == A::NONE){
        return;
    }
    for (int side = 0; side < 2; side++){
        if (s->sides[side].mon().hp > 0 && s->sides[side].active.ability == from){
            return;
        }
    }
    s->weather = Weather::NONE;
    s->weather_turns = 0;
}
void Battle::set_terrain(Terrain terrain, int side){
    if (s->terrain == terrain){
        return;
    }
    s->terrain = terrain;
    s->terrain_turns = item(side) == I::terrainextender ? (uint8_t)8 : (uint8_t)5;
    boosted_by_field(0);
    boosted_by_field(1);
}


//  ---- HP, items, status ----

//  Gives what was really lost.
int Battle::hurt(int side, int amount, Cause cause){
    Side& own = s->sides[side];
    Mon& mon = own.mon();
    if (amount <= 0 || mon.hp == 0){
        return 0;
    }
    if (ability(side) == A::magicguard && (cause == Cause::INDIRECT || (cause == Cause::RECOIL && m_gen >= 4))){
        return 0;
    }
    if (cause == Cause::RECOIL && ability(side) == A::rockhead){
        return 0;
    }
    const int before = mon.hp;
    const int lost = std::min(amount, before);
    mon.hp = (uint16_t)(before - lost);
    own.active.hurt = true;
    if (mon.hp == 0){
        s->last_down = (int8_t)side;
        return lost;
    }
    eat_check(side);
    const int whole = max_hp(side);
    if (cause != Cause::SELF && before * 2 > whole && mon.hp * 2 <= whole){
        const A name = ability(side);
        if ((name == A::emergencyexit || name == A::wimpout) && has_living_bench(side) && m_pivot < 0){
            ask_pivot(side, Move::Pivot::YES);
        }
    }
    return lost;
}

void Battle::heal(int side, int amount){
    Mon& mon = s->sides[side].mon();
    if (mon.hp == 0 || amount <= 0 || s->sides[side].active.heal_block > 0){
        return;
    }
    mon.hp = (uint16_t)std::min(max_hp(side), mon.hp + amount);
}

void Battle::lose_item(int side, bool used){
    Side& own = s->sides[side];
    Mon& mon = own.mon();
    if (mon.item == I::NONE){
        return;
    }
    mon.used_item = used ? mon.item : I::NONE;
    const bool berry = m_dex.item(mon.item).berry;
    mon.item = I::NONE;
    own.active.choice = M::NONE;
    if (own.active.ability == A::unburden){
        own.active.set(Volatile::UNBURDEN);
    }
    if (used && berry && ability(side) == A::cheekpouch){
        heal(side, base_hp(side) / 3);
    }
}

void Battle::cure(int side){
    Mon& mon = s->sides[side].mon();
    mon.status = Status::NONE;
    mon.status_turns = 0;
    mon.rested = false;
    s->sides[side].active.clear(Volatile::NIGHTMARE);
}

void Battle::eat_check(int side){
    Side& own = s->sides[side];
    Mon& mon = own.mon();
    const I held = item(side);
    if (held == I::NONE || mon.hp == 0){
        return;
    }
    if (!m_dex.item(held).berry){
        if (held == I::berryjuice && mon.hp * 2 <= max_hp(side) && (m_gen >= 3 || m_meal)){
            lose_item(side, true);
            heal(side, 20);
        }else if (held == I::mentalherb && (own.active.taunt > 0 || own.active.encore > 0 || own.active.disable > 0 || own.active.has(Volatile::ATTRACT))){
            own.active.taunt = own.active.encore = own.active.disable = 0;
            own.active.encored = own.active.disabled = M::NONE;
            own.active.clear(Volatile::ATTRACT);
            lose_item(side, true);
        }
        return;
    }
    const A foe = ability(1 - side);
    if (s->sides[1 - side].mon().hp > 0 && (foe == A::unnerve || foe == A::asoneglastrier || foe == A::asonespectrier)){
        return;
    }
    const int whole = max_hp(side);
    const bool now = m_gen >= 4 || m_meal;
    const bool half = now && mon.hp * 2 <= whole;
    const bool quarter = now && (mon.hp * 4 <= whole || (half && ability(side) == A::gluttony));
    const bool ripe = ability(side) == A::ripen;
    const auto eat = [&]{ lose_item(side, true); };
    const auto raise = [&](Stat stat){
        eat();
        boost(side, stat, ripe ? 2 : 1, side);
    };
    switch (held){
    case I::sitrusberry:
        if (half){
            eat();
            heal(side, (m_gen == 3 ? 30 : base_hp(side) / 4) * (ripe ? 2 : 1));
        }
        break;
    case I::oranberry: case I::berry:
        if (half){ eat(); heal(side, 10); }
        break;
    case I::goldberry:
        if (half){ eat(); heal(side, 30); }
        break;
    case I::figyberry: case I::wikiberry: case I::magoberry: case I::aguavberry: case I::iapapaberry:
        if (m_gen >= 7 ? quarter : half){
            eat();
            heal(side, base_hp(side) / (m_gen <= 6 ? 8 : m_gen == 7 ? 2 : 3) * (ripe ? 2 : 1));
        }
        break;
    case I::liechiberry: if (quarter) raise(ATK); break;
    case I::ganlonberry: if (quarter) raise(DEF); break;
    case I::salacberry: if (quarter) raise(SPE); break;
    case I::petayaberry: if (quarter) raise(SPA); break;
    case I::apicotberry: if (quarter) raise(SPD); break;
    case I::starfberry: if (quarter){ eat(); boost(side, (Stat)m_random.below(5), 2, side); } break;
    case I::lumberry: case I::miracleberry:
        if (mon.status != Status::NONE || own.active.confusion > 0){
            eat();
            cure(side);
            own.active.confusion = 0;
            own.active.clear(Volatile::CONFUSION);
        }
        break;
    case I::chestoberry: case I::mintberry: if (mon.status == Status::SLP){ eat(); cure(side); } break;
    case I::pechaberry: if (mon.status == Status::PSN || mon.status == Status::TOX){ eat(); cure(side); } break;
    case I::rawstberry: if (mon.status == Status::BRN){ eat(); cure(side); } break;
    case I::cheriberry: if (mon.status == Status::PAR){ eat(); cure(side); } break;
    case I::aspearberry: if (mon.status == Status::FRZ){ eat(); cure(side); } break;
    case I::persimberry: if (own.active.confusion > 0){ eat(); own.active.confusion = 0; own.active.clear(Volatile::CONFUSION); } break;
    case I::leppaberry:
        for (int slot = 0; slot < 4; slot++){
            if (own.active.moves[slot] != M::NONE && *pp_of(side, slot) == 0){
                eat();
                *pp_of(side, slot) = 10;
                break;
            }
        }
        break;
    default:
        break;
    }
}

bool Battle::status_immune(int side, Status status, int from) const{
    const A name = from >= 0 && from != side ? foe_ability(from) : ability(side);
    const bool corrosion = from >= 0 && ability(from) == A::corrosion;
    switch (status){
    case Status::BRN:
        if (has_type(side, Type::FIRE)) return true;
        if (name == A::waterveil || name == A::waterbubble || name == A::thermalexchange) return true;
        break;
    case Status::PAR:
        if (m_gen >= 6 && has_type(side, Type::ELECTRIC)) return true;
        if (name == A::limber) return true;
        break;
    case Status::PSN: case Status::TOX:
        if (!corrosion && (has_type(side, Type::POISON) || (m_gen >= 2 && has_type(side, Type::STEEL)))) return true;
        if (name == A::immunity || name == A::pastelveil) return true;
        break;
    case Status::SLP:
        if (name == A::insomnia || name == A::vitalspirit || name == A::sweetveil) return true;
        break;
    case Status::FRZ:
        if (has_type(side, Type::ICE) || name == A::magmaarmor) return true;
        if (m_gen >= 3 && (s->weather == Weather::SUN || s->weather == Weather::HARSH_SUN)) return true;
        break;
    default:
        break;
    }
    switch (name){
    case A::comatose: case A::purifyingsalt: return true;
    case A::leafguard: return s->weather == Weather::SUN || s->weather == Weather::HARSH_SUN;
    case A::flowerveil: return has_type(side, Type::GRASS);
    case A::shieldsdown: return s->sides[side].mon().hp * 2 > max_hp(side);
    default: return false;
    }
}

bool Battle::give_status(int side, Status status, int from, bool hazard){
    Side& own = s->sides[side];
    Mon& mon = own.mon();
    if (mon.hp == 0 || mon.status != Status::NONE || status == Status::NONE){
        return false;
    }
    if (status_immune(side, status, from)){
        return false;
    }
    const bool by_foe = from >= 0 && from != side;
    if (by_foe && own.conditions[(size_t)SideCondition::SAFEGUARD] > 0 && ability(from) != A::infiltrator){
        return false;
    }
    if (s->terrain == Terrain::MISTY && grounded(*s, side)){
        return false;
    }
    if (status == Status::SLP){
        if (s->terrain == Terrain::ELECTRIC && grounded(*s, side)){
            return false;
        }
        if (by_foe){
            //  Sleep Clause: one of the team at a time.
            for (const Mon& other : own.team){
                if (other.build != nullptr && other.hp > 0 && other.status == Status::SLP && !other.rested){
                    return false;
                }
            }
        }
        mon.status_turns = (uint8_t)(
            m_gen == 1 ? 1 + m_random.below(7) : m_gen == 2 ? 2 + m_random.below(6) : m_gen <= 4 ? 2 + m_random.below(4) :
            m_dex.champions() ? (m_random.chance(1, 3) ? 2 : 3) : 2 + m_random.below(3)
        );
    }else if (status == Status::FRZ){
        if (m_gen <= 2 && by_foe){
            for (const Mon& other : own.team){
                if (other.build != nullptr && other.hp > 0 && other.status == Status::FRZ){
                    return false;
                }
            }
        }
        mon.status_turns = m_dex.champions() ? (uint8_t)3 : (uint8_t)0;
    }else{
        mon.status_turns = 0;
    }
    mon.status = status;
    mon.rested = false;
    if (m_gen == 1){
        own.active.slowed = (uint8_t)(own.active.slowed + (status == Status::PAR ? 1 : 0));
        own.active.weakened = (uint8_t)(own.active.weakened + (status == Status::BRN ? 1 : 0));
    }
    if (by_foe && ability(side) == A::synchronize && status != Status::SLP && status != Status::FRZ && !hazard){
        give_status(from, status == Status::TOX && m_gen <= 4 ? Status::PSN : status, side);
    }
    eat_check(side);
    return true;
}

bool Battle::give_volatile(int side, Volatile v, int from, bool secondary){
    Side& own = s->sides[side];
    Active& active = own.active;
    Mon& mon = own.mon();
    if (mon.hp == 0){
        return false;
    }
    const bool by_foe = from >= 0 && from != side;
    const A name = by_foe ? foe_ability(from) : ability(side);
    switch (v){
    case Volatile::NONE:
    case Volatile::OTHER:
        return false;
    case Volatile::CONFUSION:
        if (active.confusion > 0 || name == A::owntempo) return false;
        if (by_foe && own.conditions[(size_t)SideCondition::SAFEGUARD] > 0) return false;
        if (by_foe && s->terrain == Terrain::MISTY && grounded(*s, side)) return false;
        active.confusion = (uint8_t)(2 + m_random.below(4));
        active.set(v);
        eat_check(side);
        return true;
    case Volatile::FLINCH:
        if (active.moved || name == A::innerfocus || active.dynamax > 0) return false;
        active.set(v);
        if (name == A::steadfast) boost(side, SPE, 1, side);
        return true;
    case Volatile::LEECH_SEED:
        if (has_type(side, Type::GRASS) || active.has(v)) return false;
        active.set(v);
        return true;
    case Volatile::TRAPPED_BY_MOVE:
        if (active.bound > 0) return false;
        active.bound = (uint8_t)(item(from) == I::gripclaw ? 8 : m_gen >= 5 ? 5 + m_random.below(2) : 3 + m_random.below(4));
        return true;
    case Volatile::TAUNT:
        if (active.taunt > 0 || (name == A::oblivious && m_gen >= 6) || name == A::aromaveil) return false;
        active.taunt = (uint8_t)(m_gen >= 5 ? (active.moved ? 4 : 3) : m_gen == 4 ? 3 + m_random.below(3) : 2);
        eat_check(side);
        return true;
    case Volatile::ENCORE:{
        if (active.encore > 0 || active.last_move == M::NONE || active.dynamax > 0 || name == A::aromaveil) return false;
        int found = -1;
        for (int slot = 0; slot < 4; slot++){
            if (active.moves[slot] == active.last_move) found = slot;
        }
        if (found < 0 || *pp_of(side, found) == 0 || m_dex.move(active.last_move).has(F_FAIL_ENCORE)) return false;
        active.encored = active.last_move;
        active.encore = (uint8_t)(m_gen >= 5 ? (active.moved ? 4 : 3) : m_gen == 4 ? 4 + m_random.below(5) : 3 + m_random.below(4));
        eat_check(side);
        return true;
    }
    case Volatile::DISABLE:
        if (active.disable > 0 || active.last_move == M::NONE || active.last_move == M::struggle || name == A::aromaveil) return false;
        active.disabled = active.last_move;
        active.disable = (uint8_t)(m_gen >= 5 ? (active.moved && !secondary ? 5 : 4) : m_gen == 4 ? 4 + m_random.below(4) : 2 + m_random.below(5));
        eat_check(side);
        return true;
    case Volatile::YAWN:
        if (active.yawn > 0 || mon.status != Status::NONE || status_immune(side, Status::SLP, from)) return false;
        if (by_foe && own.conditions[(size_t)SideCondition::SAFEGUARD] > 0) return false;
        active.yawn = 2;
        return true;
    case Volatile::HEAL_BLOCK:
        if (active.heal_block > 0 || name == A::aromaveil) return false;
        active.heal_block = secondary ? (uint8_t)2 : (uint8_t)5;
        return true;
    case Volatile::THROAT_CHOP:
        if (active.throat_chop > 0) return false;
        active.throat_chop = 2;
        return true;
    case Volatile::MAGNET_RISE:
        if (active.magnet_rise > 0) return false;
        active.magnet_rise = 5;
        return true;
    case Volatile::SYRUP_BOMB:
        active.syrup = 3;
        return true;
    case Volatile::ATTRACT:{
        if (active.has(v) || from < 0 || name == A::oblivious || name == A::aromaveil) return false;
        const uint8_t one = mon.build->gender, two = s->sides[from].mon().build->gender;
        if (!((one == 'M' && two == 'F') || (one == 'F' && two == 'M'))) return false;
        active.set(v);
        return true;
    }
    case Volatile::NIGHTMARE:
        if (mon.status != Status::SLP) return false;
        active.set(v);
        return true;
    case Volatile::MUST_RECHARGE:
        active.set(v);
        return true;
    case Volatile::LOCKED_MOVE:
        if (!active.has(v)){
            active.set(v);
            active.locked = active.last_move;
            active.locked_turns = (uint8_t)(1 + m_random.below(2));
        }
        return true;
    case Volatile::STOCKPILE:
        if (active.stockpile >= 3) return false;
        active.stockpile++;
        boost(side, DEF, 1, side);
        boost(side, SPD, 1, side);
        return true;
    case Volatile::ROOST:
        active.set(v);
        return true;
    default:
        if (active.has(v)) return false;
        active.set(v);
        return true;
    }
}

bool Battle::boost(int side, Stat stat, int amount, int from){
    int8_t list[STATS] = {};
    list[stat] = (int8_t)amount;
    return boost(side, list, from);
}

bool Battle::boost(int side, const int8_t boosts[STATS], int from){
    Side& own = s->sides[side];
    Active& active = own.active;
    if (own.mon().hp == 0){
        return false;
    }
    const bool by_foe = from >= 0 && from != side;
    const A name = by_foe ? foe_ability(from) : ability(side);
    const bool turned = ability(side) == A::contrary;
    const int times = (turned ? -1 : 1) * (ability(side) == A::simple ? 2 : 1);
    bool any = false, lowered = false;
    for (size_t c = 0; c < STATS; c++){
        int amount = boosts[c] * times;
        if (amount == 0){
            continue;
        }
        if (amount < 0 && by_foe){
            if (own.conditions[(size_t)SideCondition::MIST] > 0 || active.has(Volatile::MIST)) continue;
            if (item(side) == I::clearamulet) continue;
            if (name == A::clearbody || name == A::whitesmoke || name == A::fullmetalbody) continue;
            if (name == A::mirrorarmor){
                boost(from, (Stat)c, amount, from);
                continue;
            }
            if (name == A::flowerveil && has_type(side, Type::GRASS)) continue;
            if (c == ATK && (name == A::hypercutter)) continue;
            if (c == DEF && name == A::bigpecks) continue;
            if (c == ACC && (name == A::keeneye || name == A::mindseye || (name == A::illuminate && m_gen >= 9))) continue;
        }
        const int next = std::clamp(active.boosts[c] + amount, -6, 6);
        if (next == active.boosts[c]){
            continue;
        }
        any = true;
        lowered = lowered || next < active.boosts[c];
        active.raised = active.raised || next > active.boosts[c];
        active.boosts[c] = (int8_t)next;
        if (c == SPE) active.slowed = 0;
        if (c == ATK) active.weakened = 0;
    }
    if (lowered){
        active.dropped = true;
        if (by_foe){
            if (name == A::defiant) boost(side, ATK, 2, side);
            else if (name == A::competitive) boost(side, SPA, 2, side);
        }
        if (item(side) == I::whiteherb){
            for (int8_t& value : active.boosts){
                value = std::max<int8_t>(value, 0);
            }
            lose_item(side, true);
        }else if (item(side) == I::ejectpack && has_living_bench(side) && m_pivot < 0 && s->started){
            lose_item(side, true);
            ask_pivot(side, Move::Pivot::YES);
        }
    }
    return any;
}

void Battle::ask_pivot(int side, Move::Pivot kind){
    m_pivot = side;
    s->pivot = kind;
}

//  Roar, Dragon Tail, a Red Card.
void Battle::drag(int side){
    Side& own = s->sides[side];
    if (own.mon().hp == 0 || own.active.has(Volatile::INGRAIN) || own.active.dynamax > 0){
        return;
    }
    const A name = ability(side);
    if (name == A::suctioncups || name == A::guarddog){
        return;
    }
    int slots[6];
    int count = 0;
    for (int slot = 0; slot < 6; slot++){
        if (slot != own.active.slot && own.team[slot].build != nullptr && own.team[slot].hp > 0){
            slots[count++] = slot;
        }
    }
    if (count == 0){
        return;
    }
    if (m_pivot == side){
        m_pivot = -1;
    }
    s->todo[side] = PASS;
    switch_out(side);
    switch_in(side, slots[plain ? 0 : m_random.below(count)]);
}

void Battle::replace_ability(int side, A name){
    Active& active = s->sides[side].active;
    if (active.ability == name || m_dex.ability(active.ability).cannot_suppress || item(side) == I::abilityshield){
        return;
    }
    active.ability = name;
}


//  ---- For the search ----

double Battle::pressure(State& state, int side, int choice){
    s = &state;
    if (choice >= SWITCH_1){
        return 0;
    }
    const int foe = 1 - side;
    const M id = state.sides[side].active.moves[choice & 3];
    if (id == M::NONE || state.sides[foe].mon().hp == 0){
        return 0;
    }
    const uint8_t kept = state.todo[foe];
    state.todo[foe] = moves_first(state, side) ? (uint8_t)MOVE_1 : (uint8_t)PASS;
    const Use use = prepare(side, id, false);
    state.mold = goes_through_abilities(side, *use.move);
    double share = 0;
    if (use.category != Category::STATUS && !immune(side, use)){
        const int hit = accuracy(side, use);
        const double chance = hit < 0 ? 1.0 : hit / 100.0;
        const Damage plain_hit = calculate(side, use, critical_chance(side, use) >= 1);
        double amount = plain_hit.at(plain_hit.rolls() / 2);
        const Move& move = *use.move;
        if (move.hits_most > 1){
            amount *= move.hits_least == move.hits_most ? move.hits_most : ability(side) == A::skilllink ? 5.0 : 3.1;
        }
        const double hp = state.sides[foe].mon().hp;
        share = chance * std::min(amount, hp) / max_hp(foe);
        if (amount >= hp){
            share += chance;
        }
    }
    state.todo[foe] = kept;
    state.mold = false;
    return share;
}

Damage Battle::damage(State& state, int side, M move, bool critical){
    s = &state;
    const Use use = prepare(side, move, false);
    state.mold = goes_through_abilities(side, *use.move);
    const Damage result = calculate(side, use, critical);
    state.mold = false;
    return result;
}

Type Battle::type_of_move(State& state, int side, M move){
    s = &state;
    return prepare(side, move, false).type;
}

int Battle::roll(const Damage& damage, int hp){
    const int rolls = damage.rolls();
    if (rolls == 1 || plain){
        return damage.at(rolls / 2);
    }
    //  The luck matters where it decides about a KO; elsewhere the middle does.
    if (!every_roll && damage.most() < hp){
        return damage.at(rolls / 2);
    }
    if (!every_roll && damage.least() >= hp){
        return damage.least();
    }
    return damage.at(m_random.below(rolls));
}



}
}
}
