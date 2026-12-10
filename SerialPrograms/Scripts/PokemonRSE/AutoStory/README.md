# Emerald AutoStory generator

Makes `SerialPrograms/Source/VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryData.h`,
the routes and steps that the program "AutoStory (Emerald)" plays.

It is the FireRed/LeafGreen generator (`../../PokemonFRLG/AutoStory/`: `engine.py` plans the
walks, `story.py` turns the story into steps) on the map data of
[pret/pokeemerald](https://github.com/pret/pokeemerald):

| File | What |
|---|---|
| `rse_data.py` | Reads pokeemerald: maps, 16-bit metatile attributes, the behaviors as an enum, the tile flags (grass, water). Emerald's doors are FRLG's door and cave-door behaviors. |
| `rse_engine.py` | Emerald's game data for the engine: wild encounters, the flags set at a new game, setmetatile scripts. Trainers of a double battle do not see a player with one Pokémon. |
| `story_spec_emerald.py` | The story, segment by segment: the truck to Roxanne (12 segments). |
| `generate.py` | Builds the three starters and writes the header (namespace `PokemonRSE::AutoStoryData`, the types of `PokemonFRLG_AutoStoryScript.h`), `story.json` and `STORY.md`. |

The C++ generator does the same, byte for byte, and much faster
(`SerialPrograms/Tools/FRLGStoryGen`, see its README):

```
build-storygen/frlg_storygen generate --game emerald --decomp /tmp/pokeemerald --out out
```

Both are checked against each other in CI on pret/pokeemerald revision `6794a61`.

Run (Python 3.10+):

```
git clone https://github.com/pret/pokeemerald /tmp/pokeemerald
python3 generate.py --decomp /tmp/pokeemerald --out out
cp out/PokemonRSE_AutoStoryData.h ../../../Source/VideoGames/PokemonRSE/Programs/AutoStory/
```

What Emerald adds on top of the FRLG steps:

- `{"starter_pick": True}`: a `PRESS` step with text `STARTER` (PROF. BIRCH's bag: the program
  moves the cursor to its starter and answers YES).
- A cutscene with `answer="no,yes"`: the questions are answered in that order, the last answer
  for the rest.
- `SAVE` steps carry `p1 = 1` once the party has a Pokémon (`FLAG_SYS_POKEMON_GET`), so the
  program knows the rows of the start menu.

Experimental: the story is checked by the generator (every walk has a route), not on a console.
