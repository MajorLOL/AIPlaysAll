/*  Writes what the Showdown player (Source/AIPlaysAll/Showdown/) knows of Pokemon Showdown's data:
 *      dex.json    species, moves, items, abilities and types of every generation
 *      sets-N.json the sets that Pokemon of its random teams have, and how often
 *  and the names of the moves, items and abilities for the code (Showdown_Names.h).
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation.
 *
 *  Needs Node.js and a built copy of Pokemon Showdown (MIT, https://github.com/smogon/pokemon-showdown):
 *      git clone --depth 1 https://github.com/smogon/pokemon-showdown
 *      cd pokemon-showdown && npm install && node build
 *      node make_data.js <that folder> <this repository>/SerialPrograms/Source/AIPlaysAll/Resources/showdown \\
 *          <this repository>/SerialPrograms/Source/AIPlaysAll/Showdown/Showdown_Names.h
 */
'use strict';
const fs = require('fs');
const path = require('path');
const child_process = require('child_process');

const showdown = path.resolve(process.argv[2]);
const out = path.resolve(process.argv[3]);
//  How many teams of each generation are made, to see which sets there are.
const TEAMS = 12000;
const {Dex, Teams} = require(path.join(showdown, 'dist', 'sim'));

//  The generations, and Pokemon Champions (rules of its own on top of the ninth).
const TABLES = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10];
const mod_of = table => table === 10 ? 'champions' : 'gen' + table;
const dexes = {};
for (const table of TABLES) dexes[table] = Dex.mod(mod_of(table)).includeData();

const TYPES = ['Normal', 'Fire', 'Water', 'Electric', 'Grass', 'Ice', 'Fighting', 'Poison', 'Ground', 'Flying',
    'Psychic', 'Bug', 'Rock', 'Ghost', 'Dragon', 'Dark', 'Steel', 'Fairy', 'Stellar', '???'];
const BOOSTS = ['atk', 'def', 'spa', 'spd', 'spe', 'accuracy', 'evasion'];
const boosts = b => BOOSTS.map(s => b[s] || 0);

const commit = child_process.execFileSync('git', ['-C', showdown, 'log', '-1', '--format=%h %cs']).toString().trim();

//  What is real in at least one table. (The custom ones, and the Pokemon that fans made, are left out.)
const wanted = thing => thing.exists && !['CAP', 'Custom', 'LGPE', 'Pokestar'].includes(thing.isNonstandard) && thing.num > 0;

function species_line(s){
    return {
        n: s.name,
        t: s.types,
        b: ['hp', 'atk', 'def', 'spa', 'spd', 'spe'].map(k => s.baseStats[k]),
        w: Math.round(s.weightkg * 10),
        a: Object.values(s.abilities),
        ...(s.nfe ? {e: 1} : {}),
        ...(s.baseSpecies !== s.name ? {o: Dex.toID(s.baseSpecies)} : {}),
        ...(s.isMega || s.isPrimal ? {m: 1} : {}),
        ...(s.requiredItem ? {i: Dex.toID(s.requiredItem)} : {}),
        ...(s.gender ? {g: s.gender} : {}),
        ...(s.requiredTeraType ? {r: s.requiredTeraType} : {}),
        ...(s.cosmeticFormes ? {c: s.cosmeticFormes.map(Dex.toID)} : {}),
        ...(s.canGigantamax ? {x: s.canGigantamax} : {}),
    };
}

function effect(h){
    //  What a hit does besides its damage: of a move, of its "self" or of a secondary effect.
    const r = {};
    if (h.boosts) r.b = boosts(h.boosts);
    if (h.status) r.s = h.status;
    if (h.volatileStatus) r.v = Dex.toID(h.volatileStatus);
    if (h.sideCondition) r.c = Dex.toID(h.sideCondition);
    if (h.slotCondition) r.l = Dex.toID(h.slotCondition);
    if (h.weather) r.w = Dex.toID(h.weather);
    if (h.terrain) r.te = Dex.toID(h.terrain);
    if (h.pseudoWeather) r.pw = Dex.toID(h.pseudoWeather);
    return r;
}

function move_line(m){
    const r = {
        n: m.name,
        t: m.type,
        k: {Physical: 0, Special: 1, Status: 2}[m.category],
        p: m.basePower,
        u: m.pp,
        ...(m.accuracy === true ? {} : {a: m.accuracy}),
        ...(m.priority ? {q: m.priority} : {}),
        g: m.target,
        f: Object.keys(m.flags).join(' '),
        ...effect(m),
    };
    if (m.noPPBoosts) r.np = 1;
    if (m.critRatio > 1) r.cr = m.critRatio;
    if (m.critRatio === 0) r.cr = 0;
    if (m.willCrit) r.wc = 1;
    if (m.willCrit === false) r.wc = 0;
    if (m.multihit) r.h = Array.isArray(m.multihit) ? m.multihit : [m.multihit, m.multihit];
    if (m.multiaccuracy) r.ma = 1;
    if (m.drain) r.d = m.drain;
    if (m.recoil) r.r = m.recoil;
    if (m.heal) r.e = m.heal;
    if (m.selfdestruct) r.x = m.selfdestruct === 'always' ? 1 : 2;
    if (m.ohko) r.o = m.ohko === true ? 'any' : m.ohko;
    if (m.damage) r.dm = m.damage;
    if (m.damageCallback) r.dc = 1;
    if (m.basePowerCallback) r.pc = 1;
    if (m.selfSwitch) r.sw = m.selfSwitch === true ? 'yes' : m.selfSwitch;
    if (m.forceSwitch) r.fs = 1;
    if (m.hasCrashDamage) r.ch = 1;
    if (m.mindBlownRecoil) r.mb = 1;
    if (m.struggleRecoil) r.sr = 1;
    if (m.stallingMove) r.st = 1;
    if (m.sleepUsable) r.su = 1;
    if (m.thawsTarget) r.th = 1;
    if (m.breaksProtect) r.bp = 1;
    if (m.ignoreAbility) r.ia = 1;
    if (m.ignoreDefensive) r.id = 1;
    if (m.ignoreEvasion) r.ie = 1;
    if (m.ignoreImmunity) r.ii = m.ignoreImmunity === true ? 1 : Object.keys(m.ignoreImmunity);
    if (m.overrideOffensiveStat) r.oo = m.overrideOffensiveStat;
    if (m.overrideOffensivePokemon) r.op = 1;
    if (m.overrideDefensiveStat) r.od = m.overrideDefensiveStat;
    if (m.hasSheerForce) r.sf = 1;
    if (m.isZ) r.z = 1;
    if (m.isMax) r.mx = 1;
    if (m.zMove && m.zMove.basePower) r.zp = m.zMove.basePower;
    if (m.zMove && m.zMove.boost) r.zb = boosts(m.zMove.boost);
    if (m.zMove && m.zMove.effect) r.ze = m.zMove.effect;
    if (m.maxMove && m.maxMove.basePower) r.mp = m.maxMove.basePower;
    if (m.self && Object.keys(effect(m.self)).length) r.self = effect(m.self);
    if (m.selfBoost && m.selfBoost.boosts) r.sb = boosts(m.selfBoost.boosts);
    if (m.secondaries){
        r.y = m.secondaries.map(s => ({
            z: s.chance === undefined ? 100 : s.chance,
            ...effect(s),
            ...(s.self ? {self: effect(s.self)} : {}),
            ...(s.onHit ? {h: 1} : {}),
        }));
    }
    return r;
}

function item_line(i){
    return {
        n: i.name,
        ...(i.isBerry ? {b: 1} : {}),
        ...(i.isChoice ? {c: 1} : {}),
        ...(i.megaStone ? {m: Array.isArray(i.megaStone) || typeof i.megaStone === 'string' ? i.megaStone : i.megaStone} : {}),
        ...(i.zMove ? {z: i.zMove === true ? 1 : Dex.toID(i.zMove), zt: i.zMoveType || Dex.moves.get(i.zMoveFrom).type} : {}),
        ...(i.zMoveFrom ? {zf: Dex.toID(i.zMoveFrom)} : {}),
        ...(i.onPlate ? {p: i.onPlate} : {}),
        ...(i.onMemory ? {p: i.onMemory} : {}),
        ...(i.onDrive ? {p: i.onDrive} : {}),
        ...(i.fling ? {f: i.fling.basePower} : {}),
        ...(i.naturalGift ? {ng: [i.naturalGift.basePower, i.naturalGift.type]} : {}),
    };
}

function ability_line(a){
    return {n: a.name, ...(a.flags.breakable ? {b: 1} : {}), ...(a.flags.cantsuppress ? {s: 1} : {})};
}

//  Everything of the newest table, and per older table only what is different from the one after it.
function layers(kind, line){
    const ids = new Set();
    for (const table of TABLES) for (const thing of dexes[table][kind].all()){
        if (wanted(thing) && (thing.gen <= dexes[table].gen)) ids.add(thing.id);
    }
    //  Hidden Power has a move for each type, but they all give the id of the one.
    if (kind === 'moves') for (const type of TYPES){
        const id = 'hiddenpower' + Dex.toID(type);
        if (Dex.moves.get(id).name === 'Hidden Power ' + type) ids.add(id);
    }
    const names = [...ids].sort();
    const result = {ids: names, tables: {}};
    let last = {};
    for (const table of [9, 8, 7, 6, 5, 4, 3, 2, 1, 10]){
        const after = table === 10 ? result.nine : last;
        const now = {};
        const changed = {};
        for (const id of names){
            const thing = dexes[table][kind].get(id);
            //  Nothing: it does not exist there (yet).
            now[id] = thing.exists && thing.gen <= dexes[table].gen ? JSON.stringify(line(thing)) : 'null';
            if (after === undefined || now[id] !== after[id]) changed[id] = JSON.parse(now[id]);
        }
        result.tables[table] = changed;
        if (table === 9) result.nine = now;
        last = now;
    }
    delete result.nine;
    return result;
}

const charts = {};
for (const table of TABLES){
    const dex = dexes[table];
    //  Rows: the attack. 0 nothing, 1 super effective, 2 resisted, 3 immune.
    charts[table] = TYPES.map(attack => TYPES.map(defend => {
        const type = dex.types.get(defend);
        return type.exists ? type.damageTaken[attack] || 0 : 0;
    }).join(''));
}
const natures = {};
for (const n of Dex.natures.all()) natures[n.id] = [BOOSTS.indexOf(n.plus), BOOSTS.indexOf(n.minus)];

const dex = {
    from: 'Pokemon Showdown ' + commit,
    types: TYPES,
    charts,
    natures,
    species: layers('species', species_line),
    moves: layers('moves', move_line),
    items: layers('items', item_line),
    abilities: layers('abilities', ability_line),
};
fs.mkdirSync(out, {recursive: true});
fs.writeFileSync(path.join(out, 'dex.json'), JSON.stringify(dex));


//  The sets. For every species: its lines, the most frequent first:
//      [times seen, level, [moves], ability, item, tera type (or 0), EVs, IVs, nature, gigantamax]
//  An EV or IV list that is the same for all six is one number.
const same = list => list.every(v => v === list[0]) ? list[0] : list;
const STATS = ['hp', 'atk', 'def', 'spa', 'spd', 'spe'];
function set_line(table, s){
    const evs = STATS.map(k => s.evs ? s.evs[k] || 0 : 0);
    const points = table === 10 ? evs.map(v => v ? 8 * v - 4 : 0) : evs;
    return JSON.stringify([
        s.level || 100, s.moves.map(Dex.toID).sort(), Dex.toID(s.ability), Dex.toID(s.item), s.teraType || 0,
        same(points), same(STATS.map(k => s.ivs && s.ivs[k] !== undefined ? s.ivs[k] : 31)),
        Dex.toID(s.nature || 'serious'), s.gigantamax ? 1 : 0,
    ]);
}
function collect(table, make, count){
    const per = {};
    for (let c = 0; c < count; c++) for (const s of make()){
        const id = dexes[table].species.get(s.species).id;
        const line = set_line(table, s);
        const lines = per[id] ??= {};
        lines[line] = (lines[line] || 0) + 1;
    }
    const result = {};
    for (const id of Object.keys(per).sort()){
        const lines = Object.entries(per[id]).sort((a, b) => b[1] - a[1]).slice(0, 48);
        result[id] = lines.map(([line, times]) => [times, ...JSON.parse(line)]);
    }
    return result;
}

//  A file per table: a battle needs one of them.
const sets = {random: {}, usual: {}};
for (const table of TABLES){
    const format = table === 10 ? 'gen9championsrandombattle' : `gen${table}randombattle`;
    const generator = Teams.getGenerator(format);
    sets.random[table] = collect(table, () => generator.getTeam(), table === 1 || table === 2 ? TEAMS / 2 : TEAMS);
}
//  The sets of the Battle Factory: what players use in the tiers. For the formats in which everybody
//  brings a team.
for (const table of [6, 7, 8, 9]){
    const file = path.join(showdown, 'data', 'random-battles', 'gen' + table, 'factory-sets.json');
    const tiers = JSON.parse(fs.readFileSync(file));
    const pick = v => Array.isArray(v) ? v[Math.floor(Math.random() * v.length)] : v;
    const per = [];
    for (const tier of Object.keys(tiers)){
        if (tier === 'LC' || tier === 'Mono') continue;
        for (const id of Object.keys(tiers[tier])){
            const entry = tiers[tier][id];
            for (const set of Array.isArray(entry.sets) ? entry.sets : Object.values(entry.sets)){
                for (let c = 0; c < Math.max(4, (set.weight || 30) / 4); c++){
                    const moves = [];
                    for (const slot of set.moves){
                        const free = [].concat(slot).filter(m => !moves.includes(m));
                        if (free.length) moves.push(pick(free));
                    }
                    per.push([{
                        species: set.species || id, level: 100, moves, ability: pick(set.ability) || dexes[table].species.get(id).abilities[0],
                        item: pick(set.item) || '', teraType: pick(set.teraType || []) , evs: set.evs, ivs: {...{hp: 31, atk: 31, def: 31, spa: 31, spd: 31, spe: 31}, ...set.ivs},
                        nature: pick(set.nature),
                    }]);
                }
            }
        }
    }
    let at = 0;
    sets.usual[table] = collect(table, () => per[at++], per.length);
    for (const id of Object.keys(sets.usual[table])) sets.usual[table][id] = sets.usual[table][id].slice(0, 16);
}
for (const table of TABLES){
    fs.writeFileSync(path.join(out, `sets-${table}.json`), JSON.stringify({
        from: dex.from, random: sets.random[table], usual: sets.usual[table] || {},
    }));
}


//  The names, for the code: the number of each is its place in dex.json.
if (process.argv[4]){
    const KEYWORDS = new Set(['return', 'static']);
    const list = (type, what, ids) => {
        const lines = [''];
        for (const id of ids){
            //  (No C++ name starts with a digit: 10000000voltthunderbolt.)
            const word = (KEYWORDS.has(id) ? id + '_' : /^[0-9]/.test(id) ? 'n' + id : id) + ', ';
            if (lines[lines.length - 1].length + word.length > 112) lines.push('');
            lines[lines.length - 1] += word;
        }
        return `//  ${what}\nenum class ${type} : uint16_t{\n    NONE,\n` +
            lines.map(line => '    ' + line.trimEnd() + '\n').join('') + '};\n';
    };
    fs.writeFileSync(process.argv[4], [
        '/*  AIPlaysAll Pokemon Showdown: the names of the moves, items and abilities\n *\n' +
        ' *  Written by SerialPrograms/Tools/ShowdownData/make_data.js from the data of Pokemon Showdown (MIT, see\n' +
        ' *  CREDITS.md), together with Resources/showdown/: do not change it by hand.\n *\n */\n\n' +
        '#ifndef PokemonAutomation_AIPlaysAll_Showdown_Names_H\n#define PokemonAutomation_AIPlaysAll_Showdown_Names_H\n\n' +
        '#include <stdint.h>\n\nnamespace PokemonAutomation{\nnamespace AIPlaysAll{\nnamespace Showdown{\n\n',
        list('A', 'Abilities', dex.abilities.ids), '\n',
        list('I', 'Items', dex.items.ids), '\n',
        list('M', 'Moves', dex.moves.ids),
        '\n}\n}\n}\n#endif\n',
    ].join('').replace(/\n/g, '\r\n'));
}
console.log(dex.from, fs.readdirSync(out).map(f => f + ' ' + fs.statSync(path.join(out, f)).size).join(', '));
