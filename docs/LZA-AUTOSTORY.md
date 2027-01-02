# Legends: Z-A Auto Story

*Experimental.* Plays Pokémon Legends: Z-A from a new game through Main Mission 3, in the game's own tile under **Story**, and then Main Missions 4 to 42 with [Follow the Story](#after-main-mission-3-follow-the-story). The part up to Main Mission 3 comes from [dayfine](https://github.com/dayfine/Arduino-Source) (MIT), who played it on their own Switch. With AIPlaysAll a tester played it from a new game to the end of checkpoint 03.11 on a Switch in 42 minutes (31 December 2026). What comes after it has not been played through on a console yet: [items 2.22 and 2.23 of the test list](HARDWARE-TESTS.md) say what to try.

- [Before you start](#before-you-start)
- [When something goes wrong](#when-something-goes-wrong)
- [The free Vivillon](#the-free-vivillon)
- [Gift codes: Xerneas, Yveltal and items](#gift-codes-xerneas-yveltal-and-items)
- [After Main Mission 3: Follow the Story](#after-main-mission-3-follow-the-story)
- [Main Missions 4 to 42, chapter by chapter](#main-missions-4-to-42-chapter-by-chapter)
- [The checkpoints](#the-checkpoints)
- [Adding the next part of the story yourself](#adding-the-next-part-of-the-story-yourself)

## Before you start

1. A new game needs a user of the console **without a save of this game**. The program never deletes a save; a second user on the Switch is the safe way to try it.
2. Put the game among the first 8 tiles of the HOME screen. A new game starts from any screen: the program presses HOME, closes the game that runs (save in it first) and starts Legends: Z-A.
3. Set *Game Language*, *Player Look*, *Player Name* and *Starter*. For a run that goes on from a save, set the language too: a part that fast travels reads the names of the places in it.
4. *Checkpoints* is the part of the story to play, from the start to the end checkpoint. Start with `01.00a` for a new game.

After every autosave of the game the program sets the start checkpoint to it. To go on after a stop, press Start again.

A run that ends at the last checkpoint goes on by itself with what [Follow the Story](#after-main-mission-3-follow-the-story) does, unless *Go on after the last checkpoint* is off. When it stops after that point, go on with the program *Follow the Story*: the Auto Story knows no save after its last checkpoint.

## When something goes wrong

A step that fails does not stop the run at once. The program loads the game's last autosave, looks where that is, and plays on from there, as often as *Attempts per Checkpoint* says. It counts again from zero after every save further on. If it does not find the HOME screen or the tile of the game, it keeps a picture of what it saw for the test log. When it stops for good, it takes a picture of the screen, goes to HOME (so that nothing can attack the player while it stands still) and says at which checkpoint and step it was.

With *Start again by itself after an error* AIPlaysAll then presses Start again after a minute, at most 3 times an hour. When the board came loose from the computer, it waits until the board is back.

## The free Vivillon

*Experimental: tried on dayfine's pictures of the screens and in a made-up game, not on a console with AIPlaysAll yet.* Until **26 February 2027, 01:59 UTC** every save gets a Vivillon with the Poke Ball pattern for free ([Nintendo and The Pokémon Company](https://plza-news.pokemon-home.com/en/page/50.html)). It is a Mystery Gift, and Link Play has the Mystery Gifts once Mable gives you the Rewards of her research in Main Mission 3. That is the last checkpoint of the Auto Story, so a run from a new game gets there by itself.

- **The Auto Story** saves the game after its last checkpoint and gets the gift, unless *Get the free Vivillon* is off, and then goes on with the story. When it does not work, it says why and goes on all the same. It stops only when the Vivillon was received and the game could not be saved after it.
- **A save that is further on** gets it with the program *Claim Mystery Gifts* on the same tile: set *Game Language*, stand on the overworld and press Start. It enters [gift codes](#gift-codes-xerneas-yveltal-and-items) too: turn the other gifts off when you want only the Vivillon in this save.

What it needs: the console on the Internet, and its user linked to a Nintendo Account. Nintendo Switch Online and a code are not needed. The gift goes to the party, or to the boxes when the party is full. Each save gets it once.

## Gift codes: Xerneas, Yveltal and items

*Experimental: the keyboard is read on a real picture of a Switch and on one of a Switch 2, and the rest is tried in a made-up game, not on a console with AIPlaysAll yet. The way is the one of dayfine's GamePilot, which entered a code on a Switch.* The program *Claim Mystery Gifts* types these codes for you. They are the ones that were out on 1 January 2027:

| Code | Gift | Until |
|---|---|---|
| `CELEBRATE30TH` | a shiny Xerneas, level 100 | 7 January 2027 |
| `ENJ0YH0L1DAYS` | a shiny Yveltal, level 100 | 4 February 2027 |
| `PREPAR1NG` | 5 Max Revive, 10 Full Restore and 10 Ultra Ball | 31 March 2027 |

- **A code works only once, also when you play on another save.** That is what the game says when a code is entered again. Load the save that you want the gift in, and turn off what you do not want there.
- New codes go in *Other codes*, with a comma between them. Capitals, spaces and hyphens do not matter. No code has the letters I, O and Z: the keyboard of the console has no such keys, so an I is typed as 1 and an O as 0.
- The program gets one gift after the other, saves the game after each, and says at the end what came of every one. After two failures in a row it stops, and names the gifts that it did not try. It leaves out a code once its last day is more than two days ago.
- It needs the same as the free Vivillon: a save after Mable's Rewards in Main Mission 3, the Internet and a linked Nintendo Account.
- The keyboard of the console can be dark or light, with its letters as in English, German or French. On the light keyboard of a Switch 2 the program does not see which key is selected. It then counts its steps from the 1, where the keyboard opens. When the game gives nothing for a code there, or the program stops at the keyboard, enter it by hand: Link Play, Mystery Gift, *Get with Code/Password*.
- The Auto Story does not enter codes by itself, because each works only once.

## After Main Mission 3: Follow the Story

*Experimental. It is tried in a made-up game on the computer that has the real map of the city. The one run on a console (31 December 2026, before it had the map) did not get to Main Mission 4; what stopped it there is repaired, but not tried on a console again.* A second program on the same tile, **Follow the Story**, plays Main Missions 4 to 42 from any save after Main Mission 3, and the Auto Story goes on this way after its last checkpoint.

It is made the way the [Auto Story of FireRed and LeafGreen](FRLG-AUTOSTORY.md) is: the story stands in it chapter by chapter, with the places to go to and the ways to them, and a generator writes that together with [the chapters below](#main-missions-4-to-42-chapter-by-chapter). One thing cannot be the same. FireRed always does the same after the same buttons, so there every press is worked out beforehand. In Legends: Z-A people walk through the city and battles are played in real time. So here the program knows *where* to go and *what* happens there, and it finds out by the picture how it goes: the minimap shows where the player is, on the streets and on the roofs.

**Before you start**

1. In the game, keep *Minimap Rotation* in the options on **Fixed** (it starts that way: north stays at the top). The program cannot find its way on a map that turns.
2. Set *Game Language*: the program reads the names of the places it flies to.
3. *Main Mission* is the number of the mission that the story is at, as the mission list of the game shows it. Once you filled in a number, it goes up with the story while the program plays, so the next Start goes on from there. With 0 the program finds out by itself at every Start, from the places that the game points at, which can take a while; the 0 stays. Fill the number in when the game points at nothing at that moment.
4. Save, stand outside in the city and press Start. A team that is a few levels above the story helps more than any option. Keep Poké Balls and some free places in the boxes: a few missions end with a Pokémon to catch.

**What it does**

- **On the way.** It goes to the marker of the mission over the streets, around the buildings and through the gates of the zones. Where the marker stands on a roof, in a yard or behind an arcade, it knows the way: up a ladder, by Holovator, in a glide or through the passage. A building without a known way it tries by the ladders near it.
- **At the place.** It presses A at the prompt, reads on through the talks and answers the questions that have a right answer, such as the password and the quiz of Main Mission 14.
- **Side missions that the story asks for** it does too: those of Main Mission 5, and the ones that get a Holovator going for Main Missions 27 and 34.
- **Missions that come in any order,** such as Main Missions 11, 12 and 13: it does the one that the game points at, and then the others.
- **A Pokémon to catch.** It sends out the whole team in turn, beats the Pokémon and throws Poké Balls. One that walks around in a Wild Zone gets a ball first, because an attack may beat it. When that one gets away, the story goes on without it. The program does not read which Pokémon it caught or beat there: when the story does not go on after it, it goes back and tries again, at most twice. When six battles with one of the story end with a ball and it is still not caught, it stops: there may be no Poké Balls left.
- **The story waits for ticket points?** With *Z-A Royale* on it waits for the night, goes to a Battle Zone and battles there until the story goes on, for at most 10 nights.
- **Low on HP?** It flies to a Pokémon Center.
- **A battle that it keeps losing?** After four losses it trains for 20 minutes in the Wild Zone that fits the mission best, at most three times.
- **A menu that it does not know?** It takes the first answer. When the same question comes back it presses B, and after that it tries the next answers. An elevator that brings it back to the same floor gets another floor. In a shop it presses B, so it should not buy anything.
- **It cannot get to the mission?** It tries the other way when there is one, then again from another side, and with a flight to another Pokémon Center. Then it loads the last save and goes on from there, which takes about two minutes.
- **It still cannot go on?** After that load it also tries a night of the Z-A Royale, five times from other sides in all, before it loads the save again, as often as *Loads of the save* says. It does not load it after 15 lost battles in one mission, when it cannot catch a Pokémon that the story needs, or a second time when still no mission shows, because a load would not change that. Then it goes to HOME, so that nothing can attack, and says what to do yourself. Do that and press Start again.

**What you may have to do yourself.** Nobody has walked these ways with the program yet. *Not sure* in the chapters below marks the ones that are the most likely to go wrong; what to do there by hand stands beside them. The parts to watch:

- the insides of buildings, which the minimap does not show: the sewers of Main Missions 19 and 20 and the labs of Main Mission 35;
- Main Mission 37: the scaffolds and the roofs that are only there in that mission;
- what stands under *Before it* in a chapter, such as giving a Pokémon its Mega Stone: the program does not do that;
- a Rogue Mega Evolution that it keeps losing.

**Mega Dimension,** the expansion, has a program of its own on the same tile: [Auto Story: Mega Dimension](LZA-MEGA-DIMENSION.md).

## Main Missions 4 to 42, chapter by chapter

<!-- lza-storygen:begin -->

### Main Mission 3: A New Life in Lumiose City

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **Back to Hotel Z, for the end of the mission.** Only what comes after the talk with Mable, where the Auto Story ends. The way out of the Pokémon Research Lab is by the elevator. The boulders that your rival tells about in front of it can wait. | Through the streets. | |

### Main Mission 4: Battling in the Z-A Royale

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To your rival in front of Hotel Z.** The mission begins with a dinner in the lobby. Then go outside, where your rival waits in the courtyard. | Through the streets. | |
| 2 | **Through the arch into the battle zone.** The way out of the courtyard is the arch under the hotel. | Through the streets. | |
| 3 | **The first three Trainers of the Z-A Royale.** Three wins are enough for the first ticket. Your rival stands nearby and heals your Pokémon. | Battles in the Z-A Royale at night until the story goes on. | |
| 4 | **To your rival at Vert Pokémon Center.** | Through the streets. | |
| 5 | **To Zach for the promotion match.** Zach fights with Slowpoke, Pidgey and Pikachu, up to level 9. | Through the streets. | |
| 6 | **Back to Hotel Z.** A talk and a dinner in the lobby end the mission. | Through the streets. | |

### Main Mission 5: The City in the Shadow of Prism Tower

Before it:

- Have some Poké Balls and a free place in the party: a side mission asks for a Pikachu.
- For the Sableye of a side mission, have a move that is not Normal, Fighting or Psychic.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To your rival at the ladder behind Hotel Z.** From your room, take the elevator to the lobby and go outside. Your rival runs ahead into the corner of the courtyard behind the hotel. | Through the streets. | |
| 2 | **Your rival breaks the crystals in front of the ladder.** Talk to your rival once more: the second row and then the first make them break the crystals for you. | Through the streets; by itself, without a marker. By hand, when the program does not get past it: Face the crystals at the foot of the ladder, hold ZL and use a damaging move until they break. Or talk to your rival, take the second row and then the first. | |
| 3 | **Up the ladder to the narrow walkway.** Up the ladder, north-west across the roof, and down one step to the next roof. | Over the roofs: ladder, drop (and another way). By hand, when the program does not get past it: Climb the ladder in the corner behind Hotel Z, cross the roof to the north-west and jump down to the lower roof. The narrow walkway over the street begins at its north side. | |
| 4 | **Over the walkway to the view of Prism Tower.** Your rival waits on the roof on the other side. Crystals on the way can be broken with any damaging move. | Over the roofs: ladder, drop. By hand, when the program does not get past it: Cross the narrow walkway and go on over the roof to your rival. If crystals are in the way, hold ZL and use a damaging move until they break. | |
| 5 | **To the edge of the last roof.** North over the roofs and down one step. Your rival is already in the street below. | Over the roofs: ladder, drop. By hand, when the program does not get past it: Go north over the roofs, down one step, to the edge above the canal. | |
| 6 | **The jump down into the street.** Run straight off the edge to the north: nothing happens to you, the Rotom Phone catches you. | Over the roofs: ladder, drop. By hand, when the program does not get past it: Run off the north edge of the roof, into the street beside the canal. No button is needed. | |
| 7 | **To your rival at the Nouveau Café.** Any drink is good. | Through the streets. | |
| 8 | **Past Centrico Pokémon Center.** A talk begins by itself on the way. | Through the streets. | |
| 9 | **To Josée at Rouge Plaza.** A battle against Machop and Meditite, up to level 11. | Through the streets. | |
| 10 | **Catch a Pikachu in Wild Zone 3.** A side mission of this mission trades a Pikachu, and here it is close by: the south-east lawn of Rouge Plaza, level 6 to 8. *A Pokémon to catch.* *Part of a side mission.* | Through the streets; by itself, without a marker. By hand, when the program does not get past it: Catch a Pikachu on the south-east lawn of Wild Zone 3. Put it in the party and do not evolve it. | |
| 11 | **To the Looker Bureau.** Emma asks you inside for help with three side missions. Then leave by the door. | Through the streets. | |
| 12 | **To the man with the big Bunnelby, near Rouge Plaza.** He runs off to an alley east of the cemetery. If the game offers to guide you there, accept it. *Part of a side mission.* | Through the streets; by itself, without a marker. | |
| 13 | **To the client at the west gate of the cemetery.** A lost ring is to be found in the cemetery, which is Wild Zone 4. *Part of a side mission.* | Through the streets; by itself, without a marker. | |
| 14 | **The ring at the far end of the cemetery.** Examine the bare ground at the end of the path in the north-east. A Sableye attacks: Normal, Fighting and Psychic moves do nothing to it. *Part of a side mission.* | Through the streets; by itself, without a marker. By hand, when the program does not get past it: Follow the cemetery path to its north-east end, press A at the bare patch of ground, take the first row and beat the Sableye. | |
| 15 | **The ring back to the client at the gate.** *Part of a side mission.* | Through the streets; by itself, without a marker. | |
| 16 | **Into the alley with the big Bunnelby.** The alley is a yard inside the block east of the cemetery. Ghost moves do nothing to the Bunnelby, level 10. *Part of a side mission.* | Through the streets: passage (and another way); by itself, without a marker. By hand, when the program does not get past it: Turn on the guide of this side mission in the mission list and follow its marker into the yard of the block just east of the cemetery. Talk to the man there and beat the Bunnelby. | not sure |
| 17 | **To the man in the alley again.** The talk may come by itself after the battle. It ends this side mission. *Part of a side mission.* | Through the streets: passage (and another way); by itself, without a marker. By hand, when the program does not get past it: Talk to the man in the alley once more. If the side mission is already done, go on with the next one. | not sure |
| 18 | **To the woman in the Passage du Palais.** The covered arcade is in the block of Rouge Pokémon Center, and she stands near its west entrance. The first talk only says what she wants: a Pikachu. *Part of a side mission.* | Through the streets: passage; by itself, without a marker. By hand, when the program does not get past it: Turn on the guide of this side mission, go into the arcade behind Rouge Pokémon Center by its west entrance and talk to the woman. | |
| 19 | **The trade with her: a Pikachu for a Heracross.** Talk to her once more with the Pikachu in the party. The first row says yes, then a list opens. *Part of a side mission.* | Through the streets: passage; by itself, without a marker. By hand, when the program does not get past it: Talk to the woman again, take the first row and choose Pikachu in the list. | |
| 20 | **Back to Emma in the Looker Bureau.** Go inside and talk to Emma when all three side missions are done. | Through the streets. | |
| 21 | **To Emma in the little park beside the Bureau.** A battle against her Mareep, level 15. | Through the streets. | |

### Main Mission 6: Reaching Rank X

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **3,000 points in the Z-A Royale.** A new battle zone has opened. The points buy the ticket for the next promotion match. | Battles in the Z-A Royale at night until the story goes on. | |
| 2 | **To Yvon in the middle of Bleu Plaza.** Down the stairs, in the round garden. The Pokémon there go up to level 16. | Through the streets. | |
| 3 | **Back to Hotel Z.** | Through the streets. | |

### Main Mission 7: Reaching Rank W

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To Naveen in the courtyard of Hotel Z.** Take the elevator to the lobby and go outside. Naveen fights with Pokémon up to level 17. | Through the streets. | |
| 2 | **4,000 points in the Z-A Royale.** | Battles in the Z-A Royale at night until the story goes on. | |
| 3 | **To Xavi in the courtyard of Académie Étoile.** The school has two yards, one behind the other, and Xavi stands in the big one. His Pokémon go up to level 21. | Through the streets: passage. By hand, when the program does not get past it: Go into Académie Étoile by the front entrance in the small garden at its south-west end. Go straight on through the first yard and under the covered walkway to the big yard. Xavi stands in the middle of it. | |
| 4 | **Back to Hotel Z.** | Through the streets. | |

### Main Mission 8: Reaching Rank V

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To Lida in the yard south of Wild Zone 2.** First AZ gives you things of Lida in the lobby. The yard is inside the large block south of Wild Zone 2, in Vert Sector 5. Lida fights at once, with Pokémon up to level 23. | Through the streets: passage (and another way). By hand, when the program does not get past it: South of Wild Zone 2, go through the archway into the narrow street, and from there through a passage in the house on your left into the yard. Talk to Lida. | not sure |
| 2 | **5,000 points in the Z-A Royale.** By day, a bench lets you wait until night. | Battles in the Z-A Royale at night until the story goes on. | |
| 3 | **To Rintaro in Restaurant Le Nah.** Go inside and talk to Rintaro, with the ticket. His Pokémon go up to level 26. | Through the streets. | |

### Main Mission 9: Chase That Mysterious Pokémon!

Before it:

- Have at most five Pokémon in the party: Absol joins you at the end, and the next mission needs it there.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **After the black Pokémon, along the canal.** It waits for you now and then, and losing it is no failure: the game walks you back to it. Then you fight as Lucario: use its moves, dodge the red ring and Mega Evolve when the gauge is full. After a loss the battle can go on with the damage kept. | Through the streets. By hand, when the program does not get past it: Run after the black Pokémon: over the steps north of the restaurant, around the end of the canal and west along its other side, up to the house with the stairs. When the game walks you back, let go of the stick. | |

### Main Mission 10: The Secrets of Mega Evolution

Before it:

- Put Absol in the party and let it hold the Absolite: menu, Absol, give it an item to hold.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To your rival in front of Hotel Z, with Absol.** The battle begins only when Absol is in the party and holds the Absolite. Win or lose, the story goes on. | Through the streets. By hand, when the program does not get past it: Open the menu with X, go right to Absol in the party, press A, choose to give it an item to hold and take the Absolite from the Mega Stones. If Absol is not in the party, take it out of the Boxes first. Then talk to your rival again. | |
| 2 | **To the two Dedenne in front of Quasartico Inc.** Two wild Dedenne attack, about level 30. | Through the streets. | |
| 3 | **To the battle court behind Quasartico Inc.** The court is open on the side of the plaza. If the app of the Z-A Royale fills the screen, close it with B. | Through the streets. | |
| 4 | **6,000 points in the Z-A Royale.** The screen says how many points the ticket for Rank F needs. | Battles in the Z-A Royale at night until the story goes on. | |
| 5 | **To Vinnie on the battle court.** The promotion match: Pokémon up to level 32, the last one is a Mega Drampa. | Through the streets. | |
| 6 | **Into Quasartico Inc.** The door is at the top of the low steps. Inside, talk, look at the counter for Mega Shards, and go outside again. | Through the streets: passage. By hand, when the program does not get past it: At the counter for Mega Shards take the second row. If its shop opens, close it with B. Then leave by the same door. | |
| 7 | **To the Nouveau Café.** | Through the streets. | |
| 8 | **To the meeting in Hotel Z.** Missions 11, 12 and 13 begin here, and their order does not matter. AZ gives the Mega Stone of your first partner: let it hold it once it has evolved to the end. | Through the streets. | |
| 9 | **To Zygarde in front of Hotel Z.** Zygarde, level 33, can only be beaten, not caught. *After Main Missions 11, 12 and 13, in any order.* | Through the streets. | |
| 10 | **Into Hotel Z, the end of the mission.** A talk in the lobby ends the mission. | Through the streets. | |

### Main Mission 11: Rogue Mega Slowbro

Before it:

- A Pokémon that can Mega Evolve helps a lot here: let it hold its Mega Stone.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To your rival at the pond, south-west of Vernal Pokémon Center.** Over the lawn to a gap in the wall, and down the steps to the water. Your rival heals your Pokémon. After a loss the battle can go on with the damage kept. | Through the streets: passage. By hand, when the program does not get past it: In the park south-west of Vernal Pokémon Center, cross the lawn west of the path to the gap in the wall and go down the steps to the water. Your rival stands on the small green island on the right. | |

### Main Mission 12: Rogue Mega Camerupt

Before it:

- A Pokémon that can Mega Evolve helps a lot here: let it hold its Mega Stone.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To the building crew in Jaune Sector 3.** A battle against Tony, level 32. Then the way up the scaffold is free. | Through the streets. | |
| 2 | **Up the scaffold to Lida on the roof.** The scaffold stands on the south-east side of the house and needs more than one ladder. Lida heals your Pokémon on the roof. | Over the roofs: ladder. By hand, when the program does not get past it: Climb the ladder on the south-east side of the house, look for the next ladder on each platform, and climb on up to the roof. Talk to Lida there. | |

### Main Mission 13: Rogue Mega Victreebel

Before it:

- A Pokémon that can Mega Evolve helps a lot here: let it hold its Mega Stone.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To Naveen in the small garden, Magenta Sector 9.** The garden is open to the street. Naveen heals your Pokémon. Stay out of the poison on the ground. | Through the streets. | |

### Main Mission 14: Reaching Rank E

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To Naveen in the courtyard of Hotel Z.** In the lobby the app of the Z-A Royale may fill the screen: close it with B. Naveen fights with Pokémon up to level 33. | Through the streets. | |
| 2 | **The ticket for Rank E in the Z-A Royale.** This ticket needs 30,000 points or more, so it can take some nights. The screen says how many. | Battles in the Z-A Royale at night until the story goes on. | |
| 3 | **To Naveen in Hotel Z, with the ticket.** | Through the streets. | |
| 4 | **To Naveen at the electrical substation.** It is on the south side of the canal, across from Magenta Pokémon Center. Naveen tells you the password. | Through the streets. | |
| 5 | **To the guard at the gate, with the password.** The password takes three menus. After a mistake the guard sends you away: just talk to him again. | Through the streets. By hand, when the program does not get past it: Talk to the guard and take the third row, then the first row, then the second row. | |
| 6 | **The first question: the green area.** The quiz is answered by where you stand. A wrong side costs nothing: walk to the other one. | Through the streets; by itself, without a marker. By hand, when the program does not get past it: Run to the green area, with a check mark or a circle, on the north side, and press A. | |
| 7 | **The second question: the red area with the cross.** The red area is on the south side, past the crowd in front of the stage. | Through the streets; by itself, without a marker. By hand, when the program does not get past it: Run past the crowd on its west side to the red area with the cross, on the south side, and press A. | |
| 8 | **The third question: the green area again.** Past the crowd again, to the same place as for the first question. | Through the streets; by itself, without a marker. By hand, when the program does not get past it: Run back to the green area on the north side and press A. | |
| 9 | **To Canari at the stage.** She sends you to fetch a galette. | Through the streets. | |
| 10 | **The galette from Café Gallant.** The waiter hands it over for nothing. Any answer is good. | Through the streets. | |
| 11 | **Back to the stage with the galette.** First a battle against Mani, level 35. Then comes a question with four rows, and the last row is right. | Through the streets. By hand, when the program does not get past it: Talk at the stage, beat Mani, and answer the question that has four rows with the fourth row. | |
| 12 | **To Tarragon in Racine Construction.** Tarragon sits in the office and fights in the garage, up to level 37. Then Canari is in the small room in the far corner of the garage. Her promotion match goes up to level 39. | Through the streets. By hand, when the program does not get past it: The door of Racine Construction is on its south-east side, towards South Boulevard. Inside, talk to Tarragon at the desk. After the battle, look for Canari in the small room in the far corner of the garage. | |

### Main Mission 15: A Job for Team MZ!

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To Hotel Z, the plan with Lida.** Lida is in the room behind the lobby. Missions 16, 17 and 18 start together after her talk, in any order: choose one in the mission list, and the marker shows the way to that one. | Through the streets. | |
| 2 | **Back to Hotel Z with the news.** A phone call sends you back to the hotel. *After Main Missions 16, 17 and 18, in any order.* | Through the streets. | |

### Main Mission 16: A Rogue Mega Beedrill

Before it:

- One Pokémon in the party holds its own Mega Stone. That helps against every Rogue Mega from here on.
- One Pokémon has a move that does damage from a distance, for the spider webs.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To the rival, by the ladder behind the hotel.** The ladder is in the north corner of the hotel's yard. Your rival waits on the lower roof across from it and shows the Roto-Glide. | Over the roofs: ladder, drop. | |
| 2 | **The first glide, south-west to the next roof.** The Roto-Glide starts with A while you fall. Hold the stick towards the roof. | Over the roofs: ladder, drop, glide. By hand, when the program does not get past it: Run off the south-west edge of the roof where your rival stands, press A as soon as you fall, and steer to the lower roof in front of you. After a fall into the street, begin again at the ladder behind the hotel. | |
| 3 | **Over two spider webs to the Beedrill.** A web that is hit in the middle turns into a bridge. The battle begins when you say that you are ready; your rival heals the party first. | Over the roofs: ladder, drop, glide, something to break (and another way). By hand, when the program does not get past it: Follow the roofs west until a spider web hangs between two houses. Hit the middle of the web with a move, walk over it, and do the same with the second web a little further north. The Beedrill is on the roof of the next block, north-west of the hotel. | not sure |

### Main Mission 17: A Rogue Mega Hawlucha

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To Lida, by the Holovator on Estival Avenue.** The Holovator is on the south side of the block, near its east end. Lida waits on the roof at the west end. | Over the roofs: Holovator. | |
| 2 | **Over the scaffold to the Hawlucha.** The Hawlucha is on the north end of the block across the street. Plus Moves stop the attack that it charges. | Over the roofs: Holovator, drop (and another way). By hand, when the program does not get past it: From Lida, follow the roof north to its end, turn right and jump down to the slightly lower roof. Look along its north edge for the scaffold that crosses the street, walk over it, and go on to the north end of that building. | |

### Main Mission 18: A Rogue Mega Banette

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To Naveen in the alley north-east of the city hall.** All on the street. The Banette makes copies of itself: the real one has no small health bar, and the partner's Ariados always goes for the real one. | Through the streets. | |

### Main Mission 19: Reaching Rank D

Before it:

- A Pokémon that knows Ice Beam, as the first one in the party. Blizzard and Freeze-Dry work too. Without one, catch a Vanillite of level 35 in Wild Zone 12.
- One free place in the Boxes, for a Klefki that has to be caught.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **Points for the Challenger's Ticket.** 35,000 points in the Z-A Royale at night. | Battles in the Z-A Royale at night until the story goes on. | |
| 2 | **To the Justice Dojo, through the arch.** The dojo is a yard inside a block. Its only way in is the arch in the north side, where two members stand. Josée wants a battle. | Through the streets: passage. | |
| 3 | **To the Looker Bureau.** A talk with Emma. | Through the streets. | |
| 4 | **To Emma and Ivor, north of the city hall.** They want to know who has seen Gwynn. | Through the streets. | |
| 5 | **To the man who saw Gwynn, east of the city hall.** Many people around the city hall can be spoken to, and only one of them helps. | Through the streets; by itself, without a marker. By hand, when the program does not get past it: Talk to the people on the square east of the city hall until one of them has seen Gwynn. He stands about in the middle of the square. All the others only chat. | |
| 6 | **To the Nouveau Café on Centrico Plaza.** Say that Canari may be at Racine Construction. | Through the streets. | |
| 7 | **To Canari in Racine Construction.** A battle against Canari. Afterwards the question is which fountain she means: the one with the Clawitzer. | Through the streets. | |
| 8 | **A Vanillite for Ice Beam, in Wild Zone 12.** The fountain, the next place, has to be frozen with Ice Beam. Not needed when a Pokémon in the party already knows it. The Vanillite in Wild Zone 7 are too low to know it. *A Pokémon to catch.* | Through the streets; by itself, without a marker. By hand, when the program does not get past it: Put a Pokémon that knows Ice Beam first in the party. If you have none, catch a Vanillite of level 35 or higher on the lawn in the middle of Wild Zone 12. If the party was full, take it out of the Boxes. | |
| 9 | **To the Clawitzer fountain, through the arch.** The yard is inside a block, just north-east of the Bleu Pokémon Center. | Through the streets: passage. By hand, when the program does not get past it: From the Bleu Pokémon Center go a little north along the street, to an arch in the house on the right hand side. The fountain is in the yard behind it. To the last question, answer that you would stop the water. | |
| 10 | **Freeze the fountain.** The ice stops the water, and the basin next to the fountain runs dry. | Through the streets: passage, something to break. By hand, when the program does not get past it: Stand at the Clawitzer fountain, send out the Pokémon that knows Ice Beam, aim at the fountain with ZL and use Ice Beam. Other moves do nothing. | |
| 11 | **Down into the dry basin, to the sewer door.** Inside the sewers the way goes straight on to a locked gate. Every row of the list there has to be chosen once. | Through the streets: passage, drop. By hand, when the program does not get past it: The basin is only empty once Ice Beam has frozen the fountain. Go down the short stairs next to the fountain and into the basin. The door is in the basin's north-east wall. Inside, follow Ivor to the locked gate and look at everything that the list offers. | |
| 12 | **Sewers: the Klefki with the keys.** Emma gives ten Ultra Balls. The Klefki has to be caught, beating it is not enough. Then go back to the gate. *A Pokémon to catch.* | Through the streets: passage, drop. By hand, when the program does not get past it: Follow the Klefki up to the higher level of the sewers and catch it: throw balls at once. If it faints it comes back, and you try again. | |
| 13 | **Sewers: after the Chandelure, to Gwynn.** The Chandelure flies ahead. Gwynn wants a battle at the end, and Emma heals the party before it. | Through the streets: passage, drop. By hand, when the program does not get past it: In the room where the way ends, look at four things: the pipes, the row of machines, the electric panels and the crates. Then walk straight through the wall across from where you came in, it is not real. Follow the Chandelure to Gwynn; to the question who did it, answer that nobody did. | |
| 14 | **To Ivor in the Justice Dojo.** The battle for Rank D, against Pokémon up to level 47. | Through the streets: passage. By hand, when the program does not get past it: The story leaves you in the dry basin of the fountain. Open the map and travel to the Justice Dojo. | |

### Main Mission 20: A Request from the Rust Syndicate

Before it:

- One Pokémon has a move that does damage from a distance, for 27 crystals in the sewers.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To the gate of the Rust Syndicate.** A battle against a grunt and then one against Philippe, who stands in the gate. The party is only healed after Philippe. | Through the streets. | |
| 2 | **Into the Rust Syndicate Office.** Philippe waits at the elevator inside. Running does not work there. | Through the streets. | |
| 3 | **To Hotel Z, the next plan with Lida.** Missions 21, 22 and 23 start together, in any order. Mission 20 goes on after all three. | Through the streets. | |
| 4 | **Back to Hotel Z with the news.** A phone call brings the first of three jobs. *After Main Missions 21, 22 and 23, in any order.* | Through the streets. | |
| 5 | **To the haunted house in Bleu.** There is no marker inside. The man says so when a ghost is left. | Through the streets. By hand, when the program does not get past it: Go in at the door behind the man. In the middle of the room, beat or catch every Ghost Pokémon: Gastly, Haunter and Gengar. Then talk to the man in the corner near the door. | |
| 6 | **To the sewer door on the river bank: 27 crystals.** The door is down on the bank of the canal, below the street near the Magenta Pokémon Center. The bank is open at its two ends. No guide lists the places of the crystals. | Through the streets (and another way). By hand, when the program does not get past it: Smash all 27 Mega Crystals in the sewers with a move; the counter is at the top left. Walk along every wall, and look at all sides of the pillars and into the corners. Then talk to the grunt at the entrance. | |
| 7 | **To the battle court near Centrico Plaza.** Two battles right after each other, without healing in between. The Centrico Pokémon Center is just east of the court. | Through the streets. | |
| 8 | **To the bank.** A battle side by side with Corbeau. | Through the streets. | |
| 9 | **To Hotel Z, after the three jobs.** A short talk. | Through the streets. | |
| 10 | **To Corbeau in the Rust Syndicate Office.** Talk to Philippe at the elevator. The talk upstairs ends the mission and starts mission 24. | Through the streets. | |

### Main Mission 21: A Rogue Mega Mawile

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To the Mawile, up the scaffold on the south-east wall.** Fire and Ground moves work best. The Mawile leaves the roof for a moment to throw things from beside it. | Over the roofs: ladder, passage, glide, passage. By hand, when the program does not get past it: Climb the ladder on the south-east side of the building and follow the scaffold along the wall. Glide over the gap, climb the second ladder, and go up the ramp to the roof. Your rival waits there. | not sure |

### Main Mission 22: A Rogue Mega Barbaracle

Before it:

- One Pokémon has a move that does damage, for a block of ice. A Fire move is the safest.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To the Barbaracle, through the tunnel at the canal.** The canal is beside the second Nouveau Café truck. The way runs below the houses, where the minimap shows the city above. | Through the streets: passage, something to break, passage. By hand, when the program does not get past it: Go down the north-west stairs to the canal and into the tunnel in the wall at their foot. Turn right inside, hit the block of ice so that it turns into a bridge, and go straight on to the open yard with the pool. | |

### Main Mission 23: A Rogue Mega Ampharos

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To Naveen at the Holovator without power.** The Holovator does not work yet. Someone is watching the two of you. | Through the streets. | |
| 2 | **To Gwynn, a little further west.** A battle up to level 47. After it, Gwynn gets the Holovator to work and heals the party. | Through the streets. | |
| 3 | **By the Holovator and over the roofs to the Ampharos.** Naveen waits at the top of the ladder. Ground, Ice, Dragon and Fairy moves work well. | Over the roofs: Holovator, drop, ladder. By hand, when the program does not get past it: Take the Holovator, follow the roofs west and cross the scaffold on the way. Jump down to the lower roof, and climb the ladder in its south wall. The Ampharos is on the roof above. | |

### Main Mission 24: Reaching Rank C

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **Points for the Challenger's Ticket.** 38,000 points in the Z-A Royale at night. | Battles in the Z-A Royale at night until the story goes on. | |
| 2 | **To Corbeau in the Rust Syndicate Office.** Philippe at the elevator only lets you up with the ticket. After the battle the story goes on in Hotel Z. | Through the streets. | |
| 3 | **To Hotel Z, after the battle.** A long talk that ends the mission. Most likely it follows by itself after the battle. | Through the streets. | |

### Main Mission 25: A Showdown on the Battle Court

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To Lida and Naveen on the battle court.** First a battle against Lida, then one against Naveen, with healing in between. The openings in the fence are in the north and in the south. | Through the streets. | |

### Main Mission 26: An Invitation from the SBC

Before it:

- One Pokémon in the party holds its own Mega Stone. Without it the first battle cannot be won.
- Best one with Poison or Steel moves, such as Beedrill, Victreebel or Mawile: the opponent is a Florges.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To Asami in front of the Boutique Couture.** A single Florges of level 50. The last blow has to come from a Mega-Evolved Pokémon. | Through the streets. By hand, when the program does not get past it: Win with a Mega-Evolved Pokémon: use weak moves until the Mega Ring is full, press the right stick, and only then knock out the Florges. A win without Mega Evolution does not count; talk to Asami again and try once more. | |
| 2 | **To Lebanne in Hotel Richissime.** Straight on through the hall. A long talk without a battle. | Through the streets. | |
| 3 | **To Hotel Z, the plan with Lida.** Missions 27, 28 and 29 start together, in any order. Mission 26 goes on after all three. | Through the streets. | |
| 4 | **Back to Hotel Z with the news.** Three battles right after each other in front of the hotel: Livia, Gérald and Lebanne. Lebanne offers to heal the party before the second and the third. *After Main Missions 27, 28 and 29, in any order.* | Through the streets. | |

### Main Mission 27: A Rogue Mega Froslass

Before it:

- One Pokémon has a move that does damage, for a block of ice. A Fire move is the safest.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To the grunt at the broken Holovator (side mission 061).** The Holovator only works after this side mission. It is in a niche on the west side of the house, up a few steps. *Part of a side mission.* | Through the streets; by itself, without a marker. By hand, when the program does not get past it: Talk to the Rust Syndicate grunt in front of the red Holovator north of Wild Zone 12, and take on side mission 061. | |
| 2 | **The battle against the grunt (side mission 061).** Three Pokémon up to level 47. *Part of a side mission.* | Through the streets; by itself, without a marker. By hand, when the program does not get past it: Talk to the same grunt once more and win the battle. The Holovator behind him works from then on. | |
| 3 | **By the Holovator and over the ice bridge to the Froslass.** In the battle big icicles fall down. Stand behind one that stays when the Froslass charges its attack. | Over the roofs: Holovator, something to break (and another way). By hand, when the program does not get past it: Take the Holovator, cross the arch to the house south of it, and go to the east end of that roof. Hit the block of ice so that it turns into a bridge, cross it, and follow the roofs east and then south to the end. Break any other ice that stands in the way. | |

### Main Mission 28: A Rogue Mega Altaria

Before it:

- Pokémon with moves that reach far: the Altaria stays up in the air.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **By the Holovator north-west of Wild Zone 7 to the roof with the Altaria.** The Holovator stands on a raised terrace; the stairs are in the middle of it. Your party is healed when you say that you are ready. | Over the roofs: passage, Holovator, glide (and another way). By hand, when the program does not get past it: Go up the stairs of the curved house north-west of Wild Zone 7 and take the Holovator at its west end. Cross the roof to the north-east, run off the edge towards the Altaria and press A at once to glide over the narrow street. Farther round to the east a scaffold leads over as well. | |

### Main Mission 29: A Rogue Mega Venusaur

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To the pavilion in the park west of Jaune Pokémon Center.** The steps are on the south side of the round pavilion. In the battle, hit the brambles as soon as they grow: the Venusaur heals itself with them. Your party is not healed after this battle. | Through the streets: passage. | |

### Main Mission 30: Reaching Rank B

Before it:

- Potions and Revives for six battles: nobody heals your party between the rounds of the tournament.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **41,000 points for the Challenger's Ticket.** | Battles in the Z-A Royale at night until the story goes on. | |
| 2 | **To the tournament in Hotel Richissime.** Lebanne takes a photo first, then you meet Canari, Ivor and Corbeau. Zygarde breaks into the final and cannot be caught yet; the last battle is the promotion match against Jacinthe. | Through the streets. By hand, when the program does not get past it: Heal your party with items after every round, then talk to Lebanne at the side of the court for the next one. In the final, walk up to Zygarde on the court and take the first row. After it, heal and talk to Jacinthe herself. | |

### Main Mission 31: A Summons from Vinnie

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To Vinnie in front of Quasartico Inc.** The day begins in your room: take the elevator down, and the talk in the lobby starts the mission. After Vinnie the story goes on in the president's office; if you still stand outside, go in at the door behind him. | Through the streets. | |
| 2 | **To Hotel Z, the plan with Lida.** Talk to Lida in the room behind the lobby. Missions 32, 33 and 34 start together after it, in any order: choose one in the mission list, and the marker shows the way to that one. | Through the streets. | |
| 3 | **Back to Hotel Z with the news.** A phone call sends you back to the hotel; the answer to the last question does not matter. *After Main Missions 32, 33 and 34, in any order.* | Through the streets. | |

### Main Mission 32: A Rogue Mega Dragonite

Before it:

- A Pokémon that is out has a Water move, Confusion or Psychic, for the purple sludge in front of the Holovator.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **Through the sludge beside Café Cyclone and over the roofs to the Dragonite.** A big Dedenne may stand on the scaffold: walk past it. When the Dragonite charges up, use your strongest moves at once. | Over the roofs: something to break, passage, Holovator, ladder, glide (and another way). By hand, when the program does not get past it: Stand in front of Café Cyclone, facing it, and go left along the street: a tunnel under the houses there is closed by purple sludge. Clear it with a Water move and take the Holovator in the yard behind it. On the roof turn round, climb the scaffold, and go north to a ladder. From the plank at the north edge, glide to the lower roof across the street and follow it north to the Dragonite. | not sure |

### Main Mission 33: A Rogue Mega Tyranitar

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **Through the passage south of Hibernal Pokémon Center into the yard.** The yard is closed all round; the only way in is the passage under the house on its east side. In the battle keep off the sand, and run when the ground shakes. | Through the streets: passage. | |

### Main Mission 34: A Rogue Mega Starmie

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **Side mission 92: to the worker at the broken Holovator.** The Holovator north-west of Bleu Pokémon Center only works after this side mission, The Beldum Blockade. *Part of a side mission.* | Through the streets; by itself, without a marker. | |
| 2 | **Side mission 92: the four Beldum in front of the Holovator.** Say that you chase them away, and beat them. *Part of a side mission.* | Through the streets; by itself, without a marker. By hand, when the program does not get past it: Press A at the Beldum in front of the Holovator, take the first row and beat all four. Then read the worker's talk to the end. | |
| 3 | **By the Holovator and over the roofs to the Rust Syndicate.** He leads you over the bridge to Philippe, and the battle begins. Nobody heals your party between Philippe and the Starmie until Lida asks. | Over the roofs: Holovator. By hand, when the program does not get past it: Take the Holovator, follow the roof north-west, then turn north-east with it and go down to the lower part. The man of the Rust Syndicate stands at the scaffold bridge at the north end. | |
| 4 | **From Philippe's roof down to the Starmie.** The yard with the pool has no way in from the street. Fly to another place when the battle is over. | Over the roofs: Holovator, passage, glide (and another way). By hand, when the program does not get past it: Run off the roof on the side of the pool and press A to glide to the island in the middle, where the Starmie is. If you land beside the pool, walk through the water: it is shallow. | |

### Main Mission 35: Reaching Rank A

Before it:

- A player at the controls for Lysandre Labs, about halfway: the program cannot find the key cards there.
- A party of about level 60, with one Pokémon that holds its own Mega Stone.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To Emma in the Looker Bureau.** | Through the streets. | |
| 2 | **The battle with Emma in the garden behind her office.** Emma fights with five Pokémon up to level 58, the last one a Mega Malamar. | Through the streets. | |
| 3 | **To Mable in the Pokémon Research Lab.** Mable is in the Director's Office: take the elevator to 3F. | Through the streets. | |
| 4 | **To Grisham and Griselle at the Nouveau Café truck.** | Through the streets. | |
| 5 | **The battle with Griselle in front of Lysandre Café.** Griselle fights with five Pokémon up to level 61, the last one a Mega Pyroar. Your party is healed after it. | Through the streets. | |
| 6 | **Into Lysandre Café and through the labs below it.** Grisham opens the way behind the shelf in the café. The elevator stands straight ahead in the first room, but works only with the key. When all files are read, talk to Grisham in the café again. | Through the streets. By hand, when the program does not get past it: In the first room of the labs take the right-hand way to a glowing panel on a wall: it switches a warp panel on, the nearest warp panel leads to a sparkle on a desk, and that is Key Card A for the locked door left of the elevator. It goes on like that twice: panel, warp panel and Key Card B in the green part, then door B in its north-west, the panel far in the north, and Key Card C on the desk at the north wall of the very large room, for door C beyond its south-east corner. Behind door C beat the big Aegislash, use the last panel, take the Elevator Key from the desk, warp back to the first room, take the elevator to B3F (second row), read all four files, and go back up to the café. | not sure |
| 7 | **Back to Hotel Z, to AZ.** The talk goes on up on the roof, by itself. | Through the streets. | |
| 8 | **45,000 points for the Challenger's Ticket.** | Battles in the Z-A Royale at night until the story goes on. | |
| 9 | **To Grisham at the truck for the promotion match.** Grisham fights with six Pokémon up to level 63, the last one a Mega Charizard X. | Through the streets. | |

### Main Mission 36: Prism Tower's Dark Turn

Before it:

- Max Potions, Revives and a party of level 62 to 65, before the talk with your rival: from there to the end of mission 37 the story hardly stops.
- One Pokémon in the party holds its own Mega Stone.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To your friends and your rival in Centrico Plaza.** It is night in Hotel Z: walk to the elevator, and after the talk on the roof go out. Prepare before the battle with your rival; the story goes on even when you lose it. After it, talk to Vinnie in the plaza. | Through the streets. | |
| 2 | **From the roof down to the plaza, to the two Rogue Megas.** Follow your friends. Gengar and Heracross are beaten together with them, and the party is healed afterwards. | Through the streets. By hand, when the program does not get past it: After the film you stand on the long roof south of the plaza. Run north over it, the tower in front of you, and down to the street; or run off its east side into the avenue. Then go north into the plaza. | not sure |

### Main Mission 37: Operation Protect Lumiose

Before it:

- Max Potions and Revives: there is no shop on the way.
- A player at the controls for the scaffolds, the last roofs and the battle on the tower.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **Through the park to Ivor and Gwynn.** South along the avenue to its closed end, left up the stairs and through the park. Then Garchomp, Pidgeot and Kangaskhan are waiting. | Through the streets. | |
| 2 | **Behind Ivor to the canal.** Ivor runs ahead, north-east through the street to the water. | Through the streets. | |
| 3 | **Over the fallen wall to Canari.** Steelix and Blastoise are beaten together with Canari, and the party is healed afterwards. | Through the streets: passage (and another way). By hand, when the program does not get past it: Cross the canal on the wall that has fallen over it. On the other side turn left and go up to the street, follow the canal back to the east, take the long stairs on the left, and at the top go left between the houses. | not sure |
| 4 | **Through the scaffolds.** The scaffolds stand north-east of Prism Tower, and only in this mission. Below the hole, go down the stairs between the lamps and straight on. | Through the streets. By hand, when the program does not get past it: Go into the scaffolds by the short stairs and always follow the painted arrows: up every yellow ladder to the top and over to the platform with an item. From there glide to the opening just below the four traffic cones, climb to the top again, and jump into the large square hole. After a fall, begin again at the first ladder. | not sure |
| 5 | **Up the stairs to Jacinthe and Lebanne.** Aggron and Salamence are waiting there. | Through the streets. | |
| 6 | **Into the hall of the Galerie de la Lune to Corbeau.** Gardevoir and Gallade are waiting in the round hall. | Through the streets: passage. By hand, when the program does not get past it: Go down the stairs to the avenue and left along it. The open door is in the middle of the long house on the other side; walk straight in. | |
| 7 | **Out at the other side to Corbeau's people.** Straight on to the west, out of the hall and to the middle of the avenue. | Through the streets: passage. | |
| 8 | **Up the human ladder and over the roofs to Grisham and Griselle.** After a fall from the human ladder you can climb again at once. Metagross, Aerodactyl and Alakazam are waiting at the end. | Over the roofs: ladder, glide. By hand, when the program does not get past it: Corbeau's people stand on each other's shoulders at the house west of the avenue: press A there and hold the stick up until you stand on the roof. Turn right and follow the roofs to the west, over piles of scaffolding and the thick roots of the tower. Glide where there is a gap. | not sure |
| 9 | **Behind Zygarde up to the tower and the last battle.** Lose here and you may try again with a healed party: take the first row, and never the last one, which throws the whole mission away. The credits follow. | Over the roofs: ladder, glide. By hand, when the program does not get past it: Keep Zygarde in sight and climb after it over the roots to the top of the tall house. On the tower, beat the red and blue flowers with your own Pokémon; when they are gone hold ZL and use Zygarde's move, and run into its green circle whenever the great beam comes. At the end your bag opens: choose the Pebble, take the first row, press the right stick, and answer the last beam with Zygarde's new move. | not sure |

### Main Mission 38: The Future of Lumiose City

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **Down to the lobby and out of Hotel Z.** After the credits you wake up in your room. Take the elevator to the lobby, talk to your rival there and go outside. | Through the streets. | |
| 2 | **To Vinnie in Centrico Plaza.** Vinnie asks for a wish: only the first row goes on. This ends mission 38 and starts mission 39. | Through the streets. | |

### Main Mission 39: The Infinite Z-A Royale

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **50,000 points for the first Challenger's Ticket.** | Battles in the Z-A Royale at night until the story goes on. | |
| 2 | **To the reception of Quasartico Inc. for one reward match.** One win is enough for the story. If you lose, the ticket is gone and you need another 50,000 points. | Through the streets: passage. By hand, when the program does not get past it: Go in at the garden side of Quasartico Inc. and straight on to the woman at the reception on the right. Take the first row. | |
| 3 | **To L in the lobby of Hotel Z.** Lida calls after the first win. Missions 40 and 41 start together after the talk with L, in any order. Fourteen more wins, each for 50,000 points, would end mission 39 and bring a Floette; the story does not need them. | Through the streets. | |

### Main Mission 40: The One That Gives

Before it:

- A free place in the Boxes: without it the battle with Xerneas does not start.
- Many balls: Ultra Balls, Timer Balls, and Dusk Balls for the night.
- A Pokémon that is out has a move that breaks rocks, for Wild Zone 9.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To Mable in the Pokémon Research Lab.** Take the elevator to 3F, the Director's Office. She wants three big Pokémon of level 70 beaten or caught. | Through the streets. | |
| 2 | **The big Steelix in Wild Zone 3.** Level 70. It stands between the south gate and the middle of the garden. *A wild Pokémon to beat.* | Through the streets; by itself, without a marker. By hand, when the program does not get past it: Go into Wild Zone 3 from the south and along the middle path. The Steelix is near the middle; beat it or catch it. | |
| 3 | **The big Gallade in Wild Zone 5.** Level 70. It stands in the garden in the west of the zone. *A wild Pokémon to beat.* | Through the streets; by itself, without a marker. By hand, when the program does not get past it: Take the short stairs from the avenue into the garden in the west of Wild Zone 5. The Gallade is on the grass there, near a market stall; beat it or catch it. | |
| 4 | **The big Pangoro on a roof in Wild Zone 9.** Level 70. The rocks need a move that breaks rocks. *A wild Pokémon to beat.* | Over the roofs: something to break, ladder; by itself, without a marker. By hand, when the program does not get past it: Go into Wild Zone 9 from the south-east, turn left behind the battle court and break the rocks under the scaffold. A little farther on a tall ladder on the left leads up to the roof with the Pangoro; beat it or catch it. | |
| 5 | **Back to Mable.** Elevator to 3F again. If one of the three is still left, she names its Wild Zone. | Through the streets. | |
| 6 | **Down to the sparkle at the river in Wild Zone 11.** The sparkle is on the sand of the north bank, below the garden: down two short stairs. Press A at it, and Xerneas appears. | Through the streets. | |
| 7 | **Xerneas.** Level 75. It cannot get away for good. Steel and Poison moves hurt it most. *A Pokémon to catch.* | Through the streets. By hand, when the program does not get past it: Talk to Xerneas, beat it, and throw balls whenever you like, all through the battle. If you lose or knock it out, talk to it again. | |

### Main Mission 41: The One That Takes

Before it:

- A free place in the Boxes: without it the battle with Yveltal does not start.
- Many balls: Ultra Balls, Timer Balls, and Dusk Balls for the night.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To Grisham at the Nouveau Café truck.** | Through the streets. | |
| 2 | **To Vinnie in Quasartico Inc., three Rogue Megas one by one.** They have level 70 and you fight alone. After a loss the ones that are beaten stay beaten. | Through the streets: passage. By hand, when the program does not get past it: After the first talk Vinnie stands at his machine on the left side of the hall. Take the first row each time until Victreebel, Hawlucha and Tyranitar are beaten. The last row lets you go to heal. | |
| 3 | **Up the scaffolds to the dome of the Galerie de la Lune.** The building with the glass dome is east of the avenue, near Centrico Pokémon Center. | Over the roofs: passage, ladder, glide, ladder, glide (and another way). By hand, when the program does not get past it: Start at the left end of the scaffolds on the north-east side of the building. Go up two levels, onto the narrow beam, and let yourself fall to the deck below it; a ladder is a little farther to the north-west. From the top glide to a second ladder on the inner side, climb it, glide to the glass dome and press A at the sparkle. | not sure |
| 4 | **A second glide to the dome, to Yveltal.** Level 75. It cannot get away for good, and you stay on the dome after a loss. *A Pokémon to catch.* | Over the roofs: passage, ladder, glide, ladder, glide. By hand, when the program does not get past it: After the film you stand on the roof around the dome, looking at it: run off the edge, press A to glide to the dome, and talk to Yveltal. Beat it and throw balls whenever you like. If you lose or knock it out, talk to it again. | |

### Main Mission 42: To Keep the World in Balance

Before it:

- Missions 40 and 41 are done. Mission 39 may stay open.
- A free place in the Boxes and a Poké Ball: without the free place the battle with Zygarde does not start.
- One Pokémon in the party holds its own Mega Stone: the last form of Zygarde hardly feels plain moves.

| # | What happens | How the program gets there | How sure |
|---|---|---|---|
| 1 | **To L in the courtyard of Hotel Z.** If nothing happens in the courtyard, go into the hotel. L fights with six Pokémon up to level 80, the last one a Mega Gyarados. *After Main Missions 40 and 41, in any order.* | Through the streets. | |
| 2 | **To Zygarde under Prism Tower.** Do not stop for the wild Pokémon under the tower. After a loss the battle begins again with the first form. This is the end of the main story. *A Pokémon to catch.* | Through the streets: passage. By hand, when the program does not get past it: Walk under the tower between its two southern legs, straight to the north, and talk to Zygarde. Beat its three forms one after the other, and throw a ball only when you are told to: that ball always catches it. | |

<!-- lza-storygen:end -->

## The checkpoints

"Checked by" is how the program knows, after loading a save, that it is at this checkpoint.

| Checkpoint | What it does | Checked by |
|---|---|---|
| `01.00a` | New game choices | no save yet |
| `01.00b` | Confirm Choices to the station platform | no save yet |
| `01.01` | The platform to Main Mission 01 | the autosave before it |
| `01.02` | Main Mission 01: chase Pancham to the battle area | the autosave before it |
| `01.03` | Main Mission 01: the starter and Andi | the autosave before it |
| `02.01` | Main Mission 02: Battle Zone to Brigitte | the autosave before it |
| `02.02` | Main Mission 02: after Brigitte to Hotel Z | the autosave before it |
| `02.03` | Main Mission 02: into the Hotel Z lobby | the autosave before it |
| `02.04` | Main Mission 02: Hotel Z check-in | the autosave before it |
| `02.05` | Main Mission 02: Hotel Z elevator to Room 202 | the autosave before it |
| `02.06` | Main Mission 02: the night in Room 202 | the autosave before it |
| `02.07` | Main Mission 02: the first evening to Main Mission 03 | the autosave before it |
| `03.01` | Down to the lobby | the autosave before it |
| `03.02` | Out of Hotel Z | the autosave before it |
| `03.02b` | Battle Taunie | the autosave before it |
| `03.03` | To the rock pile scene | the screen |
| `03.03b` | Up the ladder to the rooftop scene | the autosave before it |
| `03.03c` | Off the roof to Station Front | the autosave before it |
| `03.04` | Pokémon Center, the Pokédex | the screen |
| `03.06` | To the Wild Zones card | the screen |
| `03.07` | Into Wild Zone 1: first catches | the screen |
| `03.08` | Wild Zone 1: fourth species | the screen |
| `03.08a` | Wild Zone 1: fifth species | the screen |
| `03.08b` | Out of Wild Zone 1's far gate | the screen |
| `03.09` | From Wild Zone 1's gate into the Research Lab | the screen |
| `03.10` | Up the Research Lab's elevator to the Director's Office | the autosave before it |
| `03.11` | Mable's research, the Rock Smash TM | the autosave before it |

"The autosave before it" only counts within a run, for a save the program saw the game make. When you choose such a checkpoint as the start yourself, nothing is checked: choose the one where your save really is.

## Adding the next part of the story yourself

*Follow the Story* above plays Main Missions 4 to 42 without files. Where it gets stuck, a part of your own can take over: a file with what to press and what has to be on the screen. How long to walk and what shows on the screen can only be found out on a console, so the program also plays **files of your own**, without a new build:

1. Make a folder `LegendsZA-Story` next to the program's folder `UserSettings` (for a second installation: next to the `UserSettings` in its own folder in `Installations`), and put a file such as `04.01.json` in it.
2. Go back to the list of programs and open *Auto Story* again: the checkpoint is in the lists, after the ones before it. The order is the order of the ids.
3. Choose it as start and end, with the game saved where the part begins, and press Start.
4. Change the file and press Start again. You only have to open the page again when a file is added or removed, or its id changes.

A file with the id of a built-in checkpoint takes its place. That is how to try another walk for a place where the program gets stuck on your console: copy the built-in file from [StoryData](../SerialPrograms/Source/VideoGames/PokemonLZA/Programs/AutoStory/StoryData) and change it.

A file with a mistake is not played: Start says which file, which step and what is wrong with it.

**Let an AI do it.** With *MCP server for AI agents* on in the settings, an AI agent on the same computer, such as Claude Code or Codex, sees the picture of the console and can press its buttons while no program runs. It can walk a part once, write the file, and read the log and mend the file after a try. It can press Start and Stop itself, but not choose the checkpoint: that you do for each try. Give it this page.

### The file

```json
{
  "format": "pokesim-authored-checkpoint/1",
  "game": "plza",
  "checkpoint": {
    "id": "05.01",
    "title": "What this part does",
    "events": [
      {
        "id": "to_the_center",
        "why": "a known place to start the walk from",
        "action": "fast_travel",
        "args": {"to": "vert-pokemon-center"}
      },
      {
        "id": "to_the_door",
        "why": "along the street, then left until the A prompt of the door",
        "action": "walk",
        "args": {"legs": [[0, 3000], [-90, 2500]], "end": "prompt"}
      },
      {
        "id": "inside",
        "why": "A on the prompt, and through the scene until the player can walk",
        "action": "scene",
        "args": {"press_a_first": true}
      }
    ]
  },
  "execution": {}
}
```

(This is an example of the form, not a real part of the story.) Each event has an `id` of its own, an `action`, its `args` and, for the reader, a `why`.

### The actions

| Action | What it does | Args |
|---|---|---|
| `walk` | Waits until the player can walk, then does the legs one after the other. A leg is `[turn, ms]`: turn that many degrees to the right (`-90` is left, `180` is back) from where the player looks, then go straight on for so many milliseconds *at walking speed*. The program runs (B held), 1.65 times as fast: a stretch that takes 2 seconds of running is `[0, 3300]`. Except the last leg of a walk with an `end`: that one runs on for its milliseconds in real time, or until the end shows, so it is a time limit. | `legs` (needed). `end`: go on until this shows: `"prompt"` (an A prompt), `"talk"` (press A at the first prompt), `"talk_after_legs"` (press A at the prompt after the last leg; let that one be `[turn, 0]`, so that the player does not run past), `"dialog"`, `"fade_black"`, `"fade_white"` or `"scene"`. `end_after_ms`: pass what shows in the first ms of the last leg. `heading`: face this way first, in degrees on the minimap (0 is up); only where there is a minimap, so not indoors. `wait_ms`: wait first. `held`: tilt the stick without turning the camera. |
| `scene` | Presses through talk and scenes until the player can walk again. | `button`: `"A"` (default) or `"B"` (when A would start something new). `press_a_first`: A on the prompt the player stands at. `stop_at_choice`: stop when a choice shows. `battle_start`: stop when the battle starts. `start_window_ms`: fail when no scene starts in this time. `end_on_black_fade`. |
| `choose_0`, `choose_1` | Takes the first or the second line of a choice. | |
| `story_battle` | Fights the battle that just started (after a `scene` with `battle_start`), with the options of *Battle AI*. | `allow_loss`: the story goes on after a lost battle too. |
| `plus_skip` | Holds + to skip a film, from the black fade it starts with. | |
| `fast_travel` | Opens the map and travels to a place. The place must be unlocked, and the game only opens fast travel during Main Mission 4. | `to`: the name of the place, for example `"hotel-z"`, `"vert-pokemon-center"`, `"wild-zone-3"` ([the list](../SerialPrograms/Source/VideoGames/PokemonLZA/Resources/PokemonLZA_Locations.cpp)). |
| `press` | Presses a button, whatever is on the screen. For a menu that no other action knows. | `button` (needed): `A`, `B`, `X`, `Y`, `L`, `R`, `ZL`, `ZR`, `PLUS`, `MINUS`, `LSTICK`, `RSTICK`, `UP`, `DOWN`, `LEFT`, `RIGHT`. `times`: 1 to 100. `hold_ms` (160), `release_ms` (500). |

The other actions in the built-in files (`catch_tutorial`, `run_out_of_zone_1` and so on) are made for one place in the story.

### What makes a part hold up

- **End every walk on something you can see**: a prompt, a talk, a fade. A walk that only counts milliseconds is a little off every time, and the next walk adds to it.
- **Walk against walls and into corners** where you can: the player then always ends in the same place.
- **Start from a fast travel** when a part begins somewhere in the city.
- **Let a part end where the game saves.** The log has a line `autosave badge at 12.3s in <step>` when it sees the game save. Then set `"execution": {"save": "autosave", "autosave_step": "<that step>"}`; it must be the last step.
- A start can be checked with `"start_signature"` in `execution`: `"party"` (how many Pokémon are in the party bar), `"talk_prompt"` (whether the player stands at an A prompt).
- Try it at least five times in a row before you trust it. A part that ends where the game saves can only be tried again from an earlier save: after it, the save is past it. The game's autosave cannot be switched off, so leave the last step, the one that saves, out of the file until the steps before it hold up.

**It works? Share it**: open an [issue](https://github.com/MajorLOL/AIPlaysAll/issues) with the file and the log, and it can go into the program for everyone.
