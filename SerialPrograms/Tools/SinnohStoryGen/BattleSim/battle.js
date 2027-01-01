/*  Sinnoh Story Generator, battle simulation: one battle
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Our side does what the program does (policy.js), the other side the most
 *  damage it can or, half of the time, something else that it knows. How the
 *  trainers use their items, and what they do instead of attacking, follows dayfine's model of
 *  a speedrun's battles (PokemonSimulation, MIT).
 *
 */
'use strict';
const {Battle, Dex, dex, toID} = require('./showdown.js');
const policy = require('./policy.js');

const STATS = ['hp', 'atk', 'def', 'spa', 'spd', 'spe'];
const to_stats = values => Object.fromEntries(STATS.map((stat, i) => [stat, values[i]]));

//  Our Pokemon, or one of theirs, as Showdown wants it.
function showdown_set(mon){
    return {
        species: mon.species, name: mon.species, level: mon.level,
        item: mon.item || '', ability: mon.ability || dex.species.get(mon.species).abilities[0],
        moves: mon.moves.map(move => typeof move === 'string' ? move : move.id),
        nature: mon.nature || 'Hardy', evs: to_stats(mon.evs || [0, 0, 0, 0, 0, 0]), ivs: to_stats(mon.ivs || [0, 0, 0, 0, 0, 0]),
    };
}

function own_kind(species){
    const s = dex.species.get(species);
    return {types: s.types.map(t => t.toLowerCase()), atk: s.baseStats.atk, spa: s.baseStats.spa};
}

function options_of(battle, actor, request){
    const options = [];
    request.moves.forEach((slot, index) => {
        if (slot.disabled || slot.pp === 0) return;
        const targets = actor.side.foe.active.filter(p => p && p.hp);
        const aimed = ['normal', 'adjacentFoe', 'any'].includes(slot.target);
        for (const target of aimed ? targets : targets.slice(0, 1)){
            const loc = battle.activePerHalf > 1 && aimed ? ' ' + actor.getLocOf(target) : '';
            options.push({id: slot.id, index, move: battle.dex.moves.get(slot.id), target, choice: 'move ' + (index + 1) + loc});
        }
    });
    return options.length ? options :
        [{id: 'struggle', index: 0, move: battle.dex.moves.get('struggle'), target: actor.side.foe.active.find(p => p && p.hp), choice: 'move 1'}];
}

//  What a move is worth to them: its damage, and a knock-out before we move.
function attack_score(battle, actor, option){
    const {move, target} = option;
    if (!target || move.category === 'Status') return 0;
    const prng = battle.prng, log = battle.log;
    battle.prng = new prng.constructor([13, 7, 11, 19]);
    battle.log = [];
    let damage;
    try{
        const active = battle.dex.getActiveMove(move);
        if (move.id === 'beatup') active.allies = actor.side.pokemon.filter(mon => mon === actor || (mon.hp && !mon.status));
        damage = battle.actions.getDamage(actor, target, active, true);
    }finally{
        battle.prng = prng;
        battle.log = log;
    }
    if (typeof damage !== 'number') return 0;
    const accuracy = move.accuracy === true ? 1 : move.accuracy / 100;
    const first = move.priority > 0 || actor.getStat('spe') >= target.getStat('spe');
    return accuracy * (Math.min(damage, target.hp * 1.1) + (damage >= target.hp && first ? target.hp * 0.25 : 0));
}

const UTILITY = {
    lightscreen: 'lightscreen', reflect: 'reflect', trickroom: 'trickroom', stealthrock: 'stealthrock',
    toxic: 'tox', hypnosis: 'slp', willowisp: 'brn', thunderwave: 'par', stunspore: 'par', sleeppowder: 'slp',
    flash: 'accuracy', bulkup: 'atk', swordsdance: 'atk', nastyplot: 'spa', calmmind: 'spa', rockpolish: 'spe', agility: 'spe', raindance: 'raindance',
};
function their_choice(battle, actor, options, smart){
    const scored = options.map(option => {
        const {move, target} = option;
        let score = attack_score(battle, actor, option);
        if (move.category === 'Status'){
            const what = UTILITY[move.id];
            const useless = actor.side.sideConditions[what] || (target && target.side.sideConditions[what]) ||
                battle.field.pseudoWeather[what] || battle.field.weather === what || (target && target.status) === what ||
                actor.boosts[what] > 0 || (target && target.boosts[what] < 0);
            score = target && what && !useless ? target.maxhp * (actor.activeTurns <= 1 ? 0.45 : 0.18) * (smart ? 0.65 : 1) : 0;
        }
        return {option, score: score + (target ? target.maxhp : 1) * battle.random(100) / (smart ? 1200 : 300)};
    });
    return scored.reduce((best, next) => next.score > best.score ? next : best).option.choice;
}

//  What the trainers of the story have in their bag.
function medicine_of(names){
    if (/Champion/.test(names)) return {heal: 9999, left: 4};
    if (/Elite Four|Volkner/.test(names)) return {heal: 9999, left: 2};
    if (/Roark/.test(names)) return {heal: 20, left: 2};
    if (/Gym Leader/.test(names)) return {heal: 60, left: 2};
    return {heal: 0, left: 0};
}


//  fight: {ours: [our Pokemon, the lead first], ally: {team} or null, foes: [{name, team}], doubles, boss, boss_next, setup}
//  bag: {item: count}, which the battle uses up. `on_faint(foe)`: one of theirs is
//  beaten; returns our Pokemon whose level rose.
//  Returns {won, turns, healed}. Our Pokemon keep their hp, pp and status.
function fight(fight, bag, seed, on_faint, trace){
    const base = Dex.formats.get('gen8bdspou');
    const format = {...base, gameType: fight.doubles ? 'doubles' : 'singles', ruleTable: null, ruleset: ['Team Preview'], banlist: [], rated: false};
    const battle = new Battle({format, seed, strictChoices: true});
    const smart = seed[3] % 2 === 0;
    const alive = fight.ours.filter(mon => mon.hp > 0);
    const ally = fight.ally ? fight.ally.team : [];
    const board = fight.ally ? [alive[0], ally[0], ...alive.slice(1), ...ally.slice(1)] : alive;
    const foes = fight.foes.length > 1 ?
        [...fight.foes.map(t => t.team[0]), ...fight.foes.flatMap(t => t.team.slice(1))] : fight.foes[0].team;
    if (!alive.length || board.length < (fight.doubles ? 2 : 1)) return {won: false, turns: 0, healed: 0};
    battle.setPlayer('p1', {team: board.map(showdown_set)});
    battle.setPlayer('p2', {team: foes.map(showdown_set)});
    battle.p1.pokemon.forEach((pokemon, i) => {
        const mon = board[i];
        if (!alive.includes(mon)) return;
        pokemon.ours = mon;
        pokemon.hp = Math.min(mon.hp, pokemon.maxhp);
        if (mon.status) pokemon.status = mon.status;
        pokemon.moveSlots.forEach((slot, k) => {
            slot.maxpp = dex.moves.get(slot.id).pp;
            slot.pp = mon.moves[k].pp;
        });
    });
    const theirs = medicine_of(fight.foes.map(t => t.name).join());
    const pending = new Map();
    const resolve = battle.queue.resolveAction.bind(battle.queue);
    battle.queue.resolveAction = function(action, ...args){
        if (action.choice === 'move' && pending.has(action.pokemon)){
            action.choice = 'bag';
            action.order = 102;
            action.bag = pending.get(action.pokemon);
            delete action.move;
            delete action.moveid;
        }
        return resolve(action, ...args);
    };
    const counted = new Set();
    const run_action = battle.runAction.bind(battle);
    battle.runAction = function(action){
        if (action.choice === 'bag'){
            const {target, heal, cure, boost} = action.bag;
            pending.delete(action.pokemon);
            if (target.hp > 0 && boost){
                battle.boost(boost, target, target);
            }else if (target.hp > 0){
                if (cure) target.cureStatus();
                target.sethp(Math.min(target.maxhp, target.hp + heal));
            }
        }
        const result = run_action(action);
        for (const foe of battle.p2.pokemon){
            if (!foe.fainted || counted.has(foe)) continue;
            counted.add(foe);
            const grown = on_faint ? on_faint({species: foe.species.id, level: foe.level}, battle.p1.pokemon.filter(p => p.ours && p.hp > 0).map(p => p.ours)) : [];
            for (const pokemon of battle.p1.pokemon){
                if (!pokemon.ours || !grown.includes(pokemon.ours) || !pokemon.hp) continue;
                pokemon.set.level = pokemon.level = pokemon.ours.level;
                const next = battle.spreadModify(pokemon.species.baseStats, pokemon.set);
                const more = next.hp - pokemon.maxhp;
                pokemon.maxhp = pokemon.baseMaxhp = next.hp;
                pokemon.hp += more;
                for (const stat of STATS.slice(1)) pokemon.storedStats[stat] = pokemon.baseStoredStats[stat] = next[stat];
            }
        }
        return result;
    };

    const order = team => 'team ' + team.map((_, i) => i + 1).join('');
    battle.choose('p1', order(board));
    battle.choose('p2', order(foes));
    let turns = 0, healed = 0;
    const care = new Map();
    let boosts_used = 0;

    const our_choice = (pokemon, options) => {
        const foe = options.find(o => o.target);
        if (!foe) return options[0].choice;
        //  The program sees only the bar of the one that is out, and with two it does not heal.
        const part = pokemon.hp / pokemon.maxhp;
        if (!care.has(pokemon)) care.set(pokemon, policy.new_care());
        const wanted = policy.wants_healing(care.get(pokemon), part, turns);
        if (wanted && !fight.doubles){
            const item = best_medicine(bag, pokemon.maxhp - pokemon.hp, false);
            if (item){
                bag[item.item]--;
                healed++;
                policy.healed(care.get(pokemon), part, turns);
                pending.set(pokemon, {target: pokemon, heal: item.heal, cure: item.cure});
                return options[0].choice;
            }
        }
        //  What makes the lead stronger, while it is well: one of each in the order of the list.
        const setup = fight.setup || [];
        while (boosts_used < setup.length && !(bag[setup[boosts_used]] > 0)) boosts_used++;
        const boost = pokemon.ours.lead && !fight.doubles && setup[boosts_used];
        if (boost && policy.wants_boost(care.get(pokemon), part)){
            bag[boost]--;
            boosts_used++;
            pending.set(pokemon, {target: pokemon, boost: policy.BOOSTS[boost]});
            return options[0].choice;
        }
        const kind = pokemon.ours.lead ? own_kind(pokemon.species.id) : null;
        const slots = pokemon.moveSlots.map((slot, i) => ({id: slot.id, pp: options.some(o => o.index === i) ? slot.pp : 0}));
        const index = policy.choose(slots, kind, [policy.foe_kind(foe.target.species.id, foe.target.set.ability)],
            fight.boss ? policy.BOSS : fight.boss_next ? policy.BOSS_NEXT : policy.ALONE);
        return (options.find(o => o.index === index) || options[0]).choice;
    };

    for (let i = 0; !battle.ended && i < 400; i++){
        turns = battle.turn;
        for (const side of battle.sides){
            const request = side.activeRequest;
            if (!request || request.wait) continue;
            let choice;
            if (request.forceSwitch){
                const bench = side.pokemon.filter(mon => mon.hp && !mon.isActive);
                choice = request.forceSwitch.map(needed => {
                    const mon = needed ? bench.shift() : null;
                    return mon ? 'switch ' + (mon.position + 1) : 'pass';
                }).join(', ');
            }else{
                choice = request.active.map((wanted, n) => {
                    const mon = side.active[n];
                    if (!mon || !mon.hp || !wanted) return 'pass';
                    const options = options_of(battle, mon, wanted);
                    if (mon.ours) return our_choice(mon, options);
                    if (side.id === 'p2' && theirs.left > 0 && mon.hp > 1 && mon.hp < mon.maxhp / 4){
                        theirs.left--;
                        pending.set(mon, {target: mon, heal: theirs.heal, cure: false});
                        return options[0].choice;
                    }
                    return their_choice(battle, mon, options, smart);
                }).join(', ');
            }
            battle.choose(side.id, choice);
        }
    }
    if (trace) process.stderr.write(battle.log.join('\n') + '\n');
    for (const pokemon of battle.p1.pokemon){
        if (!pokemon.ours) continue;
        pokemon.ours.hp = pokemon.fainted ? 0 : pokemon.hp;
        pokemon.ours.max_hp = pokemon.maxhp;
        pokemon.ours.status = pokemon.fainted ? '' : pokemon.status;
        pokemon.moveSlots.forEach((slot, k) => { if (pokemon.ours.moves[k]) pokemon.ours.moves[k].pp = Math.min(slot.pp, pokemon.ours.moves[k].pp); });
    }
    return {won: battle.ended && battle.winner === battle.p1.name, turns: battle.turn, healed};
}

//  The weakest medicine that gives back what is missing, else the strongest.
function best_medicine(bag, missing, status){
    const have = policy.MEDICINE.filter(m => (bag[m.item] || 0) > 0);
    if (have.length === 0) return null;
    return have.find(m => m.heal >= missing && (!status || m.cure)) || have.find(m => m.heal >= missing * 0.75) || have[have.length - 1];
}

function max_hp(mon){
    const base = dex.species.get(mon.species).baseStats.hp;
    return Math.floor(Math.floor(2 * base + mon.ivs[0] + Math.floor(mon.evs[0] / 4)) * mon.level / 100) + mon.level + 10;
}

module.exports = {fight, best_medicine, max_hp, own_kind};
