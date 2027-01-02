# Sword and Shield Auto Story

*Experimental.* Plays the story of Pokémon Sword or Shield, from a new game to the Champion and the credits, in the game's own tile under **Story**. After the first trip to the Wild Area it needs the expansion The Crown Tundra, because there it catches [the three strong Pokémon](#the-three-strong-pokémon) that win the story. The checkpoints and the way they are played come from [GamePilot](https://github.com/dayfine/GamePilot) by [dayfine](https://github.com/dayfine) (MIT), who played them on a Switch with an English Shield, at 1080p. GamePilot goes to the fifth badge. Nobody has played `01.26` to `01.29`, `07.09a` to `07.09m` and everything from `09.01` on with a program yet: the first ones are Dynamax Adventures, and in the others the program [looks for the way itself](#the-parts-without-a-route). All of it is written anew in C++. A tester played this version on a Switch on 31 December 2026, up to Hop's house in `01.03`; what comes after that has not run on a console yet: [items 2.24 and 2.24a of the test list](HARDWARE-TESTS.md) say what to try.

- [Before you start](#before-you-start)
- [The three strong Pokémon](#the-three-strong-pokémon)
- [When something goes wrong](#when-something-goes-wrong)
- [The AI rescues when stuck](#the-ai-rescues-when-stuck)
- [The checkpoints](#the-checkpoints)
- [How it plays](#how-it-plays)
- [The parts without a route](#the-parts-without-a-route)

## Before you start

1. A new game needs a user of the console **without a save of this game**. The program never deletes a save: a second user on the Switch is the safe way to try it.
2. Put the game on the **first tile** of the HOME screen and stay on HOME. A game that is running gets closed without saving. The program takes the user that the console offers first, which is the one who played last: start the game once with the empty user and close it again before the first run.
3. Set *Game Language* (English, Spanish, French, German, Italian, Japanese with or without kanji, or Simplified or Traditional Chinese), *Player Look* and *Player Name*. A name has at most 12 characters, and at most 6 in Japanese and Chinese; it is typed in plain letters. English is the only language it was played in. Also for a game that you started yourself, *Game Language* has to be the language of that game: the names of the areas in the Wild Area are only read when it says English.
4. *Checkpoints* is the part of the story to play. Start with `00.00` for a new game; the last one is `16.05`. A program that you used before keeps its old end, `08.04`: choose a later one. If it had played `08.04` already, also set the start to `09.01`: its start stays at `08.04`. The starter is always Sobble.

The program saves after every checkpoint and sets the start checkpoint to the next one. To go on after a stop, press Start again.

`01.01` changes the options of the game: fast text, no battle effects, battle style set, automatic boxes, no nicknames, movies skipped, and **autosave off**. It does that in whichever save it is in, so start at a checkpoint after `00.00` only with the save of this story. The save that the program goes back to is then always its own.

## The three strong Pokémon

The story is won with three Pokémon of level 65 that are caught in the Crown Tundra, right after the first trip to the Wild Area. So **from `01.20` on** the game needs the expansion **The Crown Tundra**. Without it the story ends at `01.19`.

The option *The three strong Pokémon* says who catches them:

- **The program catches them** (experimental: tried in a made-up game, never on a console). From `01.26` to `01.28` it plays **Dynamax Adventures** in the Max Lair with the part of the program that also plays *Auto Max Lair*: alone, with three Trainers of the game and without the internet. It fights as well as it can but keeps only a Pokémon that is good for the rest of the story, one in each checkpoint, and never takes the legendary one at the end, so that one is still there for you. An adventure takes about half an hour (a guess), and a checkpoint plays at most eight, so this can take some hours. It throws Poké Balls only: have at least 20, because Kabu's Gym mission (`06.11`) needs about 12 of them later. In `01.29` it puts the party in order and walks out. The party must be Sobble, Slowpoke and nothing else before it starts.
- **I catch them myself**. The program stops after `01.25`, says what to do, and has set the start checkpoint to `02.01`. Play Dynamax Adventures until you have three. They have to be the first, third and fifth of the party, with Slowpoke second and Sobble fourth: when they came in behind Sobble and Slowpoke, swap the first and the fourth. Take no sixth one along: these five have to be the whole party, because the next checkpoints put all but Slowpoke in Box 1. Keep Box 1 empty. The first of the party fights all battles, so make that one with four strong attacks. Then walk out of the Max Lair and save right there, with the cave behind you, and press Start again.

In **Sword** some people are others: Klara instead of Avery, Bea instead of Allister in Stow-on-Side, and Gordie instead of Melony in Circhester. Their scenes were not played by anyone with this route. The names of the areas in the Wild Area are only read in English; in another language any new name counts.

## When something goes wrong

A checkpoint that fails loads the save before it and is played again, as often as *Attempts per Checkpoint* says. A new game that fails before its first save starts over from HOME. A **lost battle** is such a failure too, except where the story goes on after a loss (Peony in `01.22` and the Onix in `03.03`): the program sees it from the HP bars, from what the game says to the loser (in English), and after a Gym Leader from the goal at the bottom of the X menu, which is another one once you have the badge. So the save from before the battle stays, and the next attempt [chooses its moves](#how-it-plays) instead of pressing one. When it loses the same battle on every attempt, make the team stronger, save in the same place and press Start again. When it stops for good, the program takes a picture of the screen, goes to HOME and says at which checkpoint and step it was.

With *Start again by itself after an error* AIPlaysAll then presses Start again after a minute, at most 3 times an hour. When the board came loose from the computer, it waits until the board is back.

## The AI rescues when stuck

*Experimental, off by default, and only tried without a real model.* With *The AI rescues when stuck* on, [AI Plays](FEATURES.md) gets the game when a checkpoint used up its attempts: at the save before that checkpoint, with its steps and what went wrong as the goal. When it says that it is there, the program plays the next checkpoint and saves only when that passes, because the AI can be wrong and a save in the wrong place would lose the good one. Otherwise the run stops, with the save still before the hard part. After a rescue of the last checkpoint of a run nothing is saved: do that yourself. Each checkpoint is rescued once, and there are limits on the cost, the minutes and the rescues in a run.

It plays with what is set in the *AI Assistant*, *Settings*, *AI services*:

- **Claude** (the model Haiku), billed to you by Anthropic;
- **another AI**, which must see pictures and use tools: that service bills you;
- **a local model** (Ollama, LM Studio or llama.cpp), which must do the same. It costs nothing. On a slow computer, raise *Rescue: minutes at most*.

## The checkpoints

### Postwick to the Crown Tundra

| Checkpoint | What it does |
|---|---|
| `00.00` | New game: language, look, name and Chairman Rose |
| `01.01` | The options of the game |
| `01.02` | The bag, and out of the house |
| `01.03` | Hop's house |
| `01.04` | Route 1 to Wedgehurst Station and back to Hop's yard |
| `01.05` | Choose Sobble, first battle with Hop |
| `01.06` | Into the Slumbering Weald |
| `01.07` | The Slumbering Weald and the legendary Pokemon |
| `01.08` | Mom's goodbye |
| `01.09` | Route 1: Leon's catching lesson |
| `01.10` | Route 1 to the lab, the Pokedex |
| `01.11` | The Pokemon Center of Wedgehurst |
| `01.12` | To the start of Route 2 |
| `01.13` | Leon's 20 Poke Balls |
| `01.14` | Route 2 to Professor Magnolia's house |
| `01.15` | Battle with Hop, the Dynamax Band |
| `01.16` | Back to Wedgehurst Station, the train to the Wild Area |
| `01.17` | Exit Wild Area Station to the Meetup Spot, get the Box Link from Sonia, and save |
| `01.18` | Return to Wedgehurst Station and clear Avery's Slowpoke cutscene |
| `01.19` | Catch the Galarian Slowpoke in Wedgehurst Station |
| `01.20` | Board train to Crown Tundra Station |
| `01.21` | Exit Crown Tundra Station into Slippery Slope |
| `01.22` | Clear Peony intro cutscene and battle in Slippery Slope |
| `01.23` | Walk down Slippery Slope to the Max Lair entrance |
| `01.24` | Enter the Max Lair and clear the Dynamax Adventure intro |
| `01.25` | Hear the Dynamax Adventure explanation and let Peony leave |
| `01.26` | Catch the first strong Pokemon in a Dynamax Adventure |
| `01.27` | Catch the second strong Pokemon in a Dynamax Adventure |
| `01.28` | Catch the third strong Pokemon in a Dynamax Adventure |
| `01.29` | Order the party and leave the Max Lair |

### Back from the Crown Tundra

| Checkpoint | What it does |
|---|---|
| `02.01` | Walk from the Max Lair to Crown Tundra Station |
| `02.02` | Take the train from Crown Tundra Station to the Wild Area Station |

### Motostoke, the Gym Challenge

| Checkpoint | What it does |
|---|---|
| `03.01` | Put the strong team in Box 1 inside the Wild Area Station |
| `03.02` | Box Sobble and walk to the note by the Meetup Spot fence |
| `03.03` | Lose to the Onix, take the escort and climb into Motostoke |
| `03.04` | Take the strong team back out of Box 1 in Motostoke |
| `03.05` | Sonia at Motostoke's Pokémon Center, then Leon at the lift |
| `03.06` | Sign up for the Gym Challenge at Motostoke Stadium |
| `03.07` | Walk west along the stadium's tier into the Budew Drop Inn |
| `03.08` | Clear Team Yell from the Budew Drop Inn's desk and check in |
| `03.09` | Escorted to Motostoke Stadium for the opening ceremony |
| `03.10` | The Flying Taxi to Motostoke's west Pokémon Center, then Hop's battle |

### Turffield, the first badge (Grass)

| Checkpoint | What it does |
|---|---|
| `04.01` | Route 3 to Sonia |
| `04.02` | Route 3 north to the Galar Mine |
| `04.03` | Galar Mine to Bede |
| `04.04` | Route 4 to Turffield |
| `04.05` | Turffield's geoglyph, Sonia and Hop, into the stadium |
| `04.06` | Register for Turffield's Gym mission and enter its field |
| `04.07` | Herd the first pen's Wooloo onto the mat |
| `04.08` | Herd the second pen's Wooloo onto the mat |
| `04.09` | Beat Gym Trainer Leah, then herd the third pen's Wooloo up its east side onto the mat |
| `04.10` | Climb out of Turffield's Gym mission into the tunnel before Milo's pitch |
| `04.11` | Beat Gym Leader Milo for the Grass Badge |

### Hulbury, the second badge (Water)

| Checkpoint | What it does |
|---|---|
| `05.01` | Leave Turffield for Route 5 and battle the interviewer |
| `05.02` | Chase Team Yell off the Rotom Bike on Route 5 |
| `05.03` | Battle Hop on Route 5's long bridge |
| `05.04` | Route 5 into Hulbury and Oleana's greeting |
| `05.05` | Find Nessa by Hulbury's lighthouse |
| `05.06` | Register for Hulbury's Gym mission and enter it |
| `05.07` | Beat Julia on the Hulbury Gym mission's first platform |
| `05.08` | Press the Hulbury Gym mission's first switches |
| `05.09` | Beat Heather on the Hulbury Gym mission's second platform |
| `05.10` | Press the Hulbury Gym mission's second switches |
| `05.11` | Beat Lynn on the Hulbury Gym mission's third platform |
| `05.12` | Press the Hulbury Gym mission's third switches |
| `05.13` | Leave the Hulbury Gym mission for the tunnel before Nessa's pitch |
| `05.14` | Beat Gym Leader Nessa for the Water Badge |
| `05.15` | Leave Hulbury Stadium and get Rose's League Card from Oleana |
| `05.16` | Dinner with Chairman Rose at Hulbury's seafood restaurant |

### Motostoke, the third badge (Fire)

| Checkpoint | What it does |
|---|---|
| `06.01` | From the Captain's Table to Galar Mine No. 2 |
| `06.02` | Galar Mine No. 2: Bede's battle |
| `06.03` | Galar Mine No. 2: Worker Francis |
| `06.04` | Galar Mine No. 2: Team Yell and Hop's double battle |
| `06.05` | Galar Mine No. 2: Rail Staff Vincent |
| `06.06` | Galar Mine No. 2: Kabu, out to the Motostoke Outskirts |
| `06.07` | Motostoke Outskirts: Flying Taxi to Motostoke, a heal, up the lift |
| `06.08` | Budew Drop Inn: Marnie's battle, the night, Kabu's League Card |
| `06.09` | Motostoke Stadium: Hop at the door |
| `06.10` | Motostoke Stadium: register for Kabu's gym mission |
| `06.11` | Motostoke Stadium: catch the east patch's Sizzlipede in Kabu's gym mission |
| `06.12` | Motostoke Stadium: catch the west patch's Vulpix in Kabu's gym mission |
| `06.13` | Motostoke Stadium: catch the north patch's Litwick and clear Kabu's gym mission |
| `06.14` | Beat Gym Leader Kabu for the Fire Badge |
| `06.15` | Out of Motostoke Stadium: Hop and Bede at the foot of Motostoke's stairs |

### Hammerlocke and Stow-on-Side, the fourth badge (Ghost in Shield, Fighting in Sword)

| Checkpoint | What it does |
|---|---|
| `07.01` | Wild Area: east along Motostoke's wall and across the canal bridge into Motostoke Riverbank |
| `07.02` | Wild Area: north up Motostoke Riverbank under the road into Bridge Field |
| `07.03` | Wild Area: Bridge Field from the giant tree up to the plateau's brick walls |
| `07.04` | Wild Area: from Bridge Field's plateau between the bridge pillars into Stony Wilderness |
| `07.05` | Wild Area: Stony Wilderness from the bridge pillars to the wide low rock |
| `07.06` | Wild Area: from Stony Wilderness's wide low rock into Dusty Bowl |
| `07.07` | Wild Area: across Dusty Bowl and up its slope to a big rock |
| `07.08` | Wild Area: by Rotom Bike from Dusty Bowl's big rock past den 1 to the rock in front of den 2 |
| `07.09` | Wild Area: by Rotom Bike from Dusty Bowl's den 2 to the grass short of Hammerlocke's gate |
| `07.09a` | Hammerlocke: the badge check at the gate, and into the city |
| `07.09b` | Hammerlocke Stadium: Chairman Rose's power plant |
| `07.09c` | Hammerlocke: Leon in the street |
| `07.09d` | Hammerlocke: taxi to the west Pokémon Center, and a heal |
| `07.09f` | Hammerlocke Vault: Raihan at the door, and up to Sonia at the tapestries |
| `07.09g` | Hammerlocke: over the west drawbridge to Route 6 |
| `07.09h` | Route 6: Team Yell and the sleeping Silicobra |
| `07.09i` | Route 6: Beauty Anita |
| `07.09k` | Route 6: up two ladders and north to the stone arch |
| `07.09l` | Route 6: past the Diglett carvings to Stow-on-Side |
| `07.09m` | Stow-on-Side: heal in the Pokémon Center |
| `07.10` | Stow-on-Side: out of the Pokémon Center onto the street |
| `07.11` | Stow-on-Side: through the market to the stadium stairs and Hop's battle |
| `07.12` | Stow-on-Side Stadium: up the stairs, in and registered for the Gym mission |
| `07.13` | Stow-on-Side Gym mission: the first teacup course and its trainer |
| `07.14` | Stow-on-Side Gym mission: the second teacup course and its trainer |
| `07.15` | Stow-on-Side Gym mission: the third teacup course and its trainer |
| `07.16` | Climb to the Stow-on-Side Gym mission's goal |
| `07.17` | Beat Gym Leader Allister for the Ghost Badge |
| `07.18` | Climb to Stow-on-Side's mural and beat Bede |
| `07.19` | Leave Stow-on-Side for Glimwood Tangle |

### Ballonlea, the fifth badge (Fairy)

| Checkpoint | What it does |
|---|---|
| `08.01` | Through Glimwood Tangle to Ballonlea |
| `08.02` | Ballonlea's stadium and the gym's registration |
| `08.03` | Opal's auditions |
| `08.04` | Opal's gym battle |

### Circhester, the sixth badge (Ice in Shield, Rock in Sword)

| Checkpoint | What it does |
|---|---|
| `09.01` | Ballonlea: with Opal to Hammerlocke |
| `09.02` | Hammerlocke: heal in the Pokémon Center by the entrance |
| `09.03` | Hammerlocke: Sonia and the quake, and out of the east gate to Route 7 |
| `09.04` | Route 7: Hop at the end of the bridge |
| `09.05` | Route 7: north to the tunnel of Route 8 |
| `09.06` | Route 8: down into the ruins to Doctor Joanna |
| `09.11` | Route 8: over the ruins and Steamdrift Way to Circhester |
| `09.12` | Circhester: heal in the Pokémon Center |
| `10.01` | Circhester: to the stadium |
| `10.02` | Circhester Gym mission: registered, and the first field to its trainer |
| `10.03` | Circhester Gym mission: into the second field to its first trainer |
| `10.04` | Circhester Gym mission: the second field's other trainer |
| `10.05` | Circhester Gym mission: into the third field to its platform |
| `10.06` | Beat Gym Leader Gordie or Melony for the sixth badge |
| `10.07` | Circhester: Sonia in front of the stadium |
| `10.08` | Circhester: the restaurant, and Hop at the Hero's Bath |
| `10.09` | Circhester: heal in the Pokémon Center after the Hero's Bath |

### Spikemuth, the seventh badge (Dark)

| Checkpoint | What it does |
|---|---|
| `11.01` | Circhester: out of the town to Route 9 |
| `11.02` | Route 9: over the bridge to Circhester Bay |
| `11.04` | Circhester Bay: Team Yell, and by bicycle over the water to Outer Spikemuth |
| `11.05` | Outer Spikemuth: the closed gate and Marnie's battle |
| `11.06` | Spikemuth: in by the side entrance and a heal |
| `11.07` | Spikemuth's gym mission: the first Grunt |
| `11.08` | Spikemuth's gym mission: the second Grunt |
| `11.09` | Spikemuth's gym mission: the third Grunt |
| `11.10` | Spikemuth's gym mission: the fourth Grunt |
| `11.11` | Spikemuth's gym mission: the building and the double battle |
| `11.12` | Beat Gym Leader Piers for the Dark Badge |

### Hammerlocke, the eighth badge (Dragon)

| Checkpoint | What it does |
|---|---|
| `12.01` | Route 9: into the tunnel to Hammerlocke |
| `12.02` | Route 9 Tunnel: through it to Hop on Route 7 |
| `12.03` | Flying Taxi to Hammerlocke and a heal |
| `12.04` | Hammerlocke: Leon and Professor Magnolia, and into the gym |
| `12.05` | Raihan's gym mission: Sebastian's double battle |
| `12.06` | Raihan's gym mission: Camilla's double battle |
| `12.07` | Raihan's gym mission: Aria's double battle |
| `12.08` | Beat Gym Leader Raihan for the Dragon Badge |
| `12.09` | Hammerlocke: Sonia in front of the stadium |
| `12.10` | Hammerlocke: a heal before Route 10 |

### Route 10 and Wyndon

| Checkpoint | What it does |
|---|---|
| `13.01` | Hammerlocke Station: the train to White Hill Station |
| `13.02` | White Hill Station: out to Hop on Route 10 |
| `13.03` | Route 10: Doctor Graham |
| `13.04` | Route 10: up the long slope and west to the camp |
| `13.05` | Route 10: the first trainer of the upper slope |
| `13.06` | Route 10: the second trainer of the upper slope |
| `13.07` | Route 10: over the top into Wyndon |
| `13.08` | Wyndon: a heal at its Pokémon Center |
| `13.50` | Training on Route 10: round 1 of 10, to level 70 |
| `13.51` | Training on Route 10: round 2 of 10, to level 71 |
| `13.52` | Training on Route 10: round 3 of 10, to level 72 |
| `13.53` | Training on Route 10: round 4 of 10, to level 73 |
| `13.54` | Training on Route 10: round 5 of 10, to level 74 |
| `13.55` | Training on Route 10: round 6 of 10, to level 75 |
| `13.56` | Training on Route 10: round 7 of 10, to level 76 |
| `13.57` | Training on Route 10: round 8 of 10, to level 77 |
| `13.58` | Training on Route 10: round 9 of 10, to level 78 |
| `13.59` | Training on Route 10: round 10 of 10, to level 78 |

### The Champion Cup and Rose Tower

| Checkpoint | What it does |
|---|---|
| `14.01` | Wyndon: by taxi to the stadium |
| `14.02` | Semifinal against Marnie |
| `14.03` | Semifinal against Hop |
| `14.04` | Piers, Oleana and the first League staff member |
| `14.05` | The second League staff member |
| `14.06` | The third League staff member |
| `14.07` | Wyndon Station, Rose Tower and Elijah |
| `14.08` | Up Rose Tower's lift with Hop |
| `14.09` | Oleana on top of Rose Tower |

### The finals and the Slumbering Weald

| Checkpoint | What it does |
|---|---|
| `15.01` | Finals: Bede |
| `15.02` | Finals: Nessa |
| `15.03` | Finals: Bea or Allister |
| `15.04` | Finals: Raihan |
| `15.05` | The match that does not start |
| `15.06` | Through the Slumbering Weald to Hop |
| `15.07` | The altar, and by taxi to Hammerlocke |

### Eternatus and the Champion

| Checkpoint | What it does |
|---|---|
| `16.01` | Hammerlocke Stadium: down to the Energy Plant |
| `16.02` | Chairman Rose and Eternatus |
| `16.03` | Three days later: heal at the stadium |
| `16.04` | Back into Wyndon Stadium |
| `16.05` | Champion Leon and the credits |

Each one starts from the save at the end of the one before it. After `16.05` the story is over: the player is the Champion and stands at home in Postwick. The program cannot see from a save which checkpoint it is: when you choose the start yourself, choose the one where your save really is.

## How it plays

- **Walks** are a list of directions and times. The program watches how the ground moves on the screen: a player who stands still is seen within half a second, and it walks around what is in the way. The time of a leg only counts while the player really walks. Some legs are longer than the way, to end in a corner where the next one starts (past the door of Hop's house, for one): when the player stands against something there and the time of the leg is up, the next leg begins. 103 of the 303 walks, all of them from `04.06` on, only go by the clock, as in GamePilot: there the game turns the camera or holds it still, or a scene comes in between, so the ground does not show whether the player walks.
- **Texts** are read on with A (or B where A would start the talk again) until the player can walk: then X opens the menu.
- **The goal** at the bottom of the X menu ("+ Check map") says whether a part of the story is done. The program compares how it looks, not what it says, so this works in every language.
- **Battles** use Sobble's third move up to `01.25`. After that your own strong Pokémon leads: its first move, the next one after four turns, and the next one too when a move has no PP. Wild battles on the way are run from. No Pokémon learns a new move: the program turns it down.
- **After a lost battle** the program fights the next attempt another way (experimental: tried in a made-up game and on a few pictures, not on a console). It reads who stands in front of it, in every language of the game, and chooses each move by its type, its power and the PP that are left. The attempt after a loss Dynamaxes at once, the one after that when the last Pokémon of the other side comes out. In the [parts without a route](#the-parts-without-a-route) it fights like this from the first attempt. The moves of a Pokémon from the Max Lair are in a table; for any other one the program goes by the words that the game puts on the moves (in English) and by what did damage. Double battles are always fought by pressing.
- **The Wild Area** is walked by the names of its areas, which slide in at the bottom right, and with the camera turned back after each battle.
- **The Gym missions**: in Turffield it sees how the Wooloo stand in the pen and how many are on the mat, and in Stow-on-Side in which lane the teacup is. In Hulbury it walks to each water switch and presses A until the switch answers, and in Motostoke it catches one Pokémon in each patch of grass. In Ballonlea it only walks and presses A, so Opal's questions get the first answer, right or wrong.

## The parts without a route

*Experimental: tried in a made-up game only.* The [Auto Story of FireRed](FRLG-AUTOSTORY.md) knows every tile of its maps, because the game's maps are public, and works out each route before it walks. For Sword and Shield there are no such maps. What comes closest is this: a checkpoint has **hints** in the order in which public guides tell the way ("north to the wall, then east, up the ladder") and an **end** that the program can see on the screen: a door, a scene, a battle, the name of an area.

- **The search.** The program walks along the hints and draws a map of where it could walk and where it stood still. When a hint does not work, it goes round what is in the way, tries the openings nearest to the hint first, and goes back when a way ends. It presses A at a wall, for a ladder or a person, and goes on after wild battles, trainers and texts.
- **It learns.** The map and the way that worked are kept in `PokemonSwSh-AutoStory-Ways.json` in the settings folder. The next time it walks that way at once. An attempt that found out something new does not count as one of the *Attempts per Checkpoint*, at most eight times. To make it start over, close the program and delete that file.
- **It takes time.** The first run through such a part can take many minutes and several attempts, and it will get stuck in places. When a search works, the detail log has the way as a line "Search ...: the way that worked": send that line, and everybody gets the way as a fixed route.
- **Where it is.** The program reads the place on the save screen (without saving) and the names of the areas that slide in. It only knows these names in English; in another language it can see that a name is new, not which one it is.
- **The levels.** The last battles need more than level 65. The program has played the story's 53 battles from Route 6 on many times on the computer, with [Pokémon Showdown](https://github.com/smogon/pokemon-showdown)'s rules: with a good first Pokémon, level 78 before the semifinals is mostly enough. So `13.50` to `13.59` train the first of the party in the tall grass of Route 10, ten rounds with a heal and a save after each (about three hours in all, a guess). A round whose level is there already is skipped. Between Chairman Rose and Eternatus nobody heals the party, so that is the battle that is most likely to be lost. `16.01` goes to the Pokémon Center first when the first of the party is hurt. If it still loses: train on, save in the same place and press Start again.
- **The Flying Taxi, the nurse and the Rotom Bike** have steps of their own. Which stop of the taxi is which is learned too (`PokemonSwSh-AutoStory-Learned.json`).

The checkpoints are JSON files in [StoryData](../SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/AutoStory/StoryData), built into the program.
