Part of the [AIPlaysAll roadmap](../../ROADMAP.md).

## 5. Keeping up with Pokémon Automation

The branch takes Pokémon Automation's changes commit by commit (`git cherry-pick -x`), since this repository starts as a snapshot and shares no history with it; everything that was taken is in [CHANGES.md](../../CHANGES.md), section 1. AIPlaysAll's own code sits mostly in one folder (`SerialPrograms/Source/AIPlaysAll`) to keep those merges small; the files it changes elsewhere are listed in [CHANGED-FILES.md](../../CHANGED-FILES.md).

Where it stands on 1 January 2027: Pokémon Automation's `main` was read commit by commit up to #2137 (21 December 2026), and what it merged after that was read in rounds up to 27 December; of both, what is useful here was taken. On 1 January 2027 five more came ahead of the next round: #2252, #2266, #2271, #2275 and #2287. Left out on purpose, among others: ONNX Runtime 1.32 (#2139: its builds for Linux and macOS send usage data) and the start with F5 (#2129). Next: a round over what was merged there since 28 December.

The fixes and the video frame conversion are separate commits, so that they can be offered to Pokémon Automation one at a time (its rules: new contributors at most two open pull requests, opened and answered by a person).

### What Pokémon Automation is working on (read on 28 November 2026)

From the channel #program-development of Pokémon Automation's Discord, 7 to 28 November 2026:

- **Home Box Sorter, new navigation** (dolphincurry): it moves through the boxes in the box view or the page view, and sorting 100 boxes (about 2,500 swaps) took 12.4 hours instead of 29.2 in its first test. Taken on 11 December 2026 (#2004, #2008, #2036: [CHANGES.md](../../CHANGES.md), section 1).
- **BDSP Auto Story** (Butters): not finished, but it can be tested from a pull request to upstream's packages repository. It comes in small pieces (OCR dictionaries, a menu cursor detector). AIPlaysAll has one of its own since 29 December 2026: dayfine's start and a generated rest ([BDSP-AUTOSTORY.md](../BDSP-AUTOSTORY.md)).
- **The structure of an Auto Story**: upstream (jw) does not want an Auto Story driven by JSON data; new ones follow the segments in C++ of the SV and LZA Auto Story. AIPlaysAll's FRLG Auto Story, with its route data and generator in `SerialPrograms/Tools/FRLGStoryGen`, stays AIPlaysAll's own and is not offered upstream. The same goes for the Legends: Z-A Auto Story (23 December 2026), whose checkpoints are JSON files built into the program: it is dayfine's, and theirs to offer.
- **One language**: Pokémon Automation stays C and C++. Python is for trying things out and never goes into a release. AIPlaysAll's Pokémon GO bot is C++ for the same reason.
- **mGBA as a device, and the program without a window** (dayfine, in his fork and in GamePilot, MIT): FRLG played on the emulator at double speed, which found the hardest checkpoints of his Auto Story in one night. AIPlaysAll has both since December 2026: the built-in mGBA and `--play-story` (section 3, "The emulator mGBA as a console").
- **ONNX Runtime**: a security problem took its download offline and stopped upstream's builds for Linux and Mac (fixed with a NuGet copy, upstream PR #1928). AIPlaysAll built for Windows only then, from the copies in `3rdPartyBinaries`, and was not affected. Since 5 December 2026 it also builds for Linux and macOS (`aiplaysall-linux-mac.yml`; since 27 December macOS only for a beta or a stable build): Linux downloads ONNX Runtime as upstream does (with the NuGet copy as a fallback), macOS uses the copy in `3rdPartyBinaries`.
- **A crash in the controller list** (the list of serial ports updated from the poller's thread): fixed in AIPlaysAll already, the update goes to the GUI thread (`SerialPABotBase2_SelectorWidget.h`).
