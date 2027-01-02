# AIPlaysAll: known issues

What is known to be broken or unfinished in the current builds. Every release lists the points below under **Known issues**, right after "What's new", so a tester sees them before trying a build ([known_issues.py](../.github/scripts/known_issues.py) reads this file at the commit of the build).

How to keep this list:

- A pull request that leaves something broken that testers will notice adds a point here. The pull request that fixes it takes the point out (and says `- Fixed: ...` in its section "For testers").
- One point per problem, in plain English, starting with the part it is about in bold. Link the issue when there is one: `(#12)`.
- Only what is known to fail on real hardware or is known to be unfinished. What was simply never tried is on the [hardware status board](HARDWARE-STATUS.md) and in the [hardware test list](HARDWARE-TESTS.md), not here.
- Only the points under the heading "Known issues" go into the release notes; the rest of this file does not.

## Known issues

- **FireRed / LeafGreen Auto Story** has played the whole story and part of the Pokédex collection on a real Switch, but over many runs with restarts in between: it still stops at some places; the [chapter guide](FRLG-AUTOSTORY.md) shows where it goes.
- **Scarlet / Violet Auto Story** came to just before the Pokémon Center of Porto Marinada on a Switch, over several runs with stops in between.
- **The other stories**: that of Sword and Shield stopped on one Switch on the way to Hop's house (checkpoint 01.03). That is repaired since v0.3.29.3, but not tried again yet. That of Legends: Z-A played up to Main Mission 3 on one Switch; what comes after that has not been played through yet. The rest have not run on a console with AIPlaysAll yet: expect them to stop.
- **Pokémon GO Auto play** has only run on a Galaxy Z Fold3 for long, and some screens of the game are not known yet: it can stop on one of those and start the app again.
- **Arknights and Azur Lane** have not run on a phone yet. They know only the English version, and Arknights only with its normal home screen (not another theme). *Battle Script* was compared with pictures of real battles, but has not played one. *Operator List* leaves the Elite phase empty where the level does not prove it.
- **Arknights on a PC**: the PC version probably comes with an anti-cheat, and then AIPlaysAll does not play it. Google Play Games was not tried. **Arknights: Endfield** has an anti-cheat on the PC for certain: on a phone only.
- **Fate/Grand Order** has not run on a phone yet. The first thing to try is *What the Program Sees*: it touches nothing and says whether your phone is understood. Choosing a class of the supports is not for a player who has not finished Solomon: Fate/Grand Automata's players report that the game's button Start Quest then does nothing until you go back once.
- **Pokémon Showdown**: the login of the official site has only been tried against a made-up server. Double battles are not supported.
- **Most consoles** other than the Switch have never been tried with a real console: expect setup problems, and tell us what you find.
- **Twitch streaming** is being tested and debugged on live streams: detours, `!help` and the other chat commands still go wrong at times. The commentary is in test there too. Co-op, also from the chat (`!join`), has not been tried on a real Switch over the internet yet.
- **Controllers of the Switch 2** (Pro Controller 2, Joy-Con 2, GameCube controller) on this computer cannot be read yet, by cable or Bluetooth, so they play neither the console nor Co-op. Use a Pro Controller of the first Switch, or an Xbox or PlayStation pad.
- **Linux and macOS** have not yet run with a board and a capture card on a real computer; the Mac app is not signed, so macOS warns about it.
- **Streaming without OBS on Linux** uses NVIDIA's encoder, Intel's or AMD's (VAAPI), or else the processor: x264 if the package `ffmpeg` is installed, or OpenH264 if `libopenh264-7` (or `openh264`) is. Only the processor part is tested, on GitHub's machines; NVIDIA and VAAPI are untried on a real PC. Without any of them there is no stream.
