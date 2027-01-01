/*  Sinnoh Story Generator, battle simulation: a player of the story
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Our Pokemon, from battle to battle: experience, levels, moves, evolution, HP, PP,
 *  money. They are the starter, the Bidoof of the catching lesson (the program takes what it
 *  meets first), sometimes a Ponyta ("recruit") and at the end Dialga or Palkia ("legend").
 *
 */
'use strict';
const {dex, toID} = require('./showdown.js');
const policy = require('./policy.js');
const {learned, level_moves} = require('./teams.js');
const {fight, max_hp, best_medicine} = require('./battle.js');
const species_data = require('./experience.json').species;

const CURVES = {
    'medium-slow': n => Math.floor(6 * n ** 3 / 5) - 15 * n * n + 100 * n - 140,
    'medium': n => n ** 3,
    'fast': n => Math.floor(4 * n ** 3 / 5),
    'slow': n => Math.floor(5 * n ** 3 / 4),
};
const exp_at = (species, level) => level <= 1 ? 0 : (CURVES[species_data[toID(species)][1]] || CURVES.medium)(level);

//  A generator of its own, so that a run can be repeated.
function random(seed){
    let state = seed >>> 0;
    return n => {
        state = (state + 0x6D2B79F5) >>> 0;
        let t = state;
        t = Math.imul(t ^ (t >>> 15), t | 1);
        t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
        return ((t ^ (t >>> 14)) >>> 0) % n;
    };
}

function make_mon(species, level, rand, lead){
    const natures = dex.natures.all();
    const mon = {
        species, level, lead, learns: lead, exp: exp_at(species, level), status: '',
        ivs: [0, 0, 0, 0, 0, 0].map(() => rand(32)), evs: [0, 0, 0, 0, 0, 0],
        nature: natures[rand(natures.length)].name, ability: dex.species.get(species).abilities[0], moves: [],
    };
    for (const move of level_moves(species, level)) mon.moves.push({id: move, pp: dex.moves.get(move).pp});
    mon.hp = mon.max_hp = max_hp(mon);
    return mon;
}

//  The rule of the program when a move can be learned: policy.forget() for the lead, and for
//  the starter while the recruit leads; no for the others, whose moves it does not know.
function add_move(mon, id, log){
    if (mon.moves.some(move => move.id === id)) return;
    const slot = {id, pp: dex.moves.get(id).pp};
    if (mon.moves.length < 4){
        mon.moves.push(slot);
        if (log) log(mon, id, '');
        return;
    }
    if (!mon.learns) return;
    const at = policy.forget(mon.moves.map(move => move.id), id, mon.species);
    if (log) log(mon, id, at < 0 ? null : mon.moves[at].id);
    if (at >= 0) mon.moves[at] = slot;
}

function gain_exp(mon, exp, log){
    mon.exp += exp;
    let grown = false;
    while (mon.level < 100 && mon.exp >= exp_at(mon.species, mon.level + 1)){
        mon.level++;
        grown = true;
        for (const [at, move] of learned(mon.species)) if (at === mon.level) add_move(mon, move, log);
    }
    return grown;
}

//  What a species learns the moment it evolves (Showdown has these among the level 1 moves).
const ON_EVOLVING = {Monferno: 'machpunch', Infernape: 'closecombat', Torterra: 'earthquake', Prinplup: 'metalclaw', Empoleon: 'aquajet'};

//  After a battle: those who can evolve do, and learn what comes with it.
function evolve(mon, log){
    for (;;){
        const next = dex.species.get(mon.species).evos.map(name => dex.species.get(name)).find(s => s.evoLevel && s.evoLevel <= mon.level);
        if (!next) return;
        const before = max_hp(mon);
        mon.species = next.name;
        mon.ability = next.abilities[0];
        mon.max_hp = max_hp(mon);
        if (mon.hp > 0) mon.hp += mon.max_hp - before;
        if (ON_EVOLVING[mon.species]) add_move(mon, ON_EVOLVING[mon.species], log);
        for (const [at, move] of learned(mon.species)) if (at === mon.level) add_move(mon, move, log);
    }
}

//  What beating `foe` gives `mon` in the eighth generation; half through the Exp. Share.
function exp_of(foe, mon, fought){
    const base = species_data[toID(dex.species.get(foe.species).baseSpecies)][0];
    const exp = Math.floor(Math.floor(base * foe.level / 5) * ((2 * foe.level + 10) / (foe.level + mon.level + 10)) ** 2.5) + 1;
    return fought ? exp : Math.floor(exp / 2);
}
function gain_evs(mon, foe){
    const yields = species_data[toID(dex.species.get(foe.species).baseSpecies)][2];
    yields.forEach((value, i) => {
        const room = Math.min(252 - mon.evs[i], 510 - mon.evs.reduce((a, b) => a + b));
        mon.evs[i] += Math.max(0, Math.min(value, room));
    });
}

function heal(team){
    for (const mon of team){
        mon.max_hp = mon.hp = max_hp(mon);
        mon.status = '';
        for (const move of mon.moves) move.pp = dex.moves.get(move.id).pp;
    }
}

//  A TM: over the move that the rule gives up for it. It is not taught when the four are better.
function teach(state, id){
    const mon = state.team[0];
    if (mon.moves.some(move => move.id === id) || !(dex.data.Learnsets[toID(mon.species)].learnset[id] || []).some(source => /^8/.test(source))) return;
    const slot = {id, pp: dex.moves.get(id).pp};
    if (mon.moves.length < 4){
        mon.moves.push(slot);
        return;
    }
    const at = policy.forget(mon.moves.map(move => move.id), id, mon.species);
    if (at >= 0) mon.moves[at] = slot;
}

//  The party in this order of roles: "starter", "first" (of the catching lesson), "recruit"
//  and "legend"; who has none of them comes last.
function arrange(state, order){
    const place = mon => order.includes(mon.role) ? order.indexOf(mon.role) : order.length;
    state.team.sort((a, b) => place(a) - place(b));
    state.team.forEach((mon, i) => {
        mon.lead = i === 0;
        mon.learns = mon.lead || (mon.role === 'starter' && state.team[0].role === 'recruit');
    });
}
function join(state, role, species, level, seed){
    state.team.push({...make_mon(species, level, random(seed), false), role});
}

const copy = state => JSON.parse(JSON.stringify(state));

function new_career(starter, seed){
    const rand = random(seed);
    const name = dex.species.get(starter).name;
    return {starter, seed, team: [{...make_mon(name, 5, rand, true), role: 'starter'}], bag: {potion: 10}, money: 1000, battles: 0, trained: 0};
}

//  The Bag between two battles, as the program does after each: the lead only.
//  `boss_next`: a battle that counts comes before the next Pokemon Center.
function care_after(state, boss_next){
    const lead = state.team[0];
    if (lead.hp <= 0){
        if (!(state.bag.revive > 0)) return;
        state.bag.revive--;
        lead.hp = Math.floor(lead.max_hp / 2);
        lead.status = '';
    }
    while (lead.hp < lead.max_hp * policy.care_below(boss_next)){
        const item = best_medicine(state.bag, lead.max_hp - lead.hp, false);
        if (!item) break;
        state.bag[item.item]--;
        lead.hp = Math.min(lead.max_hp, lead.hp + item.heal);
        if (item.cure) lead.status = '';
    }
}

//  One battle of the story: true when it is won.
function play(state, battle, seed, log, trace){
    const team = state.team;
    if (battle.legend){
        //  The Master Ball of the Galactic HQ.
        const [foe] = battle.foes[0].team;
        join(state, 'legend', process.env.LEGEND || foe.species, foe.level, seed[0]);
        return {won: true, turns: 1, healed: 0};
    }
    //  Two trainers who see us fight one after the other when only one of ours can.
    const alone = battle.doubles && !battle.ally && team.filter(mon => mon.hp > 0).length < 2;
    const foes = alone ? [{name: battle.foes[0].name, team: battle.foes.flatMap(t => t.team)}] : battle.foes;
    const doubles = battle.doubles && !alone;
    const result = fight(
        {ours: team, ally: battle.ally, foes, doubles, boss: battle.boss, boss_next: battle.boss_next, setup: battle.setup},
        state.bag, seed,
        foe => {
            const grown = [];
            for (const mon of team){
                if (mon.hp <= 0) continue;
                gain_evs(mon, foe);
                if (gain_exp(mon, exp_of(foe, mon, mon.lead || doubles), log)) grown.push(mon);
            }
            return grown;
        }, trace);
    state.battles++;
    if (!result.won) return {...result, won: false};
    state.money += Math.floor(battle.prize * 0.8);
    for (const mon of team) if (mon.hp > 0) evolve(mon, log);
    care_after(state, battle.boss_next);
    return result;
}

//  Wild battles until the lead has `level`, healed on the way: how many.
//  They are not fought here, only counted.
function train(state, level, wild, rand, log, count){
    let battles = 0;
    const lead = state.team[0];
    while (count ? battles < count : lead.level < level && battles < 5000){
        const foe = wild[rand(wild.length)];
        battles++;
        for (const mon of state.team){
            gain_evs(mon, foe);
            gain_exp(mon, exp_of(foe, mon, mon.lead), log);
            evolve(mon, log);
        }
    }
    state.trained += battles;
    if (battles) heal(state.team);
    return battles;
}

module.exports = {new_career, make_mon, play, train, teach, arrange, join, heal, copy, random, gain_exp, evolve, add_move, exp_at};
