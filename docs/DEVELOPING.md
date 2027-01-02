# AIPlaysAll: developing

How AIPlaysAll is built and tested, where its code is, and how its translations work. Notes for Claude and other AI agents working in this repository: [CLAUDE.md](../CLAUDE.md). How to set the repository up on GitHub (workflows, releases, versions): [GITHUB-SETUP.md](../GITHUB-SETUP.md).

## Building

AIPlaysAll builds like Pokémon Automation's SerialPrograms: see [SerialPrograms/BuildInstructions](../SerialPrograms/BuildInstructions). The Windows builds are made by [this workflow](../.github/workflows/aiplaysall-windows.yml) with Qt 6.12.1; experimental Linux builds, and the macOS version of a beta or a stable build, by [another one](../.github/workflows/aiplaysall-linux-mac.yml) ([LINUX-MAC.md](LINUX-MAC.md)). Every push to `main` is built, tested and published as a dev build (`v<version>.<day>.<N>`, such as `v0.3.23.6`; the version comes from [VERSION.txt](../VERSION.txt) and goes up with the [milestones](../MILESTONES.md)) under [releases](https://github.com/MajorLOL/AIPlaysAll/releases).

## Tests

`AIPlaysAll --ui-screenshots <folder>` starts the program, saves a picture of each page and exits; nothing is pressed on a console and no setting is saved. Its exit code is 0 when every picture was taken and every check passed. The other tests are `--language-test`, `--setup-test <folder>`, `--intro-test`, `--tutorial-test`, `--installation <name> --installation-test`, `--installations-hub-test <folder>`, `--new-design-pictures <folder>` (the rooms of the window), `--window-test`, `--embed-test`, `--host-test`, `--packages-test`, `--crash-test`, `--mobile-test` and `--self-test`, and Pokémon Automation's `--command-line-test-mode`; the Windows workflow runs them all on every pull request.

With `--augment-color-distortions` next to `--command-line-test-mode` every picture test runs again in the colors of three other capture cards: a dark one, one with a high contrast and one with a green shift. The Linux workflow does that on every pull request. A failure names the card, for example `[Win-MYPIN]`. Two things decide whether a test takes part: its picture has a label that says which card took it (Pokémon Automation's are in `CommandLineTests/CaptureCardCalibration/test_image_labels.json`, the others in `AIPlaysAll_TestImageColors.cpp`), and a test that is not an `ImageUnitTest` loads its pictures with `load_test_image()` inside `run_with_test_image_distortions()`. A color limit that was read off one picture fails here soon: measure it on the picture in all four colors, on the right picture and on the nearest wrong one.

The phone's agent in `Mobile/agent` has its own tests (`python3 -m unittest discover -s agent/tests` in `Mobile`), and so has the Auto play guide (`-s tests`), run by [another workflow](../.github/workflows/mobile-python.yml). The golden files in `Mobile/tests/fixtures` are the frozen answers that `--mobile-test` holds the Pokémon GO C++ to.

## Where the code is

AIPlaysAll's own code is in [SerialPrograms/Source/AIPlaysAll](../SerialPrograms/Source/AIPlaysAll): the themes, the frame of the main window, its rooms (Now, Games, Devices, Together, Runs and Settings: `AIPlaysAll_NewRooms.h`), the setup, the installations, the consoles, the phone and the tests of the interface. The AI Assistant is in the folder [Assistant](../SerialPrograms/Source/AIPlaysAll/Assistant), AI Plays in [ClaudePlays](../SerialPrograms/Source/AIPlaysAll/ClaudePlays). The rest of the tree is Pokémon Automation's, with the changes this fork needs. Pokémon Automation's commits are taken over one by one (`git cherry-pick -x`), and what was taken is recorded in [CHANGES.md](../CHANGES.md), section 1.

**Keeping up with upstream.** About once a week (and when a fix there matters here), Pokémon Automation's new commits are read one by one against this fork's own code and taken over only where upstream's is better or new: in order, with `git cherry-pick -x`, from a fresh `main`, stopping at the first conflict. CHANGES.md section 1 lists per date what was taken, what this fork already had (and how) and what was left out and why. Left out on purpose so far: upstream's own CI workflows (`cpp-ci-*`), its socket tests, its new icons and backgrounds (AIPlaysAll has its own), and anything a following PR there has not yet put to use. Pull requests and issues go to Pokémon Automation only from a person, never from an agent (their policy).

## How it fits together

Every program runs the same loop: the console's picture comes in, the program reads it, decides, and presses a button; the next picture shows whether the press did what it should.

```mermaid
flowchart LR
    console[Console] -- HDMI --> card[Capture card]
    card -- frames --> video[Video source<br>VideoFrameConversion]
    video --> read[Reading the screen<br>detectors, OCR, YOLO]
    read --> program[Program<br>Auto Story, hunts, AI Plays]
    program -- wait_until x WaitTimes factor --> read
    program -- presses --> board[Board<br>ESP32 / Pico W, serial]
    board -- controller --> console
    program <-- requests --> claude[AI service<br>AI Plays, AI Assistant]
    video --> cardfeed[CardFeed :8767<br>to another installation]
    program --> health[RunHealth, log,<br>Copy for AI, test log zip]
```

- **Reading the screen** is Pokémon Automation's: inference classes per game (`VideoGames/<game>/Inference`), Tesseract/PaddleOCR and the YOLO models. AIPlaysAll adds its own readers next to them (`AIPlaysAll_PokemonGo*`, `ClaudePlays_Sees`), and on mGBA the game's memory (`AIPlaysAll_FrlgMemory`).
- **Waiting** goes through `wait_until` with a timeout multiplied by the factor of `AIPlaysAll_WaitTimes` (1 to 3, from the computer, the card and the game).
- **AI Plays** (`ClaudePlays/`) is a program like the others: the AI chooses the actions, the program carries them out with the console's timing (`ClaudePlays_Consoles`, measured by `ClaudePlays_Calibrate`), and FireRed/LeafGreen hand it whole routines (battles, walks, saving). With *Who plays: Another AI program*, the user's own AI program (Claude Code or Codex, say) drives it over MCP on 127.0.0.1:28417.

**The phone** has no capture card or board. The agent of `Mobile/agent` (in AIPlaysAll itself with the phone on USB, `AIPlaysAll_PhoneUsb`) gives the picture (H.264 or JPEG) and takes the touches; the Pokémon GO loop in C++ (`AIPlaysAll_PokemonGoLoop`, `AIPlaysAll_PokemonGoPhone`) plays. The golden files in `Mobile/tests/fixtures` are the reference it is held to.

**Installations.** The main window (`AIPlaysAll_Host`) runs each installation as a process of its own (`AIPlaysAll.exe --installation <id> --embed-in <window>`), with its own settings folder, capture card and board (`AIPlaysAll_Instances`). Windows gives a card to one process at a time: `AIPlaysAll_CardClaim` says which installation has it, and a second one on the same card shows the first one's picture. Each installation's board has its own COM port.

**Around it:** the Twitch chat, AIPlaysAll's own stream to Twitch with its overlay and chat column (FFmpeg of Qt, no OBS), the watch page in the browser (:8770), the updater (`AIPlaysAll_Update`, checks the zip's SHA-256, and its Ed25519 signature once the releases are signed: `AIPlaysAll_UpdateSignature`), the self-test (`--self-test`) and the crash report.

## Signing the updates

**Not switched on yet:** the secret and the key in the header are both still missing, so nothing is signed and the program checks the SHA-256 only. This is how it works once they are there.

The program then installs an update only when the package's signature is right (`AIPlaysAll_UpdateSignature.h`): the release workflows sign each package with an Ed25519 key (`.github/scripts/sign_update.sh`, `<package>.sig` on the release), and the program checks it with the public key in `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_UpdateKey.h`. The private key is the repository secret `AIPLAYSALL_SIGNING_KEY`; it is never in the repository, and only the jobs that publish read it.

The repairs for the screens of a game that the program fetches between two builds ([RECOGNITION.md](RECOGNITION.md)) are then signed and checked in the same way, with the same key.

The three states: no secret and no key in the header (now) = nothing is signed and the program checks the SHA-256 only. Secret set, header still empty = the releases are signed, the program does not ask yet. Key in the header = the program installs only signed builds, and the workflows refuse to publish a build that is not signed with exactly that key.

Making the key, once, by the owner of the repository (on your own computer, in Git Bash, which comes with Git for Windows; a folder outside the repository):

1. `openssl genpkey -algorithm ed25519 -out aiplaysall-signing-key.pem`
2. Put it in the secret: GitHub, the repository, Settings, Secrets and variables, Actions, New repository secret; name `AIPLAYSALL_SIGNING_KEY`, value the whole file (with the `-----BEGIN PRIVATE KEY-----` and `-----END PRIVATE KEY-----` lines). Or with the GitHub CLI: `gh secret set AIPLAYSALL_SIGNING_KEY --repo MajorLOL/AIPlaysAll < aiplaysall-signing-key.pem`
3. Keep a copy of the file somewhere safe and offline (a password manager, a USB stick), then delete it from the computer. Whoever has it can sign builds that every copy of the program installs.
4. The public key (not secret): `openssl pkey -in aiplaysall-signing-key.pem -pubout -outform DER | tail -c 32 | od -An -v -tx1 | tr -d ' \n'`. The next build on main also writes it in the log of its step "Sign the zip".
5. Once a build on main is signed (its release has `AIPlaysAll-Windows.zip.sig`), put the 64 digits in `AIPlaysAll_UpdateKey.h` (`#define AIPLAYSALL_UPDATE_PUBLIC_KEY "..."`) in a pull request. From that build on, the program asks for signatures. Builds before it keep updating on the SHA-256, and install that build as usual.

A new key (lost or leaked): set the new secret and put its public key in the header in the same pull request. Builds with the old key in them cannot install a build signed with the new one: their users download that build once by hand from the release page. After that, updates work again. The same goes for the repairs of the screens: publish them with a higher number after a change of the key.

## Translations

The English text stays in the source. A language is a file, `Resources/lang/<code>.json`: the English text as the key, the translation as the value, plus small files per change in `Resources/lang/<code>/`. A file `Languages/<code>.json` next to the program wins over the built-in one, so a translation can be added or fixed without building. Everything a user reads is translated: the setup, AIPlaysAll's own windows, the AI Assistant, the Global Settings and the option texts of the programs. German, French, Spanish, Japanese and Chinese are machine translations (marked `@quality` in their files); for the last two, `Resources/lang/GLOSSARY.md` lists the words to use. Japanese and Chinese are written without spaces: the setup's own drawing breaks their lines between letters (`wrap_text()` in `AIPlaysAll_Setup.cpp`), and `use_fallback_fonts()` in `AIPlaysAll_Language.cpp` picks the font. Names of programs and games, and the game terms that a program reads from the screen, stay English. What goes to the model (the instructions, the tool descriptions, the tool results) stays English on purpose, because the AI works best with it; the AI answers in the language of the user.
