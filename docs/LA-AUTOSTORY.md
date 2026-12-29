# Legends: Arceus Auto Story

*Experimental.* Plays the story of Pokémon Legends: Arceus, from the beach at the start of a new game to the credits: 18 missions in 42 segments, in the game's own tile under **Story**. It has not run on a console yet. What was tried is a made-up game: the whole story against a game that only answers in words, and parts of missions 4 and 5 with the real program, its text reading and its controller in front of made-up screens. [Item 2.222 of the test list](HARDWARE-TESTS.md) says what to try first.

- [Before you start](#before-you-start)
- [What you play yourself](#what-you-play-yourself)
- [How it finds its way](#how-it-finds-its-way)
- [How it plays](#how-it-plays)
- [When something goes wrong](#when-something-goes-wrong)
- [Not the same as FireRed](#not-the-same-as-firered)
- [The chapters](#the-chapters)

## Before you start

1. The game has to be in **English**: the program goes by what the game says.
2. In the options of the game: *Text Speed* on Fast, *Skip Cutscenes* on, *Autosave* off, and the head-up display on.
3. **A new game** you begin yourself: how you look, your name, and the first talk. Press Start when you can walk on the beach, with *Start at segment* on `M01_01`. The program never deletes a save.
4. **A game that is further on:** save, and choose the segment you are in. It does not have to be exact: the program reads the mission on the map and goes to the step that fits. When a request is followed on the map instead of the mission, open the map, press Y and choose the mission.
5. *Starter*: Rowlet, Cyndaquil or Oshawott. *Who comes along*: in mission 13 you choose Adaman (then Dialga is caught first) or Irida (then Palkia).

After each save the program sets *Start at segment* and *Start at step* to that save. To go on after a stop, press Start again.

## What you play yourself

- **The doors in Snowpoint Temple** (mission 12). The program stops in front of them and says the order: Rock, Steel, Ice; then Ice, Rock, Steel, Rock, Ice; then Steel, Ice, Rock, Ice, Steel, Rock. Save behind the last door and press Start.
- **Balls.** On the way the program picks up what lies in front of it and makes Poké Balls once, when the story teaches it. It does not buy any. Before the hard parts it looks in your hand, and it stops when there are no Poké Balls at all.
- **After the banishment** (mission 13) the village is closed to you for a while. The program follows the mission there as anywhere else, but nobody has tried it: stay near.

## How it finds its way

It has no list of button presses for the way. It opens the map, and reads from it:

- the name of the region and the place and direction of the red arrow, that is you;
- the mark of the mission, and the name of the mission with what there is to do;
- the ground: water, slopes and cliffs, in squares of 8 pixels.

From that it works out a route each time, around lakes and cliffs. It turns the camera to the next corner, walks for a few seconds, looks at the map again, and learns how fast you walk and how far a push of the stick turns the camera. Where it does not get through it remembers that for the next route. While it walks it keeps the mark of the mission in the world at the angle that the map says. Once a camp is known it travels there when that saves a good part of the way, and it rides Wyrdeer, Basculegion and Sneasler from the mission on that gives them to you.

## How it plays

- **Talking:** B goes on in a text, and each question is read: the answer that agrees, except where the story wants another one. When the same question comes back it takes the next answer.
- **Battles:** it reads both names, the levels and the four moves with their PP, and takes the move that does the most by types and power. When a Pokémon faints the next one comes.
- **Training:** before the hard battles it battles wild Pokémon around a camp until the first Pokémon of the team has the level in the table below, and rests in the tent after five battles or when one fainted. *Extra levels when training* adds to that.
- **Research:** where the story waits for a star of the Survey Corps, it catches what it finds, up to five of a kind, and battles after that. Then it reports to the professor in the camp, and goes on when Captain Cyllene has a new rank for you.
- **Nobles:** it throws balms and dodges, and fights the battle when there is one.
- **Saving:** at the end of a segment and before each noble.

## When something goes wrong

A lost battle costs nothing but time: the program trains two levels more and tries again, as often as *Lost battles before a reset* says. When it is stuck, it goes back to the last save, as often as *Tries per save* says, and then stops with a picture and the reason. A few reasons and what helps:

| It says | What to do |
|---|---|
| "The map shows no mission of the story" | A request is followed: open the map, press Y and choose the mission. |
| "The story does not go on at ..." | Play that bit yourself, save, and press Start. The program finds its place again. |
| "The game asks this again and again" | Answer the question yourself, save, and press Start. |
| "There are no Poke Balls for what comes next" | Make or buy some, save, and press Start. |
| "No way through here", many times in the log | Send the log and the picture: the map says the ground is open there and it is not. |

With *Start again by itself after an error* the programs page presses Start again after a minute, at most 3 times an hour.

## Not the same as FireRed

The [Auto Story of FireRed](FRLG-AUTOSTORY.md) is the example for this one: a table with the whole story, a step to play for each line, saves in between, a level to train to before each hard battle, a chapter guide that is written from that same table, and a made-up game that plays all of it in the tests. Two things cannot be the same, because nobody has the source code of Legends: Arceus:

- **The routes are not worked out beforehand.** For FireRed a generator plans every step on the game's own maps. Here the program reads the map on the screen and plans while it plays.
- **The battles are not simulated.** The levels to train to are estimates from the levels of the opponents, not the outcome of thousands of simulated battles.

The places on the map and the course of the story come from guides that describe the story. What the map says there is to do was seen for missions 1 to 7. From mission 8 on the program looks for words from descriptions of the story, so it may need more help there.

## The chapters

These tables are written from the story in the program by [la_story_guide.py](../.github/scripts/la_story_guide.py).

<!-- chapters: written by .github/scripts/la_story_guide.py, do not edit by hand -->

### Mission 1: In an Unfamiliar Land

| Start at segment | Starts at | What it does |
|---|---|---|
| `M01_01_BEACH: Prelude Beach` | the beach, in a new game | Professor Laventon on the beach; The three runaway Pokemon on the beach; With the professor to Jubilife Village. *No save here*: goes on into the next segment |
| `M01_02_VILLAGE: Jubilife Village` | Jubilife Village | To the Wallflower; To the quarters, and the first night; To Captain Cyllene, about a trial |

### Mission 2: The Galaxy Team's Entry Trial

| Start at segment | Starts at | What it does |
|---|---|---|
| `M02_01_STARTER: The first partner` | Galaxy Hall (Jubilife Village) | To Captain Cyllene; Choose the starter from Professor Laventon |
| `M02_02_TRIAL: The trial in the Obsidian Fieldlands` | Galaxy Hall (Jubilife Village) | Volo at the front gate, and to the Fieldlands; Catch a Bidoof; Tell what was caught; Catch a Starly; Tell what was caught; Catch a Shinx; Tell what was caught |
| `M02_03_SURVEY_CORPS: Into the Survey Corps` | Fieldlands Camp (Obsidian Fieldlands) | Report to Captain Cyllene; Put on the uniform; Commander Kamado on the third floor |

### Mission 3: The Basics of Crafting

| Start at segment | Starts at | What it does |
|---|---|---|
| `M03_01_CRAFTING: The craftworks` | Galaxy Hall (Jubilife Village) | To the craftworks; Craft Poke Balls; The Pokedex |

### Mission 4: Getting to Work on Research Tasks

| Start at segment | Starts at | What it does |
|---|---|---|
| `M04_01_TASKS: Research tasks` | Jubilife Village | To the Fieldlands; Research on Aspiration Hill; Catch a Starly without being seen; On to Horseshoe Plains; Battle and catch a Buizel; Tell what was caught |
| `M04_02_FIRST_STAR: The first star` | Horseshoe Plains (Obsidian Fieldlands) | Research for the first star; To Captain Cyllene for the star; Dinner at the Wallflower, and to bed |

### Mission 5: A Request from Mai

| Start at segment | Starts at | What it does |
|---|---|---|
| `M05_01_MAI: Mai of the Diamond Clan` | Jubilife Village | A battle at the training grounds; Train for Mai and the alpha Kricketune (level 13); Have 30 balls; To Mai in the Fieldlands |
| `M05_02_WYRDEER: Wyrdeer` | Deertrack Path (Obsidian Fieldlands) | The alpha Kricketune and Wyrdeer; Report |

### Mission 6: Summoned by Commander Kamado

| Start at segment | Starts at | What it does |
|---|---|---|
| `M06_01_SUMMONED: Adaman and Irida` | Jubilife Village | To Commander Kamado |

### Mission 7: The Frenzy of the Lord of the Woods

| Start at segment | Starts at | What it does |
|---|---|---|
| `M07_01_HEARTWOOD: Through the Heartwood` | Galaxy Hall (Jubilife Village) | To Captain Cyllene; Train for Lian and Irida (level 19); To Heights Camp; Over the dam to Lian at Grandtree Arena |
| `M07_02_FLUTE: The Celestica Flute` | Grandtree Arena (Obsidian Fieldlands) | To Professor Laventon; To Heights Camp; The flute, and the first ride on Wyrdeer; Irida at Grandtree Arena |
| `M07_03_KLEAVOR: The noble Kleavor` | Grandtree Arena (Obsidian Fieldlands) | Rest before the noble; Have 15 balls; *save*; Kleavor: balms, dodging, and the battles in between; Report to Commander Kamado |

### Mission 8: Arezu's Predicament

| Start at segment | Starts at | What it does |
|---|---|---|
| `M08_01_SECOND_STAR: The second star` | Galaxy Hall (Jubilife Village) | Kamado, and the Crimson Mirelands; Research for the second star; To Captain Cyllene for the star |
| `M08_02_CALABA: Calaba and Coin` | Galaxy Hall (Jubilife Village) | To Captain Cyllene; Train in the Fieldlands (level 24); To the Mirelands; Calaba at the Solaceon Ruins |
| `M08_03_URSALUNA: Ursaluna` | the Solaceon Ruins (Crimson Mirelands) | Train for Ursaluna (level 28); Ursaluna at Sludge Mound; Adaman in the village |
| `M08_04_AREZU: The search for Arezu` | Jubilife Village | To Bogbound Camp; On Ursaluna along the trail to Arezu; Train for Lilligant (level 31); To Brava Arena |
| `M08_05_LILLIGANT: The noble Lilligant` | Brava Arena (Crimson Mirelands) | Rest before the noble; *save*; Lilligant: balms, dodging, and the battles in between; Report to Commander Kamado |

### Mission 9: A New Mission

| Start at segment | Starts at | What it does |
|---|---|---|
| `M09_01_NEW_MISSION: The Cobalt Coastlands` | Galaxy Hall (Jubilife Village) | Prelude Beach, and Kamado's office |

### Mission 10: The Lordless Island

| Start at segment | Starts at | What it does |
|---|---|---|
| `M10_01_THIRD_STAR: The third star` | Jubilife Village | Research for the third star; To Captain Cyllene for the star; Train for Irida (level 33) |
| `M10_02_PALINA: Irida and Palina` | Bogbound Camp (Crimson Mirelands) | To the Coastlands; Irida's battle; Palina on the Veilstone Cape; Iscan on Aipom Hill |
| `M10_03_DUSCLOPS: A Dusclops for Iscan` | Aipom Hill (Cobalt Coastlands) | Until the evening; Catch a Dusclops; Iscan, and Basculegion at Ginkgo Landing |
| `M10_04_FIRESPIT: Firespit Island` | Ginkgo Landing (Cobalt Coastlands) | Train for the Miss Fortunes (level 38); Over the sea to the Miss Fortunes |
| `M10_05_ARCANINE: The noble Arcanine` | Firespit Island (Cobalt Coastlands) | Rest before the noble; *save*; Arcanine: balms, dodging, and the battles in between; Report to Commander Kamado |

### Mission 11: Scaling Perilous Heights

| Start at segment | Starts at | What it does |
|---|---|---|
| `M11_01_FOURTH_STAR: The fourth star` | Galaxy Hall (Jubilife Village) | Adaman's battle, and Kamado's office; Research for the fourth star; To Captain Cyllene for the star |
| `M11_02_WAYWARD_CAVE: Ingo and the Wayward Cave` | Galaxy Hall (Jubilife Village) | Ingo at the training grounds; To the Highlands; Behind Ingo through the Wayward Cave; Melli at the Ancient Quarry |
| `M11_03_SNEASLER: Sneasler` | the Ancient Quarry (Coronet Highlands) | Train for Ingo and Melli (level 45); Ingo on the Clamberclaw Cliffs; Up the cliffs to Melli at Moonview Arena |
| `M11_04_ELECTRODE: The noble Electrode` | Moonview Arena (Coronet Highlands) | Rest before the noble; *save*; Electrode: balms, dodging, and the battles in between; Report to Commander Kamado |

### Mission 12: The Slumbering Lord of the Tundra

| Start at segment | Starts at | What it does |
|---|---|---|
| `M12_01_FIFTH_STAR: The fifth star` | Galaxy Hall (Jubilife Village) | Research for the fifth star; To Captain Cyllene for the star; Train for Gaeric (level 51); To Captain Cyllene |
| `M12_02_GAERIC: Gaeric and Sabi` | Galaxy Hall (Jubilife Village) | To the Icelands; Gaeric at Avalugg's Legacy; After Sabi to Snowpoint Temple |
| `M12_03_TEMPLE: Snowpoint Temple` | Snowpoint Temple (Alabaster Icelands) | The three doors of the temple; Sabi's battle, and Braviary |
| `M12_04_ETERNAL_ICE: Eternal Ice` | Snowpoint Temple (Alabaster Icelands) | On Braviary to the top of Avalugg's Legacy; Gaeric at Icepeak Arena; Train for Avalugg (level 57) |
| `M12_05_AVALUGG: The noble Avalugg` | Icepeak Camp (Alabaster Icelands) | Rest before the noble; *save*; Avalugg: balms, dodging, and the battles in between; Report to Commander Kamado |

### Mission 13: Disaster Looming

| Start at segment | Starts at | What it does |
|---|---|---|
| `M13_01_BANISHED: Banished` | Galaxy Hall (Jubilife Village) | Kamado, the Wallflower, and the red sky; Out of the village; Lian at Grandtree Arena; Mai at the Worn Bridge; With Volo to the Ancient Retreat; Choose Adaman or Irida |

### Mission 14: The Trial of Lake Verity

| Start at segment | Starts at | What it does |
|---|---|---|
| `M14_01_VERITY: The trial of Lake Verity` | the Ancient Retreat | Train for the alphas of the lakes (level 60); To the Fieldlands; Goodra, and the questions of Mesprit; Back to Cogita |

### Mission 15: The Trial of Lake Valor

| Start at segment | Starts at | What it does |
|---|---|---|
| `M15_01_VALOR: The trial of Lake Valor` | the Ancient Retreat | To the Mirelands; Overqwil, and the trial of Azelf; Back to Cogita |

### Mission 16: The Trial of Lake Acuity

| Start at segment | Starts at | What it does |
|---|---|---|
| `M16_01_ACUITY: The trial of Lake Acuity` | the Ancient Retreat | To the Icelands; Zoroark, and the question of Uxie; Back to Cogita; The Red Chain at the Shrouded Ruins |

### Mission 17: Atop Mount Coronet

| Start at segment | Starts at | What it does |
|---|---|---|
| `M17_01_CORONET: Up Mount Coronet` | the Shrouded Ruins (Crimson Mirelands) | Captain Cyllene in the village; Train for Beni and Kamado (level 64); Have 30 balls; Rest at Summit Camp; *save*; Beni at the Stone Portal; Commander Kamado |
| `M17_02_FIRST_DRAGON: At the Temple of Sinnoh` | the Stone Portal (Coronet Highlands) | To the top; Catch the first of Dialga and Palkia |

### Mission 18: The Counterpart

| Start at segment | Starts at | What it does |
|---|---|---|
| `M18_01_ORIGIN_BALL: The Origin Ball` | the Stone Portal (Coronet Highlands) | Professor Laventon and the plates; To Mountain Camp; Charm at the Primeval Grotto; The Origin Ball; Train for the last battle (level 66) |
| `M18_02_COUNTERPART: The other dragon, and the credits` | Icepeak Camp (Alabaster Icelands) | Rest at Summit Camp; *save*; To the Temple of Sinnoh; The other dragon in its Origin Forme: balms, dodging, and the battles in between; The Origin Ball, and the credits. The end |

<!-- end of the chapters -->
