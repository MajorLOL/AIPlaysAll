/*  Sinnoh Story Generator, battle simulation: Pokemon Showdown
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The battles are fought by Pokemon Showdown (MIT, https://github.com/smogon/pokemon-showdown),
 *  which knows the rules, moves and learnsets of Brilliant Diamond and Shining Pearl
 *  ("gen8bdsp"). SHOWDOWN is the folder of its npm package, version 0.11.11:
 *      npm pack pokemon-showdown@0.11.11 && tar xzf pokemon-showdown-0.11.11.tgz
 *      cd package && npm install --omit=dev --ignore-scripts
 *
 */
'use strict';
const path = require('path');
const folder = path.resolve(process.env.SHOWDOWN || 'package');
const {Battle, Dex, toID} = require(path.join(folder, 'dist', 'sim'));
module.exports = {Battle, Dex, toID: toID || Dex.toID, dex: Dex.mod('gen8bdsp')};
