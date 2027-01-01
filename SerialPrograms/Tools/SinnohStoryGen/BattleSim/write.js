/*  Sinnoh Story Generator, battle simulation: the tables of the program
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Writes what the program needs of this folder, and the cases that hold its
 *  rules to the simulation's (policy.js):
 *      <Source>/PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryTeamTables.h
 *      <Source>/PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryTeamCases.h
 *  and the levels as a table for the documentation, on the standard output.
 *
 *      SHOWDOWN=<package> node write.js <folder of story.<starter>.json> <folder of plans> <Source>
 *
 *  Plans: plan.<starter>.json (Brilliant Diamond) and plan.<starter>.palkia.json
 *  (Shining Pearl, from the checkpoint on where the two differ). The program does not know which
 *  one it plays, so the higher level counts.
 *
 */
'use strict';
const fs = require('fs');
const path = require('path');
const policy = require('./policy.js');
const teams = require('./teams.js');
const PREPARE = require('./prepare.js');
const {random} = require('./career.js');
const {dex, toID} = policy;

const [, , story_folder, plan_folder, source_folder] = process.argv;
const STARTERS = ['turtwig', 'chimchar', 'piplup'];
const LINES = {
    turtwig: [['Turtwig', 1], ['Grotle', 18], ['Torterra', 32]],
    chimchar: [['Chimchar', 1], ['Monferno', 14], ['Infernape', 36]],
    piplup: [['Piplup', 1], ['Prinplup', 16], ['Empoleon', 36]],
    dialga: [['Dialga', 1]],
    palkia: [['Palkia', 1]],
    ponyta: [['Ponyta', 1], ['Rapidash', 40]],
};
//  What the early rows of the program may meet on a move menu besides.
const MORE_MOVES = ['pound', 'tackle', 'scratch', 'quickattack', 'headbutt', 'watergun', 'bubble', 'bubblebeam', 'ember', 'flamewheel',
    'machpunch', 'absorb', 'leafage', 'razorleaf', 'bite', 'thundershock', 'spark', 'peck', 'pluck', 'wingattack', 'metalclaw', 'growl',
    'leer', 'tailwhip', 'withdraw', 'taunt', 'charm', 'charge', 'babydolleyes', 'curse'];

const MOST_BOOSTS = Math.max(...Object.values(PREPARE).flatMap(setting => Object.values(setting.setup || {}).map(list => list.length)));

const story = Object.fromEntries(STARTERS.map(s => [s, JSON.parse(fs.readFileSync(path.join(story_folder, `story.${s}.json`)))]));
const plan = Object.fromEntries(STARTERS.map(s => [s, JSON.parse(fs.readFileSync(path.join(plan_folder, `plan.${s}.json`)))]));

const palkia = Object.fromEntries(STARTERS.map(s => [s, JSON.parse(fs.readFileSync(path.join(plan_folder, `plan.${s}.palkia.json`)))]));

const slug = name => name.toLowerCase().replace(/['.]/g, '').replace(/[^a-z0-9]+/g, '-');
const move_slug = id => slug(dex.moves.get(id).name);
const text = s => JSON.stringify(s);
const bool = b => b ? 'true' : 'false';
const real = value => Number.isInteger(value) ? value + '.0' : String(value);


//  Who can stand against us.
const species = new Map();
const use = name => {
    const s = dex.species.get(name);
    if (!s.exists) throw new Error('no species ' + name);
    species.set(slug(s.name), s);
    return slug(s.name);
};
const trainers = new Map();
const rivals = new Map();       //  id -> the ids of the same battle by starter
for (const starter of STARTERS){
    story[starter].checkpoints.forEach((checkpoint, number) => {
        const events = teams.events_of(checkpoint).filter(e => e.battle);
        events.forEach((event, at) => {
            for (const trainer of event.battle.trainers || []){
                const {team, source} = teams.team_of(trainer, checkpoint.id);
                const fight = teams.fight_of({...event.battle, trainers: [trainer], kind: 'trainer'}, checkpoint.id);
                //  By name only those who count.
                const name = fight.boss ? fight.name : fight.name.split(' ').slice(0, -1).join(' ') || fight.name;
                trainers.set(trainer.id, {id: trainer.id, name, source, boss: fight.boss,
                    team: team.map(mon => ({slug: use(mon.species), level: mon.level, immune: policy.foe_kind(mon.species, mon.ability).immune}))});
                if (trainer.class === 'PKMN_TRAINER_BARRY'){
                    const same = STARTERS.map(s => teams.events_of(story[s].checkpoints[number]).filter(e => e.battle)[at].battle.trainers[0].id);
                    rivals.set(trainer.id, same);
                }
            }
        });
    });
}
for (const table of Object.values(JSON.parse(fs.readFileSync(path.join(__dirname, 'wild.json'))))) for (const [name] of table.land) use(teams.ID(name));
use('Dialga');
use('Palkia');

//  Every move that ours can have.
const moves = new Set(MORE_MOVES);
for (const [name] of [...Object.values(LINES).flat(), ['Bidoof'], ['Bibarel']]){
    for (const [id, sources] of Object.entries(dex.data.Learnsets[toID(name)].learnset)) if (sources.some(source => /^8[LM]/.test(source))) moves.add(id);
}

const out = [];
out.push(`/*  BDSP AutoStory - Team tables
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Written by SerialPrograms/Tools/SinnohStoryGen/BattleSim/write.js: not to be
 *  changed by hand.
 *
 *  Species and moves: Pokemon Showdown (MIT). The teams of the trainers: "BDSP"
 *  from dayfine's notes of a run of Brilliant Diamond (PokemonSimulation, MIT),
 *  "Diamond" from the decompilation of Pokemon Diamond, which the remakes mostly
 *  follow; "BDSP, partly" has some of both. The levels to train to come out of
 *  the simulation of the battles.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryTeamTables_H
#define PokemonAutomation_PokemonBDSP_AutoStoryTeamTables_H

#include <string_view>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{
namespace AutoStoryTables{


inline constexpr std::string_view TYPES[] = {
    ${policy.TYPES.map(text).join(', ').replace(/((?:"[a-z]+", ){9})/g, '$1\n    ').replace(/ +\n/g, '\n')},
};
//  Attack (row) against a type: 0, 1 for a half, 2, or 4 for twice.
inline constexpr std::string_view TYPE_CHART[] = {
${policy.TYPES.map(a => `    "${policy.TYPES.map(d => policy.type_factor(a, {types: [d], immune: ''}) * 2).join('')}",    //  ${a}`).join('\n')}
};

struct Species{
    std::string_view slug;
    std::string_view type1;
    std::string_view type2;
    std::string_view immune;    //  Through its first ability
    int defense;
    int special_defense;
    int weight_power;           //  Of Grass Knot
};
inline constexpr Species SPECIES[] = {`);
for (const name of [...species.keys()].sort()){
    const kind = policy.foe_kind(species.get(name).name);
    out.push(`    {${[text(name), text(kind.types[0]), text(kind.types[1] || ''), text(kind.immune), kind.def, kind.spd, kind.knot].join(', ')}},`);
}
out.push(`};

//  "worth": the power with the accuracy, and what it costs us; 0 is never used.
struct Move{
    std::string_view slug;
    std::string_view type;
    bool physical;
    double worth;
    int pp;
    int weight_base;            //  The power that "worth" takes, of a move that goes by the foe's weight
};
inline constexpr Move MOVES[] = {`);
const BY_WEIGHT = ['grassknot', 'lowkick'];
for (const id of [...moves].sort((a, b) => move_slug(a) < move_slug(b) ? -1 : 1)){
    const move = dex.moves.get(id);
    out.push(`    {${[text(move_slug(id)), text(move.type.toLowerCase()), bool(move.category === 'Physical'), real(policy.worth(id)), move.pp, BY_WEIGHT.includes(id) ? policy.POWER[id] : 0].join(', ')}},`);
}
out.push(`};

//  Ours, by line and the level from which it has that form.
struct Own{
    std::string_view line;
    int level;
    std::string_view slug;
    std::string_view type1;
    std::string_view type2;
    int hp;
    int attack;
    int special_attack;
};
inline constexpr Own OWN[] = {`);
for (const [line, forms] of Object.entries(LINES)){
    for (const [name, level] of forms){
        const s = dex.species.get(name);
        out.push(`    {${[text(line), level, text(slug(name)), text(s.types[0].toLowerCase()), text((s.types[1] || '').toLowerCase()), s.baseStats.hp, s.baseStats.atk, s.baseStats.spa].join(', ')}},`);
    }
}
out.push(`};

//  The moves that each line keeps, the best first.
struct Keep{
    std::string_view line;
    std::string_view move;
};
inline constexpr Keep KEEP[] = {`);
for (const line of Object.keys(LINES)) for (const id of policy.KEEP[line]) out.push(`    {${text(line)}, ${text(move_slug(id))}},`);
out.push(`};

//  A trainer of the story by the number in Pokemon Diamond; the team is
//  \`members\` of MEMBERS from \`first\` on.
struct Trainer{
    int id;
    std::string_view name;
    std::string_view source;
    bool boss;
    int first;
    int members;
};
struct Member{
    std::string_view species;
    int level;
    std::string_view immune;    //  Through its ability
};
inline constexpr Trainer TRAINERS[] = {`);
const members = [];
for (const trainer of [...trainers.values()].sort((a, b) => a.id - b.id)){
    out.push(`    {${[trainer.id, text(trainer.name), text(trainer.source), bool(trainer.boss), members.length, trainer.team.length].join(', ')}},`);
    members.push(...trainer.team);
}
out.push(`};
inline constexpr Member MEMBERS[] = {`);
for (const mon of members) out.push(`    {${text(mon.slug)}, ${mon.level}, ${text(mon.immune)}},`);
out.push(`};

//  Barry's battles: who he is when ours is Turtwig, Chimchar or Piplup.
struct Rival{
    int turtwig;
    int chimchar;
    int piplup;
};
inline constexpr Rival RIVALS[] = {`);
for (const ids of [...new Map([...rivals.values()].map(ids => [ids.join(), ids])).values()]) out.push(`    {${ids.join(', ')}},`);
out.push(`};

//  The level of the lead before the battles of a checkpoint, by starter; 0: as it comes.
struct TrainLevel{
    std::string_view checkpoint;
    int turtwig;
    int chimchar;
    int piplup;
};
inline constexpr TrainLevel TRAIN_LEVELS[] = {`);
const row_of = (starter, id, plans = plan) => plans[starter].rows.find(row => row.id === id);
const ids = story.chimchar.checkpoints.map(checkpoint => checkpoint.id);
for (const id of ids){
    //  At the start of this checkpoint, for its own battles or for later ones ("at").
    const levels = STARTERS.map(s => Math.max(0, ...[...plan[s].rows, ...palkia[s].rows]
        .filter(row => row.level && row.at === id).map(row => row.level)));
    if (id >= '02.' && levels.some(level => level)) out.push(`    {${text(id)}, ${levels.join(', ')}},`);
}
out.push(`};

//  The battle items that the lead gets in the battles that count, in that order; "": none.
struct Boosts{
    std::string_view checkpoint;
    std::string_view turtwig[${MOST_BOOSTS}];
    std::string_view chimchar[${MOST_BOOSTS}];
    std::string_view piplup[${MOST_BOOSTS}];
};
inline constexpr Boosts BOOSTS[] = {`);
for (const id of ids){
    const setup = (PREPARE[id] || {}).setup;
    if (setup) out.push(`    {${text(id)}, ${STARTERS.map(s => `{${setup[s.toUpperCase()].map(text).join(', ')}}`).join(', ')}},`);
}
out.push(`};

//  Of what a shop is asked for, the items that only some starters want: how many to have, by
//  starter; 0: none.
struct ItemNeed{
    std::string_view checkpoint;
    std::string_view item;
    int turtwig;
    int chimchar;
    int piplup;
};
inline constexpr ItemNeed ITEM_NEEDS[] = {`);
for (const id of ids){
    const need = STARTERS.map(s => ((PREPARE[id] || {}).x_shop || {})[s.toUpperCase()] || {});
    for (const item of [...new Set(need.flatMap(Object.keys))].sort()) out.push(`    {${[text(id), text(item), ...need.map(n => n[item] || 0)].join(', ')}},`);
}
out.push(`};

//  Who is caught before the training of a checkpoint and leads its battles, by starter; "": nobody.
struct Recruit{
    std::string_view checkpoint;
    std::string_view turtwig;
    std::string_view chimchar;
    std::string_view piplup;
};
inline constexpr Recruit RECRUITS[] = {`);
for (const id of ids){
    const recruit = (PREPARE[id] || {}).recruit;
    if (recruit) out.push(`    {${[id, ...STARTERS.map(s => (recruit[s.toUpperCase()] || [''])[0].toLowerCase())].map(text).join(', ')}},`);
}
out.push(`};


}
}
}
}
#endif
`);


//  The cases.
const cases = [];
cases.push(`/*  BDSP AutoStory - Team cases
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Written by SerialPrograms/Tools/SinnohStoryGen/BattleSim/write.js: what the
 *  rules of the simulation (policy.js) answer, for the program's tests.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStoryTeamCases_H
#define PokemonAutomation_PokemonBDSP_AutoStoryTeamCases_H

#include <string_view>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{
namespace AutoStoryTables{


//  Our form ("" for one that we do not know), its moves with their PP, against
//  members of a trainer's team ("trainer", then bits: which of them): the move, from 1.
struct ChooseCase{
    std::string_view own;
    std::string_view moves[4];
    int pp[4];
    int trainer;
    unsigned out;
    int weight;     //  BattleWeight
    int best;
};
inline constexpr ChooseCase CHOOSE_CASES[] = {`);
const rand = random(20261229);
const pick = list => list[rand(list.length)];
const all_trainers = [...trainers.values()].sort((a, b) => a.id - b.id);
const own_forms = Object.entries(LINES).flatMap(([line, forms]) => forms.map(([name]) => [line, name]));
const moves_of = name => Object.entries(dex.data.Learnsets[toID(name)].learnset).filter(([id, sources]) => moves.has(id) && sources.some(s => /^8[LM]/.test(s))).map(([id]) => id).sort();
for (let i = 0; i < 160; i++){
    const [line, name] = pick(own_forms);
    const known = i % 8 !== 7;
    const pool = [...new Set([...moves_of(name), ...policy.KEEP[line].filter(id => moves_of(name).includes(id))])];
    const four = [];
    while (four.length < 4){
        const id = rand(2) ? pick(pool) : pick(policy.KEEP[line]);
        if (!four.includes(id)) four.push(id);
    }
    const pp = four.map(id => rand(6) === 0 ? 0 : 1 + rand(dex.moves.get(id).pp));
    if (pp.every(n => n === 0)) pp[0] = 1;
    const trainer = pick(all_trainers);
    let out_bits = 0;
    while (out_bits === 0) out_bits = rand(1 << trainer.team.length);
    if (rand(3)) out_bits = 1 << rand(trainer.team.length);
    const weight = [policy.BOSS, policy.BOSS_NEXT, policy.ALONE][rand(3)];
    const s = dex.species.get(name);
    const own = known ? {types: s.types.map(t => t.toLowerCase()), atk: s.baseStats.atk, spa: s.baseStats.spa} : null;
    const foes = trainer.team.filter((_, k) => out_bits & (1 << k)).map(mon => ({...policy.foe_kind(species.get(mon.slug).name), immune: mon.immune}));
    const best = policy.choose(four.map((id, k) => ({id, pp: pp[k]})), own, foes, weight) + 1;
    cases.push(`    {${text(known ? slug(name) : '')}, {${four.map(id => text(move_slug(id))).join(', ')}}, {${pp.join(', ')}}, ${trainer.id}, ${out_bits}, ${weight}, ${best}},`);
}
cases.push(`};

//  Four moves and one that can be learned: the move that goes, from 1; 0 keeps them all.
struct ForgetCase{
    std::string_view line;
    std::string_view moves[4];
    std::string_view next;
    int forgets;
};
inline constexpr ForgetCase FORGET_CASES[] = {`);
for (let i = 0; i < 80; i++){
    const [line, name] = pick(own_forms);
    const pool = moves_of(name);
    const five = [];
    while (five.length < 5){
        const id = rand(3) ? pick(policy.KEEP[line]) : pick(pool);
        if (!five.includes(id)) five.push(id);
    }
    cases.push(`    {${text(line)}, {${five.slice(0, 4).map(id => text(move_slug(id))).join(', ')}}, ${text(move_slug(five[4]))}, ${policy.forget(five.slice(0, 4), five[4], name) + 1}},`);
}
cases.push(`};

//  Our HP at the start of the turns of a battle, in percent, and what we do in
//  each: "h" for medicine, "b" for a battle item, "." for a move.
struct CareCase{
    int hp[10];
    std::string_view does;
};
inline constexpr CareCase CARE_CASES[] = {`);
for (let i = 0; i < 60; i++){
    const care = policy.new_care();
    const hp = [];
    let does = '', at = 100;
    const hit = 5 + rand(60), dose = 20 + rand(80);
    for (let turn = 1; turn <= 10; turn++){
        hp.push(at);
        const part = at / 100;
        if (policy.wants_healing(care, part, turn)){
            policy.healed(care, part, turn);
            does += 'h';
            at = Math.min(100, at + dose);
        }else{
            does += policy.wants_boost(care, part) ? 'b' : '.';
        }
        at = Math.max(1, at - (rand(4) ? Math.max(1, hit + rand(11) - 5) : 0));
    }
    cases.push(`    {{${hp.join(', ')}}, ${text(does)}},`);
}
cases.push(`};


}
}
}
}
#endif
`);

const folder = path.join(source_folder, 'PokemonBDSP/Programs/AutoStory/Data');
const crlf = lines => lines.join('\n').replace(/\n+$/, '\n').replace(/\n/g, '\r\n');
fs.writeFileSync(path.join(folder, 'PokemonBDSP_AutoStoryTeamTables.h'), crlf(out));
fs.writeFileSync(path.join(folder, 'PokemonBDSP_AutoStoryTeamCases.h'), crlf(cases));


//  The levels, for the documentation.
const percent = chance => Math.round(chance * 100) + ' %';
const cell = row => {
    if (!row) return '';
    const level = row.level ? `${row.entry} to ${row.level} (${row.battles} battles)` : String(row.entry);
    return `${level}: ${row.chances.map(percent).join(', ')}`;
};
const HEAD = `# The levels for each starter

<!-- Made by write.js (README.md). Do not edit by hand. -->

What the simulation of the battles gave: at which level the lead comes to a checkpoint, to
which level it trains first and in how many wild battles, and how often a try wins
after that, per battle. The program tries a checkpoint three times. 40 players for each starter
and game; nothing of it was played on a console. "Diamond" under *Their team*: the team of
the remakes is not known, so it is the one of Diamond. A checkpoint that is not here needs
no training and has no battle that counts.

`;
const lines = ['| Checkpoint | Who counts | Their team | Turtwig | Chimchar | Piplup |', '|---|---|---|---|---|---|'];
for (const id of ids.filter(id => id >= '02.')){
    const rows = STARTERS.map(s => row_of(s, id));
    const others = STARTERS.map(s => row_of(s, id, palkia));
    const fights = (rows[1] || {}).fights || [];
    if (!fights.length && ![...rows, ...others].some(row => row && row.level)) continue;
    const cells = rows.map((row, i) => cell(row) + (id >= '08.05' && others[i] ? '; Palkia ' + cell(others[i]) : ''));
    lines.push(`| ${id} | ${fights.map(f => f.name).join(', ')} | ${[...new Set(fights.map(f => f.source))].join('; ')} | ${cells.join(' | ')} |`);
}
const total = s => plan[s].rows.reduce((sum, row) => sum + (row.id < '02.' ? 0 : row.battles), 0);
const total_palkia = s => plan[s].rows.reduce((sum, row) => sum + (row.id < '02.' || row_of(s, row.id, palkia) ? 0 : row.battles), 0) +
    palkia[s].rows.reduce((sum, row) => sum + row.battles, 0);
lines.push(`| | Wild battles in all | | ${STARTERS.map(s => `${total(s)}; Palkia ${total_palkia(s)}`).join(' | ')} |`);
process.stdout.write(HEAD + lines.join('\n') + '\n');
