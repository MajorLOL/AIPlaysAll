# Quick start for testers

One page to get AIPlaysAll running and to tell us what went wrong. It is written for Windows; the Linux and macOS builds are experimental and have their own page, [LINUX-MAC.md](LINUX-MAC.md). Almost everything besides the Nintendo Switch is experimental, so a report of what you tried is worth as much as a run that works.

## 1. Download and install

1. Download `AIPlaysAll-Windows.zip` from the [latest release](https://github.com/MajorLOL/AIPlaysAll/releases/latest) ([which build is which](../README.md#which-build-to-take)). It needs Windows 10 version 1809 or newer (64-bit).
2. Unzip it into a folder of its own, for example `C:\AIPlaysAll`. Not in `Program Files` or a OneDrive folder: the program writes its settings, logs and error pictures next to itself.
3. Run `AIPlaysAll.exe`. The build is not signed, so Windows may show "Windows protected your PC": click **More info**, then **Run anyway**. Before that, check that the zip is the one we built: open a Command Prompt in the folder with the zip and run `certutil -hashfile AIPlaysAll-Windows.zip SHA256`. The long number it prints must be the same as the SHA-256 at the bottom of the release's text. If you have the [GitHub CLI](https://cli.github.com/), `gh attestation verify AIPlaysAll-Windows.zip --repo MajorLOL/AIPlaysAll` also checks that this repository's own workflow built it (see [SECURITY.md](../SECURITY.md#checking-a-download)).
4. At the first start the program downloads Pokémon Automation's resources (the pictures it reads games with, and the board firmware). Leave it online for that.

Newer builds are offered by the program itself (at the start, as **Update &lt;build&gt;** at the bottom of the side bar while it is open, or in **About**), and your settings are kept. In **About** you also choose which builds you are offered: the stable ones, the betas, or every build.

## 2. The setup

The first start leads you through it. Have the console, the board and the capture card plugged in first.

1. **Language.**
2. **Console.** For the Switch, the programs detect the console themselves; the choice is only kept.
3. **Board** (the microcontroller that acts as the controller: Pico W, Pico 2 W, ESP32 or ESP32-S3). Pick it, follow the steps, and let the setup install the drivers and flash the firmware. Pick the board's serial port. On a Switch whose board already works, the setup says "Everything is already set up" and skips this.
4. **Capture card.** Pick the card that shows this console; its live picture is next to the list. Each installation keeps its own card. (Not asked for a phone, a console over the network or Remote Play.)
5. **Game.** Its programs open right away.

After the setup the window opens on **Games**. The cross on the left is the menu: **Games** up, **Devices** left (your consoles, boards and capture cards), **Together** right (the stream, players and the link trade), **Runs** down, and in the middle **Now**, with what plays. **Say what you want** (Ctrl+K) finds everything by name.

You can change the capture card later on the page with the programs, in the video list next to the picture. Use 1080p at 60 fps (better than 4K at 30). A card that can give 120 fps (Elgato HD60 X) is kept to 60 by default (Settings, Advanced, Video Pipeline, *At most 60 fps from the capture card*): no console sends more, and 120 is twice the work for the computer.

Several users on a Switch 2? When a program closes a game and starts it again, a Switch 2 always picks the first user (a Switch 1 keeps the one that played last). If another user plays, pick **Nintendo Switch** in the list of games, open **Nintendo Switch Settings** and set *User Profile Position* to that user, counted from the left (1 = the first).

To check everything at once: **About**, then **Run the self-test**. It checks the capture card, the board, the timing, the resources and more, without pressing anything.

Shiny hunts that record a video on the Switch (the option *Take Video*) press Capture on the console. Without a microSD card a Switch 1 keeps only 100 videos and 1,000 screenshots; once that is full, Capture does nothing and the shiny has no video on the Switch. Delete old ones in the Album, or put a microSD card in the Switch. The picture and the clip that AIPlaysAll sends to Discord come from the capture card and are saved on the computer (`Screenshots/ShinyClips`), so they do not depend on this.

## 3. Your first program: FireRed / LeafGreen Auto Story

Auto Story plays the story of Pokémon FireRed or LeafGreen on the Switch by itself. It is a beta.

1. The game must be in **English** or **Spanish** (Spanish is new and experimental). Leave the option *Game language* on *Automatic*: the program reads the language from the game's menu.
2. Pick **FireRed and LeafGreen**, then **Auto Story**, and open its options.
3. Choose the **Starter** and the **Game** (FireRed or LeafGreen).
4. To play from the very beginning, turn on **Start a new game**. This **deletes the save on the cartridge**, and it cannot be brought back. The program then plays the intro, sets the game options itself (Text Speed Fast, Battle Scene Off, Battle Style Set) and saves in the bedroom.
5. Press **Start**.

The story is cut into **segments** (C0_01, C0_02, ...) of **steps**. After each save the program sets **Start at segment** and **Start at step** to that save, so to go on later, leave them as they are and press Start again. The log also says where the last save was: "Saved. To go on from this save later: ...". What each segment does and where the player stands when it starts: [FRLG-AUTOSTORY.md](FRLG-AUTOSTORY.md).

## 4. Reporting a problem

When something goes wrong, please send us:

1. **The test log zip.** After a program stops with an error, Explorer shows a zip in the folder `Debug`: it holds the debug report, the pictures of the error, the video of the last seconds before it, the end of the log and the last save. Is the program stuck without stopping, or did it do something else wrong? Press **Copy for AI** on the page with the programs, also while it runs: that makes the same zip, with a picture of what the console shows at that moment. Send that zip, and items 2 and 3 are already in it.
2. **The debug report.** On the page with the programs, under the log: **Copy for AI** copies it for an AI chat (a long report as a file, `AIPlaysAll-debug-....md`, in the folder `Debug`, next to the zip). On its right: how many resets back to the save Auto Story did, and the retries set. It holds the build, your system, the program, its options and the log. Names in paths, keys and passwords are taken out.
3. **The pictures of the error.** In the AIPlaysAll folder: `ErrorDumps` (for example `PlayerDoesNotMove_*.png`) and `ErrorReportsLocal`. Nothing is sent by itself.
4. **What you saw.** The console, the board, the capture card, the game, and what happened on the screen. A phone video of the TV helps a lot.
5. **The self-test**, if the problem is with the picture, the board or the sound: **About**, **Run the self-test**, then **Copy the report**.

First look at the error card of the programs page: it says what is wrong and what you can do, step by step. Does that not solve it? The quickest way: **Report on GitHub** on that card. Your browser opens the bug report form already filled in (build, program, console, board and card, the error, the last save; no folder or account name), and the test log zip is copied: press Ctrl+V in the field *Debug report*, look it over and press **Submit**. You need a GitHub account; the program sends nothing by itself. You can also open a [bug report on GitHub](https://github.com/MajorLOL/AIPlaysAll/issues/new?template=bug_report.yml) by hand: its form asks for each of these, and you can drag the files and pictures into it. Or post them in #bug-reports on the [AIPlaysAll Discord](https://discord.gg/Nph2NBR4cr), or send them to the person who gave you the build.

## More

- Every console and what it needs: [CONSOLES.md](CONSOLES.md).
- A Nintendo 3DS with Luma3DS: [3DS-TESTING.md](3DS-TESTING.md), three short tests (experimental).
- Streaming to Twitch: [STREAMING.md](STREAMING.md).
- Playing online with automation can get an account banned: read "At your own risk" in the [README](../README.md).
