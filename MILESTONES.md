# AIPlaysAll: versions and milestones

A build is called `<version>.<day>.<N>`, for example `0.3.8.4`: the 4th build of
the 8th day of version 0.3. The version only goes up when a milestone below is
reached. The day counts from the first build of that version (day 1, Dutch time,
at most 99), and `N` counts the builds of that day and starts again at 1 every
day, so the numbers stay small however many merges there are. Until 12 December
2026 the day was always 0 and `N` counted every build of the version (0.3.0.1 to
0.3.0.103); the next build after those is a day build (0.3.8.1) and is newer.

## How to raise the version

1. Reach the milestone (the "Done when" line), and tick it here with the date
   and the build that did it.
2. Change the one line in [`VERSION.txt`](VERSION.txt) (for example `0.3` to `0.4`) in
   the same pull request. Nothing else moves the version: not a merge, not the
   number of builds.
3. The next build of `main` is `0.4.1.1`. Programs on 0.3 see it as an update
   in their channel (every build, beta or stable) like any newer build: the updater compares
   the four numbers in order (`version_number()` in
   `SerialPrograms/Source/AIPlaysAll/AIPlaysAll_Update.cpp`).

Rules: the version never goes back (the workflow refuses a `VERSION.txt` lower than
one that has builds), and it stays `<one digit>.<one or two digits>`. "Tried" means on real hardware by
MajorLOL or a tester, with the item ticked in
[docs/HARDWARE-TESTS.md](docs/HARDWARE-TESTS.md), unless the line says CI.

The `v0.73.1` in About ("Build 0.3.23.6, on Pokémon Automation v0.73.1") is the
version of Pokémon Automation this fork is built on; it changes with an upstream
sync, not with these milestones.

## The milestones

| Version | Milestone | Done when |
|---|---|---|
| 0.1 | First versioned builds (0.1.0.0 to 0.1.0.10) | Done, November 2026. |
| 0.2 | Updater, the AI Assistant, AI Plays, the phone (0.2.0.0 to 0.2.0.173) | Done, November to 5 December 2026. |
| **0.3** | **AIPlaysAll of its own**: its name and logo, dev and beta channels, FRLG AutoStory to Mt. Moon, Pokémon GO Auto play, the experimental consoles | Done, 5 December 2026: the first version set by this file. |
| 0.4 | **Linux and macOS** | Builds for Linux come out of CI with every merge and for macOS with every beta, and each one starts, runs its tests and connects to a board on a real computer once. |
| 0.5 | **FRLG Auto Story through Brock and Lt. Surge** | Chapters 0 to 3 of [docs/FRLG-AUTOSTORY.md](docs/FRLG-AUTOSTORY.md) from a new game on a real Switch, without a hand on the controller. |
| 0.6 | **Pokémon GO Auto play for a whole day** | A full day (from its start time to its limit) without an error window or a stuck game, and HARDWARE-TESTS 5.1 to 5.5 ticked. |
| 0.7 | **Tried on the PC and the Switch, and a stable channel** | HARDWARE-TESTS sections 1 to 3 ticked; a beta a week without a serious report becomes the first stable release. |
| 0.8 | **FRLG Auto Story beats the Elite Four** | Chapters 0 to 10 (Champion) in one run on a real Switch or mGBA, without help. |
| 0.9 | **Other consoles confirmed** | Three consoles of HARDWARE-TESTS section 6 tried by a tester and marked working in the Consoles panel (**Devices**, **Compare the consoles**). |
| **1.0** | **FRLG Auto Story plays the whole game** | All chapters, 0 to 20, from a new game, without help; 0.4 to 0.9 done. |

The order between 0.4 and 0.9 may change; reach one out of turn and it takes the
next free number, with this table brought in line in the same pull request.
