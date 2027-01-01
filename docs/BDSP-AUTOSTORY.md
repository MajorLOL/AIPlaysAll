# Brilliant Diamond and Shining Pearl Auto Story

<!-- Made by sinnoh_storygen chapter-guide (SerialPrograms/Tools/SinnohStoryGen). Do not edit by hand: change Guide.cpp or the story there and run it again. -->

*Experimental.* Plays the story of Pokémon Brilliant Diamond or Shining Pearl, from a new game to the Hall of Fame, in the game's own tile under **Story**.

- **`00.00` to `01.11`** (the new game, the first badge, and on to Floaroma Town) come from [GamePilot](https://github.com/dayfine/GamePilot) by [dayfine](https://github.com/dayfine) (MIT), who played them on a Switch with Chimchar, in English.
- **From `02.01` on** the story was only played in a model of the game on a computer. Nobody has seen it on a console yet: expect it to stop somewhere, and keep an eye on it.

With AIPlaysAll nothing of it has run on a console: [items 2.152 to 2.154 of the test list](HARDWARE-TESTS.md) say what to try.

- [Before you start](#before-you-start)
- [When something goes wrong](#when-something-goes-wrong)
- [The AI rescues when stuck](#the-ai-rescues-when-stuck)
- [How it plays](#how-it-plays)
- [Where the story comes from](#where-the-story-comes-from)
- [The checkpoints](#the-checkpoints)

## Before you start

1. A new game (`00.00`) needs a user of the console **without a save of this game**. The program never deletes a save: a second user on the Switch is the safe way to try it. Start the game with that user first; for `00.00` it has to be running.
2. Set *Game Language*, *Player Look*, *Player Name* and *Starter Pokemon*. Names of places and items are only read in English. In another language the program goes by where things are on the screen, which nobody has tried yet.
3. *Checkpoints* is the part of the story to play. Start with `00.00` for a new game.

The program sets the options of the game itself: fast text, no battle effects, battle style *Set*, no nicknames, and **Autosave off**. The save that it goes back to is then always its own.

The program saves after every checkpoint and sets the start checkpoint to the next one. To go on after a stop, press Start again: it closes the game without saving, loads the save, and looks at the place on the save screen before it plays on.

**Saved by hand somewhere else?** Find the place under [The checkpoints](#the-checkpoints), stand there, save, and choose that checkpoint. The program can only see the name of the place, not which checkpoint a save belongs to.

## When something goes wrong

A checkpoint that fails loads the save before it and is played again, as often as *Attempts per Checkpoint* says. When it stops for good, the program takes a picture of the screen, goes to HOME and says at which checkpoint and step it was.

With *Start again by itself after an error* the programs page then presses Start again after a minute, at most 3 times an hour. When the board came loose from the computer, it waits until the board is back.

## The AI rescues when stuck

*Experimental, off by default, and only tried without a real model.* With *The AI rescues when stuck* on, [AI Plays](FEATURES.md) gets the game when a checkpoint used up its attempts: at the save before that checkpoint, with its steps and what went wrong as the goal. When it says that it is there, the program plays the next checkpoint and saves only when that passes. Each checkpoint is rescued once, and there are limits on the cost, the minutes and the rescues in a run.

## How it plays

- **Walks** go by the tiles of the map. The screen does not say on which tile the player stands, so a walk runs into walls on purpose now and then: there the program knows again where it is.
- **Trainers** who can see the player are fought where they stand; the list below has the ones that the walks pass. Wild battles on the way are run from.
- **Battles** use the best move against the Pokémon of that trainer, Potions when the HP gets low, and in the hard ones X items and Revives. The starter does nearly all of the work.
- **A second Pokémon:** with Turtwig or Piplup the program catches a Ponyta on Route 211 and trains it for Gardenia. From `08.05` on the Dialga or Palkia of the story helps.
- **Training and shopping** come at the start of a checkpoint: battles in the grass until the team has the level that the list names, and medicine from a Poké Mart. The levels come from [a simulation of the battles](../SerialPrograms/Tools/SinnohStoryGen/BattleSim/README.md), and are the highest of the three starters; [the table](../SerialPrograms/Tools/SinnohStoryGen/BattleSim/levels.md) has them for each starter, with the chance to win at a try.
- **Hidden moves** (Cut, Surf, Rock Climb and the others) are in the Pokétch in these games: no Pokémon has to know them, only the badge and the item count.
- **Pokémon Centers** are where most checkpoints end: healed, and saved in front of the door.
- **The end:** after the Champion the program watches the Hall of Fame and the credits. The game saves by itself there.

## Where the story comes from

It is made the way the [FireRed and LeafGreen AutoStory](FRLG-AUTOSTORY.md) is: a [generator](../SerialPrograms/Tools/SinnohStoryGen/README.md) plays the story in a model of the game, and what it did is what the program plays. Three things are different:

- **The maps and scenes are Diamond's.** There is no decompilation of Brilliant Diamond and Shining Pearl, and the maps, people and scripts inside the games are not public in a form that may be used here. The remakes keep the maps of Diamond and Pearl tile for tile, so the generator reads [pret/pokediamond](https://github.com/pret/pokediamond). What the remakes changed is only known where someone looked: up to `01.11`.
- **The teams below are Diamond's too.** Those of the Gym Leaders, Team Galactic and the League were compared with notes of speedruns of the remakes; the levels of the last battle with Barry are the remakes' own. The other trainers were not compared.
- **The player does not walk by tiles in the remakes**, so a walk is timed, where FireRed's counts steps.

## The checkpoints

Each one starts from the save at the end of the one before it. The small plans are drawn from the map: light is floor, gray is blocked, green is tall grass, blue is water, tan is a ledge, orange is a door or a way out; the red arrow is the player.

### Twinleaf Town to Jubilife City

| Checkpoint | Starts in | What happens |
|---|---|---|
| `00.00` | Twinleaf Town (Player House 2F), facing north<br><img src="images/bdsp-autostory/PlayerHouse2F_4_6_north.svg" width="170" alt="Plan of where 00.00 starts"> | New game: the intro and the settings |
| `00.01` | Twinleaf Town (Player House 2F), facing north<br><img src="images/bdsp-autostory/PlayerHouse2F_4_6_north.svg" width="170" alt="Plan of where 00.01 starts"> | Bedroom to the Verity Lakefront |
| `00.02` | Verity Lakefront, facing north<br><img src="images/bdsp-autostory/VerityLakefront_17_14_north.svg" width="170" alt="Plan of where 00.02 starts"> | Lake Verity: the starter and the Starly battle<br>**Battle:** Starly 2 |
| `00.03` | Verity Lakefront, facing south<br><img src="images/bdsp-autostory/VerityLakefront_17_14_south.svg" width="170" alt="Plan of where 00.03 starts"> | Back to Sandgem: Rowan, Dawn and the Pokedex |
| `00.04` | Sandgem Town (Rowans Lab), facing south<br><img src="images/bdsp-autostory/RowansLab_7_6_south.svg" width="170" alt="Plan of where 00.04 starts"> | Home to Mom, then Dawn's catching tutorial on Route 202<br>Gets Parcel, 5 Poké Balls |
| `00.04b` | Route 202, facing north<br><img src="images/bdsp-autostory/Route202_19_27_north.svg" width="170" alt="Plan of where 00.04b starts"> | After the catch: train and heal in Sandgem |
| `00.04c` | Sandgem Town, facing south<br><img src="images/bdsp-autostory/SandgemTown_17_11_south.svg" width="170" alt="Plan of where 00.04c starts"> | Poke Mart lady for Potions, back to Route 202's save spot<br>Gets Potion |
| `00.04d` | Route 202, facing east<br><img src="images/bdsp-autostory/Route202_30_24_east.svg" width="170" alt="Plan of where 00.04d starts"> | Route 202's trainers, Dawn in Jubilife<br>3 trainers, up to level 5 |
| `00.05` | Jubilife City, facing north<br><img src="images/bdsp-autostory/JubilifeCity_47_60_north.svg" width="170" alt="Plan of where 00.05 starts"> | Jubilife: the Center, the Trainers' School and the Town Map<br>Gets Town Map |
| `00.05b` | Jubilife City, facing south<br><img src="images/bdsp-autostory/JubilifeCity_40_41_south.svg" width="170" alt="Plan of where 00.05b starts"> | Jubilife: the president and the clowns' coupons<br>Gets Coupon 1, Coupon 3, Coupon 2 |
| `00.05c` | Jubilife City, facing north<br><img src="images/bdsp-autostory/JubilifeCity_15_19_north.svg" width="170" alt="Plan of where 00.05c starts"> | Jubilife: the Poketch, up to the street east to Route 203 |

### Oreburgh City, the first badge (Rock)

| Checkpoint | Starts in | What happens |
|---|---|---|
| `01.01` | Jubilife City, facing east<br><img src="images/bdsp-autostory/JubilifeCity_58_22_east.svg" width="170" alt="Plan of where 01.01 starts"> | Jubilife to Barry<br>**Battle:** Barry (Starly 7, Piplup 9) |
| `01.02` | Route 203, facing east<br><img src="images/bdsp-autostory/Route203_5_18_east.svg" width="170" alt="Plan of where 01.02 starts"> | Route 203 to Oreburgh<br>Gets TM98 Rock Smash |
| `01.02b` | Oreburgh City, facing east<br><img src="images/bdsp-autostory/OreburghCity_23_23_east.svg" width="170" alt="Plan of where 01.02b starts"> | Oreburgh Center heal |
| `01.03` | Oreburgh City, facing south<br><img src="images/bdsp-autostory/OreburghCity_47_21_south.svg" width="170" alt="Plan of where 01.03 starts"> | Oreburgh Mine to Roark |
| `01.03b` | Oreburgh City, facing south<br><img src="images/bdsp-autostory/OreburghCity_47_21_south.svg" width="170" alt="Plan of where 01.03b starts"> | Oreburgh Mine training (Chimchar) |
| `01.04` | Oreburgh City, facing south<br><img src="images/bdsp-autostory/OreburghCity_47_21_south.svg" width="170" alt="Plan of where 01.04 starts"> | Oreburgh Gym<br>1 trainer, up to level 8<br>**Battle:** Roark (Geodude 12, Onix 12, Cranidos 14)<br>**Coal Badge**<br>Gets TM76 |
| `01.05` | Oreburgh City (Oreburgh Gym), facing north<br><img src="images/bdsp-autostory/OreburghGym_5_4_north.svg" width="170" alt="Plan of where 01.05 starts"> | Oreburgh to Route 203 |
| `01.06` | Route 203, facing west<br><img src="images/bdsp-autostory/Route203_55_9_west.svg" width="170" alt="Plan of where 01.06 starts"> | Route 203 to Jubilife |
| `01.07` | Jubilife City, facing north<br><img src="images/bdsp-autostory/JubilifeCity_47_8_north.svg" width="170" alt="Plan of where 01.07 starts"> | Jubilife: Rowan, Dawn and the Galactic grunts<br>**Battle:** two Grunts, together with Dawn (Zubat 9; Wurmple 9)<br>Gets Fashion Case |
| `01.08` | Jubilife City, facing south<br><img src="images/bdsp-autostory/JubilifeCity_46_5_south.svg" width="170" alt="Plan of where 01.08 starts"> | Jubilife to the Ravaged Path<br>1 trainer, up to level 7 |
| `01.09` | Ravaged Path, facing north<br><img src="images/bdsp-autostory/RavagedPath_19_50_north.svg" width="170" alt="Plan of where 01.09 starts"> | Ravaged Path<br>Uses Rock Smash |
| `01.10` | Route 204, facing south<br><img src="images/bdsp-autostory/Route204North_20_26_south.svg" width="170" alt="Plan of where 01.10 starts"> | Route 204 to Floaroma<br>1 trainer, up to level 7 |
| `01.11` | Floaroma Town, facing east<br><img src="images/bdsp-autostory/FloaromaTown_11_29_east.svg" width="170" alt="Plan of where 01.11 starts"> | Floaroma's old couple |

### Eterna City, the second badge (Grass)

| Checkpoint | Starts in | What happens |
|---|---|---|
| `02.01` | Floaroma Town, facing north<br><img src="images/bdsp-autostory/FloaromaTown_4_26_north.svg" width="170" alt="Plan of where 02.01 starts"> | Floaroma Meadow: two Grunts and the Works Key<br>2 trainers, up to level 11<br>Gets Works Key, Honey |
| `02.02` | Floaroma Town, facing south<br><img src="images/bdsp-autostory/FloaromaTown_16_27_south.svg" width="170" alt="Plan of where 02.02 starts"> | Valley Windworks: Commander Mars<br>Shops, to have 6 Super Potions<br>2 trainers, up to level 11<br>**Battle:** Commander Mars (Zubat 14, Purugly 16) |
| `02.03` | Floaroma Town, facing south<br><img src="images/bdsp-autostory/FloaromaTown_16_27_south.svg" width="170" alt="Plan of where 02.03 starts"> | Eterna Forest with Cheryl, to Eterna City<br>Trains to level 17: Route 205<br>5 trainers, up to level 15 |
| `02.04` | Eterna City, facing south<br><img src="images/bdsp-autostory/EternaCity_17_19_south.svg" width="170" alt="Plan of where 02.04 starts"> | Eterna Gym: Gardenia<br>Shops, to have 6 Poké Balls, 9 Super Potions<br>Trains to level 20: Route 211<br>4 trainers, up to level 17<br>**Battle:** Gardenia (Cherubi 19, Turtwig 19, Roserade 22)<br>**Forest Badge**<br>Gets TM86, TM93 Cut |

### Veilstone City, the third badge (Fighting)

| Checkpoint | Starts in | What happens |
|---|---|---|
| `03.01` | Eterna City, facing south<br><img src="images/bdsp-autostory/EternaCity_17_19_south.svg" width="170" alt="Plan of where 03.01 starts"> | Team Galactic's building in Eterna City: Commander Jupiter<br>Shops, to have 8 Super Potions<br>Trains to level 23: Route 211<br>Uses Cut<br>4 trainers, up to level 15<br>**Battle:** Commander Jupiter (Zubat 18, Skuntank 20) |
| `03.02` | Eterna City, facing south<br><img src="images/bdsp-autostory/EternaCity_17_19_south.svg" width="170" alt="Plan of where 03.02 starts"> | The Explorer Kit, the Bicycle and the Cycling Road<br>Trains to level 28: Route 211<br>Gets Explorer Kit, Bicycle, Vs. Seeker |
| `03.03` | Route 207, facing north<br><img src="images/bdsp-autostory/Route207_14_4_north.svg" width="170" alt="Plan of where 03.03 starts"> | Mt. Coronet to Hearthome City: Barry<br>5 trainers, up to level 19<br>**Battle:** Barry (Starly 19, Roselia 20, Ponyta 20, Prinplup 21) |
| `03.04` | Hearthome City, facing south<br><img src="images/bdsp-autostory/HearthomeCity_17_26_south.svg" width="170" alt="Plan of where 03.04 starts"> | Route 209 and the Lost Tower: Strength<br>Shops, to have 8 Super Potions<br>3 trainers, up to level 19<br>Gets TM96 Strength, Cleanse Tag |
| `03.05` | Solaceon Town, facing south<br><img src="images/bdsp-autostory/SolaceonTown_22_17_south.svg" width="170" alt="Plan of where 03.05 starts"> | Route 210 and Route 215 to Veilstone City<br>Trains to level 35: Route 209<br>Uses Cut<br>4 trainers, up to level 23 |
| `03.06` | Veilstone City, facing south<br><img src="images/bdsp-autostory/VeilstoneCity_45_36_south.svg" width="170" alt="Plan of where 03.06 starts"> | Veilstone Gym: Maylene<br>Shops, to have TM35 Flamethrower, 2 X Defenses, 2 X Sp. Atks, 1 X Speed, 10 Super Potions<br>Trains to level 32: Route 215<br>4 trainers, up to level 28<br>**Battle:** Maylene (Meditite 27, Machoke 27, Lucario 30)<br>**Cobble Badge**<br>Gets TM60 |

### Pastoria City, the fourth badge (Water), and Celestic Town

| Checkpoint | Starts in | What happens |
|---|---|---|
| `04.01` | Veilstone City, facing south<br><img src="images/bdsp-autostory/VeilstoneCity_12_36_south.svg" width="170" alt="Plan of where 04.01 starts"> | The warehouse of Veilstone City with Dawn: Fly<br>**Battle:** two Grunts, together with Dawn (Beautifly 25, Stunky 25; Dustox 25, Croagunk 25)<br>Gets TM94 Fly |
| `04.02` | Veilstone City, facing south<br><img src="images/bdsp-autostory/VeilstoneCity_45_36_south.svg" width="170" alt="Plan of where 04.02 starts"> | Route 214, Valor Lakefront and Route 213 to Pastoria City<br>Shops, to have 2 X Attacks, 3 X Defenses, 6 X Sp. Atks, 2 X Sp. Defs, 4 X Speeds, 12 Super Potions, 3 Revives<br>5 trainers, up to level 24 |
| `04.03` | Pastoria City, facing south<br><img src="images/bdsp-autostory/PastoriaCity_24_16_south.svg" width="170" alt="Plan of where 04.03 starts"> | Pastoria Gym: Wake<br>1 trainer, up to level 24<br>**Battle:** Wake (Gyarados 27, Quagsire 27, Floatzel 30)<br>**Fen Badge**<br>Gets TM55 |
| `04.04` | Pastoria City, facing south<br><img src="images/bdsp-autostory/PastoriaCity_24_16_south.svg" width="170" alt="Plan of where 04.04 starts"> | After the Grunt to Valor Lakefront: the Secret Medicine<br>Fly to Solaceon Town<br>1 trainer, up to level 25<br>**Battle:** Barry (Starly 26, Roselia 25, Ponyta 25, Prinplup 28)<br>Gets Secret Medicine |
| `04.05` | Solaceon Town, facing south<br><img src="images/bdsp-autostory/SolaceonTown_22_17_south.svg" width="170" alt="Plan of where 04.05 starts"> | The Psyduck of Route 210, to Celestic Town<br>Uses Cut<br>5 trainers, up to level 29<br>Gets Old Charm |
| `04.06` | Celestic Town, facing south<br><img src="images/bdsp-autostory/CelesticTown_24_27_south.svg" width="170" alt="Plan of where 04.06 starts"> | The ruins of Celestic Town: Surf<br>1 trainer, up to level 27<br>Gets TM95 Surf |

### Hearthome City, the fifth badge (Ghost)

| Checkpoint | Starts in | What happens |
|---|---|---|
| `05.01` | Celestic Town, facing south<br><img src="images/bdsp-autostory/CelesticTown_15_9_south.svg" width="170" alt="Plan of where 05.01 starts"> | Hearthome Gym: Fantina<br>Fly to Hearthome City<br>**Battle:** Fantina (Drifblim 32, Gengar 34, Mismagius 36)<br>**Relic Badge**<br>Gets TM65 |

### Canalave City, the sixth badge (Steel)

| Checkpoint | Starts in | What happens |
|---|---|---|
| `06.01` | Hearthome City, facing south<br><img src="images/bdsp-autostory/HearthomeCity_17_26_south.svg" width="170" alt="Plan of where 06.01 starts"> | Route 218 to Canalave City: Barry<br>Shops, to have 8 Hyper Potions, 3 Revives<br>Fly to Jubilife City<br>Uses Surf<br>**Battle:** Barry (Staravia 31, Roselia 32, Heracross 30, Ponyta 32, Prinplup 35) |
| `06.02` | Canalave City, facing south<br><img src="images/bdsp-autostory/CanalaveCity_26_19_south.svg" width="170" alt="Plan of where 06.02 starts"> | Canalave Gym: Byron<br>6 trainers, up to level 33<br>**Battle:** Byron (Bronzor 36, Steelix 36, Bastiodon 39)<br>**Mine Badge**<br>Gets TM91 |
| `06.03` | Canalave City, facing south<br><img src="images/bdsp-autostory/CanalaveCity_26_19_south.svg" width="170" alt="Plan of where 06.03 starts"> | The library of Canalave City: the three lakes |

### The three lakes, and Snowpoint City, the seventh badge (Ice)

| Checkpoint | Starts in | What happens |
|---|---|---|
| `07.01` | Canalave City, facing south<br><img src="images/bdsp-autostory/CanalaveCity_26_19_south.svg" width="170" alt="Plan of where 07.01 starts"> | Lake Valor: Commander Saturn<br>Shops, to have 10 Hyper Potions, 3 Revives<br>Trains to level 44: Route 218<br>Fly to Pastoria City<br>1 trainer, up to level 36<br>**Battle:** Commander Saturn (Kadabra 35, Bronzor 35, Toxicroak 37) |
| `07.02` | Valor Lakefront, facing east<br><img src="images/bdsp-autostory/ValorLakefront_45_25_east.svg" width="170" alt="Plan of where 07.02 starts"> | Lake Verity: Commander Mars<br>Fly to Twinleaf Town<br>Uses Surf<br>2 trainers, up to level 33<br>**Battle:** Commander Mars (Golbat 37, Bronzor 37, Purugly 39) |
| `07.03` | Verity Lakefront, facing south<br><img src="images/bdsp-autostory/VerityLakefront_17_11_south.svg" width="170" alt="Plan of where 07.03 starts"> | Through Mt. Coronet to Route 217: Rock Climb<br>Fly to Celestic Town<br>Uses Strength<br>4 trainers, up to level 38<br>Gets TM100 Rock Climb |
| `07.04` | Snowpoint City, facing south<br><img src="images/bdsp-autostory/SnowpointCity_27_42_south.svg" width="170" alt="Plan of where 07.04 starts"> | Snowpoint Gym: Candice<br>Shops, to have 10 Hyper Potions, 3 Revives<br>Trains to level 55: Acuity Lakefront<br>**Battle:** Candice (Snover 38, Sneasel 38, Medicham 40, Abomasnow 42)<br>**Icicle Badge**<br>Gets TM72 |
| `07.05` | Snowpoint City, facing south<br><img src="images/bdsp-autostory/SnowpointCity_27_42_south.svg" width="170" alt="Plan of where 07.05 starts"> | Lake Acuity: Jupiter and Barry |

### Team Galactic and the Spear Pillar

| Checkpoint | Starts in | What happens |
|---|---|---|
| `08.01` | Acuity Lakefront, facing south<br><img src="images/bdsp-autostory/AcuityLakefront_23_47_south.svg" width="170" alt="Plan of where 08.01 starts"> | The Storage Key and the Galactic Key<br>Fly to Veilstone City<br>3 trainers, up to level 37<br>Gets Storage Key, Galactic Key |
| `08.02` | Veilstone City, facing south<br><img src="images/bdsp-autostory/VeilstoneCity_45_36_south.svg" width="170" alt="Plan of where 08.02 starts"> | Galactic HQ: Cyrus and Commander Saturn<br>Shops, to have TM13 Ice Beam, TM24 Thunderbolt, 3 X Attacks, 7 X Defenses, 14 X Sp. Atks, 5 X Sp. Defs, 8 X Speeds, 3 Revives, 8 Hyper Potions<br>4 trainers, up to level 36<br>**Battle:** Cyrus (Murkrow 40, Golbat 40, Sneasel 43); then Commander Saturn (Kadabra 38, Bronzor 38, Toxicroak 40)<br>Gets Master Ball |
| `08.03` | Veilstone City, facing south<br><img src="images/bdsp-autostory/VeilstoneCity_45_36_south.svg" width="170" alt="Plan of where 08.03 starts"> | Up Mt. Coronet<br>Shops, to have 8 Hyper Potions, 8 Max Potions<br>Fly to Hearthome City<br>Uses Surf, Rock Climb<br>5 trainers, up to level 40 |
| `08.04` | Mt. Coronet (Mt Coronet 6F), facing west<br><img src="images/bdsp-autostory/MtCoronet6F_10_24_west.svg" width="170" alt="Plan of where 08.04 starts"> | Spear Pillar: Mars, Jupiter, Cyrus and Dialga or Palkia<br>3 trainers, up to level 38<br>**Battle:** Commander Mars and Commander Jupiter, together with Barry (Bronzor 41, Golbat 42, Purugly 45; Bronzor 41, Golbat 41, Skuntank 46); then Cyrus (Honchkrow 45, Crobat 46, Gyarados 45, Weavile 48); then Dialga (Shining Pearl: Palkia) 47 |

### Sunyshore City, the eighth badge (Electric)

| Checkpoint | Starts in | What happens |
|---|---|---|
| `08.05` | Mt. Coronet (Mt Coronet Outside North), facing west<br><img src="images/bdsp-autostory/MtCoronetOutsideNorth_13_19_west.svg" width="170" alt="Plan of where 08.05 starts"> | Route 222 to Sunyshore City<br>Fly to Pastoria City<br>Uses Rock Smash<br>1 trainer, up to level 43 |
| `08.06` | Sunyshore City, facing south<br><img src="images/bdsp-autostory/SunyshoreCity_28_49_south.svg" width="170" alt="Plan of where 08.06 starts"> | Sunyshore Gym: Volkner<br>Shops, to have 12 Hyper Potions<br>7 trainers, up to level 44<br>**Battle:** Volkner (Raichu 46, Ambipom 47, Octillery 47, Luxray 49)<br>**Beacon Badge**<br>Gets TM57, TM99 Waterfall |

### Victory Road

| Checkpoint | Starts in | What happens |
|---|---|---|
| `09.01` | Sunyshore City, facing south<br><img src="images/bdsp-autostory/SunyshoreCity_28_49_south.svg" width="170" alt="Plan of where 09.01 starts"> | Route 223 to the Pokemon League<br>Shops, to have 16 Full Restores<br>Uses Surf, Waterfall<br>2 trainers, up to level 43 |
| `09.02` | Pokémon League, facing south<br><img src="images/bdsp-autostory/PokemonLeague_10_55_south.svg" width="170" alt="Plan of where 09.02 starts"> | Victory Road<br>Trains to level 70: Victory Road<br>Uses Rock Climb, Rock Smash, Strength, Surf, Waterfall<br>8 trainers, up to level 49 |

### The Pokémon League

| Checkpoint | Starts in | What happens |
|---|---|---|
| `09.03` | Pokémon League, facing west<br><img src="images/bdsp-autostory/PokemonLeague_21_38_west.svg" width="170" alt="Plan of where 09.03 starts"> | The Pokemon League: Barry<br>Uses Surf, Waterfall<br>**Battle:** Barry (Staraptor 49, Roserade 49, Heracross 51, Rapidash 49, Snorlax 52, Empoleon 55) |
| `09.04` | Pokémon League (Pokemon League North Pokecenter 1F), facing north<br><img src="images/bdsp-autostory/PokemonLeagueNorthPokecenter1F_4_6_north.svg" width="170" alt="Plan of where 09.04 starts"> | The Elite Four and Cynthia<br>Shops, to have 3 Revives, 25 Full Restores<br>**Battle:** Aaron (Dustox 53, Beautifly 53, Vespiquen 54, Heracross 54, Drapion 57); then Bertha (Quagsire 55, Sudowoodo 56, Golem 56, Whiscash 55, Hippowdon 59); then Flint (Rapidash 58, Steelix 57, Drifblim 58, Lopunny 57, Infernape 61); then Lucian (Mr. Mime 59, Girafarig 59, Medicham 60, Alakazam 60, Bronzong 63); then Cynthia (Spiritomb 61, Roserade 60, Gastrodon 60, Lucario 63, Milotic 63, Garchomp 66) |
