# Legends: Z-A Story Generator

Writes what the program knows beforehand about the story of Pokémon Legends: Z-A and of its expansion
Mega Dimension: the map of Lumiose City, and per main mission where to go, the ways that the minimap does not show (over the
roofs, up ladders, by lift, in a glide), and what the menus there want. It is to Legends: Z-A what
[FRLGStoryGen](../FRLGStoryGen/README.md) is to FireRed and LeafGreen.

What it cannot be: a list of every press, as for FireRed. In Legends: Z-A people walk around, battles
are played in real time and nobody has the whole game as data to calculate with. So the plan says
*where* and *what*, and the program (`Programs/Pilot`) finds out by the picture how it goes.

A command line tool of its own, plain C++20 without Qt, for Windows, Linux and macOS:

    cmake -S SerialPrograms/Tools/LZAStoryGen -B build-lzagen -DCMAKE_BUILD_TYPE=Release
    cmake --build build-lzagen --config Release

| Command | Reads | Writes |
|---|---|---|
| `lza_storygen city --map <plza> --passages Story/passages.json --out <lumiose-city.json>` | [tuchandra/plza](https://github.com/tuchandra/plza) (MIT), commit `43ce6c1138a77629bf4159991db6896fcb938772`: the picture of the map, and its lists of ladders, Holovators and Wild Zones | `Source/VideoGames/PokemonLZA/Programs/Pilot/CityData/lumiose-city.json` |
| `lza_storygen story --city <lumiose-city.json> --story Story --out <main-story.json> --guide docs/LZA-AUTOSTORY.md` | The city, and the story in `Story/*.json` | `Source/VideoGames/PokemonLZA/Programs/Pilot/StoryPlan/main-story.json`, and the chapters in the guide |
| The same with `--prefix mega`, `--out <mega-dimension.json>` and `--guide docs/LZA-MEGA-DIMENSION.md` | The city, and the story of Mega Dimension in `Story/mega-*.json` | `StoryPlan/mega-dimension.json`, and the missions in its guide |
| `lza_storygen check --city … --story …` | The same | Nothing: lists what is wrong with the story |

`.github/workflows/lza-storygen.yml` writes all of it again and compares: a change to the story that
was not written out fails there.

## Places

In metres from a corner north west of the city, `[east, south]`, as the program logs them. The game
itself counts x to the west and z to the north and has the city below 0, so a place of the game's data
is `[-x, -z]`.

## The story: `Story/main-*.json` and `Story/mega-*.json`

Written by hand. What the game wants at each place was looked up in guides and in what others found
out about the game; nothing of the game itself is in this repository. Texts are ours, in plain English.

```json
{
 "missions": [
  {
   "mission": 16,
   "title": "A Rogue Mega Beedrill",
   "level": 43,
   "before": ["What the player has to see to before this mission."],
   "parts": [
    {
     "name": "to the rival, by the ladder behind the hotel",
     "at": [644.5, 841.3],
     "ways": [
      [["climb", 659.1, 851.7, "north"], ["roof", 651.5, 847.3], ["drop", 647.0, 843.5], ["roof", 644.5, 841.3]]
     ],
     "guide": "Your rival shows the Roto-Glide here.",
     "sure": "medium"
    }
   ]
  }
 ]
}
```

A **mission** has its number, its title, its parts in order, and:

- `name`: what the game calls it. Left out: "Main Mission" and its number. In Mega Dimension the first
  one is "Side Mission 120", and number 2 is "Hyperspace Mission 1".
- `level`: the highest level among the opponents. After some losses the program trains in a Wild Zone
  that fits it.
- `before`: what the program does not do by itself, such as giving a Mega Stone.

A **part** is one place where the story goes on: somebody to talk to, a door, a battle that begins.

- `name`: short, the way the log says it: "to the rival, by the ladder behind the hotel".
- `at`: where the player stands then. For a part inside a building: in front of the door that leads to
  it. Left out only with `"kind": "points"`.
- `kind`:
  - `"talk"`, and when left out: go there. A talk, a film or a battle follows, and the game goes on.
  - `"points"`: win battles in the Z-A Royale at night until the minimap shows the mission again.
  - `"catch"`: the Pokémon there is to be beaten and then caught.
  - `"beat"`: the wild Pokémon there is to be beaten.
  - `"donuts"`: Ansha makes the `donuts` in Hotel Z.
  - `"survey"`: go into distortions, with `donuts`, until the survey has its `points`. It has no `at`.
  - `"arena"`: a portal is there that takes one of the `donuts`, and the Rogue Mega Pokémon behind it is to
    be beaten and caught.
- `donuts`: `count`, `berries` (the most that the story allows in one by then), `stars` (at least), and
  `special` for the recipe of one that the story asks for: `"bad-dreams"`, `"omega"`, `"alpha"` or `"delta"`.
- `points`: of a survey.
- `marker`: `false` when the game's marker does not lead there. The program then goes there by itself,
  after the part before it and before it looks at the marker again. Left out: the marker leads there. If
  no marker shows at all, the program goes to the next part anyway.
- `side`: `true` for a part of a side mission that the main mission needs.
- `wild`: `true` for a `"catch"` of a Pokémon that walks around there. It gets a ball first, because an
  attack may beat it. Left out: one of the story, which is beaten until nothing locks on to it, and then
  gets its ball. With the game's marker, `at` is the door of the building that it is in.
- `after`: main missions that have to be done before this part, in any order, such as `[11, 12, 13]`:
  the mission waits halfway for them.
- `ways`: only where running through the streets does not lead there. The first one is tried first.
- `rows`: which row to take in each menu there, in the order that they come: `[3, 1, 2]`. 1 is the
  first. `[4, 3]` is the third row of the menu that has four; the menus before it get the first row.
  Left out: always the first row, and another one when the same menu comes back.
- `by_hand`: what the player has to do when the program does not get past this part.
- `guide`: what the player should know, for the guide.
- `sure`: `"high"`, `"medium"` or `"low"`: how sure the place and the ways are.

A **way** starts anywhere on the streets, and is made of steps. After the last one the player stands at
`at`, or some steps from it:

| Step | |
|---|---|
| `["walk", e, s]` | Through the streets; the program finds the way itself. Only needed to make it take another way than the shortest. |
| `["line", e, s]` | Straight on, over ground that the map draws as a building: an arch, stairs, a covered lane. |
| `["roof", e, s]` | Straight on, on a roof. |
| `["climb", e, s, "north"]` | A ladder: its place on the map, and which way the player looks while climbing (`north`, `north-east`, … or degrees). Left out when only one side of it is open. |
| `["ladder", e, s, "north"]` | The same, for a ladder that the map does not have. |
| `["lift", e, s]` | A Holovator. |
| `["drop", e, s]` | Run off the edge; (e, s) is where the player lands. |
| `["glide", e, s]` | Run off the edge and glide to (e, s). From Main Mission 16 on. |
| `["hit", e, s]` | Something there is in the way that a move breaks: ice, a crystal, a rock. |
| `["press", e, s]` | Press A there, also when the screen shows no A. |

`Story/passages.json` has the places that the map draws as a building or a wall and that the player walks
through all the time, such as the arch of Hotel Z. They are open on every way.

The generator checks that every place is in the city, that a way through the streets exists to the
first step and between two steps in the streets, that a ladder or a Holovator is where a step says so,
that steps on a roof are on one, and that a way ends at its part.
