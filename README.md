# AIPlaysAll

<img src="IconResource/aiplaysall-logo.png" width="560" alt="AIPlaysAll: four blue direction keys around a round button with a play sign, and the name AIPlaysAll">

**AIPlaysAll plays your console or phone for you.** It watches the screen through a capture card and presses the buttons through a small controller board (or the phone's own USB, or the network). Run a ready-made program, record and replay a macro, or let an AI play toward a goal you write down.

**Who it is for:** Pokémon players who want hunts, eggs or a whole story played for them, people who want to automate another game or console, and testers who help find out what works on real hardware.

Windows is the main platform; Linux (AppImage) and macOS (Apple Silicon, not signed by Apple) are experimental. It is a personal fork of [Pokémon Automation](https://github.com/PokemonAutomation/Arduino-Source)'s SerialPrograms: on the Nintendo Switch it has all of Pokémon Automation's programs, plus a program that plays the story of Pokémon FireRed and LeafGreen.

> **At your own risk:** automation in an online game can get an account or a console banned, and the Pokémon GO bot is against Niantic's Terms of Service. Read [the full warning](#at-your-own-risk) before you start.

**Help and testers:** [AIPlaysAll Discord](https://discord.gg/Nph2NBR4cr) · [issues](https://github.com/MajorLOL/AIPlaysAll/issues) · live on [twitch.tv/aiplaysall](https://www.twitch.tv/aiplaysall), where the chat votes on what it does next.

## Start here

1. **Download** `AIPlaysAll-Windows.zip` from [releases](https://github.com/MajorLOL/AIPlaysAll/releases), unzip it into a folder of its own and run `AIPlaysAll.exe` (Windows 10 version 1809 or newer, 64-bit). Take the [latest release](https://github.com/MajorLOL/AIPlaysAll/releases/latest): the stable build, or the newest beta while there is no stable build yet ([which build](#which-build-to-take)).
2. **Follow the setup** at the first start: language, console, board, game.
3. **Read the [quick start for testers](docs/QUICKSTART.md)**: the setup, a first program and how to report a problem, on one page.

The program updates itself and keeps your settings. Ask AIPlaysAll's Discord or issues for help, not the Pokémon Automation team.

## What works

GitHub Actions builds and tests every change: the interface, the setup, every language, the update, a simulated phone, and Pokémon Automation's own image tests. But a build machine has no console, so "experimental" here means just that: not yet, or hardly, tried on real hardware. The table lists each part with its status:

✅ works on real hardware · 🔶 in test: runs on real hardware, still has known problems · 🧪 experimental, first runs on real hardware · ⬜ experimental, not tried on real hardware yet

| | Part |
|---|---|
| ✅ | Nintendo Switch and Switch 2 with all of Pokémon Automation's programs, on the same boards (Pico W, Pico 2 W, ESP32, ESP32-S3): these are Pokémon Automation's own, unchanged |
| ✅ | The setup, the self-test, the updates, an Elgato HD60 X capture card, two installations at once |
| 🔶 | FireRed / LeafGreen **AutoStory** on a Switch ([known limitations](#known-limitations)) |
| ⬜ | Pokémon Legends: Z-A **AutoStory**: from a new game through Main Mission 3 (played by its author, [dayfine](https://github.com/dayfine/Arduino-Source), on a Switch; not with AIPlaysAll yet), and **Follow the Story** from there on: it follows the marker of the mission (never tried on a Switch) |
| ⬜ | Pokémon Sword and Shield **AutoStory**: from a new game through the fifth badge, with two parts to play yourself ([how](docs/SWSH-AUTOSTORY.md); played by its author, [dayfine](https://github.com/dayfine/GamePilot), on a Switch; not with AIPlaysAll yet) |
| 🧪 | Android phone on this computer's USB: Pokémon GO **Auto play** (every GO app in turn, eggs, GO Battle League, the best teams), tried on a Galaxy Z Fold3 |
| ⬜ | **Arknights** and **Azur Lane** on the same phone (English version): the daily round, and a stage again and again |
| ⬜ | **Fate/Grand Order** on the same phone: a quest again and again, Friend Point summons and event lotteries |
| 🧪 | **Discord**: the status under your name (tried with a real Discord), and messages to your own channels when a program ends, a badge is won, a shiny is found (with its picture), a run seems stuck, or a newer build is out |
| 🧪 | **AI Plays** (an AI plays toward a goal: Claude, GPT with a key or on your ChatGPT plan, nearly every other AI through OpenRouter, or a model on your own computer) and **Macro**, on every console |
| ⬜ | PlayStation 3, Xbox, Xbox 360, retro consoles (BlueRetro), PS4/PS5 and Xbox One/Series, Steam Deck, iPhone, PlayStation Classic, Wii U, Vita, 3DS |
| ⬜ | FireRed / LeafGreen, Ruby / Sapphire / Emerald, and Game Boy and Game Boy Color games such as Pokémon Red and Gold, in the built-in mGBA emulator |
| 🔶 | **Twitch** (in test, being debugged on live streams now): AIPlaysAll streams to Twitch itself (no OBS), with the chat voting on detours, the story and its badges on the picture, and the title, markers and clips set for you. Detours and chat commands still go wrong at times |
| ⬜ | **Co-op** (not tried yet): players 2, 3 and 4 next to you on the Switch, each with a gamepad of this computer or from a browser anywhere with a link and a code (with the game's picture and sound), and viewers who take turns from the Twitch chat with `!join` |
| ⬜ | **Linux** and **macOS**, and remote control in the browser: built and tested without a screen only ([Linux and macOS](docs/LINUX-MAC.md)) |

Have one of these? The [hardware test list](docs/HARDWARE-TESTS.md) says what to try and what you should see. What comes next: the [roadmap](ROADMAP.md) and the [milestones](MILESTONES.md).

## Known limitations

- **AutoStory** has run on a real Switch as far as the Elite Four (part of it from the saves of earlier runs), but still stops at some places; the [chapter guide](docs/FRLG-AUTOSTORY.md) shows where it goes.
- **Most consoles** above have never been tried with a real console: expect setup problems, and tell us what you find.
- **Twitch streaming** is being tested and debugged on live streams: detours, `!help` and the other chat commands still go wrong at times. **Co-op** and the stream's **commentary** have not been tried on a real stream yet.
- **Pokémon GO Auto play** has only run on a few phones, and using it is against Niantic's Terms of Service.
- **Linux and macOS** have not yet run with a board and a capture card on a real computer; the Mac app is not signed, so macOS warns about it.

The up-to-date list, which every release repeats under "Known issues": [docs/KNOWN-ISSUES.md](docs/KNOWN-ISSUES.md).

## Which build to take

| Channel | What it is | When |
|---|---|---|
| **Stable** | A beta that ran a week without a serious report, marked as the latest release. For new users. | About once a month |
| **Beta** | A dev build that ran two days without a new error, and was tried by hand on a console. For testers. | About once a week |
| **Dev** | Every change merged into `main` whose tests passed. For whoever develops. | Several a day |

In the program, **About** chooses which channel it follows: a new copy follows the stable builds (the newest beta while there is none yet), a copy from before the stable channel the betas. A build is called `0.3.8.4`: the 4th build of the 8th day of version 0.3. The version goes up only when a [milestone](MILESTONES.md) is reached; 1.0 is AutoStory playing all of FireRed and LeafGreen.

## Read more

| | |
|---|---|
| [Quick start for testers](docs/QUICKSTART.md) | Install, set up, a first program, report a problem |
| [What it does](docs/FEATURES.md) | Every feature, the languages, the phone, a Claude API key, and what differs from Pokémon Automation |
| [Consoles](docs/CONSOLES.md) | Every console: what goes in between, which buttons, what is not known yet |
| [Hardware tests](docs/HARDWARE-TESTS.md) | What to try on real hardware, item by item |
| [Co-op](docs/FEATURES.md#co-op-players-2-3-and-4) | Play together: friends over the internet, gamepads of this computer, viewers of the stream |
| [Credits](CREDITS.md) | Whose work is in AIPlaysAll, with the licenses |
| [Testers](docs/TESTERS.md) | Who tested it on real hardware, and how to join them |
| [Pokémon GO Auto play](docs/GO-AUTOPLAY.md) | What Auto play does, its options, and what to do when it gets stuck |

<details>
<summary>More: streaming, Linux and macOS, the phone, AI</summary>

| | |
|---|---|
| [Streaming](docs/STREAMING.md) | Twitch and Discord |
| [Linux and macOS](docs/LINUX-MAC.md) | The experimental builds, opening the unsigned Mac app, the remote control in the browser |
| [Every step of a GO run](docs/GO-AUTOPLAY-STEPS.md) | Auto play step by step |
| [Repairs for new screens](docs/RECOGNITION.md) | How a changed screen of Pokémon GO is repaired without a new build, and how to make such a repair |
| [The phone](Mobile) | The phone's agent (its HTTP is what AIPlaysAll speaks to the phone on USB) and the tests of the Pokémon GO bot |
| [The AI in the program](SerialPrograms/Source/AIPlaysAll/ASSISTANT.md) | The AI Assistant and AI Plays, and what the AI may and may not do |
| [Roadmap](ROADMAP.md) and [changes](CHANGES.md) | What is planned, and everything that differs from Pokémon Automation |

</details>

The Switch hardware and its setup are the same as for Pokémon Automation: see [its documentation](https://pokemonautomation.github.io/).

## Developing

Building, the tests, where the code is and the translations: [docs/DEVELOPING.md](docs/DEVELOPING.md). Changes made with an AI coding assistant are welcome here: see [CONTRIBUTING.md](CONTRIBUTING.md#using-ai-in-aiplaysall), and [AGENTS.md](AGENTS.md) and [CLAUDE.md](CLAUDE.md) for the rules agents follow.

## At your own risk

AIPlaysAll presses buttons for you, and a game or a console maker can see that as cheating. **Playing online with automation can get an account or a console banned.** Pokémon GO's bot is against Niantic's Terms of Service (see [Mobile/DISCLAIMER.md](Mobile/DISCLAIMER.md)); a Switch with custom firmware (sys-botbase) can be banned as soon as it goes online, so keep it offline. Do not stream automation of an online game: Twitch does not allow content that promotes cheating in online games. For the emulator (mGBA), use a copy of a game you own; this repository has no games or BIOS files. The software comes without any warranty, as the [MIT license](LICENSE) says. None of this is legal advice.

AIPlaysAll is not made, endorsed or supported by Nintendo, Game Freak, Creatures or The Pokémon Company, nor by Niantic, Sony, Microsoft, Valve or Anthropic, nor by Twitch or Discord, nor by the Pokémon Automation project. Nintendo Switch, Pokémon, Pokémon GO, Claude, Twitch, Discord and the names of the consoles and games are trademarks of their owners, used here only to say what AIPlaysAll works with.

## Credits

AIPlaysAll stands on the work of others. Thank you:

| | |
|---|---|
| [Pokémon Automation](https://github.com/PokemonAutomation/Arduino-Source) | The project this is a fork of: the programs for the Switch games, the image reading and the firmware of the boards |
| [dayfine](https://github.com/dayfine/Arduino-Source) | The bridge to the emulator mGBA, fifteen FireRed and LeafGreen screen readers, the RNG target search, and the AutoStories of Legends: Z-A and of Sword and Shield |
| [RidoKilos](https://github.com/RidoKilos/Arduino-Source/tree/frlg-slot-machine-farmer) | The Slot Machine Farmer for LeafGreen |
| [RegiBot](https://github.com/Juancavr6/RegiBot) and [PvPoke](https://github.com/pvpoke/pvpoke) | The screen models and the battle data for Pokémon GO |
| [mGBA](https://mgba.io/) and [Vanilla](https://github.com/vanilla-wiiu/vanilla) | The built-in Game Boy, Game Boy Color and Game Boy Advance emulator, and the link to the Wii U |
| [The testers](docs/TESTERS.md) | They ran it on their own consoles and told us what went wrong |

Everyone, with every library, typeface and license: **[CREDITS.md](CREDITS.md)**.

## License

MIT: see [LICENSE](LICENSE). Pokémon Automation's code is Copyright (c) 2021 Alexander J. Yee; AIPlaysAll's own changes and additions are Copyright (c) 2026 MajorLOL. Folders with a license of their own keep it, and the board firmware and resources the program downloads are Pokémon Automation's, for non-commercial use. Everything else: [CREDITS.md](CREDITS.md).
