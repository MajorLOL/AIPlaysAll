/*  Sinnoh Story Generator, battle simulation: the levels of the story
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  For each starter, `careers` players go through the story's battles in order
 *  with the program's own choices. Where too few of them get through a
 *  checkpoint at the first try, the lead is trained in the grass before it, until
 *  enough do. Whoever loses starts the checkpoint again from its save, as the program does.
 *
 *      SHOWDOWN=<package> node plan.js <story.<starter>.json> <wild.json> [careers] > plan.<starter>.json
 *
 *  LEGEND=Palkia plays Shining Pearl. KEPT=<file> keeps the players at the start of
 *  each checkpoint there, and FROM=<checkpoint> goes on with those of a run before.
 *
 */
'use strict';
const fs = require('fs');
const teams = require('./teams.js');
const career = require('./career.js');
const policy = require('./policy.js');
const {dex} = require('./showdown.js');
const PREPARE = require('./prepare.js');

//  A level must win at least this part of the tries. The program tries a checkpoint
//  three times before it starts over, and one of three is won in more than 95 %.
const ENOUGH = 0.64;
//  Above it the level that takes the least time: a lost try costs what so many
//  wild battles do (one takes about half a minute).
const RETRY = 25, RETRY_SAVED = 14;

const [, , story_file, wild_file, count = '60'] = process.argv;
const story = JSON.parse(fs.readFileSync(story_file));
const wild_tables = JSON.parse(fs.readFileSync(wild_file));
const COUNT = Number(count);

const PRICE = {revive: 1500, 'x-attack': 500, 'x-sp-atk': 350, 'x-speed': 350, 'x-defense': 550, 'x-sp-def': 350};
for (const {item, price} of policy.MEDICINE) PRICE[item] = price;

const median = list => list.slice().sort((a, b) => a - b)[list.length >> 1];
const seed_of = (state, number, attempt) => state.seed * 7919 + number * 104729 + attempt * 1299709;

//  A wild table as a list to draw from.
function draw_list(map){
    const table = wild_tables[map];
    if (!table) throw new Error('no wild Pokemon on ' + map);
    return table.land.flatMap(([species, level, part]) => Array(part).fill({species: dex.species.get(teams.ID(species)).name, level}));
}

//  Up to so many of each, as far as the money goes.
function shop(state, list){
    for (const [item, want] of Object.entries(list || {})){
        while ((state.bag[item] || 0) < want && state.money >= PRICE[item]){
            state.bag[item] = (state.bag[item] || 0) + 1;
            state.money -= PRICE[item];
        }
    }
}

//  What comes before the battles of a checkpoint: shopping, TMs, the grass.
function prepare(state, setting, level, rand){
    if (setting.buys_tm && setting.buys_tm[story.starter]) state.money -= setting.buys_tm[story.starter];
    shop(state, setting.x_shop);
    shop(state, setting.shop);
    if (setting.lead) career.lead_with(state, setting.lead);
    for (const {move, only} of setting.teach || []) if (!only || only === story.starter) career.teach(state, move);
    if (level) career.train(state, level, setting.wild, rand);
}

//  The battles and rests of a checkpoint: the name of the battle that was lost, or null.
function battles(state, events, rand){
    for (const event of events){
        if (event.heal){
            career.heal(state.team);
        }else if (!career.play(state, event.fight, [rand(65536), rand(65536), rand(65536), rand(65536)]).won){
            return event.fight.name;
        }
    }
    return null;
}

//  A checkpoint, from save to save until it is won: `parts` are what lies between two saves.
//  Returns {state, tries, wins: per part} or no state when it never got through.
function through(state, parts, setting, level, number, limit){
    const tries = parts.map(() => 0), wins = parts.map(() => 0), lost = [];
    let from = state;
    for (let k = 0; k < parts.length; k++){
        let done = null;
        for (let t = 0; t < limit && !done; t++){
            const copy = career.copy(from);
            const rand = career.random(seed_of(state, number * 16 + k, t));
            if (k === 0) prepare(copy, setting, level, rand);
            tries[k]++;
            const name = battles(copy, parts[k], rand);
            if (name === null){
                done = copy;
                wins[k]++;
            }else{
                lost.push(name);
            }
        }
        if (!done) return {state: null, tries, wins, lost};
        from = done;
    }
    return {state: from, tries, wins, lost};
}

function run(){
    let careers = Array.from({length: COUNT}, (_, i) => career.new_career(story.starter, i + 1));
    const rows = [];
    const kept = process.env.FROM ? JSON.parse(fs.readFileSync(process.env.KEPT)) : {};
    if (process.env.FROM) careers = kept[process.env.FROM];
    let started = !process.env.FROM;
    story.checkpoints.forEach((checkpoint, number) => {
        const id = checkpoint.id;
        started = started || id === process.env.FROM;
        if (!started || (process.env.TO && id > process.env.TO)) return;
        if (process.env.KEPT && !process.env.FROM){
            kept[id] = careers;
            fs.writeFileSync(process.env.KEPT, JSON.stringify(kept));
        }
        const setting = {...(PREPARE[id] || {})};
        for (const key of ['setup', 'x_shop']) if (setting[key]) setting[key] = setting[key][story.starter];
        const events = teams.events_of(checkpoint).map(event =>
            event.heal ? event : {fight: teams.fight_of(event.battle, id)}).filter(event => event.heal || event.fight);
        let boss_next = false;
        for (const event of events.slice().reverse()){
            if (event.heal){
                boss_next = false;
                continue;
            }
            event.fight.boss_next = boss_next;
            boss_next = boss_next || event.fight.boss;
            if (event.fight.boss) event.fight.setup = setting.setup;
        }
        const parts = [[]];
        for (const event of events){
            if (setting.saves && event.fight && parts[parts.length - 1].some(e => e.fight)) parts.push([]);
            parts[parts.length - 1].push(event);
        }
        if (setting.map) setting.wild = draw_list(setting.map);
        if (setting.catches) careers.forEach(state => state.team.push(career.make_mon(...setting.catches, career.random(state.seed), false)));
        if (setting.battles) careers.forEach(state => career.train(state, 0, setting.wild, career.random(state.seed), null, setting.battles));
        const until = (setting.until || {})[story.starter];
        if (until) careers.forEach(state => career.train(state, until, setting.wild, career.random(state.seed)));
        const fights = events.filter(event => event.fight);
        if (!fights.length && !setting.lead && !setting.teach) return;

        //  The part of the tries that a level wins: the worst of the parts.
        const measured = new Map();
        const measure = level => {
            if (measured.has(level)) return measured.get(level);
            const tries = parts.map(() => 0), wins = parts.map(() => 0), lost = {};
            let never = 0;
            careers.forEach((state, i) => {
                if (i >= 24 && Math.min(...wins.map((w, k) => tries[k] ? w / tries[k] : 0)) < ENOUGH - 0.25) return;
                for (let again = 0; again < (setting.saves ? 1 : 2); again++){
                    const result = through(state, parts, setting, level, number + again * 500, setting.saves ? 6 : 1);
                    parts.forEach((_, k) => { tries[k] += result.tries[k]; wins[k] += result.wins[k]; });
                    for (const name of result.lost) lost[name] = (lost[name] || 0) + 1;
                    if (!result.state) never++;
                }
            });
            const chances = parts.map((_, k) => tries[k] ? wins[k] / tries[k] : 0);
            const result = {chance: Math.min(...chances), chances, lost, never};
            measured.set(level, result);
            return result;
        };
        const cost = level => {
            const copies = careers.map(career.copy);
            copies.forEach(state => prepare(state, setting, level, career.random(seed_of(state, number * 16, 0))));
            return copies.reduce((sum, state, i) => sum + state.trained - careers[i].trained, 0) / COUNT;
        };
        //  The lowest level that wins `goal`, from `low` (which does not).
        const lowest = (goal, low) => {
            let high = low + 2;
            while (measure(high).chance < goal && high < 100){ low = high; high = Math.min(100, high + 4); }
            while (high - low > 1){
                const middle = (low + high) >> 1;
                if (measure(middle).chance >= goal) high = middle;
                else low = middle;
            }
            return high;
        };
        const led = setting.lead ? careers.map(state => state.team[setting.lead] || state.team[0]) : careers.map(state => state.team[0]);
        const entry = median(led.map(mon => mon.level));
        let level = 0;
        if (fights.length && setting.wild && measure(0).chance < 0.99){
            //  Wild battles, and what the lost tries take.
            const time = at => cost(at) + (setting.saves ? RETRY_SAVED : RETRY) *
                measure(at).chances.reduce((sum, chance) => sum + 1 / chance - 1, 0);
            if (measure(0).chance < ENOUGH) level = lowest(ENOUGH, entry);
            for (let more = level || entry + 1; more <= Math.min(100, (level || entry) + 5); more++){
                if (level !== more && measure(more).chance >= ENOUGH && time(more) < time(level)) level = more;
            }
        }
        const result = measure(level);
        const wild_battles = Math.round(cost(level));
        let failed = 0;
        const ends = careers.map(state => through(state, parts, setting, level, number + 1000, 60).state);
        const got_through = ends.filter(state => state);
        careers = careers.map((state, i) => {
            if (ends[i]) return ends[i];
            //  Never got through: on as another one that did, so that the rest can be seen.
            failed++;
            const copy = career.copy(got_through.length ? got_through[i % got_through.length] : state);
            copy.seed = state.seed;
            if (!got_through.length){
                prepare(copy, setting, level, career.random(state.seed));
                career.heal(copy.team);
            }
            return copy;
        });
        const lead = careers[0].team[0];
        const row = {
            id, entry, level, chance: Number(result.chance.toFixed(3)), chances: result.chances.map(x => Number(x.toFixed(2))),
            untrained: Number(measure(0).chance.toFixed(2)), battles: wild_battles, map: level ? setting.map : undefined, at: level ? setting.at || id : undefined,
            shop: {...setting.shop, ...setting.x_shop}, teach: (setting.teach || []).filter(t => !t.only || t.only === story.starter).map(t => t.move),
            lead: setting.lead, saves: setting.saves,
            money: Math.min(...careers.map(state => state.money)), lost: result.lost, failed,
            fights: fights.map(event => event.fight).filter(fight => fight.boss || fight.legend).map(fight => ({name: fight.name, source: fight.source,
                team: fight.foes.map(foe => foe.team.map(mon => mon.species + ' ' + mon.level).join(', ')).join('; ')})),
            after: median(careers.map(state => state.team[0].level)), species: lead.species, moves: lead.moves.map(move => move.id),
            others: careers[0].team.slice(1).map((mon, i) => mon.species + ' ' + median(careers.map(state => state.team[i + 1].level))),
        };
        rows.push(row);
        const left = Object.entries(careers[0].bag).filter(([, n]) => n > 0).map(([item, n]) => item + ' ' + n).join(', ');
        process.stderr.write(`${story.starter} ${id} ${entry}${level ? ' -> ' + level + ' (' + wild_battles + ' battles)' : ''}: ${row.chances.join(' ')} (untrained ${row.untrained}), after ${row.after} ${row.species} [${row.moves}] + ${row.others.join(', ')}; money ${row.money}; ${left}${failed ? '; NEVER ' + failed : ''}${Object.keys(result.lost).length ? '; lost ' + JSON.stringify(result.lost) : ''}\n`);
    });
    process.stderr.write(`${story.starter}: ${rows.reduce((sum, row) => sum + row.battles, 0)} wild battles\n`);
    process.stdout.write(JSON.stringify({starter: story.starter, legend: process.env.LEGEND || 'Dialga', careers: COUNT, rows}, null, 1) + '\n');
}
run();
