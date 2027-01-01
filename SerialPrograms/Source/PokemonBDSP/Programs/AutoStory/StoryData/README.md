# The checkpoints of the Auto Story

One file per checkpoint, `bdsp-<id>.plan.json`: where it starts, its steps in order, where it saves and what to do when it fails. The build puts them into the program (`SerialPrograms/CMakeLists.txt`); what the player sees of them is in [docs/BDSP-AUTOSTORY.md](../../../../../../docs/BDSP-AUTOSTORY.md).

| Files | Where they come from |
|---|---|
| `00.00` to `01.11`, and `bdsp-mine-01.03` | Written and played on a Switch by [dayfine](https://github.com/dayfine) (GamePilot, MIT). Edit them here. |
| `02.01` to the end | Written by `sinnoh_storygen gen-plans` ([Tools/SinnohStoryGen](../../../../../Tools/SinnohStoryGen/README.md)). It also writes their maps (`../MapData`) and what the ground of each walk is like at that moment (`../SinnohIndex/sinnoh.json`). Do not edit them here: change the story there and run it again. The workflow "Sinnoh generator in C++" compares them. |

## The format

`pokesim-authored-checkpoint/1`: a `checkpoint` with `id`, `title`, `start` and `events`, and `execution` with `saves_in` (the place that the save screen must name) and `on_failure`. Every event has an `id`, an `action`, a `why` in words (AI Plays gets it when it rescues a checkpoint) and the `args` of that action. `PokemonBDSP_AutoStoryFiles.cpp` reads them and refuses a field or a value that it does not know; `Pokemon/AutoStory/Data` has what all stories share.

Tiles are those of the maps in `../MapData`, counted from 0 at the top left.

What only the files from `02.01` on use:

- A walk is cut into routes of at most 30 tiles. Each ends at a corner of the way, where somebody who strolls about does not come if there is such a place.
- A step through a door may have `back`: how to get back through it. Most places inside a building show no name when the player comes in, so a fade that went unseen leaves nothing to tell which side of the door we are on; the program then steps back through it and in again. Without `back` that is one step the other way. Two directions are two steps (`["south", "north"]`: one step on, then back onto the mat or the stairs), and `[]` says that there is no way back (the lifts and rooms of the Pokémon League).

## After a change

- The program's own tests read every file, check that a checkpoint starts where the one before it ends, plan every walk on the maps, and play `00.00` to `01.11` in a small simulation of the game with faults put in (a missed fade, a wild battle, a tap that does nothing). `02.01` to `09.04` are played without a fault, with one fade missed, and with wild battles, trainers who see a tile further and people walking about. Rewrite the stored plans only when the new route is meant: `PA_UPDATE_ROUTE_PLANS=1`, `PA_UPDATE_ROUTE_BENCH=1` and `PA_UPDATE_LEG_TRACE=1` in the environment write them.
- After a change to a walk, run them once with `PA_FULL_SWEEPS=1` as well.
- The simulation does not know what the screen looks like or how long the console takes. What was seen on a console goes in a note: [bdsp-mine-01.03.md](bdsp-mine-01.03.md) is the one of the Oreburgh Mine.
