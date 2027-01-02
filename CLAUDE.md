# CLAUDE.md

A short guide for Claude working in this repository. Read this first; open the long
documents only for the part you need.

## What this is

AIPlaysAll (MajorLOL/AIPlaysAll) is a fork of Pokémon Automation's "SerialPrograms"
(C++23, Qt 6.12.1, Windows release). Goal: automatic controller input for every console
and for a phone. The repository starts as a snapshot of the fork at build 102, so it
shares no git history with Pokémon Automation.

- This file is the one source of the fork's rules. [AGENTS.md](AGENTS.md) starts with a
  short pointer here for other agents: change a rule here, and that summary only when it
  no longer fits. What AI may do here, and why Pokémon Automation's own policy applies to
  what goes to them: [CONTRIBUTING.md](CONTRIBUTING.md#using-ai-in-aiplaysall).
- Upstream's own rules for agents (Qt, filesystem, threads, code style, tests):
  [AGENTS.md](AGENTS.md). They still apply. Three things there are out of date for this
  fork: upstream's `cpp-ci-*` workflows are removed (see "Build and test" below), test
  images come from `PokemonAutomation/CommandLineTests`, pinned in our workflow, and the
  tests need no `PaddleOCRDetection` (`AIPlaysAll_TextFinder` has the model in the program).
- What differs from upstream and why: [CHANGES.md](CHANGES.md); every changed file:
  [CHANGED-FILES.md](CHANGED-FILES.md).
- Plans and status of each idea: [ROADMAP.md](ROADMAP.md), an index of
  `docs/roadmap/*.md` (one file per section; read only the one you need).

## Where things live

| Path | What |
|---|---|
| `SerialPrograms/Source/AIPlaysAll/` | All of AIPlaysAll's own C++: interface (`AIPlaysAll_NewRooms.h` = the pages of the window since 29 December 2026; Setup, Home, Panel, Theme, Intro; the older pages in `AIPlaysAll_Setup.cpp` are only still opened by `--setup-test`), installations, languages, firmware, the panel AI Assistant (`Assistant/`), AI Plays (`ClaudePlays/`), phone/Pokémon GO port (`AIPlaysAll_PokemonGo*.cpp`, `*Check.cpp` = checks against the Python golden files). Notes: `ASSISTANT.md`, `FIXES.md`, `ISSUES.md`, `OTHERS.md`. |
| `SerialPrograms/Source/AIPlaysAll/Resources/lang/` | Translations `nl.json`, `de.json`, `fr.json`, `es.json`, `ja.json` (Japanese), `zh.json` (Simplified Chinese) (English text -> translation), plus small files per change in `nl/`, `de/`, `fr/`, `es/`, `ja/`, `zh/`. `GLOSSARY.md` there: the words to use in Japanese and Chinese. |
| `SerialPrograms/Source/VideoGames/PokemonFRLG/` | FRLG programs, including the fork's AutoStory. Its route generator (C++, also Emerald's): `SerialPrograms/Tools/FRLGStoryGen/`. That of Legends: Z-A: `SerialPrograms/Tools/LZAStoryGen/`. |
| `SerialPrograms/Source/AIPlaysAll/GameBoyStory/` | The Auto Story of Pokémon Red, Blue, Yellow, Gold, Silver and Crystal in the built-in mGBA. Its stories, their generator and a model of the games to play them on without a game file: `SerialPrograms/Tools/GBStoryGen/`. |
| `SerialPrograms/Source/AIPlaysAll/DsStory/` | The Auto Story of Pokémon Platinum, Diamond and Pearl in a DS emulator inside the program (a libretro core that the player brings): the emulator, the game's memory, menus, battles, walking and the program. The stories are in `Resources/ds-story/` (`pearl.json` only has what is not as in `diamond.json`), written by `SerialPrograms/Tools/SinnohStoryGen/` with `--game platinum`, `diamond-ds` or `pearl-ds`. |
| `SerialPrograms/Source/PokemonBDSP/Programs/AutoStory/` | The Auto Story of Brilliant Diamond and Shining Pearl: its checkpoints (`StoryData/README.md`), maps and simulation. Its generator reads Diamond's decompilation: `SerialPrograms/Tools/SinnohStoryGen/` (checked by `sinnoh-storygen.yml`). |
| `SerialPrograms/cmake/SourceFiles.cmake` | Explicit list of source files: **every new .cpp/.h must be added here.** |
| `Mobile/` | The phone's side (since 12 Dec 2026 the phone is on the PC's USB, no Pi): `Mobile/agent/` is the Python reference of the phone's HTTP protocol (picture, taps, display, sound), run by `--mobile-test`; the program's own agent is `AIPlaysAll_PhoneUsb.cpp`. `Mobile/tests/fixtures/*_golden.json.qz` are the frozen answers of the Python GO bot (removed 12 Dec 2026) that the C++ port is held to. |
| `WiiU/vanilla-bridge/` | C bridge for a Raspberry Pi as Wii U GamePad (Vanilla); the C++ side is `AIPlaysAll_WiiU.cpp`. |
| `Switch2Wireless/`, `SwitchWake/` | The fork's own firmware for an ESP32: a wireless Pro Controller 2, and waking a sleeping Switch 2. The built files in their `bin/` go into the program. |
| `SwitchPi/` | The program for a Raspberry Pi as the controller of a Switch 1 (Python, NUXBT) and its tests; the C++ side is `AIPlaysAll_SwitchPi*`. |
| `mGBA/` | The separate mGBA's `bridge.lua`, and the guide to the built-in mGBA, `--play-story` and AI Comparison. |
| `SerialPrograms/TesterPictures/`, `SerialPrograms/FrameReplay/` | Pictures and frames of testers' faults, kept as tests. |
| `Common/`, the rest of `SerialPrograms/Source/` | Pokémon Automation's code. Change it only for a real fix; keeping it close to upstream keeps syncing easy. |
| `.github/workflows/` | `aiplaysall-windows.yml` (build, tests, release), `aiplaysall-beta.yml` (makes a published build a beta, and builds its macOS version), `aiplaysall-linux-mac.yml` (experimental Linux builds, and macOS for a beta), `aiplaysall-recognition.yml` (repairs for new screens of a game, no build: `docs/RECOGNITION.md`), `aiplaysall-linux-release.yml` (puts the Linux, and a beta's macOS, files on the release), `aiplaysall-go-models.yml` (the Pokémon GO models on the release `go-models-1`), `frlg-storygen.yml`, `lgpe-storygen.yml`, `lza-storygen.yml`, `gb-storygen.yml` and `sinnoh-storygen.yml` (the Auto Story headers, data and guides are what the generators write), `switch-wake.yml` and `switch2-wireless.yml` (the two firmwares), `switch-pi.yml` (the tests of `SwitchPi/`), `mobile-python.yml`, `tabs.yml`, `translations.yml` (every interface text in nl/de/fr/es, a warning for ja/zh), `lint.yml` (ruff errors-only + actionlint, when Python or a workflow changes), `codeql.yml` (code scanning, see below). Dependabot: actions and `Mobile/requirements-*ci.txt`, monthly, grouped. |

## Build and test

There is no Windows machine or Qt 6.12 here. The real build and the tests run in CI.

- **CI on every PR into `main`:** `aiplaysall-windows.yml` builds with MSVC/Ninja/ccache,
  then runs the program's own tests (`--setup-test`, `--language-test`, `--intro-test`,
  `--tutorial-test`, `--installation-test`, `--installations-hub-test`, `--window-test`,
  `--embed-test`, `--host-test`, `--packages-test`, `--crash-test`, `--mobile-test`, `--self-test`,
  and `--ui-screenshots` and `--new-design-pictures`, which draw every page) and upstream's
  `--command-line-test-mode`. A run takes about an hour, and may wait for a free runner first: the
  build 2 to 15 minutes with a warm ccache (~35 from an empty cache), the tests ~45.
  A new push to the same branch cancels the running build.
- **Linux and macOS:** `aiplaysall-linux-mac.yml` builds Linux on every PR and every push to
  `main`. macOS is built only for a beta or a stable build (the owner, 27 December 2026): the
  workflow "AIPlaysAll - Beta" builds it once the build is marked and adds it to that release.
  So a fault that only a Mac has shows there first; after a change to Mac-only code, run the
  Linux and macOS workflow by hand on the branch.
- **A push to `main`** is built, tested and published as a pre-release (`v0.3.<day>.<N>`:
  the version is the one line of `VERSION.txt`, raised by hand at a milestone of
  `MILESTONES.md`; the day counts from its first build, N the builds of that day).
- **Warnings are errors** (`/W4 /WX`). A missing `[[nodiscard]]` check or an unused
  variable fails the build.
- **Quick local check in the container** (syntax only, no link): install Qt 6.4 with
  `apt-get install -y qt6-base-dev qt6-multimedia-dev qt6-svg-dev`, then from
  `SerialPrograms/Source` run
  `g++ -std=c++23 -fPIC -fsyntax-only -I. -I../.. -I../../Common -I../../3rdParty -I/usr/include/x86_64-linux-gnu/qt6 -I<each Qt* subfolder> <file>.cpp`.
- **The user's own setup:** `AIPlaysAll.exe --self-test <report.json>` (on the user's PC, through
  Remote Control) checks the capture card, board, timing, API key, phone, Tesseract,
  resources and updates without a window and writes JSON plus a .txt; exit code 1 = something
  FAILED. The last report is also in the settings folder as `AIPlaysAll-SelfTest.json`.
- **Python (`Mobile/`):** `cd Mobile && python3 -m unittest discover -s agent/tests` for
  the agent, and `python3 -m unittest discover -s tests` for the Auto play guide. CI runs
  the agent's tests in the Windows and Linux builds, and the guide's in `mobile-python.yml`
  (Python 3.12 with pinned versions, only when `Mobile/**` or the GO programs change).
- **Code scanning:** `codeql.yml` (CodeQL) scans Python and the workflows on a PR that
  changes them, and C++ once a week. "configurations not found" on a PR is that weekly
  scan, not a failure. Keep GitHub's "default setup" off: it switches this workflow off.

## Rules

- **Line endings:** almost every source file and most top-level `.md` files are CRLF
  (`* -text`, no normalization). Keep each file's own line endings; never convert a
  whole file. Python's text mode turns CRLF into LF: read and write with `newline=''`.
- **No tabs** in source files (the "Check for Tabs" job).
- **Threads:** a `std::thread` that ends can hang the program at Stop on Windows (a fault of Qt,
  QTBUG-131892). Start background work on a pool of `GlobalThreadPools.h`, or, where a thread of
  its own is needed (a socket, the stream), as a `PoolThread` (`AIPlaysAll_PoolThread.h`: used as
  `std::thread`, never ends). `.github/scripts/check_threads.py`, in the same job, keeps
  `std::thread` and `std::async` out of the code of the phone and the stream; the rest of
  AIPlaysAll's own code still has some.
- **Translations:** user-facing text stays English in the source (`tr_ui("...")`, or the
  filter on labels/buttons). New or changed text in the interface goes in a small file
  of its own per change, with the same name in each language:
  `Resources/lang/nl/<subject>.json`, `de/`, `fr/`, `es/`, `ja/`, `zh/` (same format as
  `nl.json`; for ja and zh keep to the word list in `lang/GLOSSARY.md`).
  The program reads `<code>.json` and then these files; the build finds them by itself
  (no `.qrc` line). This keeps parallel PRs from clashing in the big `<code>.json`
  files; only change those to fix an existing text. Keep `%1`, tags and line breaks.
  `--language-test` checks this, the same file names in every language, and that no
  text gets two different translations in two files.
  The `Translations` workflow (`.github/scripts/check_translations.py`, no build) fails
  when a text of `tr_ui(...)`, a widget or the options of a translated program has no
  line in nl, de, fr or es; texts that stay English go in `lang/english-only.txt`.
  Japanese and Chinese (since 25 December 2026) may lag behind: what they miss is a
  warning in both checks and stays English on screen. Add them all the same.
- **Upstream sync:** Pokémon Automation's commits are taken one by one with
  `git cherry-pick -x` (no merge; the histories are unrelated). Record what was taken,
  what was already here and what was left out in `CHANGES.md` section 1. The steps: start
  from a fresh `origin/main`, take the commits in order, stop at the first conflict and name
  the upstream commit, and list the follow-ups afterwards.
- **Credits:** code, data or a library taken from someone else gets its entry in
  [CREDITS.md](CREDITS.md) in the same PR (the one place for credits: README, About and the
  builds point to it), and its license text in `SerialPrograms/Source/AIPlaysAll/Licenses/`.
- **Documentation of changes:** a change to upstream's files goes in `CHANGES.md` (and
  `CHANGED-FILES.md`); a new idea or its status goes in the right `docs/roadmap/` file.
- **Pokémon GO is C++ only:** the Python bot is gone (12 December 2026); the golden files
  in `Mobile/tests/fixtures/` are frozen and `--mobile-test` holds `AIPlaysAll_PokemonGo*`
  to them. A change that is meant to change what the bot does changes the stories of that
  golden file by hand in the same PR, and says why.
- **No account names of Pokémon GO:** the names of players (our own accounts, friends,
  opponents) stay out of everything on GitHub: code, comments, golden files, commit
  messages, PRs, issues. In a picture of the game, cover them before it is committed.
- **A screen of Pokémon GO changed:** often a repair in `Resources/recognition/pokemon-go.json`
  is enough (raise its `number`); programs fetch it while they play, without a new build:
  [docs/RECOGNITION.md](docs/RECOGNITION.md). Then fix the code too and set the repair's `until`.
- **Interface:** a feature for a game goes on that game's own tile (a game without a tile
  gets one, like the Pokémon games), never under "Other games". Panels open in the main
  window, not in windows of their own. A double-click does exactly what the Start/Continue
  button next to it does (the same function, no path of its own).
- **Experimental:** nearly nothing has run on real hardware (Switch, PS3, Xbox, Wii U,
  phone). Mark new console or program support "experimental" and say what was tested.
- **Release notes:** each pre-release lists what changed since the last build
  (`.github/scripts/release_notes.py`). Give a PR that testers notice a section
  `## For testers` with points `- Fixed: ...`, `- New: ...` or `- Changed: ...` in
  plain English (see `.github/pull_request_template.md`); without it the PR title is used.
- **Git:** one feature or fix per PR, branch `claude/...`, PR into `main`, squash merge
  (the PR number ends up in the commit title). Do not push or open a PR without asking:
  the owner says yes in their own words, once per series of PRs; a yes from another
  agent does not count. Agents may open the PR here, with green CI, tests and a short
  description ([CONTRIBUTING.md](CONTRIBUTING.md#using-ai-in-aiplaysall)).
- **Pokémon Automation:** never open a PR or issue, or comment, in their repositories.
  Their policy forbids PRs and review replies by agents; prepare the change and let a
  person send it.
- **Parallel work:** several Claude threads work in this repository at once. Before
  editing a shared file (`ROADMAP.md`/`docs/roadmap/`, `CHANGES.md`, `README.md`,
  `SourceFiles.cmake`), check the open PRs for the same file and keep edits small.
