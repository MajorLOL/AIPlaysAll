# Sinnoh Story Generator

`sinnoh_storygen` plays the story of Pokemon Diamond in a model of the game, from
the new game to the Hall of Fame, and writes what the Auto Story of Pokemon
Brilliant Diamond and Shining Pearl needs from it: every walk, person, scene,
battle and question, and the maps. It is to that program what
[FRLGStoryGen](../FRLGStoryGen/README.md) is to the FireRed one.

There is no decompilation of Brilliant Diamond and Shining Pearl. They are
remakes that keep the maps, the people and the story of Diamond and Pearl, so the
tool reads a checkout of [pret/pokediamond](https://github.com/pret/pokediamond)
(revision `b623abe`) and, only for names, of
[pret/pokeplatinum](https://github.com/pret/pokeplatinum) (revision `458f659`).
Neither needs to be built, and nothing of the game (no graphics, no texts of
scenes) is written to the output.

Plain C++20, no Qt and no libraries.

## Build

```
cmake -S SerialPrograms/Tools/SinnohStoryGen -B build-sinnoh -DCMAKE_BUILD_TYPE=Release
cmake --build build-sinnoh --config Release
```

## Commands

Every command starts with `--diamond <pret/pokediamond> --platinum <pret/pokeplatinum>`.
`--starter turtwig|chimchar|piplup` (default: chimchar) changes the rival's teams;
the walks are the same.

| Command | What it does |
|---|---|
| `play [until]` | Plays the story and prints a report per checkpoint. `until`: a chapter (`04`) or a checkpoint (`04.02`). Exit code 1 when a step or a check fails. |
| `story-json <file> [until]` | Writes the story as one JSON file (below) |
| `gen-maps <folder> [map...]` | Writes maps as `pokesim-runtime-map/2`, by default the 155 maps that the story enters |
| `gen-plans <AutoStory folder> [from]` | Writes into the program's folder what it plays, by default from 02.01 on: `StoryData/bdsp-<id>.plan.json`, the maps that are not there yet and `SinnohIndex/sinnoh.json` (the ground of each walk) |
| `chapter-guide <page> <plans folder>` | Writes [docs/BDSP-AUTOSTORY.md](../../../docs/BDSP-AUTOSTORY.md) and its small plans (`docs/images/bdsp-autostory`) |
| `check-maps <folder>` | Compares with the 22 maps that the program already had |
| `explore [until \| -]` | Reads steps from the keyboard, after that checkpoint (`-`: from the new game). To work out a new part: `go`, `warp`, `talk`, `check`, `trigger`, `walk`, `item`, `heal`, `fly`, `look`, `tiles`, `undo` |
| `maps`, `map <map>`, `script <map> <number>`, `check-scripts` | What the decompilation has |

## How it works

| File | What |
|---|---|
| `Decomp`, `Script`, `ScriptTable` | Read the maps, events, trainers, names and the compiled scripts |
| `World*` | The model: walks by the shortest way, trainers who see the player, triggers, warps, ledges, field moves, boulders, the puzzles of the Gyms, and every script instruction the story meets |
| `Story`, `StoryChapter00..09` | The story as steps ("go to", "talk to", "trigger"), split into checkpoints |
| `StoryJson`, `Maps` | The output |
| `Plans`, `PlanTeam` | The checkpoints for the program, with the training and shopping on the way |
| [`../BattleSim`](BattleSim/README.md) | Not C++ and not in the build: the simulation of the battles that gave the levels and the shopping list |
| `Guide` | The page about it: its first half is written by hand there, the list comes from the story |

A step that Diamond's own maps and scripts do not allow stops the run: a door that
is still closed, a tree without Cut and its badge, a script instruction that
the model does not know. Each checkpoint ends where the player can save, and the
checkpoints 00.00 to 01.11 have the ids, the titles and the start tiles of the
program's `StoryData`.

## After a change

Write everything again, from the top folder of the repository:

```
sinnoh_storygen --diamond <pokediamond> --platinum <pokeplatinum> gen-plans SerialPrograms/Source/PokemonBDSP/Programs/AutoStory
sinnoh_storygen --diamond <pokediamond> --platinum <pokeplatinum> chapter-guide docs/BDSP-AUTOSTORY.md docs/images/bdsp-autostory
```

`.github/workflows/sinnoh-storygen.yml` does the same and fails when a file in the
repository is not what the generator writes.

## The JSON

`aiplaysall-sinnoh-story/1`. `maps`: per name in the program the name in Diamond, the
place name (as the banner shows it), and where its tile (0, 0) lies in Diamond's
world. `checkpoints`: `id`, `title`, `start`, `end`, `tiles`, `badges`,
`wild_tiles` (tiles with wild Pokemon walked, per map), `checks` and `steps`.

A step has a `kind` (`enter`, `walk_to_map`, `walk`, `talk`, `check`, `item`,
`trigger`, `heal`, `buy`, `catch`, `fly`, `note`, `save`), `from`, `to`, what it is about
(`to_map`, `object`, `target`, `script`, `what`, `count`, `answers`) and a `path`: what happens,
in order. Every tile is one of the program's map.

| In a path | Means |
|---|---|
| `{"walk":"E5 N3"}` | Steps: 5 east, 3 north |
| `{"jump":"S2"}`, `{"slide":"E4"}`, `{"carried":"W3"}` | Off a ledge; on ice, a spinner or another floor that moves; a scene walks the player |
| `{"push":"W","to":[x,z]}` | A boulder, a punching bag or a tire pushed, or a lift ridden |
| `{"a":{"facing":"north","script":..,"object":..,"at":[x,z],"move":"CUT"}}` | The A button, with the field move that it uses |
| `{"trigger":n,"tile":[x,z]}`, `{"scene":n}` | A scene starts by stepping there, or by itself |
| `{"warp":n,"tile":[x,z],"enter":"N"}`, `{"map":"..","tile":[x,z]}` | Through a warp; the map changes |
| `{"messages":n}`, `{"question":[bank,message],"answer":n}` | Texts in a row; a question and the answer (0: the first choice) |
| `{"battle":{"kind":..,"trainers":[..],"partner":..,"seen_by":true}}` | `trainer`, `double`, `tag`, `first`, `legendary`; `seen_by`: a trainer who saw the player |
| `{"item":"..","count":n}`, `{"heal":true}`, `{"badge":n}`, `{"fly":".."}`, `{"hall_of_fame":true}` | |

## What it takes for granted

- Every battle is won, and the party has the Pokemon it needs. Training, buying
  and catching are only written down (`note`, `buy`, `catch`).
- A field move needs its HM and its badge, as in Diamond; nobody has to know it, as in
  Brilliant Diamond and Shining Pearl.
- Trainers who turn or walk see the player when they could; the program must
  expect a battle on every tile that a trainer can see.
- People who wander stand on their first tile.
- Snowballs in the Gym of Snowpoint City only stop the slide. The lifts of
  Iron Island and the muddy slope of Route 207 (which needs the Bicycle's
  speed) are not modelled; the story does not use them.
- Defog: the fog of Route 210 is walked through.

## Where Brilliant Diamond and Shining Pearl differ

Nothing of the later chapters has been compared with the console yet. Known so far:

- Hidden moves are in the Poketch: `HM01` Cut is TM93 there, `HM04` Strength TM96,
  `HM06` Rock Smash TM98, `HM07` Waterfall TM99, `HM08` Rock Climb TM100.
- The old couple of Floaroma Town (01.11) is only in the remakes.
- The rival's team at the League has other levels: 49, 49, 51, 49, 52 and 55 there, against
  48, 49, 50, 49, 51 and 53 here. The other teams from Galactic HQ on have
  the same levels.
- The player walks freely there, not by tiles: the tiles are where to be, not how
  many presses it takes.

## Pokemon Platinum

The same tool plays Pokemon Platinum (US) from pret/pokeplatinum alone, for the Auto
Story of the DS games, which plays the real game. Every command starts with
`--game platinum --platinum <pret/pokeplatinum>`; `--starter` as above, and
`--hour 0..23` (default: 12) is the clock of the DS for `play` and `explore`.

| Command | What it does |
|---|---|
| `play [until]` | Plays the story and prints a report per checkpoint |
| `ds-story <file>` | Plays it with the three starters and at five hours of the day, and writes one story file (`aiplaysall-ds-story/1`) |
| `replay <file>` | Plays that file in the model, from the file alone, press by press: each checkpoint starts where the one before ends, every battle, question, item and flag is as written, and the last one ends in the Hall of Fame |
| `chapter-guide <page>` | Writes [docs/PLATINUM-AUTOSTORY.md](../../../docs/PLATINUM-AUTOSTORY.md) |
| `battle-data <file>` | Writes the tables of Pokemon, moves and items for the program's battles |
| `check-scripts` | Reads every script of the game, and says what it does not know |
| `explore`, `maps`, `map`, `script` | As above; `explore` also knows `beat`, `boulder`, `lift`, `water`, `bicycle`, `teach`, `shop` and `doors` |

| File | What |
|---|---|
| `GameFacts` | What a game on the DS needs beside maps and scripts: wild Pokemon, shops, prices, machines. Platinum and Diamond each fill it in |
| `Decomp_Platinum`, `Assembler`, `ScriptCommandsPlatinum.inc` | Read Platinum's maps, events, tables and scripts (there as source, not compiled) |
| `World_Platinum`, `World_PlatinumNatives` | Platinum's script instructions, and the puzzles of its Gyms |
| `DistortionWorld`, `World_Distortion` | The Distortion World: platforms, walls and ceilings to walk on, boulders |
| `PlatinumChapter00..10`, `PlatinumStory`, `PlatinumSteps` | The story, and the steps that only the games on the DS have: party, training, shops, moves, medicine |
| `PlatinumLevels` | The level of the starter before each hard fight, per starter |
| `DsStoryJson`, `PlatinumGuide`, `BattleData` | The output, and `replay`; for Diamond and Pearl too |

What it takes for granted, next to the list above:

- A field move needs its badge and a Pokemon of the party that was taught it; Fly is
  not used.
- The money in the file is what the player has for sure: what the trainers on the way pay,
  without those who may be missed, and without what was not bought.
- Giratina is beaten, not caught.
- The starter's machines (`teach_fighter`) may be skipped by the program, so nothing later
  counts on them, and TMs are in no `state`.
- Nothing has been played on a DS yet.

`beat(object)` in a chapter goes up to a trainer beside the way. Nearly all who stand within
some 20 tiles are beaten, for the experience and the money. Counted with the experience of
every battle of the file, the trainings then take this many wild battles (outside of the tool,
with the average of the wild ones there; those not named take none or two):

| Training for | Turtwig | Chimchar | Piplup |
|---|---|---|---|
| Route 203 | 13 | 0 | 0 |
| Gardenia | 28 | 0 | 75 |
| Fantina | 0 | 20 | 0 |
| Spear Pillar | 19 | 0 | 0 |

After a change, from the top folder of the repository:

```
sinnoh_storygen --game platinum --platinum <pokeplatinum> ds-story SerialPrograms/Source/AIPlaysAll/Resources/ds-story/platinum.json
sinnoh_storygen --game platinum --platinum <pokeplatinum> replay SerialPrograms/Source/AIPlaysAll/Resources/ds-story/platinum.json
sinnoh_storygen --game platinum --platinum <pokeplatinum> chapter-guide docs/PLATINUM-AUTOSTORY.md
```

## Pokemon Diamond and Pearl on the DS

The story above is for the remakes. The real Diamond and Pearl (US) have one of their
own, made like Platinum's: a party that learns the field moves, training, shops, money
and medicine, and a save after each of the 113 checkpoints. Every command starts with
`--game diamond-ds` or `--game pearl-ds` and both folders, `--diamond <pret/pokediamond>
--platinum <pret/pokeplatinum>`. The commands are Platinum's. What is different:

| Command | What it does |
|---|---|
| `ds-story <file> like <file>` | Writes only what is not as in the other file, here Pearl's: `"like":"diamond"`, and the checkpoints that replace those with the same `id` |
| `replay <file>` | Reads such a short file together with the one it names, from the same folder |
| `chapter-guide <page>` | Writes [docs/DIAMOND-PEARL-AUTOSTORY.md](../../../docs/DIAMOND-PEARL-AUTOSTORY.md), one page for both |
| `battle-data <file>` | Writes what is not as in Platinum's tables: one move (Hypnosis hits more often), the moves that 79 Pokemon learn by level, and four items that are not there. It compares all the rest, and stops when something else differs |

| File | What |
|---|---|
| `Decomp_Diamond` | Reads the wild Pokemon, shops, prices, machines and hidden items, each of its own version |
| `DiamondChapter00..10`, `DiamondStory` | The story. Both versions walk the same way |
| `DiamondLevels` | The level of the starter before each hard fight, from a simulation of the battles |
| `DiamondGuide`, `BattleData_Diamond` | The head of the guide, and the tables |

Where the two versions differ: the wild Pokemon, but not the two that the story catches
(Bidoof of Route 202 and Bibarel of Route 209: as often in both, at every hour), and who
waits at Spear Pillar. So `pearl.json` has two checkpoints, 08.10 and 08.12.

What is as in the list for Platinum: a field move needs its badge and a Pokemon that was
taught it, heights count (a step between two tiles of 20 units or more apart is refused,
as the game does it), the money is what the player has for sure, and nothing has
been played on a DS yet. Dialga and Palkia are beaten, not caught.

The levels come from playing the whole file with the program's own battles against the
game's trainers, 300 times with each starter: every fight is won at the first try in at least
90 %, and the League in a row in 300, 285 and 298 of 300 (Turtwig, Chimchar, Piplup). With the
experience of every battle of the file, the trainings take this many wild battles (with the
average of the wild ones there by day; those not named take none):

| Training for | Turtwig | Chimchar | Piplup |
|---|---|---|---|
| Route 202 | 4 | 4 | 4 |
| Roark | 0 | 3 | 3 |
| Gardenia | 36 | 0 | 22 |

After a change, from the top folder of the repository:

```
sinnoh_storygen --game diamond-ds --diamond <pokediamond> --platinum <pokeplatinum> ds-story SerialPrograms/Source/AIPlaysAll/Resources/ds-story/diamond.json
sinnoh_storygen --game pearl-ds --diamond <pokediamond> --platinum <pokeplatinum> ds-story SerialPrograms/Source/AIPlaysAll/Resources/ds-story/pearl.json like SerialPrograms/Source/AIPlaysAll/Resources/ds-story/diamond.json
sinnoh_storygen --game diamond-ds --diamond <pokediamond> --platinum <pokeplatinum> replay SerialPrograms/Source/AIPlaysAll/Resources/ds-story/diamond.json
sinnoh_storygen --game pearl-ds --diamond <pokediamond> --platinum <pokeplatinum> replay SerialPrograms/Source/AIPlaysAll/Resources/ds-story/pearl.json
sinnoh_storygen --game diamond-ds --diamond <pokediamond> --platinum <pokeplatinum> chapter-guide docs/DIAMOND-PEARL-AUTOSTORY.md
```
