# Nintendo 3DS: the guide for testers

**Everything here is experimental, and has hardly been tried on a real 3DS.** The calculations were compared with [3DSRNGTool](https://github.com/wwwwwwzx/3DSRNGTool), the program that players use for this, and the connection was tried with a made-up 3DS. So the first test, *Connect the 3DS*, is the most useful thing you can send us, also when nothing works. It takes about ten minutes.

| | What it does | What you need |
|---|---|---|
| **1. Connect the 3DS** | Tests the connection, and writes a report that you can send us | A 3DS with Luma3DS |
| **2. Shiny RNG** | Works out when a legendary, an Ultra Beast or a gift is shiny, and presses A at that moment | The same, with Ultra Sun or Ultra Moon |
| **3. Trainer ID RNG** | Starts a new game with a trainer ID that you choose | The same, and a game whose save may go |
| **4. Record My Walk** | Writes down where you walk while you play: the first step to an Auto Story for these games | The same as 2, and a piece of the story to play |
| **5. Auto Story** | Plays the beginning of a new game by itself, until your first Pokémon | The same as 2, and a game without a save |

## Before you start

- **A 3DS or 2DS of any model with Luma3DS** (custom firmware), on the same home network as your computer. Not on it yet? The guide that everybody uses is [3ds.hacks.guide](https://3ds.hacks.guide/). Changing a console is your own choice and at your own risk.
- **AIPlaysAll, the newest build.** Builds before v0.3.24.13 do not have these programs, and v0.3.28.6 and a few after it make ChirunoMod hang on an older 3DS or 2DS. The [Releases page](https://github.com/MajorLOL/AIPlaysAll/releases) does not put the builds in the order of their numbers (v0.3.24.9 stands above v0.3.24.13), so look at the number and not at the place. Already have AIPlaysAll? Choose *Every build* in **About**, and it offers you the newest one. [QUICKSTART.md](QUICKSTART.md) tells how to install it: only take this build instead of the one it names. You need no board and no capture card.
- For *Shiny RNG*, *Trainer ID RNG*, *Record My Walk* and *Auto Story*: **Pokémon Ultra Sun or Ultra Moon, version 1.2** (the newest update of the game; the title screen shows the version). A copy of your save first is wise, for example with Checkpoint.
- The picture of the 3DS on your computer is **not** needed for these four. You watch the 3DS itself, or its picture on the page if you like. Other programs do need it: [The picture of the 3DS](#the-picture-of-the-3ds).

## Turn on two things on the 3DS

**Open the game first, and then do this.** Both are off after every restart of the 3DS, and an older 3DS or 2DS (not a "New" one) also restarts when a big game such as Ultra Sun or Ultra Moon opens or closes. So do it again each time after you opened the game.

1. Open the Rosalina menu: hold **L**, press **DOWN on the D-pad** and **SELECT** together.
2. **Miscellaneous options**, then **Start InputRedirection**. This lets the computer press the buttons. The address of the 3DS, such as `192.168.1.23`, now stands at the top right of the menu.
3. Back, **Debugger options**, then **Enable debugger**. This lets the program read the random numbers of the game. It changes nothing in the memory.
4. Close the menu with **B**.

**When you are done, turn both off again** in the same menus. The 3DS can freeze when its Wi-Fi stops while they are on. While they are on, everything on your home network can use them: do not do this on a public network.

## Test 1: Connect the 3DS

1. On the 3DS, open Ultra Sun or Ultra Moon (another game is fine too, then only the connection is tested), load your save and let the player stand still. Then turn on the two things above.
2. In AIPlaysAll, open the setup (**Devices**, **New console**), choose **Nintendo 2DS/3DS** and type the address of the 3DS. **Test the connection** there looks for a program that sends the picture first. Without one, it should say that Luma3DS answers. **Continue** keeps the address, whatever the test says.
3. In the list **Nintendo 2DS/3DS**, choose **Connect the 3DS**. Nothing on the 3DS that sends the picture? Turn **Test the picture** off.
4. Press **Start**. The program connects, looks at the game for a few seconds, and presses HOME twice: the HOME menu opens and goes away again.

It should say something like this:

```
Debugger of Luma3DS: connected, version v13.3.3.
Game: found.
Memory: as expected, the seed belongs to the random numbers (place 725).
Player: Ultra Sun, a boy.
Who blinks when was clear after 6 seconds (147 readings): the player and 1 more.
Buttons: HOME stopped the game and HOME let it go on, so they arrive.
```

**Send us the report**, whatever it says. It is a text file in the folder `3DS` of the program's user files; the line *The report is saved* near the end of the log says where. Your trainer ID and the address of the 3DS are not in it.

## Test 2: Shiny RNG

Start with something quick: an Ultra Beast in its world, or a legendary in an Ultra Wormhole.

1. Stand **right in front of the Pokémon**, so that the next A starts its battle, and save. For a **legendary in an Ultra Wormhole**: stand as close as you can, looking at it, so that a small step forward starts the battle. For a **gift** or a **fossil**: after you saved, count once by hand how many presses of A it takes until *You received ...!* is on the screen (for one of the first partners that is *You chose ...!*). Have a free place in the party.
2. Reset the game with **L + R + START + SELECT**, load the save, and touch nothing more. (Or turn on **Reset the game first** and the program does it.) An older 3DS or 2DS: look in the Rosalina menu whether the two things are still on.
3. In the list **Pokémon Ultra Sun and Ultra Moon**, choose **Shiny RNG**, and set:
   - **Pokémon**: the one in front of you.
   - **You have the Shiny Charm**: this has to be right, or the calculation is wrong.
   - **Synchronize**: the nature of the first Pokémon in your party, only when its ability is Synchronize.
   - **Presses of A before the last one**: 0 when the next A starts the battle. For a **gift** or a **fossil**: the number that you counted. The game has to be reset after the counting, so that you stand at the save again.
4. Press **Start**, and touch nothing on the 3DS.

The log says which shiny comes and in how many minutes. The program **presses A by itself** at that moment. Rather press yourself? Turn **Press A at the moment** off, and go on to the last text before the battle or the gift by hand before you press **Start**: the program then only counts down in the log.

The first try often misses by a moment, because the program does not know yet how long a press takes to reach your 3DS. It measures that, resets the game and tries again. **At a shiny it stops**: catch it by hand, or go through the last texts and save.

Tell us: which Pokémon, how many resets it took, whether the Pokémon that the log named (nature and IVs) was the one you got, and send the log.

## Test 3: Trainer ID RNG

**This needs a new game.** A save on the game has to be erased for that, and that cannot be brought back: only do this when you wanted to begin again anyway. To erase it, press **UP + X + B** at the title screen.

1. Begin a new game, choose the language and go on to the **keyboard for your name**. Leave the name empty. Close the Rosalina menu with **B**: the game stands still while it is open.
2. In the list **Pokémon Ultra Sun and Ultra Moon**, choose **Trainer ID RNG**. In **Trainer ID No.** write what you want: `777***` is any ID that begins with 777. For a first test, one or two digits are enough: `**7***` comes within a few minutes.
3. Press **Start**. The program types a letter, touches the key for done and presses B, again and again. Leave the 3DS open and near the router, and do not let the computer go to sleep. A round takes about 6 seconds, so an ID with 3 wanted digits takes about 2 hours.
4. When it says so, type your name, touch the key for done and say yes. Do not go back any more.
5. The program looks which ID you got. Another one than you wanted? Then it says what to put in **Correction** for the next time.

Tell us: the ID that was expected, the ID that you got, and what the program said about the correction. That number is the thing we could not find out without a 3DS.

## Test 4: Record My Walk

**What it is for.** We want an *Auto Story* for Ultra Sun and Ultra Moon: a program that plays the story by itself, as AIPlaysAll does for other Pokémon games. For those games everybody can look up where the walls, the doors and the people are. For Ultra Sun and Ultra Moon nobody has published that, so the program has to learn the way from players. You play as you always do, and it writes down where you go. *Record My Walk* plays nothing by itself. (The beginning of a new game is the first piece that a program tries by itself: [Test 5](#test-5-auto-story).)

1. Do *Connect the 3DS* first. Its report should now also say *Objects: 8 of 8 as expected*, where the player stands and how far the story is. Something else? Send us that report: then the recording does not work yet either.
2. Load your save and stand in the world. In the list **Pokémon Ultra Sun and Ultra Moon**, choose **Record My Walk**.
3. The first time, turn on **Let the program walk a few steps first**, and stand in the open, away from tall grass and doors. The program holds the circle pad up, right, down and left for a second each. Does the player walk in those four directions? That is the first time the program moves the player by itself, so tell us.
4. Press **Start**, and play a piece of the story with few detours. Any piece helps. The beginning helps most: a new game, from the first step to the first trial. Walk, do not ride a Pokémon where you can walk.
5. Press **Stop** when you have had enough. The log says where the file is: `UltraSunMoon-walk-....jsonl`, in the folder `3DS` of the program's user files. **Send us that file**, and a word on what you played.

**What is in the file:** where you walked, the doors, the place of the goal flag of the Rotom Dex, when somebody talked to you and which buttons you pressed then, the numbers and levels of the Pokémon in a battle, and which marks of the story changed. **What is not in it:** your name, your trainer ID, the address of the 3DS, and what you type on the keyboard of the game. It is plain text, so you can look for yourself.

**One more report helps a lot.** Talk to somebody who asks a question with *Yes* and *No* (the nurse of a Pokémon Center does), leave the question open, and run *Connect the 3DS* once more. The program looks then in the memory for the question and its answers, which takes up to a minute. That is how a program can learn to answer.

You may reset the game, or close it and open it again: the program waits until it is back. On an older 3DS or 2DS the two things of the Rosalina menu have to be turned on again then.

## Test 5: Auto Story

**Experimental.** On a 2DS it chose the language and the photo (2 January 2027); everything after that was played only in a made-up game. The program plays the beginning of a new game: the language, the photo, your name, the film, the bedroom, the house, Route 1 and the choice of the first Pokémon, which gets no nickname. Then it saves and stops. The rest of the story is not in it yet. It needs no picture of the 3DS.

**This needs a game without a save.** To erase one, press **UP + X + B** at the title screen: it cannot be brought back, so only do this when you wanted to begin again anyway. The program itself never begins a new game over a save: at the menu with *CONTINUE* it stops.

1. Do *Connect the 3DS* first, as for Test 4.
2. Open the game and wait for the first screen, **the choice of the language**. Then turn on the two things in the Rosalina menu. Further already, but no Pokémon yet? That is fine too: the program goes on from where the game is.
3. In the list **Pokémon Ultra Sun and Ultra Moon**, choose **Auto Story**. Fill in the language, the photo, your name and the first Pokémon. The game does not let you change the first three later.
4. Press **Start**, do not touch the 3DS, and watch it. Nobody has published where the walls and the doors are, so the program feels its way through the house, and that can look clumsy.
5. Does the log ask you to do something, such as *walk a piece by hand*? Do it on the 3DS. The program waits, and goes on by itself when the game has moved on.

**Send us the file** that the last line of the log names, `UltraSunMoon-story-....jsonl` in the folder `3DS` of the program's user files, **also when it stopped halfway**. In it are the places where the player walked, the doors, the walls, the conversations and what changed in the story, so the next version knows the way. Your name, your trainer ID and the address of the 3DS are not in it. The program itself also remembers the way, in `UltraSunMoon-map.json` in the same folder: a second run should be faster.

Tell us: how far it came, where it asked for help, and whether the language, the photo, the name and the Pokémon were the ones you chose.

## The picture of the 3DS

*Shiny RNG*, *Trainer ID RNG*, *Record My Walk* and *Auto Story* need no picture: you can skip this for them. *Shiny Hunt - Soft Reset*, *Shiny Hunt - Gift Reset*, *Shiny Hunt - Eggs* and *AI Plays* look at the screens. A program on the 3DS sends these to the computer, and AIPlaysAll finds out by itself which one runs:

| Your 3DS | The program for it | What AIPlaysAll gets |
|---|---|---|
| New 3DS, New 2DS | [NTR-HR](https://github.com/xzn/ntr-hr), started with BootNTR Selector | Both screens, fast |
| An older 3DS or 2DS | [ChirunoMod](https://github.com/ChainSwordCS/ChirunoMod/releases) | Both screens, 1 to 2 pictures a second of each (measured on a 2DS) |

Both are separate projects. Only one program on the computer can take the picture, so close Snickerstream and other viewers first.

**ChirunoMod, step by step.** We wrote these steps from its guide and its code, and they have hardly been tried: tell us where they are wrong.

1. Download from its [newest release](https://github.com/ChainSwordCS/ChirunoMod/releases) the files `ChirunoMod.cia`, `ChLoad.cia` and `ChLoad_HIMEM.cia`, put them on the SD card and install the three with FBI.
2. On the HOME menu, start **ChLoad_HIMEM** for Sun, Moon, Ultra Sun or Ultra Moon, and **ChLoad** for other games. Such a big game restarts an older 3DS or 2DS when it opens; the HIMEM one is made for that.
3. **Open the game now, before AIPlaysAll takes the picture.** An older 3DS or 2DS can freeze when a game is opened while its picture goes to the computer (its makers say so). The light of the 3DS turns light blue when ChirunoMod waits for the computer, yellow while it waits for the Wi-Fi, and green when the computer is connected.
4. Turn on **Start InputRedirection** and **Enable debugger** in the Rosalina menu ([above](#turn-on-two-things-on-the-3ds)): they are off again after that restart. Then close the menu with B: no picture comes while it is open.
5. Open the page of the game in AIPlaysAll. After a few seconds it shows both screens by itself, with the number of pictures a second in the corner, also when no program plays. (The debugger tells AIPlaysAll that the game is open. Without it, press **Show the picture**.) Then press **Start**.

**Stop the picture** on that page takes it away, and **Show the picture** brings it back. AIPlaysAll remembers it. On an older 3DS or 2DS, stop the picture before you close the game or open another one.

*To look at both screens in a viewer, without AIPlaysAll:* Snickerstream does not know ChirunoMod, [Chokistream](https://github.com/Eiim/Chokistream/releases) does (it needs Java 17 or newer). It asks for the top screen only until you choose **Mod Settings**, set *Requested Screen* to **Both** and press **Apply**. Close it again before you press Start in AIPlaysAll.

## When something goes wrong

| What you see | What to try |
|---|---|
| *Nothing answers ... for the debugger of Luma3DS* | The 3DS says nothing at all at that address. Most often both things in the Rosalina menu are off: Luma3DS keeps the Wi-Fi on only while one of them is on, and an older 3DS or 2DS restarts when the game opens. Open the game, then turn on [the two things](#turn-on-two-things-on-the-3ds). Still nothing? Look whether the address is right (at the top right of that menu), and whether the computer and the 3DS are on the same network, and not on a guest network. |
| *The debugger of Luma3DS does not let the program in* | The 3DS answers, but its debugger does not. Is *Enable debugger* on? Is it on already? Choose *Disable debugger* and then *Enable debugger*. |
| *The memory of the game is not as expected*, or *Memory: not as expected* in the report | Is the game still starting? Go on to the title screen or further, and press **Start** again. The title screen shows the version: is it not 1.2, or is there no number (a copy of a cartridge often has no update)? Install the update from the Nintendo eShop on the 3DS. Is it 1.2 already? Send us the report and the log: the numbers in them tell us what is different. |
| *Luma3DS does not let the program into it*, or the game stands still after the program lost the connection | In the Rosalina menu, **Debugger options**: choose *Disable debugger* and then *Enable debugger*. That lets the game go on too. |
| *It is in another process* | Press **Start** again: the program has let go of it. The same again? In the Rosalina menu, **Debugger options**: choose *Disable debugger* and then *Enable debugger*. |
| *No answer from the 3DS*, on the page of the setup | *Shiny RNG*, *Trainer ID RNG*, *Record My Walk* and *Auto Story* need no picture, but the test looks for the debugger: turn on [the two things](#turn-on-two-things-on-the-3ds) first, and test again. **Continue** keeps the address, whatever the test says. |
| *No picture came*, or *it may be another program than ChirunoMod* | Close the Rosalina menu with B: no picture comes while it is open. Close Snickerstream and other viewers. Does another program for the picture run on the 3DS? Start ChirunoMod instead: [The picture of the 3DS](#the-picture-of-the-3ds). |
| *The picture comes by itself once the game is open ...*, on the page of the game | AIPlaysAll waits for the debugger of Luma3DS, because an older 3DS or 2DS can freeze when a game opens while its picture is sent. Turn on *Enable debugger*, or press **Show the picture** when the game is open. |
| *Shiny RNG* often misses while the picture is on | The picture gives the 3DS more to do. Press **Stop the picture** and try again, and tell us whether that helped. |
| The light of the 3DS keeps flashing yellow and purple, and there is *no answer* or no picture | ChirunoMod hangs: in version 0.2.2 a connection that ends within a tenth of a second does that. Hold POWER until the 3DS is off, turn it on, and start ChirunoMod again. The first builds of AIPlaysAll that knew ChirunoMod (v0.3.28.6 and a few after it) caused this themselves: take a newer one. |
| *Buttons: HOME did not stop the game* | Turn *Start InputRedirection* on again. Another program on your computer that sends buttons to the 3DS must be closed. |
| *The game is not at the keyboard for your name yet* | *Trainer ID RNG* begins at the keyboard where you type your name, not at the title and not at the choice of the language. Go on to it, and press **Start** again. Nothing was pressed. |
| *The random numbers stand still: three rounds of a letter ...* | The buttons and touches did nothing in the game. Is the Rosalina menu still open? Close it with **B**. Does it say *Stop InputRedirection* there? Then that is on. Is the keyboard for your name on the screen? |
| *The program could not find out who blinks on the screen*, or *Who blinks when was not clear* in the report | Move the player to a quieter place, save there and start again, and tell us where you were. |
| *The program saw no Pokemon come* | Look at the 3DS first: it can be the shiny. Did the A do nothing? Then this Pokémon may start its battle with a step forward and not with A (we do not know that for an Ultra Beast that you meet for the first time). Tell us which one it was. |
| *It came before the moment* | Now and then this is normal: a press of A on the way into the world came just too late. The program looks whether that one is a shiny, and tries again. Every time? Then the number of presses of A is probably too high. |
| The shiny does not come, time after time | Is the Shiny Charm set right? For a gift: is the number of presses of A right? Send the log. |
| The 3DS freezes | Hold POWER until it goes off. Tell us what was on: InputRedirection, the debugger, NTR-HR or ChirunoMod. |

## Where to send it

- On [our Discord](https://discord.gg/Nph2NBR4cr), in #bug-reports, or
- on GitHub, with the form [Hardware report](https://github.com/MajorLOL/AIPlaysAll/issues/new?template=hardware_report.yml) when it worked, or [Bug report](https://github.com/MajorLOL/AIPlaysAll/issues/new?template=bug_report.yml) when it did not.

Send the report of *Connect the 3DS*, the log (**Copy for AI** under the log), and which 3DS you have (New or old, and the version of Luma3DS). Say which name you want on the [list of testers](TESTERS.md), or that you want none.

## What nobody knows yet

- Whether Luma3DS lets the program read the memory **while the game goes on**. On an older 2DS with Luma3DS v13.5 it does (2 January 2027); another 3DS was not tried. If not, the program holds the game for a moment at every reading, and the report says so.
- Whether the picture on the page makes *Shiny RNG* and *Trainer ID RNG* less exact on an older 3DS or 2DS.
- How long a press takes over Wi-Fi, and how much that changes. A 3DS close to the router is best.
- By how many places the trainer ID is off.
- Whether the places of the story in the memory are right on a real 3DS. Others found them with the game in an emulator; the report of *Connect the 3DS* compares eight of them with what they should be.
- Whether a program can walk well enough over Wi-Fi to follow a recorded way. The four steps at the beginning of *Record My Walk* are the first answer, and the house in *Auto Story* is the second. One minute of the story can never be played this way: the first Ultra Warp Ride is steered by tilting the 3DS.
- Whether the debugger, InputRedirection and the program that sends the picture go on together for hours. In a test of 20 seconds on an older 2DS they did, with ChirunoMod (2 January 2027).
- How well the picture of ChirunoMod comes in with AIPlaysAll: an older 2DS gave two to three pictures a second of each screen, with Ultra Sun open at a screen that hardly moved (2 January 2027). In a battle it can be less, and no hunt was tried with it yet.
- Whether an older 3DS or 2DS also restarts when the game is **reset** with L + R + START + SELECT. Then *Shiny RNG* cannot go on after its first try there, and ChirunoMod may have to be started again. Tell us what you see.

The other programs for the 3DS, such as *Shiny Hunt - Soft Reset* and *AI Plays*, do need [the picture of the 3DS](#the-picture-of-the-3ds); more about them is in [CONSOLES.md](CONSOLES.md). All tests for the 3DS are in section 4 of [HARDWARE-TESTS.md](HARDWARE-TESTS.md).
