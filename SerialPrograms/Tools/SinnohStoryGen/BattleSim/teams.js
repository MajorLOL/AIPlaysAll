/*  Sinnoh Story Generator, battle simulation: who we fight
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The story (story.<starter>.json) names Diamond's trainers. Where dayfine's
 *  notes of a run of the remakes (bdsp-trainers.json) have the same team, or
 *  the team of the same boss, that one counts: "BDSP". Else the species and levels are
 *  Diamond's, with the last four moves that the species learns by level in
 *  the remakes: "Diamond".
 *
 */
'use strict';
const {dex, toID} = require('./showdown.js');
const known = require('./bdsp-trainers.json').trainers;

//  What a class pays, times 4 and the level of the last Pokemon: Platinum's
//  table. The remakes' own is not known (the rival pays 33 there, not 25).
const PRIZE = {
    YOUNGSTER: 4, LASS: 4, CAMPER: 4, PICNICKER: 4, BUG_CATCHER: 4, AROMA_LADY: 8, TWINS: 4, HIKER: 8, BLACK_BELT: 6,
    ACE_TRAINER_F: 15, ACE_TRAINER_M: 15, ACE_TRAINER_SNOW_F: 15, ACE_TRAINER_SNOW_M: 15, BEAUTY: 14, BIRD_KEEPER: 8,
    DRAGON_TAMER: 8, GUITARIST: 6, POKE_KID: 2, PSYCHIC_F: 8, PSYCHIC_M: 8, ROUGHNECK: 6, RUIN_MANIAC: 12, SAILOR: 8,
    SCHOOL_KID_F: 5, SCHOOL_KID_M: 5, SCIENTIST: 12, SWIMMER_F: 4, SWIMMER_M: 4, TUBER_F: 1, TUBER_M: 1, VETERAN: 20,
    WORKER: 10, YOUNG_COUPLE: 16, GALACTIC: 10, GALACTIC_F: 10, COMMANDER_MARS: 20, COMMANDER_JUPITER: 20,
    COMMANDER_SATURN: 20, GALACTIC_BOSS: 45, PKMN_TRAINER_BARRY: 25, CHAMPION: 50,
};
const prize = trainer => (PRIZE[trainer.class] || (/LEADER|ELITE_FOUR/.test(trainer.class) ? 30 : 0)) * 4 * trainer.team[trainer.team.length - 1].level;

//  Barry's later teams differ from Diamond's: checkpoint -> the remakes' trainer.
const RIVAL = {'04.04': 356, '06.01': 359, '09.03': 362};
//  And who fights next to us.
const PARTNER = {'01.07': 490, '04.01': 500, '08.04': 494};
const CHERYL = 482;

const ID = species => toID(species.replace('_', '')).replace('mimejr', 'mimejr');
const signature = team => team.map(mon => ID(mon.species) + mon.level).sort().join();
const by_team = new Map();
for (const [id, trainer] of Object.entries(known)){
    const key = signature(trainer.team);
    if (!by_team.has(key)) by_team.set(key, {id, ...trainer});
}

//  The last four moves by level.
function level_moves(species, level){
    const moves = learned(species).filter(([at]) => at <= level).map(([, move]) => move);
    const last = [];
    for (const move of moves.reverse()) if (!last.includes(move) && last.length < 4) last.push(move);
    return last.reverse();
}

//  [[level, move]] of the remakes, by level; what a species learns when it evolves is at 0.
const cache = new Map();
function learned(species){
    const id = ID(species);
    if (cache.has(id)) return cache.get(id);
    const list = [];
    const set = dex.data.Learnsets[id];
    for (const [move, sources] of Object.entries((set && set.learnset) || {})){
        for (const source of sources){
            const m = /^8L(\d+)$/.exec(source);
            if (m) list.push([Number(m[1]), move]);
        }
    }
    list.sort((a, b) => a[0] - b[0]);
    cache.set(id, list);
    return list;
}

function diamond_mon(species, level){
    return {species: dex.species.get(ID(species)).name, level, moves: level_moves(species, level), nature: 'Hardy',
        evs: [0, 0, 0, 0, 0, 0], ivs: [10, 10, 10, 10, 10, 10]};
}

const STARTERS = ['turtwig', 'grotle', 'torterra', 'chimchar', 'monferno', 'infernape', 'piplup', 'prinplup', 'empoleon'];

function rival_team(trainer, checkpoint){
    const same = by_team.get(signature(trainer.team));
    if (same) return {team: same.team, source: 'BDSP'};
    let base = known[RIVAL[checkpoint]];
    if (!base){
        //  The same battle of the Chimchar player.
        const shape = trainer.team.map(mon => mon.level).sort().join();
        base = Object.values(known).find(t => /Barry/.test(t.name) && t.team.map(mon => mon.level).sort().join() === shape);
    }
    if (!base) return null;
    //  Who both have keeps the remakes' set; another species takes the level of the one it stands for.
    const ours = trainer.team.map(mon => ID(mon.species));
    const theirs = base.team.map(mon => toID(mon.species));
    if (ours.length !== theirs.length && ours.length < theirs.length - 1) return null;
    const free = theirs.filter(id => !ours.includes(id) && !STARTERS.includes(id));
    const team = [];
    base.team.forEach((mon, i) => {
        const id = theirs[i];
        if (ours.includes(id)){
            team.push(mon);
            return;
        }
        const other = STARTERS.includes(id) ? ours.find(o => STARTERS.includes(o)) :
            ours.find(o => !theirs.includes(o) && !STARTERS.includes(o) && !team.some(m => toID(m.species) === o));
        team.push(other ? {...mon, ability: '', item: '', species: dex.species.get(other).name, moves: level_moves(other, mon.level)} : mon);
    });
    return {team, source: free.length || !ours.some(o => theirs.includes(o) && STARTERS.includes(o)) ? 'BDSP, partly' : 'BDSP'};
}

//  The team of a trainer of the story: {team, source}.
function team_of(trainer, checkpoint){
    if (trainer.class === 'PKMN_TRAINER_BARRY'){
        const team = rival_team(trainer, checkpoint);
        if (team) return team;
    }
    const same = by_team.get(signature(trainer.team));
    if (same) return {team: same.team, source: 'BDSP'};
    return {team: trainer.team.map(mon => diamond_mon(mon.species, mon.level)), source: 'Diamond'};
}

//  The events of a checkpoint in the order of the story: {battle} or {heal}.
function events_of(checkpoint){
    const events = [];
    const walk = node => {
        if (Array.isArray(node)){
            node.forEach(walk);
        }else if (node && typeof node === 'object'){
            if (node.battle && typeof node.battle === 'object') events.push({battle: node.battle});
            if (node.heal === true) events.push({heal: true});
            Object.values(node).forEach(walk);
        }
    };
    walk(checkpoint.steps);
    return events;
}

//  A battle of the story as battle.js fights it, or null for one that is not a trainer's.
function fight_of(battle, checkpoint){
    if (battle.kind === 'legendary'){
        const [species, level] = battle.who.split(' ');
        return {name: battle.who, legend: true, doubles: false, foes: [{name: battle.who, team: [diamond_mon(species, Number(level))]}], source: 'Diamond', prize: 0};
    }
    const trainers = battle.trainers || [];
    if (!trainers.length) return null;
    const teams = trainers.map(t => team_of(t, checkpoint));
    let partner = battle.kind === 'tag' ? PARTNER[checkpoint] : undefined;
    if (checkpoint === '02.03' && battle.kind === 'double') partner = CHERYL;
    const doubles = trainers.length > 1 || partner !== undefined;
    return {
        name: trainers.map(t => title(t)).join(' + '), ids: trainers.map(t => t.id), doubles,
        ally: partner === undefined ? null : known[partner],
        foes: trainers.map((t, i) => ({name: title(t), team: teams[i].team})),
        source: teams.map(t => t.source).find(s => s !== 'BDSP') || 'BDSP',
        prize: trainers.reduce((sum, t) => sum + prize(t), 0),
        boss: trainers.some(t => /LEADER|ELITE|CHAMPION|COMMANDER|BOSS|BARRY/.test(t.class)),
    };
}

function title(trainer){
    const cls = trainer.class.replace('PKMN_TRAINER_', '').toLowerCase().split('_').map(s => s[0].toUpperCase() + s.slice(1)).join(' ');
    const who = {'GALACTIC_BOSS': 'Galactic Boss Cyrus', 'CHAMPION': 'Champion Cynthia', 'PKMN_TRAINER_BARRY': 'Barry'}[trainer.class];
    if (who) return who;
    if (/^LEADER_/.test(trainer.class)) return 'Gym Leader ' + trainer.name;
    if (/^ELITE_FOUR_/.test(trainer.class)) return 'Elite Four ' + trainer.name;
    if (/^COMMANDER_/.test(trainer.class)) return cls;
    return cls + ' ' + trainer.name;
}

module.exports = {team_of, events_of, fight_of, learned, level_moves, ID, known};
