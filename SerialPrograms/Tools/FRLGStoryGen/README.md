# FRLG Story Generator

`frlg_storygen` writes the data of the FireRed/LeafGreen Auto Story program
(`SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/`) and of
the Emerald, Ruby and Sapphire Auto Stories, the walks of the Level Trainer in
Ruby and Sapphire, and the guides for users. It reads a checkout of
[pret/pokefirered](https://github.com/pret/pokefirered) (revision `ce6406d`)
or [pret/pokeemerald](https://github.com/pret/pokeemerald) (revision
`6794a61`), or [pret/pokeruby](https://github.com/pret/pokeruby) (revision
`5784633`); the decompilation does not need to be built.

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
| `PokemonFRLG_OakChallenge_Data.h` | `gen-oak-challenge` | The walks of the program "Professor Oak Challenge" (`Source/Spec_OakChallenge.cpp`), one story per part of the challenge |
| `PokemonRSE_AutoStoryData.h` | `generate --game emerald` | The Emerald story (so far: the truck to Norman, the fifth badge) |
| `PokemonRSE_AutoStoryMapsData.h` | `gen-maps --game emerald` | The same brightness table for the maps of the Emerald story, and which of them have fog that drifts |
| `PokemonRSE_AutoStoryDataRS.h` | `generate --game ruby` | The story of Ruby and Sapphire (so far: the truck to Norman, the fifth badge) |
| `PokemonRSE_AutoStoryMapsDataRS.h` | `gen-maps --game ruby` | The same table for the maps of that story |
| `PokemonRSE_LevelTrainerDataRS.h` | `generate --game ruby --places` | The training places of the Level Trainer in Ruby and Sapphire: from the nurse to the grass and back |
| `PokemonRSE_LevelTrainerMapsDataRS.h` | `gen-maps --game ruby --places` | The same brightness table for the maps of those walks |
| `PokemonRSE_RoamerMapsData.h`, `PokemonRSE_RoamerMapsDataRS.h` | `gen-maps --maps` | The same for three maps, for the program "Shiny Hunt - Latios / Latias" |
| `docs/FRLG-AUTOSTORY.md` | `chapter-guide` | The guide for users: every segment as the option "Start at segment" names it, where it starts and what it does |
| `Scripts/PokemonFRLG/AutoStory/guide/START-POSITIONS.md` (Charmander), `-BULBASAUR.md`, `-SQUIRTLE.md` and their pictures | `start-positions` | Where to stand (and face) for every place the program can start from |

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
build-storygen/frlg_storygen gen-oak-challenge --decomp /path/to/pokefirered --out out/PokemonFRLG_OakChallenge_Data.h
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
`SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory/`
(`PokemonFRLG_OakChallenge_Data.h`: `Programs/Farming/`). The
output is the same on every run and every system. With nothing changed,
the copied headers are identical to the ones in the repository (CRLF line
endings, as written). After a change to the story, `git diff` on the header
shows what the change did to the routes.

## What to read

The story itself is `Source/Spec_*.cpp` (about 6,300 lines, those of Emerald included): each segment as
a list of steps such as `talk(...)`, `heal(...)`, `grind(...)`,
`catch_(...)`, `teach(...)` and `buy(...)`, with map names and tile
positions from the decompilation. Comments name the event script behind
each step. The helpers are in `Source/Spec.h`; their options are structs:
`talk("MAP_X", {.obj = "LOCALID_MOM", .mode = "talk", .label = "MomHeal"})`.
One trap: in a braced list of one element that is already a JSON value,
`{save()}` is a copy of that value for one compiler and a list for another;
`L(save())` is the list.

The more than 100,000 lines of `PokemonFRLG_AutoStoryData.h` are what the story turns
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
| `Source/MapShades.cpp` | The brightness tables of the maps (`gen-maps`). |
| `Source/Spec_Emerald*.cpp`, `Source/SpecEmerald*.h` | The Emerald story and its helpers. |
| `Source/Replay.*`, `Source/EmeraldWorld*`, `Source/EmeraldScript.*` | `replay`: the model of the overworld of Emerald, Ruby and Sapphire and their event scripts. |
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
for starter in CHARMANDER BULBASAUR SQUIRTLE; do
    build-storygen/frlg_storygen start-positions out/story.json /path/to/pokefirered \
        SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide $starter
done
build-storygen/frlg_storygen chapter-guide --repo .
```

Step numbers inside a segment are what the program's "Start at step"
option counts. Adding or moving steps changes them for that segment.

`start-positions` takes the starter of the guide (`CHARMANDER` without one) and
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
one Pokemon. The story is `Source/Spec_Emerald.cpp` (to Roxanne) and
`Source/Spec_EmeraldChapter2.cpp` to `Source/Spec_EmeraldChapter5.cpp`. What
Emerald adds to the FRLG steps:

- A `PRESS` step with text `STARTER` (`starter_pick`: PROF. BIRCH's bag; the
  program moves the cursor to its starter and answers YES).
- A cutscene with `answer = "no,yes"`: the questions are answered in that
  order, the last answer for the rest.
- `SAVE` steps carry `p1 = 1` once the party has a Pokemon
  (`FLAG_SYS_POKEMON_GET`), so the program knows the rows of the start menu.

```
build-storygen/frlg_storygen gen-maps --game emerald --decomp /path/to/pokeemerald \
    --story out-rse/story.json --out out-rse/PokemonRSE_AutoStoryMapsData.h
```

writes how bright the tiles of the maps in that story are, so after a change to
the story it comes second.

```
build-storygen/frlg_storygen replay --game emerald --decomp /path/to/pokeemerald \
    --story out-rse/story.json [--variants TREECKO] [--from C2_01] [--trace]
```

plays that `story.json` from the new game on in a model of the overworld
(`Source/EmeraldWorld.h`: maps, people, trainers' eyes, flags and variables, the
event scripts, warps), step by step as the program does, and lists where the
game would do something else than the story thinks: a blocked tile, a trainer or
a scene the story does not have, a question without an answer, a battle that
does not come, another place after a step. The replay also follows what the
program itself knows: the direction a walk starts with counts only where the
program takes it from the story (after a scene, a door or a load), elsewhere the
one the program remembers must be the player's. A scene or a battle that takes longer
than its step gives it is an error, and so is a scene whose script heals the party
without the step saying so (`{.heals = true}`: 2 in the step's `p4`, the program
then counts the PP as full) and a walk that is planned for the dark where the game
has light, or the other way round. Its rules come from the C code of the
decompilation and it shares nothing with the story engine. Exit code 1 when it
found an error. `--trace` prints every step and the flags, variables and items
each segment changed.

`EmeraldWorld` has no pictures, but what a made-up game needs to draw one: the place of
the player and the people (`place()`, `objects()`, `graphics_of()`), the tiles of any map
and the folders of its tilesets (`map_files()`, `metatile_at()`), the text box and its
names (`text()`, `with_names()`), the light (`light_radius()`). `play_until()` of
`Source/Replay.h` brings it to any step of a story.

Experimental: the Emerald story is checked by the generator (every walk has
a route), by `replay` and by playing it with the program itself against a
made-up Emerald (not in the repository), not on a console.

## Ruby and Sapphire

```
build-storygen/frlg_storygen generate --game ruby --decomp /path/to/pokeruby --out out-rs
build-storygen/frlg_storygen gen-maps --game ruby --decomp /path/to/pokeruby \
    --story out-rs/story.json --out out-rs/PokemonRSE_AutoStoryMapsDataRS.h
build-storygen/frlg_storygen replay --game ruby --decomp /path/to/pokeruby --story out-rs/story.json
```

The story of both games in one run and one header, `PokemonRSE_AutoStoryDataRS.h`:
the variants are `RUBY_TREECKO`, `RUBY_TORCHIC`, `RUBY_MUDKIP` and the same three
of `SAPPHIRE`. Each version is planned on its own reading of pokeruby (its `.ifdef`,
its wild Pokemon). It is in `Source/Spec_RubyStory.cpp` and
`Source/Spec_RubyChapter2.cpp` to `Source/Spec_RubyChapter5.cpp`; what differs
between the games (Team Magma or Team Aqua, the wild Pokemon) asks for the
`Version`.

What the generator reads and does differently there:

- Hardly any object has a name in the maps' files: `.obj = "3"` is the fourth of the
  list, local id 4 in the scripts.
- Trainers see by the C code of these games (`MapView::ruby_sight`, from
  `src/trainer_see.c`). The English games have a fault: a trainer looks through walls
  and people, but not further than one tile past where they may walk. The European ones
  look as in Emerald. The route watches the tiles of both; a battle step comes only where
  both see the player.
- A trainer on a bridge sees only who is on it, not who walks under it (Route 110).
- The trainers of a double battle have a sight of 0 in every map: they never come to the
  player.

`replay --game ruby` plays the story as Emerald's `replay` does, in the same model with
the scripts and the C code of pokeruby (`EmeraldWorld(root, HoennGame::SAPPHIRE)`); the
version comes from the name of the variant. Without `--variants` it plays all six, each
four times: the trainers who turn around look away, they see the player where they can,
and both again with the eyes of the European games. A command or a special function of a
script that the model does not know is an error, not a guess. `--trace` and `--from`
work as for Emerald.

With `--places` both commands make the six training places of the Level Trainer
instead (`Source/Spec_Ruby.cpp`): `PokemonRSE_LevelTrainerDataRS.h` and
`PokemonRSE_LevelTrainerMapsDataRS.h`.

## The maps of one program

A program with walks of its own, outside the stories, names its maps:

```
build-storygen/frlg_storygen gen-maps --game emerald --decomp /path/to/pokeemerald \
    --maps MAP_MAUVILLE_CITY,MAP_ROUTE118,MAP_ROUTE123 --program Roamer --out PokemonRSE_RoamerMapsData.h
build-storygen/frlg_storygen gen-maps --game ruby --decomp /path/to/pokeruby \
    --maps MAP_MAUVILLE_CITY,MAP_ROUTE118,MAP_ROUTE123 --program Roamer --out PokemonRSE_RoamerMapsDataRS.h
```

## The battle simulations and other tools

```
build-storygen/frlg_storygen battle-sim --decomp pokefirered [--runs 1000] [--want 0.9] [--starter S] [--fight F]
build-storygen/frlg_storygen team-sim --decomp pokefirered [--team NAME:LEVEL,...] [--search] [--gauntlet] ...
build-storygen/frlg_storygen sim-check --decomp pokefirered
build-storygen/frlg_storygen x-items-sim --decomp pokefirered [--runs 300] [--want 0.7] [--below 12]
build-storygen/frlg_storygen league-again-sim --decomp pokefirered [--runs 150] [--lead 78] [--level 62] [--money 15000]
build-storygen/frlg_storygen rse-sim --decomp pokeemerald --story story.json [--runs 200] [--variants MUDKIP] [--levels]
build-storygen/frlg_storygen rse-sim --game ruby --decomp pokeruby --story story.json [--variants RUBY_TORCHIC]
build-storygen/frlg_storygen move-audit --decomp pokefirered
build-storygen/frlg_storygen nugget-bridge-walk pokefirered [--laps 20000]
build-storygen/frlg_storygen log-video-check AIPlaysAll.log [more logs ...]
build-storygen/frlg_storygen log-time AIPlaysAll.log [more logs ...] [--top 25]
```

- `battle-sim`, `team-sim`: simulate the big fights with the
  decompilation's damage formula (Gen 3). They were used to choose the level
  targets (`LEVELS`) and the team; the generator does not run them.
  `battle-sim` is the starter alone, without items and without a switch, so
  its percentages are lower than those of the story, where the team is there
  from Erika on.
- `check-story` (`--expect story.json`): builds the story again and compares
  every segment and leg with a `story.json` written before.
- `sim-check`: the rules below, in small battles whose result is known.
  Fails when one is wrong.
- `x-items-sim`: training against X items for each fight (the option "X
  items instead of training").
- `league-again-sim`: the League again for prize money (chapters 13 and 15),
  played the way the program plays it: what its healing items cost and
  bring, and whether a lost room is better played again from its save or
  left as a whiteout. The foe picks its next Pokemon and its Full Restores by
  the game's own rules: without those, the Champion was far too easy.
- `rse-sim`: every battle of the Emerald story, or of the one of Ruby and
  Sapphire, with the starter alone, in order; see "The Emerald simulation" and
  "The simulation of Ruby and Sapphire" below.
- `move-audit`: for every training spot, the wild Pokemon there, the move
  the program picks against each, and the one that does the most damage.
- `nugget-bridge-walk`: not for the Auto Story: the Nugget Bridge Farmer's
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
MT19937, seeded as Python seeds it): the same command gives the same numbers
on every system. They are no longer the numbers of the old Python scripts,
whose battles had the errors listed under "Corrected in December 2026".

### What the battles have

From the source of the game (revision `ce6406d`):

- Damage (`CalculateBaseDamage`, `Cmd_typecalc`), critical hits, accuracy,
  stat stages, status, confusion, LEECH SEED, moves of two turns.
- The badges: 10% more ATTACK from the 1st, SPEED from the 3rd, DEFENSE from
  the 5th, SP. ATK and SP. DEF from the 7th, for the player only. Each fight
  has the number of badges the story has there.
- Abilities: LEVITATE, WATER ABSORB, VOLT ABSORB, FLASH FIRE, THICK FAT,
  OVERGROW, BLAZE, TORRENT, SWARM, GUTS, INTIMIDATE, ROCK HEAD, SHELL ARMOR,
  BATTLE ARMOR, SHIELD DUST, INNER FOCUS, LIMBER, VITAL SPIRIT, SYNCHRONIZE,
  STATIC, POISON POINT and SHED SKIN. A trainer's Pokemon has the first
  ability of its species (its personality value is always even), the player's
  one of the two at random. For its moves the player's side does not know the
  foe's: like the program, it finds out that a move does nothing by using it.
  (Who comes in is chosen by the damage, the abilities included.) A trainer's
  Pokemon knows the player's; in the game it guesses between two until it has
  seen one.
- PP. Only without any left there is STRUGGLE: 50 power, no type, a quarter
  of the damage back.
- Stat stages, confusion and LEECH SEED of the player's Pokemon stay when the
  next foe comes, until it is switched or the battle ends.

Not in them: held items (the last Pokemon of each Elite Four member and of
the Champion holds a SITRUS BERRY), the weather, the other abilities (such as
PRESSURE and CHLOROPHYLL), natures of the trainers' Pokemon, and the
experience of the battles themselves.

### The Emerald simulation

`rse-sim` plays the battles of a generated Emerald story in order, with the
starter alone: trainers, scenes, training, heals, TMs and saves are the steps of
`story.json`, the trainers and moves those of pokeemerald. The starter picks its
moves and learns them with the program's own functions
(`PokemonRSE_AutoStoryFight.h`), the trainers with the scripts of the game's AI
(`battle_ai_scripts.s`). After a lost battle the story goes on from its last
save, with the HP and PP of that save.

```
build-storygen/frlg_storygen rse-sim --decomp pokeemerald --story out-rse/story.json --runs 1000 --all --show-moves
```

prints each battle with the level, the chance to win it, the HP left, the tries
from save to save and the minutes. The levels in `Spec_EmeraldHelpers.cpp`
(`LEVEL`) are the ones with the least time in total, with some more where it
costs a few minutes and a starter with unlucky IVs would else stay in front of a
battle for all 20 tries of a save. To try something else
without a new story: `--set-level C2_05=21` (the training in that segment),
`--extra NANCY+SHANE+HEAL+SAVE@C4_02` (more trainers there), `--teach`,
`--x-items`, `--potions`, `--save-before`; `--levels` prints the level each big
battle needs, `--training MAP_ROUTE114@33-38` what a ground gives, `--log NORMAN`
one battle move by move. `--extra-levels 5` is the program's option "Extra
levels": the lead must find room for ROCK SMASH and SURF at every level.

The story as it is (level / chance to win a try with IVs of 15, 1000 runs / with
random IVs and natures, 2000 runs of `--any-starter`):

| | TREECKO | TORCHIC | MUDKIP |
|---|---|---|---|
| MAY, Route 103 | 5 / 84% / 63% | 8 / 100% / 99% | 7 / 98% / 95% |
| Petalburg Woods | 9 / 97% / 97% | 9 / 100% / 98% | 9 / 97% / 97% |
| ROXANNE | 13 / 95% / 60% | 16 / 100% / 100% | 16 / 100% / 100% |
| BRAWLY | 23 / 52% / 55% | 20 / 65% / 64% | 20 / 54% / 45% |
| MAY, Route 110 | 29 / 98% / 99% | 28 / 100% / 97% | 28 / 84% / 84% |
| WATTSON | 32 / 59% / 50% | 30 / 44% / 41% | 30 / 100% / 99% |
| MAXIE | 39 / 98% / 98% | 35 / 57% / 59% | 37 / 100% / 100% |
| FLANNERY | 39 / 27% / 24% | 36 / 64% / 67% | 37 / 96% / 96% |
| NORMAN | 41 / 99% / 91% | 37 / 100% / 99% | 39 / 98% / 94% |
| Training | 189 min | 121 min | 154 min |
| Battles and resets | 62 / 68 min | 54 / 54 min | 49 / 51 min |
| Walking, nurses, saves | 52 min | 51 min | 51 min |

What it assumes, and did not measure: no items in battle, no HP lost to wild Pokemon
on the way (the program runs from them), and all times (`SECONDS_*` in
`Sim_Rse.cpp`: a wild battle 35 seconds and 9 a turn, a reset a minute). Nothing
of it was compared with a run on a console yet.

### The simulation of Ruby and Sapphire

```
build-storygen/frlg_storygen rse-sim --game ruby --decomp /path/to/pokeruby --story out-rs/story.json \
    --runs 2000 --any-starter --all [--variants RUBY_TORCHIC,SAPPHIRE_TORCHIC]
```

The same with pokeruby's trainers, wild Pokemon of each version, moves, learnsets
and AI scripts (`Source/Sim_RubyData.cpp` reads them into the form the other two
decompilations have). All options work, `--training` per version. pokeruby only
numbers the people of the story (`TRAINER_MAY_5`), so in the options and the
tables they have names as in Emerald: `MAY_ROUTE_103`, `MAY_ROUTE_110`,
`WALLY_MAUVILLE`, `GRUNT_PETALBURG_WOODS`, `GRUNT_RUSTURF_TUNNEL`,
`GRUNT_MUSEUM_1` and `_2`, and on Mt. Chimney `ADMIN_` (TABITHA or MATT), `GRUNT_`
and `LEADER_MT_CHIMNEY` (MAXIE or ARCHIE).

The rules that differ from Emerald's are listed in `Source/Sim_RseBattle.h`. Two
things are only counted here, to leave Emerald's table as it is: the trainers'
X items (Norman's rooms), and the heal at the nurse at the end of a training.

The levels are those of `LEVEL` in `Spec_RubyHelpers.cpp` (level / chance to win
a try with IVs of 15, 1000 runs / with random IVs and natures, 2000 runs of
`--any-starter`). Ruby's numbers; Sapphire's are the same within 3% but where
they stand behind "S":

| | TREECKO | TORCHIC | MUDKIP |
|---|---|---|---|
| MAY, Route 103 | 6 / 100% / 95% | 7 / 100% / 100% | 7 / 100% / 100% |
| Petalburg Woods | 8 / 93% / 91% | 9 / 99% / 98% | 9 / 98% / 99% |
| ROXANNE | 12 / 63% / 63% | 16 / 100% / 99% | 14 / 76% / 68% |
| BRAWLY | 21 / 62% / 64% | 20 / 99% / 93% | 20 / 86% / 79% |
| MAY, Route 110 | 31 / 100% / 100% | 26 / 92% / 81% | 29 / 66% / 55% |
| WATTSON | 33 / 47% / 44% | 28 / 89% / 79% | 31 / 100% / 100% |
| MAXIE, S: ARCHIE | 38 / 86% / 86%, S 91% / 89% | 35 / 56% / 51%, S 65% / 51% | 37 / 100% / 99%, S 90% / 88% |
| FLANNERY | 38 / 19% / 20%, S 25% / 23% | 36 / 47% / 48%, S 51% / 47% | 37 or 38 / 100% / 99% |
| NORMAN | 39 / 86% / 82% | 37 / 86% / 87% | 38 or 39 / 79% / 74% |
| Training | 193 min, S 194 | 140 min, S 141 | 175 min, S 174 |
| Battles and resets | 60 / 62 min, S 55 / 59 | 43 / 44 min, S 41 / 44 | 42 / 44 min |
| Walking, nurses, saves | 53 min | 51 min | 51 min |

With these levels the training, the battles and the resets take 255, 184 and 218
minutes, with Emerald's some 20, 4 and 6 more.

MUDKIP beats NORMAN 9 times in 10 with MUDDY WATER (39), which it does not have in
every run: a level more of training on Route 114 takes 15 minutes and wins 2.

The other battles are won in 97 tries of 100 or more, but for SHAWN (Mauville
gym, 95%), VIVIAN there with TORCHIC (88%) and IRENE (Route 111) with MUDKIP
(96%). The walls are FLANNERY for TREECKO (one story in 50 is still in front of
her after the 20 tries of a save) and the leader on Mt. Chimney for TORCHIC.

What was tried and is not in the story (minutes for TREECKO / TORCHIC / MUDKIP in
Ruby, more than 0 is a gain; 25 seconds of walk are counted for each trainer, the
walk to a TM is not; all but the rows of SECRET POWER and DIG were measured with those
two TMs in the story):

| Change to the story | Minutes won |
|---|---|
| Beating the eight trainers of Route 114 | 9 / 6 / 10 |
| Beating those of Route 113 (DILLON, NEAL, LAO, LUNG) | 6 / 5 / 2 |
| HIDEKI and TESSA in the Dewford gym | 4 / 5 / 4 |
| ISABEL and DALE on Route 110 | 2 / 4 / 6 |
| The five of Route 117 | 3 / 1 / 5 |
| The six of Route 116 | -1 / 10 / 1 |
| ROSE, DALTON and WADE on Route 118 | 3 / 1 / 2 |
| The five others of the Lavaridge gym | -3 / -9 / -9 |
| No BULLET SEED | -160 / - / - |
| No ROCK TOMB | -17 / - / -3 |
| SECRET POWER (TM43, Route 111) before Mt. Chimney, as in Emerald | 1 / -2 / - |
| DIG (TM28, Route 114) before Mt. Chimney, as in Emerald | - / - / -3 |
| BULK UP, its first turns in every battle | - / -150 / - (the turns lose WATTSON) |
| 2 SUPER POTIONs in each big battle | 8 / 4 / 1 |

### A plan for the League

`team-sim` plays each room of the League with the team at full HP and PP.
`--gauntlet` plays the five rooms one after the other as the story does the
first time (chapter 10): one bag for the whole League, and the PP do not come
back. Changing to another Pokemon between two foes is free, as with the game's
Battle Style *Shift*, which the program sets before the League since 30 December
2026 (with *Set*, as it was, each change cost it a turn: in a trial copy of this
simulator Bulbasaur won 72 Leagues in 100 that way, and 88 now). The options change
the plan, the lead being the first of `--team`:

| Option | What it does |
|---|---|
| `--moves A,B,C,D` | The lead's moves (`FLAMETHROWER` or `MOVE_FLAMETHROWER`), instead of the ones it learns by itself. Not checked: whether it can learn them. |
| `--evs N` | Effort values of each stat of the whole team (60 without it). With six numbers, `HP,ATTACK,DEFENSE,SP.ATK,SP.DEF,SPEED`, only the lead's. |
| `--policy story` | Who comes in is chosen as the program does it (`team_score()` in `PokemonFRLG_AutoStoryBattle.cpp`), not the best answer the simulator knows: the fourth part of a member, its STRENGTH, is how it counts there. 2 for the lead, 1 for the others without it; 0 = it only comes in when nobody else is left. |
| `--team ...:MOVES:STRENGTH` | `ZAPDOS:50:THUNDER/DRILL_PECK/THUNDER_WAVE/DETECT:1`: the moves of a member (empty: the ones it learns), and its strength for `--policy story`. |
| `--fights NAME,...` | Other fights than the League's rooms, each on its own with a full team, such as `GIOVANNI,BLAINE` (the keys of `FIGHTS` in `Source/Sim.cpp`). Not with `--gauntlet`. |
| `--full-restores N` | The bag's FULL RESTOREs. In battle: below a third of its HP, a turn each. With `--gauntlet` also between the rooms, for who is below 60%, the lead first. 20 with `--gauntlet` (what the story buys), otherwise 0. |
| `--revives N` | With `--gauntlet`: for who is down after a room. 4 (what the story buys). |
| `--elixirs N`, `--max-elixirs N` | With `--gauntlet`: used on the lead between the rooms, when less than half of the PP of its attacks is left (a PP counts for the damage of its move), and before the Champion when any is missing. An ELIXIR gives each of its four moves 10 PP, a MAX ELIXIR all of them. 0 without it. The program uses one MAX ELIXIR, after Bruno, on Venusaur and with *Short story* on every starter; no shop sells them (they lie on the ground: an ELIXIR on Pokemon Tower 4F and in the Power Plant, and hidden ones, such as the MAX ELIXIRs of Route 17 and Route 23). ETHERs, for one move, are not simulated. |
| `--retry-room` | With `--gauntlet`: a lost room is played again from the save in front of it (the HP, PP, status and bag of then), 10 tries at most. The program itself starts the League over. |

```
frlg_storygen team-sim --decomp pokefirered --gauntlet --retry-room --elixirs 2 \
    --moves FLAMETHROWER,EARTHQUAKE,DRAGON_CLAW,AERIAL_ACE \
    --team STARTER:74,ELECTRODE:58,VAPOREON:58,LAPRAS:58
```

A line for each team: how many of the ones that got to a room got through it,
and all of them together. Below it the first tries and lost battles
(`--retry-room`), the items used in a League that was won, and how many of
the player's turns were STRUGGLE.

### Corrected in December 2026

The battles had no abilities and no badges, took the first move, without
limit, for STRUGGLE when the PP were gone, gave the player's Pokemon its stat
stages back at each new foe, healed the team between the League's rooms for
free, and did not let an ELECTRIC Pokemon be paralyzed (that rule is of the
later games). The levels in `LEVELS` and `TEAM_TRAINING` were chosen with those
battles. The planned teams with the corrected ones, `--gauntlet --runs 300`:

| Starter | Before | Corrected |
|---|---|---|
| Charmander, 74 and 58 | 89% | 100% |
| Bulbasaur, 70 and 58 | 18% | 82% |
| Squirtle, 70 and 58 | 45% | 92% |

The lead alone (`battle-sim --runs 200 --want 0.7`) is weaker in some fights
than it was, most of all Charmander at the level of its plan against Blaine
(72% before, 10% now) and the rivals of Silph Co. (88%, 42%) and Route 22
(67%, 28%): INTIMIDATE lowers its ATTACK, and it stays low.

## In CI

The workflow `.github/workflows/frlg-storygen.yml` builds the tool on
Windows, Linux and macOS, writes every header and guide again and checks
that each is the one in the repository, byte for byte, runs `sim-check`, and
runs each simulation once with a few battles or laps (their numbers are not
compared).
