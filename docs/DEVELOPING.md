# AIPlaysAll: developing

How AIPlaysAll is built and tested, where its code is, and how its translations work. Notes for Claude working in this repository: [CLAUDE.md](../CLAUDE.md). How to set the repository up on GitHub (workflows, releases, versions): [GITHUB-SETUP.md](../GITHUB-SETUP.md).

## Building

AIPlaysAll builds like Pokémon Automation's SerialPrograms: see [SerialPrograms/BuildInstructions](../SerialPrograms/BuildInstructions). The Windows builds are made by [this workflow](../.github/workflows/aiplaysall-windows.yml) with Qt 6.10.2; experimental Linux and macOS builds by [another one](../.github/workflows/aiplaysall-linux-mac.yml) ([LINUX-MAC.md](LINUX-MAC.md)). Every push to `main` is built, tested and published as a dev build (`v0.3.0.N`; the version comes from [VERSION.txt](../VERSION.txt) and goes up with the [milestones](../MILESTONES.md)) under [releases](https://github.com/MajorLOL/AIPlaysAll/releases).

## Tests

`SerialPrograms --ui-screenshots <folder>` starts the program, saves a picture of each page and exits; nothing is pressed on a console and no setting is saved. Its exit code is 0 when every picture was taken and every check passed. The other tests are `--language-test`, `--setup-test <folder>`, `--intro-test`, `--tutorial-test`, `--installation <name> --installation-test`, `--installations-hub-test <folder>`, `--embed-test`, `--host-test`, `--packages-test`, `--crash-test`, `--mobile-test` and `--self-test`, and Pokémon Automation's `--command-line-test-mode`; the Windows workflow runs them all on every pull request.

The Pi's agent in `Mobile/agent` has its own tests (`python3 -m unittest discover -s agent/tests` in `Mobile`), and so has the Auto play guide (`-s tests`), run by [another workflow](../.github/workflows/mobile-python.yml). The Python Pokémon GO bot was removed on 12 December 2026: its answers stay as frozen golden files in `Mobile/tests/fixtures`, which `--mobile-test` holds the C++ to.

## Where the code is

AIPlaysAll's own code is in [SerialPrograms/Source/AIPlaysAll](../SerialPrograms/Source/AIPlaysAll): the themes, the frame of the main window, the Games page, the setup, the installations, the consoles, the phone and the tests of the interface. Claude is in its folder [Assistant](../SerialPrograms/Source/AIPlaysAll/Assistant), AI Plays in [ClaudePlays](../SerialPrograms/Source/AIPlaysAll/ClaudePlays). The rest of the tree is Pokémon Automation's, with the changes this fork needs. Pokémon Automation's commits are taken over one by one (`git cherry-pick -x`), and what was taken is recorded in [CHANGES.md](../CHANGES.md), section 1.

**Keeping up with upstream.** About once a week (and when a fix there matters here), Pokémon Automation's new commits are read one by one against this fork's own code and taken over only where upstream's is better or new: in order, with `git cherry-pick -x`, from a fresh `main`, stopping at the first conflict. CHANGES.md section 1 lists per date what was taken, what this fork already had (and how) and what was left out and why. Left out on purpose so far: upstream's own CI workflows (`cpp-ci-*`), its socket tests, its new icons and backgrounds (AIPlaysAll has its own), and anything a following PR there has not yet put to use. Pull requests and issues go to Pokémon Automation only from a person, never from an agent (their policy).

## How it fits together

Every program runs the same loop: the console's picture comes in, the program reads it, decides, and presses a button; the next picture shows whether the press did what it should.

```mermaid
flowchart LR
    console[Console] -- HDMI --> card[Capture card]
    card -- frames --> video[Video source<br>VideoFrameConversion]
    video --> read[Reading the screen<br>detectors, OCR, YOLO]
    read --> program[Program<br>AutoStory, hunts, AI Plays]
    program -- wait_until x WaitTimes factor --> read
    program -- presses --> board[Board<br>ESP32 / Pico W, serial]
    board -- controller --> console
    program <-- requests --> claude[Claude API<br>AI Plays, Claude panel]
    video --> cardfeed[CardFeed :8767<br>to OBS]
    program --> health[RunHealth, log,<br>Copy for Claude, test log zip]
```

- **Reading the screen** is Pokémon Automation's: inference classes per game (`VideoGames/<game>/Inference`), Tesseract/PaddleOCR and the YOLO models. AIPlaysAll adds its own readers next to them (`AIPlaysAll_PokemonGo*`, `ClaudePlays_Sees`), and on mGBA the game's memory (`AIPlaysAll_FrlgMemory`).
- **Waiting** goes through `wait_until` with a timeout multiplied by the factor of `AIPlaysAll_WaitTimes` (1 to 3, from the computer, the card and the game).
- **AI Plays** (`ClaudePlays/`) is a program like the others: Claude chooses the actions, the program carries them out with the console's timing (`ClaudePlays_Consoles`, measured by `ClaudePlays_Calibrate`), and FireRed/LeafGreen hand it whole routines (battles, walks, saving). With *Who plays: Claude Code*, the user's own Claude Code drives it over MCP on 127.0.0.1:28417.

**The phone** has no capture card or board. The agent of `Mobile/agent` (on a Raspberry Pi, port 8765, or in AIPlaysAll itself with the phone on USB, `AIPlaysAll_PhoneUsb`) gives the picture (H.264 or JPEG) and takes the touches; the Pokémon GO loop in C++ (`AIPlaysAll_PokemonGoLoop`, `AIPlaysAll_PokemonGoPhone`) plays. The Python bot in `Mobile/` is the reference it is held to (golden files). `AIPlaysAll_PhoneFeed` (:8766) passes the phone's picture on to OBS.

**Installations.** The main window (`AIPlaysAll_Host`) runs each installation as a process of its own (`AIPlaysAll.exe --installation <id> --embed-in <window>`), with its own settings folder, capture card and board (`AIPlaysAll_Instances`). Windows gives a card to one process at a time: `AIPlaysAll_CardClaim` says which installation has it, and a second one on the same card shows the first one's picture. Each installation's board has its own COM port.

**Around it:** the Twitch overlay and chat (127.0.0.1:8765/overlay), OBS over its WebSocket, streaming without OBS (FFmpeg of Qt), the watch page in the browser (:8770), the updater (`AIPlaysAll_Update`, checks the zip's SHA-256), the self-test (`--self-test`) and the crash report.
## Translations

The English text stays in the source. A language is a file, `Resources/lang/<code>.json`: the English text as the key, the translation as the value, plus small files per change in `Resources/lang/<code>/`. A file `Languages/<code>.json` next to the program wins over the built-in one, so a translation can be added or fixed without building. Everything a user reads is translated: the setup, AIPlaysAll's own windows, Claude's panel, the Global Settings and the option texts of the programs. German, French and Spanish are machine translations (marked `@quality` in their files). Names of programs and games, and the game terms that a program reads from the screen, stay English. What goes to the model (the instructions, the tool descriptions, the tool results) stays English on purpose, because Claude works best with it; Claude answers in the language of the user.
