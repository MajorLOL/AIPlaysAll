/*  Sinnoh Story Generator, battle simulation: what the program does in a battle
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The same rules as the program's own, PokemonBDSP_AutoStoryBattleMoves.cpp and
 *  PokemonBDSP_AutoStoryLearning.cpp. "write.js" writes cases of both to the
 *  program's tests, so that the two cannot part.
 *
 */
'use strict';
const {dex, toID} = require('./showdown.js');

const TYPES = ['normal', 'fire', 'water', 'electric', 'grass', 'ice', 'fighting', 'poison', 'ground',
    'flying', 'psychic', 'bug', 'rock', 'ghost', 'dragon', 'dark', 'steel', 'fairy'];

//  Never used, in percent of their power: what charges, recharges, faints the user,
//  switches it out (the party screen) or needs something that we do not look at.
const NEVER = ['solarbeam', 'skyattack', 'dig', 'fly', 'dive', 'bounce', 'razorwind', 'skullbash',
    'hyperbeam', 'gigaimpact', 'frenzyplant', 'blastburn', 'hydrocannon', 'roaroftime',
    'selfdestruct', 'explosion', 'uturn', 'voltswitch', 'focuspunch', 'dreameater', 'snore', 'fling',
    'counter', 'mirrorcoat', 'metalburst', 'endeavor', 'lastresort', 'suckerpunch', 'fakeout',
    'outrage', 'thrash', 'petaldance', 'uproar', 'rollout', 'spitup', 'naturalgift', 'futuresight', 'beatup', 'synchronoise'];
//  Worth less than their power says, in percent: recoil, a stat that falls, or
//  hits that come in a number.
const WORTH = {
    flareblitz: 85, woodhammer: 85, bravebird: 85, doubleedge: 80, takedown: 80, submission: 80,
    closecombat: 90, superpower: 80, leafstorm: 70, overheat: 70, dracometeor: 70, hammerarm: 95,
    furyswipes: 300, furyattack: 300, doubleslap: 300, bulletseed: 300, pinmissile: 300, iciclespear: 300, rockblast: 300,
    doublekick: 200, doublehit: 200, acrobatics: 200,
};
//  Moves without a power of their own, by what they usually do.
const POWER = {grassknot: 60, lowkick: 60, gyroball: 60, 'return': 70, frustration: 40, seismictoss: 60, nightshade: 60, heavyslam: 60};
const BY_WEIGHT = ['grassknot', 'lowkick'];


function worth(id){
    const move = dex.moves.get(id);
    if (move.category === 'Status' || NEVER.includes(move.id)) return 0;
    const power = POWER[move.id] || move.basePower;
    const accuracy = move.accuracy === true ? 100 : move.accuracy;
    return power * (WORTH[move.id] || 100) * accuracy / 10000;
}

//  What an ability of theirs makes of a type: nothing.
const IMMUNE = {levitate: 'ground', waterabsorb: 'water', stormdrain: 'water', dryskin: 'water', voltabsorb: 'electric',
    lightningrod: 'electric', motordrive: 'electric', flashfire: 'fire', sapsipper: 'grass'};
//  A foe as the program's table has it: {types, immune, def, spd, knot}, the last
//  one the power of a move that goes by weight.
function foe_kind(species, ability){
    const s = dex.species.get(species);
    const kg = s.weightkg;
    return {
        types: s.types.map(t => t.toLowerCase()), immune: IMMUNE[toID(ability || s.abilities[0])] || '',
        def: s.baseStats.def, spd: s.baseStats.spd, knot: kg >= 200 ? 120 : kg >= 100 ? 100 : kg >= 50 ? 80 : kg >= 25 ? 60 : kg >= 10 ? 40 : 20,
    };
}

function type_factor(attack, foe){
    if (foe.immune === attack) return 0;
    let factor = 1;
    for (const type of foe.types){
        if (!dex.getImmunity(cap(attack), cap(type))) return 0;
        const e = dex.getEffectiveness(cap(attack), cap(type));
        factor *= e > 0 ? 2 : e < 0 ? 0.5 : 1;
    }
    return factor;
}
function cap(s){
    return s.charAt(0).toUpperCase() + s.slice(1).toLowerCase();
}

//  own: {types, atk, spa} (the base stats), or null for a Pokemon we do not know.
//  foes: the foe that is out, or each that may be, as foe_kind() has them.
function score(id, own, foes){
    const move = dex.moves.get(id);
    let value = worth(id);
    if (value === 0) return 0;
    const type = move.type.toLowerCase();
    if (own){
        if (own.types.includes(type)) value *= 1.5;
        const best = Math.max(own.atk, own.spa);
        value *= (move.category === 'Physical' ? own.atk : own.spa) / best;
    }
    if (foes.length === 0) return value;
    const against = foe => {
        const factor = type_factor(type, foe) * 100 / (move.category === 'Physical' ? foe.def : foe.spd);
        return BY_WEIGHT.includes(move.id) ? factor * foe.knot / POWER[move.id] : factor;
    };
    return value * foes.reduce((sum, foe) => sum + against(foe), 0) / foes.length;
}

//  The index of the move to use, of [{id, pp}]. When it matters: BOSS, a battle that
//  counts; BOSS_NEXT, one comes before the next Pokemon Center; ALONE, neither.
//  Moves with few uses are kept for the battles that count.
const BOSS = 2, BOSS_NEXT = 1, ALONE = 0;
const thrift = (pp, when) => when === BOSS ? 1 : when === BOSS_NEXT && pp <= 10 ? 0.5 : pp <= 5 ? 0.7 : 1;
function choose(moves, own, foes, when){
    let best = 0, best_score = -1;
    moves.forEach((slot, i) => {
        if (slot.pp <= 0) return;
        const value = score(slot.id, own, foes) * thrift(dex.moves.get(slot.id).pp, when);
        if (value > best_score + 1e-9){
            best_score = value;
            best = i;
        }
    });
    return best;
}

//  Which moves the starters keep, the best first: a new move takes the place
//  of the last of the four, unless it comes after them itself. What is in no list
//  is forgotten first and never learned over another.
const KEEP = require('./keep.js');
const LINE = {monferno: 'chimchar', infernape: 'chimchar', grotle: 'turtwig', torterra: 'turtwig', prinplup: 'piplup', empoleon: 'piplup', rapidash: 'ponyta'};
//  The index in `ids` (four) of the move to forget for `next`, or -1 to keep them all.
function forget(ids, next, species){
    const keep = KEEP[LINE[toID(species)] || toID(species)] || [];
    const rank = id => keep.includes(id) ? keep.indexOf(id) : keep.length;
    let last = 0;
    ids.forEach((id, i) => { if (rank(id) > rank(ids[last])) last = i; });
    return rank(next) < rank(ids[last]) ? last : -1;
}

//  Healing at the start of a turn: under a part of the HP, or when another hit
//  like the last one would be too much. Not when the last medicine only just undid
//  what the foe does, and not against hits that no medicine keeps up with.
const HEAL_BELOW = 0.35, HIT_MARGIN = 1.1, HOPELESS_HIT = 0.6;
const new_care = () => ({turn: -1, part: 1, hit: 0, healed_turn: -2, healed_from: 0});
function wants_healing(care, part, turn){
    if (care.turn === turn - 1 && care.healed_turn !== turn - 1 && care.part > part) care.hit = care.part - part;
    care.turn = turn;
    care.part = part;
    if (care.healed_turn === turn - 1 && part <= care.healed_from + 0.02) return false;
    return part < HEAL_BELOW || (care.hit < HOPELESS_HIT && part < care.hit * HIT_MARGIN);
}
//  A battle item, when another hit like the last one leaves us standing.
const BOOSTS = {'x-attack': {atk: 2}, 'x-sp-atk': {spa: 2}, 'x-speed': {spe: 2}, 'x-defense': {def: 2}, 'x-sp-def': {spd: 2}};
const BOOST_ABOVE = 0.5;
function wants_boost(care, part){
    return part >= BOOST_ABOVE && part > care.hit * HIT_MARGIN;
}
function healed(care, part, turn){
    care.healed_turn = turn;
    care.healed_from = part;
}
//  After a battle the lead gets medicine under this part of its HP: more when a
//  battle that counts comes before the next Pokemon Center.
const care_below = boss_next => boss_next ? 0.8 : 0.5;
//  By the item in the Bag: how much HP it gives.
const MEDICINE = [
    {item: 'potion', heal: 20, price: 300},
    {item: 'super-potion', heal: 60, price: 700},
    {item: 'hyper-potion', heal: 120, price: 1200},
    {item: 'max-potion', heal: 9999, price: 2500},
    {item: 'full-restore', heal: 9999, price: 3000, cure: true},
];

module.exports = {TYPES, NEVER, WORTH, POWER, KEEP, BOSS, BOSS_NEXT, ALONE, worth, foe_kind, type_factor, score, choose, forget, new_care, wants_healing, wants_boost, BOOSTS, healed, care_below, MEDICINE, toID, dex};
