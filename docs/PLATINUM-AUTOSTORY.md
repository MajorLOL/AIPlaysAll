# Platinum Auto Story: the chapters

<!-- Made by sinnoh_storygen chapter-guide (SerialPrograms/Tools/SinnohStoryGen). Do not edit by hand: change PlatinumGuide.cpp or the story there and run it again. -->

*Experimental.* What the Auto Story of Pokémon Platinum (the American version) does in each part of the story, from a new game to the Hall of Fame, and where the player is when that part starts. Use it to find where to go on after a stop.

The story was made and played in a model of the game on a computer, from the maps and scripts that [pret/pokeplatinum](https://github.com/pret/pokeplatinum) describes. What the model does not know stops it, so the way is complete on paper. Nobody has seen all of it in the real game yet.

Each part is a **checkpoint**. It starts from the save at the end of the one before it. Most of them end healed, in front of a Pokémon Center. There is a save before every hard battle; where no nurse is near, the program heals the party from the bag first.

## The party

- **The starter fights.** All three play the same story: they walk the same way, and only the rival's team, the partner in three battles, the levels to train to and some of the machines are not the same.
- **The Bidoof of Route 202** learns Rock Smash and Cut.
- **The Bibarel of Route 208** learns Surf, Strength, Rock Climb and Waterfall.
- Cynthia's Egg comes along. Nothing in the story needs it.

Nobody learns Fly: the story walks, and takes the Bicycle only where the game wants it.

The starter learns moves from these machines, unless the program finds that it has four better ones:

| Machine | From | For |
|---|---|---|
| TM27 Return | Professor Rowan | all three |
| TM88 Pluck | a house in Floaroma Town | Piplup |
| TM86 Grass Knot | Gardenia | all three |
| TM65 Shadow Claw | Fantina | Chimchar |
| TM40 Aerial Ace | the beach of Route 213 | Piplup |
| HM03 Surf | the ruins of Celestic Town | Piplup |
| TM91 Flash Cannon | Byron | Piplup |
| TM13 Ice Beam | Route 216, up a wall of rock | Piplup |
| TM80 Rock Slide | Mt. Coronet, up a wall of rock | Turtwig and Chimchar |

## The levels

Most of the experience comes from trainers. The story goes up to nearly everyone who stands close to the way, and that also pays for the medicine. Where it is not enough, the program trains in the grass or in a cave near a Pokémon Center until the starter has the level for what comes next. On paper that takes about 60 wild battles in the whole story for Turtwig, 25 for Chimchar and 80 for Piplup, most of them before Gardenia, Fantina and Spear Pillar. The other rows of the table are there to be safe.

The numbers come from simulated battles with medicine and X items from the shops. At these levels the starter wins at least nine times out of ten, but for three fights: Gardenia with Piplup, Candice with Turtwig, and Cyrus in the Distortion World with Turtwig. Those it wins about eight times out of ten, and trying again is quicker than more training.

Five Rare Candies lie close to the way. Two are for Candice, one is for Spear Pillar, and two are for the Pokémon League.

| Before | Trains in | Turtwig | Chimchar | Piplup |
|---|---|---|---|---|
| Route 202 | Route 202 | 7 | 7 | 7 |
| Route 203 | Route 202 | 11 | 9 | 9 |
| Roark | Oreburgh Mine B1F | 16 | 16 | 16 |
| Mars | Valley Windworks Outside | 18 | 17 | 18 |
| Gardenia | Route 211 West | 28 | 24 | 31 |
| Fantina | Route 208 | 35 | 35 | 36 |
| Maylene | Route 214 | 35 | 35 | 36 |
| Crasher Wake | Route 213 | 43 | 40 | 37 |
| Cyrus in Celestic Town | Route 210 North | 43 | 40 | 37 |
| Byron | Route 218 | 43 | 41 | 41 |
| Saturn at Lake Valor | Route 213 | 43 | 41 | 41 |
| Candice | Acuity Lakefront | 62 | 45 | 44 |
| Cyrus and Saturn in Veilstone City | Acuity Lakefront | 62 | 48 | 47 |
| Mars and Jupiter at Spear Pillar | Mt. Coronet 2F | 67 | 63 | 54 |
| Volkner | Route 222 | 67 | 63 | 64 |
| The Pokémon League | Victory Road 1F | 68 | 68 | 65 |

## Chapters

- [Chapter 0: Twinleaf Town to Jubilife City](#chapter-0) (7 checkpoints)
- [Chapter 1: Roark, to Floaroma Town](#chapter-1) (10 checkpoints)
- [Chapter 2: Mars and Gardenia](#chapter-2) (9 checkpoints)
- [Chapter 3: Jupiter, Hearthome City and Fantina](#chapter-3) (9 checkpoints)
- [Chapter 4: Maylene and the warehouse of Veilstone City](#chapter-4) (7 checkpoints)
- [Chapter 5: Crasher Wake, to Celestic Town](#chapter-5) (12 checkpoints)
- [Chapter 6: Byron and Iron Island](#chapter-6) (8 checkpoints)
- [Chapter 7: The three lakes and Candice](#chapter-7) (21 checkpoints)
- [Chapter 8: Team Galactic's Veilstone Building and Mt. Coronet](#chapter-8) (11 checkpoints)
- [Chapter 9: The Distortion World and Sunyshore City](#chapter-9) (10 checkpoints)
- [Chapter 10: Volkner, Victory Road and the Pokémon League](#chapter-10) (13 checkpoints)

<a id="chapter-0"></a>

## Chapter 0: Twinleaf Town to Jubilife City

| Checkpoint | Starts at | What it does |
|---|---|---|
| `00.00` New game: the names and the options | The title screen | Fast text, no battle effects, battle style Set |
| `00.01` The bedroom, the rival and Route 201: the starter | Twinleaf Town Player House 2F, tile (4, 6) | Battle: **the rival**, up to level 5 |
| `00.02` Lake Verity with the rival, Sandgem Town and the Pokédex | Twinleaf Town Player House 1F, tile (6, 8) | The starter learns Return<br>Gets TM27 |
| `00.03` Home to Mom with the news | Sandgem Town, tile (187, 844) | Gets Journal, Parcel |
| `00.04` Route 202: how to catch, a Bidoof, and training | Sandgem Town, tile (177, 843) | Catches a Bidoof in Route 202<br>Trains in Route 202: to level 7<br>Gets 5 Poké Balls |
| `00.05` Route 202 to Jubilife City | Sandgem Town, tile (177, 843) | 3 trainers on the way, up to level 5<br>Gets Vs. Recorder |
| `00.06` Jubilife City: the Trainers' School and the Pokétch | Jubilife City, tile (180, 777) | Buys 8 Potions<br>Gets Town Map, Coupon 1, Coupon 2, Coupon 3 |

<a id="chapter-1"></a>

## Chapter 1: Roark, to Floaroma Town

| Checkpoint | Starts at | What it does |
|---|---|---|
| `01.01` Training on Route 202 | Jubilife City, tile (180, 777) | Trains in Route 202: Turtwig to level 11, Chimchar and Piplup to level 9 |
| `01.02` The rival on Route 203 | Jubilife City, tile (180, 777) | Battle: **the rival**, up to level 9 |
| `01.03` Route 203 to Oreburgh City | Jubilife City, tile (180, 777) | Bidoof learns Rock Smash<br>7 trainers on the way, up to level 9<br>Gets HM06 Rock Smash |
| `01.04` Oreburgh Mine: the Gym Leader is at work | Oreburgh City, tile (303, 757) | 2 trainers on the way, up to level 9<br>Gets Potion |
| `01.05` Oreburgh Gym: the trainers | Oreburgh City, tile (303, 757) | 2 trainers on the way, up to level 11 |
| `01.06` Training in Oreburgh Mine | Oreburgh City, tile (303, 757) | Buys 6 Potions<br>Trains in Oreburgh Mine B1F: to level 16 |
| `01.07` Oreburgh Gym: Roark | Oreburgh City, tile (303, 757) | Battle: **Gym Leader Roark**, up to level 14<br>Gets TM76, **Coal Badge** |
| `01.08` Back to Jubilife City | Oreburgh City, tile (303, 757) | Walks there |
| `01.09` Two Grunts in Jubilife City | Jubilife City, tile (180, 777) | Battle: **two Grunts** together with Rowan's other assistant, up to level 11<br>Gets Fashion Case |
| `01.10` Route 204 and the Ravaged Path to Floaroma Town | Jubilife City, tile (180, 777) | Piplup learns Pluck<br>5 trainers on the way, up to level 11<br>Gets Potion, TM88 |

<a id="chapter-2"></a>

## Chapter 2: Mars and Gardenia

| Checkpoint | Starts at | What it does |
|---|---|---|
| `02.01` The Windworks are locked: Floaroma Meadow and the Works Key | Floaroma Town, tile (176, 667) | Battle: **a Grunt**, up to level 13; then **a Grunt**, up to level 13; then **a Grunt**, up to level 11<br>Gets Works Key, 10 Honey |
| `02.02` Shopping and training for Mars | Floaroma Town, tile (176, 667) | Buys 8 Super Potions<br>Trains in Valley Windworks Outside: Turtwig and Piplup to level 18, Chimchar to level 17 |
| `02.03` Valley Windworks: Commander Mars | Floaroma Town, tile (176, 667) | Battle: **Commander Mars**, up to level 17<br>2 trainers on the way, up to level 13 |
| `02.04` The trainers of Route 205 | Floaroma Town, tile (176, 667) | 7 trainers on the way, up to level 15 |
| `02.05` Eterna Forest with Cheryl to Eterna City | Route 205 South, tile (207, 595) | Battle: **two trainers** together with Cheryl, up to level 16; then **two trainers** together with Cheryl, up to level 17<br>3 trainers on the way, up to level 17<br>Gets Soothe Bell |
| `02.06` Eterna City: Cyrus, Cynthia and Gardenia | Eterna City, tile (305, 531) | Bidoof learns Cut<br>Gets HM01 Cut |
| `02.07` Training for Gardenia | Eterna City, tile (305, 531) | Buys 10 Super Potions<br>Trains in Route 211 West: Turtwig to level 28, Chimchar to level 24, Piplup to level 31<br>3 trainers on the way, up to level 18 |
| `02.08` Eterna Gym: the flower clock | Eterna City, tile (305, 531) | Battle: **a trainer**, up to level 17; then **a trainer**, up to level 17; then **a trainer**, up to level 19 |
| `02.09` The Forest Badge: Gardenia | Eterna City Gym, tile (11, 4) | The starter learns Grass Knot<br>Battle: **Gym Leader Gardenia**, up to level 22<br>Gets TM86, **Forest Badge** |

<a id="chapter-3"></a>

## Chapter 3: Jupiter, Hearthome City and Fantina

| Checkpoint | Starts at | What it does |
|---|---|---|
| `03.01` Up through Team Galactic's building in Eterna City | Eterna City, tile (305, 531) | 4 trainers on the way, up to level 20 |
| `03.02` Commander Jupiter in Eterna City | Team Galactic Eterna Building 4F, tile (13, 6) | Battle: **Commander Jupiter**, up to level 23 |
| `03.03` Cynthia's Egg, the Bicycle and the Explorer Kit | Eterna City, tile (305, 531) | Gets Bicycle, Explorer Kit |
| `03.04` The Cycling Road | Eterna City, tile (305, 531) | 8 trainers on the way, up to level 21 |
| `03.05` Route 207, and our counterpart | Route 207, tile (302, 704) | 6 trainers on the way, up to level 22<br>Gets Vs. Seeker |
| `03.06` Through Mt. Coronet to Hearthome City | Route 207, tile (321, 721) | 5 trainers on the way, up to level 23 |
| `03.07` A second helper, and training for Fantina | Hearthome City, tile (465, 698) | Buys 10 Poké Balls, 10 Super Potions<br>Catches a Bibarel in Route 208<br>Trains in Route 208: Turtwig and Chimchar to level 35, Piplup to level 36 |
| `03.08` The Relic Badge: Fantina | Hearthome City, tile (465, 698) | Chimchar learns Shadow Claw<br>Battle: **Gym Leader Fantina**, up to level 26<br>1 trainer on the way, up to level 23<br>Gets TM65, **Relic Badge** |
| `03.09` The rival leaves Hearthome City with us | Hearthome City, tile (465, 698) | Battle: **the rival**, up to level 27 |

<a id="chapter-4"></a>

## Chapter 4: Maylene and the warehouse of Veilstone City

| Checkpoint | Starts at | What it does |
|---|---|---|
| `04.01` Route 209 to Solaceon Town | Hearthome City, tile (465, 698) | 6 trainers on the way, up to level 23 |
| `04.02` Route 210, up to the Psyduck | Solaceon Town, tile (566, 657) | Buys 8 Super Potions, 3 Repels<br>3 trainers on the way, up to level 24 |
| `04.03` Route 215 to Veilstone City | Route 215, tile (576, 600) | 6 trainers on the way, up to level 26<br>Gets Max Ether |
| `04.04` Shopping and training for Maylene | Veilstone City, tile (717, 612) | Buys 10 Hyper Potions, 5 Revives<br>Buys 5 X Attacks, 5 X Specials, 5 X Speeds, 5 X Sp. Defs<br>Trains in Route 214: Turtwig and Chimchar to level 35, Piplup to level 36<br>1 trainer on the way, up to level 27 |
| `04.05` Veilstone Gym | Veilstone City, tile (717, 612) | 2 trainers on the way, up to level 28 |
| `04.06` The Cobble Badge: Maylene | Veilstone City Gym, tile (12, 5) | Battle: **Gym Leader Maylene**, up to level 32<br>Gets TM60, **Cobble Badge** |
| `04.07` Two Grunts at the warehouse, with a partner | Veilstone City, tile (717, 612) | Battle: **two Grunts** together with Rowan's other assistant, up to level 26 |

<a id="chapter-5"></a>

## Chapter 5: Crasher Wake, to Celestic Town

| Checkpoint | Starts at | What it does |
|---|---|---|
| `05.01` Down Route 214 | Veilstone City, tile (717, 612) | 5 trainers on the way, up to level 30 |
| `05.02` Along the beach of Route 213 to Pastoria City | Route 214, tile (731, 718) | Piplup learns Aerial Ace<br>4 trainers on the way, up to level 29<br>Gets TM40 |
| `05.03` Training for the rival and Crasher Wake | Pastoria City, tile (600, 816) | Buys 10 Super Potions, 5 Poké Balls<br>Trains in Route 213: Turtwig to level 43, Chimchar to level 40, Piplup to level 37 |
| `05.04` The rival waits at the Gym of Pastoria City | Pastoria City, tile (600, 816) | Battle: **the rival**, up to level 36 |
| `05.05` Pastoria Gym | Pastoria City, tile (600, 816) | 1 trainer on the way, up to level 31 |
| `05.06` The Fen Badge: Crasher Wake | Pastoria City Gym, tile (12, 4) | Battle: **Gym Leader Wake**, up to level 37<br>Gets TM55, **Fen Badge** |
| `05.07` After the Grunt with the bomb | Pastoria City, tile (600, 816) | Buys 12 Hyper Potions, 3 Revives<br>Battle: **a Grunt**, up to level 31<br>Gets SecretPotion |
| `05.08` Cynthia's medicine for the Psyduck | Veilstone City, tile (717, 612) | 3 trainers on the way, up to level 33<br>Gets Old Charm, Hyper Potion |
| `05.09` Over the bridge of Route 210 | Route 210 South, tile (571, 562) | 4 trainers on the way, up to level 36 |
| `05.10` Through the fog to Celestic Town | Route 210 North, tile (538, 522) | 4 trainers on the way, up to level 34 |
| `05.11` Training for Cyrus | Celestic Town, tile (472, 539) | Trains in Route 210 North: Turtwig to level 43, Chimchar to level 40, Piplup to level 37 |
| `05.12` A Grunt and Cyrus at the ruins of Celestic Town | Celestic Town, tile (472, 539) | Bibarel learns Surf<br>Piplup learns Surf<br>Battle: **a Grunt**, up to level 32; then **Cyrus**, up to level 36<br>Gets HM03 Surf |

<a id="chapter-6"></a>

## Chapter 6: Byron and Iron Island

| Checkpoint | Starts at | What it does |
|---|---|---|
| `06.01` Back to Hearthome City | Celestic Town, tile (472, 539) | Walks there |
| `06.02` Through Mt. Coronet to Jubilife City | Hearthome City, tile (465, 698) | Walks there |
| `06.03` Over the water of Route 218 to Canalave City | Jubilife City, tile (180, 777) | 4 trainers on the way, up to level 34<br>Gets Rare Candy, Hyper Potion |
| `06.04` Training for the rival and Byron | Canalave City, tile (58, 723) | Buys 12 Hyper Potions, 3 Revives<br>Trains in Route 218: Turtwig to level 43, Chimchar and Piplup to level 41 |
| `06.05` The rival on the bridge of Canalave City | Canalave City, tile (58, 723) | Battle: **the rival**, up to level 38 |
| `06.06` Canalave Gym | Canalave City, tile (58, 723) | 6 trainers on the way, up to level 40 |
| `06.07` The Mine Badge: Byron | Canalave City Gym, tile (16, 4) | Piplup learns Flash Cannon<br>Battle: **Gym Leader Byron**, up to level 41<br>Gets TM91, **Mine Badge** |
| `06.08` HM04 on Iron Island, and the library | Canalave City, tile (58, 723) | Bibarel learns Strength<br>Gets HM04 Strength |

<a id="chapter-7"></a>

## Chapter 7: The three lakes and Candice

| Checkpoint | Starts at | What it does |
|---|---|---|
| `07.01` Back to Eterna City | Canalave City, tile (58, 723) | Walks there |
| `07.02` Down the Cycling Road and through Mt. Coronet to Hearthome City | Eterna City, tile (305, 531) | Walks there |
| `07.03` Down Route 212 | Hearthome City, tile (465, 698) | 5 trainers on the way, up to level 31<br>Gets Elixir |
| `07.04` Through the rain of Route 212 to Pastoria City | Route 212 South, tile (492, 851) | 4 trainers on the way, up to level 30 |
| `07.05` Training for Commander Saturn | Pastoria City, tile (600, 816) | Buys 10 Hyper Potions, 4 Full Heals, 3 Revives<br>Trains in Route 213: Turtwig to level 43, Chimchar and Piplup to level 41 |
| `07.06` To Lake Valor and its cavern | Pastoria City, tile (600, 816) | 3 trainers on the way, up to level 37 |
| `07.07` Lake Valor: Commander Saturn | Valor Cavern, tile (14, 20) | Battle: **Commander Saturn**, up to level 40 |
| `07.08` Back to Hearthome City | Pastoria City, tile (600, 816) | Walks there |
| `07.09` Through Mt. Coronet to Sandgem Town | Hearthome City, tile (465, 698) | Walks there |
| `07.10` To Lake Verity | Sandgem Town, tile (177, 843) | 4 trainers on the way, up to level 37 |
| `07.11` Lake Verity: Commander Mars | Lake Verity, tile (55, 39) | Battle: **Commander Mars**, up to level 40 |
| `07.12` Back to Eterna City again | Sandgem Town, tile (177, 843) | Walks there |
| `07.13` Through Mt. Coronet to Route 216 | Eterna City, tile (305, 531) | 3 trainers on the way, up to level 42<br>Gets Full Restore, Max Elixir |
| `07.14` Into the snow of Route 217 | Route 216, tile (303, 399) | 4 trainers on the way, up to level 40<br>Gets Rare Candy |
| `07.15` On through the snow to Snowpoint City | Route 217, tile (315, 309) | 4 trainers on the way, up to level 39 |
| `07.16` Snowpoint Gym: the trainers on the ice | Snowpoint City, tile (379, 234) | Buys 12 Hyper Potions, 5 Revives, 4 Full Heals<br>6 trainers on the way, up to level 44 |
| `07.17` Training for Candice | Snowpoint City, tile (379, 234) | Uses 2 Rare Candies on the starter<br>Trains in Acuity Lakefront: Turtwig to level 62, Chimchar to level 45, Piplup to level 44 |
| `07.18` Snowpoint Gym: Candice | Snowpoint City, tile (379, 234) | Battle: **Gym Leader Candice**, up to level 44<br>Gets TM72, **Icicle Badge** |
| `07.19` Lake Acuity | Snowpoint City, tile (379, 234) | Bibarel learns Rock Climb<br>Trains in Acuity Lakefront: Turtwig to level 62, Chimchar to level 48, Piplup to level 47<br>Gets HM08 Rock Climb |
| `07.20` Back through Mt. Coronet to Celestic Town | Snowpoint City, tile (379, 234) | Piplup learns Ice Beam<br>5 trainers on the way, up to level 40<br>Gets TM13 |
| `07.21` To Veilstone City | Celestic Town, tile (472, 539) | Walks there |

<a id="chapter-8"></a>

## Chapter 8: Team Galactic's Veilstone Building and Mt. Coronet

| Checkpoint | Starts at | What it does |
|---|---|---|
| `08.01` Veilstone City: the Storage Key and the Galactic Key | Veilstone City, tile (717, 612) | Buys 5 X Attacks, 5 X Specials, 5 X Speeds, 5 X Sp. Defs<br>Buys 10 Hyper Potions, 3 Revives<br>4 trainers on the way, up to level 41<br>Gets Galactic Key |
| `08.02` Up through Team Galactic's building | Veilstone City, tile (717, 612) | 5 trainers on the way, up to level 42<br>Gets Rare Candy, Max Elixir |
| `08.03` Team Galactic's building: Cyrus | Galactic HQ 4F, tile (8, 15) | Battle: **Cyrus**, up to level 46<br>Gets Master Ball |
| `08.04` Team Galactic's building: Commander Saturn | Galactic HQ Control Room, tile (8, 13) | Battle: **Commander Saturn**, up to level 44 |
| `08.05` Back to Hearthome City | Veilstone City, tile (717, 612) | Walks there |
| `08.06` Rock Slide in Mt. Coronet | Hearthome City, tile (465, 698) | Buys 10 Hyper Potions, 5 Revives, 10 Max Repels<br>Turtwig or Chimchar learns Rock Slide<br>1 trainer on the way, up to level 40<br>Gets TM80 |
| `08.07` Training in Mt. Coronet for Spear Pillar | Mt. Coronet 2F, tile (27, 48) | Uses Rare Candy on the starter<br>Trains in Mt. Coronet 2F: Turtwig to level 67, Chimchar to level 63, Piplup to level 54 |
| `08.08` Up Mt. Coronet | Hearthome City, tile (465, 698) | 4 trainers on the way, up to level 43<br>Gets Black Flute |
| `08.09` To the top of Mt. Coronet | Mt. Coronet 4F Rooms 1 And 2, tile (10, 6) | 3 trainers on the way, up to level 42 |
| `08.10` Spear Pillar: two Grunts | Mt. Coronet 6F, tile (8, 15) | Battle: **two Grunts**, up to level 43 |
| `08.11` Spear Pillar: Commanders Mars and Jupiter | Spear Pillar, tile (31, 48) | Battle: **Commander Mars and Commander Jupiter** together with the rival, up to level 46 |

<a id="chapter-9"></a>

## Chapter 9: The Distortion World and Sunyshore City

| Checkpoint | Starts at | What it does |
|---|---|---|
| `09.01` The Distortion World: down to the boulders | Distortion World 1F, tile (54, 40) | Walks there |
| `09.02` The Distortion World: three boulders, three holes | Distortion World B5F, tile (96, 43) | Walks there |
| `09.03` The Distortion World: Cyrus | Distortion World B7F, tile (85, 76) | Battle: **Cyrus**, up to level 48 |
| `09.04` Giratina, and back to Sinnoh | Distortion World Giratina Room, tile (15, 14) | Battle: **Giratina**, level 47 |
| `09.05` Back to Hearthome City, on the way to the professor | Sendoff Spring, tile (32, 17) | Buys 8 X Attacks, 8 X Specials, 8 X Speeds, 8 X Sp. Defs<br>Gets Rare Candy |
| `09.06` Sandgem Town: what Professor Rowan says | Hearthome City, tile (465, 698) | Walks there |
| `09.07` Back to Hearthome City once more | Sandgem Town, tile (177, 843) | Walks there |
| `09.08` To Sunyshore City | Hearthome City, tile (465, 698) | Walks there |
| `09.09` The anglers of Route 222 | Valor Lakefront, tile (706, 799) | 5 trainers on the way, up to level 45 |
| `09.10` Over the beach to Sunyshore City | Route 222, tile (776, 790) | 5 trainers on the way, up to level 45<br>Gets Full Restore |

<a id="chapter-10"></a>

## Chapter 10: Volkner, Victory Road and the Pokémon League

| Checkpoint | Starts at | What it does |
|---|---|---|
| `10.01` The lighthouse of Sunyshore City, and training for Volkner | Sunyshore City, tile (860, 785) | Buys 10 Hyper Potions, 5 Revives, 4 Full Heals<br>Trains in Route 222: Turtwig to level 67, Chimchar to level 63, Piplup to level 64 |
| `10.02` Sunyshore Gym: the bridges on the gears | Sunyshore City, tile (860, 785) | 7 trainers on the way, up to level 48 |
| `10.03` The Beacon Badge: Volkner | Sunyshore City Gym Room 3, tile (10, 3) | Bibarel learns Waterfall<br>Battle: **Gym Leader Volkner**, up to level 50<br>Gets TM57, HM07 Waterfall, **Beacon Badge** |
| `10.04` Over the water of Route 223 | Sunyshore City, tile (860, 785) | 4 trainers on the way, up to level 45<br>Gets Rare Candy |
| `10.05` Training in Victory Road for the Pokémon League | Pokémon League, tile (842, 599) | Trains in Victory Road 1F: Turtwig and Chimchar to level 68, Piplup to level 65 |
| `10.06` Victory Road: the boulders | Pokémon League, tile (842, 599) | 5 trainers on the way, up to level 48 |
| `10.07` Victory Road: the water | Victory Road B1F, tile (4, 39) | 5 trainers on the way, up to level 48 |
| `10.08` The Pokémon League: the rival | Pokémon League, tile (847, 559) | Buys 20 Full Restores, 10 Revives, 10 Hyper Potions<br>Uses 2 Rare Candies on the starter<br>Battle: **the rival**, up to level 51 |
| `10.09` The Pokémon League: Aaron | Pokémon League North Pokémon Center, tile (10, 3) | Battle: **Aaron of the Elite Four**, up to level 53 |
| `10.10` The Pokémon League: Bertha | Pokémon League Aaron Room, tile (8, 6) | Uses Elixir on the starter<br>Battle: **Bertha of the Elite Four**, up to level 55 |
| `10.11` The Pokémon League: Flint | Pokémon League Bertha Room, tile (8, 6) | Uses Max Elixir on the starter<br>Battle: **Flint of the Elite Four**, up to level 57 |
| `10.12` The Pokémon League: Lucian | Pokémon League Flint Room, tile (8, 6) | Uses Max Elixir on the starter<br>Battle: **Lucian of the Elite Four**, up to level 59 |
| `10.13` The Pokémon League: Cynthia, and the Hall of Fame | Pokémon League Lucian Room, tile (8, 6) | Battle: **Champion Cynthia**, up to level 62<br>**The Hall of Fame** |
