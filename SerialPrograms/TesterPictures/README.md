# Tester pictures, kept as tests

When a tester reports a fault and sends a picture of it, the picture becomes a test here, so that the
fix stays fixed. Every build runs the program's own readers on each picture again and checks that they
read what a person sees on it (one unit test per case, "AIPlaysAll::TesterPictures - &lt;case&gt;", run by
`--command-line-test-mode` in CI, and in the Linux build also with the picture in the colors of three
other capture cards, once `AIPlaysAll_TestImageColors.cpp` says which card took it). When a later
change to a reader breaks a case, the build fails and names the picture.

For a fault that takes a few seconds (a fade, a black screen that does not end), use
[FrameReplay](../FrameReplay/README.md) instead: frames and a watcher.

## A case

A JSON file, in a folder per game (`FRLG/`, `GO/`), with the picture next to it under the same name:

```json
{
    "why": "what went wrong, and in which build",
    "from": "who sent it and when",
    "fixed_in": "#273",
    "checks": {
        "frlg_yes_arrow": true,
        "frlg_fight_moves": ["GROWL", "TACKLE", "", ""]
    }
}
```

`"picture"` may name the file instead (next to the JSON), or `"CommandLineTests/<path>"`: a picture of
Pokémon Automation's test repository, which CI checks out, without copying it here. Such a case is
skipped when that repository is not next to the program.

The checks are the readers the programs use; the list, and what each one expects, is at the top of
[AIPlaysAll_TesterPictures.h](../Source/AIPlaysAll/AIPlaysAll_TesterPictures.h). An unknown check, a
value of the wrong kind or a missing picture fails the test, so a mistake in a case does not pass in
silence. A reader that is not in the list yet is one `if` in `run_tester_picture_check()`.

## Adding a picture from a tester

1. **Get the frame the program saw, not a screenshot of the window.** The readers look at the whole
   capture frame (16:9, the game where the console puts it). Good sources, in this order:
   - the picture in the program's `ErrorDumps` folder that the log names ("Saving failed inference
     image to: ...ErrorDumps/<date>-<what>.png");
   - the `Video.mp4` under `ErrorReports/` in the test log zip, or in the folder `ErrorReportsLocal` (the
     last 30 seconds, 2 pictures a second unless *Stream History* in the settings is set higher);
   - the tester's own capture of the console (OBS, a capture card's app) at full size.
   A screenshot of the program's window shows the game at about 400 pixels wide: too small and the
   wrong shape. Ask the tester for one of the above instead.
2. **Look at it** and decide what each reader should say on it. Write that, not what the program read:
   the case is there because the program read it wrong.
3. **Make the case**:

   ```sh
   python3 SerialPrograms/TesterPictures/add_picture.py FRLG/save-hang-slow-text ErrorDumps/....png \
       --why "Save hung with Text Speed Slow (build 151)" --from "external tester, Discord, 4 Dec 2026" \
       --fixed-in "#273" --check frlg_yes_arrow=true --check frlg_no_arrow=false
   python3 SerialPrograms/TesterPictures/add_picture.py FRLG/growl-as-flail Video.mp4 --at -2.5 \
       --check 'frlg_fight_moves=["GROWL","TACKLE","",""]'
   ```

   It refuses a picture that is not 16:9 (a screenshot of the window) and keeps the frame as PNG.
   Without `--check` it writes every check as `null`, which fails: fill them in.
4. **Put it in the PR of the fix.** Without the fix the case should fail; with it, pass. If the fix
   comes later, the case can go in first with only the checks that already pass, and the PR of the fix
   adds the one that failed.

To run only these tests on a Windows build:
`AIPlaysAll.exe --command-line-test-mode --test-substring TesterPictures`, from a folder where
`TesterPictures` is in the folder or up to four above it (as in the repository), or with the
environment variable `AIPLAYSALL_TESTER_PICTURES` set to this folder.

## Pokémon GO

A case in `GO/` is a screenshot of the phone, upright, not a capture frame: the bot of the phone keeps
the pictures of its trouble in `PokemonGo/pictures/` of the program's user files (`g_stuck.png`,
`g_send_stuck.png` ...), and a test log zip has them under `pictures/PokemonGo/`. The checks are the
bot's own readers (`go_map`, `go_encounter`, `go_dimmed`, `go_stop_spun`, `go_bag_full`,
`go_gift_screen`, `go_quest_gold`, `go_versus`, `go_fight_hud`; the list is in
[AIPlaysAll_TesterPictures.h](../Source/AIPlaysAll/AIPlaysAll_TesterPictures.h)), each true or false:

```sh
python3 SerialPrograms/TesterPictures/add_picture.py GO/stuck-on-gift g_send_stuck.png \
    --why "Stuck on a gift (build 160)" --check go_gift_screen=true --check go_map=false
```

Look at the picture first: the map shows where the player is, and the profile and friend screens show
names. Leave such a picture out, or keep it only when its owner agreed that it is public.

## What goes in here

- Only pictures that a tester sent for a report and agreed to share (the repository is public), or
  our own captures. In `"from"`, no tester's name unless they asked for it: "external tester, Discord".
- One picture per fault. A PNG of 1920 × 1080 is 1 to 3 MB; a 4K frame can be scaled to 1920 × 1080
  first (`ffmpeg -i in.png -vf scale=1920:1080:flags=neighbor out.png`) when the fault is not about
  the size.
