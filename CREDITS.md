# AIPlaysAll: credits

Whose work is in AIPlaysAll: the projects it is built on, the code and data taken from others, and every library, typeface and tool that comes along, with its license. **This is the one place where credits are kept:** the README, the window **About** and the `Licenses` folder of the builds all point here. The people who tested it have a list of their own: [docs/TESTERS.md](docs/TESTERS.md).

Is something of yours missing here, or is it credited wrongly? Please [open an issue](https://github.com/MajorLOL/AIPlaysAll/issues): it will be corrected.

## Built on Pokémon Automation

AIPlaysAll is a personal fork of [Pokémon Automation](https://github.com/PokemonAutomation/Arduino-Source)'s SerialPrograms, Copyright (c) 2021 Alexander J. Yee, MIT license ([LICENSE](LICENSE)). The programs for the Switch games, the image reading, the firmware of the boards and most of the framework are the work of that team and its contributors. AIPlaysAll's own changes and additions are Copyright (c) 2026 MajorLOL, under the same license; [CHANGES.md](CHANGES.md) says what differs.

- The pictures and models the programs read the games with, and the firmware of the boards, come from its repository [Packages](https://github.com/PokemonAutomation/Packages). They are **for non-commercial use**. The program downloads what is not in its build from Pokémon Automation's GitHub and checks each file by its SHA-256. Its menu sprites for Pokémon Champions come from the [Bulbagarden Archives](https://archives.bulbagarden.net).
- The Legends: Arceus Seed Finder is a port of the PLA-SeedFinder by Mysticial, in [PokemonAutomation/Experimental](https://github.com/PokemonAutomation/Experimental): BSD 3-Clause, Copyright (c) 2022 Pokémon Automation (`PLA-SeedFinder-BSD-3-Clause.txt`).
- A tiny part of Pokémon Automation is not open source: by its own README, "mostly related to telemetry and internal research experiments". That part is not in this repository, so a build of AIPlaysAll does not contain it.
- The color measurements of ten capture cards in the minimap reader of Legends: Z-A (`PokemonLZA_MinimapReader.cpp`, and four of them in its tests) come from [PokemonAutomation/CommandLineTests](https://github.com/PokemonAutomation/CommandLineTests), `CaptureCardCalibration/color_profile_to_transform.json`, commit `430b560e`. That repository names no license.

## Code and data from other projects

<!-- For a maintainer: one entry per project or person, "- **name**: what it is",
     with the source, the license and the files on the indented lines below it.
     The program reads the names of the lines of this form under this heading for
     About (SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Testers.cpp). Add the
     entry in the same PR that takes the code. -->

- **dayfine**: the bridge to the emulator mGBA, fifteen FireRed and LeafGreen screen readers, the RNG target search, and the Auto Stories of Legends: Z-A, of Sword and Shield, and of Brilliant Diamond and Shining Pearl as far as Floaroma Town

  From [dayfine/Arduino-Source](https://github.com/dayfine/Arduino-Source), a fork of Pokémon Automation, with ideas from [GamePilot](https://github.com/dayfine/GamePilot). MIT (`dayfine-MIT-License.txt`).
  - The mGBA bridge and controller: the folder [mGBA](mGBA/README.md), `Controllers/MgbaLink`, `NintendoSwitch/Controllers/MgbaLink`, `VideoSource_MgbaLink` (branches `agents` and `lab/mgba-frlg`).
  - The screen readers in `PokemonFRLG/Inference` and `Overworld` (branch `frlg/mail-glitch-activation`): PcScreenReader, ItemListReader, MoneyBoxReader, NamingScreenDetector, OptionMenuReader, PartyMemberMenuReader, SaveCardReader, SummaryMovesReader, TeachScreenReader, TeachTextReader, BattleFlashWatcher, BattleHpBarReader, BattleScreenDetector, BattleTextBoxDetector and PokemonCenterFloorReader. They are tested on pictures from [dayfine/CommandLineTests](https://github.com/dayfine/CommandLineTests).
  - RngTargetSearch, RngPlan and RngPlanTracker in `PokemonFRLG/Programs/RngManipulation`.
  - The Auto Story of Legends: Z-A ([pull request #644](https://github.com/dayfine/Arduino-Source/pull/644) of the fork, branch `plza/lean`, commit `f398f80c`): `PokemonLZA/Programs/AutoStory` with its 27 checkpoints, the readers it uses in `PokemonLZA/Inference`, `Pokemon/AutoStory` (the engine), `CommonTools/ScreenEvents`, `CommonTools/ScreenMachine` and the reader and typing of the Switch's keyboard (`NintendoSwitch_SystemKeyboard*`). Later fixes from [GamePilot](https://github.com/dayfine/GamePilot), where the same story is played on. Its frames are in dayfine's CommandLineTests too (branch `plza/autostory`).
  - The way to a Mystery Gift in Legends: Z-A, also with a code ([GamePilot](https://github.com/dayfine/GamePilot), commit `6ce8851c`, MIT): which screens there are, where they show what, in which order to press, and which keys of the console's keyboard type for a code, written anew in C++ in `PokemonLZA/Programs/MysteryGift`, `PokemonLZA_MysteryGiftScreens` and `PokemonLZA_GiftCodeKeyboard`. The tests use GamePilot's frames of it.
  - Parts of the programs for Brilliant Diamond and Shining Pearl ([GamePilot](https://github.com/dayfine/GamePilot), commit `ef358e1`, MIT): the digging and the way through the Grand Underground, the legendary Pokémon of Ramanas Park, and the bars, the menu and the list of moves in a battle, written anew in C++ from its OCaml in `PokemonBDSP/Programs/Underground`, `PokemonBDSP/Inference/Underground`, `PokemonBDSP/Inference/Battles` and `PokemonBDSP_StaticSpot*`.
  - The Auto Story of Sword and Shield ([GamePilot](https://github.com/dayfine/GamePilot), commit `6ce8851c`, MIT): the checkpoints 00.00 through 08.04 (the fifth badge; without 01.26 to 01.29 and 07.09a to 07.09m), and how it walks, reads the screens and the names of the areas, gets through texts, battles, trains, boxes and the Gym missions and makes a new game, written anew in C++ from its OCaml in `PokemonSwSh/Programs/AutoStory`. Its frames are used by the tests, from GamePilot itself.
  - The Auto Story of Brilliant Diamond and Shining Pearl ([Arduino-Source](https://github.com/dayfine/Arduino-Source), commit `09206e3c`, [GamePilot](https://github.com/dayfine/GamePilot), commit `4f956a9b`, and [PokemonSimulation](https://github.com/dayfine/PokemonSimulation), commit `22fdd543`, all MIT): the checkpoints 00.00 through 01.11 with their maps and notes, `PokemonBDSP/Programs/AutoStory` (walks, scenes, battles, menus, and the simulation that tests them), `Pokemon/Navigation` and `NintendoSwitch_HomeTileReader`. The teams of the trainers in the remakes whom a speedrun meets are from PokemonSimulation too (`SerialPrograms/Tools/SinnohStoryGen/BattleSim/bdsp-trainers.json`). The checkpoints from 02.01 on, their generator and what they need more in the program were made here. Its frames are in dayfine's CommandLineTests (branches `bdsp/menu-french-cursor` and `bdsp/autostory-move-menus`).

- **theAstroGoth**: the RNG programs of Brilliant Diamond and Shining Pearl

  From [theAstroGoth/Arduino-Source](https://github.com/theAstroGoth/Arduino-Source/tree/blinks), a fork of Pokémon Automation, branch `blinks`, commit `18ae01b`. MIT, the same license text as Pokémon Automation's. The files: Starter, Static, Wild, Fishing, Egg and Fossil RNG and State Recovery in `PokemonBDSP/Programs/RngManipulation`, and what they use in `PokemonBDSP/Rng`, `PokemonBDSP/Inference/Rng` and `PokemonBDSP_RngOptions.*`; AIPlaysAll added more Pokémon to Static RNG, and the translations.

- **RidoKilos**: the Slot Machine Farmer for FireRed and LeafGreen

  From [RidoKilos/Arduino-Source](https://github.com/RidoKilos/Arduino-Source/tree/frlg-slot-machine-rng-experimental), a fork of Pokémon Automation, branches `frlg-slot-machine-farmer-pr` (commit `8e3bc675`) and `frlg-slot-machine-rng-experimental` (commit `ed67f3f5`). MIT, the same license text as Pokémon Automation's. The files: `PokemonFRLG_SlotMachine*` and `PokemonFRLG_SlotReelReader.*`; AIPlaysAll added the icons of FireRed, the tests, the translations and a change to the coin target.

- **RegiBot**: the models that find things on the screen of Pokémon GO

  From [Juancavr6/RegiBot](https://github.com/Juancavr6/RegiBot), MIT, Copyright (c) 2025 Juancavr6. The program downloads them, converted to ONNX, from a release of AIPlaysAll. The license text: [Mobile/NOTICE.md](Mobile/NOTICE.md) (`PokemonGO-NOTICE.md`).

- **PvPoke**: the species, moves and rankings for the Pokémon GO battles

  From [pvpoke/pvpoke](https://github.com/pvpoke/pvpoke), MIT, Copyright (c) 2019 pvpoke. In `Mobile/models/battle_data.json`, which the program carries. The license text: [Mobile/NOTICE.md](Mobile/NOTICE.md) (`PokemonGO-NOTICE.md`).

- **IEVR Helper**: the order of the presses and the times of *Ryry Noodles* and *Hecaton Stairway* for Inazuma Eleven: Victory Road

  From [veerack/ievr-automatch](https://github.com/veerack/ievr-automatch), MIT, Copyright (c) 2025 veerack (`ievr-automatch-MIT.txt`), its `base/ramen.py`, `base/beans/blue.py` and `base/settings.py`; written anew in C++ in `AIPlaysAll_InazumaEleven.*`. Its part for ranked matches online was left out.

- **Vanilla**: the library that lets a Raspberry Pi be the GamePad of a Wii U

  From [vanilla-wiiu/vanilla](https://github.com/vanilla-wiiu/vanilla), GPL-2.0. Only the separate bridge in [WiiU/vanilla-bridge](WiiU/vanilla-bridge) uses it, which is GPL-2.0 for that reason; it is not part of the builds.

- **ArknightsAutoHelper and arknights-macro**: where the buttons without words are in Arknights

  From [ninthDevilHAUNSTER/ArknightsAutoHelper](https://github.com/ninthDevilHAUNSTER/ArknightsAutoHelper), MIT, Copyright (c) 2019 ShaoBaoBaoEr (`ArknightsAutoHelper-MIT.txt`), and [aynh/arknights-macro](https://github.com/aynh/arknights-macro), MIT, Copyright (c) 2024 Ahmad Yasser (`arknights-macro-MIT.txt`). A few places on the screen in `AIPlaysAll_ArknightsPlay.cpp` follow theirs (the tick of a recruitment, the arrows of its hours, the first friend's base), and `AIPlaysAll_ArknightsWorkshop.cpp` finds the Workshop with ArknightsAutoHelper's layout of the Base; the program itself is AIPlaysAll's own. Their pictures are not here.

- **Arknights-Tile-Pos**: where the tiles of a battle of Arknights are on the screen, and the maps of its stages

  From [yuanyan3060/Arknights-Tile-Pos](https://github.com/yuanyan3060/Arknights-Tile-Pos), commit `dda195df`, MIT, Copyright (c) 2022 yuanyan3060 (`Arknights-Tile-Pos-MIT.txt`). `AIPlaysAll_ArknightsMap.cpp` works out a tile with the camera that it describes, and `Resources/arknights-maps.txt` was made from its `levels.json` (size, camera and the high tiles of 483 stages). Its four example pictures were used once, to check the places, and are not here.

- **island-finder**: how the Island Finder for Animal Crossing: New Horizons reads the maps and gets to them

  From [loopwic/island-finder](https://github.com/loopwic/island-finder), MIT, Copyright (c) 2026 Island Finder contributors (`island-finder-MIT.txt`). Rewritten in C++ from its `vision_service/analyzer.py`, `screen_classifier.py`, `input_planner.py` and parts of `backend.py` and `candidate_ocr.py`, in `AIPlaysAll_IslandFinder*`. Its pictures are not under that license and are not here.

- **animal-crossing**: the names of the villagers in seven languages, for the Villager Hunter of Animal Crossing: New Horizons

  From [Norviah/animal-crossing](https://github.com/Norviah/animal-crossing), MIT, Copyright (c) 2020 Norviah (`animal-crossing-MIT.txt`). The names in `AIPlaysAll_VillagerNames.cpp` come from its data, and that data from two spreadsheets of the community that it asks to be named: [Animal Crossing: New Horizons](https://docs.google.com/spreadsheets/d/1mo7myqHry5r_TKvakvIhHbcEAEQpSiNoNQoIS8sMpvM) and [Translations](https://docs.google.com/spreadsheets/d/1MMbsvDfu59OY9YBEAfHhFJ6O8vRTllNFgMrX7RBZuyI). Its pictures are not here.

- **Pokecon-BDSPRNG**: how Brilliant Diamond and Shining Pearl make the ID of the player, for the SID Finder of those games

  From [niart120/Pokecon-BDSPRNG](https://github.com/niart120/Pokecon-BDSPRNG), MIT, Copyright (c) 2023 niart120 (`Pokecon-BDSPRNG-MIT.txt`), its `bdsprnglib/starterrng/idgeneratorext.py` and `bdsprnglib/rng/xorshift.py`; written anew in C++ in `PokemonBDSP_SidSearch.*`.

- **sunbreak-augment-automation**: how Qurious Crafting for Monster Hunter Rise: Sunbreak reads the results and goes through the questions

  From [pace-menggoyang/sunbreak-augment-automation](https://github.com/pace-menggoyang/sunbreak-augment-automation), MIT, Copyright (c) 2026 pace-menggoyang (`sunbreak-augment-automation-MIT.txt`), made for the game on a PC. Written anew in C++ from its `state_machine.py`, `ocr.py`, `decision.py`, `configs/regions.yaml` and the names in `data/skills.json`, in `AIPlaysAll_Qurious*`. Its pictures are not here.

- **Fate/Grand Automata (FGA)**: how the programs for Fate/Grand Order find their way through the game, and the small pictures of its buttons

  From [Fate-Grand-Automata/FGA](https://github.com/Fate-Grand-Automata/FGA), commit `dab8df3b`, MIT, Copyright (c) 2017 Jerry Ho 何建霖 (`FGA-MIT.txt`). Written anew in C++ from its Kotlin (the module `scripts`: the places on the screen, the order of the steps, the skill command and the card priority) in `AIPlaysAll/FateGrandOrder`. The pictures of the buttons and of the supports are not here: a program downloads them from that commit the first time, each with a check that it is the right file. They show parts of the game and belong to its owners; FGA's license is for FGA's own work. The list of their names and SHA-256, which also gives the names of the Servants and Craft Essences to choose from, is in `FateGrandOrder_PictureList.cpp`.

- **yatsuna827**: how Pokémon XD and Pokémon Colosseum draw their random teams, Pokémon and IDs, for the RNG programs of both games

  From six projects, all MIT, Copyright (c) 2021, 2022, 2024 and 2025 yatsuna827 (`yatsuna827-MIT.txt`, with the year of each). Written anew in C++ from their C# and Python:
  - [PokemonXDRNGLibrary](https://github.com/yatsuna827/PokemonXDRNGLibrary), commit `4d8338c9`: the teams of a quick battle, what each menu takes, and the Shadow Pokémon, gifts and trades of XD, in `AIPlaysAll_PokemonXdRng.*`.
  - [xddb](https://github.com/yatsuna827/xddb), commit `d6f61c4b`: the same teams, and the numbers that `AIPlaysAll_PokemonXdRng_Tests.cpp` compares with. Its database is not here.
  - [PokemonCoRNGLibrary](https://github.com/yatsuna827/PokemonCoRNGLibrary), commit `5f88ffe5`: the teams of Battle Now, the Shadow Pokémon, the starters, the name screen and the Snag List of Colosseum, in `AIPlaysAll_PokemonColosseumRng.*`.
  - [CoSearch](https://github.com/yatsuna827/CoSearch), commit `db419816`: the steps before a battle, and the two Shadow Pokémon after the story, in the same files.
  - [PokemonCOSeedDataBaseAPI](https://github.com/yatsuna827/PokemonCOSeedDataBaseAPI), commit `96d4be66`: rows of teams with their seed, for the tests in `AIPlaysAll_PokemonColosseumRng.cpp`.
  - [PokemonStandardLibrary](https://github.com/yatsuna827/PokemonStandardLibrary), commit `71912533`: the base stats and gender ratios of the species, in the tables of those files.

- **FGA-Modified**: where the list of supports of Fate/Grand Order shows the levels of the append skills and of the Noble Phantasm

  From [puruuun/FGA-Modified](https://github.com/puruuun/FGA-Modified), commit `4333ddb9`, a version of FGA, MIT, Copyright (c) 2017 Jerry Ho 何建霖, Copyright (c) 2026 puruuun (`FGA-Modified-MIT.txt`). Taken over in `FateGrandOrder_Places.h` and `FateGrandOrder_Bot.cpp`: the places of `SupportSkillLayout.kt` and `SupportNpLayout.kt`, and how `SupportSkillDisplay.kt` goes through the button Skill Display. None of its pictures is here or downloaded: its example pictures were used once, to check what the program recognises.

- **Poke-Controller Modified Extension**: what the control boards for the buttons of a 3DS or DS take

  From [futo030/Poke-Controller-Modified-Extension](https://github.com/futo030/Poke-Controller-Modified-Extension), MIT, Copyright (c) 2018 progmem, 2019-2020 KawaSwitch, 2021-2025 Moi-poke, 2023-2025 Futo030 (`Poke-Controller-Modified-Extension-MIT.txt`), its senders for the "3DS Controller" and the "Qingpi". Written anew in C++ in `AIPlaysAll_3DSLink.*`.

- **3DSRNGTool**: the random numbers of Pokémon Ultra Sun and Ultra Moon, for Shiny RNG and Trainer ID RNG

  From [wwwwwwzx/3DSRNGTool](https://github.com/wwwwwwzx/3DSRNGTool), commit `ae5d1762`, MIT, Copyright (c) 2017 wwwwwwzx, with the generator SFMT by Mutsuo Saito and Makoto Matsumoto (BSD, 3 clauses) and Rei Hobara (MIT) (all three in `3DSRNGTool-MIT.txt`). Written anew in C++ in `AIPlaysAll_UsumRng.*` from its C#: the generator, how the people on the screen blink, how long each Pokémon takes, what comes out, and the trainer ID; the places in the memory of the game in `AIPlaysAll_UsumGame.cpp` are its own too. The numbers that the tests compare with were made with it.

- **plza**: the map of Lumiose City in Pokémon Legends: Z-A, for Follow the Story

  From [tuchandra/plza](https://github.com/tuchandra/plza), commit `43ce6c11`, MIT, Copyright (c) 2025 Tushar Chandra (`tuchandra-plza-MIT.txt`): its picture of the map, and its lists of the ladders, Holovators, Wild Zones and places to fly to. `SerialPrograms/Tools/LZAStoryGen` makes `Programs/Pilot/CityData/lumiose-city.json` out of them: which places are street, building, water or wall. The picture itself is not in AIPlaysAll.

- **PokeAPI**: the average height and weight and the gender ratio of each Pokémon of Legends: Arceus, for Seed from Two Pokémon; and which Pokémon each game has, where they are and how they evolve, for the page Collection

  From [PokeAPI/pokeapi](https://github.com/PokeAPI/pokeapi) (`data/v2/csv`), BSD 3-Clause, Copyright (c) 2013–2023 Paul Hallett and PokéAPI contributors (`PokeAPI-BSD-3-Clause.txt`); the numbers of 258 species and forms of Hisui are in the table of `AIPlaysAll_LASeedCrack.cpp`. What each species gives for experience and how fast it levels, for the battle simulation of the Auto Story of Brilliant Diamond and Shining Pearl, is in `SerialPrograms/Tools/SinnohStoryGen/BattleSim/experience.json`. The Pokédex numbers, the evolutions, the gifts and the wild Pokémon of the page Collection are in `SerialPrograms/Source/AIPlaysAll/Resources/collection/collection.json`, made by `SerialPrograms/Tools/CollectionGen` from its commit `acf7a9d3`; which version has what in Brilliant Diamond and Shining Pearl, Legends: Arceus, Scarlet and Violet, and Legends: Z-A is not PokeAPI's, but was filled in here. Which Pokémon evolve in a trade, and with which item, for the trade helper, is in `Pokemon_TradeGuide.cpp`.

- **Pokémon Showdown**: how a battle goes, the numbers of the Pokémon, moves, items and abilities, and the sets of its random battles, for the Battle AI

  From [smogon/pokemon-showdown](https://github.com/smogon/pokemon-showdown), commit `3d04c82`, MIT, Copyright (c) 2011-2026 Guangcong Luo and other contributors (`Pokemon-Showdown-MIT.txt`). The data was made from its folder `data` by `SerialPrograms/Tools/ShowdownData`; the battles that the program plays ahead, the reading of a team and the talking to a server are written anew in C++ in `AIPlaysAll/Showdown/` (which also works out the levels for the Sword and Shield Auto Story, with the base experience of its Pokémon from PokeAPI's `data/v2/csv/pokemon.csv` in `PokemonSwSh_AutoStoryTrainers.cpp`), after its `sim` folder, `sim/teams.ts`, `PROTOCOL.md` and `sim/SIM-PROTOCOL.md`. The server itself is not here: you download it from its own page. The battle simulation of the Auto Story of Brilliant Diamond and Shining Pearl (`SerialPrograms/Tools/SinnohStoryGen/BattleSim/`, for who works on it; not in the program) runs on its npm package, version 0.11.11, which is not here either.

## Sources of facts about the games

AIPlaysAll looked things up here, or checks its answers against them:

| **Source** | **What for** |
| --- | --- |
| [pret/pokefirered](https://github.com/pret/pokefirered), [pret/pokeemerald](https://github.com/pret/pokeemerald) and [pret/pokeruby](https://github.com/pret/pokeruby) | How FireRed, LeafGreen, Ruby, Sapphire and Emerald work, and their maps: the routes of the Auto Story are worked out from them, and how bright each tile is, to see where the player stands; how a new game makes its Trainer ID and Secret ID |
| [pret/pokediamond](https://github.com/pret/pokediamond) and [pret/pokeplatinum](https://github.com/pret/pokeplatinum) | The maps, people, trainers and scripts of Diamond, which Brilliant Diamond and Shining Pearl keep: the Auto Story of those games plays them in a model and writes its walks from that (`SerialPrograms/Tools/SinnohStoryGen`), and Platinum's names of the places in the scripts. The Auto Story of Platinum, Diamond and Pearl for the DS is made from them in the same way, with where the games keep things in memory (facts only: no code, graphics or texts of scenes taken; neither has a license) |
| [pret/pokegold](https://github.com/pret/pokegold) and [pret/pokecrystal](https://github.com/pret/pokecrystal) | Where the English Gold, Silver and Crystal keep the team, the battle, the Day Care and the play time in memory, when a Pokémon and an egg get their DVs, which parents can have which egg, and how the battle menu and the play time work (facts only, no code taken; neither has a license) |
| e52301147's [article on the Master Balls of Let's Go](https://e52301147.hatenablog.com/entry/2024/10/03/190716) (Japanese), Lincoln-LM's [script](https://gist.github.com/Lincoln-LM/a7be1e81171218775399dda3da963030), and [Billo's guide](https://billo-guides.github.io/cfw/lgpe/item) | Pokémon: Let's Go: how the texts about a sleeping partner show the random numbers of the game, what a hidden item of Cerulean Cave becomes, and what skipping a day does (no code taken) |
| Headbob's [speedrun of Let's Go, Pikachu!](https://www.youtube.com/watch?v=QuBVWxlyAtw) (a recording on YouTube) | The walks of the Auto Story of Pokémon: Let's Go are measured on it: how far the player goes and how bright the ground is around them. No picture or sound of it is in AIPlaysAll |
| RabidRetrospectGames' [walkthrough of Let's Go, Pikachu!](https://www.youtube.com/watch?v=EeX2BAP0Ge4) (a recording on YouTube) | The way to the Pokémon Center of Vermilion City, Rock Tunnel and parts of several towns and routes are measured on it, and the other walks were checked on it. No picture or sound of it is in AIPlaysAll |
| [pret/pokeruby](https://github.com/pret/pokeruby), [pret/pokeplatinum](https://github.com/pret/pokeplatinum) and [pret/pokeheartgold](https://github.com/pret/pokeheartgold) | How Ruby and Sapphire write their save, for the shiny Jirachi; their maps and battle screens, for the Level Trainer (the generator reads the maps; of the game's files only the walks and how bright each tile is are here). Platinum also for its Auto Story: its maps, people, trainers and scripts, which a model of the game plays (`SerialPrograms/Tools/SinnohStoryGen`), where the game keeps everything in memory, how its menus take buttons, and the numbers of its Pokémon, moves and trainers (facts only: no code, graphics or texts of scenes taken; it has no license); from what the DS games make their random numbers, the Coin Toss of the Pokétch and what Professor Elm says on the phone (no code taken) |
| [pret/pokered](https://github.com/pret/pokered), [pret/pokeyellow](https://github.com/pret/pokeyellow), [pret/pokegold](https://github.com/pret/pokegold), [pret/pokecrystal](https://github.com/pret/pokecrystal) and [pret/poketcg](https://github.com/pret/poketcg) | Where the Game Boy games of Pokémon and the Pokémon Trading Card Game keep the player, the team, the bag, the map and the battle in memory; the types and numbers of the Pokémon and moves; what each step of the story needs; for the Auto Story also their maps, people, shops and the order of the story, and how the games work, for the model on which the stories are tried (no code or text taken; the first four have no license) |
| [LADX-Disassembly](https://github.com/zladx/LADX-Disassembly) by zladx, with [Data Crystal](https://datacrystal.tcrf.net/), [M2RoS](https://github.com/alex-west/M2RoS) by alex-west, and [supermarioland](https://github.com/kaspermeerts/supermarioland) by kaspermeerts | The same for Link's Awakening, Metroid II and Super Mario Land (no code or text taken) |
| [The Wishmaker guide of Wi-Fi Labs](https://github.com/Wi-Fi-Labs/Labs-Guides) and [Jirachi-Finder](https://github.com/Lincoln-LM/Jirachi-Finder) | How the Jirachi of the bonus disc comes from the save of Ruby or Sapphire, and a save to check the calculation with (no code taken) |
| pret's [pokeemerald](https://github.com/pret/pokeemerald), [pokeruby](https://github.com/pret/pokeruby) and [pokefirered](https://github.com/pret/pokefirered) again | For the RNG programs, the lottery and the Berry Blender of Ruby, Sapphire and Emerald: in which order these games draw the random numbers of a Pokémon, its held item, an egg, a ball, the player's IDs and the number of the lottery, which wild Pokémon live where, and how the blender turns; and when FireRed and LeafGreen draw a held item (no code taken) |
| [blisy.net](https://blisy.net/gc/ageto.html) | How many random numbers each action on the Japanese bonus disc of Pokémon Colosseum uses, and a known Celebi to check the calculation with |
| [Bulbapedia](https://bulbapedia.bulbagarden.net/wiki/Shadow_Pok%C3%A9mon) and the [BlueRetro wiki](https://github.com/darthcloud/BlueRetro/wiki) | When a Shadow Pokémon of Pokémon Colosseum becomes shiny, how Mt. Battle goes, and with which buttons a BlueRetro adapter resets a GameCube |
| [orre-engine-docs](https://github.com/snatcherLeo/orre-engine-docs) (CC0) and [OrrePort](https://github.com/snatcherLeo/OrrePort) (MIT) by snatcherLeo | Pokémon Colosseum and Pokémon XD: how a disc keeps its rooms, walls, doors, people and texts, and how fast the player walks, for the Auto Story (no code taken) |
| [Pokemon-XD-Decomp](https://github.com/imyourhuckleberryponcho/Pokemon-XD-Decomp) (CC0) and [Pokemon-XD-PC-Port](https://github.com/imyourhuckleberryponcho/Pokemon-XD-PC-Port) (MIT) by imyourhuckleberryponcho, [pokemon-xd-decomp](https://github.com/DonovanMontoya/pokemon-xd-decomp) (CC0) by DonovanMontoya, and [pkmn-colosseum](https://github.com/dougchansan/pkmn-colosseum) (MIT) by dougchansan | The same, the names of the rooms, and what a lost battle, a save and a reset do (no code taken) |
| [Pokemon-XD-Game-in-Darkness](https://github.com/PeanutPablo/Pokemon-XD-Game-in-Darkness) (MIT) by Leon Tate, [pokemon-orre-randomizer](https://github.com/KadenHD/pokemon-orre-randomizer) (MIT) by KadenHD, the [Poptracker pack for Pokémon XD](https://github.com/BlameMateo/Pokemon-XD-Gale-of-Darkness-Poptracker) (MIT) by BlameMateo and [Pokemon-Colosseum-GOD-Access](https://github.com/RetroSanity/Pokemon-Colosseum-GOD-Access) by RetroSanity | Pokémon Colosseum and Pokémon XD: which doors, people and items are in which room (facts only, no code or text taken) |
| The walkthroughs of [Bulbapedia](https://bulbapedia.bulbagarden.net/), [Serebii](https://www.serebii.net/), [RankedBoost](https://rankedboost.com/), [GameFAQs](https://gamefaqs.gamespot.com/) and [Smogon](https://www.smogon.com/) | Pokémon Colosseum and Pokémon XD: the order of the story, the trainers with their teams, and the solutions of the puzzles (told in our own words) |
| [azukiss](https://azukiss.hatenablog.com/entry/2024/05/15/205210) and a [5ch thread](https://fate.5ch.io/test/read.cgi/hunter/1658801244/) (both Japanese) | Which buttons to press, and how long to wait, for the Kelbi Horns of Monster Hunter XX and for melding talismans in Monster Hunter Rise (no code taken) |
| [xhinzz/firered-ai-switch](https://github.com/xhinzz/firered-ai-switch) | The idea to find the player's place on the map from the picture (no code taken) |
| [pokebot-gen3](https://github.com/40Cakes/pokebot-gen3) by 40Cakes and contributors (GPL-3.0) | The idea to look for the roaming Latias and Latios on Route 118, through the house of the Berry Master (no code taken) |
| [AutoController2](https://github.com/brianuuu/AutoController2) by brianuuuSonic | Mega Man Star Force: the button presses through the menus and in the battles, the times, and where on the screen the list of ciphers, the Custom Screen and the end of a battle are to be seen follow its command and frame capture files (GPL-3.0); the code of the programs here is new |
| [dism-exe/bn6f](https://github.com/dism-exe/bn6f) | How the traders and the battles of the Battle Network games answer to the buttons, looked up in the sixth game (no code taken) |
| [The Rockman EXE Zone](https://www.therockmanexezone.com/) | The numbers for the Number Trader of Mega Man Battle Network 5 |
| [RPG Site](https://www.rpgsite.net/feature/14207-zelda-tears-of-the-kingdom-light-dragon-location-map-route-and-farming-tips) and [Game8](https://game8.co/games/Zelda-Tears-of-the-Kingdom/archives/413118) | How the parts of the dragons of Zelda: Tears of the Kingdom come back, and where to stand (no text taken) |
| [Game8](https://game8.co/games/New-Pokemon-Snap/archives/322830) and [its page on Auto Select](https://game8.co/games/New-Pokemon-Snap/archives/329888) | New Pokémon Snap: the 72 photos of a course, what ends it, and the buttons (no text taken) |
| [Gamespark](https://www.gamespark.jp/article/2024/06/12/142265.html) (Japanese), [Game8](https://game8.co/games/Paper-Mario-The-Thousand-Year-Door/archives/453741) and the [Super Mario Wiki](https://www.mariowiki.com/) | Paper Mario: The Thousand-Year Door: a player's machine that gains levels at the Bill Blasters, the buttons, and the numbers of the enemies (no text taken) |
| [ArknightsAssets/ArknightsGamedata](https://github.com/ArknightsAssets/ArknightsGamedata) | What the English version of Arknights writes on its screens, which operators can come from a recruitment with which tags, and the squads, floors and support rewards of Integrated Strategies (no file taken) |
| [PKHeX-Plugins](https://github.com/architdate/PKHeX-Plugins) (LiveHeX) by architdate, with the fork of pifopi, and [SysBot.NET](https://github.com/kwsch/SysBot.NET) by kwsch and contributors | Where a running Scarlet, Violet, Legends: Z-A, Sword or Shield keeps the boxes and the random numbers in the memory of a modded Switch (no code taken) |
| [poke-corpus](https://github.com/abcboy101/poke-corpus) by abcboy101 | The games' own names and words in each language |
| dokudenpa, ["FRLG ID"](https://dokudenpa.hatenablog.jp/entry/FRLGID) and [scrapbox.io/dokudenpa](https://scrapbox.io/dokudenpa) | How the Trainer IDs of new games spread around the same timing on a Switch (measurements only; the tables and the tool were not used) |
| [lin010151](https://github.com/lin010151/splatoon-raiders-farming-marco) and [WenznyYoung](https://github.com/WenznyYoung/Splatoon-Raiders-Macro-Awlmun-Den-Crates-Only), both based on [Deathm0b](https://github.com/Deathm0b/splatoon-raiders-macro) | The ways through the dens of Splatoon Raiders and the gear for them, and what the screens of a round look like (no code or pictures taken) |
| [Ten Lines](https://github.com/Lincoln-LM/ten-lines) by Lincoln-LM | How the RNG target search should answer; its code was not copied |
| [switch-bcon](https://github.com/Moi-poke/Switch-bcon) by Moi-poke and [switch2-wake-up](https://github.com/tv/switch2-wake-up) by tv | That a second board can wake a sleeping Switch 2, and which message does it (no code taken) |
| [InputRedirectionClient-Qt](https://github.com/TuxSH/InputRedirectionClient-Qt), Snickerstream and Chokistream | How a program on the computer talks to Luma3DS and NTR-HR on a Nintendo 3DS (no code taken) |
| [usum-onescreen](https://github.com/tylergraydev/usum-onescreen) by tylergraydev (GPL-3.0), [Solstice](https://github.com/ShiromiyaG/Solstice) by ShiromiyaG (CC0), [Irokira](https://github.com/X-Baxinator-X/irokira) by X-Baxinator-X, [PokeReader](https://github.com/zaksabeast/PokeReader) by zaksabeast and [PKHeX](https://github.com/kwsch/PKHeX) by kwsch and contributors (all three GPL-3.0), and [USUMAP](https://github.com/BlackDragon2435/USUMAP) by BlackDragon2435 | Where running Pokémon Ultra Sun and Ultra Moon keep the place of the player, the goal flag, the battle and the marks of the story, and the numbers of the places and events (facts only, no code taken) |
| The wikis of [ChirunoMod](https://github.com/ChainSwordCS/ChirunoMod/wiki) by ChainSwordCS and [Chokistream](https://github.com/Eiim/Chokistream/wiki) by Eiim and ChainSwordCS, with their source | How ChirunoMod sends the screens of a Nintendo 3DS over the network (no code taken) |
| [Billo's guides](https://billo-guides.github.io/retail/swsh/overworld) | The steps of the overworld RNG of Sword and Shield on a Switch without changes |
| [owoow](https://github.com/LegoFigure11/owoow) by LegoFigure11 and contributors (GPL-3.0) | In which order Sword and Shield draw their random numbers for a Pokémon in the overworld, and numbers to compare the calculation with; its code was not copied |
| [pla-reverse-gui](https://github.com/Lincoln-LM/pla-reverse-gui) by Lincoln-LM (GPL-3.0), its wiki "Usage Guide" | Legends: Arceus: how the seed of a spawn spot follows from two Pokémon that came from it, and which of their details are needed; its code was not copied |
| [PermuteMMO](https://github.com/kwsch/PermuteMMO) by kwsch, [PLA-Live-Map](https://github.com/Lincoln-LM/PLA-Live-Map) by Lincoln-LM and [ParLiAment](https://github.com/LegoFigure11/ParLiAment) by LegoFigure11 (all GPL-3.0) | Legends: Arceus: how the spawns follow from a seed, the format of PermuteMMO's files and the places in memory of version 1.1.1; their code was not copied |
| [Billo's guide to legendaries in Legends: Arceus](https://billo-guides.github.io/retail/la/legendary) | Legends: Arceus: what saving, closing and Jubilife Village do to the seed of a spot, for Advance a Spot |
| [ItemPrinterDeGacha](https://github.com/kwsch/ItemPrinterDeGacha) by kwsch | The Item Printer of Scarlet and Violet (in Pokémon Automation's code) |
| The lists of version exclusives of [Serebii.net](https://www.serebii.net/) | Let's Go, Sword and Shield, Brilliant Diamond and Shining Pearl, Scarlet and Violet: which Pokémon only one of the two versions has, for the trade helper |
| [Serebii.net](https://www.serebii.net/pokedex-sv/flamigo/locations.shtml) (its map of Paldea), and the Any% routes for Scarlet and Violet [on speedrun.com](https://www.speedrun.com/pkmnscarletviolet/guides) | Scarlet and Violet: the coordinates of the Pokémon Centers and of the wild Flamigo, and which Pokémon speedrunners catch |
| Anubis: the [item printer seeds](https://gist.github.com/Lusamine/112d4230919fadd254f0e6dfca850471) (kept by Lusamine) and the [Daily Highlight findings](https://docs.google.com/spreadsheets/d/1pNYtCJKRh_efX9LvzjCiA-0n2lGSFnVmSWwmPzgSOMw) | Which seeds of the Item Printer give what, and the RNG of the Highlight Watt Trader of Sword and Shield (in Pokémon Automation's code) |
| The tables of [yakkun.com](https://yakkun.com/sv/theory/n3337) and the guide of [mixer12](https://note.com/mixer12/n/n1d7d9c583bc9) (both Japanese) | Scarlet and Violet: how players read the Attack of a wild Pokémon from Strength Sap, and the Attack stats that the tests compare with |
| [Pocket Monsters.net](https://pocketmonsters.net) and the [Vivillon guide of Pokémon GO Hub](https://pokemongohub.net/post/guide/vivillon-guide/) | Which countries and regions gave which pattern of Vivillon on the Nintendo 3DS, which Pokémon GO follows, and how many postcards a Scatterbug takes |
| [BDSP Mining RNG](https://xorokuro.github.io/BDSP-Mining-RNG/) by xorokuro, who credits niart for the blinks of the player | Brilliant Diamond and Shining Pearl: how the game makes a wall in the Grand Underground out of its random numbers, when to press for it, and a wall recorded on a Switch that the tests compare with (no code taken) |
| [LeekDuck](https://leekduck.com/events), through [ScrapedDuck](https://github.com/bigfoott/ScrapedDuck) by bigfoott | The calendar of Pokémon GO events and the [line-ups of Team GO Rocket](https://leekduck.com/rocket-lineups), read while the program runs |
| [Pokémon GO Hub](https://pokemongohub.net/post/guide/team-go-rocket-battle-guide), the [Pokémon GO Wiki](https://pokemongo.fandom.com/wiki/Team_GO_Rocket_Grunts) and [Bulbapedia](https://bulbapedia.bulbagarden.net/wiki/Team_GO_Rocket) | What each Grunt, leader and Giovanni of Team GO Rocket says, and how their battles work |
| [Serebii.net](https://www.serebii.net/legendsz-a/anshasdonuts.shtml), [Bulbapedia](https://bulbapedia.bulbagarden.net/wiki/Hyperspace_Mission), [Poképédia](https://www.pokepedia.fr/Dimension_sauvage) and [Pokémon Trash](https://www.pokemontrash.com/legendes-pokemon-z-a/) | Legends: Z-A Mega Dimension: what the berries do in a donut and how many stars that gives, the order of the missions, where they lead, and what the tasks of Hyperspace are worth (no text taken) |

Projects that were read for ideas, without taking code, are in [OTHERS.md](SerialPrograms/Source/AIPlaysAll/OTHERS.md).

## Libraries

The name in the last column is the file with the full license text, in the folder `Licenses` of the builds ([in the source](SerialPrograms/Source/AIPlaysAll/Licenses)).

| **Library** | **License** | **License text** |
| --- | --- | --- |
| [Qt 6](https://www.qt.io/) (unmodified, as separate libraries that can be replaced by other builds of the same version; [its source](https://download.qt.io/official_releases/qt/)) | LGPL 3.0 | `Qt-LGPL-3.0.txt`, `Qt-GPL-3.0.txt` |
| [FFmpeg](https://ffmpeg.org/) 9.0 (the libraries that come with Qt Multimedia, unmodified and separate; also used by "Stream without OBS"; its source: [releases](https://ffmpeg.org/releases/), and [Qt's build steps](https://code.qt.io/cgit/qt/qtmultimedia.git)) | LGPL 2.1 or later | `FFmpeg-LGPL-2.1.txt` |
| [QDarkStyleSheet](https://github.com/ColinDuquesnoy/QDarkStyleSheet) (its pictures: QDarkStyle (c) 2013-2019 Colin Duquesnoy, (c) 2019 Daniel Cosmo Pizetta, with small changes by Pokémon Automation) | MIT (code), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) (pictures) | `QDarkStyleSheet-MIT-CC-BY-4.0.txt` |
| [Qt Wav Reader](https://code.qt.io/cgit/qt/qtmultimedia.git/tree/examples/multimedia/spectrum/app/wavfile.cpp?h=5.15) | BSD | `QtWavFile-BSD.txt` |
| [nlohmann json](https://github.com/nlohmann/json) | MIT | `nlohmann-json-MIT.txt` |
| [Tesseract](https://github.com/tesseract-ocr/tesseract) (on Windows built after [Tesseract for Windows](https://github.com/peirick/Tesseract-OCR_for_Windows)) | Apache 2.0 | `Tesseract-Apache-2.0.txt` |
| [OpenCV](https://github.com/opencv/opencv) | Apache 2.0 | `OpenCV-Apache-2.0.txt` |
| [ONNX Runtime](https://github.com/microsoft/onnxruntime) | MIT | `ONNXRuntime-MIT.txt`, `ONNXRuntime-ThirdPartyNotices.txt` |
| [PaddleOCR](https://github.com/PaddlePaddle/PaddleOCR) (the OCR models, as Pokémon Automation converted them for ONNX Runtime; and in the program itself, unmodified, the model that finds the lines of text: PaddleOCR's own [PP-OCRv6 tiny detection](https://huggingface.co/PaddlePaddle/PP-OCRv6_tiny_det_onnx)) | Apache 2.0 | `PaddleOCR-Apache-2.0.txt` |
| [SDL 3](https://github.com/libsdl-org/SDL) | zlib | `SDL3-zlib.txt` |
| [miniz](https://github.com/richgel999/miniz) | MIT | `miniz-MIT.txt` |
| [Monocypher](https://monocypher.org/) 4.0.3 (checks the signature of an update; unmodified, in `3rdParty/Monocypher-4.0.3`) | CC0 or BSD 2-Clause | `Monocypher-BSD-2-Clause-CC0.txt` |
| [mGBA](https://mgba.io/) 0.11 by Jeffrey Pfau and contributors (libmgba, its cores for the Game Boy, Game Boy Color and Game Boy Advance, for the built-in mGBA) | MPL 2.0 | `mGBA-MPL-2.0.txt` |
| blip_buf by Shay Green, inside mGBA | LGPL 2.1 or later | `mGBA-blip_buf-LGPL-2.1.txt` |
| inih by Ben Hoyt, inside mGBA | New BSD | `mGBA-inih-BSD-3-Clause.txt` |
| [libretro](https://www.libretro.com/)'s `libretro.h` by the RetroArch team: the numbers and the order of the interface to an emulator core, in `DsStory_Libretro.h`, for the Auto Story of Platinum. The cores themselves ([melonDS](https://github.com/libretro/melonDS), [melonDS DS](https://github.com/JesseTG/melonds-ds), [DeSmuME](https://github.com/libretro/desmume), all GPL) are not here: you get one yourself, and the program opens your file | MIT | `libretro-MIT.txt` |
| [libdatachannel](https://github.com/paullouisageneau/libdatachannel) 0.25 by Paul-Louis Ageneau and contributors (co-op over the internet), with [libjuice](https://github.com/paullouisageneau/libjuice) | MPL 2.0 | `libdatachannel-libjuice-MPL-2.0.txt` |
| [usrsctp](https://github.com/sctplab/usrsctp), inside libdatachannel | BSD 3-Clause | `usrsctp-BSD-3-Clause.txt` |
| [ESP-IDF](https://github.com/espressif/esp-idf) 5.4.2 by Espressif Systems, with its Bluetooth controller and FreeRTOS (MIT) (in the firmware `SwitchWake/bin`, which the program puts on a second board) | Apache 2.0 | `ESP-IDF-Apache-2.0.txt` |
| [ESP-IDF](https://github.com/espressif/esp-idf) 6.1.1 by Espressif Systems, with its Bluetooth controller, and with Mbed TLS (Apache 2.0), FreeRTOS (MIT), the Xtensa HAL (MIT), picolibc with parts of newlib (BSD), TinyCrypt with micro-ecc (BSD) and TLSF (BSD) (in the firmware `Switch2Wireless/bin`, which the program puts on an ESP32-S3) | Apache 2.0 | `ESP-IDF-Apache-2.0.txt`, `MbedTLS-Apache-2.0.txt`, `FreeRTOS-MIT.txt`, `picolibc-newlib-BSD.txt`, `TinyCrypt-micro-ecc-BSD.txt`, `TLSF-BSD.txt` |
| [espp](https://github.com/esp-cpp/espp) by esp-cpp, commit `b598ae71`: its component `switch2_pro` is the wireless Pro Controller 2 in that same firmware. It credits the protocol to [switch2_controller_research](https://github.com/ndeadly/switch2_controller_research) by ndeadly (AIPlaysAll's own firmware also uses its `design_info.md`: where the colors of a controller are in its memory; only those facts, no code), and its approach to [ESP32-BLE5-NSController-Emulator](https://github.com/zhantss/ESP32-BLE5-NSController-Emulator) by zhantss (MIT) | MIT | `espp-MIT.txt` |
| [esp-nimble-cpp](https://github.com/h2zero/esp-nimble-cpp) by Ryan Powell and contributors, with Apache NimBLE, inside that firmware | Apache 2.0 | `esp-nimble-cpp-Apache-2.0.txt` |
| [{fmt}](https://github.com/fmtlib/fmt) by Victor Zverovich and contributors, inside that firmware | MIT | `fmt-MIT.txt` |
| [plog](https://github.com/SergiusTheBest/plog) by Sergey Podobry, inside libdatachannel | MIT | `plog-MIT.txt` |
| [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) 3.6 (the encryption of that connection) | Apache 2.0 (or GPL 2.0 or later) | `MbedTLS-Apache-2.0.txt` |
| [OpenH264](https://github.com/cisco/openh264) 2.6 by Cisco (only its headers, in `3rdParty/OpenH264-2.6`; Linux loads the library that is on the computer) | BSD 2-Clause | in that folder |
| [D++](https://github.com/brainboxdotcc/DPP) (in the source; the Windows build leaves it out) | Apache 2.0 | |
| [Discord Social SDK](https://docs.discord.com/developers/discord-social-sdk/overview) by Discord (only its headers, in `3rdParty/discord_social_sdk`, as Pokémon Automation's repository has them; the builds leave the SDK itself out) | [Discord's own terms](https://support-dev.discord.com/hc/en-us/articles/30225844245271-Discord-Social-SDK-Terms) | |
| [sdbus-c++](https://github.com/Kistler-Group/sdbus-cpp) (Linux) | LGPL 2.1 | |

mGBA, libdatachannel and Mbed TLS are not kept in this repository: the build downloads the release tags named in [Mgba.cmake](SerialPrograms/cmake/Mgba.cmake) and [DataChannel.cmake](SerialPrograms/cmake/DataChannel.cmake) and links them, unmodified, into the program. Their source is there for whoever gets a build (MPL 2.0, section 3.2). The packages for Linux and macOS also hold the libraries that the ones above need there, unmodified, as Ubuntu and Homebrew build them, each under its own license. AIPlaysAll's whole source is open, so it can be built again with a changed blip_buf. The program loads only a game file you choose; no game, BIOS or picture of a game comes with it.

## Tools

Separate programs that AIPlaysAll starts:

| **Tool** | **License** |
| --- | --- |
| [esptool](https://github.com/espressif/esptool) by Espressif Systems: flashes the ESP32 boards. In the Windows builds, in `Tools/esptool`, with its license and where its source is in `Licenses` | GPL 2.0 or later |
| [scrcpy](https://github.com/Genymobile/scrcpy) by Genymobile: the picture of an Android phone. Downloaded when you use a phone | Apache 2.0 |
| [adb](https://developer.android.com/tools/adb) by Google, from the Android SDK Platform-Tools: the connection to an Android phone on USB. The one that is on the computer already or that comes with scrcpy; else downloaded from Google | Apache 2.0 |
| [cloudflared](https://github.com/cloudflare/cloudflared) by Cloudflare: the link for co-op over the internet. Downloaded on the first invitation | Apache 2.0 |

And projects that you install yourself, each only for the console or the way of playing it belongs to. AIPlaysAll neither brings nor starts them; what it says to them is code of its own, written after their documentation. How each is used: [docs/CONSOLES.md](docs/CONSOLES.md).

| **Project** | **What for** | **License** |
| --- | --- | --- |
| [VIIPER](https://github.com/Alia5/VIIPER) by Peter Repukat (Alia5), with the driver that it installs, [usbip-win2](https://github.com/vadimgrn/usbip-win2) by Vadym Hrynchyshyn | A virtual controller on this computer, to play without a board | GPL 3.0; BSD 2-Clause |
| [NUXBT](https://github.com/hannahbee91/nuxbt) 3.3.8 by Hannah Brown, the maintained successor of [NXBT](https://github.com/Brikwerk/nxbt) by Reece Walsh | A Raspberry Pi as the controller of a Switch. The installer in [SwitchPi](SwitchPi/README.md) gets it from PyPI, on your own Pi | MIT |
| [OGX-Mini](https://github.com/wiredopposite/OGX-Mini) by wiredopposite and [OGX-Mini-2026](https://github.com/MegaCadeDev/OGX-Mini-2026) by MegaCadeDev | The original Xbox and the PlayStation Classic; the Xbox 360 | MIT for the wired builds |
| [BlueRetro](https://github.com/darthcloud/BlueRetro) by darthcloud | PlayStation, PlayStation 2, GameCube, Nintendo 64 and Dreamcast | Apache 2.0 |
| [chiaki-ng](https://github.com/streetpea/chiaki-ng) by streetpea | Remote Play of the PS4 and PS5 | AGPL 3.0 |
| [vita-agent-bridge](https://github.com/hotdog-face/vita-agent-bridge) by Mitchell Vizensky | The PlayStation Vita | MIT |
| [Luma3DS](https://github.com/LumaTeam/Luma3DS) and [NTR-HR](https://github.com/xzn/ntr-hr) by xzn | The Nintendo 3DS: the buttons and the picture | GPL 3.0; GPL 2.0 |
| [ChirunoMod](https://github.com/ChainSwordCS/ChirunoMod) by ChainSwordCS | The picture of a 3DS or 2DS that is not a New one | GPL 3.0 |
| [cc3dsfs](https://github.com/Lorenzooone/cc3dsfs) by Lorenzooone | The picture of a 3DS or DS with a capture board built in: AIPlaysAll takes it from its window | MIT |
| [sys-botbase 3](https://github.com/PokemonAutomation/sys-botbase-cpp) by Pokémon Automation, after [sys-botbase](https://github.com/olliz0r/sys-botbase) by olliz0r | A modded Nintendo Switch | GPL 3.0 |

## Typefaces

All under the SIL Open Font License 1.1:

- Jersey 20 by Sarah Cadigan-Fried, Copyright 2023 The Soft Type Project Authors: the name and the headings ([license](SerialPrograms/Source/AIPlaysAll/Resources/Jersey20-OFL.txt)).
- Newsreader, Copyright 2020 The Newsreader Project Authors: the headings of the setup ([license](SerialPrograms/Source/AIPlaysAll/Resources/setup/Newsreader-OFL.txt)).
- Fredoka, Copyright 2016 The Fredoka Project Authors: the other texts of the setup ([license](SerialPrograms/Source/AIPlaysAll/Resources/setup/Fredoka-OFL.txt)).
- Lato by Łukasz Dziedzic, Copyright 2011-2015: the font itself does not come along; the shapes of its ten digits, by which the Pokémon GO bot reads the numbers of the bag, were made from it ([license](SerialPrograms/Source/AIPlaysAll/Licenses/Lato-OFL.txt)).

## Names and logos

The logo and the intro are AIPlaysAll's own; they use no logo of Anthropic. "Claude" is the name of Anthropic's AI, which the program talks to. AIPlaysAll is not made or endorsed by Anthropic, OpenAI, Nintendo, Game Freak, Creatures, The Pokémon Company or Pokémon Automation (see the notice in the [README](README.md#at-your-own-risk)). The program AI Plays was called "Claude Plays" until December 2026; it was renamed so that it is not mistaken for Anthropic's own stream of Claude playing Pokémon. The names of the games belong to their owners and are used only to say which game a program is for.

## Use of the builds

The source is under the MIT license. The builds bring along resources of Pokémon Automation that are for non-commercial use, so use the builds for non-commercial purposes only. Each release also carries a software bill of materials, `AIPlaysAll-Windows.sbom.cdx.json` (CycloneDX 1.6): the components of the zip with their versions, licenses and the SHA-256 of the precompiled files, made by [.github/scripts/sbom.py](.github/scripts/sbom.py).
