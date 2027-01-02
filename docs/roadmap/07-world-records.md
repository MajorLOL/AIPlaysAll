Part of the [AIPlaysAll roadmap](../../ROADMAP.md).

## 7. Can a program of our own beat the world records?

The records:

| | Time | How |
|---|---|---|
| Best run by a person, Any% Glitchless | 1 h 59 min 34 s | pokeguy, on a Game Boy Player with Game Boy Interface. The leaderboard lists GBA, Game Boy Player, GBI and DS; the Switch versions are not on it. |
| Tool-assisted run | 1 h 44 min 17 s | mkdasher, 2013, on the emulator VBA-rr: 373,735 frames of input, with heavy manipulation of the game's random numbers (Squirtle, later a Clefable with Metronome). |

**An official record: no.** speedrun.com's rules say that "the game itself must not be altered or controlled with outside tools" and that turbo controllers "or such with non-native functions" are not allowed. A program pressing the buttons is exactly that. TASVideos publishes input files made on emulators; a run on a console is not one of those.

**The tool-assisted time: no.** That run is perfect to the frame for an hour and three quarters, made with save states and a view into the game's memory. A program that looks at a capture card cannot get there.

**Faster than the best person, unofficially: possible in principle, far away in practice.** What speaks for it:

- A long tool-assisted run has been played back on real hardware: a Pokémon Crystal run of more than 600,000 frames on a GameCube with Game Boy Interface (it lost its place once, after 32 minutes, through the drift of the game's clock, and that was fixed).
- On a console that asks a USB controller for its buttons, as the Switch does, timed playback worked in short stretches when the playback counted the console's video frames (a Wii U and an RP2040 board); over the air it was off by up to two frames.
- Pokémon Automation's RNG programs hit one chosen moment on the retail Switch versions after calibrating: the seed is set by when a button is pressed on the title screen, and its guide's example is 8 advances late and one seed off at the first try, on target at the next.
- A program does not get tired. Where people play thousands of attempts for one lucky run, it can play twelve two-hour attempts a day and keep the best, and it can do what the published route says it leaves out ("not optimized for RNG manipulation").

What stands in the way:

- The gap between a perfect run and the best person is only 15 minutes in two hours. The Auto Story is not near that kind of play: it looks at the screen after nearly everything it does (a walk of four tiles in the grass takes 3.3 seconds, of which one second is walking), it trains for 46 hours, and it takes Charmander.
- It would be another program, not a faster Auto Story: the speedrun route (Squirtle, no training, X items, Rare Candies, Repels, the bicycle), played by the clock in stretches of timed presses, looking at the video only where the game gives a clear sign to find its place again.
- The Switch versions run the game in Nintendo's own emulator: its timing has to be measured, nothing of the Game Boy Advance runs can be assumed.
- Every stretch has to be tested on the console, and a run stops at the first press that falls a frame late.

The order to go about it, each step useful by itself:

1. **Measure** (build 4): the Input Timing Test tells how much the delay between a press and its effect varies on this controller board, console and capture card, and whether a press can be aimed at a frame. Without that, nothing by the clock can be planned.
2. **Take the waits out of the Auto Story** where the game gives a sign: "Faster battles" (build 4), "Shorter looks in the grass" (build 5, see below), running.
3. **X items instead of levels** (section 2): from 57 hours to under 20. Checked since: the X items save a few levels only; the option "Short story" (section 2, point 2) saves 8 to 20 hours (13 to 20 with Charmander, 14 to 20 with Squirtle, 8 to 11 with Bulbasaur) by hardly training the team, calculated and not yet run on a console.
4. **A speedrun mode** for one stretch first, for instance from the bedroom to the first rival battle: timed presses, the video as the check. Compare with the same stretch in a record run's video.
5. **The whole route** stretch by stretch, then the random numbers (the starter's stats from the title screen, as Pokémon Automation's Starter RNG does), then many attempts.

A fair guess: steps 1 to 3 are weeks, and bring a story that plays in less than a day. Steps 4 and 5 are months of test runs, with a first whole run somewhere around 3 to 4 hours. Coming under 1 h 59 min 34 s would take much more than that again, and may not be reachable through a capture card at all; the Input Timing Test is the first thing that can tell.

One thing would be new either way: no program-played run of FireRed or LeafGreen on a console turned up in this search. The first one that finishes at speedrun pace has no time to beat.

### What the logs of the test runs already tell (13 November)

The Input Timing Test has not run yet. Three things can be read from the logs of the Auto Story itself.

**Where the time of a run goes.** The run of 12 to 13 November (9.4 hours: six hours of training for the League, the Elite Four and the Champion, then 26 tries at Zapdos) counted its own time by activity:

| Activity | Minutes | Share |
|---|---|---|
| Battles (415), and reading text, moves and species names | 309 | 55% |
| Walking the route | 92 | 16% |
| Walks along the grass while training (1,614) | 85 | 15% |
| Menus, healing, saving, resets, flying, single steps | 42 | 7% |
| The rest | 36 | 6% |

**The look after a walk in the grass.** After every walk along the grass the program watched 1.5 seconds for a battle to start. Of the 1,614 walks, 1,266 ended without one and waited the whole time: 32 minutes of the run. Of the 348 battles, the video saw 343 start during the walk itself; that look found the other 5, 1.3 seconds after the walk. The game decides on a wild battle in the frame a step ends, and what follows changes the whole picture every frame until the screen is black (two fades to gray and back, then the transition). So a screen that stays the same for 0.3 seconds has no battle starting. **Build 5, experimental:** the option "Shorter looks in the grass" of the Auto Story and the Level Trainer ends the look then. About one second less for each walk without a battle: 23 minutes of that run. With "Faster battles" (about 5 seconds for each battle that is not a catch, some 30 minutes of that run) the two would have taken a little under an hour off the 9.4, if they work as meant. "Faster battles" has run on a console since (see below); "Shorter looks in the grass" has not.

**Walking by the clock.** A walk is one held press, timed to the tile (16 frames a tile), and the video counts the tiles after it. In the logs of 8 to 13 November the video could count 15,009 of them:

| | Walks | Exactly the tiles asked for | Short | A tile too far |
|---|---|---|---|---|
| Along the grass (up to 4 tiles) | 7,330 | 7,329 | 1 | 0 |
| On the route (1 to 41 tiles) | 7,679 | 7,464 | 215 | 0 |

The short ones are not the clock. 100 of the 215 are walks over rock stairs: the steps in front of the Indigo Plateau and the two ends of Nugget Bridge. On those tiles the game itself walks slower, 23 frames a tile instead of 16 (`PlayerIsMovingOnRockStairs` in its source). A walk over four of them came out two tiles short 83 times of 85 and one tile short the other two times; a walk over two of them one tile short, 14 times of 14. One stair tile fits in the spare time of a press (19 walks of 20). The program sees the missing tiles on the video and walks them. A clock that counts the stairs would not have to, and the script's generator knows where they are (it does not let the player run there). Another 22 are one walk in the Power Plant, two tiles short all 22 times: the Max Repel wears off on it, and the game shows "REPEL's effect wore off…" and takes the text away again by itself because a direction is held. And 79 are walks that did not start at all, 58 of them single steps and most of those at the same four places; those have not been looked into. Along the grass a timed walk came out right 7,329 times of 7,330, and no walk went a tile too far.

Between two walks the program takes 0.8 seconds (the median of 6,973 walks that were followed straight by another): it lets the last step end, counts the tiles on the video and waits for a still picture. The game needs up to a quarter of a second of that. In these logs the pauses add up to 87 minutes, next to 163 minutes of held presses. **December 2026:** of those 0.8 seconds, 0.2 to 0.25 went to a second wait for a still picture after the video had already seen the player stand still at the end of the walk before. A walk that starts right after such a walk, with no input in between, now takes its first picture at once (the log counts these at the end of a run); for the 15,000 walks of a story that is some 50 minutes, if it holds on the console.

So for step 4, walking by the clock is not what stands in the way on this controller board and console: the clock has to count the rock stairs and the steps of a Repel, and it can chain the presses where the program now stops to look. What a speed mode has to solve is what is not walking: more than half of a run is battles, and the texts, menus and fades between them have no fixed length yet. That is what the Input Timing Test and "Faster battles" are for.

### Where a wild battle's time goes (December 2026)

A training battle of the log of 12 December 2026 (Victory Road, a ZUBAT down with one CUT) took 39 seconds from the walk that started it to the player free to move. About 15 of those are the game; the rest was the program:

- **The end.** After the last text the loop waited 6 seconds (times the wait factor: 9) for anything of a battle, found nothing, and then opened the start menu to see that the player was free: some 10 seconds. "Faster battles" was on, but the fade to black it watches for was seen in only 59 of 509 battles in the end-of-run lines of the reports (14 of 151, 6 of 39, 39 of 293, 0 of 26): the fade is short, and the program is often reading text while it goes by. **Now** a wild battle whose EXP text was read (not a catch) only looks 1.5 seconds for more (a level up, a new move: each shows within a moment of the A before it), then tries the start menu at once (+ only: it does nothing in a battle or an evolution, and no B before the menu is seen). A trainer battle does the same after its money text ("PLAYER got $480 for winning!"), except where a scene follows (the Champion); a gym leader's words after the battle cost the two presses of + for nothing. Part of "Faster battles"; the end-of-run line counts these ends and the looks that did not open the menu.
- **Reading each text before the A.** The text of every box with the arrow was read (1.5 to 2 seconds) before the A that moves it on, three or four times a battle. Whatever it says, it gets the A, so **now** the picture is taken, the A goes at once, and the text is read while the next line prints.
- **Reading the foe's name** (some 0.6 seconds, and in the training log of 11 December twice in a row at the start of each battle). **Now** a name in the foe's HP box that looks as one read before is that species again (the same look as the move names; never for the two NIDORANs or a legendary).
- **Reading the four move names every turn** (1.2 to 1.6 seconds). **Now** a name that looks as it did when it was last read (64 by 8 cells of brightness, every cell within the video's noise; another name differs by whole letters: 175 and more of 255, the same name at most 4 on Pokemon Automation's test pictures, also recompressed as JPEG) is that move again.

Together some 12 to 14 seconds of a 39-second battle, if they hold on the console: about a third of what a training battle takes, and the 46 hours of training of a story are mostly such battles (Route 24 in December: some 52 seconds a battle with the walks between).

### Scenes and the nurse (December 2026)

More waits by the clock where the screen tells, part of "Faster battles":

- **The end of a scene.** A story has some 600 scenes (every talk ends in one). After its last text the program waited a second (times the wait factor) for more, then opened the start menu to see that the player was free. **Now** a scene whose last page was pressed away waits half a second, then presses + once: the menu opens only when the player is free. Where the scene goes on (someone walks off, a battle starts) the menu stays shut and the scene is followed as before. The end-of-run line counts both.
- **The nurse.** Each heal took some 16 seconds in the logs of 11 December: 8 seconds of A, 5 of B, then the end of the scene, by the clock. The game needs about half of that, and a training heals every five to eight minutes. **Now** A goes only up to her YES/NO box, then B for her texts and + now and then: the start menu opens the moment she is done (no A after the YES: on a free player it talks to her again). Without the box or the menu, the old way takes over. **On a console it never worked** (21 to 23 December): 19 heals, none quicker than before (16.2 seconds). Her YES/NO box is not where every other question of the game has its box, but 8 pixels further to the left and a third narrower (her script asks for a list of choices, not for the game's own YES/NO box), so the program never saw it. And her letters are red, as the arrow of a page that waits is, so the A came too early. **Since then** her box is looked for at its own place, letters do not count as the arrow any more, and an A goes only to a page that waits for it. A start menu that opens sooner than her machine needs is not taken for a heal; after three heals without her box the run goes on with the old way. Tried on screens of three Pokémon Centers drawn from the game's own data, not on a console yet.
- **The end of a save.** 18 seconds each in the logs of 11 December (a training saves after each heal): a second to see whether the start menu was open (times the wait factor), then 4 seconds of waiting and 1.5 of B by the clock after the game began to write, then the start menu again. **Now** a fifth of a second for the first look, and after the game begins to write, B and + now and then until the start menu opens. On a console (23 December): 41 of 41 saves, 3.1 seconds after the YES.
- **A move without PP** was looked for 0.4 seconds times the wait factor each turn (up to 1.2 seconds); its red PP shows the moment the cursor is on it: **now** 0.3 seconds.

The tool `frlg_storygen log-time SerialPrograms.log` counts battles, heals, saves and scenes from the log (count, total, mean, median) and the pauses after each kind of line: the numbers to compare before and after. On the reports of December 2026: a battle 49.5 s on average, a heal 16.7 s, a save 17.7 s, a scene 7.0 s.

**Only the lead trains (section 2, point 2) does not hold up.** `frlg_storygen team-sim --gauntlet` with Charmander's line alone: 0% through the League at level 74, 80 or 85 (Lorelei, Lance and the Champion stop it), against 90% for the team of the plan (still 0%, against 100%, since the simulation was corrected on 24 December 2026). The team's training stays.
