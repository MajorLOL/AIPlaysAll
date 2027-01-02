# mGBA as a console (experimental)

AIPlaysAll can drive the Game Boy Advance emulator [mGBA](https://mgba.io/) the way it drives a
Switch: the picture comes in as a video source, and the buttons go out as a controller. A small
Lua script inside mGBA (`bridge.lua`) holds the emulator frame by frame, so every press lands on
the frame the program meant. It makes it possible to try the programs of FireRed and LeafGreen and
of Ruby, Sapphire and Emerald, and AI Plays, without a console, a capture card or a board.

**Experimental.** The code comes from dayfine's fork of Pokémon Automation (MIT, see below), where
it ran the FRLG Auto Story on mGBA. In AIPlaysAll a separate mGBA with `bridge.lua` is only checked by
the unit tests (a made-up bridge, no mGBA). The built-in mGBA is tested further: see below.

## The easy way: mGBA built into AIPlaysAll

AIPlaysAll has mGBA itself inside it, for games of the Game Boy, the Game Boy
Color and the Game Boy Advance (libmgba 0.11, see [CREDITS.md](../CREDITS.md)). Nothing else to
install, no script to load:

1. Under **Games**, open the game, choose the program and press **Everything on one page**. Under
   **Video Input**, pick **Built-in mGBA (experimental)** and choose your game (a `.gba`, `.gbc` or
   `.gb` file of your own; AIPlaysAll does not include or download one). Pick it again to choose
   another game.
2. On the same page, as the controller, **TCP: mGBA Link** with its default address
   (`127.0.0.1:47801`): the built-in mGBA answers there for this program.
3. For FireRed and LeafGreen, and for Ruby, Sapphire and Emerald: the game's own Game Settings,
   **Device: GBA Emulator (mGBA, experimental)**.

Pokémon Red, Blue and Yellow, and Gold, Silver and Crystal, each have a tile on the page with the
games, with AI Plays and Macro. Any other game: the tile *Game Boy games*. On these tiles the button
*Choose your game file...* at the top of AI Plays does steps 1 and 2 for you.
Both Pokémon tiles have an *Auto Story* (experimental, played only on a model of these games so far):
from a new game to the Hall of Fame, and in Gold, Silver and Crystal on to Red on Mt. Silver. The
guides: [Red, Blue and Yellow](../docs/RBY-AUTOSTORY.md), [Gold, Silver and Crystal](../docs/GSC-AUTOSTORY.md).
The tile of Gold, Silver and Crystal also has three shiny hunts (experimental): starters and gifts,
wild Pokémon, and the egg of the Day Care. They run the game as fast as the computer can and read
from its memory whether a Pokémon is shiny. Only the English games are known; another language is
refused with a message.

The game runs inside the program at its own speed and keeps running when you press "Reset Video".
The game's own save (what it writes when you save in the game) goes next to the game as `.sav`, the
same file mGBA uses, so you can go on in either. The built-in mGBA speaks the same protocol as
`bridge.lua` (below) on `127.0.0.1:47811` (or the next free port), so another program could use it
too. A Game Boy picture (160x144) is shown 7.5 times as large, over the whole height; a game for the
Super Game Boy has its colors, without the border. Experimental: tested with tiny games written for
the tests, one for each of the three consoles, and with FireRed itself (the Auto Story, below), not yet
with Red.

### The Auto Story on its own, to find what goes wrong

`AIPlaysAll --play-story <folder>` plays the Auto Story of FireRed or LeafGreen in the built-in mGBA
with nobody there: no window, no console. The program sees only the picture and presses only
buttons, as on a Switch, but the time in which it only waits is skipped, so the hours of the game pass
faster. It stops at the first place where the program cannot go on, and keeps what is needed to
repair it. One file goes in the folder, `run.json`:

```json
{
    "game": "my-firered.gba",
    "start": "new",
    "options": { "STARTER": "charmander", "END_SEGMENT": "c10_04_champion" }
}
```

| Name | What |
|---|---|
| `game` | Your own game file (needed). English FireRed is what the Auto Story was made on. |
| `start` | `"new"` for a new game, `"last"` (when left out) to go on from the newest checkpoint, or a checkpoint by its name or number |
| `options` | Options of the Auto Story, by their names in the settings file. A wrong name is refused, with the list of the right ones. FireRed or LeafGreen comes from the game file |
| `stop_after_minutes`, `stop_after_game_hours` | A limit, in real minutes or in hours of the game |
| `stop_without_save_hours` | So many hours of the game without a save count as stuck (8 when left out, 0 for never) |
| `real_time` | `true` plays as slowly as a console |
| `work_rate` | How fast time goes while the program works (1 when left out). Below 1 makes a slow computer look faster to the program |

What comes of it, in the same folder:

- `report.md`: how far it came, how fast, and what failed, the same failures together.
- `checkpoints/<number>-<part>-<step>/`: one for each save in the game. A run can start again from any
  of them, for example after a repair, also in another folder: copy the folder of the checkpoint there.
- `failures/<number>-<part>-<step>/`: the screen, the last minute before the failure as one picture
  (`last-minute.png`), a save state for mGBA (`game.state`) and what the game itself says about the
  team, the badges, the money and the place (`about.json`).
- `AIPlaysAll.log`, and the save the game uses now, `game.sav`.

Make a file named `stop` in the folder to stop it. On Linux without a screen, set
`QT_QPA_PLATFORM=offscreen` first. The exit code is 0 when the story went as far as asked, 1 when it
stopped with an error or before that, 2 when it could not start (`report.md` says why). Your own
settings and saves are not touched, and a run can go on next to the program itself, or next to another
run in another folder. The program's wait times are as written, not fitted to the computer, so what
fails should fail again from its checkpoint.

The rest of this page is about the separate mGBA with `bridge.lua`, which stays as a choice.

## What you need

- mGBA 0.10.5 or later, the official build (it has the scripting).
- Your own game. AIPlaysAll does not include or download one.

## Set up

1. Start mGBA and load the game (File > Load ROM).
2. Tools > Scripting, then File > Load script, and pick `bridge.lua` from this folder (in the
   release: the folder `mGBA` next to `AIPlaysAll.exe`). The scripting window prints
   `[mgba-link] MgbaLink v1 ... listening on 127.0.0.1:47801` (or the next free port).
3. In AIPlaysAll, on **Everything on one page** of the program, choose **mGBA Link** as the video
   input and **TCP: mGBA Link** as the controller, both with the address the script printed
   (`127.0.0.1:47801` by default).
4. For the programs of FireRed and LeafGreen, and of Ruby, Sapphire and Emerald: the game's own Game
   Settings, **Device: GBA Emulator (mGBA, experimental)**. The programs then skip the Switch's HOME
   menu and black border check.

Load the script again after each start of mGBA. To load a changed script, first use File > Reset in
the scripting window.

## How it works

- **Picture:** the GBA picture (240x160) is scaled 6.5 times, without smoothing, into a 1920x1080
  frame at the place where the Switch version shows it. The readers of FRLG and of Ruby, Sapphire and
  Emerald then see the same picture as on a console. It goes from mGBA to AIPlaysAll as a PNG in
  the temporary folder of your computer. When it cannot be written or read, the log says so once,
  with the file; `frame_path` at the top of the script names another file. On Windows the
  `bridge.lua` of version 0.2 gives no picture: load the one of this version.
- **Buttons:** the Pro Controller's A, B, L, R, Plus (Start), Minus (Select) and D-pad, and the left
  stick as D-pad past half way. The other buttons do nothing.
- **Clock:** AIPlaysAll tells the emulator how far it may run (`GRANT`) about every 8 ms, two frames
  ahead. If AIPlaysAll is busy, the game waits instead of skipping frames. A press of 80 ms is 5
  frames (one GBA frame is 16.74 ms).
- **Standing still:** in AI Plays of a Game Boy game the emulator waits while the AI thinks, for as
  long as that takes, and goes on with the AI's next press (an option of the page, on by itself). The
  separate mGBA may not react to its own window in that time. When the program stops, the game runs
  on.
- The protocol is in [PROTOCOL.md](PROTOCOL.md).
- To hide the entries, start AIPlaysAll with the environment variable `PA_MGBA_LINK=0`.

## The game's memory (FireRed and LeafGreen)

With `bridge.lua` 0.2 or newer (this build's is 0.4) the program can also read the GBA's memory, without changing it
(the command `READ`). AI Plays of FireRed and LeafGreen uses that: after every action the AI gets,
next to what is read from the picture, the team (species, level, HP, status, shiny), the other side of
a battle (a shiny is known at once), the badges, the Pokédex and the money. On a Switch this part is
left out. The code is `AIPlaysAll_FrlgMemory.*`, written from public descriptions of the Gen 3 layout
(Bulbapedia, pret/pokefirered), not from PKHeX. Experimental: tested on made-up memory only. If an
older `bridge.lua` is loaded, the log says so once and AI Plays goes on without it.

## AI Comparison: which AI plays best

*AI Comparison*, in the list of FireRed and LeafGreen, lets several AIs play the same short tasks and
says which one plays best and which one is the cheapest. It needs the built-in mGBA with your own
game, the controller *TCP: mGBA Link* and the Device *GBA Emulator* (the easy way, above), and an
account or key for each AI (*AI Assistant*, *Settings*, *AI services*).

- **The same beginning for everyone.** Each try starts from the same save state. *A new game* has
  eight tasks: leave the house, get the first Pokémon, beat the rival, walk to Viridian City, heal at
  its Pokémon Center, bring Professor Oak his parcel, catch a Pokémon, reach Pewter City. A task
  begins where the first AI that solved the one before it ended, and that moment is kept for later
  comparisons. *Where the game is now* is one task from the moment you press Start: heal, catch a
  Pokémon, win a badge, or a goal in your own words.
- **The game decides, not the AI.** The program reads in the game's memory whether a task is done. An
  AI that says it is done when it is not, is told apart in the report. Only a goal of your own goes by
  what the AI says. The AIs play with the help and the rules of AI Plays: for a goal of your own too,
  they may not save, buy, sell or trade.
- **It costs money.** The services bill each request. *Most that each try may cost* and *Most that
  everything together may cost* hold that back, counted with the public prices. (The last request of a try
  can go a little over it: what it costs is only known afterwards.) A round is one try of every AI, and
  only begins when there is money left for all of them. A try of an AI of which the price is not known
  is held back by the actions and minutes only, and counts for an equal share of the total.
- **Luck.** The same AI does not play the same way twice. One try for each task is a first
  impression; three say a lot more, and cost three times as much.
- **Your own game** is set aside while the program runs and goes on where it was, also after Stop. Its
  save is not touched.

The results are in the folder `PokemonFRLG-AiComparison`, next to the program's folder `UserSettings`,
with a folder in it for each game file: `report.html` with every try, and `results.json`. Results of
earlier comparisons with the same game and beginnings count along, if they would have ended the same
way with the limits of now.
Experimental: tried with a game and AIs made for the test, not with a real FireRed or a real AI yet.

## Not yet

- The FRLG programs that restart the game through the HOME menu (the RNG programs' hard reset) do not
  work on mGBA: HOME does nothing there. They say so and stop at the start. The Auto Story restarts with the game's own soft reset, which
  works. No program of Ruby, Sapphire and Emerald restarts through HOME.
- The built-in mGBA gives no sound. The hunts of FireRed and LeafGreen know a shiny there by its
  colors (experimental). Those of Ruby, Sapphire and Emerald that listen for the shiny sound say so and
  stop at the start. Gift Reset of Ruby, Sapphire and Emerald looks at the summary screen
  and needs no sound.
- Save states as starting points for tests, and replaying a recorded run in CI.

## Credit

`bridge.lua`, `bridge_test.lua`, `PROTOCOL.md` and the C++ code in `Controllers/MgbaLink`,
`NintendoSwitch/Controllers/MgbaLink` and `VideoSource_MgbaLink` are by dayfine (Di Fan), from
[dayfine/Arduino-Source](https://github.com/dayfine/Arduino-Source) (branches `agents` and
`lab/mgba-frlg`), under the MIT license. The idea also appears in his project
[GamePilot](https://github.com/dayfine/GamePilot) (MIT). AIPlaysAll changed: the entries show for
everyone instead of only in Developer mode, the unit tests use the newer server sockets of
Pokémon Automation, and the paths in the comments.

The bridge's own tests: `lua5.4 mGBA/bridge_test.lua` (no mGBA needed).
