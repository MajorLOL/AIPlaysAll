# Repairs: a new screen of a game without a new build

A phone game changes its screens every few weeks: a new pop-up, a button with another name, a menu that moved. The program then stands in front of something that it does not know. For most of these changes a new build is not needed: AIPlaysAll fetches a small file with **repairs** by itself while it plays, and goes on with it at once.

This works for **Pokémon GO** (Auto play and the other programs on its tile that play on the phone). It is experimental: tried in every build on drawn screens and a pretend phone, not on a real phone yet.

## For who plays

There is nothing to do. The log says which repairs there are and when one is used:

```
recognition: repairs for Pokémon GO: number 7 of 2027-01-12 (3 repairs)
recognition: newer repairs for Pokémon GO are used from now on: number 8 of 2027-01-14 (4 repairs)
recognition: the repair "forever-friends" - tapping CONTINUE at (0.500, 0.871) (The new friendship level has no X)
```

The program looks at the start of a run, every half hour, and when it got stuck and starts the game again. Without internet it plays with the newest repairs that it has: those of the last time, or those in the build itself.

To switch it off: **Settings**, **About AIPlaysAll**, *Fetch repairs for new screens of Pokémon GO from github.com while it plays*. Nothing about you or your account goes along with the question; github.com sees your internet address, as with the check for updates.

**What a repair cannot do.** It is a list of things to look for and simple answers, not a program. It never taps on a button that says that it buys, pays, takes coins, signs out, deletes, transfers, powers up, evolves, purifies, trades or throws away: the program reads the button before every tap of a repair and leaves it alone then, also with a letter that is read wrong. Of a button without words the name under it counts; when nothing is read at all it is taken for one that says OK, so it is left alone on a screen that asks for one of those things or that sells something. When the text of the screen cannot be read, a repair taps nothing. While the bag is cleaned up, the names of the items are those of the game: a repair cannot change what is thrown away.

This is about the taps of a repair itself. After a repair of a word, a screen or a number the bot makes its own usual taps, by its own rules.

The file is checked like an update of the program: against the SHA-256 that GitHub gives for it and, once the builds are signed, against its signature ([Signing the updates](DEVELOPING.md#signing-the-updates)).

## Making a repair

The repairs of Pokémon GO are in [`pokemon-go.json`](../SerialPrograms/Source/AIPlaysAll/Resources/recognition/pokemon-go.json):

```json
{
  "format": 1,
  "game": "pokemon-go",
  "number": 8,
  "date": "2027-01-14",
  "repairs": [
    {
      "id": "forever-friends",
      "kind": "card",
      "why": "The new friendship level has no X",
      "until": "0.3.40",
      "if": {"words": ["FOREVER FRIENDS", "BONUSES UNLOCKED"]},
      "do": [{"tap_word": "CONTINUE"}, {"back": true}]
    }
  ]
}
```

1. **Get a picture of the screen.** The program saves one of each step in `PokemonGo/pictures/`, and `g_stuck.png` when it starts the game again. Do not put pictures of the game in the repository.
2. **Write the repair** into a file `own.json`, with the lines around it as above (any number), in the folder `PokemonGo/recognition/` of AIPlaysAll's user folder.
3. **Hold it to the picture:** `AIPlaysAll.exe --recognition-try own.json picture.png`. It says what is wrong with the file, every word it reads with its place, the buttons it finds, and for each repair what it would do, why it may not do that, or why it does not fit (with the colour that is there). On Windows the answer is in `own.json.txt`. Try pictures of other screens as well: the repair must not fit there.
4. **Try it on the phone.** A program that runs takes a change of `own.json` within seconds, before the published repairs. Delete the file when you are done.
5. **Publish it** (below), and put the same thing in the code for a later build. That build goes in `until`: from then on the repair is not used any more.

### The kinds

Places are parts of the screen, from 0 to 1: `[0.5, 0.9]` is the middle, near the bottom; an area is `[left, top, right, bottom]`. Every repair has an `id` (small letters, digits, `-`), a `why` in plain English for the log, and if you like an `until` (the first build that does not need it, `0.3.40` or `0.3.40.2`).

| `kind` | For | What it says |
|---|---|---|
| `card` | something that is in the way | `if`: how to know it. `do`: what to try, one after the other, until one can be done: `{"tap_word": "CONTINUE"}` (the lowest place that says it), `{"tap_button": "green"}` (or `orange`, or `x`: the round X at the bottom), `{"tap": [0.5, 0.9]}`, `{"back": true}`, `{"wait": true}`. `on`: on which screens (see below) |
| `words` | another name for the same thing | `read`: what the game says now, on one line. `means`: what the program looks for. `with`: only when this is read as well (see below) |
| `screen` | a screen that is taken for another one | `if` (only colours, at two places or more) and `is`: the screen that it is |
| `place` | a button that moved | `if`, `from`: the area where the program taps, `to`: where it has to tap: on the words of the button, or on an icon with its name under it |
| `number` | looks that are too strict or not strict enough | `name` and `value`: `sight.pokemon`, `sight.weak`, `sight.tile`, `sight.vote` (0.05 to 0.95), `class.sure` (0.2 to 0.95) |

`if` has one or more of: `words` (all of them are read), `not_words` (none of them is), `area` (where the words are looked for) and `pixels` (colours at places: `{"at": [0.5, 0.2], "color": [255, 200, 40], "off": 30}`; red, green and blue may each be `off` that much, 30 when it is not there, 50 at most). At least six letters of words, or colours at two places (0.02 apart or more), so that it does not fit just anywhere. In a word of six letters or more, one may be read wrong.

`words`: the bot often reads only a part of the screen, or one button. `with` counts what is read in the same go, so leave it out for the name of a button. What the program goes by to keep off something (TRANSFER, BUY, EXCHANGE, EXIT and so on, and a part of that such as POWER) cannot get another name.

`on` names the screens on which a card is looked for: `areneScreen`, `eggScreen`, `encounterScreen`, `mapScreen`, `menusScreen`, `pokestopScreen`, `rewardScreen`, `rocketScreen`, `summaryScreen`, `unknown` (what the program does not know), `start` (while the game starts) and `menus` (a card, or a screen that the program does not know, on its way to a battle or back to the map or the friend list). The other walks through the menus go back to the map after a while, and there the first list counts: when you are not sure, leave `on` out. Without `on`: everywhere but on the map, in a catch and at a PokéStop. For those three it needs two colours, since the text is not read at every look there.

A card that comes back eight times in two minutes is left alone for ten minutes, so that the program can try its own ways.

### Examples

What broke in 2026, written as a repair (the program knows these by itself by now):

```json
{"id": "weekly-challenge-done", "kind": "card", "why": "A finished Weekly Challenge opens with its rewards",
 "if": {"words": ["WEEKLY CHALLENGE", "CLAIM REWARDS"]}, "do": [{"tap_word": "CLAIM REWARDS"}]}

{"id": "great-friends", "kind": "card", "why": "A new friendship level comes over the friend list",
 "if": {"words": ["GREAT FRIENDS"], "not_words": ["SEND GIFT"]}, "do": [{"tap_word": "CONTINUE"}, {"tap_button": "x"}]}

{"id": "storage-full", "kind": "card", "why": "The storage is full: the question before a battle",
 "if": {"words": ["POKEMON STORAGE IS FULL"]}, "do": [{"tap_button": "x"}, {"back": true}]}

```

And one for a button with another name (made up):

```json
{"id": "team-up", "kind": "words", "why": "The button BATTLE PARTY has another name",
 "read": "TEAM UP", "means": "BATTLE PARTY"}
```

### What needs a new build

- What the program sees on the map and in a catch (the Pokémon, the PokéStops, the ring): that is a model, not a list.
- The battles: their readers and the timing.
- A new step, such as a menu that needs three taps in a row, or a new thing to do in the game.
- A tap on something that is kept off (above), also when the game asks for it.

## Publishing

1. In a pull request, put the repair in `pokemon-go.json`, **raise `number` by one** and set `date` to today. Say in the pull request on which screens you tried it.
2. The workflow [AIPlaysAll - Repairs for the screens of games](../.github/workflows/aiplaysall-recognition.yml) checks the file in seconds ([`check_recognition.py`](../.github/scripts/check_recognition.py), also for on your own computer). The builds do not run for it.
3. When it is merged, the workflow signs the file and puts it on the release [`recognition-1`](https://github.com/MajorLOL/AIPlaysAll/releases/tag/recognition-1) as `pokemon-go-<number>.json`. Programs that play have it within half an hour, without starting again. The next build has it in it.

**A repair that is wrong:** take it out (or fix it) and publish that with a higher number again. A program never goes back to a lower number.

**After the signing key was made** the workflow gives the newest file its signature by itself when the key goes into `AIPlaysAll_UpdateKey.h`; it can also be started by hand (Actions, *Run workflow*).

## In the code

| File | What |
|---|---|
| `AIPlaysAll_Recognition.*` | The file and what a repair does; knows nothing of a game |
| `AIPlaysAll_RecognitionFetch.*` | Fetching, checking and keeping it (`Keeper`) |
| `AIPlaysAll_PokemonGoRepairs.*` | What there is to repair in Pokémon GO: its screens, buttons and numbers, and what is never tapped (`AIPlaysAll_PhoneRules`) |
| `AIPlaysAll_PokemonGoPhone.cpp` | Where the bot uses it: a picture that is read, a tap, a screen that is named. Cards are looked for in `Step::step()`, `Start::restart_game()`, `Cards::close_card()`, `Gifts::back_to_list()` and `Bag::bag_to_map()` |
| `AIPlaysAll_PokemonGoRepairsCheck.cpp` | The checks (`--mobile-test`). `Mobile/tests/fixtures/recognition_cases.json` holds the program and `check_recognition.py` to the same rules |

Another phone game gets repairs with a `Recognition::Game` of its own, a file `<game>.json` in `Resources/recognition` (and in `aiplaysall.qrc`) and its rules in `check_recognition.py`.
