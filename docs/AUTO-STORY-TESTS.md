# Auto Story test list

One short list of every *Auto Story*: has it worked in the real game, what to start, how long it takes and what to watch. As of 2 January 2027.

FireRed/LeafGreen is the only one that reached the Champion in the real game. Scarlet/Violet, Legends: Z-A and Sword/Shield were played in part on a Switch. The others have never run on a console with AIPlaysAll, so a first run of any length is useful, also one that stops.

## The list

The last column is the number of the item with the full steps in [HARDWARE-TESTS.md](HARDWARE-TESTS.md).

| Game | State | Start with | How long | Watch | Steps |
|---|---|---|---|---|---|
| [FireRed/LeafGreen](FRLG-AUTOSTORY.md) | **Works** to the Champion and beyond, with some retries on the way | *Start a new game* (**deletes the save**), or go on from your save | About 39 hours to the Champion on a Switch | Squirtle, a Spanish game, and chapters 13 to 20 are tested least | 2.15 |
| Scarlet/Violet | **Partly**: the tutorial, two gyms and the first base of Team Star | A new game from segment 00, or go on from your save | The first segments (00 to 06) 45 minutes; the rest not measured | Kofu's wallet in segment 16, and every gym after it | 2.67q |
| [Legends: Z-A](LZA-AUTOSTORY.md) | **Partly**: a new game to Main Mission 3 | Checkpoints 01.00a to 03.11, then *Follow the Story* | 42 minutes to 03.11; the rest not measured | Main Missions 4 to 42 never ran on a console. Keep *Minimap Rotation* on Fixed | 2.22, 2.23 |
| [Legends: Z-A, Mega Dimension](LZA-MEGA-DIMENSION.md) | Not tested | *Auto Story: Mega Dimension*, with the expansion and a save in which the main story is done | Not measured | The first survey (Hyperspace Mission 1). Keep *Minimap Rotation* on Fixed; the game saves by itself | 2.23a |
| [Sword/Shield](SWSH-AUTOSTORY.md) | **Partly**: 00.00 to 01.02 work; it got stuck at Hop's house (01.03), which is repaired but not tried again yet | Checkpoints 00.00 to 01.16, with the game on the first tile | Not measured | Needs v0.3.29.3 or later. From 09.01 on, and from 07.09a to 07.09m, it looks for the way itself: the first time takes long, and it may stop there | 2.24, 2.24a, 2.24b |
| [Brilliant Diamond/Shining Pearl](BDSP-AUTOSTORY.md) | Not tested | Checkpoints 00.00 to 01.11, in English with Chimchar | Not measured | Needs a build after v0.3.28.6. It should end in Floaroma Town | 2.152 |
| [Let's Go, Pikachu!/Eevee!](LGPE-AUTOSTORY.md) | Not tested | Checkpoint 00.01 only, then 00.02 | Not measured | Needs a board that plays as a right Joy-Con. In 00.02: does the throw work? | 2.230a |
| [Legends: Arceus](LA-AUTOSTORY.md) | Not tested | Only the segment your save is in, best `M04_01` or `M05_01`, in English | Not measured | Stay near it and note where it stops | 2.222 |
| Emerald | Not tested | *Start a new game* (**deletes the save**), to the fifth badge (Norman) | Calculated: 3.5 to 4.5 hours of battles and training, without the walking | A lost battle now and then is normal: it tries again | 2.71 |
| Ruby, Sapphire | Not tested | Choose the game at *Game*, then *Start a new game* (**deletes the save**), to the fifth badge (Norman) | Calculated: 4.5 to 5.5 hours of play and training | With Treecko several tries against Flannery are normal | 2.272 |
| [Red, Blue, Yellow](RBY-AUTOSTORY.md), [Gold, Silver, Crystal](GSC-AUTOSTORY.md) | Not tested in the real game | The built-in mGBA without a save, with your own English game file | 10 to 40 minutes of play for each segment | Keep a copy of your `.sav` file first | 3.13a, 3.13b |
| [Platinum](PLATINUM-AUTOSTORY.md), [Diamond, Pearl](DIAMOND-PEARL-AUTOSTORY.md) | Not tested in the real game | The DS emulator inside the program with a core from RetroArch and your own American game file | Not measured | It plays on a copy of your save. Note the last part that it saved | 3.23, 3.24 |
| [Ultra Sun/Ultra Moon](3DS-TESTING.md#test-5-auto-story) | Not tested, and **only the beginning**: a new game to the first Pokémon. Played only in a made-up game | *Auto Story* on a 3DS or 2DS with Luma3DS, with a game without a save. After that *Record My Walk*, while you play on yourself | Not measured | Send us both files: the program has to learn the way. It may ask you to walk a piece by hand | 4.12, 4.14 |
| [Pokémon XD](ORRE-AUTOSTORY.md) | Not tested | The first chapter only, on a Switch 2 or a GameCube | Not measured | **Saves over your save**, and asks for help often the first time | 2.270 |
| [Pokémon Colosseum](ORRE-AUTOSTORY.md) | Not tested | The first chapter only, on a GameCube | Not measured | **Saves over your save**, and asks for help often the first time | 2.270 |

## Before you start

- For a new game on the Switch, use a user of the console without a save of that game. Then nothing is lost.
- Start the game once with that user, because AIPlaysAll takes the one who played last. For Brilliant Diamond and Shining Pearl, leave the game open. For Sword/Shield and Let's Go, close it again.
- Watch the first quarter of an hour.

## Tell us how it went

Send a [hardware report](https://github.com/MajorLOL/AIPlaysAll/issues/new?template=hardware_report.yml), also when it worked: the game, how far it got, how long it took and the build. Did it stop? Press *Copy for AI* and add that report, with the checkpoint or segment in the last lines of the log. Runs with proof go on the [hardware status board](HARDWARE-STATUS.md).
