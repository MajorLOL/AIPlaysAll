# Pokémon Red, Blue and Yellow Auto Story: the chapters

<!-- Made by gb_storygen write (SerialPrograms/Tools/GBStoryGen) from the stories in its Source/Spec_*.cpp. Do not edit by hand: change the story or the tool and run it again. -->

What the Auto Story does in each part of the story, from a new game to the Hall of Fame. It plays in the built-in mGBA emulator, with your own game file.

Each part is a **segment**: 10 to 40 minutes of play. The program reads the memory of the game, so it knows by itself what is done and what comes next: it can go on from any save. At the end of each segment it saves the game. After a battle that was lost it trains the first Pokémon of the team at the place in the last column, and tries again. Steps marked with a starter or a version are only done with that one.

**Experimental, and not tried with a real game yet.** Every place, person and condition of the stories is checked against the public disassemblies of the games, and the program has played each story from a new game to the Hall of Fame, with every starter, on a model of the game that is written after those disassemblies. A real game can still do something that the model does not.

## Before you start

1. Your own English game, as a `.gb` or `.gbc` file. AIPlaysAll does not include or download one.
2. Under **Games**, open the game, choose *Auto Story* and press **Everything on one page**. Under *Video Input*, pick *Built-in mGBA (experimental)* and choose that file. As the controller: *TCP: mGBA Link* with its default address. ([More about it](../mGBA/README.md).)
3. Press Start. Without a save it begins a new game; with one it goes on from there. *Start a new game* replaces the save on the cartridge: keep a copy of the `.sav` file next to your game if it matters to you.

## The chapters

- [Pokémon Red and Blue](#red_blue)
- [Pokémon Yellow](#yellow)

<a id="red_blue"></a>

## Pokémon Red and Blue

The starter fights nearly every battle and gets all the experience. Trainers give much more of it than wild Pokémon, so the story also goes to many who could be left alone: below deck of the S.S. Anne, on Route 11, in Silph Co., on the coast road to Fuchsia City. The others are there for the moves that open the way: Pidgey (caught on Route 2) for FLY, Lapras (a gift in Silph Co.) for SURF and STRENGTH. Bulbasaur and Charmander learn CUT themselves; Squirtle's helper is an Oddish (Red) or a Bellsprout (Blue) of Route 24.

TM08 (Body Slam) of the S.S. Anne is for all three, and TM26 (Earthquake) of Silph Co. for Charmander and Squirtle. Squirtle also gets Bubblebeam from Misty, Ice Beam on the roof of the Celadon Mart, and Surf; Charmander gets Dig, and Fire Blast from Blaine. Bulbasaur has Razor Leaf, which always hits where it hurts, and needs a few more levels from Koga on: Poison, Fire and Psychic Pokémon are strong against it.

Two things are in another order than usual: Misty comes after the S.S. Anne, when the levels of Bill's road and the ship make her easy also for Charmander, and Silph Co. comes before Fuchsia City, for Earthquake and Lapras.

- [Chapter 0: Pallet Town](#red_blue-chapter-0) (3 segments, from `C0_01_STARTER`)
- [Chapter 1: The Boulder Badge](#red_blue-chapter-1) (3 segments, from `C1_01_PIDGEY`)
- [Chapter 2: Mt. Moon](#red_blue-chapter-2) (2 segments, from `C2_01_FOSSIL`)
- [Chapter 3: Bill and the S.S. Anne](#red_blue-chapter-3) (7 segments, from `C3_01_RIVAL`)
- [Chapter 4: The Cascade Badge and the Thunder Badge](#red_blue-chapter-4) (3 segments, from `C4_01_ROUTE_11`)
- [Chapter 5: The Rock Tunnel](#red_blue-chapter-5) (2 segments, from `C5_01_ROCK_TUNNEL`)
- [Chapter 6: Celadon City](#red_blue-chapter-6) (6 segments, from `C6_01_DRINKS`)
- [Chapter 7: The ghosts of Lavender Town](#red_blue-chapter-7) (3 segments, from `C7_01_TOWER`)
- [Chapter 8: Silph Co.](#red_blue-chapter-8) (5 segments, from `C8_01_CARD_KEY`)
- [Chapter 9: Fuchsia City](#red_blue-chapter-9) (5 segments, from `C9_01_SNORLAX`)
- [Chapter 10: Cinnabar Island](#red_blue-chapter-10) (3 segments, from `C10_01_CINNABAR`)
- [Chapter 11: The last two badges](#red_blue-chapter-11) (2 segments, from `C11_01_SABRINA`)
- [Chapter 12: The Pokémon League](#red_blue-chapter-12) (4 segments, from `C12_01_RIVAL`)

<a id="red_blue-chapter-0"></a>

### Chapter 0: Pallet Town

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C0_01_STARTER`: Professor Oak and the first Pokémon | Professor Oak stops everybody who leaves the town without a Pokémon. The rival takes the one that is strong against the player's; losing his first battle costs nothing.<br>To the edge of the town: Professor Oak comes; Choose Bulbasaur *(Bulbasaur)*; Choose Charmander *(Charmander)*; Choose Squirtle *(Squirtle)*; The rival wants to battle | Route 1 |
| `C0_02_PARCEL`: A parcel for Professor Oak | The way north is closed until Professor Oak has the parcel that waits for him in Viridian City.<br>Take the parcel at the Viridian Mart | Route 1 |
| `C0_03_POKEDEX`: The Pokédex | Bring the parcel to Professor Oak: the Pokédex | Route 1 |

<a id="red_blue-chapter-1"></a>

### Chapter 1: The Boulder Badge

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C1_01_PIDGEY`: Poké Balls, and a Pidgey that will FLY | Pidgey does not fight. Later in the story it carries the player from town to town.<br>Buy Poké Ball, up to 6; Catch Pidgey on Route 2 | Route 1 |
| `C1_02_FOREST`: Viridian Forest | The three Bug Catchers of the forest are the first good experience.<br>The first Bug Catcher (if it can); The second Bug Catcher (if it can); The third Bug Catcher (if it can); On to Pewter City | Viridian Forest |
| `C1_03_BROCK`: Defeat Brock (Boulder Badge) | Bulbasaur waits for Vine Whip (level 13), and Squirtle has Bubble: both win quickly. Charmander has nothing that is strong against Rock: it waits until it is a Charmeleon (level 16). Brock's Pokémon have only weak attacks.<br>Buy Potion, up to 4; Train to level 13 in Viridian Forest *(Bulbasaur)*; Train to level 16 in Viridian Forest *(Charmander)*; Train to level 11 in Viridian Forest *(Squirtle)*; The trainer in the gym (if it can); Brock (Geodude, Onix) | Viridian Forest |

<a id="red_blue-chapter-2"></a>

### Chapter 2: Mt. Moon

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C2_01_FOSSIL`: Through Route 3 and Mt. Moon to the fossils | The trainers of Route 3 are in the way, and give the first real experience. The last Pokémon Center is on Route 4, in front of the cave. Nobody gets out of Mt. Moon before the Super Nerd at the end is beaten and one of his two fossils is taken.<br>Buy Potion, up to 6; Over Route 3 to the Pokémon Center on Route 4; TM01 (Mega Punch) on the lowest floor *(Charmander and Squirtle)* (if it can); Teach Mega Punch *(Charmander and Squirtle)* (if it can); The Super Nerd with the fossils; Take the Helix Fossil | Route 3 |
| `C2_02_CERULEAN`: Out of Mt. Moon to Cerulean City | Over Route 4 to Cerulean City | Route 3 |

<a id="red_blue-chapter-3"></a>

### Chapter 3: Bill and the S.S. Anne

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C3_01_RIVAL`: The rival in Cerulean City | The rival has four Pokémon now, up to level 18. He stands where the way to the north begins.<br>Sell TM Bide; Buy Potion, up to 6; Train to level 21 on Route 4 *(Bulbasaur)*; Train to level 21 on Route 4 *(Charmander)*; Train to level 20 on Route 4 *(Squirtle)*; The rival in the north of Cerulean City | Route 4 |
| `C3_02_BRIDGE`: The bridge of Route 24 | Five trainers stand on the bridge, and a sixth man who gives a Nugget and turns out to be of Team Rocket. The Nugget is worth 5000.<br>Over the bridge, past its five trainers and the Rocket | Route 4 |
| `C3_03_BILL`: Bill and the S.S. Ticket | Route 25 has many trainers: good experience. Bill has turned himself into a Pokémon by accident, and thanks for the help with his ticket.<br>Buy Poké Ball, up to 8 *(Squirtle)*; Catch Oddish or Bellsprout on Route 24: it will CUT *(Squirtle)*; A Hiker on Route 25 (if it can); A Lass on Route 25 (if it can); A Lass in front of Bill's house (if it can); Promise Bill to help him; Start the machine at his PC; Bill gives the S.S. Ticket | Route 25 |
| `C3_04_VERMILION`: The thief of Cerulean City, and south to Vermilion City | The guard has left the robbed house: the way south goes through it and out of its back door, past the thief. Saffron City is closed for now; the Underground Path leads around it.<br>Team Rocket's thief: he gives TM28 (Dig) back; Teach Dig *(Charmander and Squirtle)* (if it can); Through the Underground Path to Vermilion City | Route 5 |
| `C3_05_BODY_SLAM`: Rich passengers, and TM08 (Body Slam) on the S.S. Anne | The gentlemen on board pay well, and TM08 (Body Slam) in a cabin of the first deck is a move for the whole journey.<br>Sell the Nugget; Buy Super Potion, up to 5; A Gentleman in a cabin (if it can); TM08 (Body Slam) in a cabin; Teach Body Slam (if it can); A Gentleman on the second deck (if it can); A Fisherman on the second deck (if it can); A Gentleman on the second deck | Route 6 |
| `C3_06_CREW`: The sailors below deck | Nobody has to be fought down there. But their Water Pokémon give much more experience than the wild ones of the roads around.<br>A Sailor below deck (if it can); A Fisherman below deck (if it can); A Sailor below deck | Route 6 |
| `C3_07_SS_ANNE`: The rival and HM01 (Cut) on the S.S. Anne | The rival waits in front of the captain's cabin. The ship leaves for ever when the player goes ashore with HM01.<br>Past the rival to the captain: HM01 (Cut); Teach Cut | Route 6 |

<a id="red_blue-chapter-4"></a>

### Chapter 4: The Cascade Badge and the Thunder Badge

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C4_01_ROUTE_11`: The trainers of Route 11 | East of Vermilion City nine trainers stand in the grass: the shortest way to the levels that two gyms ask for.<br>A Youngster on Route 11 (if it can); A Gambler on Route 11 (if it can); An Engineer on Route 11 | Diglett's Cave |
| `C4_02_MISTY`: Defeat Misty (Cascade Badge) | Back north to Cerulean City. With her badge CUT works outside of battles. Starmie (level 21) is fast and hits hard: a high level is the best answer.<br>Train to level 28 in Diglett's Cave *(Bulbasaur)*; Train to level 31 in Diglett's Cave *(Charmander)*; Train to level 29 in Diglett's Cave *(Squirtle)*; Buy Potion, up to 5; Misty (Staryu, Starmie) | Route 24 |
| `C4_03_SURGE`: Defeat Lt. Surge (Thunder Badge) | The tree in front of the gym is cut. Two of the trash cans hide the switches of the door; which ones is read from the game.<br>Teach Bubblebeam *(Squirtle)* (if it can); Train to level 30 in Diglett's Cave *(Bulbasaur)*; Train to level 32 in Diglett's Cave *(Charmander)*; Train to level 32 in Diglett's Cave *(Squirtle)*; Buy Super Potion, up to 5; The two switches in the trash cans; Lt. Surge | Diglett's Cave |

<a id="red_blue-chapter-5"></a>

### Chapter 5: The Rock Tunnel

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C5_01_ROCK_TUNNEL`: Route 9 and the Rock Tunnel to Lavender Town | The tunnel is dark on the screen, but the way is known without FLASH. The Pokémon Center on Route 10 is the last one before it.<br>Over Route 9 to the Pokémon Center in front of the Rock Tunnel; Through the Rock Tunnel to Lavender Town | Route 10 |
| `C5_02_CELADON`: Route 8 to Celadon City | A Lass on Route 8 (if it can); A Super Nerd on Route 8 (if it can); A Gambler on Route 8 (if it can); Over Route 8 and through the Underground Path to Celadon City | Route 8 |

<a id="red_blue-chapter-6"></a>

### Chapter 6: Celadon City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C6_01_DRINKS`: Drinks for the guards of Saffron City | The machines on the roof of the Celadon Mart sell Fresh Water: the best medicine for its price. One bottle opens all gates of Saffron City, and a look inside is enough to FLY there later.<br>A bottle of Fresh Water for the girl on the roof *(Squirtle)*; Give her the drink: TM13 (Ice Beam) *(Squirtle)*; Teach Ice Beam *(Squirtle)* (if it can); Fresh Water from the machine on the roof (8 bottles); Give a guard a drink, and into Saffron City | Route 7 |
| `C6_02_FLY`: HM02 (Fly) | Behind a small tree on Route 16, west of Celadon City, stands a house where a girl gives HM02 away.<br>The girl in the house on Route 16: HM02 (Fly); Teach Fly | Route 7 |
| `C6_03_GAME_CORNER`: The secret of the Game Corner | A Rocket guards a poster in the Game Corner; the switch behind it opens the stairs to the hideout.<br>The Rocket in front of the poster; The switch behind the poster | Route 7 |
| `C6_04_LIFT_KEY`: The Lift Key in the Rocket Hideout | Arrow tiles on the way down carry the player along. The Rocket at the end of the stairs drops the Lift Key when he is talked to again after his battle.<br>The Rocket with the key, four floors down; Talk to him again: he drops the Lift Key; Pick the Lift Key up | Route 7 |
| `C6_05_SILPH_SCOPE`: Giovanni in the Rocket Hideout: the Silph Scope | With the key the lift stops at the door of the boss. After Giovanni's defeat the Silph Scope lies on the floor: it shows what the ghosts of Lavender Town are.<br>With the lift to the boss; The first guard at the door; Down to B4F with the lift; The second guard: the door opens; Giovanni; Pick the Silph Scope up | Route 7 |
| `C6_06_ERIKA`: Defeat Erika (Rainbow Badge) | Two small trees, one in the south of the city and one in the gym, are cut on the way.<br>Out of the hideout with the lift; Train to level 36 on Route 7 *(Bulbasaur)*; Train to level 34 on Route 7 *(Charmander)*; Train to level 35 on Route 7 *(Squirtle)*; Erika | Route 7 |

<a id="red_blue-chapter-7"></a>

### Chapter 7: The ghosts of Lavender Town

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C7_01_TOWER`: The rival in the Pokémon Tower | FLY to Lavender Town; Buy Super Potion, up to 6; Sell TM Mega Drain; Sell TM Dig; Sell TM Bubblebeam; Sell TM Thunderbolt; The rival on the second floor | Route 8 |
| `C7_02_MAROWAK`: The ghost on the stairs | Normal moves do nothing to Gastly and Haunter: the other moves have to do it. A Rare Candy lies in the only passage to the stairs of the sixth floor. The Silph Scope shows that the ghost there is a Marowak: it is beaten, it cannot be caught.<br>The Rare Candy in the passage of the sixth floor; A level for the first of the team (if it can); The ghost of Marowak | Route 8 |
| `C7_03_POKE_FLUTE`: Free Mr. Fuji: the Poké Flute | Mr. Fuji takes the player home from the top floor. His flute wakes the two Snorlax that close the roads to Fuchsia City.<br>The first Rocket on the top floor; The second Rocket; The third Rocket; Free Mr. Fuji; Mr. Fuji gives the Poké Flute | Route 8 |

<a id="red_blue-chapter-8"></a>

### Chapter 8: Silph Co.

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C8_01_CARD_KEY`: The Card Key of Silph Co. | The Rocket at the entrance has fallen asleep since Mr. Fuji is free. The Card Key on the fifth floor opens all doors of the building.<br>Train to level 38 on Route 8 *(Bulbasaur)*; Train to level 40 on Route 8 *(Charmander)*; Train to level 38 on Route 8 *(Squirtle)*; FLY to Saffron City; Buy Hyper Potion, up to 4; The Card Key on the fifth floor | Route 8 |
| `C8_02_ROCKETS`: The guards of Silph Co. | Team Rocket and its scientists are on all floors. The rival is much stronger than on his last visit: their experience is needed.<br>A Scientist on the second floor (if it can); A Rocket on the second floor (if it can); A Scientist on the third floor (if it can); A Rocket on the third floor (if it can); A Scientist on the fifth floor (if it can); A Juggler on the fifth floor (if it can); A Rocket on the sixth floor (if it can); A Scientist on the sixth floor (if it can); A Rocket on the eighth floor (if it can); A Rocket on the ninth floor (if it can); A Scientist on the ninth floor | Route 8 |
| `C8_03_SILPH_RIVAL`: The rival on the seventh floor | TM26 (Earthquake) on the tenth floor is the best move that a machine teaches. The rival stands at the end of the teleporter of the third floor.<br>TM26 (Earthquake) on the tenth floor *(Charmander and Squirtle)*; Teach Earthquake *(Charmander and Squirtle)* (if it can); Train to level 44 on Route 8 *(Bulbasaur)*; Train to level 42 on Route 8 *(Charmander)*; Train to level 42 on Route 8 *(Squirtle)*; The rival on the seventh floor | Route 8 |
| `C8_04_LAPRAS`: A Lapras as a present | The man in the corner behind the rival gives a Lapras (level 15) away: it carries the player over the sea and pushes the boulders.<br>The man behind the rival: Lapras | Route 8 |
| `C8_05_PRESIDENT`: Giovanni on the top floor of Silph Co. | The teleporter behind the rival leads to the eleventh floor. After Giovanni's defeat Team Rocket leaves the city, and Sabrina's gym is open.<br>Giovanni | Route 8 |

<a id="red_blue-chapter-9"></a>

### Chapter 9: Fuchsia City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C9_01_SNORLAX`: The Snorlax of Route 12 | The flute wakes the Snorlax (level 30) on the bridges south of Lavender Town.<br>FLY to Lavender Town; Wake the Snorlax with the Poké Flute, and beat it | Route 8 |
| `C9_02_ROUTE_13`: Down the coast to Route 13 | Between the fences of Route 13 stand ten trainers.<br>A Jr. Trainer on Route 13 (if it can); A Bird Keeper on Route 13 (if it can); A Biker on Route 13 (if it can); A Bird Keeper on Route 13 | Route 8 |
| `C9_03_FUCHSIA`: Route 14 and 15 to Fuchsia City | Bikers and Bird Keepers: with them the team is ready for the gym of Fuchsia City.<br>A Bird Keeper on Route 14 (if it can); A Biker on Route 14 (if it can); A Biker on Route 15 (if it can); A Jr. Trainer on Route 15 (if it can); A Bird Keeper on Route 15 (if it can); A Jr. Trainer on Route 15; Into Fuchsia City | Route 8 |
| `C9_04_SAFARI_ZONE`: HM03 (Surf) and HM04 (Strength) in the Safari Zone | 500 steps for 500: the straight way through the east, the north and the west of the zone takes about 350 of them. The Warden's teeth lie on it, and the secret house at its end gives HM03. The Warden gives HM04 for his teeth.<br>The Gold Teeth in the west of the Safari Zone; The secret house: HM03 (Surf); Teach Surf; Bring the Warden his teeth: HM04 (Strength); Teach Strength | Route 15 |
| `C9_05_KOGA`: Defeat Koga (Soul Badge) | Invisible walls stand between the player and Koga. His badge is the one that SURF needs outside of battles.<br>Buy Super Potion, up to 10; Train to level 50 on Route 15 *(Bulbasaur)*; Train to level 47 on Route 15 *(Charmander)*; Train to level 46 on Route 15 *(Squirtle)*; A Juggler in the gym (if it can); A Tamer in the gym (if it can); Koga | Route 15 |

<a id="red_blue-chapter-10"></a>

### Chapter 10: Cinnabar Island

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C10_01_CINNABAR`: Over the sea to Cinnabar Island | From Pallet Town straight south over the water of Route 21. The Seafoam Islands and their boulders are not needed.<br>FLY to Pallet Town; SURF over Route 21 to Cinnabar Island | Route 1 |
| `C10_02_SECRET_KEY`: The Secret Key in the Pokémon Mansion | Switches in statues open some doors and shut others. On the third floor one of them opens the way to a hole: down there, in the part of the first floor that has no other door, are the stairs to the basement with two more switches and the key of the gym.<br>Buy Hyper Potion, up to 6; The switch on the third floor; Through the hole to the first floor; The first switch in the basement; The second switch in the basement; The Secret Key | Pokémon Mansion 1F |
| `C10_03_BLAINE`: Defeat Blaine (Volcano Badge) | The two switches in the basement once more, and the back door of the mansion is open. The Secret Key opens the gym. A quiz machine stands at each of its six doors; with the right answers nobody has to be fought.<br>The second switch again; The first switch again: the way out is open; Sell TM Toxic; Train to level 55 in Pokémon Mansion 1F *(Bulbasaur)*; Train to level 50 in Pokémon Mansion 1F *(Charmander)*; Train to level 49 in Pokémon Mansion 1F *(Squirtle)*; Quiz machine 1: yes; Quiz machine 2: no; Quiz machine 3: no; Quiz machine 4: no; Quiz machine 5: yes; Quiz machine 6: no; Blaine | Pokémon Mansion 1F |

<a id="red_blue-chapter-11"></a>

### Chapter 11: The last two badges

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C11_01_SABRINA`: Defeat Sabrina (Marsh Badge) | Teleporters lead from room to room of her gym. Alakazam is fast and frail: it is beaten in one or two hits, or it wins.<br>Teach Fire Blast *(Charmander)* (if it can); Train to level 57 in Pokémon Mansion 1F *(Bulbasaur)*; Train to level 53 in Pokémon Mansion 1F *(Charmander)*; Train to level 52 in Pokémon Mansion 1F *(Squirtle)*; FLY to Saffron City; Buy Hyper Potion, up to 6; A Psychic in the gym (if it can); A Channeler in the gym (if it can); Sabrina | Pokémon Mansion 1F |
| `C11_02_GIOVANNI`: Defeat Giovanni (Earth Badge) | With seven badges the gym of Viridian City is open. Arrow tiles carry the player through it to the leader nobody expected.<br>FLY to Cinnabar Island; Train to level 58 in Pokémon Mansion 1F *(Bulbasaur)*; Train to level 54 in Pokémon Mansion 1F *(Charmander)*; Train to level 53 in Pokémon Mansion 1F *(Squirtle)*; FLY to Viridian City; Sell TM Toxic; Sell TM Bide; Sell TM Fire Blast; Sell TM Psywave; A Tamer in the gym (if it can); A Cooltrainer in the gym (if it can); A Black Belt in the gym (if it can); Giovanni, for the last time | Pokémon Mansion 1F |

<a id="red_blue-chapter-12"></a>

### Chapter 12: The Pokémon League

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C12_01_RIVAL`: The rival on Route 22 | The Pokémon Mansion has the best wild Pokémon to train with, and a Pokémon Center near its door. The rival waits where he was at the beginning of the journey.<br>FLY to Cinnabar Island; Train to level 60 in Pokémon Mansion 1F *(Bulbasaur)*; Train to level 58 in Pokémon Mansion 1F *(Charmander)*; Train to level 57 in Pokémon Mansion 1F *(Squirtle)*; FLY to Viridian City; The rival in front of the League's gate | Pokémon Mansion 1F |
| `C12_02_ROUTE_23`: The guards of Route 23 | Seven guards look at the badges, one after the other, and a part of the road is water.<br>FLY to Cinnabar Island; Train to level 62 in Pokémon Mansion 1F *(Bulbasaur)*; Train to level 60 in Pokémon Mansion 1F *(Charmander)*; Train to level 59 in Pokémon Mansion 1F *(Squirtle)*; Buy Hyper Potion, up to 12; FLY to Viridian City; Over Route 23 to the door of Victory Road | Pokémon Mansion 1F |
| `C12_03_VICTORY_ROAD`: Victory Road | Boulders have to be pushed on four switches; one of them falls through a hole of the third floor to where it is needed. The switches go back when the player leaves the cave.<br>First floor: a boulder on the switch; A Cooltrainer on the first floor (if it can); Second floor: a boulder on the first switch; A Pokemaniac on the second floor (if it can); Third floor: a boulder on the switch; A Cooltrainer on the third floor (if it can); Third floor: a boulder through the hole; Jump after it; Second floor: the same boulder on the second switch; Out of Victory Road to the Indigo Plateau | Pokémon Mansion 1F |
| `C12_04_ELITE_FOUR`: The Elite Four and the Champion | Five battles without a Pokémon Center in between; the program heals with items. Who loses one of them begins with Lorelei again, after some more training at the end of Victory Road.<br>Train to level 67 in Victory Road 3F *(Bulbasaur)*; Train to level 65 in Victory Road 3F *(Charmander)*; Train to level 63 in Victory Road 3F *(Squirtle)*; Sell TM Psywave; Sell TM Fissure; Sell TM Fire Blast; Sell Nugget; Buy Full Restore, up to 15; Lorelei (Ice); Bruno (Fighting); Agatha (Ghost); Lance (Dragon); The rival is the Champion: beat him, and into the Hall of Fame | Victory Road 3F |

<a id="yellow"></a>

## Pokémon Yellow

Pikachu fights until Viridian City. It can do nothing to Brock's Pokémon, so a male Nidoran of Route 22 takes over before the Viridian Forest and does the fights until the end: Double Kick for Brock, a Nidorino at level 16, and with the Moon Stone of Mt. Moon a Nidoking before Cerulean City. Pikachu stays in the team and walks behind the player.

Nidoking learns Body Slam, Bubblebeam, Thunderbolt, Ice Beam, Earthquake and SURF: something strong against everybody. Its weak side are Psychic Pokémon, so it is a good deal stronger than Sabrina's before it goes to her.

Trainers give much more experience than wild Pokémon, so the story also goes to many who could be left alone: below deck of the S.S. Anne, on Route 11, in Silph Co., on the coast road to Fuchsia City. The others of the team are there for the way: Pidgey for FLY, and the Charmander that somebody on Route 24 gives away for CUT and STRENGTH.

Two things are in another order than usual: Misty comes after the S.S. Anne, and Silph Co. comes before Fuchsia City, for Earthquake.

- [Chapter 0: Pallet Town](#yellow-chapter-0) (3 segments, from `C0_01_STARTER`)
- [Chapter 1: The Boulder Badge](#yellow-chapter-1) (3 segments, from `C1_01_NIDORAN`)
- [Chapter 2: Mt. Moon](#yellow-chapter-2) (3 segments, from `C2_01_NIDOKING`)
- [Chapter 3: Bill and the S.S. Anne](#yellow-chapter-3) (7 segments, from `C3_01_RIVAL`)
- [Chapter 4: The Cascade Badge and the Thunder Badge](#yellow-chapter-4) (3 segments, from `C4_01_ROUTE_11`)
- [Chapter 5: The Rock Tunnel](#yellow-chapter-5) (2 segments, from `C5_01_ROCK_TUNNEL`)
- [Chapter 6: Celadon City](#yellow-chapter-6) (6 segments, from `C6_01_DRINKS`)
- [Chapter 7: The ghosts of Lavender Town](#yellow-chapter-7) (3 segments, from `C7_01_TOWER`)
- [Chapter 8: Silph Co.](#yellow-chapter-8) (4 segments, from `C8_01_CARD_KEY`)
- [Chapter 9: Fuchsia City](#yellow-chapter-9) (5 segments, from `C9_01_SNORLAX`)
- [Chapter 10: Cinnabar Island](#yellow-chapter-10) (3 segments, from `C10_01_CINNABAR`)
- [Chapter 11: The last two badges](#yellow-chapter-11) (2 segments, from `C11_01_SABRINA`)
- [Chapter 12: The Pokémon League](#yellow-chapter-12) (4 segments, from `C12_01_RIVAL`)

<a id="yellow-chapter-0"></a>

### Chapter 0: Pallet Town

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C0_01_STARTER`: Professor Oak and Pikachu | Professor Oak stops everybody who leaves the town without a Pokémon. The rival snatches the ball on the table, and Pikachu is what is left; losing the first battle costs nothing.<br>To the edge of the town: Professor Oak comes; Go to the ball on the table: Pikachu; The rival wants to battle | Route 1 |
| `C0_02_PARCEL`: A parcel for Professor Oak | The way north is closed until Professor Oak has the parcel that waits for him in Viridian City.<br>Take the parcel at the Viridian Mart | Route 1 |
| `C0_03_POKEDEX`: The Pokédex | Bring the parcel to Professor Oak: the Pokédex | Route 1 |

<a id="yellow-chapter-1"></a>

### Chapter 1: The Boulder Badge

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C1_01_NIDORAN`: A Nidoran that will fight, and a Pidgey that will FLY | Only the male Nidoran becomes a Nidoking. Pidgey does not fight; later in the story it carries the player from town to town.<br>Buy Poké Ball, up to 8; Catch a male Nidoran on Route 22; Catch Pidgey on Route 1 | Route 1 |
| `C1_02_FOREST`: Viridian Forest | From here on Nidoran does the fights. With Horn Attack (level 8) the Bug Catchers of the forest are good experience.<br>Nidoran goes to the front of the team; Train to level 8 on Route 22; The Lass in the west of the forest (if it can); The first Bug Catcher (if it can); The second Bug Catcher (if it can); The Bug Catcher in the middle of the forest (if it can); The last Bug Catcher (if it can); On to Pewter City | Viridian Forest |
| `C1_03_BROCK`: Defeat Brock (Boulder Badge) | Nidoran learns Double Kick at level 12: it is strong against Rock and hits twice. Pikachu's electricity does nothing to Geodude and Onix.<br>Buy Potion, up to 4; Train to level 13 in Viridian Forest; The trainer in the gym (if it can); Brock (Geodude, Onix) | Viridian Forest |

<a id="yellow-chapter-2"></a>

### Chapter 2: Mt. Moon

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C2_01_NIDOKING`: Route 3, and a Moon Stone for Nidorino | Nidoran becomes a Nidorino at level 16. The Moon Stone in the north-west of the first floor of Mt. Moon makes a Nidoking of it: the strongest Pokémon that this part of the game has, and the fighter of the team until the end.<br>Buy Potion, up to 6; Over Route 3 to the Pokémon Center on Route 4; Train to level 16 on Route 3; The Moon Stone on the first floor of Mt. Moon; Nidorino becomes a Nidoking | Route 3 |
| `C2_02_FOSSIL`: Through Mt. Moon to the fossils | The cave has a lowest floor with two parts: TM01 lies in the one, the fossils and the way out are in the other. Nobody gets out before the Super Nerd is beaten and one of his two fossils is taken.<br>Over Route 3 to the Pokémon Center on Route 4; TM01 (Mega Punch) on the lowest floor (if it can); Teach Mega Punch (if it can); The Super Nerd with the fossils; Take the Helix Fossil | Route 3 |
| `C2_03_CERULEAN`: Out of Mt. Moon to Cerulean City | Jessie and James at the way out; Over Route 4 to Cerulean City | Route 3 |

<a id="yellow-chapter-3"></a>

### Chapter 3: Bill and the S.S. Anne

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C3_01_RIVAL`: The rival in Cerulean City | The rival has four Pokémon now, up to level 18. He stands where the way to the north begins.<br>Sell TM Bide; Buy Potion, up to 6; Train to level 20 on Route 4; The rival in the north of Cerulean City | Route 4 |
| `C3_02_BRIDGE`: The bridge of Route 24, and a Charmander | Five trainers stand on the bridge, and a sixth man who gives a Nugget and turns out to be of Team Rocket. The Nugget is worth 5000. The young man in the west of the road gives his Charmander away: it will CUT trees and push boulders.<br>Over the bridge, past its five trainers and the Rocket; The young man who gives his Charmander away | Route 4 |
| `C3_03_BILL`: Bill and the S.S. Ticket | Route 25 has many trainers: good experience. Bill has turned himself into a Pokémon by accident, and thanks for the help with his ticket.<br>A Hiker on Route 25 (if it can); A Lass on Route 25 (if it can); A Lass in front of Bill's house (if it can); Promise Bill to help him; Start the machine at his PC; Bill gives the S.S. Ticket | Route 25 |
| `C3_04_VERMILION`: The thief of Cerulean City, and south to Vermilion City | The guard has left the robbed house: the way south goes through it and out of its back door, past the thief. Saffron City is closed for now; the Underground Path leads around it.<br>Team Rocket's thief: he gives TM28 (Dig) back; Through the Underground Path to Vermilion City | Route 5 |
| `C3_05_BODY_SLAM`: Rich passengers, and TM08 (Body Slam) on the S.S. Anne | The gentlemen on board pay well, and TM08 (Body Slam) in a cabin of the first deck is a move for the whole journey.<br>Sell the Nugget; Buy Super Potion, up to 5; A Gentleman in a cabin (if it can); TM08 (Body Slam) in a cabin; Teach Body Slam (if it can); A Gentleman on the second deck (if it can); A Fisherman on the second deck (if it can); A Gentleman on the second deck | Route 6 |
| `C3_06_CREW`: The sailors below deck | Nobody has to be fought down there. But their Water Pokémon give much more experience than the wild ones of the roads around.<br>A Sailor below deck (if it can); A Fisherman below deck (if it can); A Sailor below deck | Route 6 |
| `C3_07_SS_ANNE`: The rival and HM01 (Cut) on the S.S. Anne | The rival waits in front of the captain's cabin. The ship leaves for ever when the player goes ashore with HM01.<br>Past the rival to the captain: HM01 (Cut); Teach Cut | Route 6 |

<a id="yellow-chapter-4"></a>

### Chapter 4: The Cascade Badge and the Thunder Badge

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C4_01_ROUTE_11`: The trainers of Route 11 | East of Vermilion City nine trainers stand in the grass: the shortest way to the levels that two gyms ask for.<br>A Youngster on Route 11 (if it can); A Gambler on Route 11 (if it can); An Engineer on Route 11 | Diglett's Cave |
| `C4_02_MISTY`: Defeat Misty (Cascade Badge) | Back north to Cerulean City. With her badge CUT works outside of battles. Starmie (level 21) is fast and hits hard: a high level is the best answer.<br>Train to level 31 in Diglett's Cave; Buy Potion, up to 5; Misty (Staryu, Starmie) | Route 24 |
| `C4_03_SURGE`: Defeat Lt. Surge (Thunder Badge) | The tree in front of the gym is cut. Two of the trash cans hide the switches of the door; which ones is read from the game.<br>Teach Bubblebeam (if it can); Buy Super Potion, up to 5; The two switches in the trash cans; Lt. Surge | Diglett's Cave |

<a id="yellow-chapter-5"></a>

### Chapter 5: The Rock Tunnel

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C5_01_ROCK_TUNNEL`: Route 9 and the Rock Tunnel to Lavender Town | The tunnel is dark on the screen, but the way is known without FLASH. The Pokémon Center on Route 10 is the last one before it.<br>Teach Thunderbolt (if it can); Over Route 9 to the Pokémon Center in front of the Rock Tunnel; Through the Rock Tunnel to Lavender Town | Route 10 |
| `C5_02_CELADON`: Route 8 to Celadon City | A Lass on Route 8 (if it can); A Super Nerd on Route 8 (if it can); A Gambler on Route 8 (if it can); Over Route 8 and through the Underground Path to Celadon City | Route 8 |

<a id="yellow-chapter-6"></a>

### Chapter 6: Celadon City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C6_01_DRINKS`: Drinks for the guards of Saffron City | The machines on the roof of the Celadon Mart sell Fresh Water: the best medicine for its price. One bottle opens all gates of Saffron City, and a look inside is enough to FLY there later.<br>A bottle of Fresh Water for the girl on the roof; Give her the drink: TM13 (Ice Beam); Teach Ice Beam (if it can); Fresh Water from the machine on the roof (8 bottles); Give a guard a drink, and into Saffron City | Route 7 |
| `C6_02_FLY`: HM02 (Fly) | Behind a small tree on Route 16, west of Celadon City, stands a house where a girl gives HM02 away.<br>The girl in the house on Route 16: HM02 (Fly); Teach Fly | Route 7 |
| `C6_03_GAME_CORNER`: The secret of the Game Corner | A Rocket guards a poster in the Game Corner; the switch behind it opens the stairs to the hideout.<br>The Rocket in front of the poster; The switch behind the poster | Route 7 |
| `C6_04_LIFT_KEY`: The Lift Key in the Rocket Hideout | Arrow tiles on the way down carry the player along. The Rocket at the end of the stairs drops the Lift Key when he is talked to again after his battle.<br>The Rocket with the key, four floors down; Talk to him again: he drops the Lift Key; Pick the Lift Key up | Route 7 |
| `C6_05_SILPH_SCOPE`: Giovanni in the Rocket Hideout: the Silph Scope | With the key the lift stops at the door of the boss. After Giovanni's defeat the Silph Scope lies on the floor: it shows what the ghosts of Lavender Town are.<br>With the lift to the boss; Jessie and James; Down to B4F with the lift; Giovanni; Pick the Silph Scope up | Route 7 |
| `C6_06_ERIKA`: Defeat Erika (Rainbow Badge) | Two small trees, one in the south of the city and one in the gym, are cut on the way.<br>Out of the hideout with the lift; Train to level 34 on Route 7; Erika | Route 7 |

<a id="yellow-chapter-7"></a>

### Chapter 7: The ghosts of Lavender Town

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C7_01_TOWER`: The rival in the Pokémon Tower | FLY to Lavender Town; Buy Super Potion, up to 6; Sell TM Mega Drain; Sell TM Dig; Sell TM Bubblebeam; Sell TM Thunderbolt; The rival on the second floor | Route 8 |
| `C7_02_MAROWAK`: The ghost on the stairs | Normal moves do nothing to Gastly and Haunter: the other moves have to do it. A Rare Candy lies in the only passage to the stairs of the sixth floor. The Silph Scope shows that the ghost there is a Marowak: it is beaten, it cannot be caught.<br>The Rare Candy in the passage of the sixth floor; A level for the first of the team (if it can); The ghost of Marowak | Route 8 |
| `C7_03_POKE_FLUTE`: Free Mr. Fuji: the Poké Flute | Mr. Fuji takes the player home from the top floor. His flute wakes the two Snorlax that close the roads to Fuchsia City.<br>Jessie and James on the top floor; Free Mr. Fuji; Mr. Fuji gives the Poké Flute | Route 8 |

<a id="yellow-chapter-8"></a>

### Chapter 8: Silph Co.

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C8_01_CARD_KEY`: The Card Key of Silph Co. | The Rocket at the entrance has fallen asleep since Mr. Fuji is free. The Card Key on the fifth floor opens all doors of the building.<br>Train to level 38 on Route 8; FLY to Saffron City; Buy Hyper Potion, up to 4; The Card Key on the fifth floor | Route 8 |
| `C8_02_ROCKETS`: The guards of Silph Co. | Team Rocket and its scientists are on all floors. The rival is much stronger than on his last visit: their experience is needed.<br>A Scientist on the second floor (if it can); A Rocket on the second floor (if it can); A Scientist on the third floor (if it can); A Rocket on the third floor (if it can); A Scientist on the fifth floor (if it can); A Juggler on the fifth floor (if it can); A Rocket on the sixth floor (if it can); A Scientist on the sixth floor (if it can); A Rocket on the eighth floor (if it can); A Rocket on the ninth floor (if it can); A Scientist on the ninth floor | Route 8 |
| `C8_03_SILPH_RIVAL`: The rival on the seventh floor | TM26 (Earthquake) on the tenth floor is the best move that a machine teaches. The rival stands at the end of the teleporter of the third floor.<br>TM26 (Earthquake) on the tenth floor; Teach Earthquake (if it can); Train to level 43 on Route 8; The rival on the seventh floor | Route 8 |
| `C8_04_PRESIDENT`: Giovanni on the top floor of Silph Co. | The teleporter behind the rival leads to the eleventh floor. After Giovanni's defeat Team Rocket leaves the city, and Sabrina's gym is open.<br>Jessie and James at the teleporter; Giovanni | Route 8 |

<a id="yellow-chapter-9"></a>

### Chapter 9: Fuchsia City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C9_01_SNORLAX`: The Snorlax of Route 12 | The flute wakes the Snorlax (level 30) on the bridges south of Lavender Town.<br>FLY to Lavender Town; Wake the Snorlax with the Poké Flute, and beat it | Route 8 |
| `C9_02_ROUTE_13`: Down the coast to Route 13 | Between the fences of Route 13 stand ten trainers.<br>A Jr. Trainer on Route 13 (if it can); A Bird Keeper on Route 13 (if it can); A Biker on Route 13 (if it can); A Bird Keeper on Route 13 | Route 8 |
| `C9_03_FUCHSIA`: Route 14 and 15 to Fuchsia City | Bikers and Bird Keepers: with them the team is ready for the gym of Fuchsia City.<br>A Bird Keeper on Route 14 (if it can); A Biker on Route 14 (if it can); A Biker on Route 15 (if it can); A Jr. Trainer on Route 15 (if it can); A Bird Keeper on Route 15 (if it can); A Jr. Trainer on Route 15; Into Fuchsia City | Route 8 |
| `C9_04_SAFARI_ZONE`: HM03 (Surf) and HM04 (Strength) in the Safari Zone | 500 steps for 500: the straight way through the east, the north and the west of the zone takes about 350 of them. The Warden's teeth lie on it, and the secret house at its end gives HM03. The Warden gives HM04 for his teeth.<br>The Gold Teeth in the west of the Safari Zone; The secret house: HM03 (Surf); Teach Surf; Bring the Warden his teeth: HM04 (Strength); Teach Strength | Route 15 |
| `C9_05_KOGA`: Defeat Koga (Soul Badge) | Invisible walls stand between the player and Koga. His badge is the one that SURF needs outside of battles.<br>Buy Hyper Potion, up to 6; Train to level 50 on Route 15; A Juggler in the gym (if it can); A Tamer in the gym (if it can); Koga | Route 15 |

<a id="yellow-chapter-10"></a>

### Chapter 10: Cinnabar Island

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C10_01_CINNABAR`: Over the sea to Cinnabar Island | From Pallet Town straight south over the water of Route 21. The Seafoam Islands and their boulders are not needed.<br>FLY to Pallet Town; SURF over Route 21 to Cinnabar Island | Route 1 |
| `C10_02_SECRET_KEY`: The Secret Key in the Pokémon Mansion | Switches in statues open some doors and shut others. On the third floor one of them opens the way to a hole: down there, in the part of the first floor that has no other door, are the stairs to the basement with two more switches and the key of the gym.<br>Buy Hyper Potion, up to 6; The switch on the third floor; Through the hole to the first floor; The first switch in the basement; The second switch in the basement; The Secret Key | Pokémon Mansion 1F |
| `C10_03_BLAINE`: Defeat Blaine (Volcano Badge) | The two switches in the basement once more, and the back door of the mansion is open. The Secret Key opens the gym. A quiz machine stands at each of its six doors; with the right answers nobody has to be fought.<br>The second switch again; The first switch again: the way out is open; Sell TM Toxic; Train to level 52 in Pokémon Mansion 1F; Quiz machine 1: yes; Quiz machine 2: no; Quiz machine 3: no; Quiz machine 4: no; Quiz machine 5: yes; Quiz machine 6: no; Blaine | Pokémon Mansion 1F |

<a id="yellow-chapter-11"></a>

### Chapter 11: The last two badges

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C11_01_SABRINA`: Defeat Sabrina (Marsh Badge) | Teleporters lead from room to room of her gym. Alakazam is fast and frail: it is beaten in one or two hits, or it wins.<br>Train to level 56 in Pokémon Mansion 1F; FLY to Saffron City; Buy Hyper Potion, up to 6; A Psychic in the gym (if it can); A Channeler in the gym (if it can); Sabrina | Pokémon Mansion 1F |
| `C11_02_GIOVANNI`: Defeat Giovanni (Earth Badge) | With seven badges the gym of Viridian City is open. Arrow tiles carry the player through it to the leader nobody expected.<br>FLY to Cinnabar Island; Train to level 57 in Pokémon Mansion 1F; FLY to Viridian City; Sell TM Toxic; Sell TM Bide; Sell TM Fire Blast; Sell TM Psywave; A Tamer in the gym (if it can); A Cooltrainer in the gym (if it can); A Black Belt in the gym (if it can); Giovanni, for the last time | Pokémon Mansion 1F |

<a id="yellow-chapter-12"></a>

### Chapter 12: The Pokémon League

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C12_01_RIVAL`: The rival on Route 22 | The Pokémon Mansion has the best wild Pokémon to train with, and a Pokémon Center near its door. The rival waits where he was at the beginning of the journey.<br>FLY to Cinnabar Island; Train to level 58 in Pokémon Mansion 1F; FLY to Viridian City; The rival in front of the League's gate | Pokémon Mansion 1F |
| `C12_02_ROUTE_23`: The guards of Route 23 | Seven guards look at the badges, one after the other, and a part of the road is water.<br>FLY to Cinnabar Island; Train to level 60 in Pokémon Mansion 1F; Buy Hyper Potion, up to 12; FLY to Viridian City; Over Route 23 to the door of Victory Road | Pokémon Mansion 1F |
| `C12_03_VICTORY_ROAD`: Victory Road | Boulders have to be pushed on four switches; one of them falls through a hole of the third floor to where it is needed. The switches go back when the player leaves the cave.<br>First floor: a boulder on the switch; A Cooltrainer on the first floor (if it can); Second floor: a boulder on the first switch; A Pokemaniac on the second floor (if it can); Third floor: a boulder on the switch; A Cooltrainer on the third floor (if it can); Third floor: a boulder through the hole; Jump after it; Second floor: the same boulder on the second switch; Out of Victory Road to the Indigo Plateau | Pokémon Mansion 1F |
| `C12_04_ELITE_FOUR`: The Elite Four and the Champion | Five battles without a Pokémon Center in between; the program heals with items. Who loses one of them begins with Lorelei again, after some more training at the end of Victory Road.<br>Train to level 65 in Victory Road 3F; Sell TM Psywave; Sell TM Fissure; Sell TM Fire Blast; Sell Nugget; Buy Full Restore, up to 15; Lorelei (Ice); Bruno (Fighting); Agatha (Ghost); Lance (Dragon); The rival is the Champion: beat him, and into the Hall of Fame | Victory Road 3F |
