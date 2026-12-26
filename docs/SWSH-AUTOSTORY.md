# Sword and Shield AutoStory

*Experimental.* Plays the start of the story of Pokémon Sword or Shield, from a new game to the Wild Area, in the game's own tile under **Story**. The checkpoints and the way they are played come from [GamePilot](https://github.com/dayfine/GamePilot) by [dayfine](https://github.com/dayfine) (MIT), who played them on a Switch with an English Shield. Here they are written anew in C++, and this version has not run on a console yet: [item 2.24 of the test list](HARDWARE-TESTS.md) says what to try.

- [Before you start](#before-you-start)
- [When something goes wrong](#when-something-goes-wrong)
- [The AI rescues when stuck](#the-ai-rescues-when-stuck)
- [The checkpoints](#the-checkpoints)
- [How it plays](#how-it-plays)

## Before you start

1. A new game needs a user of the console **without a save of this game**. The program never deletes a save: a second user on the Switch is the safe way to try it.
2. Put the game on the **first tile** of the HOME screen and stay on HOME. A game that is running gets closed without saving. The program takes the user that the console offers first, which is the one who played last: start the game once with the empty user and close it again before the first run.
3. Set *Game Language* (English, Spanish, French, German, Italian, Japanese with or without kanji, or Simplified or Traditional Chinese), *Player Look* and *Player Name*. A name has at most 12 characters, and at most 6 in Japanese and Chinese; it is typed in plain letters. English is the only language it was played in.
4. *Checkpoints* is the part of the story to play. Start with `00.00` for a new game. The starter is always Sobble.

The program saves after every checkpoint and sets the start checkpoint to the next one. To go on after a stop, press Start again.

`01.01` changes the options of the game: fast text, no battle effects, battle style set, automatic boxes, no nicknames, movies skipped, and **autosave off**. It does that in whichever save it is in, so start at a checkpoint after `00.00` only with the save of this story. The save that the program goes back to is then always its own.

## When something goes wrong

A checkpoint that fails loads the save before it and is played again, as often as *Attempts per Checkpoint* says. A new game that fails before its first save starts over from HOME. When it stops for good, the program takes a picture of the screen, goes to HOME and says at which checkpoint and step it was.

With *Start again by itself after an error* the programs page then presses Start again after a minute, at most 3 times an hour. When the board came loose from the computer, it waits until the board is back.

## The AI rescues when stuck

*Experimental, off by default, and only tried without a real model.* With *The AI rescues when stuck* on, [AI Plays](FEATURES.md) gets the game when a checkpoint used up its attempts: at the save before that checkpoint, with its steps and what went wrong as the goal. When it says that it is there, the program plays the next checkpoint and saves only when that passes, because the AI can be wrong and a save in the wrong place would lose the good one. Otherwise the run stops, with the save still before the hard part. After a rescue of the last checkpoint of a run nothing is saved: do that yourself. Each checkpoint is rescued once, and there are limits on the cost, the minutes and the rescues in a run.

It plays with what is set in the *AI Assistant*, *Settings*, *AI services*:

- **Claude** (the model Haiku), billed to you by Anthropic;
- **another AI**, which must see pictures and use tools: that service bills you;
- **a local model** (Ollama, LM Studio or llama.cpp), which must do the same. It costs nothing. On a slow computer, raise *Rescue: minutes at most*.

## The checkpoints

| Checkpoint | What it does |
|---|---|
| `00.00` | New game: language, look, name and Chairman Rose |
| `01.01` | The options of the game |
| `01.02` | The bag, and out of the house |
| `01.03` | Hop's house |
| `01.04` | Route 1 to Wedgehurst Station and back to Hop's yard |
| `01.05` | Choose Sobble, first battle with Hop |
| `01.06` | Into the Slumbering Weald |
| `01.07` | The Slumbering Weald and the legendary Pokemon |
| `01.08` | Mom's goodbye |
| `01.09` | Route 1: Leon's catching lesson |
| `01.10` | Route 1 to the lab, the Pokedex |
| `01.11` | The Pokemon Center of Wedgehurst |
| `01.12` | To the start of Route 2 |
| `01.13` | Leon's 20 Poke Balls |
| `01.14` | Route 2 to Professor Magnolia's house |
| `01.15` | Battle with Hop, the Dynamax Band |
| `01.16` | Back to Wedgehurst Station, the train to the Wild Area |

Each one starts from the save at the end of the one before it. After `01.16` there is nothing more to play yet: pressing Start again would play `01.16` from the wrong place. The program cannot see from a save which checkpoint it is: when you choose the start yourself, choose the one where your save really is.

## How it plays

- **Walks** are a list of directions and times. The program watches how the ground moves on the screen: a player who stands still is seen within half a second, and it walks around what is in the way. The time of a leg only counts while the player really walks.
- **Texts** are read on with A (or B where A would start the talk again) until the player can walk: then X opens the menu.
- **Battles** use the third move, and the others when that one has no PP. Wild battles on the way are run from.

The checkpoints are JSON files in [StoryData](../SerialPrograms/Source/VideoGames/PokemonSwSh/Programs/AutoStory/StoryData), built into the program.
