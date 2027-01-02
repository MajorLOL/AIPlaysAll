# Diamond and Pearl Auto Story: the chapters

<!-- Made by sinnoh_storygen chapter-guide (SerialPrograms/Tools/SinnohStoryGen). Do not edit by hand: change DiamondGuide.cpp or the story there and run it again. -->

*Experimental.* What the Auto Story of Pokémon Diamond and Pokémon Pearl (the American versions) does in each part of the story, from a new game to the Hall of Fame, and where the player is when that part starts. Use it to find where to go on after a stop.

The story was made and played in a model of the game on a computer, from the maps and scripts that [pret/pokediamond](https://github.com/pret/pokediamond) describes. What the model does not know stops it, so the way is complete on paper. Nobody has seen any of it in the real game yet.

Each part is a **checkpoint**. It starts from the save at the end of the one before it. Most of them end healed, in front of a Pokémon Center. There is a save before every hard battle; where no nurse is near, the program heals the party from the bag first.

**Both versions walk the same way**, tile by tile, and meet the same trainers. Only the Pokémon at Spear Pillar is another one: Dialga in Diamond, Palkia in Pearl.

## The party

- **The starter fights.** All three play the same story: they walk the same way, and only the rival's team, the partner in three battles, the levels to train to and some of the machines are not the same.
- **The Bidoof of Route 202** learns Rock Smash and Cut.
- **The Bibarel of Route 209** learns Strength, Surf, Rock Climb and Waterfall.

Both live there in both versions and at every hour of the day. Nobody learns Fly or Defog: the story walks, also through the fog of Route 210, and takes the Bicycle only where the game wants it.

The starter learns moves from these machines, unless the program finds that it has four better ones:

| Machine | From | For |
|---|---|---|
| TM88 Pluck | a house in Floaroma Town | Piplup |
| TM86 Grass Knot | Gardenia | all three |
| TM27 Return | the fourth floor of the Lost Tower | all three |
| TM40 Aerial Ace | the beach of Route 213 | Piplup |
| HM03 Surf | the ruins of Celestic Town | Piplup |
| TM65 Shadow Claw | Fantina | Chimchar |
| TM91 Flash Cannon | Byron | Piplup |
| TM13 Ice Beam | Route 216, up a wall of rock | Piplup |
| TM80 Rock Slide | Mt. Coronet, up a wall of rock | Turtwig and Chimchar |

## The levels

Most of the experience comes from trainers. The story goes up to nearly everyone who stands close to the way, and that also pays for the medicine. Where it is not enough, the program trains in the grass or in a cave near a Pokémon Center until the starter has the level for what comes next. On paper that takes about 40 wild battles in the whole story for Turtwig, 7 for Chimchar and 30 for Piplup, most of them before Gardenia. The other rows of the table are there to be safe.

The numbers come from simulated battles against the trainers of these two games, with medicine and X items from the shops. At these levels the starter wins every fight at the first try at least nine times out of ten.

Three Rare Candies lie close to the way. One is for Candice, and two are for the Pokémon League.

| Before | Trains in | Turtwig | Chimchar | Piplup |
|---|---|---|---|---|
| Route 202 | Route 202 | 7 | 7 | 7 |
| Route 203 | Route 202 | 9 | 9 | 9 |
| Roark | Oreburgh Mine B1F | 14 | 16 | 16 |
| Mars | Valley Windworks Outside | 18 | 16 | 18 |
| Gardenia | Route 211 West | 28 | 22 | 27 |
| Maylene | Route 214 | 32 | 30 | 30 |
| Crasher Wake | Route 213 | 32 | 30 | 30 |
| Fantina | Route 210 North | 40 | 36 | 36 |
| Byron | Route 218 | 40 | 39 | 39 |
| Saturn at Lake Valor | Route 213 | 40 | 39 | 39 |
| Candice | Acuity Lakefront | 50 | 42 | 42 |
| Cyrus and Saturn in Veilstone City | Acuity Lakefront | 50 | 43 | 43 |
| Mars and Jupiter at Spear Pillar | Mt. Coronet 2F | 53 | 51 | 48 |
| Volkner | Route 222 | 53 | 51 | 49 |
| The Pokémon League | Victory Road 1F | 66 | 67 | 66 |

## Chapters

- [Chapter 0: Twinleaf Town to Jubilife City](#chapter-0) (7 checkpoints)
- [Chapter 1: Roark, to Floaroma Town](#chapter-1) (10 checkpoints)
- [Chapter 2: To the Forest Badge](#chapter-2) (8 checkpoints)
- [Chapter 3: Jupiter, the Bicycle, and Hearthome City](#chapter-3) (7 checkpoints)
- [Chapter 4: The Lost Tower, Maylene, and the warehouse](#chapter-4) (8 checkpoints)
- [Chapter 5: Crasher Wake, to Celestic Town](#chapter-5) (12 checkpoints)
- [Chapter 6: Fantina and Byron](#chapter-6) (10 checkpoints)
- [Chapter 7: The three lakes, and Candice](#chapter-7) (21 checkpoints)
- [Chapter 8: Team Galactic's building, and up Mt. Coronet](#chapter-8) (12 checkpoints)
- [Chapter 9: To Sunyshore City, and Volkner](#chapter-9) (8 checkpoints)
- [Chapter 10: Victory Road and the Pokémon League](#chapter-10) (10 checkpoints)

<a id="chapter-0"></a>

## Chapter 0: Twinleaf Town to Jubilife City

| Checkpoint | Starts at | What it does |
|---|---|---|
| `00.00` New game: the names and the options | The title screen | Fast text, no battle effects, battle style Set |
| `00.01` The bedroom, the rival and Lake Verity: the starter | Twinleaf Town Player House 2F, tile (4, 6) | Battle: **Starly**, level 2 |
| `00.02` Professor Rowan, Sandgem Town and the Pokédex | Verity Lakefront, tile (81, 845) | Gets Potion |
| `00.03` Home to Mom with the news | Sandgem Town, tile (187, 844) | Gets Journal, Parcel |
| `00.04` Route 202: how to catch, a Bidoof, and training | Sandgem Town, tile (177, 843) | Catches a Bidoof in Route 202<br>Trains in Route 202: to level 7<br>Gets 5 Poké Balls |
| `00.05` Route 202 to Jubilife City | Sandgem Town, tile (177, 843) | 3 trainers on the way, up to level 5 |
| `00.06` Jubilife City: the Trainers' School and the Pokétch | Jubilife City, tile (180, 777) | Buys 8 Potions<br>Gets Town Map, Coupon 1, Coupon 3, Coupon 2 |

<a id="chapter-1"></a>

## Chapter 1: Roark, to Floaroma Town

| Checkpoint | Starts at | What it does |
|---|---|---|
| `01.01` Training on Route 202 | Jubilife City, tile (180, 777) | Trains in Route 202: to level 9 |
| `01.02` The rival on Route 203 | Jubilife City, tile (180, 777) | Battle: **the rival**, up to level 9 |
| `01.03` Route 203 to Oreburgh City | Jubilife City, tile (180, 777) | Bidoof learns Rock Smash<br>7 trainers on the way, up to level 7<br>Gets HM06 Rock Smash |
| `01.04` Oreburgh Mine: the Gym Leader is at work | Oreburgh City, tile (303, 757) | 2 trainers on the way, up to level 9 |
| `01.05` Oreburgh Gym: the trainers | Oreburgh City, tile (303, 757) | 2 trainers on the way, up to level 10 |
| `01.06` Training in Oreburgh Mine | Oreburgh City, tile (303, 757) | Buys 6 Potions<br>Trains in Oreburgh Mine B1F: Turtwig to level 14, Chimchar and Piplup to level 16 |
| `01.07` The Coal Badge: Roark | Oreburgh City, tile (303, 757) | Battle: **Gym Leader Roark**, up to level 14<br>Gets TM76, **Coal Badge** |
| `01.08` Back to Jubilife City | Oreburgh City, tile (303, 757) | Walks there |
| `01.09` Two Grunts in Jubilife City, with a partner | Jubilife City, tile (180, 777) | Battle: **two Grunts** together with Rowan's other assistant, up to level 9<br>Gets Fashion Case |
| `01.10` Route 204 and the Ravaged Path to Floaroma Town | Jubilife City, tile (180, 777) | Piplup learns Pluck<br>5 trainers on the way, up to level 9<br>Gets TM88 |

<a id="chapter-2"></a>

## Chapter 2: To the Forest Badge

| Checkpoint | Starts at | What it does |
|---|---|---|
| `02.01` Floaroma Meadow: two Grunts and the Works Key | Floaroma Town, tile (176, 667) | Battle: **a Grunt**, up to level 11; then **a Grunt**, up to level 9; then **a Grunt**, up to level 11<br>Gets Works Key, Honey |
| `02.02` Shopping and training for Mars | Floaroma Town, tile (176, 667) | Buys 8 Super Potions<br>Trains in Valley Windworks Outside: Turtwig and Piplup to level 18, Chimchar to level 16 |
| `02.03` Valley Windworks: Commander Mars | Floaroma Town, tile (176, 667) | Battle: **Commander Mars**, up to level 16<br>2 trainers on the way, up to level 11 |
| `02.04` The trainers of Route 205 | Floaroma Town, tile (176, 667) | 8 trainers on the way, up to level 15 |
| `02.05` Eterna Forest with Cheryl to Eterna City | Route 205 South, tile (207, 595) | Battle: **two trainers** together with Cheryl, up to level 14; then **two trainers** together with Cheryl, up to level 15<br>3 trainers on the way, up to level 14 |
| `02.06` Cynthia gives Cut, and training for Gardenia | Eterna City, tile (305, 531) | Bidoof learns Cut<br>Buys 10 Super Potions<br>Trains in Route 211 West: Turtwig to level 28, Chimchar to level 22, Piplup to level 27<br>3 trainers on the way, up to level 19<br>Gets HM01 Cut |
| `02.07` Eterna Gym: the trainers in the flowers | Eterna City, tile (305, 531) | Battle: **a trainer**, up to level 15; then **a trainer**, up to level 15; then **a trainer**, up to level 17; then **a trainer**, up to level 17 |
| `02.08` The Forest Badge: Gardenia | Eterna City Gym, tile (15, 4) | The starter learns Grass Knot<br>Battle: **Gym Leader Gardenia**, up to level 22<br>Gets TM86, **Forest Badge** |

<a id="chapter-3"></a>

## Chapter 3: Jupiter, the Bicycle, and Hearthome City

| Checkpoint | Starts at | What it does |
|---|---|---|
| `03.01` Team Galactic's building in Eterna City | Eterna City, tile (305, 531) | 6 trainers on the way, up to level 15 |
| `03.02` Commander Jupiter in Eterna City | Team Galactic Eterna Building 4F, tile (10, 8) | Battle: **Commander Jupiter**, up to level 20 |
| `03.03` The Explorer Kit and the Bicycle | Eterna City, tile (305, 531) | Gets Explorer Kit, Bicycle |
| `03.04` The Cycling Road | Eterna City, tile (305, 531) | 8 trainers on the way, up to level 17 |
| `03.05` Route 207, and our counterpart | Route 207, tile (302, 704) | 6 trainers on the way, up to level 19<br>Gets Vs. Seeker |
| `03.06` Through Mt. Coronet to Hearthome City | Route 207, tile (321, 721) | 5 trainers on the way, up to level 19 |
| `03.07` The rival in Hearthome City | Hearthome City, tile (465, 698) | Buys 10 Poké Balls, 10 Super Potions<br>Battle: **the rival**, up to level 21 |

<a id="chapter-4"></a>

## Chapter 4: The Lost Tower, Maylene, and the warehouse

| Checkpoint | Starts at | What it does |
|---|---|---|
| `04.01` Route 209, and a second helper | Hearthome City, tile (465, 698) | Catches a Bibarel in Route 209<br>6 trainers on the way, up to level 19 |
| `04.02` The Lost Tower: Strength, and a strong move for the starter | Route 209, tile (560, 685) | The starter learns Return<br>Bibarel learns Strength<br>2 trainers on the way, up to level 19<br>Gets TM27, HM04 Strength, Cleanse Tag |
| `04.03` Route 210, up to the Psyduck | Solaceon Town, tile (566, 657) | Buys 8 Super Potions, 3 Repels<br>3 trainers on the way, up to level 21 |
| `04.04` Route 215 to Veilstone City | Route 215, tile (576, 600) | 6 trainers on the way, up to level 25 |
| `04.05` Shopping and training for Maylene | Veilstone City, tile (717, 612) | Buys 6 Hyper Potions, 5 Revives<br>Buys 5 X Attacks, 5 X Specials, 5 X Speeds, 5 X Sp. Defs<br>Trains in Route 214: Turtwig to level 32, Chimchar and Piplup to level 30<br>1 trainer on the way, up to level 24 |
| `04.06` Veilstone Gym | Veilstone City, tile (717, 612) | 4 trainers on the way, up to level 28 |
| `04.07` The Cobble Badge: Maylene | Veilstone City Gym, tile (12, 5) | Battle: **Gym Leader Maylene**, up to level 30<br>Gets TM60, **Cobble Badge** |
| `04.08` Two Grunts at the warehouse, with a partner | Veilstone City, tile (717, 612) | Battle: **two Grunts** together with Rowan's other assistant, up to level 25 |

<a id="chapter-5"></a>

## Chapter 5: Crasher Wake, to Celestic Town

| Checkpoint | Starts at | What it does |
|---|---|---|
| `05.01` Down Route 214 | Veilstone City, tile (717, 612) | 5 trainers on the way, up to level 25 |
| `05.02` Along the beach of Route 213 to Pastoria City | Route 214, tile (731, 718) | Piplup learns Aerial Ace<br>4 trainers on the way, up to level 23<br>Gets TM40 |
| `05.03` Training for Crasher Wake | Pastoria City, tile (600, 816) | Buys 10 Super Potions<br>Trains in Route 213: Turtwig to level 32, Chimchar and Piplup to level 30 |
| `05.04` Pastoria Gym | Pastoria City, tile (600, 816) | 1 trainer on the way, up to level 24 |
| `05.05` The Fen Badge: Crasher Wake | Pastoria City Gym, tile (12, 4) | Battle: **Gym Leader Wake**, up to level 30<br>Gets TM55, **Fen Badge** |
| `05.06` The Grunt with the bomb, and the rival | Pastoria City, tile (600, 816) | Battle: **the rival**, up to level 28 |
| `05.07` After the Grunt to Valor Lakefront: the medicine for the Psyduck | Pastoria City, tile (600, 816) | Buys 8 Hyper Potions, 3 Revives<br>Battle: **a Grunt**, up to level 25<br>Gets SecretPotion |
| `05.08` The Psyduck of Route 210 | Veilstone City, tile (717, 612) | 3 trainers on the way, up to level 27<br>Gets Old Charm, Hyper Potion |
| `05.09` Over the bridge of Route 210 | Route 210 South, tile (571, 562) | 4 trainers on the way, up to level 27 |
| `05.10` Through the fog to Celestic Town | Route 210 North, tile (538, 522) | 4 trainers on the way, up to level 29 |
| `05.11` A Grunt at the ruins of Celestic Town: Surf | Celestic Town, tile (472, 539) | Bibarel learns Surf<br>Piplup learns Surf<br>Battle: **a Grunt**, up to level 27<br>Gets HM03 Surf |
| `05.12` Training for Fantina | Celestic Town, tile (472, 539) | Trains in Route 210 North: Turtwig to level 40, Chimchar and Piplup to level 36 |

<a id="chapter-6"></a>

## Chapter 6: Fantina and Byron

| Checkpoint | Starts at | What it does |
|---|---|---|
| `06.01` Back to Hearthome City | Celestic Town, tile (472, 539) | Walks there |
| `06.02` Hearthome Gym: the questions | Hearthome City, tile (465, 698) | Walks there |
| `06.03` The Relic Badge: Fantina | Hearthome City Gym Leader Room, tile (9, 6) | Chimchar learns Shadow Claw<br>Battle: **Gym Leader Fantina**, up to level 36<br>Gets TM65, **Relic Badge** |
| `06.04` Through Mt. Coronet to Jubilife City | Hearthome City, tile (465, 698) | Walks there |
| `06.05` Over the water of Route 218 to Canalave City | Jubilife City, tile (180, 777) | 4 trainers on the way, up to level 31<br>Gets Rare Candy, Honey |
| `06.06` Training for the rival and Byron | Canalave City, tile (58, 723) | Buys 12 Hyper Potions, 3 Revives<br>Trains in Route 218: Turtwig to level 40, Chimchar and Piplup to level 39 |
| `06.07` The rival on the bridge of Canalave City | Canalave City, tile (58, 723) | Battle: **the rival**, up to level 35 |
| `06.08` Canalave Gym | Canalave City, tile (58, 723) | 6 trainers on the way, up to level 33 |
| `06.09` The Mine Badge: Byron | Canalave City Gym, tile (16, 4) | Piplup learns Flash Cannon<br>Battle: **Gym Leader Byron**, up to level 39<br>Gets TM91, **Mine Badge** |
| `06.10` The library of Canalave City: the three lakes | Canalave City, tile (58, 723) | Walks there |

<a id="chapter-7"></a>

## Chapter 7: The three lakes, and Candice

| Checkpoint | Starts at | What it does |
|---|---|---|
| `07.01` Back to Oreburgh City | Canalave City, tile (58, 723) | Walks there |
| `07.02` Through Mt. Coronet to Hearthome City | Oreburgh City, tile (303, 757) | Walks there |
| `07.03` Down Route 212 | Hearthome City, tile (465, 698) | 5 trainers on the way, up to level 21<br>Gets Elixir |
| `07.04` Through the rain of Route 212 to Pastoria City | Route 212 South, tile (492, 851) | 4 trainers on the way, up to level 21 |
| `07.05` Training for Commander Saturn | Pastoria City, tile (600, 816) | Buys 10 Hyper Potions, 4 Full Heals, 3 Revives<br>Trains in Route 213: Turtwig to level 40, Chimchar and Piplup to level 39 |
| `07.06` To Lake Valor and its cavern | Pastoria City, tile (600, 816) | 3 trainers on the way, up to level 36 |
| `07.07` Lake Valor: Commander Saturn | Valor Cavern, tile (14, 20) | Battle: **Commander Saturn**, up to level 37 |
| `07.08` Back to Hearthome City | Pastoria City, tile (600, 816) | Walks there |
| `07.09` Through Mt. Coronet to Sandgem Town | Hearthome City, tile (465, 698) | Walks there |
| `07.10` To Lake Verity | Sandgem Town, tile (177, 843) | 4 trainers on the way, up to level 33 |
| `07.11` Lake Verity: Commander Mars | Lake Verity, tile (55, 39) | Battle: **Commander Mars**, up to level 39 |
| `07.12` Back to Eterna City again | Sandgem Town, tile (177, 843) | Walks there |
| `07.13` Through Mt. Coronet to Route 216 | Eterna City, tile (305, 531) | 4 trainers on the way, up to level 37<br>Gets Full Restore, Max Elixir |
| `07.14` Into the snow of Route 217 | Route 216, tile (303, 399) | 4 trainers on the way, up to level 38 |
| `07.15` On through the snow to Snowpoint City | Route 217, tile (290, 322) | 4 trainers on the way, up to level 38<br>Gets HM08 Rock Climb |
| `07.16` Snowpoint Gym: the trainers on the ice | Snowpoint City, tile (379, 234) | Buys 12 Hyper Potions, 5 Revives, 4 Full Heals<br>Bibarel learns Rock Climb<br>6 trainers on the way, up to level 39 |
| `07.17` Training for Candice | Snowpoint City, tile (379, 234) | Uses Rare Candy on the starter<br>Trains in Acuity Lakefront: Turtwig to level 50, Chimchar and Piplup to level 42 |
| `07.18` Snowpoint Gym: Candice | Snowpoint City, tile (379, 234) | Battle: **Gym Leader Candice**, up to level 42<br>Gets TM72, **Icicle Badge** |
| `07.19` Lake Acuity, and training for Cyrus | Snowpoint City, tile (379, 234) | Trains in Acuity Lakefront: Turtwig to level 50, Chimchar and Piplup to level 43 |
| `07.20` Back through Mt. Coronet to Celestic Town | Snowpoint City, tile (379, 234) | Piplup learns Ice Beam<br>5 trainers on the way, up to level 40<br>Gets TM13 |
| `07.21` To Veilstone City | Celestic Town, tile (472, 539) | Walks there |

<a id="chapter-8"></a>

## Chapter 8: Team Galactic's building, and up Mt. Coronet

| Checkpoint | Starts at | What it does |
|---|---|---|
| `08.01` Veilstone City: the Storage Key and the Galactic Key | Veilstone City, tile (717, 612) | Buys 5 X Attacks, 5 X Specials, 5 X Speeds, 5 X Sp. Defs<br>Buys 10 Hyper Potions, 3 Revives<br>3 trainers on the way, up to level 37<br>Gets Storage Key, Galactic Key |
| `08.02` Up through Team Galactic's building | Veilstone City, tile (717, 612) | 5 trainers on the way, up to level 37<br>Gets Elixir |
| `08.03` Team Galactic's building: Cyrus | Galactic HQ 4F, tile (8, 15) | Battle: **Cyrus**, up to level 43<br>Gets Master Ball |
| `08.04` Team Galactic's building: Commander Saturn | Galactic HQ Control Room, tile (8, 13) | Battle: **Commander Saturn**, up to level 40 |
| `08.05` Back to Hearthome City | Veilstone City, tile (717, 612) | Walks there |
| `08.06` Rock Slide in Mt. Coronet | Hearthome City, tile (465, 698) | Buys 10 Hyper Potions, 5 Revives, 5 Max Repels<br>Turtwig or Chimchar learns Rock Slide<br>1 trainer on the way, up to level 35<br>Gets TM80 |
| `08.07` Training in Mt. Coronet for Spear Pillar | Mt. Coronet 2F, tile (27, 48) | Trains in Mt. Coronet 2F: Turtwig to level 53, Chimchar to level 51, Piplup to level 48 |
| `08.08` Up Mt. Coronet | Hearthome City, tile (465, 698) | 4 trainers on the way, up to level 40 |
| `08.09` To the top of Mt. Coronet | Mt. Coronet 4F Rooms 1 And 2, tile (10, 6) | 3 trainers on the way, up to level 38 |
| `08.10` Spear Pillar: two Grunts | Mt. Coronet 6F, tile (8, 15) | Battle: **two Grunts**, up to level 38 |
| `08.11` Spear Pillar: Commanders Mars and Jupiter, and Cyrus | Spear Pillar, tile (31, 48) | Battle: **Commander Mars and Commander Jupiter** together with the rival, up to level 46; then **Cyrus**, up to level 48 |
| `08.12` Spear Pillar: Dialga or Palkia | Spear Pillar, tile (31, 30) | Battle: **Dialga** in Diamond, **Palkia** in Pearl, level 47 |

<a id="chapter-9"></a>

## Chapter 9: To Sunyshore City, and Volkner

| Checkpoint | Starts at | What it does |
|---|---|---|
| `09.01` Down Mt. Coronet to Hearthome City | Spear Pillar, tile (31, 52) | Walks there |
| `09.02` To Veilstone City, and shopping for the Pokémon League | Hearthome City, tile (465, 698) | Buys 5 X Attacks, 5 X Specials, 5 X Speeds, 5 X Sp. Defs |
| `09.03` Down Route 214 to Valor Lakefront | Veilstone City, tile (701, 604) | Gets Rare Candy |
| `09.04` The anglers of Route 222 | Valor Lakefront, tile (730, 736) | 5 trainers on the way, up to level 43 |
| `09.05` Over the beach to Sunyshore City | Route 222, tile (776, 790) | 5 trainers on the way, up to level 43 |
| `09.06` The lighthouse of Sunyshore City, and training for Volkner | Sunyshore City, tile (860, 785) | Buys 8 Hyper Potions, 5 Revives, 4 Full Heals<br>Trains in Route 222: Turtwig to level 53, Chimchar to level 51, Piplup to level 49 |
| `09.07` Sunyshore Gym: the bridges on the gears | Sunyshore City, tile (860, 785) | 7 trainers on the way, up to level 44 |
| `09.08` The Beacon Badge: Volkner | Sunyshore City Gym Room 3, tile (10, 3) | Bibarel learns Waterfall<br>Battle: **Gym Leader Volkner**, up to level 49<br>Gets TM57, HM07 Waterfall, **Beacon Badge** |

<a id="chapter-10"></a>

## Chapter 10: Victory Road and the Pokémon League

| Checkpoint | Starts at | What it does |
|---|---|---|
| `10.01` Over the water of Route 223 | Sunyshore City, tile (860, 785) | 4 trainers on the way, up to level 44 |
| `10.02` Training in Victory Road for the Pokémon League | Pokémon League, tile (842, 599) | Trains in Victory Road 1F: Turtwig and Piplup to level 66, Chimchar to level 67 |
| `10.03` Victory Road: the boulders | Pokémon League, tile (842, 599) | 6 trainers on the way, up to level 49 |
| `10.04` Victory Road: the water | Victory Road 1F, tile (29, 41) | 5 trainers on the way, up to level 49<br>Gets Rare Candy |
| `10.05` The Pokémon League: the rival | Pokémon League, tile (847, 559) | Buys 20 Full Restores, 10 Revives, 10 Hyper Potions<br>Uses 2 Rare Candies on the starter<br>Battle: **the rival**, up to level 53 |
| `10.06` The Pokémon League: Aaron | Pokémon League North Pokémon Center, tile (10, 3) | Battle: **Aaron of the Elite Four**, up to level 57 |
| `10.07` The Pokémon League: Bertha | Pokémon League Aaron Room, tile (8, 6) | Uses Elixir on the starter<br>Battle: **Bertha of the Elite Four**, up to level 59 |
| `10.08` The Pokémon League: Flint | Pokémon League Bertha Room, tile (8, 6) | Uses Elixir on the starter<br>Battle: **Flint of the Elite Four**, up to level 61 |
| `10.09` The Pokémon League: Lucian | Pokémon League Flint Room, tile (8, 6) | Uses Max Elixir on the starter<br>Battle: **Lucian of the Elite Four**, up to level 63 |
| `10.10` The Pokémon League: Cynthia, and the Hall of Fame | Pokémon League Lucian Room, tile (8, 6) | Battle: **Champion Cynthia**, up to level 66<br>**The Hall of Fame** |
