# Arknights: battles by a script

**Battle Script** in the Arknights tile plays a battle the way you write it down: who goes where and when, the skills, the retreats, and the devices that a stage gives you (roadblocks, supplies and the like). It is for stages without Auto Deploy, for a stage that you clear for the first time, and for modes with rules of their own.

It is experimental. It was tried with a made-up game, and the places of the tiles and buttons were compared with four pictures of real battles (Chinese version). Nobody has played a battle with it yet: begin with a stage that costs little, on a spare account, and stay with it.

## The first script

1. Choose the squad for the stage in the game.
2. Open the map with the stage on it, or the stage's own page.
3. Write the script, set **How many times**, and press **Start**.

```
stage 1-7
speed 2
deploy Myrtle 4,3 right
at 6 kills: deploy Kroos 6,3 down
always skill Myrtle
at 20 kills: retreat Myrtle
```

The program finds the stage on the map, turns Auto Deploy off if it is on, starts the battle, carries out the lines one after the other, and waits for the end. An order that does not work out is said in the log with the number of its line and the reason (*there is not enough DP*, *tile 4,3 does not turn green for it*), and the next line follows. Mistakes in the script are shown before anything starts.

It stops when the Sanity is used up. It never takes Originite Prime or a potion to go on.

## The tiles

A tile is `column,row`, counted from 1 at the top left of the map. For 483 stages, up to 2022, the program has the map. For every other stage it works out where the tiles are, from the tiles that turn green when it chooses a card. Its numbers can then begin a tile or more before the map does, so look at them first:

1. Start the battle by hand and wait until there is enough DP for a card.
2. Set **What to do** to **Show the tiles of the battle that is open**, and press **Start**.
3. The log says where the picture with the numbers is (the folder `Arknights` of the program's files), and the line for your script, such as `map 11x7 camera 2`.

Put that line under `stage`: the numbers then stay the same, and the program does not have to work them out again.

## The orders

| Order | What it does |
|---|---|
| `stage 1-7` | The orders below it are for this stage. A script can have more stages, one after the other. |
| `map 11x7 camera 2` | The map: columns x rows, and which of the seven views the game uses. Only for a stage whose map the program does not have. |
| `deploy Myrtle 4,3 right` | Deploys an operator or a device, facing `up`, `down`, `left` or `right`. It waits up to a minute and a half for enough DP and a free place in the Unit Limit; when that takes longer, put `at 30 DP:` in front of it. |
| `skill Myrtle` | Uses the skill, as soon as it is ready. A skill that is at work is left alone. |
| `always skill Myrtle` | From now on uses it each time it is ready, while the program waits for something else. |
| `retreat Myrtle` | Takes the operator off the field. |
| `speed 2` | The speed of the battle, 1 or 2. |
| `at 6 kills` | Waits until so many enemies are down (the number at the top of the screen), for at most 15 minutes. |
| `at 20 DP` or `at cost 20` | Waits until there is so much DP. |
| `after 5 seconds` or `wait 5` | Waits. |
| `wait for the end` | Waits until the battle is over. At the end of a script the program does so by itself. |
| `wait for "Wave 2" 90 seconds` | Waits until the screen says these words, for at most so long (60 seconds without a number). |
| `touch "Start"` | Touches these words, and waits for them for 20 seconds or as long as you say. |
| `touch 50%,80%` | Touches a place: from the left, from the top. |
| `swipe 80%,50% 20%,50%` | Drags from one place to another. |

- What it waits for can stand in front of an order: `at 6 kills: deploy Kroos 6,3 down`.
- What stands after `#` is a note for yourself.
- `stage` comes first: with one in the script, nothing can stand above it but notes.
- **Names** are those of the English version, and small mistakes are no problem. A name that is not an operator's stands in quotes, as the game writes it: `deploy "Roadblock" 5,4`. With more of the same device on the field, use the tile.
- `skill`, `always skill` and `retreat` also take the tile: `skill 4,3`.

## Integrated Strategies, Reclamation Algorithm and minigames

A script without a line `stage` is for the screen as it is. It can play a battle that is under way, and with `touch` and `wait for` it can go through a mode that is the same each time. **How many times** then says how often the whole script is played:

```
# From the page where this mode starts, and back to it.
touch "Start"
wait for "Unit Limit" 60 seconds
deploy Myrtle 4,3 right
wait for the end
touch "Continue" 30 seconds
```

The words are only an example: write down what your screen says. The program cannot make choices in such a script. For a mode that is different every time (the paths and relics of Integrated Strategies, the days of Reclamation Algorithm) use **AI Plays** in the same tile: there an AI looks at the screen and decides, and plays the battles with these same orders.

`touch` and `swipe` refuse to touch what costs Originite Prime or money, and buttons that delete or sign out. They go by what the screen says, so look at your script yourself too.

## When it goes wrong

- *Its card is not there*: the operator is not in the squad, or the name on the screen was not read. The log names the cards.
- *Tile ... does not turn green for it*: somebody stands there, it is a tile for another kind of operator, or the number is wrong: use **Show the tiles**.
- *It was dragged there, but the game does not show it on the field*: mostly the wrong kind of tile at the left of the map. When a card is chosen, the picture of the operator lies over those tiles, so the program cannot see whether they are green and simply tries.
- *It does not see where the tiles are*: no card with enough DP was found that can stand on many tiles. Begin with an operator who can stand on many tiles, or write the line `map`.
- Send the text of **Copy for AI** and the pictures of `ErrorDumps`, with the script and the name of your phone: [the test list](HARDWARE-TESTS.md#5-phone-on-this-computers-usb), 5.43.

The maps come from [Arknights-Tile-Pos](https://github.com/yuanyan3060/Arknights-Tile-Pos): see [CREDITS.md](../CREDITS.md).
