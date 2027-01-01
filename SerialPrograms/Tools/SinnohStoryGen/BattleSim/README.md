# The battles of the Sinnoh story

A simulation of the battles in the Auto Story of Pokemon Brilliant Diamond and
Shining Pearl. It answers what the maps do not tell: how high the team must be before each
checkpoint, what to buy, which moves to keep, and which battle items to use. The same
players go from the first rival battle to the Champion, with the choices, the money and the
medicine that the program has. Made with it:

- `Source/PokemonBDSP/Programs/AutoStory/Data/PokemonBDSP_AutoStoryTeamTables.h`, the
  program's tables;
- `.../PokemonBDSP_AutoStoryTeamCases.h`, cases that hold the program's choices (which move,
  which one to forget, when to heal) to those of the simulation;
- the levels and the amounts in [../Source/PlanTeam.h](../Source/PlanTeam.h), and the table of
  them for each starter: [levels.md](levels.md).

## What it needs

Node.js, and [Pokemon Showdown](https://github.com/smogon/pokemon-showdown) (MIT), which
knows the rules, moves and learnsets of the remakes (`gen8bdsp`). It is not in this
repository. Version 0.11.11 of its npm package, in a folder of its own:

```
npm pack pokemon-showdown@0.11.11 && tar xzf pokemon-showdown-0.11.11.tgz
cd package && npm install --omit=dev --ignore-scripts
```

## Run it

```
sinnoh_storygen --diamond <pokediamond> --platinum <pokeplatinum> --starter turtwig story-json story.turtwig.json
export SHOWDOWN=<the folder "package">
node plan.js story.turtwig.json wild.json 40 > plan.turtwig.json
node write.js <folder of story.<starter>.json> <folder of the plans> ../../../Source > levels.md
```

`40` is the number of players. `write.js` wants `plan.<starter>.json` of all three
starters, and `plan.<starter>.palkia.json` for Shining Pearl, and prints the levels as a table.
For `plan.js`, in the environment:

| | |
|---|---|
| `LEGEND=Palkia` | Shining Pearl (without it: Dialga) |
| `KEPT=<file>` | Keeps the players at the start of each checkpoint in this file |
| `FROM=<id>` | Goes on from this checkpoint with the players in `KEPT` |
| `TO=<id>` | The last checkpoint |
| `TUNE=<id>,<id>` | Prints how often other battle items win these checkpoints, to choose the ones in `prepare.js` |

A starter takes about ten minutes. The two games are the same up to 08.04, so run Shining Pearl
with `FROM=08.04` and a copy of the file of Brilliant Diamond.

Afterwards, put the levels and the amounts of `ITEM_NEEDS` in `../Source/PlanTeam.h` by hand
and run `gen-plans` and `chapter-guide` again ([../README.md](../README.md)). The
program's tests fail when a plan trains to another level than the table says.

## The files

| File | What |
|---|---|
| `prepare.js` | By hand: shops, TMs, grass, battle items, who is caught and who goes first |
| `keep.js` | By hand: which moves are worth keeping |
| `policy.js` | The program's choices in a battle, for both sides of the cases |
| `battle.js`, `career.js` | One battle; one player with the team, the Bag and the money |
| `teams.js` | Who we fight, and with what |
| `plan.js`, `write.js`, `wild.py` | The levels; the tables of the program; `wild.json` |
| `bdsp-trainers.json` | 105 teams of the remakes, from [dayfine/PokemonSimulation](https://github.com/dayfine/PokemonSimulation) (MIT) |
| `wild.json` | The wild Pokemon of Diamond, from pret/pokediamond |
| `experience.json` | Experience per species, from [PokeAPI](https://github.com/PokeAPI/pokeapi) (BSD 3-Clause) |

## What is estimated

- Where the remakes' team of a trainer is not known, it has Diamond's species and levels with
  the moves that the species learns by level in the remakes. The table of the levels says
  which bosses those are. The prize money is Platinum's.
- The other side takes its strongest move half of the time, and another one otherwise.
- The wild Pokemon are Diamond's. Each player's own Pokemon have another nature and other
  values, drawn by chance.
- A level counts as enough when 64 % of the tries win the checkpoint: the program tries
  three times, so more than 95 % get through. Above that, the level is taken that costs the
  least time, a lost try against the wild battles that prevent it.
- No battle of this has been played on a console with these levels.
