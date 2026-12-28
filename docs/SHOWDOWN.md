# Pokémon Showdown: the Battle AI

[Pokémon Showdown](https://pokemonshowdown.com) is a simulator of Pokémon battles in the browser. The tile **Pokémon Showdown** has one program, **Battle AI**: it plays there under a name of its own, over the network. You need no console, no controller board and no capture card.

**Experimental.** It has played well over a thousand whole battles against itself and against simple bots, some of them over a server of our own. It has not played against people or on the official site yet.

## The rules

- **On your own server** you may do as you like.
- **On the official site** (play.pokemonshowdown.com) a bot may only play with an account that is registered there as a bot. A bot without that is banned. The program asks you to tick that the account is registered, and does not start without it.
- **To register**: make an account for the bot, type `/ht` in the chat of the site, choose *Something else* and *I want to register my bot*, and wait for the answer of the staff. The site's own words: [Initial policy on bots](https://www.smogon.com/forums/threads/initial-policy-on-bots.3789528/).
- A registered bot on the ladder meets only other bots and players who allow bots there (they type `/allowbots`).
- **Never in a tournament.** Help from an AI is not allowed there, also not when you play yourself and only look at what it says. The program does not join tournaments; do not use it for one in another way.
- On the server of somebody else: ask them first.

## Play against it on your own computer

1. Install [Node.js](https://nodejs.org), version 22.18 or newer.
2. Open [github.com/smogon/pokemon-showdown](https://github.com/smogon/pokemon-showdown), press *Code* and *Download ZIP*, and unpack it.
3. Open a terminal in that folder (Windows: type `cmd` in the address bar of the folder and press Enter) and run:

   ```
   node pokemon-showdown start --no-security
   ```

   The first time it downloads what it needs, which takes a few minutes. It is ready when it says *Test your server at http://localhost:8000*. Leave the window open.
4. In AIPlaysAll: open **Pokémon Showdown**, **Battle AI**, and press **Start**. With the settings as they come it waits for challenges under the name *AIPlaysAll*.
5. Open http://localhost:8000 in your browser, press *Choose name* and pick any name.
6. Press *Find a user*, type `AIPlaysAll`, press *Challenge*, choose a random battle and press *Challenge* again. It accepts at once.

`--no-security` lets everybody choose any name without a password. So only use it on your own computer or home network, not for a server that is open to the internet. Somebody else in your home network should be able to play against it too, with the address of your computer in place of `localhost` (not tried yet).

The npm package of Pokémon Showdown (`npx pokemon-showdown`) does not start as a server by itself (tried with version 0.11.11), so use the download above.

## The settings

| Setting | What it does |
|---|---|
| Where, Address of the server | Your own server, or the official site |
| This account is registered as a bot | Only for the official site; without it the program does not start |
| Name, Password | The password is only for the official site. It goes to the login of the site and nowhere else, and never into a log. It is kept in the settings on this computer, like those of other programs |
| What to do | Wait for challenges, challenge one name, or play on the ladder |
| Who may challenge it | Names with commas between them; empty is everyone |
| Format, Team | The random battles of generation 1 to 9 and of Pokémon Champions, or another format by its name with a team that you paste as the Teambuilder exports it. The server checks whether the team is allowed, and the program shows what it says |
| Number of battles | One after the other, never two at a time. 0 goes on until you press Stop |
| Seconds for each choice, Threads | How long and with how much of the processor it calculates |
| Start the timer of each battle | Off: it starts the timer only when nothing happened for five minutes, so that it does not wait forever for somebody who left |
| Greeting | One line in the chat at the start (official site only: a server hides the chat of names without an account). It never answers in the chat |
| An AI helps to choose | See below; off as it comes |

The log has a link to each battle, so you can watch it in the browser, and each choice with the chance to win that it gave.

If the connection is lost, it connects again and plays the same battle on. If you press **Stop** in a battle, it gives that battle up, so that the other player does not have to wait.

## How it chooses

It plays the battle ahead many times in a simulator of its own (some hundred thousand times in three seconds, with the damage, the abilities, the items and the luck of that generation), and takes what won most often. That runs on your computer and costs nothing.

What it cannot see of the other team it guesses: sixteen or more teams that agree with everything that was seen so far, from the sets that Pokémon Showdown gives its own random teams. So it is best in the random battles. In a tier such as OU the sets are what players used in the Battle Factory of generation 6 to 9; for the older generations it only knows those of the random battles.

It does not cheat: it gets the same lines from the server as your browser does.

How strong it is, measured on 28 December 2026 with only a tenth of a second for each choice on one thread (the program comes with three seconds and half of the processor): of 100 random battles of each generation it won 89 to 98 against a simple bot that follows the rules of the *SimpleHeuristicsPlayer* of [poke-env](https://github.com/hsahovic/poke-env): it attacks with what does the most damage, and goes out when it stands badly. In OU with the teams of the Battle Factory it won 95 of 100 (generation 6 to 9), and with random teams that are all level 100 about 80 of 100 (generation 1 and 4). How it does against good human players is not known yet.

The chance to win that the log gives is meant as it says: in battles against itself it won 71 of 100 when it said 74%, and 23 of 100 when it said 24%.

With **An AI helps to choose**, the options that are about as good go to the AI of the panel *AI Assistant* (Claude, or another one that you chose there), with the state of the battle as text. It picks one of them and gives its reason in the log. It cannot choose anything else. When it does not answer in time, or says something that is not one of the options, the best of the calculation is played. Its service bills you for each question; *The AI may cost* is the most for one run of the program.

## What it does not do

- Double battles, and every format in which more than one Pokémon a side is out. It declines such a challenge, and the log says why.
- Formats with other rules: it knows the random battles, Battle Factory, and the usual tiers (Ubers, OU, UU, RU, NU, PU, ZU, LC, NFE, Monotype, Anything Goes). Not National Dex, 1v1, the Battle Stadium formats in which you bring three of six, and the *Other Metagames*.
- Challenges with rules of their own (`@@@`).
- Making a team: for a format without random teams, paste one.
- Two battles at the same time.

## When something goes wrong

| The program says | What to do |
|---|---|
| *No connection to localhost:8000 ... Is the server running?* | Start the server (step 3) and wait until it says *Test your server* |
| *The server does not take the name ...: Someone is already using the name* | Choose another name, or close the browser tab that uses it |
| *... Start your server with --no-security* | The server asks for an account: stop it, and start it with that word behind it |
| *Your team was rejected for the following reasons* | What follows is what the server says of your team: change it in the Teambuilder and paste it again |
| *This server does not have the format ...* | Write it as the list of formats in the browser does, such as `[Gen 9] OU` |
