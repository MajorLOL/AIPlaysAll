# AIPlaysAll: what to test on real hardware

New to AIPlaysAll? Install it first with [QUICKSTART.md](QUICKSTART.md).

Most of AIPlaysAll is built and tested by GitHub Actions on every change, but on a build machine: no console, no capture card, no board, no phone. The items below have **only been compiled and checked against made-up input**. Each one says what to do and what you should see. Tick what works, and report what does not.

Only test what you have. One item done well helps more than ten done in a hurry.

## Before you start

- Use the newest build (the program updates itself, or see the Releases page). Write the build number (`0.3.0.N`, in the title bar) in your report.
- **How to report:** in the program, the log's **Copy for Claude** button copies the log (a long one becomes a file). Open an issue on GitHub with the form **Bug report (testers)** ([new issue](https://github.com/MajorLOL/AIPlaysAll/issues/new?template=bug_report.yml)), with: the item's number below, what you saw, the build number, and the log or the self-test report. A short screen recording helps a lot when something moves wrong.
- **It worked?** Tell us that too, with the form **Hardware report** ([new hardware report](https://github.com/MajorLOL/AIPlaysAll/issues/new?template=hardware_report.yml)): your run goes on the [hardware status board](HARDWARE-STATUS.md), and the next build's release notes thank you by name.
- Nothing here changes your game's save, except where an item says so (marked **deletes the save**).

## What you need besides the consoles

You never need all of this: pick the rows for the consoles you have. "Board" below always means a board flashed with Pokémon Automation's firmware; the setup flashes it.

| Device | What it is for |
|---|---|
| **A capture card** (for example an Elgato HD60 X) | The picture of every console with HDMI: Switch, PS3, PS4/PS5 and Xbox direct, Steam Deck, iPhone (through an HDMI adapter), PlayStation Classic. Two Switches at once need a card for each; two of the same kind is fine (item 1.9). Not needed for the phone, mGBA, Wii U, Vita, 3DS, or Remote Play (those come over the network, or through OBS's virtual camera). |
| **An ESP32-S3 board** (the fastest, wired) | The controller for the Switch and Switch 2, the PS3, the Steam Deck or a PC, the iPhone (as a keyboard), and the first half of the Xbox, Xbox 360, PlayStation Classic and the PS4/PS5/Xbox direct routes. One board for each console that runs at the same time. A Pico W, Pico 2 W or ESP32 also plays a Switch, wirelessly and a little slower. |
| **A Raspberry Pi Pico with OGX-Mini** (OGX-Mini-2026 for the Xbox 360) | Sits between the ESP32-S3 and an original Xbox, Xbox 360 or PlayStation Classic (items 6.2, 6.3, 6.9); not needed for any other console. Which Pico: OGX-Mini-2026 has all three modes, and its maker tests it on the **Pico W** and **Pico 2 W** (and the Waveshare RP2350-USB-A), so one Pico 2 W covers all three. The older OGX-Mini also runs on a plain Pico or Pico 2. A plain Pico has no USB port for the board: wire a USB-A socket to its pins as OGX-Mini's hardware diagram shows, or take the Waveshare RP2350-USB-A, which has one. The original Xbox also needs an Xbox-to-USB adapter cable. |
| **A wireless board plus a BlueRetro adapter** | For PS1, PS2, GameCube, N64 and Dreamcast (item 6.4): a Pico W, Pico 2 W or ESP32 as the pad, and a second plain ESP32 (not an S3) flashed with BlueRetro, or a ready-made BlueRetro adapter, in the console's controller port. |
| **A Brook Wingman XE or XB 3** | PS4/PS5 (XE) or Xbox One/Series (XB 3) direct, without Remote Play (item 6.6). Remote Play (item 6.5) needs no adapter for a PlayStation; an Xbox through Remote Play needs the Pico with OGX-Mini. |
| **An Android phone with a USB cable that carries data** | Pokémon GO and other phone games (section 5). The phone goes straight into this computer's USB; a Raspberry Pi is no longer used for it. |
| **A Raspberry Pi 4 or 5 with a 5 GHz USB Wi-Fi adapter** | The Wii U, the Pi plays the GamePad (item 6.10). The Pi's own Wi-Fi does not work. Take an adapter with the MediaTek MT7610U chip (for example Alfa AWUS036ACHM or Panda PAU0B); a TP-Link Archer T3U (RTL8812BU) is the alternative. Avoid MT7612U adapters, the Archer T2U series and 2.4 GHz-only adapters. This comes from [Vanilla's compatibility list](https://github.com/vanilla-wiiu/vanilla/wiki/Wireless-Compatibility); none of them has been tried with AIPlaysAll's bridge on a real Pi yet. Steps: [WiiU/vanilla-bridge/README.md](../WiiU/vanilla-bridge/README.md). |
| **A modded console** | Only for the parts that need one: a 3DS with Luma3DS (section 4), a Vita with HENkaku (item 6.11), and a Switch with sys-botbase for the box reader and RNG tools. Everything else works on a console as it came from the shop. |
| **A second Switch with its dock** (not a Switch Lite) | Two Switches at once (item 1.9), with a second capture card and a second ESP32-S3. Plug each card into a USB 3 port of its own, not a hub. |
| **A Titan Two** (optional) | Only to try macros written for it (item 6.12), with Gtuner IV on the computer. |
| **OBS Studio** (software, free) | Only for the picture of Remote Play or a PC game through its virtual camera (AIPlaysAll streams to Twitch itself). |

## 1. The computer, the capture card and the board

- [ ] **1.1 Self-test.** Do: run `AIPlaysAll.exe --self-test report.json` (or ask Claude's panel to run the self-test). Expect: a `report.json` and a `.txt` next to it; every line PASSED or SKIPPED, and exit code 0. A FAILED line names its part.
- [ ] **1.2 Capture card known by name.** Do: open a program with your card as the video input. Expect: the log has a line `Capture card: <your card>`, and the picture is 1080p at 60 fps (not 4K at 30) when the card can do both. Tell us your card's name if the line says it is unknown.
- [ ] **1.3 Wait times fitted to the computer.** Do: start any Switch program and let it run a few minutes; run the self-test again. Expect: the log at the start gives the measured picture (fps, age, resolution) and a wait-time factor between 1 and 3; the self-test check "Speed of the computer and the picture" gives advice that fits your PC. `AIPlaysAll-WaitTimes.json` appears in the settings folder.
- [ ] **1.4 Setup skips the board.** Do: on a fresh install with the board already flashed and plugged in, start the setup and pick Switch or Switch 2. Expect: the setup finds the board and goes straight past the board steps.
- [ ] **1.5 Input Timing Test** (FRLG, Switch). Do: in FireRed or LeafGreen, stand in the overworld and run *Pokémon FRLG > Input Timing Test*. Expect: it opens and closes the start menu a few hundred times and ends with the delay of the picture in ms (median and spread). Send us the numbers and your card.
- [ ] **1.6 Capture Card Calibration** (developer mode only; for everyone the button *Check colors* on the picture of the programs page does the same check). Do: Switch on the user-icon "Edit Background" color picker, run *Nintendo Switch > Developer Tools > Capture Card Calibration*. Expect: it walks both color pages and names your card's color profile (or prints a 3x4 transform). Send us the log lines.
- [ ] **1.7 Run health.** Do: let any program run for an hour or more. Expect: every 10 minutes a log line with the memory, the CPU, the threads and the card's fps; the line next to *Output log* stays quiet (not orange) on a computer that keeps up, and *Copy for Claude* has a block "Run health". Send us that block.
- [ ] **1.8 Two installations at once.** Do: run Pokémon GO Auto play in one installation and FRLG AutoStory in a second, each with its own board, the same capture card. Expect: both run; the second shows the card's picture with a notice instead of black, and neither takes the other's board.
- [ ] **1.9 Two Switches at once.** Do: two Switches in their docks, each with a capture card of its own (two of the same kind is fine) and a board of its own; set up installation 1 for one and installation 2 for the other, start a program in installation 2, then one in installation 1. Expect: each installation shows its own console, installation 2 stays open when the program in installation 1 starts, and after *Prepare everything* in each installation OBS has "AIPlaysAll game" and "AIPlaysAll game 2" with the two pictures. Tell us the CPU use (*Copy for Claude*).
- [ ] **1.10 NS2: Wired Pro Controller on a Switch 2** (experimental). Do: with the ESP32-S3 in the Switch 2 dock, open the controller type list of a program (no developer mode). Expect: if the board's firmware offers it, *NS2: Wired Pro Controller* is in the list; pick it, click the video and press Enter, and a controller shows up on the Switch 2 and the buttons (also GL, GR and C) do what they should. Pokémon Automation's ESP32-S3 firmware 2026102500 does not offer it yet, so for now the list shows only *NS1: Wired Pro Controller* and *NS2: Wired Controller*: tell us the firmware version (in the log, `Firmware Version`) and which NS2 types the list has.
- [ ] **1.12 Players 3 and 4 over the internet** (experimental). Do: plug a second and a third board into this computer (each its own COM port, Pokemon Automation's firmware), choose them under *Player 3* and *Player 4* in the panel *Player 2*, invite all three players and give each their own code; on the Switch open *Controllers > Change Grip/Order* and let each press L and R in turn. Expect: four controllers on the Switch, each friend moves only their own, and a program that runs on player 2's board does not stop players 3 and 4. Tell us whether each board connected (the line under its player) and the delays.
- [ ] **1.11 Player 2 over the internet** (experimental). Do: open a Switch program (or *Play with the keyboard*), click *Player 2* on the setup page, then *Invite player 2*; send a friend on another network the link and the code. They open it in Chrome, Edge or Firefox, with a gamepad or the keyboard. Expect: "Connected (peer to peer)" on both sides, the board's controller moves in the game while you play player 1 with your own controller, and the page shows the picture and a delay. Tell us what the bar of their page shows (the delay, the pictures a second, "H.264" or "JPEG", and how long a picture took to make and to unpack, and "Sound: Opus"), whether the sound keeps up with the picture,, the encoder in your log ("the picture for player 2 goes as ...") and whether it connected at all (some company or school networks block it).

## 2. Switch programs

- [ ] **2.1 FRLG AutoStory, game options** (**deletes the save**). Do: run the AutoStory with *Start a new game* on. Expect: after the save is wiped and NEW GAME starts, the program sets Text Speed Fast, Battle Scene Off and Battle Style Set by itself before its first save.
- [ ] **2.2 FRLG AutoStory, saving with slow text.** Do: set Text Speed to Slow or Mid in the game, then run the AutoStory from a save. Expect: it waits for YES/NO when it saves and does not get stuck; going on from a save, it checks the game options first. At the end the log names the last save.
- [ ] **2.3 FRLG Level Trainer.** Do: run it with a low-level Pokémon first in the party next to grass. Expect: it battles until the level you set, then stops.
- [ ] **2.4 FRLG Box Namer.** Do: give it a short box name and run it in front of the PC. Expect: the box gets that name; no other box changes.
- [ ] **2.5 FRLG Shiny Hunt - Sweet Scent.** Do: a Pokémon with Sweet Scent first in the party, in grass; run it. Expect: a battle starts each round, runs away, and the program stops on a shiny (a long run may be needed; a few rounds without a crash already helps).
- [ ] **2.6 Splatoon 3, Tableturf Battle.** Do: start a Tableturf match against the computer, then run the program. Expect: it reads your squares as yellow/orange and the other side as blue/light blue (the log shows the board), places a card each turn, and passes when nothing fits. A wrong color read is the most likely failure: send a screenshot.
- [ ] **2.7 Splatoon 3, Draw a post.** Do: open the post drawing screen and run it with a small picture. Expect: the picture is drawn dot by dot in the right place.
- [ ] **2.8 Zelda: BotW, Snowball bowling.** Do: record one throw with *Macro*, then run the program at Pondo. Expect: it plays the game again and again with your throw.
- [ ] **2.9 Animal Crossing NH, Wish on stars / Craft in bulk.** Do: run *Wish on stars* outside on a night with shooting stars; *Craft in bulk* at a workbench. Expect: a wish on each star; the same recipe crafted until the materials run out.
- [ ] **2.10 Box Reader** (modded Switch with sys-botbase 3 only). Do: in Scarlet/Violet or Legends: Z-A, run *Box Reader (modded Switch only)*. Expect: every box listed (species, nickname, level, shiny) and matching the game.
- [ ] **2.11 Legends: Arceus Seed Finder.** Do: give it the EC, PID and IVs of a wild Pokémon (typed in, or read over sys-botbase). Expect: a seed in about half a minute, and shiny rolls that match what you see in the game.
- [ ] **2.12 FRLG Starter RNG, Find the target myself.** Do: turn on *Find the target myself*, give your TID and the SID list of SID Helper, and run it. Expect: it picks a target, and after a starter that is not shiny the log says which SIDs are ruled out (*SIDs Ruled Out*) and it picks the next; it stops at a shiny or when no SID is left.
- [ ] **2.13 FRLG shiny hunts, Encounters per Species.** Do: in Shiny Hunt Overworld, Fishing or Sweet Scent, set the game language under *Encounters per Species* and run it. Expect: *Seen this run* on the page and the log count each species that appears, and the names match the game.
- [ ] **2.14 FRLG AI Plays in another language** (Spanish, French, German or Italian game). Do: leave *Game language* on *Automatic* and start AI Plays in the overworld. Expect: it presses START and B once at the start and the log names your game's language; Claude is not let through a menu it may not use (for example the PC's release).
- [ ] **2.15 FRLG AutoStory, Mt. Moon.** Do: run the AutoStory from the save before Mt. Moon. Expect: it runs from wild battles when its attacks run low (the log counts the PP), beats Super Nerd Miguel, and takes the fossil that fits the starter (or the one set under *Fossil at Mt. Moon*).
- [ ] **2.16 FRLG AI Plays, the first real run** ([issue #21](https://github.com/MajorLOL/AIPlaysAll/issues/21)). Do: with your API key in the panel *Claude*, FireRed or LeafGreen in the overworld, *Model* on the smallest, *Stop after actions* on 50 and *Stop at a cost of* on 0.50; first open a menu and run *Measure the timing first*, then give the goal "Walk to the Pokémon Center and heal the team". Expect: the measured delay is a sensible number (tell us it), Claude's actions move the player the way the log says, the line under the video shows the tokens and the cost, and it stops by itself at the goal or at one of the two limits. Send *Copy for Claude* and how far it got.

## 3. FireRed and LeafGreen on mGBA (no Switch needed)

- [ ] **3.1 mGBA as a console.** Do: follow [mGBA/README.md](../mGBA/README.md) (mGBA 0.10.5+, load `bridge.lua`, pick *mGBA Link* and *TCP: mGBA Link*). Expect: the game picture fills the video area, and a button pressed in the program moves the game.
- [ ] **3.2 AutoStory on mGBA.** Do: Device "GBA Emulator (mGBA)", run the AutoStory from a new game. Expect: it plays the intro and the first route like on a Switch.
- [ ] **3.3 Memory reader.** Do: run FRLG *AI Plays* on mGBA. Expect: the log after each action has the team (species, level, HP), the badges, the Pokédex and the money, and they match the game.
- [ ] **3.4 Memory reader in the AutoStory.** Do: run the FRLG AutoStory on mGBA from a save after Brock. Expect: at the start of each segment a log line `Game memory (mGBA): ...` with the team, the badges and the money as the game has them, and no red line about the badges. Started on a segment before the save's last badge (or after it), the log says the save does not fit the segment.

## 4. Nintendo 3DS (Luma3DS with InputRedirection and NTR-HR)

- [ ] **4.1 Connect the 3DS.** Do: run *Connect the 3DS* with the 3DS's address. Expect: a picture of both screens saved, and the test button pressed on the 3DS.
- [ ] **4.2 Touch screen.** Do: run 3DS *AI Plays* with a goal that needs a touch (for example, open the map in Ultra Sun). Expect: the touch lands where Claude aimed on the lower screen.
- [ ] **4.3 Ultra Sun and Ultra Moon, Shiny Hunt - Soft Reset.** Do: save in front of a standing Pokémon (a legendary or an Ultra Beast) and run it. Expect: the game soft-resets each round, the battle starts, and the log gives the time each battle takes to start; a shiny takes about 1.5 s longer and stops the program.

## 5. Phone on this computer's USB

- [ ] **5.1 Phone on USB in the setup.** Do: turn on USB debugging, plug the phone into this computer, pick *Android phone* in the setup and press *Test the connection*. Expect: the first time adb and scrcpy's server are downloaded with progress, the phone asks to allow this computer, then the test says *Connected to <phone> over USB*.
- [ ] **5.2 Connect the phone.** Do: run *Android games > Connect the phone*. Expect: a picture of the phone's screen saved.
- [ ] **5.3 Live picture over USB.** Do: open a phone program and watch the live picture. Expect: the video input is *Phone (USB)*, the picture comes as H.264 video (tens of pictures a second) and keeps going past three minutes.
- [ ] **5.4 Phone picture on the stream.** Do: in the Twitch panel, part *Stream*, set *The game on the stream* to *The phone* and start the stream while the phone runs. Expect: the stream shows the phone's picture and plays its sound.
- [ ] **5.5 An old Pi address.** Do: start a build with an installation whose phone still had the address of a Raspberry Pi. Expect: the log says the phone now uses USB, and the setup has *Android phone* (USB) picked.
- [ ] **5.6 Pokémon GO Auto play.** Do: run *Auto play* with a start time of now and a limit of 30 minutes (GO Battle League first off). Expect: it goes through every Pokémon GO app on the phone in turn, stops by itself at the limit without an error window, and a stuck game gives a test log zip in `Debug`.
- [ ] **5.7 Eggs and reward Pokémon.** Do: have an egg and a free incubator, and a GO Pass reward that is a Pokémon; run *Auto play*. Expect: within 30 minutes the egg with the fewest km is in the free incubator (never one that costs PokéCoins), and the reward Pokémon is met with START ENCOUNTER and caught.
- [ ] **5.8 Your Pokémon and teams** (Who plays: AIPlaysAll). Do: run it once. Expect: it searches the storage, and the log gives the best team for each league; a GO Battle League run then uses that team.
- [ ] **5.9 GO Battle League party.** Do: run *GO Battle League* with a party that has a Pokémon with only one charged attack. Expect: the log names the Pokémon of the party screen, and that charged attack (the one button in the middle) is thrown.
- [ ] **5.10 Unplug and plug in again.** Do: during *Auto play*, pull the phone's USB cable out for a few seconds and put it back. Expect: the run says the phone is gone, then goes on (or stops with a clear message) without hanging.

## 6. Other consoles

Each is described in [CONSOLES.md](CONSOLES.md). For any of them: do the setup for that console, then run its *AI Plays* with a simple goal in a menu, and *Measure the timing first*. Expect: the board is found, the cursor moves the way Claude asks, and the measured delay is a sensible number (tell us the number).

- [ ] **6.1 PlayStation 3** (ESP32-S3 as NS1: Wired Controller, straight in).
- [ ] **6.2 Original Xbox** (ESP32-S3 into a Pico with OGX-Mini).
- [ ] **6.3 Xbox 360** (ESP32-S3 into a Pico with OGX-Mini-2026).
- [ ] **6.4 Retro through BlueRetro** (PS1, PS2, GameCube, N64, Dreamcast). First check only that a wireless board pairs with BlueRetro at all: that is not known yet.
- [ ] **6.5 PS4/PS5 or Xbox through Remote Play** (board as the PC's pad, OBS Virtual Camera as the picture).
- [ ] **6.6 PS4/PS5 or Xbox One/Series direct** (Brook Wingman adapter).
- [ ] **6.7 Steam Deck and PC** (ESP32-S3 as a USB pad). Also *Forza Horizon > Drive on its own* on a track made for it.
- [ ] **6.8 iPhone** (ESP32-S3 as a keyboard, Full Keyboard Access on).
- [ ] **6.9 PlayStation Classic** (Pico with OGX-Mini in its PS Classic mode).
- [ ] **6.10 Wii U** (Raspberry Pi with a 5 GHz USB Wi-Fi adapter as the GamePad). Testers wanted. Steps: [WiiU/vanilla-bridge/README.md](../WiiU/vanilla-bridge/README.md). Send with your report: the AIPlaysAll log, `~/wiiu-bridge.log` and `~/vanilla-pipe.log` from the Pi, and the two pictures in the folder `WiiU`.
- [ ] **6.11 PlayStation Vita** (HENkaku with vita-agent-bridge).
- [ ] **6.12 Titan Two.** Do: record a macro with a Pro Controller, then *Macro > Write a script for a Titan Two*, and compile the `.gpc` in Gtuner IV. Expect: it compiles without errors, and on the console ZL+MINUS starts and stops the macro.

## 7. Streaming and Discord

- [ ] **7.1 No OBS any more.** Do: look at the top bar. Expect: Start stream, the Twitch logo and the Discord logo; no OBS logo (OBS was taken out on 13 December 2026).
- [ ] **7.2 Stop asks first.** Do: while live, click the red live button. Expect: the panel asks "Stop the stream?" first (option *Ask before the stream stops*), and Stop ends the stream.
- [ ] **7.3 Stream to Twitch.** Do: in the Twitch panel, part *Stream*, give your stream key and press Start stream in the top bar. Expect: the stream is live on Twitch at 720p30 with picture and sound, and stops cleanly. After 10 minutes live, send the block **Where the processor goes** of Copy for Claude: its part *Direct stream* says what the stream costs (its thread, the milliseconds of each picture, fps and kbps to the server, pictures left out), and the line *Room left* says how much of the PC is still free.
- [ ] **7.4 Chat detours.** Do: turn on *Let the chat deviate*, run the FRLG AutoStory and type `!detour <idea>` in the chat. Expect: the vote shows on the overlay, AI Plays carries out the winner for at most 10 minutes, then the AutoStory goes on.
- [ ] **7.5 Discord.** Do: add a webhook in the Discord panel and turn on the status. Expect: a message in the channel, and your Discord status shows what runs.
- [ ] **7.6 Log in with Twitch again.** Do: Twitch logo, tab *Steps*, **Log in with Twitch** with the channel's own account, approve the code on twitch.tv/activate; then tab *Debug*, **Test the connection**. Expect: the test lists the scopes `chat:read chat:edit channel:manage:broadcast clips:edit` and the account is your channel.
- [ ] **7.7 Title and category.** Do: in the tab *Settings* of the Twitch panel leave *Set the category and title* on and fill in *Title of the stream* (for example `{game} plays itself | !help`), then start the FRLG AutoStory (live or not). Expect: within a few seconds the tab *Debug* and the log say "The stream is set to the category Pokémon FireRed/LeafGreen and the title ...", and the Twitch dashboard shows that category and title.
- [ ] **7.8 Stream markers.** Do: while live with the AutoStory running and *Let the chat deviate* on, let a `!detour` win (item 7.4). Twitch: *Settings > Stream > Store past broadcasts* must be on. Expect: the tab *Debug* says "Stream marker: Detour: ...", and after the stream the marker is in the past broadcast (Video Producer, or the Highlighter). The chat test without a game makes no markers.
- [ ] **7.9 Clips.** Do: stay live with the AutoStory until it wins a badge (or a shiny shows up). Expect: a marker and "Clip of ... Badge won: https://clips.twitch.tv/..." in the tab *Debug* and the log, at most one clip a minute; the link opens a clip of the last seconds.

### 7.10 A full test stream, in this order

One evening, about an hour, everything of 13 December 2026 at once. Run what you usually run (the FRLG AutoStory, and the other installations you keep open), so the numbers are real. Do the steps in this order; each line says what you should see and what to send afterwards. Steps marked *(new build)* need a build with the stream changes of that day (PRs #541, #542 and the pause card); skip them on an older build.

1. [ ] **Key and connection.** Twitch panel, part *Stream*: *Save the stream key*; tab *Debug*: **Test the connection**. See: the test says Twitch's server answers. Send: the tab *Debug* (Copy).
2. [ ] **Start.** Start the FRLG AutoStory, then **Start stream** in the top bar. See: within 10 s the button turns red (live) and twitch.tv shows the game at 720p30 with sound. Send: the log lines that start with "Stream without OBS".
3. [ ] **Picture and chat column.** Watch the stream on your phone. See: the game fills the left at full height without black edges; a column on the right with the card on top and the chat below it; your own chat line shows there within a few seconds. Send: a photo of the phone.
4. [ ] **Commands.** Type `!help`, then `!rules` *(new build)*, then `!detour talk to the nurse`. See: an answer to each in the chat; the detour's vote on the card; AI Plays carries out the winner (at most 10 minutes), then the AutoStory goes on. `!detour save the game` is refused *(new build)*. Send: the tab *Debug*.
5. [ ] **Marker and clip.** During the detour of step 4. See: "Stream marker: Detour: ..." in the tab *Debug*. Later a badge (step 6) gives "Clip of ... Badge won: https://clips.twitch.tv/...". Send: the tab *Debug*, and say whether the clip shows the fight.
6. [ ] **Badges on the card** *(new build)*. Let the AutoStory win a gym. See: the new badge lights up under the chat card right after the win, not minutes later; the card also shows the last save and the play time. Send: a photo of the card.
7. [ ] **Pause card** *(new build)*. Stop the AutoStory (Stop), stay live. See: the card says the run is paused, with the reason and `!help`; the game picture stays. Then start the AutoStory again: the card goes back to the story. Send: a photo of the paused card.
8. [ ] **No picture** *(new build)*. Pull the HDMI cable of the capture card for 10 s, then put it back. See: after a few seconds a notice "no picture" on the stream instead of a frozen picture; it goes away when the picture is back. Send: the log lines of those seconds.
9. [ ] **Discord.** With the webhook and the status on (item 7.5). See: a message "Stream live" when you started (step 2), and one when the AutoStory stopped (step 7, *new build*). Send: a screenshot of the channel.
10. [ ] **What it costs.** After at least 30 minutes live, press **Copy for Claude**. See: in *Where the processor goes* a part *Direct stream* (its thread as a part of the PC, the milliseconds of each picture, fps and kbps to the server, pictures left out) and a line *Room left* with a verdict (*Enough*, *Tight* or *No room*). Send: the blocks **Run health** and **Where the processor goes**.
11. [ ] **Stop.** Click the red live button. See: it asks "Stop the stream?" first; Stop ends it, twitch.tv goes offline within a minute, and the past broadcast has the marker of step 5. Send: the log lines "Stream without OBS: stopping / stopped".
