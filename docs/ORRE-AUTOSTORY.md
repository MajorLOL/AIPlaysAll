# Pokémon Colosseum and Pokémon XD Auto Story

*Experimental.* Plays the story of Pokémon Colosseum or Pokémon XD: Gale of Darkness, from a new game to the credits, in each game's own tile. It has only played a small made-up game so far: **nobody has run it on a console yet**. Stay with it, and expect it to ask for your help often the first time.

- What it does, part by part: [Colosseum](COLOSSEUM-AUTOSTORY.md) (12 chapters, 47 parts) and [XD](XD-AUTOSTORY.md) (14 chapters, 63 parts)
- [Before you start](#before-you-start)
- [When it asks for your help](#when-it-asks-for-your-help)
- [Who finds the way](#who-finds-the-way)
- [Your own disc](#your-own-disc)
- [Saving, stopping and losing](#saving-stopping-and-losing)
- [The options](#the-options)
- [What is not sure](#what-is-not-sure)

## Before you start

1. The game has to be the **English** one: the program reads its texts.
2. **Pokémon XD** runs in the GameCube app of a Switch 2, or on a GameCube with a BlueRetro adapter. **Pokémon Colosseum** needs the GameCube ([CONSOLES.md](CONSOLES.md)).
3. It **saves over the save** of the game. In a new game that happens at the end of the first part.
4. For a new game, wait at the title of the game and start with the first part. To go on with a save, load it yourself, stay where you saved with every menu closed, and choose the part and the step that come next.
5. Keep a keyboard or a controller at hand on the computer, to show it the way.

## When it asks for your help

The program knows what has to be done, but not always the way there. When it does not find it, the log and a message say what the next step is and where that is. Then:

1. **Walk there** with your keyboard (**Play yourself**, under the picture) or controller on this computer. The program does nothing in the meantime.
2. As soon as the step happens (the door opens, the person talks, the battle begins), the program goes on by itself. That is also so on the map of Orre, in a shop at BUY and SELL, and at the menu of a PC: you only walk there. **Stand still then**, until it says what the next step is.
3. Does it not go on, or was the step done already? **Open the menu of the game (X) and close it again.** That means "done". The program then opens the menu once itself, to see if you can walk. Only a save counts when it is seen: in XD the program saves after that, in Colosseum it does so at the PC.

It writes down what you pressed. Next time, also after a lost battle, it walks that way by itself. The ways are in `OrreWays/PokemonXD.json` and `OrreWays/PokemonColosseum.json` in the settings folder. Walk without detours, and do not stop to talk to others: the program does exactly the same.

A way that does not work twice in a row is forgotten. In that run nobody knows where the walk began, so the program only remembers your way the next time that it has to ask you. The same goes for a step that the program or an AI tried first.

Nobody helped for an hour? Then it stops, and can go on later from the last save. A step that the story can do without is skipped after a quarter of an hour.

## Who finds the way

For each step, in this order:

1. **A way that it knows**, from an earlier time.
2. **A way from [your own disc](#your-own-disc)**, when you gave one.
3. **Looking around**, for at most three minutes: it walks in every direction and presses A. Only inside, and only where it cannot take a wrong door.
4. **An AI**, when you turned that on: the one of the AI Assistant (Claude, ChatGPT, or another one that sees pictures and uses tools). It is told never to save, and stops at the cost that you set. What it does is not remembered: only your ways are, and those that the program found itself.
5. **You.**

FireRed's Auto Story has all its routes in the program, worked out beforehand from the source code of that game. For these two games that is not possible: where the walls and doors are is only on the disc, and a disc does not belong in this project. So this is as close as it gets: the same list of chapters, parts and steps with a save after each part, and the ways are worked out, looked for or learned on your own computer.

## Your own disc

Not needed. If you have made a copy of **your own disc** (an `.iso`, `.gcm` or `.ciso` file, American version), choose it at *A copy of your own disc*. The program reads the rooms in it: walls, doors, people, PCs. It works out the shortest way that still works when a press is a little too long or too short, and asks you less. A room that takes longer than half a minute is left to the others in the list above. Nothing of the disc is kept, sent or put anywhere else.

This was only tried on made-up discs. Compressed copies (`.rvz`) are not read; Dolphin turns them into an `.iso`.

## Saving, stopping and losing

- Every part ends with a save. In Colosseum the program walks to a PC for that, in XD it saves in the menu. After each save, *Start with this part* and *Start with this step of it* are set to what comes next. Stop whenever you want: load the save, and press Start.
- **A lost battle, XD:** the program resets the game (B, X and START together), loads the save and plays from there again.
- **A lost battle, Colosseum:** the game itself puts you back at the last PC with half your money, and keeps what you did in the story. The program walks back.
- The same battle lost as often as *Stop when the same battle is lost so many times* says? Then it stops. Train a little (*Mt. Battle* and *Colosseum Rounds* on the same tile do that), save, and start again.

## The options

| **Option** | **What it does** |
| --- | --- |
| What the game runs on | The GameCube app of the Switch 2, or a GameCube with a BlueRetro adapter. The buttons differ |
| Start with this part, Start with this step of it | Where your save is. The program sets both after every save |
| Stop after this part | To play one chapter, for example |
| Also what the story can do without | Off: only what is needed. The steps marked *optional* in the chapters are left out, and the battles get harder |
| Moves to use | The best one first, in the words of the game. Add the moves of your own team |
| Learn new moves, Moves to keep | What may be forgotten when a Pokémon learns something new |
| Balls for Shadow Pokemon | The first one that is in the bag is thrown. LUGIA gets the Master Ball and SUICUNE a Net Ball first. Only the Shadow Pokémon marked *snag* in the chapters |
| Stop when the same battle is lost so many times | See above |
| A copy of your own disc | See above |
| Ask an AI before you, The AI may cost | Off by default. The amount is for one run, and estimated |

## What is not sure

- **The story itself** comes from walkthroughs and from what others found out about both games. A step marked *not sure* in the chapters is one that no source said for certain. Some orders can be wrong.
- **The screens** were read in videos of both games, not on a console. The menu of a shop, the map of Orre and the bag are the least certain.
- **Puzzles** you solve yourself the first time: the message says which pushes the walkthroughs give. The program remembers what you did.
- **How strong the team has to be** is a guess too. The parts have training in them, but nobody has counted how often a battle is lost.

Did you run it? Tell us how far it came: item 2.270 of [HARDWARE-TESTS.md](HARDWARE-TESTS.md). *Copy for AI* and the file with the ways help most.
