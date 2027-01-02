# Let's Go, Pikachu! and Let's Go, Eevee! Auto Story

*Experimental.* Plays the story of Pokémon: Let's Go, Pikachu! or Let's Go, Eevee! from a new game through **Misty, the S.S. Anne, Lt. Surge, the third badge, Rock Tunnel and the hideout of Team Rocket** in Celadon City, in the game's own tile under **Story**. It stops there: the rest of the story has no route yet. It was tested on recordings of the game and in a made-up game, and has not run on a console yet: [items 2.230a to 2.230v of the test list](HARDWARE-TESTS.md).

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

- **After Giovanni** there is no route: it stops in Celadon City, before the Pokémon Center, with the Silph Scope. The ghosts of the Pokémon Tower come next.
- **Healing** on the way. It goes to a Pokémon Center only where the table below says so, and uses no Potions. When the whole team faints, the game puts the player in front of one, and the checkpoint is played again from the save.
- **The AI rescue** of FireRed's Auto Story is not there: AI Plays holds a Pro Controller in its rescue, and this game takes none.
- **Throwing a ball** was never tried on a console. The program has eight ways to swing the Joy-Con, goes through them until a ball leaves the hand on the screen, and then keeps to that one. After three misses in a row it tries the next.
- **The menus** (saving, the options, the first catch, the page of the Pokédex) were checked on pictures of two public recordings, not on a console.

## How it plays

- **Walks.** The routes of FireRed come from its decompilation: the program has every map. There is none of Let's Go. So each walk was measured on a public recording of the game: how far the player went from picture to picture, and how bright the ground around the player is at each place. The program has only that brightness, and no picture of the game. The camera of this game looks down at a fixed angle, so the same place always gives the same picture. The program finds the player along the walk several times a second and holds the stick toward the place that comes next. A step too many, or a push aside, is seen and set right.
- **Lost.** When it does not know the place for a moment, it stands still and looks, on the whole walk if need be. A tunnel or the corridor of a ship looks the same every few steps: there it looks around the last place that it knew. Then it takes a few steps aside, where there is more to see. When that does not help either, it goes on from the nearest place on the walk that looks the same, and sees by the end of the tunnel whether that was right.
- **Texts and questions** are seen by their shape on the screen and not by what they say, so the language of the game does not matter. It takes the first answer.
- **Battles** go by the HP bar of the opponent: when a move takes less than a fifth of it, the next one is tried, and after that the one that took the most is used. In the gym of Brock, Double Kick comes first once the partner knows it (in place of its third move), because nothing works better against rocks. So it does against Lt. Surge, whose Pokémon take little from an electric move, and against Persian and Rhyhorn of Giovanni. Elsewhere an electric move comes first when the partner has one.
- **Two against two.** Jessie and James of Team Rocket battle with two Pokémon at once. The program gives both of yours a move, and takes the opponent that the game points at.
- **Training.** The battles of the story alone leave the partner at about level 14 in Mt. Moon, and the gym of Misty only lets in who has a Pokémon of level 15. So the program catches up to six wild Pokémon in Mt. Moon, up to six on Route 4 and, for the rival on the S.S. Anne, up to six on Route 6: a catch gives the whole party experience. With no balls left, it goes on with what it has. Lt. Surge is the hardest battle up to there: his Raichu has level 26, and the partner has about level 20 to 23 when it leaves the ship. By a rough calculation, level 20 wins about one time in six, and level 24 nine times in ten with Pikachu and one time in two with Eevee. So 06.01 catches up to twelve on Route 6 first, and after a battle that was lost it is played once more before the next try. **Attempts per Checkpoint** says how many tries there are. 07.04 does the same in the tall grass of Route 10, before Rock Tunnel: the trainers there have Pokémon of level 22 to 25. For Team Rocket it is the tall grass of Route 7, next to Celadon City: up to twelve in 08.03, before the hideout, and up to twenty in 09.02, before Giovanni.
- **The teacher.** A man in the Pokémon Center of Cerulean City teaches the partner a move that only it can learn: Zippy Zap for Pikachu, Buzzy Buzz for Eevee. It takes the place of the second move. Nothing works better against Misty.
- **The fossil** is always the Helix Fossil.
- **Bill** gets his own look back at his computer: the program walks there, turns to it and presses A until it answers.
- **Chop Down.** The captain of the S.S. Anne teaches it to the partner. It is no move of a battle and takes the place of none. The ship sails as soon as the player goes off it: there is no way back to what was left on it.
- **The tree and the trash cans.** A tree stands before the gym of Lt. Surge. The program presses A at it, and the partner chops it down; it grows again when the player goes into a building, so it is chopped down once more on the way back. The switches of the gym are always in the same two trash cans: the one in the middle, and the one right above it. The walk goes past the three trainers.
- **Ten kinds of Pokémon.** An aide of Professor Oak in a house on Route 2 teaches the partner Light Up, but only when ten kinds of Pokémon are caught. Before it goes there, the program catches kinds on Route 6 that it has not caught yet, by the name on the screen, until there are ten. It only knows the kinds of this run: after a new start of the program it counts from nothing, and catches what it finds there in ten to fifteen minutes. When the aide still wants more, the checkpoint is played again with two more kinds.
- **Rock Tunnel** is dark. The game asks whether the partner should light it up, and the program says yes. All its walks there are measured with the light on.
- **The ghosts** of the Pokémon Tower let nobody past without the Silph Scope, and Giovanni has that. So the program goes up once, for the story, and comes back later.
- **The hideout of Team Rocket** is under the Game Corner of Celadon City. The switch is behind the poster. On two floors, arrows on the ground carry the player away: the program knows each arrow on its way, steps onto it from the right side, and turns the stick toward the next tile before the player stops, so that they do not run onto the next arrow. Carried to another place, it no longer finds the walk, and the checkpoint is played again from the save. In the lift it picks the floor in the list on the screen, by the place of the yellow bar.
- **The Lift Key** lies behind a railing. The partner gets it by itself, through an air vent: the program pushes the chair below the vent and then walks the partner. After that it goes out by the stairs, to have the party healed before Giovanni.
- **Wild Pokémon** walk around in this game. When one comes in the way, the program runs from it, except where it needs one: Pewter's gym only lets in who has a Pokémon of the type Grass or Water. It catches an Oddish (Let's Go, Pikachu!) or a Bellsprout (Let's Go, Eevee!) on Route 2, by the name on the screen, and two more for the experience.

The walks and the checkpoints are made by [LGPEStoryGen](../SerialPrograms/Tools/LGPEStoryGen/README.md), and so is this page.
