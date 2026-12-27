# Sword and Shield: calculate a shiny

Two programs on the tile of Pokémon Sword and Shield calculate when a Pokémon is shiny, and walk to it at that moment. They work on a Switch without changes: everything is read from the picture.

**Experimental.** The calculation was compared with an existing calculator, and both programs played a made-up game from start to end. Nobody has run them on a console yet ([hardware test 2.34b](HARDWARE-TESTS.md#2-switch-programs)).

## What you need

- An **Orbeetle that is not shiny**, as the first of your party. Its attack animation on the party screen shows the random numbers of the game.
- *Text Speed* on *Fast*.
- One shiny that you catch in the wild with this save. You need it once.
- The judge in the boxes, which you get when you beat Leon in the Battle Tower, after the story. Without it, you need the exact IVs of that shiny, for example from an IV calculator.
- The clock of the Switch must not be set through the internet (*System Settings*, *System*, *Date and Time*).

## Step 1: the shiny value of your save

Every save has a number that decides which Pokémon are shiny in it. The game never shows it. *Shiny Value Finder* finds it from one shiny:

1. Put Orbeetle first in your party. Choose a Pokémon that always stands in the same place, and save **exactly on its spot**, so that the battle starts by itself when the game starts. For that it has to be gone first: battle it and run away, stand where it stood, skip a day and save. The [page of Strong Spawn](https://pokemonautomation.github.io/Programs/PokemonSwSh/ShinyHuntAutonomous-StrongSpawn.html) has the exact steps.
2. Run *Shiny Hunt Autonomous - Strong Spawn* until it stops at a shiny. On average that takes two to three days, or one day with the Shiny Charm. It can be much shorter or longer.
3. Catch it. **Do not close the game.**
4. Look at its nature, gender and ability, and at the judge in the boxes. Fill them in at *Shiny Value Finder*.
5. Open the party menu, put the cursor on Orbeetle and start the program. It takes about 7 minutes.

Mostly it ends with one to three values, and with more for a species that has one gender or one ability. *Overworld Shiny RNG* tries them all in turn. To have fewer, type the exact IVs if you know them, or catch a second shiny and paste the first list at *Shiny Values From an Earlier Shiny*. If you typed something wrong, correct it and choose *The same shiny once more*: that takes a second.

If you know your Trainer ID and Secret ID from another tool, choose *Your Trainer ID and Secret ID* and skip all this.

## Step 2: a shiny

1. Choose a Pokémon that always stands in the same place. The weather must be anything but rain or a thunderstorm.
2. Walk away from it until it disappears, and back to just before the place where it appears. There must be nothing between you and it, and few people and Pokémon around you.
3. Open the party menu, put the cursor on Orbeetle, close the menu and **save there**, on the day that you start the program: every day has other weather. While it runs, it sets the time back every hour to stay on that day (*Time Rollback*).
4. Fill in the shiny value, the weather, your charms and which way to walk, and start *Overworld Shiny RNG*.

It then does this until it stands in front of a shiny:

| What | How long |
|---|---|
| Start the game again and read about 82 attack animations | 5 minutes |
| Close and open the menu two or more times, to count the people around you | 1 to 2 minutes |
| Advance to the next shiny: 4,096 advances on average, 1,365 with the Shiny Charm | 11 or 4 minutes on average |
| Close the menu, walk to the Pokémon and look if it sparkles | 1 minute |

An attempt can miss, for example when somebody walks past at the wrong moment. The program then starts the next one. It stops with an explanation when a setting must be wrong: after eight misses in a row for each shiny value that you typed (16 with two), or when the same part goes wrong three times in a row.

*Nature* and *Mark* make it wait for a shiny with that nature or mark. A nature takes about 25 times as many advances, so raise *Max Advances* with it.

## What it cannot do yet

- Pokémon that walk around, hide in the grass or are fished up.
- Rain and thunderstorms: the game then uses random numbers all the time.
- Dens, eggs, gifts and trades.
- Pokémon that can never be shiny in the wild: the three birds of the Crown Tundra, Keldeo, Glastrier, Spectrier, Calyrex, and the Corvisquire on Route 3.

## How it works

The game takes all its random numbers from one list. An attack animation of Orbeetle takes one number and shows whether it is even or odd, so 128 animations tell the whole state of the list; just after the start of the game half of the state is known and about 82 are enough. From there every next number is known, and with it every Pokémon the game would make. Often a few moments in a row give the same shiny; the program aims at the middle one, so that one number more or less mostly does not matter.

The steps come from [Billo's guides](https://billo-guides.github.io/retail/swsh/overworld). In which order the game uses the numbers was looked up in [owoow](https://github.com/LegoFigure11/owoow); its code was not copied.
