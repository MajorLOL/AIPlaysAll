# Recorded runs, replayed as tests

Each folder here is a case: the frames of a few seconds of a run (`0.png`, `50.png`, ...: the name is
the time in milliseconds from the start) and a `case.json` that says which watcher the program used,
which part of the recording it watched and what it should find. Every build plays the frames again
through that watcher (the unit test "AIPlaysAll::FrameReplay - the recorded cases", run by
`--command-line-test-mode`). When a reader's threshold changes, the build shows at once whether a
recorded run still comes out the same.

The format and how to cut a case from an error report's `Video.mp4` are in
[AIPlaysAll_FrameReplay.h](../Source/AIPlaysAll/AIPlaysAll_FrameReplay.h). Keep a case small: a few seconds,
and only the frames where something changes (a frame shows until the next one).

`example-door-fade` is made up, to show the format. Real cases come from runs on a console or on mGBA
(`mGBA/README.md`). Game screenshots stay out of this folder unless they are your own captures.

After the recorded runs of GamePilot and the frame replay of dayfine's fork of Pokémon Automation
(both MIT, by dayfine).
