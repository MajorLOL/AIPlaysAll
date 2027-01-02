# Let's Go, Pikachu! and Let's Go, Eevee! Auto Story

*Experimental.* Plays the story of Pokémon: Let's Go, Pikachu! or Let's Go, Eevee! from a new game through **Misty, the S.S. Anne, Lt. Surge, the third badge, Rock Tunnel, the hideout of Team Rocket, the Pokémon Tower, Erika, Silph Co., Fuchsia City, Sabrina, Blaine, Koga, Giovanni, the eighth badge, Victory Road and the Pokémon League**, in the game's own tile under **Story**. That is the whole story, up to the credits. It was tested on recordings of the game and in a made-up game, and has not run on a console yet: [items 2.230a to 2.230zg of the test list](HARDWARE-TESTS.md).

It is made like [FireRed's Auto Story](FRLG-AUTOSTORY.md), with one big difference: see [how it plays](#how-it-plays).

- [Before you start](#before-you-start)
- [When something goes wrong](#when-something-goes-wrong)
- [What it cannot do yet](#what-it-cannot-do-yet)
- [How it plays](#how-it-plays)
- [The checkpoints](#the-checkpoints)

## Before you start

1. You need a board that plays as a **wireless right Joy-Con**. These games take no Pro Controller, and a Pokémon is caught by swinging the Joy-Con.
2. A new game needs a user of the console **without a save of this game**. The program never plays a new game over a save: when the game does not ask for a language, it stops. A second user on the Switch is the safe way to try it.
3. Put the game on the **first tile** of the HOME screen and stay on HOME. A game that is running gets closed without saving. The program takes the user that the console offers first, which is the one who played last: start the game once with the empty user and close it again before the first run.
4. Set *Game Language*, *Player Name* and *Rival Name*. A name has at most 12 letters without accents, or digits. The program cannot type names in Japanese, Korean and Chinese: play those yourself up to Pallet Town, save there, and start at `00.02`. English is the only language of the recordings.
5. *Checkpoints* is the part of the story to play. Start with `00.01` for a new game.

The program saves after every checkpoint and sets the start checkpoint to the next one. To go on after a stop, press Start again.

`00.01` changes the options of the game: fast text, no battle effects, and battle style Set. The player gets the first look that the game offers.

## When something goes wrong

A checkpoint that fails loads the save before it and is played again, as often as *Attempts per Checkpoint* says. A new game that fails before its first save starts over from HOME. When it stops for good, the program takes a picture of the screen, goes to HOME and says at which checkpoint and step it was.

With *Start again by itself after an error* AIPlaysAll then presses Start again after a minute, at most 3 times an hour. When the board came loose from the computer, it waits until the board is back.

The program cannot see from a save which checkpoint it is. When you choose the start yourself, choose the one where your save really is: the table below says where each one starts.

## What it cannot do yet

- **After the credits** there is no route: Mewtwo, the Master Trainers and Red are not in it.
- **Healing** on the way. It goes to a Pokémon Center only where the table below says so, and uses medicine only in the Pokémon League. When the whole team faints, the game puts the player in front of one, and the checkpoint is played again from the save.
- **The AI rescue** of FireRed's Auto Story is not there: AI Plays holds a Pro Controller in its rescue, and this game takes none.
- **Throwing a ball** was never tried on a console. The program has eight ways to swing the Joy-Con, goes through them until a ball leaves the hand on the screen, and then keeps to that one. After three misses in a row it tries the next.
- **The menus** (saving, the options, the first catch, the page of the Pokédex) were checked on pictures of two public recordings, not on a console.

## How it plays

- **Walks.** The routes of FireRed come from its decompilation: the program has every map. There is none of Let's Go. So each walk was measured on a public recording of the game: how far the player went from picture to picture, and how bright the ground around the player is at each place. The program has only that brightness, and no picture of the game. The camera of this game looks down at a fixed angle, so the same place always gives the same picture. The program finds the player along the walk several times a second and holds the stick toward the place that comes next. A step too many, or a push aside, is seen and set right.
- **Lost.** When it does not know the place for a moment, it stands still and looks, on the whole walk if need be. A tunnel or the corridor of a ship looks the same every few steps: there it looks around the last place that it knew. Then it takes a few steps aside, where there is more to see. When that does not help either, it goes on from the nearest place on the walk that looks the same, and sees by the end of the tunnel whether that was right.
- **Texts and questions** are seen by their shape on the screen and not by what they say, so the language of the game does not matter. It takes the first answer.
- **Battles** go by the HP bar of the opponent: when a move takes less than a fifth of it, the next one is tried, and after that the one that took the most is used. In the gym of Brock, Double Kick comes first once the partner knows it (in place of its third move), because nothing works better against rocks. So it does against Lt. Surge, whose Pokémon take little from an electric move, and against Persian and Rhyhorn of Giovanni. Elsewhere an electric move comes first when the partner has one.
- **Two against two.** Jessie and James of Team Rocket battle with two Pokémon at once. The program gives both of yours a move, and takes the opponent that the game points at.
- **Training.** The battles of the story alone leave the partner at about level 14 in Mt. Moon, and the gym of Misty only lets in who has a Pokémon of level 15. So the program catches up to six wild Pokémon in Mt. Moon, up to six on Route 4 and, for the rival on the S.S. Anne, up to six on Route 6: a catch gives the whole party experience. With no balls left, it goes on with what it has. Lt. Surge is the hardest battle up to there: his Raichu has level 26, and the partner has about level 20 to 23 when it leaves the ship. By a rough calculation, level 20 wins about one time in six, and level 24 nine times in ten with Pikachu and one time in two with Eevee. So 06.01 catches up to twelve on Route 6 first, and after a battle that was lost it is played once more before the next try. **Attempts per Checkpoint** says how many tries there are. 07.04 does the same in the tall grass of Route 10, before Rock Tunnel: the trainers there have Pokémon of level 22 to 25. For Team Rocket it is the tall grass of Route 7, next to Celadon City: up to twelve in 08.03, before the hideout, up to twenty in 09.02, before Giovanni, up to twelve in 10.01, before the second battle against Jessie and James, and again up to twelve before Erika. For Silph Co. it flies there from Saffron City and back: up to twenty in 12.02, before Blue, and up to twelve in 12.04, before the three battles on the way up.
- **The teacher.** A man in the Pokémon Center of Cerulean City teaches the partner a move that only it can learn: Zippy Zap for Pikachu, Buzzy Buzz for Eevee. It takes the place of the second move. Nothing works better against Misty.
- **The fossil** is always the Helix Fossil.
- **Bill** gets his own look back at his computer: the program walks there, turns to it and presses A until it answers.
- **Chop Down.** The captain of the S.S. Anne teaches it to the partner. It is no move of a battle and takes the place of none. The ship sails as soon as the player goes off it: there is no way back to what was left on it.
- **The tree and the trash cans.** A tree stands before the gym of Lt. Surge. The program presses A at it, and the partner chops it down; it grows again when the player goes into a building, so it is chopped down once more on the way back. The switches of the gym are always in the same two trash cans: the one in the middle, and the one right above it. The walk goes past the three trainers.
- **Ten kinds of Pokémon.** An aide of Professor Oak in a house on Route 2 teaches the partner Light Up, but only when ten kinds of Pokémon are caught. Before it goes there, the program catches kinds on Route 6 that it has not caught yet, by the name on the screen, until there are ten. It only knows the kinds of this run: after a new start of the program it counts from nothing, and catches what it finds there in ten to fifteen minutes. When the aide still wants more, the checkpoint is played again with two more kinds.
- **Rock Tunnel** is dark. The game asks whether the partner should light it up, and the program says yes. All its walks there are measured with the light on.
- **The ghosts** of the Pokémon Tower let nobody past without the Silph Scope, and Giovanni has that. So the program goes up once, for the story, and comes back later. The second time it goes up to the top in one go, without a save between the floors: a battle lost there leads back to the training on Route 7.
- **Sky Dash.** From Celadon City the partner flies to Lavender Town: the menu of X, up to the partner, *Secret Techniques*, *Sky Dash*, and the town on the map. The program reads where the cursor of the map is. The pages of the partner were only seen in Let's Go, Pikachu!; those of Eevee should look the same.
- **The second teacher** stands in the Pokémon Center of Celadon City, next to the window. He teaches Floaty Fall to Pikachu and Glitzy Glow to Eevee, and both hit the Pokémon of Erika hard. The move takes the place of the fourth one, and every battle in Erika's gym starts with it. His list also has the moves of the man in Cerulean City that the partner does not know: the program goes through it until the color of the move is right.
- **The gym of Erika** only lets in who has a cute Pokémon. A page with the party comes up, and the program shows the first one: in both recordings any Pokémon would do. Thorny vines close the short way to her, one before the gym and four inside. The partner chops them down, and the walk goes past nearly all of her trainers.
- **The Tea.** The guards around Saffron City let nobody past without it. Brock gives it before the department store of Celadon City, once the player has the Poké Flute, and the program goes there first.
- **Silph Co.** has eleven floors, and the program takes the short way: with the lift to 5F, over the warp panels to 3F and 7F, and from there to 11F. The list of the lift is longer than the screen, so it goes to the end of the list first and counts the rows up from there. Blue wants a battle in the hall before he lets the player go on; after it the program leaves the building and has the party healed. Between Archer, Jessie and James, and Giovanni there is no nurse on the way.
- **The Snorlax** on Route 16 wakes up by the Poké Flute, and the program beats it and does not catch it. The way behind it, Pokémon Road, goes past its trainers without a battle. In Fuchsia City the partner runs off to play, and a man with a Lapras teaches it Sea Skim. Like Chop Down, that is no move of a battle.
- **Buying balls.** All the catching uses up the balls that the story gives. So before the training for Sabrina the program goes to the Poké Mart of Saffron City, picks the Great Balls by the place of the cursor in the list, and turns the amount up to 51. When there is not enough money for so many, it buys as many as there is money for. When the clerk sells it nothing, it goes on with the balls it has.
- **Sabrina** comes before the gym of Fuchsia City, because she asks for no fifty kinds. Her gym only lets in who has a Pokémon of level 45. The tall grass of Pokémon Road has the strongest wild Pokémon up to there, of level 33 to 38, and the program catches up to twenty-five there. When the man at the entrance still says no, it goes back for more. In the gym each warp panel carries the player over to the next platform: the program goes over eight of them, past the trainers.
- **The sea.** From Pallet Town the partner calls the Lapras, and the program rides it south to Cinnabar Island. Waves and sparks move all the time, so at sea it compares the ground without them: only what is wider than a wave counts, such as the land, the rocks and the shallow water. On the small island halfway the player goes ashore and back into the water. This route was measured on one recording. The other player took another way, so nothing confirms it yet.
- **The Pokémon Mansion.** The Secret Key of Blaine's gym lies in the basement. The statues open some of the walls and close others: the program presses the one on the third floor and two in the basement, takes the key, and presses the last statue once more, because the way out is closed until then.
- **Blaine** has five questions before he lets the player through. The answers are always the same, and the program has them, so it battles none of his assistants. It looks where the cursor of the two answers is before it presses A. When a wrong one is picked, a battle follows and the walk goes on. Before the gym it catches up to fifteen on Pokémon Road, for his Pokémon of level 47 and 48. After it the rival stands outside, and that talk plays by itself.
- **Fifty kinds of Pokémon.** The gym of Fuchsia City only lets in who has caught that many. The story alone gives about twenty. So the program first buys Great Balls and then goes round: the Pokémon Tower, Viridian Forest, Diglett's Cave, Rock Tunnel, the sea south of Pallet Town, and the Pokémon Mansion. At each place it catches the kinds that it does not have yet, by the white ball next to the name on the screen, and goes on when no new kind showed up for five minutes. By a calculation with the kinds that live there, it has about fifty at the end. When the man at the entrance still says no, the round before the gym is played again.
- **Battles at sea.** After a battle on the water the player is not where the walk was. Waves make each picture of the same place a little different, so the program stands still, puts up to forty pictures together, and looks for that place on the whole route.
- **Koga** stands at the end of a gym full of mist, with walls that nobody sees. The program walks the way that was measured between them, and battles the one trainer that stands on it. On the way to the gym Jessie and James run off and leave the Gold Teeth of the Warden. He gets them back after the battle, and the partner learns Strong Push, which moves the boulders of Victory Road.
- **The Mega Stones.** Before the gym of Viridian City the rival takes the player along to Professor Oak. The program gets the stones, and does not use them.
- **Giovanni in Viridian City** has the last gym, with arrows on the floor like those in the hideout of Team Rocket. The program battles the three trainers on its way, and the door to him opens after the last one. His Pokémon have about level 50. Before the gym it catches up to fifteen in the Pokémon Mansion, and does that again after a battle that was lost.
- **Route 22 and Victory Road.** The rival waits on Route 22. Behind the gate the guards let the player past with the badges, and the partner swims over the water between them. In Victory Road, blocks of stone have to go onto switches: the program knows every push. It leans against a block until the block goes a tile further, sees in the picture where the block is, and walks up to it again. One block falls through a hole to the floor below and is pushed on there. A block that went too far cannot be pulled back: then the checkpoint is played again from the save. It battles four trainers on the way, and one on the third floor heals the party.
- **The Pokémon League.** The program first catches up to twenty in Victory Road, and does that again after a battle that was lost. In the building it has the party healed and buys up to eleven Full Restores, at 3,000 each: the seventh row below the first of a list that scrolls. Between the battles it opens the medicine pocket and gives a Full Restore to who has less than 70% of its HP, at most three each time. It takes the last thing in the pocket first, because what was bought last stands there, and sees by the bar whether it helped. A Pokémon that fainted stays down. Against Bruno, Double Kick comes first. The Pokémon of the League have level 51 to 57, and whether the party is strong enough for them is a guess.
- **The end.** After the battle against the rival the game goes on by itself: the Hall of Fame, a save, and the credits. So the program does not save after this checkpoint. It is over once there was no text for 45 seconds and the menu does not open anymore.
- **The hideout of Team Rocket** is under the Game Corner of Celadon City. The switch is behind the poster. On two floors, arrows on the ground carry the player away: the program knows each arrow on its way, steps onto it from the right side, and turns the stick toward the next tile before the player stops, so that they do not run onto the next arrow. Carried to another place, it no longer finds the walk, and the checkpoint is played again from the save. In the lift it picks the floor in the list on the screen, by the place of the yellow bar.
- **The Lift Key** lies behind a railing. The partner gets it by itself, through an air vent: the program pushes the chair below the vent and then walks the partner. After that it goes out by the stairs, to have the party healed before Giovanni.
- **Wild Pokémon** walk around in this game. When one comes in the way, the program runs from it, except where it needs one: Pewter's gym only lets in who has a Pokémon of the type Grass or Water. It catches an Oddish (Let's Go, Pikachu!) or a Bellsprout (Let's Go, Eevee!) on Route 2, by the name on the screen, and two more for the experience.

The walks and the checkpoints are made by [LGPEStoryGen](../SerialPrograms/Tools/LGPEStoryGen/README.md), and so is this page.

## The checkpoints

### Pallet Town and the Pokédex

| Checkpoint | Starts at | What it does |
|---|---|---|
| `00.01` A new game | the HOME screen, with the game on the first tile and a user without a save of it | The new game: language, look and names<br>Fast text, no battle effects, battle style Set<br>To the stairs (6 tiles)<br>The rival comes up<br>Down the stairs (5 tiles)<br>Out of the house (6 tiles)<br>A look at Pallet Town |
| `00.02` The partner | Pallet Town, before the house of the player | To Route 1 (9 tiles)<br>Professor Oak, and the first throw: Pikachu or Eevee<br>To the table with the balls (5 tiles)<br>Pikachu or Eevee becomes the partner<br>To the door of the lab (3 tiles)<br>The Pokédex<br>Out of the lab (5 tiles)<br>The rival at the door |

### Viridian City and the forest

| Checkpoint | Starts at | What it does |
|---|---|---|
| `01.01` Oak's Parcel | Pallet Town, before the lab | Over Route 1 to the Poké Mart of Viridian City (84 tiles)<br>The parcel, and back to the lab<br>To Professor Oak (6 tiles)<br>The parcel for Oak, and the first battle with the rival<br>Out of the lab (4 tiles) |
| `01.02` Back to Viridian City | Pallet Town, before the lab | Through Pallet Town (13 tiles)<br>Clothes for the partner<br>Over Route 1, through Viridian City and Route 2 to the forest (108 tiles)<br>Through the gate (6 tiles) |
| `01.03` Viridian Forest | the south end of Viridian Forest | Through the forest and its trainers (156 tiles)<br>Through the gate (6 tiles) |

### Pewter City

| Checkpoint | Starts at | What it does |
|---|---|---|
| `01.04` A Pokémon for the gym | Route 2, north of the forest | Catches an Oddish (Let's Go, Pikachu!) or a Bellsprout (Let's Go, Eevee!): the gym only lets in who has a Grass or Water type<br>Catches two more, for the experience |
| `01.05` To Pewter City | Route 2, in the grass north of the forest | Into Pewter City (30 tiles)<br>The rival at the Pokémon Center |
| `01.06` Brock | Pewter City, near the Pokémon Center | To the gym (37 tiles)<br>The check at the entrance<br>Past the trainers to Brock (22 tiles)<br>The battle with Brock<br>Out of the gym (14 tiles)<br>Blue, before the gym<br>**Boulder Badge** |

### Route 3 and Mt. Moon

| Checkpoint | Starts at | What it does |
|---|---|---|
| `02.01` Route 3 | Pewter City, before the gym | Through Pewter City and over Route 3 to the Pokémon Center at Mt. Moon (159 tiles)<br>The nurse heals the party |
| `02.02` Into Mt. Moon | Route 4, before the Pokémon Center | Into the cave (10 tiles)<br>To Team Rocket (4 tiles)<br>Team Rocket talks about fossils<br>Past the trainers of the first floor (50 tiles) |
| `02.03` Training in Mt. Moon | the first floor, in the wide part with the wild Pokémon | Catches up to six, for the experience<br>To the ladder (22 tiles)<br>Past Meowth to the next ladder (28 tiles) |
| `02.04` Team Rocket and Miguel | the lowest floor, at the ladder | Past two of Team Rocket to Miguel (93 tiles)<br>The battle with Miguel |
| `02.05` The fossil | the lowest floor, before the two fossils | To the Helix Fossil (2 tiles)<br>Takes it<br>On to the way out (5 tiles)<br>The double battle with Jessie and James<br>To the ladder (12 tiles)<br>Out of the cave (4 tiles) |

### Cerulean City

| Checkpoint | Starts at | What it does |
|---|---|---|
| `03.01` To Cerulean City | Route 4, at the east end of Mt. Moon | Down to the tall grass (49 tiles)<br>Catches up to six, for the experience<br>Into Cerulean City and its Pokémon Center (70 tiles)<br>To the man in the red jacket (4 tiles)<br>He teaches the partner Zippy Zap or Buzzy Buzz, for Misty<br>Back to the door (4 tiles)<br>The nurse heals the party |
| `03.02` Misty | Cerulean City, before the Pokémon Center | To the gym (9 tiles)<br>The check at the entrance: a Pokémon of level 15<br>Past the trainer to Misty (23 tiles)<br>The battle with Misty<br>Out of the gym (12 tiles)<br>Back in the city<br>**Cascade Badge** |

### Nugget Bridge and Bill

| Checkpoint | Starts at | What it does |
|---|---|---|
| `04.01` The rival at the bridge | Cerulean City, before the gym | To the Pokémon Center (9 tiles)<br>The nurse heals the party<br>North through the city (36 tiles)<br>The battle with the rival<br>Back to the Pokémon Center (37 tiles)<br>The nurse heals the party |
| `04.02` Nugget Bridge | Cerulean City, before the Pokémon Center | Past the five trainers of the bridge and the man of Team Rocket behind it (71 tiles) |
| `04.03` Bill | Route 24, north of the bridge | Over Route 25 to the house of Bill (81 tiles)<br>Bill, who looks like a Pokémon<br>To his computer (5 tiles)<br>Starts it: he is himself again, and gives two tickets for the S.S. Anne<br>Out of the house (2 tiles) |
| `04.04` Back to Cerulean City | Route 25, before the house of Bill | Down the ledges along the water, and to the Pokémon Center (136 tiles)<br>The nurse heals the party |

### Vermilion City and the S.S. Anne

| Checkpoint | Starts at | What it does |
|---|---|---|
| `05.01` The hole in the wall | Cerulean City, before the Pokémon Center | To the house where Team Rocket broke in (40 tiles)<br>The partner finds the way that the thief took<br>Out through the hole in the wall (7 tiles)<br>Out of the city and over Route 5 (68 tiles)<br>The rival and Blue, before the Underground Path<br>Into the building (4 tiles)<br>Down the stairs (7 tiles)<br>Through the Underground Path (44 tiles)<br>Out of the building (2 tiles) |
| `05.02` Vermilion City | Route 6, before the Underground Path | Catches up to six, for the experience<br>Over Route 6 and into the Pokémon Center of Vermilion City (43 tiles)<br>The nurse heals the party |
| `05.03` The rival on the S.S. Anne | Vermilion City, before the Pokémon Center | To the harbor (49 tiles)<br>The sailor looks at the ticket<br>Aboard (16 tiles)<br>The S.S. Anne<br>Into the ship (8 tiles)<br>The rival, and Blue<br>Up the stairs (27 tiles)<br>To the other end of the second floor (48 tiles)<br>The battle with the rival |
| `05.04` The captain | the S.S. Anne, before the stairs to the captain | Up the stairs (4 tiles)<br>To the captain (3 tiles)<br>He feels better, and the partner learns Chop Down<br>Down the stairs (4 tiles)<br>Back to the other stairs (52 tiles)<br>Off the ship (32 tiles)<br>Over the pier (15 tiles)<br>The S.S. Anne sails<br>Back to the Pokémon Center (50 tiles)<br>The nurse heals the party |

### Lt. Surge

| Checkpoint | Starts at | What it does |
|---|---|---|
| `06.01` Training on Route 6 | Vermilion City, before the Pokémon Center | Back to the tall grass of Route 6 (43 tiles)<br>Catches up to twelve, for the experience<br>Back to the Pokémon Center (43 tiles)<br>The nurse heals the party<br>It is played again each time that the battle after it is lost |
| `06.02` Lt. Surge | Vermilion City, before the Pokémon Center | To the gym, which is behind a tree (22 tiles)<br>The guide of the gym<br>To the tree (3 tiles)<br>The partner chops it down<br>Into the gym (8 tiles)<br>The guide and the electric barriers<br>Past the trainers, to the trash can with the first switch (18 tiles)<br>The first barrier goes off<br>To the trash can next to it (3 tiles)<br>The second barrier goes off<br>To Lt. Surge (7 tiles)<br>The battle with Lt. Surge, and the Thunder Badge<br>Out of the gym (12 tiles)<br>**Thunder Badge** |
| `06.03` Diglett's Cave | Vermilion City, before the gym | To the tree, which has grown again (3 tiles)<br>The partner chops it down<br>To Misty, before the Poké Mart (7 tiles)<br>She takes the player along to Diglett's Cave<br>Back over Route 11 and into the Pokémon Center (46 tiles)<br>The nurse heals the party |

### Light Up and Rock Tunnel

| Checkpoint | Starts at | What it does |
|---|---|---|
| `07.01` Ten kinds of Pokémon | Vermilion City, before the Pokémon Center | Back to the tall grass of Route 6 (43 tiles)<br>Catches kinds that it has not caught yet, until there are ten: it asks for them on Route 2<br>Back to the Pokémon Center (43 tiles)<br>The nurse heals the party<br>It is played again each time that the battle after it is lost |
| `07.02` Light Up | Vermilion City, before the Pokémon Center | Over Route 11 to Diglett's Cave (51 tiles)<br>To the ladder (3 tiles)<br>Through the cave (107 tiles)<br>Out of the cave (4 tiles)<br>To the house on Route 2 (13 tiles)<br>The rival at the door<br>Into the house (2 tiles)<br>To the aide of Professor Oak (1 tiles)<br>Shows him the ten kinds, and the partner learns Light Up<br>Out of the house (1 tiles)<br>The rival takes the player along to Cerulean City |
| `07.03` Team Rocket on Route 10 | Cerulean City, before the tree at its east end | To the tree (8 tiles)<br>The partner chops it down<br>Past the trainers of Route 9 to the Pokémon Center of Route 10 (116 tiles)<br>The battle with Team Rocket, and Lorelei<br>To the Pokémon Center (10 tiles)<br>The nurse heals the party |
| `07.04` Training on Route 10 | Route 10, before the Pokémon Center | To the tall grass behind the Pokémon Center (20 tiles)<br>Catches up to twelve, for the experience<br>Back to the Pokémon Center (20 tiles)<br>The nurse heals the party<br>It is played again each time that the battle after it is lost |
| `07.05` Rock Tunnel | Route 10, before the Pokémon Center | To the tree next to it (3 tiles)<br>The partner chops it down<br>Into Rock Tunnel (6 tiles)<br>It is dark: the partner lights it up<br>To the ladder down (44 tiles)<br>Through the basement to the ladder up (86 tiles)<br>To the second ladder down (44 tiles)<br>Through the basement to the second ladder up (33 tiles)<br>To the way out (55 tiles)<br>Over Route 10 to Lavender Town (46 tiles)<br>Before the Pokémon Tower<br>Into the Pokémon Center (16 tiles)<br>The nurse heals the party |

### The Pokémon Tower and Celadon City

| Checkpoint | Starts at | What it does |
|---|---|---|
| `08.01` The Pokémon Tower | Lavender Town, before the Pokémon Center | Into the Pokémon Tower (29 tiles)<br>To the stairs (12 tiles)<br>To the rival on the second floor (6 tiles)<br>The battle with the rival<br>Up the stairs (13 tiles)<br>Cubone and the ghosts<br>Back down: nobody gets past the ghosts yet (2 tiles)<br>Down the stairs (19 tiles)<br>Out of the tower (12 tiles)<br>Back to the Pokémon Center (31 tiles)<br>The nurse heals the party |
| `08.02` To Celadon City | Lavender Town, before the Pokémon Center | To the west side of the town (11 tiles)<br>Team Rocket takes Cubone along<br>Over Route 8 to a tree (32 tiles)<br>The partner chops it down<br>Through the tall grass to the next tree (16 tiles)<br>The partner chops it down<br>Into the building of the Underground Path (25 tiles)<br>Down the stairs (3 tiles)<br>Through the Underground Path (125 tiles)<br>Out of the building (3 tiles)<br>Over Route 7 and into the Pokémon Center of Celadon City (37 tiles)<br>The nurse heals the party |
| `08.03` Training on Route 7 | Celadon City, before the Pokémon Center | Back to the tall grass of Route 7 (34 tiles)<br>Catches up to twelve, for the experience<br>Back to the Pokémon Center (34 tiles)<br>The nurse heals the party<br>It is played again each time that the battle after it is lost |

### The hideout of Team Rocket

| Checkpoint | Starts at | What it does |
|---|---|---|
| `09.01` The Lift Key | Celadon City, before the Pokémon Center | Into the Game Corner (17 tiles)<br>To the Team Rocket Grunt before the poster (9 tiles)<br>The battle against him (Raticate)<br>To the poster, and the switch behind it (1 tiles)<br>The way into the hideout opens<br>Along the counter (12 tiles)<br>Jessie and James play a slot machine<br>Down into the hideout (5 tiles)<br>To the stairs to B2F (4 tiles)<br>To the Team Rocket Grunt of B2F (3 tiles)<br>The battle against him (Hypno)<br>To the stairs to B3F (8 tiles)<br>Over the arrows on the floor of B3F to the next Grunt (46 tiles)<br>The battle against him (Rattata, Voltorb)<br>To the stairs to B4F (7 tiles)<br>To the Grunt with the Lift Key (11 tiles)<br>The battle against him (Grimer); he throws the key away<br>To the air vent, which is too high (1 tiles)<br>The chair on the other side would do<br>To the chair, and pushes it below the vent (6 tiles)<br>The chair stands below the vent<br>Onto the chair (0 tiles)<br>The partner climbs into the vent<br>Through the vent to the grate (7 tiles)<br>The partner gets out on a pipe<br>Along the pipe to its end (14 tiles)<br>The partner jumps to the railing<br>To the Lift Key (2 tiles)<br>The partner has the key; Jessie and James go by<br>Back to the trainer (4 tiles)<br>The trainer has the Lift Key<br>Up the stairs to B3F (4 tiles)<br>Over the arrows to the stairs to B2F (30 tiles)<br>Up the stairs to B1F (11 tiles)<br>Up the stairs to the Game Corner (4 tiles)<br>Out of the Game Corner (12 tiles)<br>Back to the Pokémon Center (53 tiles)<br>The nurse heals the party |
| `09.02` More training on Route 7 | Celadon City, before the Pokémon Center | To the tall grass of Route 7 (34 tiles)<br>Catches up to twenty, for the experience<br>Back to the Pokémon Center (34 tiles)<br>The nurse heals the party<br>It is played again each time that the battle after it is lost |
| `09.03` Giovanni | Celadon City, before the Pokémon Center | Into the Game Corner (53 tiles)<br>Down into the hideout (12 tiles)<br>To the stairs to B2F (4 tiles)<br>Over the arrows on the floor of B2F to the lift (77 tiles)<br>With the lift to B4F<br>To Jessie and James (12 tiles)<br>The double battle against Jessie and James (Weezing, Arbok)<br>On to Archer (7 tiles)<br>The battle against Archer (Weezing, Golbat)<br>On to Giovanni (5 tiles)<br>The battle against Giovanni (Persian, Rhyhorn); he leaves the Silph Scope<br>Back to the lift (21 tiles)<br>With the lift to B1F<br>To the stairs to the Game Corner (41 tiles)<br>Out of the Game Corner (12 tiles)<br>A man teaches the partner Sky Dash<br>Back to the Pokémon Center (55 tiles)<br>The nurse heals the party |

### The Poké Flute

| Checkpoint | Starts at | What it does |
|---|---|---|
| `10.01` The last training on Route 7 | Celadon City, before the Pokémon Center | To the tall grass of Route 7 (34 tiles)<br>Catches up to twelve, for the experience<br>Back to the Pokémon Center (34 tiles)<br>The nurse heals the party<br>It is played again each time that the battle after it is lost |
| `10.02` Mr. Fuji | Celadon City, before the Pokémon Center | With Sky Dash to Lavender Town<br>Back to the Pokémon Tower (12 tiles)<br>A girl before the tower<br>Into the tower (4 tiles)<br>To the stairs (12 tiles)<br>To the stairs to the third floor (18 tiles)<br>The Silph Scope shows what the ghosts are<br>To the stairs to the fourth floor (19 tiles)<br>To the stairs to the fifth floor (16 tiles)<br>Over the circle that heals the party, to the stairs to the sixth floor (34 tiles)<br>To the last ghost (12 tiles)<br>It is the mother of Cubone<br>To the stairs to the top (13 tiles)<br>To Mr. Fuji (6 tiles)<br>The double battle against Jessie and James (Arbok, Weezing)<br>On to Mr. Fuji (2 tiles)<br>He gives the Poké Flute<br>Out of his house (1 tiles)<br>To the Pokémon Center (13 tiles)<br>The nurse heals the party |

### Erika

| Checkpoint | Starts at | What it does |
|---|---|---|
| `11.01` A move against Erika | Lavender Town, before the Pokémon Center | With Sky Dash to Celadon City<br>To Brock, before the department store (17 tiles)<br>He gives the Tea that the guards of Saffron City want<br>Into the Pokémon Center (20 tiles)<br>To the man next to the window (10 tiles)<br>He teaches the partner Floaty Fall or Glitzy Glow, for Erika<br>Back to the door (9 tiles)<br>The nurse heals the party |
| `11.02` Training for Erika | Celadon City, before the Pokémon Center | To the tall grass of Route 7 (34 tiles)<br>Catches up to twelve, for the experience<br>Back to the Pokémon Center (34 tiles)<br>The nurse heals the party<br>It is played again each time that the battle after it is lost |
| `11.03` Erika | Celadon City, before the Pokémon Center | To the thorny vine on the way to the gym (48 tiles)<br>The partner chops it down<br>To the gym (33 tiles)<br>A girl at the entrance wants to see a cute Pokémon: any is fine<br>To the first thorny vine of the gym (26 tiles)<br>The partner chops it down<br>To the second one (43 tiles)<br>The partner chops it down<br>To the third one (48 tiles)<br>The partner chops it down<br>To the last one (15 tiles)<br>The partner chops it down<br>To Erika (30 tiles)<br>The battle with Erika (Tangela, Weepinbell, Vileplume)<br>Out of the gym (17 tiles)<br>With Sky Dash to the Pokémon Center<br>Into the Pokémon Center (2 tiles)<br>The nurse heals the party<br>**Rainbow Badge** |

### Silph Co.

| Checkpoint | Starts at | What it does |
|---|---|---|
| `12.01` Saffron City | Celadon City, before the Pokémon Center | Over Route 7 to the gate of Saffron City (28 tiles)<br>To the guard (6 tiles)<br>He gets the Tea, and lets the player through<br>Out of the gate (7 tiles)<br>To the building of Silph Co. (26 tiles)<br>Jessie and James send the guard at the door away<br>To the Pokémon Center (36 tiles)<br>The nurse heals the party |
| `12.02` Training for Silph Co. | Saffron City, before the Pokémon Center | With Sky Dash to Celadon City<br>To the tall grass of Route 7 (34 tiles)<br>Catches up to twenty, for the experience<br>With Sky Dash back to Saffron City<br>Into the Pokémon Center (2 tiles)<br>The nurse heals the party<br>It is played again each time that the battle after it is lost |
| `12.03` Blue | Saffron City, before the Pokémon Center | To the building of Silph Co. (36 tiles)<br>Into the hall (1 tiles)<br>Blue and the rival want to help<br>To Blue (2 tiles)<br>The battle against him (Exeggutor, Charizard)<br>Out of the building (10 tiles)<br>With Sky Dash to the Pokémon Center<br>Into the Pokémon Center (2 tiles)<br>The nurse heals the party |
| `12.04` More training for Silph Co. | Saffron City, before the Pokémon Center | With Sky Dash to Celadon City<br>To the tall grass of Route 7 (34 tiles)<br>Catches up to twelve, for the experience<br>With Sky Dash back to Saffron City<br>Into the Pokémon Center (2 tiles)<br>The nurse heals the party<br>It is played again each time that the battle after it is lost |
| `12.05` Giovanni at Silph Co. | Saffron City, before the Pokémon Center | To the building of Silph Co. (36 tiles)<br>Through the hall to the lift (21 tiles)<br>With the lift to 5F<br>To Archer (8 tiles)<br>The battle against him and a Grunt, side by side with the rival; they lose the Card Key<br>Onto the warp panel to 3F (3 tiles)<br>To the locked door of 3F (21 tiles)<br>The Card Key opens it<br>Onto the warp panel to 7F (11 tiles)<br>The rival and Archer<br>Onto the warp panel to 11F (2 tiles)<br>To Jessie and James (6 tiles)<br>The double battle against Jessie and James (Weezing, Arbok)<br>To the locked door of 11F (7 tiles)<br>The Card Key opens it<br>To Giovanni (5 tiles)<br>The battle against Giovanni (Persian, Rhyhorn, Nidoqueen)<br>To the president of Silph Co. (5 tiles)<br>He gives a Master Ball<br>Back onto the warp panel to 7F (23 tiles)<br>Onto the warp panel to 3F (4 tiles)<br>To the lift (17 tiles)<br>With the lift to 1F<br>Out of the building (22 tiles)<br>The rival waits outside<br>Back to the Pokémon Center (38 tiles)<br>The nurse heals the party |

### Fuchsia City

| Checkpoint | Starts at | What it does |
|---|---|---|
| `13.01` Snorlax | Saffron City, before the Pokémon Center | With Sky Dash to Celadon City<br>To the Snorlax on Route 16 (56 tiles)<br>The Poké Flute wakes it up, and the battle against Snorlax starts; it is not caught<br>Into the gate (12 tiles)<br>Through the gate (11 tiles) |
| `13.02` Pokémon Road | Route 16, behind the gate | Over Pokémon Road to the gate of Route 18 (170 tiles)<br>Through the gate (10 tiles)<br>Into Fuchsia City, to GO Park (40 tiles)<br>The partner runs off to play<br>To the Pokémon Center (20 tiles)<br>The nurse heals the party |
| `13.03` Sea Skim | Fuchsia City, before the Pokémon Center | To the man with the Lapras (34 tiles)<br>The partner learns Sea Skim<br>Back to the Pokémon Center (36 tiles)<br>The nurse heals the party |

### Sabrina

| Checkpoint | Starts at | What it does |
|---|---|---|
| `14.01` Great Balls | Fuchsia City, before the Pokémon Center | With Sky Dash to Saffron City<br>To the Poké Mart (50 tiles)<br>To the clerk (3 tiles)<br>Buys 51 Great Balls, or as many as there is money for<br>Out of the Poké Mart (3 tiles) |
| `14.02` Training for Sabrina | Saffron City, before the Poké Mart | With Sky Dash to Celadon City<br>To where the Snorlax was, on Route 16 (56 tiles)<br>Into the gate (12 tiles)<br>Through the gate (11 tiles)<br>To the tall grass of Pokémon Road (42 tiles)<br>Catches up to twenty-five, for the experience<br>With Sky Dash back to Saffron City<br>Into the Pokémon Center (2 tiles)<br>The nurse heals the party<br>It is played again each time that the battle after it is lost |
| `14.03` Sabrina | Saffron City, before the Pokémon Center | To the gym, near the Poké Mart (62 tiles)<br>A man at the entrance wants to see a Pokémon of level 45 or more<br>Onto the warp panel of platform 1 (3 tiles)<br>Onto the warp panel of platform 2 (3 tiles)<br>Onto the warp panel of platform 3 (5 tiles)<br>Onto the warp panel of platform 4 (2 tiles)<br>Onto the warp panel of platform 5 (5 tiles)<br>Onto the warp panel of platform 6 (2 tiles)<br>Onto the warp panel of platform 7 (2 tiles)<br>Onto the warp panel of platform 8 (2 tiles)<br>To Sabrina (2 tiles)<br>The battle with Sabrina (Mr. Mime, Slowbro, Jynx, Alakazam)<br>Onto the warp panel to the entrance (3 tiles)<br>Out of the gym (1 tiles)<br>With Sky Dash to the Pokémon Center<br>Into the Pokémon Center (2 tiles)<br>The nurse heals the party<br>**Marsh Badge** |

### Blaine

| Checkpoint | Starts at | What it does |
|---|---|---|
| `15.01` Over the sea | Saffron City, before the Pokémon Center | With Sky Dash to Pallet Town<br>To the water south of Pallet Town (7 tiles)<br>The partner takes the player onto the sea with Sea Skim<br>Over the sea, and over a small island in it (57 tiles)<br>Onto the sea again<br>Over the sea to Cinnabar Island (29 tiles)<br>With Sky Dash to the Pokémon Center<br>Into the Pokémon Center (2 tiles)<br>The nurse heals the party |
| `15.02` The Secret Key | Cinnabar Island, before the Pokémon Center | To the Pokémon Mansion (18 tiles)<br>Up the stairs to 2F (16 tiles)<br>Up the stairs to 3F (26 tiles)<br>To the statue of 3F (9 tiles)<br>Its switch opens other doors<br>Down the ladder to 1F (11 tiles)<br>Down the stairs to the basement (15 tiles)<br>To the first statue of the basement (24 tiles)<br>Its switch opens other doors<br>To the second statue of the basement (48 tiles)<br>Its switch opens other doors<br>To the Secret Key (36 tiles)<br>The player finds the Secret Key<br>Back to the second statue (35 tiles)<br>Its switch opens the way back<br>Up the stairs to 1F (34 tiles)<br>Out of the mansion (21 tiles)<br>Back to the Pokémon Center (18 tiles)<br>The nurse heals the party |
| `15.03` Training for Blaine | Cinnabar Island, before the Pokémon Center | With Sky Dash to Celadon City<br>To where the Snorlax was, on Route 16 (56 tiles)<br>Into the gate (12 tiles)<br>Through the gate (11 tiles)<br>To the tall grass of Pokémon Road (42 tiles)<br>Catches up to fifteen, for the experience<br>With Sky Dash back to Cinnabar Island<br>Into the Pokémon Center (2 tiles)<br>The nurse heals the party<br>It is played again each time that the battle after it is lost |
| `15.04` Blaine | Cinnabar Island, before the Pokémon Center | To the gym, which the Secret Key opens (20 tiles)<br>A talk at the entrance<br>To Blaine (9 tiles)<br>The quiz, and the battle with Blaine (Magmar, Rapidash, Ninetales, Arcanine)<br>Out of the gym (12 tiles)<br>The rival waits outside<br>Back to the Pokémon Center (19 tiles)<br>The nurse heals the party<br>**Volcano Badge** |

### Fifty kinds and Koga

| Checkpoint | Starts at | What it does |
|---|---|---|
| `16.01` More Great Balls | Cinnabar Island, before the Pokémon Center | With Sky Dash to Saffron City<br>To the Poké Mart (50 tiles)<br>To the clerk (3 tiles)<br>Buys 51 Great Balls, or as many as there is money for<br>Out of the Poké Mart (3 tiles)<br>It is played again each time that the battle after it is lost |
| `16.02` Kinds in the Pokémon Tower | Saffron City, before the Poké Mart | With Sky Dash to Lavender Town<br>Into the Pokémon Tower (18 tiles)<br>To the stairs (12 tiles)<br>To the stairs to the third floor (18 tiles)<br>Away from the stairs (15 tiles)<br>Catches kinds that it has not caught yet, for as long as new ones show up<br>Back to the stairs (15 tiles)<br>Down the stairs (18 tiles)<br>Out of the tower (12 tiles)<br>It is played again each time that the battle after it is lost |
| `16.03` Kinds in Viridian Forest | Lavender Town, before the Pokémon Tower | With Sky Dash to Viridian City<br>Over Route 2 to the gate of the forest (60 tiles)<br>Through the gate (6 tiles)<br>Into the forest (13 tiles)<br>Catches kinds that it has not caught yet, for as long as new ones show up<br>Through the forest (143 tiles)<br>Through the gate (6 tiles)<br>It is played again each time that the battle after it is lost |
| `16.04` Kinds in Diglett's Cave | Route 2, north of the forest | With Sky Dash to Vermilion City<br>Over Route 11 to Diglett's Cave (51 tiles)<br>To the ladder (3 tiles)<br>Into the cave (6 tiles)<br>Catches kinds that it has not caught yet, for as long as new ones show up<br>Through the cave (101 tiles)<br>Out of the cave (4 tiles)<br>It is played again each time that the battle after it is lost |
| `16.05` Kinds in Rock Tunnel | Route 2, before Diglett's Cave | With Sky Dash to Cerulean City<br>To the house where Team Rocket broke in (40 tiles)<br>Out through the hole in the wall (7 tiles)<br>To the tree at the east end of the city (19 tiles)<br>The partner chops it down<br>Over Route 9 to the Pokémon Center of Route 10 (124 tiles)<br>The nurse heals the party<br>To the tree next to it (3 tiles)<br>The partner chops it down<br>Into Rock Tunnel (6 tiles)<br>Away from the door; the partner lights the cave up when it is dark (33 tiles)<br>Catches kinds that it has not caught yet, for as long as new ones show up<br>Back out (33 tiles)<br>It is played again each time that the battle after it is lost |
| `16.06` Kinds on the sea | Route 10, before Rock Tunnel | With Sky Dash to Pallet Town<br>To the water south of Pallet Town (7 tiles)<br>The partner takes the player onto the sea with Sea Skim<br>Away from the shore (2 tiles)<br>Catches kinds that it has not caught yet, for as long as new ones show up<br>On over the sea, and over the small island in it (54 tiles)<br>Onto the sea again<br>Over the sea to Cinnabar Island (29 tiles)<br>It is played again each time that the battle after it is lost |
| `16.07` Kinds in the Pokémon Mansion | the north shore of Cinnabar Island | With Sky Dash to the Pokémon Center<br>To the Pokémon Mansion (18 tiles)<br>Away from the door (14 tiles)<br>Catches kinds that it has not caught yet, for as long as new ones show up<br>Catches up to ten, for the experience<br>Out of the mansion (14 tiles)<br>Back to the Pokémon Center (18 tiles)<br>The nurse heals the party<br>It is played again each time that the battle after it is lost |
| `16.08` Koga | Cinnabar Island, before the Pokémon Center | With Sky Dash to Fuchsia City<br>Towards the gym (11 tiles)<br>Jessie and James run off, and the player finds the Gold Teeth<br>To the gym (17 tiles)<br>A man at the entrance asks for fifty kinds of Pokémon, and Koga shows himself<br>Through the mist, past the walls that nobody sees (25 tiles)<br>The battle with a trainer in the mist<br>On through the mist to Koga (53 tiles)<br>The battle with Koga (Weezing, Muk, Golbat, Venomoth)<br>Out of the gym (7 tiles)<br>**Soul Badge** |
| `16.09` Strong Push | Fuchsia City, before the gym | To the house of the Warden (24 tiles)<br>To the Warden (3 tiles)<br>He gets his Gold Teeth back, and the partner learns Strong Push<br>Out of the house (2 tiles)<br>With Sky Dash to the Pokémon Center<br>Into the Pokémon Center (2 tiles)<br>The nurse heals the party |

### Giovanni in Viridian City

| Checkpoint | Starts at | What it does |
|---|---|---|
| `17.01` The Mega Stones | Fuchsia City, before the Pokémon Center | With Sky Dash to Viridian City<br>To the rival before the gym (31 tiles)<br>The rival takes the player to Professor Oak, for the Mega Stones<br>Out of the lab (5 tiles)<br>A talk in Pallet Town<br>Away from the lab (7 tiles) |
| `17.02` Training for Giovanni | Pallet Town | With Sky Dash to Cinnabar Island<br>To the Pokémon Mansion (18 tiles)<br>Away from the door (14 tiles)<br>Catches up to fifteen, for the experience<br>Out of the mansion (14 tiles)<br>With Sky Dash to the Pokémon Center<br>Into the Pokémon Center (2 tiles)<br>The nurse heals the party<br>It is played again each time that the battle after it is lost |
| `17.03` Giovanni | Viridian City, before the Pokémon Center | To the gym (32 tiles)<br>Over the arrows on the floor to the Tamer (12 tiles)<br>The battle against him (Nidorino, Rhyhorn)<br>Over the arrows to the Ace Trainer (23 tiles)<br>The battle against him (Nidoking)<br>Over the arrows to the Black Belt (23 tiles)<br>The battle against him (Graveler)<br>To Giovanni (25 tiles)<br>The battle with Giovanni (Dugtrio, Nidoking, Rhydon, Nidoqueen)<br>Over the arrows out of the gym (52 tiles)<br>Blue waits outside<br>Away from the gym (12 tiles)<br>With Sky Dash to the Pokémon Center<br>Into the Pokémon Center (2 tiles)<br>The nurse heals the party<br>**Earth Badge** |

### Victory Road

| Checkpoint | Starts at | What it does |
|---|---|---|
| `18.01` The rival on Route 22 | Viridian City, before the Pokémon Center | Out of Viridian City to the west, onto Route 22 (61 tiles)<br>The battle with the rival (Pidgeot, Vileplume, Marowak, and Jolteon or Raichu)<br>Over Route 22 to the gate (38 tiles)<br>Through the gate, past the guard (7 tiles) |
| `18.02` Route 23 | Route 23, north of the gate | Past the guards to the water (39 tiles)<br>The partner takes the player onto the water with Sea Skim<br>Over the water, past the guards (37 tiles)<br>Past the last guards to Victory Road (45 tiles) |
| `18.03` Victory Road, the first floor | Victory Road, at the entrance | To the block of stone (11 tiles)<br>The partner makes it move, with Strong Push<br>Pushes it to the right, onto the switch<br>A wall comes down<br>To the Ace Trainer (32 tiles)<br>The battle against her (Kangaskhan, Venusaur)<br>To the ladder (21 tiles) |
| `18.04` Victory Road, the second floor | Victory Road, on the second floor | To the block of stone (13 tiles)<br>Pushes it to the left<br>Around it (2 tiles)<br>Pushes it down<br>Around it (2 tiles)<br>Pushes it to the left, onto the switch<br>A wall comes down<br>To the Juggler (9 tiles)<br>The battle against him (Hypno, Slowbro)<br>To the ladder (45 tiles) |
| `18.05` Victory Road, the third floor | Victory Road, on the third floor | To the block of stone (27 tiles)<br>Pushes it up<br>Around it to the Ace Trainer at the wall (4 tiles)<br>She heals the party<br>Around the block (2 tiles)<br>Pushes it to the left, twice<br>Around it (3 tiles)<br>Pushes it down<br>Around it (2 tiles)<br>Pushes it to the left, four times<br>Around it (2 tiles)<br>Pushes it down, three times<br>Around it (2 tiles)<br>Pushes it to the right, onto the switch<br>A wall comes down<br>To the next Ace Trainer (71 tiles)<br>The battle against her (Jynx, Golbat, Arcanine)<br>To the other block (20 tiles)<br>Pushes it into the hole<br>After it into the hole (2 tiles) |
| `18.06` Out of Victory Road | Victory Road, on the second floor, below the hole | To the block that fell down (1 tiles)<br>Pushes it all the way to the left, onto the switch<br>A wall comes down<br>To the Poke Maniac (19 tiles)<br>The battle against him (Lickitung, Onix, Blastoise)<br>To the ladder (2 tiles)<br>To the next ladder (7 tiles)<br>Out of Victory Road (12 tiles) |
| `18.07` Indigo Plateau | Indigo Plateau, before Victory Road | To the building of the Pokémon League (27 tiles)<br>The partner looks at it |

### The Pokémon League

| Checkpoint | Starts at | What it does |
|---|---|---|
| `19.01` Training for the Pokémon League | Indigo Plateau, before the building | Back to Victory Road (33 tiles)<br>Away from the entrance (12 tiles)<br>Catches up to twenty, for the experience<br>Out of Victory Road (12 tiles)<br>To the building of the Pokémon League (32 tiles)<br>It is played again each time that the battle after it is lost |
| `19.02` The Elite Four and the Champion | Indigo Plateau, before the building | Into the building (16 tiles)<br>To the nurse (7 tiles)<br>She heals the party<br>To the shop on the left (17 tiles)<br>Buys eleven Full Restores, or as many as there is money for<br>Into the Pokémon League (14 tiles)<br>To Lorelei (3 tiles)<br>The battle with Lorelei (Dewgong, Jynx, Cloyster, Lapras, Slowbro)<br>Uses Full Restores on who lost HP<br>Past her to the next room (7 tiles)<br>To Bruno (4 tiles)<br>The battle with Bruno (Onix, Hitmonchan, Hitmonlee, Machamp, Poliwrath)<br>Uses Full Restores on who lost HP<br>Past him to the next room (4 tiles)<br>To Agatha (4 tiles)<br>The battle with Agatha (Arbok, Gengar, Golbat, Weezing, Gengar)<br>Uses Full Restores on who lost HP<br>Past her to the next room (4 tiles)<br>To Lance (4 tiles)<br>The battle with Lance (Seadra, Aerodactyl, Gyarados, Charizard, Dragonite)<br>Uses Full Restores on who lost HP<br>Past him to the last room (4 tiles)<br>To the Champion: the rival (3 tiles)<br>The battle with the Champion (Pidgeot, Vileplume, Rapidash, Marowak, Slowbro, and Jolteon or Raichu), the Hall of Fame and the credits |
