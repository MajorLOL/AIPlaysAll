/*  Sinnoh Story Generator, battle simulation: what comes before the battles
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Per checkpoint, at its start: what the Poke Mart there is asked to have us
 *  hold, the TMs that are taught, the grass to train in when the battles are not
 *  won often enough, and the battle items that the lead gets in a battle that
 *  counts (Leaders, Commanders, Barry, the League), in that order. "at": the checkpoint
 *  at whose start the training is done instead, since that one starts at a Pokemon
 *  Center: the program saves there after it, so a lost battle does not take the levels.
 *  Tried by hand; "plan.js" finds the levels.
 *
 */
'use strict';

//  The starters attack from the side that they are good at.
const SETUP = {
    CHIMCHAR: ['x-speed', 'x-sp-atk', 'x-sp-atk'],
    TURTWIG: ['x-speed', 'x-attack', 'x-attack'],
    PIPLUP: ['x-speed', 'x-sp-atk', 'x-sp-atk'],
};
//  From Sunyshore City on Dialga or Palkia is the lead.
//  It learns Ice Beam and Thunderbolt from the store's TMs, and Palkia Surf from the ones of Celestic Town.
const LEGEND = {CHIMCHAR: SETUP.PIPLUP, TURTWIG: SETUP.PIPLUP, PIPLUP: SETUP.PIPLUP};
//  The department store of Veilstone City: for so many battles of the starter, and of the legendary Pokemon.
const store = (own, legendary) => {
    const special = {'x-speed': own + legendary, 'x-sp-atk': 2 * (own + legendary)};
    return {CHIMCHAR: special, PIPLUP: special, TURTWIG: {'x-speed': own + legendary, 'x-attack': 2 * own, 'x-sp-atk': 2 * legendary}};
};

module.exports = {
    //  The start of the story is played as it was on a console (dayfine).
    '00.04': {catches: ['Bidoof', 3]},
    '00.04b': {map: 'Route202', battles: 3},
    '01.03b': {map: 'OreburghMine', until: {CHIMCHAR: 14}},

    '02.02': {map: 'Route205South', shop: {'super-potion': 6}},
    '02.03': {map: 'Route205South'},
    '02.04': {map: 'Route211West', shop: {'super-potion': 9}},
    '03.01': {map: 'Route211West', shop: {'super-potion': 8}, teach: [{move: 'grassknot'}]},
    '03.03': {map: 'Route211West', at: '03.02'},
    '03.04': {map: 'Route209', shop: {'super-potion': 8}},
    '03.05': {map: 'Route209'},
    '03.06': {map: 'Route215', shop: {'super-potion': 10}, x_shop: store(1, 0), setup: SETUP, buys_tm: {CHIMCHAR: 3000}},
    '04.01': {map: 'Route215', teach: [{move: 'flamethrower', only: 'CHIMCHAR'}]},
    '04.02': {map: 'Route214', x_shop: store(6, 0), shop: {'super-potion': 12}},
    '04.03': {map: 'Route213', setup: SETUP},
    '04.04': {map: 'Route213'},
    '04.05': {map: 'Route210South'},
    '04.06': {map: 'Route210North'},
    '05.01': {map: 'Route210North', at: '04.06', setup: SETUP, teach: [{move: 'surf', only: 'PIPLUP'}]},
    '06.01': {map: 'Route218', shop: {'hyper-potion': 8}, teach: [{move: 'shadowclaw', only: 'CHIMCHAR'}]},
    '06.02': {map: 'Route218', setup: SETUP},
    '07.01': {map: 'Route218', shop: {'hyper-potion': 10}, setup: SETUP, teach: [{move: 'flashcannon', only: 'PIPLUP'}]},
    '07.02': {},
    '07.03': {},
    '07.04': {map: 'AcuityLakefront', shop: {'hyper-potion': 10}, setup: SETUP},
    '08.01': {},
    '08.02': {map: 'Route214', x_shop: store(3, 7), shop: {'hyper-potion': 12}, setup: SETUP, buys_tm: {CHIMCHAR: 6000, TURTWIG: 6000, PIPLUP: 6000}},
    '08.03': {},
    '08.04': {map: 'AcuityLakefront', at: '07.04', setup: SETUP},
    '08.05': {lead: 2, map: 'Route222'},
    '08.06': {map: 'Route222', shop: {'hyper-potion': 12}, setup: LEGEND, teach: [{move: 'icebeam'}, {move: 'thunderbolt'}, {move: 'surf'}]},
    '09.01': {map: 'Route222', shop: {'full-restore': 16}},
    '09.02': {map: 'VictoryRoad1F'},
    '09.03': {map: 'VictoryRoad1F', at: '09.02', setup: LEGEND},
    //  Saved before each of the five.
    '09.04': {map: 'VictoryRoad1F', at: '09.02', shop: {revive: 3, 'full-restore': 25}, setup: LEGEND, saves: true},
};
