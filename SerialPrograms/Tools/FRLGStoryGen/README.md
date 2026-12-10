# FRLG Story Generator (C++)

The C++ port of the FireRed/LeafGreen AutoStory generator
(`SerialPrograms/Scripts/PokemonFRLG/AutoStory/`, Python). It is moved one
part at a time; until a part is done, the Python version is the one that
makes the headers. Each part has to give exactly the same answers as the
Python one before the next starts, and the Python is removed only at the end.

Plain C++20, no Qt: a command line tool of its own that builds on Windows,
Linux and macOS. Like the Python generator it reads a checkout of
[pret/pokefirered](https://github.com/pret/pokefirered) (revision `ce6406d`)
and needs no build of it.

| Step | Python | C++ | Status |
|---|---|---|---|
| 1 | `frlg_data.py`, `engine.py` (map data, route search) | `Source/Decomp.*`, `Source/Engine.*` | Done: all 10,323 route searches of a whole run are the same |
| 2 | `story_spec.py` (the story itself: 226 segments) | `Source/Spec*.cpp` | Done: every segment the same, key order included |
| 3 | `story.py` (steps and walking legs) | `Source/Story*.cpp` | Done: every segment and every leg of all three starters the same |
| 4 | `generate.py` (`PokemonFRLG_AutoStoryData.h`, byte for byte) | `Source/Generate.*` | Done: header, `story.json` and `STORY.md` byte for byte the same |
| 5 | `gen_dex.py` (`PokemonFRLG_AutoStoryDex.h`, battle data) | `Source/Dex.*` | Done: byte for byte the same |
| 5b | `dex_availability.py`, `dex_report.py` (`PokemonFRLG_AutoStoryDexCollection.h`, the Pokedex collection table) | `Source/DexAvailability.cpp`, `Source/DexReport.cpp` | Done: header and `Pokedex-Availability.md` byte for byte the same |
| 5c | `chapter_guide.py` (`docs/FRLG-AUTOSTORY.md`) | `Source/ChapterGuide.*` | Done: byte for byte the same |
| 6 | `PokemonRSE/AutoStory/` (the Emerald generator: `rse_data.py`, `rse_engine.py`, `story_spec_emerald.py`, `generate.py`) | `Source/Decomp.*`, `Source/Engine.*`, `Source/Story_Steps.cpp` (with `Game::EMERALD`), `Source/Spec_Emerald.cpp`, `Source/Generate.*` | Done: spec, every segment and leg of the three starters, `PokemonRSE_AutoStoryData.h`, `story.json` and `STORY.md` byte for byte the same |
| 7 | The battle simulations (`battle_sim.py`, `team_sim.py`, `x_items_sim.py`, `league_again_sim.py`, `move_audit.py`) | `Source/Sim*.cpp` | Done: with Python's random numbers (`PyRandom`) the output of each is the same, byte for byte |
| 8 | `render.py`, `start_positions.py`, the pictures of `generate.py` | `Source/Render.*`, `Source/Image.*` | Done: `START-POSITIONS.md` and the output byte for byte the same; the pictures are drawn by the C++ itself (same tiles and colors, the text in a font of its own), so they are not Pillow's to the pixel |
| 9 | `nugget_bridge_walk.py`, `log_video_check.py` | `Source/Sim_NuggetBridge.cpp`, `Source/Sim_LogVideo.cpp` | Done: the same output (the log check on a made-up log, `check/make_video_log.py`) |
| 10 | Remove the Python | | |

The simulations and the tools for checking by eye are not part of making
the headers, but they move to C++ as well (steps 7 to 9), so that no Python
is left.

## Build

```
cmake -S SerialPrograms/Tools/FRLGStoryGen -B build-storygen -DCMAKE_BUILD_TYPE=Release
cmake --build build-storygen --config Release
```

## Making the header

```
build-storygen/frlg_storygen generate --decomp /path/to/pokefirered --out out
```

writes `PokemonFRLG_AutoStoryData.h`, `story.json` and `STORY.md` as
`generate.py` does, and draws every leg on its maps into `out/images/` with
the game's own graphics from the decompilation, listed in `STORY.md` (about
1,250 pictures, 3 minutes). They are for checking routes by eye on your own
computer: the graphics are Nintendo's and Game Freak's, so they are not
committed. `--no-images` leaves them out (about a minute; `STORY.md` is then
byte for byte what `generate.py --no-images` writes). Until the Python is
removed the header's comment still names `generate.py`, so that both write
the same file.

## The guide of start positions

```
build-storygen/frlg_storygen start-positions out/story.json /path/to/pokefirered \
    SerialPrograms/Scripts/PokemonFRLG/AutoStory/guide [CHARMANDER] [--images-url URL]
```

writes `START-POSITIONS.md` and its 73 pictures, as `start_positions.py`
does: for every place the AutoStory can start from (the start of each
segment, every step after a save), where to stand and which way to face. The
pictures are a plan drawn from the game data (blocked, grass, water, ledges,
doors, people as dots), not the game's graphics, so they are in the
repository. The page is byte for byte Python's; the pictures have the same
tiles and colors, and the text in a font of its own.

## Making the battle data

```
build-storygen/frlg_storygen gen-dex --decomp /path/to/pokefirered --out PokemonFRLG_AutoStoryDex.h
```

writes the moves, species and type chart the AutoStory's battles use, as
`gen_dex.py` does, byte for byte.

```
build-storygen/frlg_storygen gen-collection --decomp /path/to/pokefirered \
    --out PokemonFRLG_AutoStoryDexCollection.h --md Pokedex-Availability.md
```

writes the program's Pokedex collection table (every Pokemon one save can
register, per game and starter, without trading) as `dex_availability.py`
and `dex_report.py` do; `--md` also the page, `--json` what
`dex_availability.py` writes in between.

## Emerald

```
build-storygen/frlg_storygen generate --game emerald --decomp /tmp/pokeemerald --out out-rse
```

builds the Emerald story (part 1: the truck to Roxanne) of TREECKO, TORCHIC
and MUDKIP on a checkout of [pret/pokeemerald](https://github.com/pret/pokeemerald)
(revision `6794a61`) and writes `PokemonRSE_AutoStoryData.h`, `story.json` and
`STORY.md`, as `PokemonRSE/AutoStory/generate.py` does. It is the same engine
and builder with what Emerald changes: 16-bit metatile attributes, the
behaviors as an enum, wild encounters from the tile flags, no map previews,
trainers of a double battle that do not see a player with one Pokemon, and
three steps of its own (the starter in BIRCH's bag, a scene with more than
one answer, the start menu's rows in `SAVE`). `--game emerald` works for
`check-spec` and `check-story` too.

## The battle simulations

```
build-storygen/frlg_storygen battle-sim --decomp pokefirered [--runs 1000] [--want 0.9] [--starter S] [--fight F]
build-storygen/frlg_storygen team-sim --decomp pokefirered [--team NAME:LEVEL,...] [--search] [--gauntlet] ...
build-storygen/frlg_storygen x-items-sim --decomp pokefirered [--runs 300] [--want 0.7] [--below 12]
build-storygen/frlg_storygen league-again-sim --decomp pokefirered [--runs 150] [--lead 78] [--level 62] [--money 15000]
build-storygen/frlg_storygen move-audit --decomp pokefirered
build-storygen/frlg_storygen nugget-bridge-walk pokefirered [--laps 20000]
build-storygen/frlg_storygen log-video-check SerialPrograms.log [more logs ...]
```

take the arguments of their Python scripts and print what they print (the
Gen 3 battles of `battle_sim.py`; what each one does is in its comment).
They use Python's random numbers, seeded the same way, so a run gives the
numbers the Python one gives, only 10 to 15 times faster (`x-items-sim
--runs 200` in well under a minute). One change to the Python: the damage
of a move against two types is rounded in the type chart's order, as the
game does, instead of a set's order, which changed from run to run.

## Making the guide to the chapters

```
build-storygen/frlg_storygen chapter-guide --repo . [--check]
```

writes `docs/FRLG-AUTOSTORY.md` from the story, as `chapter_guide.py` does
(no decompilation needed); `--check` writes nothing and fails when the guide
in the repository is not up to date.

## Checking it against the Python generator

`check/trace_engine.py` runs the Python generator as usual and writes every
route search it does (the world state, the question and the answer) to a
JSON-lines file. `check-routes` does each search again in C++ and compares
the answers as text:

```
python3 check/trace_engine.py --trace routes.jsonl --decomp /path/to/pokefirered --out out --no-images
build-storygen/frlg_storygen check-routes --decomp /path/to/pokefirered --trace routes.jsonl
```

The Python run takes about 20 minutes (and still writes the header, which
has to stay the one in the repository); the C++ check about a minute. The
workflow `.github/workflows/frlg-storygen.yml` does both, the check on all
three systems.

The story: `check/spec_dump.py` writes `story_spec.spec()` as JSON lines
(the initial state, then one line per segment, keys in their own order), and
`check-spec` builds the C++ story and compares it line by line:

```
python3 check/spec_dump.py spec.jsonl
build-storygen/frlg_storygen check-spec --expect spec.jsonl
```

The helpers of `story_spec.py` are C++ functions of the same names; their
keyword arguments are option structs (`talk(map, {.xy = {3, 4}, .mode =
"yes"})`). One trap: in a braced list of one element that is already a JSON
value, `{save()}` is a copy of that value, not a list; `L(save())` is the
list.

The built story: `check-story` builds the story of each starter (`Builder`,
`Source/Story*.cpp`) and compares every segment and every leg with the
`story.json` that `generate.py` writes (as text, keys sorted). It prints the
same summary, warnings and shortcuts as `generate.py`. About 80 seconds for
the three starters (the Python: about 18 minutes).

```
build-storygen/frlg_storygen check-story --decomp /path/to/pokefirered --expect out/story.json
```

A few things the builder does as Python does, and has to: Python sets of
tiles are walked in sorted order where the order matters, `x or y` on an
empty plan is the second search, and a walk that is planned on a copy of the
world state (the way out on foot next to an ESCAPE ROPE, the two fossils)
keeps the legs it made.

What makes the route answers the same: the costs are the same doubles added in
the same order, the moves of a tile are tried in the same order, and the
search breaks ties the way Python's `heapq` does with its counter.
