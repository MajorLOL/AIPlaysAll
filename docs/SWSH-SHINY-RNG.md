# Sword and Shield: calculate a shiny

Two programs on the tile of Pokémon Sword and Shield calculate when a Pokémon is shiny, and walk to it at that moment. They work on a Switch without changes: everything is read from the picture. A third, *Den Seed Finder*, calculates the shiny raids of a den from what you type in (see [Dens](#dens-den-seed-finder)).

**Experimental.** The calculation was compared with an existing calculator, and both programs played a made-up game from start to end. Nobody has run them on a console yet ([hardware test 2.34b](HARDWARE-TESTS.md#2-switch-programs); the filters and the search without a shiny: 2.169).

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
| Advance to the next shiny: about 5,500 to 7,000 advances on average, 4,200 with the Shiny Charm | 15 to 20 or 12 minutes on average |
| Close the menu, walk to the Pokémon and look if it sparkles | 1 minute |

An attempt can miss, for example when somebody walks past at the wrong moment. The program then starts the next one. It stops with an explanation when a setting must be wrong: after eight misses in a row for each shiny value that you typed (16 with two), or when the same part goes wrong three times in a row.

Why not 4,096 advances (1 in 4,096 is the chance of a shiny)? Often a few advances in a row give the same Pokémon, because the game throws numbers away that it cannot use: without people around, a new Pokémon comes every 1.6 advances, with three or more every 2 advances. So a new shiny comes every 4,096 × 1.6 to 2 advances, and with the Shiny Charm (three rolls) every 1,365 × 3.1 to 3.2. These numbers come from the program's own calculation over millions of advances (the unit test *filters and how far a target is*).

## Filters

The program stops at the first Pokémon that matches everything below. All are off by default.

- *Nature*: about 25 times as many advances.
- *IVs*, per stat, in the words of the judge (*Best* is 31, *No Good* is 0). Each IV of 31 takes about 32 times as many advances, and a Pokémon with guaranteed IVs (3 for some, like Ditto and Rotom in the Workout Sea) is much faster.
- *Mark*: any mark, the Rare or the Uncommon Mark, a weather mark (only when the weather is not clear), a time mark, or a personality mark; *Personality Mark* then chooses one of the 28, which takes 28 times as long as any of them.
- *Shiny Needed*: on by default. Turn it off to look for a Pokémon that does not have to be shiny, like a Ditto with six IVs of 31. Then the shiny value is not needed (without it the calculation can be wrong when you have the Shiny Charm, about once in 1,000).

When the program starts, it calculates for the spawn, your charms and the people around you how many advances away such a Pokémon is on average, how many attempts *Max Advances* lets through, how long it takes in all, and which *Max Advances* is the fastest. Restarting the game costs about 5 minutes, so with a rare target it is faster to restart often than to advance far. It refuses IVs, marks or a search without a shiny that take more than a week on average even with the best *Max Advances*.

**Without a shiny the program cannot see on the screen whether it worked.** The IVs, nature and mark only show after the catch. It trusts the calculation: it walks into the Pokémon, stops when the battle starts, and writes in the log what it calculated, and what one or two advances more or fewer would have given. Catch the Pokémon and check it with the judge. If it is not right, close the game without saving and start the program again.

### A Ditto with six IVs of 31

The only Ditto that always stands in the same place is the one in the Workout Sea (Isle of Armor, level 50, every weather). It has 3 guaranteed IVs of 31, so six IVs of 31 come in 1 of 32,768 of its Pokémon. That is 52,000 to 65,000 advances away on average, but with *Max Advances* at about 15,000 the program needs about 40 to 45 minutes on average, most of it restarting the game. This is calculated, not measured on a console.

- A Pokémon **without** guaranteed IVs can never have six IVs of 31 this way: the game makes its IVs from a number of 32 bits, and none of the 4,294,967,296 gives six 31s (five 31s: 768 of them; counted with the program's own generator). The program refuses that.
- Five chosen IVs of 31 and any Attack: 1 in about 1,986 of the Workout Sea Ditto, about 10 minutes of advancing. Any five of six cannot be typed as one filter.
- A **shiny** Ditto with six IVs of 31 takes more than a week on average: out of reach.
- Raids: a 5-star raid has 4 guaranteed IVs ([Bulbapedia](https://bulbapedia.bulbagarden.net/wiki/Max_Raid_Battle)), so 1 in 1,024 raids has six IVs of 31 and 1 in 16 has at least five. *Den Seed Finder* with *Shiny* on *Not needed* lists such days of a den that has Ditto. Save 3 days before such a day; *Den Roller* with 3 skips then resets until a 5-star Ditto is in the den. The species of that third day is random, the IVs follow from the seed and the number of stars ([Billo's raid guide](https://billo-guides.github.io/retail/swsh/raid)).

## What it cannot do yet

- Pokémon that walk around, hide in the grass or are fished up. For those the program would need the tables of which Pokémon appear where and how often, and how the game places them; the only descriptions we know of come from tools under the GPL, whose code and data we do not take over.
- Rain and thunderstorms: the game then uses random numbers all the time.
- Eggs, gifts and trades. Dens: see below.
- Pokémon that can never be shiny in the wild: the three birds of the Crown Tundra, Keldeo, Glastrier, Spectrier, Calyrex, and the Corvisquire on Route 3.

## Dens: Den Seed Finder

Every den has a number of 64 bits, its seed, that decides its raid; each day that the date moves forward, a fixed number is added to it. *Den Seed Finder* (in the Den Hunting list) finds that seed from what you type in about the raids of two or three days in a row, and lists the days on which the den has a shiny raid. It needs no controller and works for a Switch without changes.

1. Save in front of a den that has a raid. Catch the raid Pokémon, raise it to level 100 with Exp. Candies (at the level of the raid several IVs give the same stats), and write down its exact IVs (from its stats, with an IV calculator: the judge alone is not enough), its nature, and its ability and gender if you know them. Close the game without saving: the den keeps its raid, and you keep your candies.
2. Move the date one day forward, save in front of the den, and do the same. Three days are safer than two: two days are only enough when every IV and nature is exact and you know how the ability and the gender are drawn.
3. Type the days in the table, with the number of guaranteed IVs of each raid (1 for one and two stars, 2 for three stars, 3 for four, 4 for five), and start it.

With a raid of 1 guaranteed IV it checks about 2^34 seeds: a whole search of that size took 14 minutes of one core here (35 million seeds a second), so a few minutes on a computer with 4 to 8 cores. With 2 guaranteed IVs it takes about 13 times as long; raids with more are only used to check. It refuses raids that say too little, or that would take days. For a Toxtricity leave the nature on *Any*: its nature goes with its form, so the game may choose it in another way. It ends with the seed of the last day in the table and the days after it with a shiny raid (star or square, IVs and nature filters). *Shiny* on *Not needed* lists raids with chosen IVs that do not have to be shiny, like a Ditto with six IVs of 31.

To get to such a day, [Smogon's raid guide](https://www.smogon.com/ingame/rng/raid_rng) lets a Day Skipper do all but the last 3 days (10 fewer to be safe), and the last ones one at a time. Which Pokémon and how many stars the den has on the day is random: saved 3 days before, *Den Roller* with 3 skips resets until the one you want is in the den ([Billo's raid guide](https://billo-guides.github.io/retail/swsh/raid)).

**Experimental** ([hardware test 2.170](HARDWARE-TESTS.md#2-switch-programs)). The calculation was checked against dens that the program's own forward calculation made, not yet against a real den: 6,000 short searches with 1 or 2 guaranteed IVs found more than 99 of 100 seeds (a few rare ways in which the game can make a raid are left out to save time) and never a wrong one, and four whole searches found the seed from nothing but the typed raids: three on one busy core in 4 to 14 minutes, one in the program itself on 4 busy cores in one minute. Not sure: how the game draws the ability (with two or three possible) and the gender for each species. When you are not sure, choose *Not sure*: the program then tries all ways. How the calculation works is written in `PokemonSwSh_DenRNG.h`; it was derived for this program, not taken from another tool.

## How it works

The game takes all its random numbers from one list. An attack animation of Orbeetle takes one number and shows whether it is even or odd, so 128 animations tell the whole state of the list; just after the start of the game half of the state is known and about 82 are enough. From there every next number is known, and with it every Pokémon the game would make. Often a few moments in a row give the same shiny; the program aims at the middle one, so that one number more or less mostly does not matter.

The steps come from [Billo's guides](https://billo-guides.github.io/retail/swsh/overworld). In which order the game uses the numbers was looked up in [owoow](https://github.com/LegoFigure11/owoow); its code was not copied.
