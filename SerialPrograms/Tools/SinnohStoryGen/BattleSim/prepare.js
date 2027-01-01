/*  Sinnoh Story Generator, battle simulation: what comes before the battles
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Per checkpoint, at its start, in this order:
 *      recruit     who is caught there, [species, level]: it joins the party
 *      order       who goes first then ("starter", "recruit", "legend", and "first" of the catching lesson)
 *      buys_tm     the money for the TMs that "teach" wants from the store
 *      x_shop      what to hold of the battle items (and Poke Balls), for this starter
 *      shop        what to hold of the medicine, for all three
 *      teach       the TMs that the lead learns
 *      map         the grass to train in when the battles are not won often enough
 *      at          the checkpoint at whose start that training is done instead, since that
 *                  one starts at a Pokemon Center: the program saves there after it, so a
 *                  lost battle does not take the levels
 *      setup       the battle items that the lead gets in a battle that counts (Leaders,
 *                  Commanders, Barry, the League), in that order
 *      after       who goes first when the checkpoint is done
 *      saves       it saves before each battle that counts
 *      catches, battles, until, keeps: only the start of the story, which is played as it
 *                  was on a console. With "keeps" a lost battle keeps its experience.
 *  Tried by hand; "plan.js" finds the levels. The program's tables are written from this
 *  ("write.js"); the trips to the shops and the grass are in ../Source/PlanTeam.h.
 *
 */
'use strict';

//  The battle items that win each of these battles most often, worked out with TUNE of plan.js.
//  X Attack (A), X Defense (D), X Sp. Atk (S), X Sp. Def (P) and X Speed (V).
const A = 'x-attack', D = 'x-defense', S = 'x-sp-atk', P = 'x-sp-def', V = 'x-speed';
const SETUP = {
    '03.06': {CHIMCHAR: [D, D], TURTWIG: [], PIPLUP: [V, S, S]},
    '04.03': {CHIMCHAR: [], TURTWIG: [D], PIPLUP: [V, S]},
    '05.01': {CHIMCHAR: [V, S], TURTWIG: [P, A], PIPLUP: [V, S]},
    '06.01': {CHIMCHAR: [], TURTWIG: [A], PIPLUP: [V, S]},
    '06.02': {CHIMCHAR: [D, D], TURTWIG: [], PIPLUP: [D]},
    '07.01': {CHIMCHAR: [P, P], TURTWIG: [], PIPLUP: [S, S]},
    '07.04': {CHIMCHAR: [D, S], TURTWIG: [D, D], PIPLUP: [V, S]},
    '08.02': {CHIMCHAR: [], TURTWIG: [V, A], PIPLUP: [S]},
    '08.04': {CHIMCHAR: [D], TURTWIG: [D, A], PIPLUP: [D, S]},
    //  From Sunyshore City on Dialga or Palkia leads, and has the special moves.
    '08.06': {CHIMCHAR: [V, S], TURTWIG: [V, S], PIPLUP: [V, S]},
    '09.03': {CHIMCHAR: [D], TURTWIG: [D], PIPLUP: [D]},
    '09.04': {CHIMCHAR: [V, D, P, S, S], TURTWIG: [V, D, P, S, S], PIPLUP: [V, D, P, S, S]},
};
//  How many battles of a checkpoint get them.
const BATTLES = {'08.02': 2, '09.04': 5};
//  The department store of Veilstone City: what the battles from one checkpoint to another take.
//  (A lost battle gives them back: the save is from before it.)
function items(from, to){
    const out = {};
    for (const starter of ['CHIMCHAR', 'TURTWIG', 'PIPLUP']){
        const need = {};
        for (const [id, setup] of Object.entries(SETUP)){
            if (id < from || id > to) continue;
            for (const item of setup[starter]) need[item] = (need[item] || 0) + (BATTLES[id] || 1);
        }
        out[starter] = need;
    }
    return out;
}

//  Gardenia is no match for a Ponyta from the grass next to the city: where the starter is not
//  strong against her, one is caught and goes first. After her it is the second one.
const PONYTA = ['Ponyta', 13], PONYTA_FIRST = ['recruit', 'starter', 'first'], BALLS = {'poke-ball': 6};

module.exports = {
    //  The start of the story is played as it was on a console (dayfine).
    '00.04': {catches: ['Bidoof', 3]},
    '00.04b': {map: 'Route202', battles: 3},
    //  Barry may win here, and Roark is tried six times: after the second with three battles
    //  in the mine in between.
    '01.01': {keeps: {may_lose: true}},
    '01.03b': {map: 'OreburghMine', until: {CHIMCHAR: 14}},
    '01.04': {map: 'OreburghMine', keeps: {battles: 3}},

    '02.02': {map: 'Route205South', shop: {'super-potion': 6}},
    '02.03': {map: 'Route205South'},
    '02.04': {map: 'Route211West', x_shop: {TURTWIG: BALLS, PIPLUP: BALLS}, shop: {'super-potion': 9},
        recruit: {TURTWIG: PONYTA, PIPLUP: PONYTA}, order: {TURTWIG: PONYTA_FIRST, PIPLUP: PONYTA_FIRST}, after: ['starter', 'recruit', 'first']},
    '03.01': {map: 'Route211West', shop: {'super-potion': 8}, teach: [{move: 'grassknot'}]},
    '03.03': {map: 'Route211West', at: '03.02'},
    '03.04': {map: 'Route209', shop: {'super-potion': 8}},
    '03.05': {map: 'Route209'},
    '03.06': {map: 'Route215', shop: {'super-potion': 10}, x_shop: items('03.06', '04.01'), setup: SETUP['03.06'], buys_tm: {CHIMCHAR: 3000}},
    '04.01': {map: 'Route215', teach: [{move: 'flamethrower', only: 'CHIMCHAR'}]},
    '04.02': {map: 'Route214', x_shop: items('04.02', '08.01'), shop: {'super-potion': 12, revive: 3}},
    '04.03': {map: 'Route213', setup: SETUP['04.03']},
    '04.04': {map: 'Route213'},
    '04.05': {map: 'Route210South'},
    '04.06': {map: 'Route210North'},
    '05.01': {map: 'Route210North', at: '04.06', setup: SETUP['05.01'], teach: [{move: 'surf', only: 'PIPLUP'}]},
    '06.01': {map: 'Route218', shop: {'hyper-potion': 8, revive: 3}, setup: SETUP['06.01'], teach: [{move: 'shadowclaw', only: 'CHIMCHAR'}]},
    '06.02': {map: 'Route218', setup: SETUP['06.02']},
    '07.01': {map: 'Route218', shop: {'hyper-potion': 10, revive: 3}, setup: SETUP['07.01'], teach: [{move: 'flashcannon', only: 'PIPLUP'}]},
    '07.02': {},
    '07.03': {},
    '07.04': {map: 'AcuityLakefront', shop: {'hyper-potion': 10, revive: 3}, setup: SETUP['07.04']},
    '08.01': {},
    '08.02': {map: 'Route214', x_shop: items('08.02', '09.04'), shop: {revive: 3, 'hyper-potion': 8}, setup: SETUP['08.02'], buys_tm: {CHIMCHAR: 6000, TURTWIG: 6000, PIPLUP: 6000}},
    //  The store once more, with what the HQ gave.
    '08.03': {shop: {'hyper-potion': 8, 'max-potion': 8}},
    '08.04': {map: 'AcuityLakefront', at: '07.04', setup: SETUP['08.04'], after: ['legend', 'starter', 'recruit', 'first']},
    '08.05': {map: 'Route222'},
    '08.06': {map: 'Route222', shop: {'hyper-potion': 12}, setup: SETUP['08.06'], teach: [{move: 'icebeam'}, {move: 'thunderbolt'}, {move: 'surf'}]},
    '09.01': {map: 'Route222', shop: {'full-restore': 16}},
    '09.02': {map: 'VictoryRoad1F'},
    '09.03': {map: 'VictoryRoad1F', at: '09.02', setup: SETUP['09.03']},
    //  Saved before each of the five.
    '09.04': {map: 'VictoryRoad1F', at: '09.02', shop: {revive: 3, 'full-restore': 25}, setup: SETUP['09.04'], saves: true},
};
