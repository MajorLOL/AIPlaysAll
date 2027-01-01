# Legends: Z-A Auto Story

*Experimental.* Plays Pokémon Legends: Z-A from a new game through Main Mission 3, in the game's own tile under **Story**. The story comes from [dayfine](https://github.com/dayfine/Arduino-Source) (MIT), who played it on their own Switch. With AIPlaysAll it has not run on a console yet: [item 2.22 of the test list](HARDWARE-TESTS.md) says what to try.

- [Before you start](#before-you-start)
- [When something goes wrong](#when-something-goes-wrong)
- [The free Vivillon](#the-free-vivillon)
- [After Main Mission 3: Follow the Story](#after-main-mission-3-follow-the-story)
- [The checkpoints](#the-checkpoints)
- [Adding the next part of the story yourself](#adding-the-next-part-of-the-story-yourself)

## Before you start

1. A new game needs a user of the console **without a save of this game**. The program never deletes a save; a second user on the Switch is the safe way to try it.
2. Put the game among the first 8 tiles of the HOME screen. A new game starts from any screen: the program presses HOME, closes the game that runs (save in it first) and starts Legends: Z-A.
3. Set *Game Language*, *Player Look*, *Player Name* and *Starter*. For a run that goes on from a save, set the language too: a part that fast travels reads the names of the places in it.
4. *Checkpoints* is the part of the story to play, from the start to the end checkpoint. Start with `01.00a` for a new game.

After every autosave of the game the program sets the start checkpoint to it. To go on after a stop, press Start again.

A run that ends at the last checkpoint goes on by itself with what [Follow the Story](#after-main-mission-3-follow-the-story) does, unless *Go on after the last checkpoint* is off. When it stops after that point, go on with the program *Follow the Story*: the Auto Story knows no save after its last checkpoint.

## When something goes wrong

A step that fails does not stop the run at once. The program loads the game's last autosave, looks where that is, and plays on from there, as often as *Attempts per Checkpoint* says. It counts again from zero after every save further on. If it does not find the HOME screen or the tile of the game, it keeps a picture of what it saw for the test log. When it stops for good, it takes a picture of the screen, goes to HOME (so that nothing can attack the player while it stands still) and says at which checkpoint and step it was.

With *Start again by itself after an error* the programs page then presses Start again after a minute, at most 3 times an hour. When the board came loose from the computer, it waits until the board is back.

## The free Vivillon

*Experimental: tried on dayfine's pictures of the screens and in a made-up game, not on a console with AIPlaysAll yet.* Until **26 February 2027, 01:59 UTC** every save gets a Vivillon with the Poke Ball pattern for free ([Nintendo and The Pokémon Company](https://plza-news.pokemon-home.com/en/page/50.html)). It is a Mystery Gift, and Link Play has the Mystery Gifts once Mable gives you the Rewards of her research in Main Mission 3. That is the last checkpoint of the Auto Story, so a run from a new game gets there by itself.

- **The Auto Story** saves the game after its last checkpoint and gets the gift, unless *Get the free Vivillon* is off, and then goes on with the story. When it does not work, it says why and goes on all the same. It stops only when the Vivillon was received and the game could not be saved after it.
- **A save that is further on** gets it with the program *Claim the Free Vivillon* on the same tile: set *Game Language*, stand on the overworld and press Start.

What it needs: the console on the Internet, and its user linked to a Nintendo Account. Nintendo Switch Online and a code are not needed. The gift goes to the party, or to the boxes when the party is full. Each save gets it once.

## After Main Mission 3: Follow the Story

*Experimental, and only tried in a made-up city on the computer: it has not run on a console yet.* A second program on the same tile, **Follow the Story**, plays on from any save after Main Mission 3, and the Auto Story goes on this way after its last checkpoint. It knows no routes. It does what the game itself tells a player: it looks for the marker of the mission on the minimap, finds a way there over the streets and through the gates of the zones, presses A at the prompt, reads on through the talks and fights the battles.

**Before you start**

1. In the game, keep *Minimap Rotation* in the options on **Fixed** (it starts that way: north stays at the top). The program cannot find its way on a map that turns.
2. Set *Game Language*: the program reads the names of the places it flies to.
3. Save, stand outside in the city and press Start. A team that is a few levels above the story helps more than any option.

**What it does**

- **No mission on the minimap?** It opens the map and turns the guidance on for the newest main mission in the mission list.
- **The story waits for ticket points?** With *Z-A Royale* on it waits for the night, goes to a Battle Zone and battles there until the story goes on, for at most 10 nights.
- **Low on HP?** It flies to a Pokémon Center (from Main Mission 4 on).
- **A menu?** It takes the first answer. When the same question comes back it presses B, and after that it tries the next answers. An elevator that brings it back to the same floor gets another floor. In a shop it presses B, so it should not buy anything.
- **It cannot get to the mission?** It tries again from other sides, with a flight to another Pokémon Center and a night of the Z-A Royale in between, five times in all.
- **It still cannot go on?** It loads the last save and tries again, as often as *Loads of the save* says. It does not after 15 lost battles in one mission or when no mission shows, because a load would not change that. Then it goes to HOME, so that nothing can attack, and says what to do yourself.

**What you do yourself.** These parts are too special for it. Do them, and start Follow the Story after it:

- missions that end on a roof or that ask you to climb, and mazes inside buildings;
- Main Mission 5: the side missions that the story asks for first;
- Main Mission 14: the password and the questions;
- Main Missions 27 and 34: side missions 061 and (by one guide) 092, which make the Holovator on the way work;
- a Rogue Mega Evolution that it keeps losing;
- the surveys of Hyperspace Lumiose in Mega Dimension: catching and collecting for points.

The marker of the missions of Mega Dimension has another shape and other colors. The program looks for them as they are on the large map: no picture of one on the small map was at hand. It has never been tried on Mega Dimension.

## The checkpoints

"Checked by" is how the program knows, after loading a save, that it is at this checkpoint.

| Checkpoint | What it does | Checked by |
|---|---|---|
| `01.00a` | New game choices | no save yet |
| `01.00b` | Confirm Choices to the station platform | no save yet |
| `01.01` | The platform to Main Mission 01 | the autosave before it |
| `01.02` | Main Mission 01: chase Pancham to the battle area | the autosave before it |
| `01.03` | Main Mission 01: the starter and Andi | the autosave before it |
| `02.01` | Main Mission 02: Battle Zone to Brigitte | the autosave before it |
| `02.02` | Main Mission 02: after Brigitte to Hotel Z | the autosave before it |
| `02.03` | Main Mission 02: into the Hotel Z lobby | the autosave before it |
| `02.04` | Main Mission 02: Hotel Z check-in | the autosave before it |
| `02.05` | Main Mission 02: Hotel Z elevator to Room 202 | the autosave before it |
| `02.06` | Main Mission 02: the night in Room 202 | the autosave before it |
| `02.07` | Main Mission 02: the first evening to Main Mission 03 | the autosave before it |
| `03.01` | Down to the lobby | the autosave before it |
| `03.02` | Out of Hotel Z | the autosave before it |
| `03.02b` | Battle Taunie | the autosave before it |
| `03.03` | To the rock pile scene | the screen |
| `03.03b` | Up the ladder to the rooftop scene | the autosave before it |
| `03.03c` | Off the roof to Station Front | the autosave before it |
| `03.04` | Pokémon Center, the Pokédex | the screen |
| `03.06` | To the Wild Zones card | the screen |
| `03.07` | Into Wild Zone 1: first catches | the screen |
| `03.08` | Wild Zone 1: fourth species | the screen |
| `03.08a` | Wild Zone 1: fifth species | the screen |
| `03.08b` | Out of Wild Zone 1's far gate | the screen |
| `03.09` | From Wild Zone 1's gate into the Research Lab | the screen |
| `03.10` | Up the Research Lab's elevator to the Director's Office | the autosave before it |
| `03.11` | Mable's research, the Rock Smash TM | the autosave before it |

"The autosave before it" only counts within a run, for a save the program saw the game make. When you choose such a checkpoint as the start yourself, nothing is checked: choose the one where your save really is.

## Adding the next part of the story yourself

*Follow the Story* above plays on without files. Where it gets stuck, a part of your own can take over: nobody has published one after Main Mission 3 yet. How long to walk and what shows on the screen can only be found out on a console, so the program also plays **files of your own**, without a new build:

1. Make a folder `LegendsZA-Story` next to the program's folder `UserSettings` (for a second installation: next to the `UserSettings` in its own folder in `Installations`), and put a file such as `04.01.json` in it.
2. Go back to the list of programs and open *Auto Story* again: the checkpoint is in the lists, after the ones before it. The order is the order of the ids.
3. Choose it as start and end, with the game saved where the part begins, and press Start.
4. Change the file and press Start again. You only have to open the page again when a file is added or removed, or its id changes.

A file with the id of a built-in checkpoint takes its place. That is how to try another walk for a place where the program gets stuck on your console: copy the built-in file from [StoryData](../SerialPrograms/Source/VideoGames/PokemonLZA/Programs/AutoStory/StoryData) and change it.

A file with a mistake is not played: Start says which file, which step and what is wrong with it.

**Let an AI do it.** With *MCP server for AI agents* on in the settings, an AI agent on the same computer, such as Claude Code or Codex, sees the picture of the console and can press its buttons while no program runs. It can walk a part once, write the file, and read the log and mend the file after a try. You open the page again, choose the checkpoint and press Start for each try: that it cannot do. Give it this page.

### The file

```json
{
  "format": "pokesim-authored-checkpoint/1",
  "game": "plza",
  "checkpoint": {
    "id": "05.01",
    "title": "What this part does",
    "events": [
      {
        "id": "to_the_center",
        "why": "a known place to start the walk from",
        "action": "fast_travel",
        "args": {"to": "vert-pokemon-center"}
      },
      {
        "id": "to_the_door",
        "why": "along the street, then left until the A prompt of the door",
        "action": "walk",
        "args": {"legs": [[0, 3000], [-90, 2500]], "end": "prompt"}
      },
      {
        "id": "inside",
        "why": "A on the prompt, and through the scene until the player can walk",
        "action": "scene",
        "args": {"press_a_first": true}
      }
    ]
  },
  "execution": {}
}
```

(This is an example of the form, not a real part of the story.) Each event has an `id` of its own, an `action`, its `args` and, for the reader, a `why`.

### The actions

| Action | What it does | Args |
|---|---|---|
| `walk` | Waits until the player can walk, then does the legs one after the other. A leg is `[turn, ms]`: turn that many degrees to the right (`-90` is left, `180` is back) from where the player looks, then go straight on for so many milliseconds *at walking speed*. The program runs (B held), 1.65 times as fast: a stretch that takes 2 seconds of running is `[0, 3300]`. Except the last leg of a walk with an `end`: that one runs on for its milliseconds in real time, or until the end shows, so it is a time limit. | `legs` (needed). `end`: go on until this shows: `"prompt"` (an A prompt), `"talk"` (press A at the first prompt), `"talk_after_legs"` (press A at the prompt after the last leg; let that one be `[turn, 0]`, so that the player does not run past), `"dialog"`, `"fade_black"`, `"fade_white"` or `"scene"`. `end_after_ms`: pass what shows in the first ms of the last leg. `heading`: face this way first, in degrees on the minimap (0 is up); only where there is a minimap, so not indoors. `wait_ms`: wait first. `held`: tilt the stick without turning the camera. |
| `scene` | Presses through talk and scenes until the player can walk again. | `button`: `"A"` (default) or `"B"` (when A would start something new). `press_a_first`: A on the prompt the player stands at. `stop_at_choice`: stop when a choice shows. `battle_start`: stop when the battle starts. `start_window_ms`: fail when no scene starts in this time. `end_on_black_fade`. |
| `choose_0`, `choose_1` | Takes the first or the second line of a choice. | |
| `story_battle` | Fights the battle that just started (after a `scene` with `battle_start`), with the options of *Battle AI*. | `allow_loss`: the story goes on after a lost battle too. |
| `plus_skip` | Holds + to skip a film, from the black fade it starts with. | |
| `fast_travel` | Opens the map and travels to a place. The place must be unlocked, and the game only opens fast travel during Main Mission 4. | `to`: the name of the place, for example `"hotel-z"`, `"vert-pokemon-center"`, `"wild-zone-3"` ([the list](../SerialPrograms/Source/VideoGames/PokemonLZA/Resources/PokemonLZA_Locations.cpp)). |
| `press` | Presses a button, whatever is on the screen. For a menu that no other action knows. | `button` (needed): `A`, `B`, `X`, `Y`, `L`, `R`, `ZL`, `ZR`, `PLUS`, `MINUS`, `LSTICK`, `RSTICK`, `UP`, `DOWN`, `LEFT`, `RIGHT`. `times`: 1 to 100. `hold_ms` (160), `release_ms` (500). |

The other actions in the built-in files (`catch_tutorial`, `run_out_of_zone_1` and so on) are made for one place in the story.

### What makes a part hold up

- **End every walk on something you can see**: a prompt, a talk, a fade. A walk that only counts milliseconds is a little off every time, and the next walk adds to it.
- **Walk against walls and into corners** where you can: the player then always ends in the same place.
- **Start from a fast travel** when a part begins somewhere in the city.
- **Let a part end where the game saves.** The log has a line `autosave badge at 12.3s in <step>` when it sees the game save. Then set `"execution": {"save": "autosave", "autosave_step": "<that step>"}`; it must be the last step.
- A start can be checked with `"start_signature"` in `execution`: `"party"` (how many Pokémon are in the party bar), `"talk_prompt"` (whether the player stands at an A prompt).
- Try it at least five times in a row before you trust it. A part that ends where the game saves can only be tried again from an earlier save: after it, the save is past it. The game's autosave cannot be switched off, so leave the last step, the one that saves, out of the file until the steps before it hold up.

**It works? Share it**: open an [issue](https://github.com/MajorLOL/AIPlaysAll/issues) with the file and the log, and it can go into the program for everyone.
