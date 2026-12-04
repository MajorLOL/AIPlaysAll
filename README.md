# AIPlaysAll

<img src="IconResource/aiplaysall-logo.png" width="560" alt="AIPlaysAll: four blue direction keys around a round button with a play sign, and the name AIPlaysAll">

Automatic controller input for every console, and for a phone. Run programs, record macros, let Claude play, or build and fix programs with Claude.

A program of AIPlaysAll plays a game by itself. It watches the game (through a capture card, a stream or the device's own pictures) and presses the buttons (through a controller board such as an ESP32, a Raspberry Pi, or the network). The Nintendo Switch is supported the way Pokémon Automation supports it, with its many Pokémon programs; more than a dozen other consoles and the phone are new and **experimental** (see [Consoles](#consoles)). Claude, in a panel of the main window, answers questions about the programs and can change their source, on a branch of its own that becomes a pull request.

It is a personal fork of [Pokémon Automation](https://github.com/PokemonAutomation/Arduino-Source)'s "SerialPrograms", with a new interface, Claude built in, more consoles, a Pokémon GO bot, a program that plays the whole story of FireRed and LeafGreen, and fixes of its own. The programs for the other games are those of Pokémon Automation.

AIPlaysAll streams on Twitch, where the chat votes on what it does next: [twitch.tv/aiplaysall](https://www.twitch.tv/aiplaysall).

AIPlaysAll is not made, endorsed or supported by Nintendo, Game Freak, Creatures or The Pokémon Company, nor by Niantic, Sony, Microsoft, Valve or Anthropic, nor by Twitch, the OBS Project or Discord, nor by the Pokémon Automation project. Nintendo Switch, Pokémon, Pokémon GO, Claude, Twitch, OBS Studio, Discord and the names of the consoles and games are trademarks of their owners, used here only to say what AIPlaysAll works with. Please do not ask the Pokémon Automation team for help with this fork: use the [issues of this repository](https://github.com/MajorLOL/AIPlaysAll/issues).

> **At your own risk.** AIPlaysAll presses buttons for you, and a game or a console maker can see that as cheating. Playing **online** with automation can get an account or a console banned: Pokémon GO's bot (and AIPlaysAll playing Pokémon GO) is against Niantic's Terms of Service, and GO Battle League fights real people (see [Mobile/DISCLAIMER.md](Mobile/DISCLAIMER.md)); a Switch with custom firmware (the sys-botbase route of the setup) can be banned by Nintendo as soon as it goes online, so keep it offline. Do not stream automation of an online game: Twitch does not allow content that promotes cheating in online games. For an emulator (mGBA), use a copy of a game you own; this repository has no games or BIOS files. The software comes without any warranty, as the [MIT license](LICENSE) says. None of this is legal advice.

> **Tested, and not.** The Windows builds are built and tested by GitHub Actions on every change (the interface, the setup, every language, the installations, the update, the phone's connection against a simulated phone, and Pokémon Automation's own image tests). Nearly nothing new has run on real hardware yet: every console besides the Switch, the Raspberry Pi agent, the phone, the SD card of the Pi and the update on a real Windows PC are marked experimental until someone tries them. Have the hardware? [docs/HARDWARE-TESTS.md](docs/HARDWARE-TESTS.md) is a checklist of what to try and what you should see.

## What it does

| | |
|---|---|
| **Programs for the Switch** | All of Pokémon Automation's programs (shiny hunting, eggs, farming, and more for most Pokémon games), plus **FRLG AutoStory**: FireRed or LeafGreen from a new game to the Hall of Fame and on, up to a Pokédex collection. |
| **AI Plays** | In the list of every console: Claude, Anthropic's AI, looks at the screen and plays toward a goal you write down ("get to the next town"). It knows the buttons of each console by their own names, the timing of each console, and many well-known games; on the Wii U, Vita and 3DS it can also touch the screen. Runs on your own Claude API key, or without a key through a Claude Code of your own. In the list of programs it is orange, with the tag "AI Play". |
| **Claude in the program** | A panel to ask about the programs. It builds or fixes a program on a branch `claude/...` that becomes a pull request, built and tested before you merge it. See [ASSISTANT.md](SerialPrograms/Source/AIPlaysAll/ASSISTANT.md). |
| **Macro** | Record what you press (keyboard or a controller of the computer) with its timing, and play it back in rounds, slower or faster, on every console. It can stop as soon as the screen looks like a goal picture you saved. |
| **Pokémon GO bot** | A bot for an Android phone with a Raspberry Pi in between: auto play, spin, catch, gifts, the daily run, Team GO Rocket, GO Pass rewards, GO Battle League, and more. See [A phone](#a-phone-pokémon-go). |
| **Consoles panel** | A page per console in the program: what you need, how it connects, the steps, the reaction time, the games, and what to do when it does not work. **Set up this console** opens the setup for it. |
| **Setup and tour** | The first start leads through the language, the console, the board (with a video of each board, and the installation of its drivers and firmware from the menu) and the game. A tour of six steps then shows the screen. |
| **Automatic updates** | The program finds a newer build of this repository, shows what is new in it, downloads it, checks it and installs it, keeping your settings and going back to the old build if something fails. It follows the **betas**, builds that were tried by hand on a console first, about one a week; About can set it to **every build**, each change as soon as it is built and tested, several a day. |
| **Several installations** | Several consoles side by side, each in its own window and process, with its own settings, capture card and board. The button with four squares in the top right corner opens the overview, where an installation is closed ("Closing..." until it has ended) or removed. |
| **Five languages** | English, Dutch, German, French and Spanish, and a file of your own. |
| **Reaction time** | Where the time goes between a press and its picture on every route, and what AIPlaysAll does about it: [LATENCY.md](SerialPrograms/Source/AIPlaysAll/LATENCY.md). AI Plays measures the timing of a console first. |
| **Twitch stream** (experimental) | A stream where the chat votes on a detour (`!detour <idea>`) from an auto play, AI Plays carries it out for at most 10 minutes, then the auto play goes on. The top bar has **Start stream** (with the state of the stream, "Live 1:02:33") and the logos of OBS, Twitch and Discord, which open their settings, a tab **Steps** that shows what is still to do to connect (green when done), a tab **Debug** with a connection test and a **chat test** that reads the real chat for 10 minutes without a console (nothing is pressed). **Prepare everything** makes the whole scene in OBS in one click: the game (capture card or the phone on the Pi), the overlay and the chat; the phone's sound comes along, and the stream says so when the phone's picture is gone. How to set up OBS and Twitch: [docs/STREAMING.md](docs/STREAMING.md). Not tried on a real stream yet. AIPlaysAll's own channel: [twitch.tv/aiplaysall](https://www.twitch.tv/aiplaysall). |

<img src="docs/images/programs-page.jpg" width="720" alt="The programs of FireRed and LeafGreen in AIPlaysAll: the list with AI Plays tagged AI Play, the place for the capture card's picture, the checks, the output log and a timeline">

<img src="docs/images/consoles-panel.jpg" width="720" alt="The Consoles panel of AIPlaysAll: a table of every console with the board, the video, the reaction time and the status of each">

*The programs of a game, here FireRed and LeafGreen, and the Consoles panel. Pictures that the build itself takes on GitHub Actions (`--ui-screenshots`), on a machine without a capture card or board. In the first picture the name AI Plays was put in by hand after the program was renamed from Claude Plays.*

## Getting it

Every push to the branch `main` makes a Windows build and tests it. A build that passes is published under [releases](https://github.com/MajorLOL/AIPlaysAll/releases). Unzip `AIPlaysAll-Windows.zip` and run `AIPlaysAll.exe`.

Testing a build? The [quick start for testers](docs/QUICKSTART.md) has the setup, a first program and how to report a problem on one page.

From then on the program offers each newer build itself (at the start, or with the button in the About window), with what is new in it. Your settings, installations, languages and logs are kept. A build older than v0.2.0.31 cannot update itself: download the newest one once by hand and copy the old `UserSettings` folder into it.

The hardware and its setup for the Switch are the same as for Pokémon Automation: see [its documentation](https://pokemonautomation.github.io/).

## AI Plays and the Claude panel: a Claude API key

AI Plays and the Claude panel talk to Anthropic's Claude. Two ways:

1. **Your own API key.** Make one in [Anthropic's console](https://platform.claude.com/docs/en/get-api-key): "Connect to the Claude API", then "Somewhere else", then "Create API key", leaving **Scope** on a workspace as it comes ("Default workspace"). Paste the key in the Claude panel. The API is billed by Anthropic per token; a subscription to the Claude apps does not pay for it.
2. **Without a key, through Claude Code.** With a Claude subscription and Claude Code, set **Who plays** to "Claude Code plays" in AI Plays. The program starts a small local server, and the command that adds it to Claude Code (once) is in `UserSettings/AIPlaysAll-Mcp-Connect.txt`.

The details, with a key of more than one workspace and what Claude may and may not do: [ASSISTANT.md](SerialPrograms/Source/AIPlaysAll/ASSISTANT.md).

## Consoles

Pick the console in the setup; the **Consoles** panel in the program has the steps for each. Every console has **AI Plays** and **Macro** (the iPhone only AI Plays).

| Console | Buttons pressed by | Picture from | Status |
|---|---|---|---|
| Nintendo Switch, Switch 2 | Pico W, Pico 2 W, ESP32 or ESP32-S3 | Capture card | Supported (Pokémon Automation's way) |
| Android phone (Pokémon GO) | Raspberry Pi with the agent (USB to the phone) | The Pi | Experimental |
| PlayStation 3 | ESP32-S3 as a wired pad | Capture card | Experimental, not tried |
| Original Xbox | ESP32-S3 into a Pico with OGX-Mini | Capture card | Experimental, not tried |
| Xbox 360 | ESP32-S3 into a Pico with OGX-Mini-2026 | Capture card | Experimental, not tried |
| PlayStation, PS2, GameCube, N64, Dreamcast | Wireless board and a BlueRetro adapter | Capture card | Experimental, not tried |
| PlayStation Classic | ESP32-S3 into a Pico with OGX-Mini | Capture card | Experimental, not tried |
| PS4 and PS5, Xbox One and Series, through Remote Play | ESP32-S3 as a pad of the computer | The stream (OBS virtual camera) | Experimental, not tried |
| PS4 and PS5, Xbox One and Series, direct | ESP32-S3 into a bought Brook Wingman | Capture card | Experimental, not tried |
| Steam Deck and PC | ESP32-S3 as a USB pad of Steam | Capture card, or OBS on the same PC | Experimental, not tried |
| iPhone | ESP32-S3 as a keyboard (Full Keyboard Access) | Capture card (HDMI adapter) | Experimental, not tried; apps and menus only |
| Nintendo Wii U | Raspberry Pi as the GamePad (Vanilla), no board | The GamePad's screen, from the Pi | Experimental, not tried: testers wanted |
| PlayStation Vita | Over Wi-Fi with vita-agent-bridge (HENkaku), no board | The Vita itself | Experimental, not tried |
| Nintendo 3DS | Over Wi-Fi with Luma3DS and NTR-HR, no board | The 3DS itself (both screens) | Experimental, not tried |

How each one works, which buttons it gets and what is not known yet: [docs/CONSOLES.md](docs/CONSOLES.md).

## A phone: Pokémon GO

The Pokémon GO bot for a Raspberry Pi and an Android phone is part of this repository, in [Mobile](Mobile). The phone hangs on the Pi by USB (ADB); the small [agent](Mobile/agent) on the Pi gives AIPlaysAll the picture of the phone (a screenshot, or about ten pictures a second) and takes its taps and swipes.

- **No Pi yet?** On the page of the Raspberry Pi in the setup, **Prepare an SD card** writes Raspberry Pi OS Lite to a card (with Raspberry Pi Imager), with the name, the password and the Wi-Fi you give. At its first start the Pi installs the agent itself, and AIPlaysAll fills in its address and token. (Experimental: writing a real card has not been tried yet.)
- **Programs.** Auto play, spin, catch, gifts, the daily run, Team GO Rocket, the GO Pass rewards, GO Battle League, your Pokémon and teams, and one part of the bot at a time, with the live picture of the phone on the page.
- **On stream.** The phone's picture and sound can go straight into OBS for a Twitch stream, without a capture card: see [docs/STREAMING.md](docs/STREAMING.md#the-phone-in-obs). The sound needs Android 11 or newer and agent 0.4.0, which the SD card's first start installs; AIPlaysAll updates an older agent on the Pi itself.
- **Who plays.** The bot was written in Python and runs on the Pi. More and more of it is ported to C++ and held to the Python bot's answers, so that AIPlaysAll plays it itself: GO Battle League, gifts, the bag, catching, Team GO Rocket, the GO Pass, the daily run and Auto play can already be played by AIPlaysAll. AIPlaysAll pauses when the phone or the Pi gets hot.

Automating Pokémon GO is against Niantic's Terms of Service; use it at your own risk.

## What is different from Pokémon Automation

| | |
|---|---|
| **Interface** | A new window made of the screens of the setup: the games, the programs of a game (with the live picture, the checks, the log and the options) and the program itself. Two themes of its own, Night and Day, in quiet grays with the blue of the logo only for what is pressed and selected, and Claude's orange only where an AI plays; the old looks are still there as "Classic". A page where nothing moves (a running program) is drawn 10 times a second instead of 60, without redrawing the video, and the miniature of an installation for the overview is made every five seconds instead of every second, so the window costs little processor and graphics time. |
| **Claude** | A panel where you talk to Anthropic's Claude, on an API key of your own. It answers questions about the programs and builds or fixes them: every change goes to a `claude/...` branch and a pull request that is built and tested before you merge it. The program **AI Plays**, in the list of every game, lets Claude play toward a goal you write down, on your API key or, without a key, through a Claude Code of your own that calls the program's tools. See [ASSISTANT.md](SerialPrograms/Source/AIPlaysAll/ASSISTANT.md). |
| **Intro** | A short film at startup. Settings or `--no-intro` turns it off. |
| **Installations** | Several installations run side by side, each in its own window and process, with its own settings, capture card and microcontroller. An overview shows a miniature of each. |
| **FRLG AutoStory** | Plays FireRed or LeafGreen from a new game to the Hall of Fame and on, up to a Pokédex collection. See [the program's folder](SerialPrograms/Source/VideoGames/PokemonFRLG/Programs/AutoStory). |
| **Experimental programs** | New programs and options that have not run on a console yet carry the tag "experimental"; AI Plays carries the orange tag "AI Play" instead, so it is clear that an AI plays. What each is for and how far it was tested: the [roadmap](ROADMAP.md), sections [6](docs/roadmap/06-what-people-ask-for.md) and [7](docs/roadmap/07-world-records.md). |
| **Search** | The games and the programs of a game have a search field; just start typing. |
| **Fixes** | Fixes for bugs found in a review of the whole code: [FIXES.md](SerialPrograms/Source/AIPlaysAll/FIXES.md). Pokémon Automation's open issues and where this fork stands on each: [ISSUES.md](SerialPrograms/Source/AIPlaysAll/ISSUES.md), [OTHERS.md](SerialPrograms/Source/AIPlaysAll/OTHERS.md). |
| **Reaction time** | Where the time goes between a press and the picture of its result, on every route (wired and wireless boards, capture cards, Remote Play, the phone, AI Plays), what AIPlaysAll does about it and what you can do yourself: [LATENCY.md](SerialPrograms/Source/AIPlaysAll/LATENCY.md). |
| **Capture cards** (experimental, no card tried yet) | Every card Windows lists as a video input works. The program knows about 30 by name (Elgato HD60 X, HD60 S/S+, 4K X, Cam Link, the Pro cards; AVerMedia Live Gamer; Magewell; Razer Ripsaw; the cheap MS2130/MS2109 dongles; OBS Virtual Camera): the log and the self-test say whether it needs a driver and what is best for it, and a card that gives 4K at 30 and 1080p at 60 now gets 1080p at 60. The setup takes the card's sound from the audio input of the same USB device (on Windows), so an Elgato HD60 X is heard too. See [CAPTURE-CARDS.md](SerialPrograms/Source/AIPlaysAll/CAPTURE-CARDS.md). |
| **Video frames** | Pictures of the screen are made without Qt's `QVideoFrame::toImage()`, which on some computers grows the memory by up to 1.6 GB an hour. The video display (backend "Qt6: QQuickWidget") keeps at most one frame on its way and none while the window is hidden or minimized, and the log notes the memory every 10 minutes, with one red line and advice when the program keeps growing. |
| **Builds** | Each build starts once on the build machine, as on a computer that never ran it, goes through its pages and saves a picture of each. A build that fails is not published. |
| **Left out** | Pokémon Automation's check for a new version (it looks at their releases; AIPlaysAll updates from this repository instead), Discord Rich Presence by default (it is in the Discord panel now, off until you switch it on), and the Discord bot and Social SDK in the Windows build. |

Everything that differs from Pokémon Automation, with the reason for each change and the faults of the original that were found and fixed: [CHANGES.md](CHANGES.md); every file that differs: [CHANGED-FILES.md](CHANGED-FILES.md). How to set this repository up on GitHub: [GITHUB-SETUP.md](GITHUB-SETUP.md). What is planned: [ROADMAP.md](ROADMAP.md).

## Building

AIPlaysAll builds like Pokémon Automation's SerialPrograms: see [SerialPrograms/BuildInstructions](SerialPrograms/BuildInstructions). The Windows builds are made by [this workflow](.github/workflows/aiplaysall-windows.yml) with Qt 6.10.2.

`SerialPrograms --ui-screenshots <folder>` starts the program, saves a picture of each page and exits; nothing is pressed on a console and no setting is saved. Its exit code is 0 when every picture was taken and every check passed. The other tests are `--language-test`, `--setup-test <folder>`, `--intro-test`, `--tutorial-test`, `--installation <name> --installation-test`, `--installations-hub-test <folder>`, `--embed-test`, `--host-test` and `--mobile-test`, and Pokémon Automation's `--command-line-test-mode`; the Windows workflow runs them all on every pull request. The Python bot in `Mobile` has its own tests (`python3 -m unittest discover -s tests`), run by [another workflow](.github/workflows/mobile-python.yml).

## Language and setup

The first start goes through a setup in the style of the intro: the **language**, the **console** and the **microcontroller**, then the **game** and the **program** to start. Menus wait for your choice (mouse or keyboard). Settings can open the setup again.

- **Language.** English is the default. Dutch, German, French and Spanish come with the program; **Other** reads your own file, `Languages/custom.json`. A language applies at once and can be changed in Settings.
- **Console.** Nintendo Switch or Switch 2, an Android phone, a **PlayStation 3**, an **original Xbox**, the **retro consoles** through BlueRetro, a modified **Xbox 360**, a **PS4 or PS5** or an **Xbox One or Series** through Remote Play or direct, a **Steam Deck or PC**, an **iPhone**, a **PlayStation Classic**, a **Nintendo Wii U**, a **PlayStation Vita** or a **Nintendo 3DS** (all of these experimental; see [Consoles](#consoles) and [docs/CONSOLES.md](docs/CONSOLES.md)). The link **Compare the consoles** shows them side by side. For the Switch the choice is only kept; the programs detect the console themselves.
- **A phone.** An Android phone through a Raspberry Pi: see [A phone: Pokémon GO](#a-phone-pokémon-go).
- **Microcontroller.** Raspberry Pi Pico W, Pico 2 W, ESP32 and ESP32-S3 get their steps in the program, and the installation (drivers, firmware, flashing) can be done from the menu. The steps are those of the [Pokémon Automation Setup Guide](https://pokemonautomation.github.io/SetupGuide/index.html). A video tutorial of each plays in the program.
- **Firmware.** The firmware of the boards is Pokémon Automation's (for non-commercial use). It is not in the zip: the program downloads it from Pokémon Automation's [Packages](https://github.com/PokemonAutomation/Packages/tree/master/Firmware) at its first start, at the commit the build lists, and checks each file by its SHA-256.
- **Game and program.** After the setup comes the choice of the game, then of its program, with the live picture, the checks, the log (with **Copy for Claude**, a text that is ready to paste into Claude) and the program's options next to it. The name **Output log** opens the whole log, with a search and a **Copy** button. Both screens can be turned off in Settings.

**Translation.** The English text stays in the source. A language is a file, `Resources/lang/<code>.json`: the English text as the key, the translation as the value. A file `Languages/<code>.json` next to the program wins over the built-in one, so a translation can be added or fixed without building. Everything a user reads is translated: the setup, AIPlaysAll's own windows, Claude's panel, the Global Settings and the option texts of the programs. German, French and Spanish are machine translations (marked `@quality` in their files), so corrections are welcome. Names of programs and games, and the game terms that a program reads from the screen, stay English. What goes to the model (the instructions, the tool descriptions, the tool results) stays English on purpose, because Claude works best with it and the answers do not get worse; Claude answers in the language of the user.

## Where the code is

AIPlaysAll's own code is in [SerialPrograms/Source/AIPlaysAll](SerialPrograms/Source/AIPlaysAll): the themes, the frame of the main window, the Games page, the setup, the installations and the tests of the interface. Claude is in its folder [Assistant](SerialPrograms/Source/AIPlaysAll/Assistant). The rest of the tree is Pokémon Automation's, with the changes this fork needs. Pokémon Automation's commits are taken over one by one (`git cherry-pick -x`), and what was taken is recorded in [CHANGES.md](CHANGES.md), section 1. Notes for Claude working in this repository: [CLAUDE.md](CLAUDE.md).

## Licenses

- The source code is under the MIT license: see [LICENSE](LICENSE). Pokémon Automation's code is Copyright (c) 2021 Alexander J. Yee; AIPlaysAll's own changes and additions are Copyright (c) 2026 MajorLOL, under the same license. Folders with a license of their own keep it: the Wii U bridge [WiiU/vanilla-bridge](WiiU/vanilla-bridge) is GPL-2.0, and the third-party code and files below keep their own licenses.
- The builds bring along precompiled libraries (the table below). Pokémon Automation's resources ([Packages](https://github.com/PokemonAutomation/Packages)) are not in them; the program downloads them (see below).
- The typeface of the name and the headings is Jersey 20 by Sarah Cadigan-Fried, under the [SIL Open Font License 1.1](SerialPrograms/Source/AIPlaysAll/Resources/Jersey20-OFL.txt). The setup uses Newsreader and Fredoka, also under the SIL Open Font License 1.1: [Newsreader](SerialPrograms/Source/AIPlaysAll/Resources/setup/Newsreader-OFL.txt), [Fredoka](SerialPrograms/Source/AIPlaysAll/Resources/setup/Fredoka-OFL.txt).
- The Windows builds also bring along [esptool](https://github.com/espressif/esptool) of Espressif Systems (GPL-2.0-or-later) in the folder `Tools/esptool`, as a separate program that the setup starts to flash the ESP32 boards; its license and where its source is are in the `Licenses` folder of the build. Pokémon Automation's files (its repository [Packages](https://github.com/PokemonAutomation/Packages): the pictures and models its programs read the games with, and the firmware of the boards, which is for non-commercial use) are not in the builds: the program downloads them from Pokémon Automation's GitHub at its first start, at the commit the build lists, and checks each by its SHA-256.
- The folder [Mobile](Mobile) is the repository pokemon-go-automation, under the MIT license (Copyright (c) 2026 MajorLOL: [Mobile/LICENSE](Mobile/LICENSE)). It uses models and data of [RegiBot](https://github.com/Juancavr6/RegiBot) and [PvPoke](https://github.com/pvpoke/pvpoke), both MIT: see [Mobile/NOTICE.md](Mobile/NOTICE.md). It is not part of the builds.
- The intro shows AIPlaysAll's own logo and name (Jersey 20), in the blue of the logo; it uses no logo of Anthropic. "Claude" is the name of Anthropic's AI, which the program talks to; AIPlaysAll is not made or endorsed by Anthropic (see the notice at the top). The program AI Plays was called "Claude Plays" until December 2026; it was renamed so that it is not mistaken for Anthropic's own stream of Claude playing Pokémon. The names of the games belong to their owners and are used only to say which game a program is for.

Dependencies, as in Pokémon Automation:

| **Dependency** | **License** |
| --- | --- |
| Qt6 | LGPLv3 |
| [QDarkStyleSheet](https://github.com/ColinDuquesnoy/QDarkStyleSheet) | MIT (code), CC BY 4.0 (its pictures: QDarkStyle (c) 2013-2019 Colin Duquesnoy, (c) 2019 Daniel Cosmo Pizetta) |
| [Qt Wav Reader](https://code.qt.io/cgit/qt/qtmultimedia.git/tree/examples/multimedia/spectrum/app/wavfile.cpp?h=5.15) | BSD |
| [nlohmann json](https://github.com/nlohmann/json) | MIT |
| [D++](https://github.com/brainboxdotcc/DPP) (in the source; the Windows build leaves it out) | Apache 2.0 |
| [Tesseract](https://github.com/tesseract-ocr/tesseract) | Apache 2.0 |
| [Tesseract for Windows](https://github.com/peirick/Tesseract-OCR_for_Windows) | Apache 2.0 |
| [OpenCV](https://github.com/opencv/opencv) | Apache 2.0 |
| [ONNX](https://github.com/microsoft/onnxruntime) | MIT |
| [sdbus-c++](https://github.com/Kistler-Group/sdbus-cpp) | LGPLv2.1 |
| [SDL](https://github.com/libsdl-org/SDL) | zlib |
| [miniz](https://github.com/richgel999/miniz) | MIT |
| [PaddleOCR](https://github.com/PaddlePaddle/PaddleOCR) (the OCR models of the Packages) | Apache 2.0 |

The full text of each license goes with the builds, in the folder `Licenses` ([SerialPrograms/Source/AIPlaysAll/Licenses](SerialPrograms/Source/AIPlaysAll/Licenses)).

A tiny part of Pokémon Automation is not open source: by its own README, "mostly related to telemetry and internal research experiments". That part is not in this repository, so a build of AIPlaysAll does not contain it.
