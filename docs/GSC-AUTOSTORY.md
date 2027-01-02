# Pokémon Gold, Silver and Crystal Auto Story: the chapters

<!-- Made by gb_storygen write (SerialPrograms/Tools/GBStoryGen) from the stories in its Source/Spec_*.cpp. Do not edit by hand: change the story or the tool and run it again. -->

What the Auto Story does in each part of the story, from a new game to the Hall of Fame. It plays in the built-in mGBA emulator, with your own game file.

Each part is a **segment**: 10 to 40 minutes of play. The program reads the memory of the game, so it knows by itself what is done and what comes next: it can go on from any save. At the end of each segment it saves the game. After a battle that was lost it trains the first Pokémon of the team at the place in the last column, and tries again. Steps marked with a starter or a version are only done with that one.

**Experimental, and not tried with a real game yet.** Every place, person and condition of the stories is checked against the public disassemblies of the games, and the program has played each story from a new game to the Hall of Fame, with every starter, on a model of the game that is written after those disassemblies. A real game can still do something that the model does not.

## Before you start

1. Your own English game, as a `.gb` or `.gbc` file. AIPlaysAll does not include or download one.
2. Under **Games**, open the game, choose *Auto Story* and press **Everything on one page**. Under *Video Input*, pick *Built-in mGBA (experimental)* and choose that file. As the controller: *TCP: mGBA Link* with its default address. ([More about it](../mGBA/README.md).)
3. Press Start. Without a save it begins a new game; with one it goes on from there. *Start a new game* replaces the save on the cartridge: keep a copy of the `.sav` file next to your game if it matters to you.

## The chapters

- [Pokémon Gold and Silver](#gold_silver)
- [Pokémon Crystal](#crystal)

<a id="gold_silver"></a>

## Pokémon Gold and Silver

The first Pokémon fights nearly every battle and gets nearly all the experience. The others are only there for the HMs: Pidgey or Hoothoot (Fly), Bellsprout (Cut), Slowpoke (Surf and Strength) and the red Gyarados (Whirlpool and Waterfall). The sixth place is for the egg of Professor Elm's aide, without which nobody passes on Route 32.

Totodile is the easiest choice, since it learns Surf and Ice Punch itself. Cyndaquil has the fastest start. Chikorita is weak against the first gyms and trains a few levels more everywhere.

The wild Pokémon of Johto stay weak for a long time. The longest training parts are before Whitney, before Clair, in Victory Road and in Mt. Silver.

The story goes on after the Hall of Fame: the ship to Kanto, the eight badges there and Red on Mt. Silver. It can be stopped after every part.

- [Chapter 0: New Bark Town](#gold_silver-chapter-0) (3 segments, from `C0_01_STARTER`)
- [Chapter 1: Violet City](#gold_silver-chapter-1) (3 segments, from `C1_01_ROUTE_31`)
- [Chapter 2: Azalea Town](#gold_silver-chapter-2) (5 segments, from `C2_01_ROUTE_32`)
- [Chapter 3: Goldenrod City](#gold_silver-chapter-3) (5 segments, from `C3_01_ILEX_FOREST`)
- [Chapter 4: Ecruteak City](#gold_silver-chapter-4) (4 segments, from `C4_01_SUDOWOODO`)
- [Chapter 5: Olivine City and Cianwood City](#gold_silver-chapter-5) (6 segments, from `C5_01_OLIVINE`)
- [Chapter 6: Mahogany Town and Team Rocket](#gold_silver-chapter-6) (5 segments, from `C6_01_ROUTE_42`)
- [Chapter 7: The Radio Tower](#gold_silver-chapter-7) (3 segments, from `C7_01_FALSE_DIRECTOR`)
- [Chapter 8: Blackthorn City](#gold_silver-chapter-8) (4 segments, from `C8_01_ROUTE_44`)
- [Chapter 9: The Pokémon League](#gold_silver-chapter-9) (4 segments, from `C9_01_ROUTE_27`)
- [Chapter 10: The S.S. Aqua](#gold_silver-chapter-10) (3 segments, from `C10_01_TICKET`)
- [Chapter 11: Vermilion City and Saffron City](#gold_silver-chapter-11) (2 segments, from `C11_01_SURGE`)
- [Chapter 12: The Power Plant and Cerulean City](#gold_silver-chapter-12) (3 segments, from `C12_01_POWER_PLANT`)
- [Chapter 13: Celadon City and Fuchsia City](#gold_silver-chapter-13) (3 segments, from `C13_01_ERIKA`)
- [Chapter 14: The Snorlax and Pewter City](#gold_silver-chapter-14) (2 segments, from `C14_01_SNORLAX`)
- [Chapter 15: Cinnabar Island and Viridian City](#gold_silver-chapter-15) (3 segments, from `C15_01_CINNABAR`)
- [Chapter 16: Mt. Silver](#gold_silver-chapter-16) (6 segments, from `C16_01_OAK`)

<a id="gold_silver-chapter-0"></a>

### Chapter 0: New Bark Town

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C0_01_STARTER`: Choose the first Pokémon | The game begins in your room upstairs; Mom hands over the Pokegear on the way out. The first Pokémon does nearly all the fights of this story.<br>Listen to Professor Elm; Take Cyndaquil *(Cyndaquil)*; Take Totodile *(Totodile)*; Take Chikorita *(Chikorita)* | Route 29 |
| `C0_02_MR_POKEMON`: Fetch the egg from Mr. Pokémon | Professor Oak waits there too and gives the Pokédex; the team is healed.<br>Visit Mr. Pokémon's house on Route 30 | Route 29 |
| `C0_03_RIVAL`: Bring the egg to Professor Elm | The rival attacks at the east end of Cherrygrove City; the story goes on also when this battle is lost. In the lab a policeman asks for his name.<br>Train to level 7 on Route 30; Give the egg to Professor Elm | Route 30 |

<a id="gold_silver-chapter-1"></a>

### Chapter 1: Violet City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C1_01_ROUTE_31`: Catch two helpers on the way to Violet City | Professor Elm's aide gives five Poké Balls at the door of the lab. Pidgey (Hoothoot at night) will learn Fly, Bellsprout Cut; neither has to fight.<br>Buy Poké Ball, up to 10; Buy Potion, up to 3; Catch Pidgey or Hoothoot on Route 30; Catch Bellsprout on Route 31; Go to Violet City | Route 30 |
| `C1_02_SPROUT_TOWER`: Climb the Sprout Tower | The sages have weak Bellsprout: good training for the first gym. No cave of this story is so dark that Flash is needed.<br>Train to level 9 on Route 31 *(Chikorita and Cyndaquil)*; Train to level 10 on Route 31 *(Totodile)*; The elder (HM05 Flash) | Route 31 |
| `C1_03_FALKNER`: Defeat Falkner (Zephyr Badge) | Pidgey at level 7 and Pidgeotto at level 9. Chikorita is weak against them and trains longer.<br>Buy Potion, up to 5; Train to level 12 on Route 31 *(Cyndaquil and Totodile)*; Train to level 14 on Route 31 *(Chikorita)*; Falkner | Route 31 |

<a id="gold_silver-chapter-2"></a>

### Chapter 2: Azalea Town

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C2_01_ROUTE_32`: Take the egg and go down Route 32 | The man on Route 32 only lets you pass once you carry the egg, so one place in the team has to be free. Say no to the seller of the SlowpokeTail.<br>Take the egg from Professor Elm's aide; Teach Mud Slap (if it can); Ask for the Miracle Seed *(Chikorita)* (if it can); Down Route 32 to the Pokémon Center; Take the Old Rod | Route 32 |
| `C2_02_UNION_CAVE`: Through the Union Cave to Azalea Town | Go to Azalea Town | Union Cave 1F |
| `C2_03_SLOWPOKE_WELL`: Drive Team Rocket out of the Slowpoke Well | Buy Potion, up to 6; Tell Kurt about the Slowpoke; The last one of Team Rocket | Route 33 |
| `C2_04_SLOWPOKE`: Catch a Slowpoke | It will learn Surf and Strength. In the well about one of seven wild Pokémon is a Slowpoke, the others are Zubat.<br>Buy Poké Ball, up to 8; Catch Slowpoke in Slowpoke Well B1F | Route 33 |
| `C2_05_BUGSY`: Defeat Bugsy (Hive Badge) | Scyther at level 16 is the hard one. The wild Pokémon around are at level 5 to 8, so the training takes a while, above all with Chikorita.<br>Train to level 16 on Route 33 *(Cyndaquil)*; Train to level 17 in Union Cave 1F *(Totodile)*; Train to level 20 in Union Cave 1F *(Chikorita)*; Buy Super Potion, up to 3; Bugsy | Route 33 |

<a id="gold_silver-chapter-3"></a>

### Chapter 3: Goldenrod City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C3_01_ILEX_FOREST`: Beat the rival and bring back the Farfetch'd (HM01 Cut) | The bird flees from the side on which you stand. The steps lead it back to its owner in three moves.<br>The rival at the west end of Azalea Town; Drive the Farfetch'd; North of the Farfetch'd; Right of the Farfetch'd; Get HM01 from the charcoal maker | Route 33 |
| `C3_02_ROUTE_34`: Cut the tree and go on to Goldenrod City | Cut works outside of battles with Bugsy's badge.<br>Teach Cut; Get TM02 (Headbutt); Teach Headbutt (if it can); Go to Goldenrod City | Route 34 |
| `C3_03_GOLDENROD`: The Radio Card and the Bicycle | The quiz in the Radio Tower: yes, yes, no, yes, no. The radio wakes a Snorlax in Kanto much later.<br>The radio quiz (Radio Card); Borrow the Bicycle | Route 34 |
| `C3_04_WHITNEY`: Defeat Whitney (Plain Badge) | Her Miltank (level 20) is the hardest Pokémon of the first gyms. The training on Route 34 takes about half an hour.<br>Train to level 22 on Route 34 *(Cyndaquil and Totodile)*; Train to level 24 on Route 34 *(Chikorita)*; Buy Super Potion, up to 6; Whitney; Leave her alone for a moment; Ask for the badge | Route 34 |
| `C3_05_SQUIRTBOTTLE`: Get the SquirtBottle | Buy TM Ice Punch *(Totodile)* (if it can); Teach Ice Punch *(Totodile)* (if it can); The flower shop's SquirtBottle | Route 35 |

<a id="gold_silver-chapter-4"></a>

### Chapter 4: Ecruteak City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C4_01_SUDOWOODO`: Clear the way at the strange tree | The tree is a Sudowoodo at level 20. Behind it Route 37 leads north to Ecruteak City.<br>Water the strange tree (Sudowoodo); Go to Ecruteak City | Route 35 |
| `C4_02_KIMONO_GIRLS`: Beat the kimono girls (HM03 Surf) | Five battles against the five evolutions of Eevee, each at level 17.<br>Buy Super Potion, up to 6; Naoko; Sayo; Zuki; Kuni; Miki; Get HM03 from the gentleman | Route 38 |
| `C4_03_BURNED_TOWER`: The rival and the three beasts in the Burned Tower | The rival attacks at the door. The three beasts in the cellar lie behind rocks that only Rock Smash breaks, and nothing of the story waits for them: they sleep on.<br>Teach Surf *(Totodile)*; Teach Surf *(Chikorita and Cyndaquil)*; The rival | Route 38 |
| `C4_04_MORTY`: Defeat Morty (Fog Badge) | Ghosts up to Gengar at level 25: Normal moves do nothing to them. A wrong step in the dark of the gym leads back to the entrance. With this badge Surf works outside of battles.<br>Train to level 26 on Route 38 *(Cyndaquil and Totodile)*; Train to level 29 on Route 38 *(Chikorita)*; Buy Super Potion, up to 8; Morty | Route 38 |

<a id="gold_silver-chapter-5"></a>

### Chapter 5: Olivine City and Cianwood City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C5_01_OLIVINE`: Go to Olivine City (HM04 Strength) | Over Route 38 and Route 39. The rival is in Olivine City too, but does not fight.<br>Go to Olivine City; Get HM04 from the sailor in the cafe | Route 38 |
| `C5_02_LIGHTHOUSE`: Climb the lighthouse to Jasmine | Jasmine does not fight in her gym before her Ampharos is well again. Some floors are reached only through a hole of the floor above.<br>Teach Strength; Buy Super Potion, up to 8; Jasmine and the sick Ampharos | Route 39 |
| `C5_03_CIANWOOD`: Surf to Cianwood City for the medicine | Route 40 and Route 41 are full of swimmers who fight.<br>Train to level 28 on Route 39 *(Cyndaquil and Totodile)*; Train to level 30 on Route 39 *(Chikorita)*; Go to Cianwood City; The pharmacist's SecretPotion | Route 39 |
| `C5_04_CHUCK`: Defeat Chuck (Storm Badge, HM02 Fly) | Three boulders close the way to Chuck, whose Poliwrath is at level 30.<br>Buy Hyper Potion, up to 5; Push the left boulder up; Push the right boulder up; Push the middle boulder aside; Chuck; Get HM02 from Chuck's wife | Route 39 |
| `C5_05_MEDICINE`: Bring the medicine to Jasmine | Teach Fly; Teach Dynamicpunch *(Cyndaquil and Totodile)* (if it can); Fly to Olivine City; Give Jasmine the SecretPotion | Route 39 |
| `C5_06_JASMINE`: Defeat Jasmine (Mineral Badge) | Two Magnemite and a Steelix at level 35: Fire and Water are strong, Chikorita has a hard time.<br>Train to level 32 on Route 39 *(Cyndaquil and Totodile)*; Train to level 34 on Route 39 *(Chikorita)*; Buy Hyper Potion, up to 5; Jasmine | Route 39 |

<a id="gold_silver-chapter-6"></a>

### Chapter 6: Mahogany Town and Team Rocket

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C6_01_ROUTE_42`: Go to Mahogany Town | Route 42 crosses water three times. The Great Balls are for the red Gyarados.<br>Teach Iron Tail (if it can); Fly to Ecruteak City; Buy Great Ball, up to 12; Go to Mahogany Town | Route 38 |
| `C6_02_RED_GYARADOS`: Catch the red Gyarados in the Lake of Rage | It is at level 30 and learns the last two HMs, Whirlpool and Waterfall; it needs a free place in the team. Team Rocket's toll at the gate of Route 43 can be avoided through the grass on its left.<br>Past the gate through the grass; The red Gyarados; Promise Lance to help | Route 43 |
| `C6_03_PASSWORDS`: The passwords of Team Rocket's base | The statues are cameras: each one that sees you calls two of Team Rocket, which is good training.<br>Fly to Mahogany Town; Lance finds the stairs in the shop; Lance heals the team; The first password; The second password; Open the boss's door; Up to the open door; The false boss; The Murkrow's password | Route 43 |
| `C6_04_TRANSMITTER`: Stop the transmitter (HM06 Whirlpool) | Three Electrode at level 23 drive the machine; they like to blow themselves up. Lance gives the HM when all three are beaten.<br>Open the door to the transmitter; Up to the open door; The executive; The first Electrode; The second Electrode; The third Electrode | Route 43 |
| `C6_05_PRYCE`: Defeat Pryce (Glacier Badge) | The floor of the gym is ice: you slide until something stops you. Afterwards Professor Elm calls about the Radio Tower.<br>Teach Whirlpool; Train to level 33 on Route 43 *(Cyndaquil and Totodile)*; Train to level 35 on Route 43 *(Chikorita)*; Pryce | Route 43 |

<a id="gold_silver-chapter-7"></a>

### Chapter 7: The Radio Tower

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C7_01_FALSE_DIRECTOR`: The false director in the Radio Tower | Team Rocket holds the tower since you have seven badges.<br>Fly to Goldenrod City; Buy Revive, up to 3; Buy Super Potion, up to 12; The false director (Basement Key) | Route 38 |
| `C7_02_SWITCHES`: The doors under Goldenrod City (Card Key) | Switch 3, then 2, then 1 opens the way through the shutters. The rival waits in front of them.<br>Open the locked door with the Basement Key; The rival; Turn on switch 3; Turn on switch 2; Turn on switch 1; The real director (Card Key) | Route 38 |
| `C7_03_RADIO_TOWER`: Free the Radio Tower | The director thanks you with a wing: the Rainbow Wing in Gold, the Silver Wing in Silver. It leads to Ho-Oh or Lugia, which this story leaves alone.<br>The emergency switch for the way back; Buy Super Potion, up to 12; Open the shutter with the Card Key; Up to the open shutter; The last executives | Route 38 |

<a id="gold_silver-chapter-8"></a>

### Chapter 8: Blackthorn City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C8_01_ROUTE_44`: Route 44 and the Ice Path (HM07 Waterfall) | East of Mahogany Town the way is free now. The HM lies on the ice behind the entrance of the Ice Path.<br>Buy TM Thunderpunch *(Cyndaquil)* (if it can); Teach Thunderpunch *(Cyndaquil)* (if it can); Fly to Mahogany Town; Pick up HM07 | Route 43 |
| `C8_02_ICE_PATH`: Push the four boulders of the Ice Path | Each boulder falls through a hole of its own and stops you on the ice below, so that the stairs come within reach.<br>Teach Waterfall; The first boulder down; The second boulder down; The third boulder down; The fourth boulder down; Go to Blackthorn City | Route 43 |
| `C8_03_CLAIR`: Defeat Clair | Boulders that fall from the upper floor bridge the lava. Three Dragonair at level 37 and a Kingdra at level 40: training against the wild Pokémon of the Ice Path (level 21 to 24) takes half an hour or more. She keeps the badge back.<br>Train to level 40 in Ice Path 1F *(Totodile)*; Train to level 42 in Ice Path 1F *(Cyndaquil)*; Train to level 43 in Ice Path 1F *(Chikorita)*; Buy Hyper Potion, up to 8; Buy Revive, up to 3; Push the boulder in the south aside; Drop a boulder into the lava; Push the boulder in the north aside; Drop another boulder into the lava; Clair | Ice Path 1F |
| `C8_04_DRAGONS_DEN`: The Dragon's Den (Rising Badge) | When you take the Dragon Fang that lies in the den, Clair comes and hands over the badge.<br>Take the Dragon Fang | Ice Path 1F |

<a id="gold_silver-chapter-9"></a>

### Chapter 9: The Pokémon League

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C9_01_ROUTE_27`: Over the sea to Route 26 (Master Ball) | East of New Bark Town with Surf, and up the falls in the Tohjo Falls. The woman in the house on Route 26 heals the team.<br>Buy Hyper Potion, up to 10; Fly to Cherrygrove City; Go to Cherrygrove Pokémon Center 1F; Get the Master Ball from Professor Elm; Rest in the house on Route 26; The last trainer before Victory Road | Route 27 |
| `C9_02_VICTORY_ROAD`: Through Victory Road | The gate counts eight badges. The rival waits shortly before the way out.<br>Rest in the house on Route 26; Pick up TM26 (Earthquake); Teach Earthquake (if it can); Pick up a Full Restore (if it can); Past the rival to the Indigo Plateau | Victory Road |
| `C9_03_TRAINING`: Train for the Elite Four | The wild Pokémon of Victory Road are at level 32 to 40. This takes up to half an hour.<br>Train to level 48 in Victory Road | Victory Road |
| `C9_04_LEAGUE`: Defeat the Elite Four and Lance | Five battles in a row without a Pokémon Center, up to Lance's Dragonite at level 50. All the money goes into Full Restores and Revives. After the credits the game goes on in New Bark Town.<br>Train to level 50 in Victory Road *(Totodile)*; Train to level 52 in Victory Road *(Cyndaquil)*; Train to level 54 in Victory Road *(Chikorita)*; Buy Full Restore, up to 8; Buy Revive, up to 4; Buy Full Restore, up to 15; Buy Hyper Potion, up to 10; Will; Koga; Bruno; Karen; Lance; Go to Hall of Fame | Victory Road |

<a id="gold_silver-chapter-10"></a>

### Chapter 10: The S.S. Aqua

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C10_01_TICKET`: Get the S.S. Ticket | Fly to New Bark Town; Get the ticket from Professor Elm | Route 27 |
| `C10_02_FAST_SHIP`: Board the ship and find the lazy sailor | The first trip goes on any day. An old man on board has lost his granddaughter, and a sailor bars the way to her until his lazy friend is back at work. The bed in your cabin heals the team.<br>Fly to Olivine City; Go on board; The sailor in the way below deck; Hear about his lazy friend; The lazy sailor in his cabin | Route 39 |
| `C10_03_CAPTAIN`: Find the girl and land in Vermilion City | The girl in the captain's cabin; Go off board; Go to Vermilion City | Route 11 |

<a id="gold_silver-chapter-11"></a>

### Chapter 11: Vermilion City and Saffron City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C11_01_SURGE`: Defeat Lt. Surge (Thunder Badge) | Electric Pokémon up to level 46; Earthquake is the answer. The trash cans do not matter this time.<br>Buy Hyper Potion, up to 12; Lt. Surge | Route 11 |
| `C11_02_SABRINA`: Defeat Sabrina (Marsh Badge) | Warp panels join the rooms of the gym. Alakazam is at level 48.<br>Go to Saffron City; Buy Hyper Potion, up to 12; Sabrina | Route 8 |

<a id="gold_silver-chapter-12"></a>

### Chapter 12: The Power Plant and Cerulean City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C12_01_POWER_PLANT`: Ask at the Power Plant | Over Route 9 and down the river with Surf. Without the part no train runs and no radio plays in Kanto.<br>Go to Cerulean City; The manager misses a machine part | Route 9 |
| `C12_02_MACHINE_PART`: Bring back the stolen machine part | The thief runs from the gym to the bridge of Route 24 and tells where he hid it.<br>Team Rocket in the gym; The thief on Route 24; The machine part in the gym's water; Give the part back | Route 9 |
| `C12_03_MISTY`: Defeat Misty (Cascade Badge) | She is out for a walk and goes back to her gym when you find her. Starmie is at level 47.<br>Fly to Cerulean City; Misty at the cape on Route 25; Misty | Route 9 |

<a id="gold_silver-chapter-13"></a>

### Chapter 13: Celadon City and Fuchsia City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C13_01_ERIKA`: Defeat Erika (Rainbow Badge) | Grass Pokémon up to level 46.<br>Fly to Saffron City; Go to Celadon City; Buy Max Potion, up to 8; Erika | Route 8 |
| `C13_02_ROUTE_12`: Over Lavender Town down the coast to Fuchsia City | Routes 12 to 15, with many trainers on the way.<br>Fly to Saffron City; Go to Lavender Town; Go to Fuchsia City | Route 14 |
| `C13_03_JANINE`: Defeat Janine (Soul Badge) | The trainers of the gym are dressed up as Janine; the real one stands behind the invisible walls.<br>Janine | Route 15 |

<a id="gold_silver-chapter-14"></a>

### Chapter 14: The Snorlax and Pewter City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C14_01_SNORLAX`: Wake the Snorlax with the radio | The Snorlax sleeps in front of Diglett's Cave. The director in Lavender Town gives the card once the Power Plant runs again; the Pokegear has to play the Poké Flute's station (20.0) in front of the Snorlax, which is at level 50.<br>Fly to Lavender Town; Get the EXPN Card in Lavender's Radio Tower; Fly to Vermilion City; Tune the radio to the Poké Flute; Snorlax | Route 11 |
| `C14_02_BROCK`: Defeat Brock (Boulder Badge) | Through Diglett's Cave to Route 2, where a tree has to be cut.<br>Go to Pewter City; Brock | Diglett's Cave |

<a id="gold_silver-chapter-15"></a>

### Chapter 15: Cinnabar Island and Viridian City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C15_01_CINNABAR`: Find Blue on Cinnabar Island | Down Route 21 with Surf. The volcano has buried the town; only a Pokémon Center is left.<br>Go to Viridian City; Go to Pallet Town; Go to Cinnabar Island; Blue goes back to his gym | Route 21 |
| `C15_02_BLAINE`: Defeat Blaine (Volcano Badge) | His gym is in a cave of the Seafoam Islands, east of Cinnabar Island. Rapidash is at level 50.<br>Blaine | Route 21 |
| `C15_03_BLUE`: Defeat Blue (Earth Badge) | The strongest leader: six Pokémon at level 54 to 58.<br>Train to level 57 on Route 21; Fly to Viridian City; Buy Hyper Potion, up to 12; Buy Revive, up to 4; Blue | Route 21 |

<a id="gold_silver-chapter-16"></a>

### Chapter 16: Mt. Silver

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C16_01_OAK`: Show Professor Oak all sixteen badges | Fly to Pallet Town; Professor Oak opens the way to Mt. Silver | Route 21 |
| `C16_02_ROUTE_28`: Buy Full Restores and go to Mt. Silver | Back through Victory Road to the gate, and west over Route 28. A Pokémon Center stands at the foot of the mountain.<br>Fly to the Indigo Plateau; Buy Full Restore, up to 12; Buy Revive, up to 6; Buy Full Restore, up to 30; Go to Silver Cave Outside | Route 28 |
| `C16_03_TRAINING`: Train in Mt. Silver to level 62 | The wild Pokémon in Mt. Silver are at level 42 to 48. This is slow: about half an hour or more for four levels.<br>Train to level 62 in Silver Cave Room 1 | Silver Cave Room 1 |
| `C16_04_TRAINING`: Train in Mt. Silver to level 66 | The wild Pokémon in Mt. Silver are at level 42 to 48. This is slow: about half an hour or more for four levels.<br>Train to level 66 in Silver Cave Room 1 | Silver Cave Room 1 |
| `C16_05_TRAINING`: Train in Mt. Silver to level 70 | The wild Pokémon in Mt. Silver are at level 42 to 48. This is slow: about half an hour or more for four levels.<br>Train to level 70 in Silver Cave Room 1 | Silver Cave Room 1 |
| `C16_06_RED`: Defeat Red | The last battle: six Pokémon at level 73 to 81. After it the credits run once more.<br>Train to level 72 in Silver Cave Room 1; Red | Silver Cave Room 1 |

<a id="crystal"></a>

## Pokémon Crystal

The first Pokémon fights nearly every battle and gets nearly all the experience. The others are only there for the HMs: Pidgey or Hoothoot (Fly), Bellsprout (Cut), Slowpoke (Surf and Strength) and the red Gyarados (Whirlpool and Waterfall). The sixth place is for the egg of Professor Elm's aide, without which nobody passes on Route 32.

Totodile is the easiest choice, since it learns Surf and Ice Punch itself. Cyndaquil has the fastest start. Chikorita is weak against the first gyms and trains a few levels more everywhere.

The wild Pokémon of Johto stay weak for a long time. The longest training parts are before Whitney, before Clair, in Victory Road and in Mt. Silver.

The story goes on after the Hall of Fame: the ship to Kanto, the eight badges there and Red on Mt. Silver. It can be stopped after every part.

- [Chapter 0: New Bark Town](#crystal-chapter-0) (3 segments, from `C0_01_STARTER`)
- [Chapter 1: Violet City](#crystal-chapter-1) (3 segments, from `C1_01_ROUTE_31`)
- [Chapter 2: Azalea Town](#crystal-chapter-2) (5 segments, from `C2_01_ROUTE_32`)
- [Chapter 3: Goldenrod City](#crystal-chapter-3) (5 segments, from `C3_01_ILEX_FOREST`)
- [Chapter 4: Ecruteak City](#crystal-chapter-4) (4 segments, from `C4_01_SUDOWOODO`)
- [Chapter 5: Olivine City and Cianwood City](#crystal-chapter-5) (6 segments, from `C5_01_OLIVINE`)
- [Chapter 6: Mahogany Town and Team Rocket](#crystal-chapter-6) (5 segments, from `C6_01_ROUTE_42`)
- [Chapter 7: The Radio Tower](#crystal-chapter-7) (3 segments, from `C7_01_FALSE_DIRECTOR`)
- [Chapter 8: Blackthorn City](#crystal-chapter-8) (4 segments, from `C8_01_ROUTE_44`)
- [Chapter 9: The Pokémon League](#crystal-chapter-9) (4 segments, from `C9_01_ROUTE_27`)
- [Chapter 10: The S.S. Aqua](#crystal-chapter-10) (3 segments, from `C10_01_TICKET`)
- [Chapter 11: Vermilion City and Saffron City](#crystal-chapter-11) (2 segments, from `C11_01_SURGE`)
- [Chapter 12: The Power Plant and Cerulean City](#crystal-chapter-12) (3 segments, from `C12_01_POWER_PLANT`)
- [Chapter 13: Celadon City and Fuchsia City](#crystal-chapter-13) (3 segments, from `C13_01_ERIKA`)
- [Chapter 14: The Snorlax and Pewter City](#crystal-chapter-14) (2 segments, from `C14_01_SNORLAX`)
- [Chapter 15: Cinnabar Island and Viridian City](#crystal-chapter-15) (3 segments, from `C15_01_CINNABAR`)
- [Chapter 16: Mt. Silver](#crystal-chapter-16) (6 segments, from `C16_01_OAK`)

<a id="crystal-chapter-0"></a>

### Chapter 0: New Bark Town

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C0_01_STARTER`: Choose the first Pokémon | The game begins in your room upstairs; Mom hands over the Pokegear on the way out. The first Pokémon does nearly all the fights of this story.<br>Listen to Professor Elm and say yes; Take Cyndaquil *(Cyndaquil)*; Take Totodile *(Totodile)*; Take Chikorita *(Chikorita)* | Route 29 |
| `C0_02_MR_POKEMON`: Fetch the egg from Mr. Pokémon | Professor Oak waits there too and gives the Pokédex; the team is healed.<br>Visit Mr. Pokémon's house on Route 30 | Route 29 |
| `C0_03_RIVAL`: Bring the egg to Professor Elm | The rival attacks at the east end of Cherrygrove City; the story goes on also when this battle is lost. In the lab a policeman asks for his name.<br>Train to level 7 on Route 30; Give the egg to Professor Elm | Route 30 |

<a id="crystal-chapter-1"></a>

### Chapter 1: Violet City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C1_01_ROUTE_31`: Catch two helpers on the way to Violet City | Professor Elm's aide gives five Poké Balls at the door of the lab. Pidgey (Hoothoot at night) will learn Fly, Bellsprout Cut; neither has to fight.<br>Buy Poké Ball, up to 10; Buy Potion, up to 3; Catch Pidgey or Hoothoot on Route 30; Catch Bellsprout on Route 31; Go to Violet City | Route 30 |
| `C1_02_SPROUT_TOWER`: Climb the Sprout Tower | The sages have weak Bellsprout: good training for the first gym. No cave of this story is so dark that Flash is needed.<br>Train to level 9 on Route 31 *(Chikorita and Cyndaquil)*; Train to level 10 on Route 31 *(Totodile)*; The elder (HM05 Flash) | Route 31 |
| `C1_03_FALKNER`: Defeat Falkner (Zephyr Badge) | Pidgey at level 7 and Pidgeotto at level 9. Chikorita is weak against them and trains longer.<br>Buy Potion, up to 5; Train to level 12 on Route 31 *(Cyndaquil and Totodile)*; Train to level 14 on Route 31 *(Chikorita)*; Falkner | Route 31 |

<a id="crystal-chapter-2"></a>

### Chapter 2: Azalea Town

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C2_01_ROUTE_32`: Take the egg and go down Route 32 | The man on Route 32 only lets you pass once you carry the egg, so one place in the team has to be free. Say no to the seller of the SlowpokeTail.<br>Take the egg from Professor Elm's aide; Teach Mud Slap (if it can); Ask for the Miracle Seed *(Chikorita)* (if it can); Down Route 32 to the Pokémon Center; Take the Old Rod | Route 32 |
| `C2_02_UNION_CAVE`: Through the Union Cave to Azalea Town | Go to Azalea Town | Union Cave 1F |
| `C2_03_SLOWPOKE_WELL`: Drive Team Rocket out of the Slowpoke Well | Buy Potion, up to 6; Tell Kurt about the Slowpoke; The last one of Team Rocket | Route 33 |
| `C2_04_SLOWPOKE`: Catch a Slowpoke | It will learn Surf and Strength. In the well about one of seven wild Pokémon is a Slowpoke, the others are Zubat.<br>Buy Poké Ball, up to 8; Catch Slowpoke in Slowpoke Well B1F | Route 33 |
| `C2_05_BUGSY`: Defeat Bugsy (Hive Badge) | Scyther at level 16 is the hard one. The wild Pokémon around are at level 5 to 8, so the training takes a while, above all with Chikorita.<br>Train to level 16 on Route 33 *(Cyndaquil)*; Train to level 17 in Union Cave 1F *(Totodile)*; Train to level 20 in Union Cave 1F *(Chikorita)*; Buy Super Potion, up to 3; Bugsy | Route 33 |

<a id="crystal-chapter-3"></a>

### Chapter 3: Goldenrod City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C3_01_ILEX_FOREST`: Beat the rival and bring back the Farfetch'd (HM01 Cut) | The bird flees from the side on which you stand. The steps lead it back to its owner in three moves.<br>The rival at the west end of Azalea Town; Drive the Farfetch'd; North of the Farfetch'd; Right of the Farfetch'd; Get HM01 from the charcoal maker | Route 33 |
| `C3_02_ROUTE_34`: Cut the tree and go on to Goldenrod City | Cut works outside of battles with Bugsy's badge.<br>Teach Cut; Get TM02 (Headbutt); Teach Headbutt (if it can); Go to Goldenrod City | Route 34 |
| `C3_03_GOLDENROD`: The Radio Card and the Bicycle | The quiz in the Radio Tower: yes, yes, no, yes, no. The radio wakes a Snorlax in Kanto much later.<br>The radio quiz (Radio Card); Borrow the Bicycle | Route 34 |
| `C3_04_WHITNEY`: Defeat Whitney (Plain Badge) | Her Miltank (level 20) is the hardest Pokémon of the first gyms. The training on Route 34 takes about half an hour.<br>Train to level 22 on Route 34 *(Cyndaquil and Totodile)*; Train to level 24 on Route 34 *(Chikorita)*; Buy Super Potion, up to 6; Whitney; Leave her alone for a moment; Ask for the badge | Route 34 |
| `C3_05_SQUIRTBOTTLE`: Get the SquirtBottle | Floria stands at the strange tree on Route 36 first. Only when you have talked to her there and in the flower shop, her sister lends the bottle.<br>Buy TM Ice Punch *(Totodile)* (if it can); Teach Ice Punch *(Totodile)* (if it can); Floria at the strange tree on Route 36; Floria in the flower shop; The flower shop's SquirtBottle | Route 35 |

<a id="crystal-chapter-4"></a>

### Chapter 4: Ecruteak City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C4_01_SUDOWOODO`: Clear the way at the strange tree | The tree is a Sudowoodo at level 20. Behind it Route 37 leads north to Ecruteak City.<br>Water the strange tree (Sudowoodo); Go to Ecruteak City | Route 35 |
| `C4_02_KIMONO_GIRLS`: Beat the kimono girls (HM03 Surf) | Five battles against the five evolutions of Eevee, each at level 17.<br>Buy Super Potion, up to 6; Naoko; Sayo; Zuki; Kuni; Miki; Get HM03 from the gentleman | Route 38 |
| `C4_03_BURNED_TOWER`: The rival and the three beasts in the Burned Tower | Eusine tells about Suicune, the rival attacks, and the floor gives way. The gym opens only after the beasts are awake.<br>Teach Surf *(Totodile)*; Teach Surf *(Chikorita and Cyndaquil)*; The rival; Wake the three beasts; Eusine, who stands in the way out | Route 38 |
| `C4_04_MORTY`: Defeat Morty (Fog Badge) | Ghosts up to Gengar at level 25: Normal moves do nothing to them. A wrong step in the dark of the gym leads back to the entrance. With this badge Surf works outside of battles.<br>Train to level 26 on Route 38 *(Cyndaquil and Totodile)*; Train to level 29 on Route 38 *(Chikorita)*; Buy Super Potion, up to 8; Morty | Route 38 |

<a id="crystal-chapter-5"></a>

### Chapter 5: Olivine City and Cianwood City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C5_01_OLIVINE`: Go to Olivine City (HM04 Strength) | Over Route 38 and Route 39. The rival is in Olivine City too, but does not fight.<br>Go to Olivine City; Get HM04 from the sailor in the cafe | Route 38 |
| `C5_02_LIGHTHOUSE`: Climb the lighthouse to Jasmine | Jasmine does not fight in her gym before her Ampharos is well again. Some floors are reached only through a hole of the floor above.<br>Teach Strength; Buy Super Potion, up to 8; Jasmine and the sick Ampharos | Route 39 |
| `C5_03_CIANWOOD`: Surf to Cianwood City for the medicine | Route 40 and Route 41 are full of swimmers who fight.<br>Train to level 28 on Route 39 *(Cyndaquil and Totodile)*; Train to level 30 on Route 39 *(Chikorita)*; Go to Cianwood City; The pharmacist's SecretPotion | Route 39 |
| `C5_04_CHUCK`: Defeat Chuck (Storm Badge, HM02 Fly) | Three boulders close the way to Chuck, whose Poliwrath is at level 30. Suicune shows itself in the north of the city, and Eusine fights whoever walks up to it.<br>Buy Hyper Potion, up to 5; Push the left boulder up; Push the right boulder up; Push the middle boulder aside; Chuck; Get HM02 from Chuck's wife | Route 39 |
| `C5_05_MEDICINE`: Bring the medicine to Jasmine | Teach Fly; Teach Dynamicpunch *(Cyndaquil and Totodile)* (if it can); Fly to Olivine City; Give Jasmine the SecretPotion | Route 39 |
| `C5_06_JASMINE`: Defeat Jasmine (Mineral Badge) | Two Magnemite and a Steelix at level 35: Fire and Water are strong, Chikorita has a hard time.<br>Train to level 32 on Route 39 *(Cyndaquil and Totodile)*; Train to level 34 on Route 39 *(Chikorita)*; Buy Hyper Potion, up to 5; Jasmine | Route 39 |

<a id="crystal-chapter-6"></a>

### Chapter 6: Mahogany Town and Team Rocket

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C6_01_ROUTE_42`: Go to Mahogany Town | Route 42 crosses water three times. The Great Balls are for the red Gyarados.<br>Teach Iron Tail (if it can); Fly to Ecruteak City; Buy Great Ball, up to 12; Go to Mahogany Town | Route 38 |
| `C6_02_RED_GYARADOS`: Catch the red Gyarados in the Lake of Rage | It is at level 30 and learns the last two HMs, Whirlpool and Waterfall; it needs a free place in the team. Team Rocket's toll at the gate of Route 43 can be avoided through the grass on its left.<br>Past the gate through the grass; The red Gyarados; Promise Lance to help | Route 43 |
| `C6_03_PASSWORDS`: The passwords of Team Rocket's base | The statues are cameras: each one that sees you calls two of Team Rocket, which is good training.<br>Fly to Mahogany Town; Lance finds the stairs in the shop; Lance heals the team; The first password; The second password; Open the boss's door; Up to the open door; The false boss; The Murkrow's password | Route 43 |
| `C6_04_TRANSMITTER`: Stop the transmitter (HM06 Whirlpool) | Three Electrode at level 23 drive the machine; they like to blow themselves up. Lance gives the HM when all three are beaten.<br>Open the door to the transmitter; Up to the open door; The executive; The first Electrode; The second Electrode; The third Electrode | Route 43 |
| `C6_05_PRYCE`: Defeat Pryce (Glacier Badge) | The floor of the gym is ice: you slide until something stops you. Afterwards Professor Elm calls about the Radio Tower.<br>Teach Whirlpool; Train to level 33 on Route 43 *(Cyndaquil and Totodile)*; Train to level 35 on Route 43 *(Chikorita)*; Pryce | Route 43 |

<a id="crystal-chapter-7"></a>

### Chapter 7: The Radio Tower

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C7_01_FALSE_DIRECTOR`: The false director in the Radio Tower | Team Rocket holds the tower since you have seven badges.<br>Fly to Goldenrod City; Buy Revive, up to 3; Buy Super Potion, up to 12; The false director (Basement Key) | Route 38 |
| `C7_02_SWITCHES`: The doors under Goldenrod City (Card Key) | Switch 3, then 2, then 1 opens the way through the shutters. The rival waits in front of them.<br>Open the locked door with the Basement Key; The rival; Turn on switch 3; Turn on switch 2; Turn on switch 1; The real director (Card Key) | Route 38 |
| `C7_03_RADIO_TOWER`: Free the Radio Tower | The director thanks you with the Clear Bell. It leads to Suicune, which this story leaves alone.<br>The emergency switch for the way back; Buy Super Potion, up to 12; Open the shutter with the Card Key; Up to the open shutter; The last executives | Route 38 |

<a id="crystal-chapter-8"></a>

### Chapter 8: Blackthorn City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C8_01_ROUTE_44`: Route 44 and the Ice Path (HM07 Waterfall) | East of Mahogany Town the way is free now. The HM lies on the ice behind the entrance of the Ice Path.<br>Buy TM Thunderpunch *(Cyndaquil)* (if it can); Teach Thunderpunch *(Cyndaquil)* (if it can); Fly to Mahogany Town; Pick up HM07 | Route 43 |
| `C8_02_ICE_PATH`: Push the four boulders of the Ice Path | Each boulder falls through a hole of its own and stops you on the ice below, so that the stairs come within reach.<br>Teach Waterfall; The first boulder down; The second boulder down; The third boulder down; The fourth boulder down; Go to Blackthorn City | Route 43 |
| `C8_03_CLAIR`: Defeat Clair | Boulders that fall from the upper floor bridge the lava. Three Dragonair at level 37 and a Kingdra at level 40: training against the wild Pokémon of the Ice Path (level 21 to 24) takes half an hour or more. She keeps the badge back.<br>Train to level 40 in Ice Path 1F *(Totodile)*; Train to level 42 in Ice Path 1F *(Cyndaquil)*; Train to level 43 in Ice Path 1F *(Chikorita)*; Buy Hyper Potion, up to 8; Buy Revive, up to 3; Push the boulder in the south aside; Drop a boulder into the lava; Push the boulder in the north aside; Drop another boulder into the lava; Clair | Ice Path 1F |
| `C8_04_DRAGONS_DEN`: The Dragon's Den (Rising Badge) | Behind the whirlpool stands the Dragon Shrine. The elder's questions: pal, strategy, tough person, love, both. Then Clair hands over the badge.<br>Answer the elder's five questions | Ice Path 1F |

<a id="crystal-chapter-9"></a>

### Chapter 9: The Pokémon League

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C9_01_ROUTE_27`: Over the sea to Route 26 (Master Ball) | East of New Bark Town with Surf, and up the falls in the Tohjo Falls. The woman in the house on Route 26 heals the team.<br>Buy Hyper Potion, up to 10; Fly to Cherrygrove City; Go to Cherrygrove Pokémon Center 1F; Get the Master Ball from Professor Elm; Rest in the house on Route 26; The last trainer before Victory Road | Route 27 |
| `C9_02_VICTORY_ROAD`: Through Victory Road | The gate counts eight badges. The rival waits shortly before the way out.<br>Rest in the house on Route 26; Pick up TM26 (Earthquake); Teach Earthquake (if it can); Pick up a Full Restore (if it can); Past the rival to the Indigo Plateau | Victory Road |
| `C9_03_TRAINING`: Train for the Elite Four | The wild Pokémon of Victory Road are at level 32 to 40. This takes up to half an hour.<br>Train to level 48 in Victory Road | Victory Road |
| `C9_04_LEAGUE`: Defeat the Elite Four and Lance | Five battles in a row without a Pokémon Center, up to Lance's Dragonite at level 50. All the money goes into Full Restores and Revives. After the credits the game goes on in New Bark Town.<br>Train to level 50 in Victory Road *(Totodile)*; Train to level 52 in Victory Road *(Cyndaquil)*; Train to level 54 in Victory Road *(Chikorita)*; Buy Full Restore, up to 8; Buy Revive, up to 4; Buy Full Restore, up to 15; Buy Hyper Potion, up to 10; Will; Koga; Bruno; Karen; Lance; Go to Hall of Fame | Victory Road |

<a id="crystal-chapter-10"></a>

### Chapter 10: The S.S. Aqua

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C10_01_TICKET`: Get the S.S. Ticket | Fly to New Bark Town; Get the ticket from Professor Elm | Route 27 |
| `C10_02_FAST_SHIP`: Board the ship and find the lazy sailor | The first trip goes on any day. An old man on board has lost his granddaughter, and a sailor bars the way to her until his lazy friend is back at work. The bed in your cabin heals the team.<br>Fly to Olivine City; Go on board; The sailor in the way below deck; Hear about his lazy friend; The lazy sailor in his cabin | Route 39 |
| `C10_03_CAPTAIN`: Find the girl and land in Vermilion City | The girl in the captain's cabin; Go off board; Go to Vermilion City | Route 11 |

<a id="crystal-chapter-11"></a>

### Chapter 11: Vermilion City and Saffron City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C11_01_SURGE`: Defeat Lt. Surge (Thunder Badge) | Electric Pokémon up to level 46; Earthquake is the answer. The trash cans do not matter this time.<br>Buy Hyper Potion, up to 12; Lt. Surge | Route 11 |
| `C11_02_SABRINA`: Defeat Sabrina (Marsh Badge) | Warp panels join the rooms of the gym. Alakazam is at level 48.<br>Go to Saffron City; Buy Hyper Potion, up to 12; Sabrina | Route 8 |

<a id="crystal-chapter-12"></a>

### Chapter 12: The Power Plant and Cerulean City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C12_01_POWER_PLANT`: Ask at the Power Plant | Over Route 9 and down the river with Surf. Without the part no train runs and no radio plays in Kanto.<br>Go to Cerulean City; The manager misses a machine part | Route 9 |
| `C12_02_MACHINE_PART`: Bring back the stolen machine part | The thief runs from the gym to the bridge of Route 24 and tells where he hid it.<br>Team Rocket in the gym; The thief on Route 24; The machine part in the gym's water; Give the part back | Route 9 |
| `C12_03_MISTY`: Defeat Misty (Cascade Badge) | She is out for a walk and goes back to her gym when you find her. Starmie is at level 47.<br>Fly to Cerulean City; Misty at the cape on Route 25; Misty | Route 9 |

<a id="crystal-chapter-13"></a>

### Chapter 13: Celadon City and Fuchsia City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C13_01_ERIKA`: Defeat Erika (Rainbow Badge) | Grass Pokémon up to level 46.<br>Fly to Saffron City; Go to Celadon City; Buy Max Potion, up to 8; Erika | Route 8 |
| `C13_02_ROUTE_12`: Over Lavender Town down the coast to Fuchsia City | Routes 12 to 15, with many trainers on the way.<br>Fly to Saffron City; Go to Lavender Town; Go to Fuchsia City | Route 14 |
| `C13_03_JANINE`: Defeat Janine (Soul Badge) | The trainers of the gym are dressed up as Janine; the real one stands behind the invisible walls.<br>Janine | Route 15 |

<a id="crystal-chapter-14"></a>

### Chapter 14: The Snorlax and Pewter City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C14_01_SNORLAX`: Wake the Snorlax with the radio | The Snorlax sleeps in front of Diglett's Cave. The director in Lavender Town gives the card once the Power Plant runs again; the Pokegear has to play the Poké Flute's station (20.0) in front of the Snorlax, which is at level 50.<br>Fly to Lavender Town; Get the EXPN Card in Lavender's Radio Tower; Fly to Vermilion City; Tune the radio to the Poké Flute; Snorlax | Route 11 |
| `C14_02_BROCK`: Defeat Brock (Boulder Badge) | Through Diglett's Cave to Route 2, where a tree has to be cut.<br>Go to Pewter City; Brock | Diglett's Cave |

<a id="crystal-chapter-15"></a>

### Chapter 15: Cinnabar Island and Viridian City

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C15_01_CINNABAR`: Find Blue on Cinnabar Island | Down Route 21 with Surf. The volcano has buried the town; only a Pokémon Center is left.<br>Go to Viridian City; Go to Pallet Town; Go to Cinnabar Island; Blue goes back to his gym | Route 21 |
| `C15_02_BLAINE`: Defeat Blaine (Volcano Badge) | His gym is in a cave of the Seafoam Islands, east of Cinnabar Island. Rapidash is at level 50.<br>Blaine | Route 21 |
| `C15_03_BLUE`: Defeat Blue (Earth Badge) | The strongest leader: six Pokémon at level 54 to 58.<br>Train to level 57 on Route 21; Fly to Viridian City; Buy Hyper Potion, up to 12; Buy Revive, up to 4; Blue | Route 21 |

<a id="crystal-chapter-16"></a>

### Chapter 16: Mt. Silver

| Segment | What it does | Trains after a lost battle |
|---|---|---|
| `C16_01_OAK`: Show Professor Oak all sixteen badges | Fly to Pallet Town; Professor Oak opens the way to Mt. Silver | Route 21 |
| `C16_02_ROUTE_28`: Buy Full Restores and go to Mt. Silver | Back through Victory Road to the gate, and west over Route 28. A Pokémon Center stands at the foot of the mountain.<br>Fly to the Indigo Plateau; Buy Full Restore, up to 12; Buy Revive, up to 6; Buy Full Restore, up to 30; Go to Silver Cave Outside | Route 28 |
| `C16_03_TRAINING`: Train in Mt. Silver to level 62 | The wild Pokémon in Mt. Silver are at level 42 to 48. This is slow: about half an hour or more for four levels.<br>Train to level 62 in Silver Cave Room 1 | Silver Cave Room 1 |
| `C16_04_TRAINING`: Train in Mt. Silver to level 66 | The wild Pokémon in Mt. Silver are at level 42 to 48. This is slow: about half an hour or more for four levels.<br>Train to level 66 in Silver Cave Room 1 | Silver Cave Room 1 |
| `C16_05_TRAINING`: Train in Mt. Silver to level 70 | The wild Pokémon in Mt. Silver are at level 42 to 48. This is slow: about half an hour or more for four levels.<br>Train to level 70 in Silver Cave Room 1 | Silver Cave Room 1 |
| `C16_06_RED`: Defeat Red | The last battle: six Pokémon at level 73 to 81. After it the credits run once more.<br>Train to level 72 in Silver Cave Room 1; Red | Silver Cave Room 1 |
