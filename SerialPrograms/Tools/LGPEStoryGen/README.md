# LGPE Story Generator

`lgpe_storygen` writes the data of the Auto Story of Let's Go, Pikachu! and
Let's Go, Eevee!
(`SerialPrograms/Source/VideoGames/PokemonLGPE/Programs/AutoStory/`) and its
guide for users. It is to that program what
[FRLGStoryGen](../FRLGStoryGen/README.md) is to the FireRed Auto Story.

There is no decompilation of Let's Go to read maps from. So the walks are
measured on a recording of someone who plays the story: how far the ground
moved from one picture to the next, and how bright the ground around the
player is at each place (`GroundView`, in
`PokemonLGPE_AutoStoryGround.h`, which the program itself uses too). There is
no picture of the game in the data or in this repository.

Plain C++20, no Qt and no libraries: a command line tool of its own that
builds on Windows, Linux and macOS.

| File | What is in it |
|---|---|
| `Source/Spec.cpp` | **The story**: the checkpoints with their steps, and for each walk the seconds of the recording it is measured on. Change it here. |
| `Data/walks.txt` | The measured walks: each place, in hundredths of a tile, and the brightness around it |
| `Data/guide.md` | The start of the guide; the table of checkpoints is written under it |

| Output | What is in it |
|---|---|
| `PokemonLGPE_AutoStoryData.h` | The checkpoints, their steps and the walks |
| `docs/LGPE-AUTOSTORY.md` | The guide for users |

The header and the guide are generated output. Do not edit them by hand:
change the story or `Data/` and write them again. The workflow
"LGPE generator" checks that they are what the generator writes.

## Build and write

```
cmake -S SerialPrograms/Tools/LGPEStoryGen -B build-lgpe -DCMAKE_BUILD_TYPE=Release
cmake --build build-lgpe --config Release

build-lgpe/lgpe_storygen generate --data SerialPrograms/Tools/LGPEStoryGen/Data --out out
```

`generate` first checks the story: that each walk is there and has no gaps,
that the checkpoints are in order, and that a scene ends where the next walk
begins. Then it writes the two files into `out`.

## Measuring a walk

Only for a new or a changed walk:

```
build-lgpe/lgpe_storygen measure --frames <folder> --out walks.txt [--only NAME]
```

`<folder>` has the pictures of the recording, as gray values: `frames.bin`,
96 x 54 bytes each, and `times.txt`, a line with the second of each. Ten
pictures a second are enough. They are pictures of the game, so they stay out
of the repository. A walk in `Source/Spec.cpp` names the seconds that count.
Leave out a battle, a text or a door between them: the ground before and
after it is put together again.

The walks here are measured on the recording `QuBVWxlyAtw` on YouTube, a
speedrun by Headbob. It never goes to the Pokemon Center of Vermilion City,
and it goes through Rock Tunnel in the dark: those bits are measured on
`EeX2BAP0Ge4`, a walkthrough by RabidRetrospectGames, with 100000 added to
its seconds. Two pictures of two recordings can be put
together in one walk, with about how far apart they are (see `Vermilion_*` in
`Source/Spec.cpp`). Both are in [CREDITS.md](../../../CREDITS.md).

Two things on the ground or in a wall are not walked:

- **An arrow on the floor** carries the player on. `WalkSource::slides` names the
  seconds from where it takes hold of the player to where it lets go. Its places
  have `slide` at the end of their line in `walks.txt`.
- **A lift** is the step `lift(...)`: the walk that starts on the next floor, which
  way the doors are, and the row of that floor in the list on the screen. It comes
  after a walk that ends with the player standing before the doors.

A walk over the sea is named in `WALKS_ON_WATER`. Waves and sparks move, so it is
measured, and the player is found on it, without them: each cell with the cells
around it. `walks.txt` keeps the plain pictures.

A flight is the step `fly(...)`: the walk that starts where the player lands, and the
town. `square_of_town()` in `PokemonLGPE_AutoStoryPlan.cpp` has to know where that
town is on the map.

## A new part of the story

1. Measure its walks, and add the checkpoints in `Source/Spec.cpp`.
2. Write the header and the guide again.
3. The tests `PokemonLGPE::AutoStory` play the whole story in a made-up game
   (`PokemonLGPE_AutoStory_MadeUpGame.h`), which is built from the same data:
   a walk that cannot be followed fails there. Add the new part to `PARTS` in
   `PokemonLGPE_AutoStory_Tests.cpp`.
