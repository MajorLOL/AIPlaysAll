# FRLG Story Generator

`frlg_storygen` writes the data of the FireRed/LeafGreen AutoStory program
(`SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/`) and of
the Emerald AutoStory, and the guides for users. It reads a checkout of
[pret/pokefirered](https://github.com/pret/pokefirered) (revision `ce6406d`)
or [pret/pokeemerald](https://github.com/pret/pokeemerald) (revision
`6794a61`); the decompilation does not need to be built.

Plain C++20, no Qt and no libraries: a command line tool of its own that
builds on Windows, Linux and macOS. It was a Python generator
(`SerialPrograms/Scripts/PokemonFRLG/AutoStory/`) until December 2026; it
was moved to C++ one part at a time, each part giving byte for byte the
output of the Python before the next started, and then the Python was
removed.

| Output | Command | What is in it |
|---|---|---|
| `PokemonFRLG_AutoStoryData.h` | `generate` | The story for each starter: segments, steps, and every walk as straight runs |
| `PokemonFRLG_AutoStoryDex.h` | `gen-dex` | Moves, species and the type chart, for the battle logic |
| `PokemonFRLG_AutoStoryDexCollection.h` | `gen-collection` | Every species one save can register per game and starter (no trading), how many to catch, where and how: the program's Pokedex collection table |
| `PokemonFRLG_AutoStoryMapsData.h` | `gen-maps` | How bright each quarter of each tile of the maps is (no graphics): with it the program sees on which tile the player stands (`PokemonFRLG_AutoStoryPlace.h`) |
| `PokemonRSE_AutoStoryData.h` | `generate --game emerald` | The Emerald story (part 1: the truck to Roxanne) |
| `docs/FRLG-AUTOSTORY.md` | `chapter-guide` | The guide for users: every segment as the option "Start at segment" names it, where it starts and what it does |
| `Scripts/PokemonFRLG/AutoStory/guide/START-POSITIONS.md` and its pictures | `start-positions` | Where to stand (and face) for every place the program can start from |

The headers and guides are generated output. Do not edit them by hand:
change the story or the tool and write them again.

## Build

```
cmake -S SerialPrograms/Tools/FRLGStoryGen -B build-storygen -DCMAKE_BUILD_TYPE=Release
cmake --build build-storygen --config Release
```

## Making the headers

```
git clone https://github.com/pret/pokefirered /path/to/pokefirered
git -C /path/to/pokefirered checkout ce6406d

build-storygen/frlg_storygen generate --decomp /path/to/pokefirered --out out [--no-images]
build-storygen/frlg_storygen gen-dex --decomp /path/to/pokefirered --out out/PokemonFRLG_AutoStoryDex.h
build-storygen/frlg_storygen gen-collection --decomp /path/to/pokefirered \
    --out out/PokemonFRLG_AutoStoryDexCollection.h --md out/Pokedex-Availability.md
```

`generate` writes `PokemonFRLG_AutoStoryData.h`, `story.json` (everything,
for inspection) and `STORY.md` (an overview per segment), in about a minute.
Without `--no-images` it also draws every leg on its maps into
`out/images/` with the game's own graphics from the decompilation, listed
in `STORY.md` (about 1,250 pictures, 3 minutes). They are for checking
routes by eye on your own computer: the graphics are Nintendo's and Game
Freak's, so they are not committed. Warnings are printed for spots the
route cannot fully avoid, such as a trainer who walks across the path.

Then copy the headers over the ones in
`SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/`. The
output is the same on every run and every system. With nothing changed,
the copied headers are identical to the ones in the repository (CRLF line
endings, as written). After a change to the story, `git diff` on the header
shows what the change did to the routes.

## What to read

The story itself is `Source/Spec_*.cpp` (about 4,800 lines): each segment as
a list of steps such as `talk(...)`, `heal(...)`, `grind(...)`,
`catch_(...)`, `teach(...)` and `buy(...)`, with map names and tile
positions from the decompilation. Comments name the event script behind
each step. The helpers are in `Source/Spec.h`; their options are structs:
`talk("MAP_X", {.obj = "LOCALID_MOM", .mode = "talk", .label = "MomHeal"})`.
One trap: in a braced list of one element that is already a JSON value,
`{save()}` is a copy of that value for one compiler and a list for another;
`L(save())` is the list.

The 14,000 lines of `PokemonFRLG_AutoStoryData.h` are what the story turns
into once every walk is worked out tile by tile:

| Files | Role |
|---|---|
| `Source/Spec*.cpp`, `Source/Spec.h` | The story: segments and their steps, team members, level targets (`LEVELS`). |
| `Source/Story*.cpp`, `Source/Story.h` | The builder: turns each step into C++ steps and walking legs. It keeps track of where the player stands, which way they face, and what the story has changed (flags, defeated trainers, moved people). |
| `Source/Engine.*` | The map model and the path search: collision, elevation, ledges, warps and map connections, people and how they move, trainer sight lines, wild-encounter tiles. Tiles a trainer can see, and grass, cost more, so routes go around them when they can. |
| `Source/Decomp.*` | Reads the decompilation: map layouts, metatile behaviors, events, connections. |
| `Source/Generate.*` | Builds the story for every starter and writes the header, `story.json` and `STORY.md`. |
| `Source/Render.*`, `Source/Image.*` | The pictures: the maps with the game's graphics (for `generate`), the plans of the start positions, and PNG files (with an inflate and deflate of their own). |
| `Source/Dex.cpp`, `Source/DexAvailability.cpp`, `Source/DexReport.cpp` | The battle data and the Pokedex collection table. |
| `Source/ChapterGuide.*` | `docs/FRLG-AUTOSTORY.md`. |
| `Source/Sim*.cpp` | The battle simulations and tools below. |
| `Source/Json.*` | A small JSON reader and writer (keys in their own order). |

A walk is written as runs of one direction and a kind. `WALK`: walked in
one go. `CHECKED`: one step at a time, watching for a wild battle (grass,
caves, water). `CHECKED_TRAINER` and `APPROACH`: watching for a trainer who
may see the player. The C++ types of the program are in
`PokemonFRLG_AutoStoryScript.h`.

## Changing the story

1. Edit the segment in `Source/Spec_*.cpp`. For example, to talk to a
   trainer on purpose before healing:
   `talk("MAP_ROCK_TUNNEL_B1F", {.xy = {2, 6}, .mode = "battle", .label = "PokeManiac Cooper"})`.
2. Build, run `generate` and read the step list of the segment in `out/STORY.md`.
3. Copy the header, build the program, and test the segment on the console.
4. Write the guides for users again, so they show the changed story:

```
build-storygen/frlg_storygen start-positions out/story.json /path/to/pokefirered \
    SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide
build-storygen/frlg_storygen chapter-guide --repo .
```

Step numbers inside a segment are what the program's "Start at step"
option counts. Adding or moving steps changes them for that segment.

`start-positions` takes `[CHARMANDER]` (the starter of the guide) and
`--images-url URL` (link the pictures there, e.g. the assets of a release,
so the page is one file that works on a wiki). Its pictures are a plan drawn
from the game data (blocked, grass, water, ledges, doors, people as dots),
not the game's graphics, so they are in the repository. `chapter-guide
--check` writes nothing and fails when the guide in the repository is not
up to date.

## Emerald

```
build-storygen/frlg_storygen generate --game emerald --decomp /path/to/pokeemerald --out out-rse
```

builds the Emerald story of TREECKO, TORCHIC and MUDKIP and writes
`PokemonRSE_AutoStoryData.h` (namespace `PokemonRSE::AutoStoryData`, the
types of `PokemonFRLG_AutoStoryScript.h`), `story.json` and `STORY.md`. It is
the same engine and builder with what Emerald changes: 16-bit metatile
attributes, the behaviors as an enum, wild encounters from the tile flags,
no map previews, trainers of a double battle that do not see a player with
one Pokemon. The story is `Source/Spec_Emerald.cpp`. What Emerald adds to
the FRLG steps:

- A `PRESS` step with text `STARTER` (`starter_pick`: PROF. BIRCH's bag; the
  program moves the cursor to its starter and answers YES).
- A cutscene with `answer = "no,yes"`: the questions are answered in that
  order, the last answer for the rest.
- `SAVE` steps carry `p1 = 1` once the party has a Pokemon
  (`FLAG_SYS_POKEMON_GET`), so the program knows the rows of the start menu.

Experimental: the Emerald story is checked by the generator (every walk has
a route), not on a console.

## The battle simulations and other tools

```
build-storygen/frlg_storygen battle-sim --decomp pokefirered [--runs 1000] [--want 0.9] [--starter S] [--fight F]
build-storygen/frlg_storygen team-sim --decomp pokefirered [--team NAME:LEVEL,...] [--search] [--gauntlet] ...
build-storygen/frlg_storygen x-items-sim --decomp pokefirered [--runs 300] [--want 0.7] [--below 12]
build-storygen/frlg_storygen league-again-sim --decomp pokefirered [--runs 150] [--lead 78] [--level 62] [--money 15000]
build-storygen/frlg_storygen move-audit --decomp pokefirered
build-storygen/frlg_storygen nugget-bridge-walk pokefirered [--laps 20000]
build-storygen/frlg_storygen log-video-check SerialPrograms.log [more logs ...]
build-storygen/frlg_storygen log-time SerialPrograms.log [more logs ...] [--top 25]
```

- `battle-sim`, `team-sim`: simulate the big fights with the
  decompilation's damage formula (Gen 3). They were used to choose the level
  targets (`LEVELS`) and the team; the generator does not run them.
- `x-items-sim`: training against X items for each fight (the option "X
  items instead of training").
- `league-again-sim`: the League again for prize money (chapters 13 and 15),
  played the way the program plays it: what its healing items cost and
  bring, and whether a lost room is better played again from its save or
  left as a whiteout.
- `move-audit`: for every training spot, the wild Pokemon there, the move
  the program picks against each, and the one that does the most damage.
- `nugget-bridge-walk`: not for the AutoStory: the Nugget Bridge Farmer's
  walk, frame by frame on the game's map, and how much each of its holds may
  be off.
- `log-video-check`: reads logs of runs: whether the picture falls behind
  while a video stream runs, and how many frames a minute came in. No
  decompilation needed.
- `log-time`: reads logs of runs: where the time goes. Battles, heals,
  saves and scenes from the program's lines at both ends (count, total,
  mean, median: the numbers to compare before and after a change), and the
  pauses after each kind of the program's lines. No decompilation needed.

The simulations use Python's random number generator (`PyRandom`:
MT19937, seeded as Python seeds it), so their numbers are the ones the old
Python scripts gave.

## In CI

The workflow `.github/workflows/frlg-storygen.yml` builds the tool on
Windows, Linux and macOS, writes every header and guide again and checks
that each is the one in the repository, byte for byte, and runs each
simulation once with a few battles or laps.
