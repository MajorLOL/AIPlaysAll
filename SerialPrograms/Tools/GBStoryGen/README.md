# Game Boy Story Generator

`gb_storygen` writes the stories of the Auto Story in Pokemon Red, Blue,
Yellow, Gold, Silver and Crystal: from a new game to the Hall of Fame, in the
built-in mGBA. The stories are written by hand in `Source/Spec_*.cpp`, with the
names of the public disassemblies
([pret/pokered](https://github.com/pret/pokered),
[pret/pokeyellow](https://github.com/pret/pokeyellow),
[pret/pokegold](https://github.com/pret/pokegold),
[pret/pokecrystal](https://github.com/pret/pokecrystal)). The tool looks up the
numbers behind the names, checks each step against the maps and scripts of the
game, and writes:

| Output | What is in it |
|---|---|
| `SerialPrograms/Source/AIPlaysAll/GameBoyStory/GameBoyStory_RedBlueYellowData.h` | The stories of Red and Blue, and of Yellow: chapters, segments, steps and conditions |
| `SerialPrograms/Source/AIPlaysAll/GameBoyStory/GameBoyStory_GoldSilverCrystalData.h` | The same for Gold and Silver, and for Crystal |
| `docs/RBY-AUTOSTORY.md`, `docs/GSC-AUTOSTORY.md` | The guides for users |

These files are generated output. Do not edit them by hand: change the story or
the tool and write them again.

Plain C++20, no Qt and no libraries; it builds on Windows, Linux and macOS. The
disassemblies are only read, they do not need to be built, and no game file is
needed. They have no license: only facts are taken from them (numbers, places,
names of flags, what a script does), never their code or the texts of the games.

## Build

```
cmake -S SerialPrograms/Tools/GBStoryGen -B build-gbstorygen -DCMAKE_BUILD_TYPE=Release
cmake --build build-gbstorygen --config Release
```

A story whose file is not there (`Spec_RedBlue.cpp`, `Spec_Yellow.cpp`,
`Spec_GoldSilver.cpp`, `Spec_Crystal.cpp`) is left out of the build.

## Use

`--pret` is a folder with the four checkouts `pokered`, `pokeyellow`, `pokegold`
and `pokecrystal`, at the revisions of `.github/workflows/gb-storygen.yml`.

```
gb_storygen --pret FOLDER check
gb_storygen --pret FOLDER --game crystal check
gb_storygen --pret FOLDER write .
gb_storygen --pret FOLDER compare .
gb_storygen --pret FOLDER list red_blue
gb_storygen --pret FOLDER map red_blue PEWTER_GYM
gb_storygen --pret FOLDER who red_blue EVENT_BEAT_BROCK
```

| Command | What it does |
|---|---|
| `check` | Looks up every step of the stories and lists everything that is wrong, with the segment and the step. Exit code 1 when there is something. |
| `write REPOSITORY` | `check`, and then writes the four files into the repository. |
| `compare REPOSITORY` | Writes nothing; exit code 1 when a file in the repository is not what `write` would write. |
| `list GAME` | The story in words, with the conditions by which each step is done. |
| `map GAME MAP...` | A small drawing of a map with its coordinates, people, things, ways out, hidden things and wild Pokemon. |
| `who GAME NAME...` | Which maps set or clear an event, take an object away, give or sell an item, give a badge, have a species, and in which line of which script. |

`GAME` is `red_blue`, `yellow`, `gold_silver` or `crystal`. `--game` can be given
more than once; without it all of them are meant.

## What `check` looks for

- Every name is there: maps, people, events, items, badges, moves, species.
- A place is inside its map and can be stood on; one can stand beside a person,
  a sign, a tree or a boulder, or talk to it over a counter.
- The map can be reached from the player's room: doors, edges, holes, elevators
  and scenes that take the player along. What the story opens first (a guard, a
  boulder, a door) is not looked at.
- The conditions of a step can come true there: a script of the map, or of a map
  to which it leads, sets the event, takes the object away or gives the item.
  Otherwise it says who does.
- A clerk sells what is bought from him, a TM can be learned by one of those that
  are named (`LEAD`: the starter, or who was put in front since), and a species is wild there in every edition
  that the step is for.
- Somebody or something that has to go away by a step is there at the start of the
  game (Red, Blue, Yellow): the step would look done before it began otherwise.
- Each step has a label, and a condition or `once()`.
- A segment has an id like `C1_03_BROCK` of its own, a condition, and a place to
  train with wild Pokemon.

What it cannot see: whether the way is open at that moment, and whether the
battles can be won. For that a story is played on the model of the games in
`Model/`.

## Files

| Files | Role |
|---|---|
| `Source/Spec.h`, `Source/Spec.cpp` | How a story is written down |
| `Source/Spec_*.cpp` | The stories |
| `Source/Game.h` | What is known of a game |
| `Source/Asm.*` | Reads the text of a disassembly: lines, constants, scripts and which of them calls which |
| `Source/GameBase.*`, `Source/Game_Gen1.cpp`, `Source/Game_Gen2.cpp` | The two families of games |
| `Source/Check.*` | `check` |
| `Source/Write.*` | The tables and the guides |
| `Model/` | An imitation of the games at the level of buttons and memory, to play the stories on |

The types of the tables are in
`SerialPrograms/Source/AIPlaysAll/GameBoyStory/GameBoyStory_Script.h`.
