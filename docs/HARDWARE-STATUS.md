# AIPlaysAll: hardware status board

What has run on **real hardware**, by whom, and how far it got. GitHub Actions builds and tests every change, but on a machine without a console, a capture card or a board (see [HARDWARE-TESTS.md](HARDWARE-TESTS.md)). This board is the other half: what people saw working at home.

A line here needs proof: a link to a video, a stream, a log or a debug report. "Works" means the item ran from start to end; "Partly" says where it stopped. A failed run is welcome too: it tells the next tester what to avoid.

## The board

| Console | Program | Board | Capture card | Result | Build | Who | Date | Proof |
|---|---|---|---|---|---|---|---|---|
| Nintendo Switch | FRLG Auto Story | *(to fill in)* | Elgato HD60 X, 1080p60 | Partly: from a new game to Route 13 (chapter 6), with stops on the way | 0.3.0.43 | MajorLOL | 7 Dec 2026 | *(debug report)* |
| Nintendo Switch | FRLG Auto Story | *(to fill in)* | Elgato HD60 X, 1080p60 | Partly: to the Elite Four (Agatha), from the saves of earlier runs | 0.3.0.104 | MajorLOL | 12 Dec 2026 | *(debug report)* |
| Nintendo Switch | Scarlet and Violet Auto Story, from a new game | ESP32-S3 | "USB3 Video", 1080p60 | Partly: language, look, name and segments 00 to 06 in an English game (45 minutes), after the first start was done again by hand. In segment 07 it opened the game again and stood on a window about an update until Stop | 0.3.23.11 | MajorLOL | 27 Dec 2026 | *(debug report)* |
| Nintendo Switch | Scarlet and Violet Auto Story, the main story with your own starter | *(to fill in)* | *(to fill in)* | Partly: from the saves of earlier runs to 22 meters before the Pokémon Center of Porto Marinada, where it could not fly yet | 0.3.28.4 | MajorLOL | 1 Jan 2027 | *(debug report)* |
| Nintendo Switch | Legends: Z-A Auto Story, from a new game | ESP32-S3 (CH343) | USB 2 HDMI dongle ("USB Video"), 1080p60 | Works: checkpoints 01.00a to 03.11 in an English game (42 minutes), with three loads of the save at the fourth species of Wild Zone 1. *Follow the Story* after it stopped before Main Mission 4 | 0.3.26.11 | qanthelas | 31 Dec 2026 | *(debug report)* |
| Android phone (Galaxy Z Fold3) on the PC's USB | Pokémon GO Battle League | none (USB) | none (phone picture over USB, about 20 a second) | Partly: battles played; charged attacks were fixed after it | 0.3.8.6 | MajorLOL | 13 Dec 2026 | *(log and pictures)* |
| Nintendo 2DS (an older one, not a New), Luma3DS v13.5 | Connect the 3DS, in Ultra Sun 1.2 | none (Luma3DS, over Wi-Fi) | none (ChirunoMod, two to three pictures a second of each screen) | Works: the debugger let the program in, the memory was as expected, both screens came in, and HOME opened the HOME menu and went back. The other buttons, the circle pad and the touch were not tried; *Trainer ID RNG* was started too early, at the choice of the language, so no program has played a game on it yet | 0.3.29.6 | MajorLOL | 2 Jan 2027 | *(debug report)* |

Not on the board yet (no run on real hardware known): PlayStation 3, Original Xbox, Xbox 360, retro consoles through BlueRetro, Remote Play, Steam Deck/PC, iPhone, PlayStation Classic, Wii U, PlayStation Vita, programs that play a game on the Nintendo 3DS, Switch 2 programs other than the ones of Pokémon Automation. The full list of what to try is [HARDWARE-TESTS.md](HARDWARE-TESTS.md). For the Nintendo 3DS there is a guide of its own: [3DS-TESTING.md](3DS-TESTING.md).

## Add your run

Not sure what to try? The issues labeled [good first hardware test](https://github.com/MajorLOL/AIPlaysAll/issues?q=is%3Aissue%20is%3Aopen%20label%3A%22good%20first%20hardware%20test%22) are short tests that need no code; what the other labels mean is in [CONTRIBUTING.md](../CONTRIBUTING.md#issue-labels-in-aiplaysall).

1. Run something from [HARDWARE-TESTS.md](HARDWARE-TESTS.md) (or any program) on your own hardware.
2. Open an issue with the form **Hardware report** ([new hardware report](https://github.com/MajorLOL/AIPlaysAll/issues/new?template=hardware_report.yml)). It asks for the same columns as the table, and for the proof. It went wrong? Use **Bug report (testers)** instead, and say so in the hardware report later when it works.
3. A maintainer adds your line to the table, with the name you give (a GitHub or Discord name, or "anonymous").

What goes in the columns:

- **Console**: the model (Switch, Switch 2, Switch Lite; a phone's model), and for a Switch its system version (*System Settings > System*).
- **Board**: what presses the buttons: Pico W, Pico 2 W, ESP32, ESP32-S3 (and the USB chip if you know it: CH340, CP2102), a Raspberry Pi (the Wii U), the PC's own USB (a phone), or a modded console without a board (sys-botbase, Luma3DS).
- **Capture card**: name, and the resolution and frame rate the program used (in the log: `Capture card: ...`).
- **Result**: Works, Partly (and where it stopped), or Fails (and the issue number).
- **Build**: the build number at the bottom left of the window or in About (`0.3.<day>.<N>`).
- **Proof**: a video (YouTube, Twitch clip), a debug report (**Copy for AI** under the log) or the self-test report. Look over a log before you share it: the program takes out names in paths, keys and passwords, but not everything you typed.

## Thanks for testing

- **In the release notes:** the build after your line is added names you in its "What's new" with a point `Thanks: <name> tested <what> on <console>`. The program shows that list when it updates, so every user sees it.
- **On Discord:** testers with a line on this board get the role **Hardware tester** on the [AIPlaysAll Discord](https://discord.gg/Nph2NBR4cr) (say your Discord name in the report), with the channel #bug-reports as their place to talk with the maintainers.
- **Here:** your name stays on this board with the console you were the first to try.
- **In the program:** your name goes on the list of testers ([TESTERS.md](TESTERS.md)), which the program shows in **About**.

For a maintainer: add the line to the table (newest at the bottom per console), and give the pull request a section `## For testers` with `- Thanks: <name> tested <what> on <console> (<board>, <card>)`; [release_notes.py](../.github/scripts/release_notes.py) puts it in the release notes.
