# AIPlaysAll: streaming to Twitch

How to stream a game that AIPlaysAll plays on Twitch, with the chat voting on detours. AIPlaysAll sends the stream to Twitch itself: **no OBS is needed**. **Everything on this page is in test:** the stream, the overlay and the chat's detours are being tried and debugged on live streams now, and still go wrong at times; the commentary is in test there too, and co-op from the chat has not been tried yet. Please say in an [issue](https://github.com/MajorLOL/AIPlaysAll/issues) what you tried and what happened.

A short overview is in [FEATURES.md](FEATURES.md). AIPlaysAll's own channel is [twitch.tv/aiplaysall](https://www.twitch.tv/aiplaysall).

## What you get

- **In the main window**: **Start stream** at the bottom of the side bar, and the rest in **Together** (the right arm of the cross):
  - **Start stream** starts and stops the stream and shows how it goes: "Starting...", a red "Live 1:02:33", "Live, no picture", "Reconnecting...". Stopping asks first (an option).
  - **The tab Chat**: *Choose what happens* switches the chat that may deviate on or off; **All settings of the stream** opens the panel Twitch: every setting of the chat stream (channel, voting, cooldowns, chaos coins, the model), the token, and the stream itself (key, quality, picture, overlay, chat column). These settings count for the whole program.
  - **The tab News** for Discord (see [Discord](#discord)).
- **A tab Steps** in the panel Twitch: numbered cards with what to do once, green with a check mark when AIPlaysAll sees a step is done, the next step in the accent colour, red with the reason when a step went wrong.
- **A tab Debug**: what went wrong with the chat, newest last, each line with what to do about it, and a **Test the connection** button. **Copy** puts the list on the clipboard, to paste in an issue or an AI chat.
- **On the picture of the stream**, drawn by AIPlaysAll itself: the game, the overlay of the chat's game (the vote, the detour with its timer, and where Auto Story is) and, if you want, the chat as a column on the right.

## Once

1. **The stream key.** On Twitch: *Creator Dashboard > Settings > Stream*, copy the **Primary Stream key**. In AIPlaysAll: **Together**, the tab *Chat*, **All settings of the stream**, tab **Settings**, part **Stream**: paste the key, **Save** (it is encrypted for your Windows account) and **Test** (it connects to Twitch for a moment, without a picture).
2. **The channel.** Fill in *Your Twitch channel* (tab Steps). Without a token the chat is only read; to answer in the chat (for example `!help`), **Log in with Twitch**: it shows a code to approve on twitch.tv/activate, then gets the token itself and renews it (it lasts about 4 hours; the renewal works for 30 days without use). A token pasted by hand still works; its step turns green only once the test passed with that token. A separate bot account must be a moderator of your channel (`/mod <name>`).
3. **Test.** **Test the connection** on the tab Debug checks the token (whose it is, its scopes, how long it is valid), joins the chat without saying anything in it, and tells the chat's modes and whether the answering account is the streamer or a moderator. **Start the chat test** on the same tab reads your real chat for 10 minutes, the way a program does (`!help`, `!detour`, votes, coins), without a console: a winning detour only runs its clock (at most 1 minute) and nothing is pressed. Use it before the first real stream.
4. **The game.** Turn on *Let the chat deviate (experimental)* in the panel Twitch, tab Settings (or *Choose what happens* in **Together**, the tab *Chat*: the same switch). A program with an auto play (for now the Auto Story of FireRed and LeafGreen) then reads the chat while it runs.

## The stream

The picture is made H.264 on the graphics chip (Intel QuickSync, also NVIDIA or AMD) through Windows Media Foundation, else on the processor, with the FFmpeg that Qt already brings along (no download); the sound is the card's audio input. A lost connection is tried again every 5 seconds. The same part of the panel has its own Start/Stop and shows how it goes (frames and kilobits a second, the encoder, picture and sound). On a computer that is full the stream may run up to a quarter of a second late and then catches up; what is later is left out, and the log says how many pictures that were (at most once a minute).

Options in the part **Stream** of the panel:

- **Quality:** 720p at 30 frames a second is the default and the lightest; 1080p at 60 needs a fast upload.
- **The game on the stream:** *Automatic* takes the capture card while it gives pictures and the phone when it does not; or always one of them.
- **Overlay of the chat's game:** the vote, the detour and its timer, the AI's thought, the bets and the shiny alarm, while a program reads the chat. While a story program runs (the Auto Story of any game, or Follow the Story of Legends: Z-A), the card also shows where it is. For FRLG Auto Story that is the chapter, the part of the story, the step, the badges (counted from the story, not read from the game; a badge counts the moment the leader hands it over), when it last saved and how long the run is, also without the chat. For five minutes after a detour the card says whose idea it was and how it went ("made it in 3:12", "ran out of time"). With no story and no chat game the card says what plays or why nothing does: a program that is not a story by its name, *Paused* after Stop or an error (with the error in a line, never a path or link, and where the story stopped), *Run done*, or *Starting soon* before the first program of the stream. When the card or phone gives no picture for 3 seconds, a card *No picture* lies over the game instead of a picture that stands still.
- **Chat column:** the chat of the channel on the right, with the overlay card at its top (over the oldest lines) and the game as high as the picture next to it. Black edges around the game (a GBA game in the middle of a 16:9 picture, a phone with bars) are cut off, so the game is as big as the space allows; a black screen or a dark cave does not change that. The card's text is as big at 720p as at 1080p. AIPlaysAll reads the chat without an account; a message a moderator deletes, and the messages of a viewer who gets a timeout or ban, leave the column too.
- **Ask before the stream stops.**
- **Stop the stream when a program stops by an error** (off by default): the stream shows the error for 30 seconds and then stops, unless a program starts again within that time.
- **Server**, **Encoder** and **Sound of the capture card:** leave them as they are, unless the graphics chip gives trouble (then *The processor only*) or the stream has to be silent.
- **Also stream to:** see [YouTube or Kick too](#youtube-or-kick-too-experimental).

The game itself stays YUV (NV12) all the way: only the parts of the overlay and the chat are drawn and laid on it. It is in test on live streams now, with a capture card; the program's own test encodes two seconds of a made-up picture with the overlay and the chat column to a file.

## YouTube or Kick too (experimental)

The same stream can go to a second site at the same time. It takes no extra work of the processor (the picture is made H.264 once), but twice the upload: about 6 Mbit a second for 720p at 30, 12 for 1080p at 60.

1. In the panel Twitch, tab **Settings**, part **Stream**, set *Also stream to* to **YouTube**, or to **Another server** for Kick, Facebook or a server of your own. For another server, fill in its address too; the site shows it next to the key.
2. Paste the key of that site in the field below the options, **Save** and **Test**. YouTube: *YouTube Studio > Create > Go live > Stream > Stream key* (the first time, YouTube takes up to 24 hours to turn on live streaming). Kick: *Creator Dashboard > Settings > Stream key*.
3. **Start stream** starts both, and stops both. The panel says "also live on YouTube", or why not.

The second site has a connection of its own: when it is slow or gone, the stream to Twitch goes on, and the second one is tried again every 5 seconds. It goes along with Twitch, though: when the connection to *Twitch* is lost, both start again. The chat column stays the chat of Twitch; the chat of the other site is not read.

Twitch allows this for every channel, as long as the stream is not better elsewhere (it is the same one) and no links in your chat, panels or overlay send viewers to the other site. What must not go on Twitch does not go on YouTube either (see below).

Tested with two servers on one computer: both get the whole stream, and one that hangs, stops or comes back later does not cost the other a picture. Not tried with YouTube or Kick themselves yet.

## The phone on stream

> **Not Pokémon GO.** Do not stream Pokémon GO played by AIPlaysAll. Automating it is against Niantic's Terms of Service, and Twitch's Community Guidelines do not allow content that promotes cheating in online games, so the channel can get a strike on top of a ban of the game account. GO Battle League is the worst case: the bot fights real people there. Other phone games are fine.

With *The game on the stream* on *Automatic* or *The phone*, the stream shows the phone's picture and plays its sound, the same pipeline its program uses; after 30 seconds of the card again the phone is closed.

## Every stream

1. Start AIPlaysAll, turn on *Let the chat deviate* in the Twitch panel, then start the program.
2. Press **Start stream** at the bottom of the side bar.
3. Type `!help` in your chat to see that the answer comes. A vote also counts when it is sent with Twitch's *Reply*.
4. Viewers propose a detour with `!detour <idea>` and vote with `!1`, `!2`, `!3`; AI Plays carries out the winner for at most 10 minutes, then the auto play goes on. The winner starts as soon as the player stands free, also in the middle of a step; until then the overlay says "DETOUR NEXT". After the detour the player walks back to where it was, and the story goes on. Only when that fails does the program load the last save. `!rules` lists what a detour may not ask. Moderators can refuse a proposal with `!no` (or `!veto`). With chaos coins: `!coins`, `!detour 3 <idea>` (asks for 3 minutes) and `!bet yes 10` / `!bet no 10`.
5. Press the red live button to stop.

Try a short test stream first: [HARDWARE-TESTS.md](HARDWARE-TESTS.md), item 7.10, goes through one in a fixed order. **Copy for AI** says what the stream costs the processor and how much room the computer has left. Accept new Twitch terms yourself in the Twitch dashboard.

### What the AI may not do on stream (FireRed and LeafGreen)

During a detour (and a rescue) the AI may not do what the Auto Story itself may: no releasing a Pokémon (and no PC boxes), no buying or selling, no trades or link play, no throwing items away and no MASTER BALL, no changes to the game's options, no nicknames, no changes to the order of the party, no saving, no new game or clearing the save. HOME, the console's menus and a soft reset cannot be pressed at all (the tool has no HOME button and presses one button at a time). The AI is told so, and the program checks it: before each press of A or START (and LEFT or RIGHT in the options) it reads the game screen, and refuses the press on a screen that leads there (the mart's BUY/SELL, RELEASE, "Toss out how many", the MASTER BALL's description, "Move to where?", the options). In AI Plays itself each rule is an option under *What the AI may not do*; a detour of the chat always has all of them. Experimental: the words are the game's English texts, not yet read off a console.

The chat's proposals are checked before anything goes to the AI: links, the streamer's blocked words, spam, what is not about the game, and ideas that ask for something the AI may not do ("buy a Magikarp", "release your starter") are refused in the chat at once; an idea that is already in the vote with other words ("Catch the Pidgey!" and "catch a pidgey") becomes a vote for it. Only the winner goes to the AI, as a viewer's words between quotes. *Most all detours of a run may cost together* (5 US dollars by default) stops the detours once it is spent; *Most a deviation may cost* still holds for each. Detours need an AI that viewers may use: not GPT on your ChatGPT plan, which OpenAI lets only you use. Auto Story says so in its log at the start; choose another AI for **The AI that plays** under *AI services*.

**Mystery box.** Left empty, the box has detours of its own for each part of the story of FireRed and LeafGreen (Pewter, Mt. Moon, Vermilion, ...), and `!mystery` draws one for the chapter the Auto Story is in. Your own ideas can do the same: start one with the chapter, `C2: catch a Zubat in Mt. Moon`; an idea without a chapter can be drawn anywhere.

### Title, category, markers and clips (experimental)

With **Log in with Twitch** done with the channel's own account, AIPlaysAll also works on the channel itself while the FireRed/LeafGreen Auto Story runs (options in the Twitch panel, tab **Settings**):

- **Set the category and title:** as the program starts, the category becomes *Pokémon FireRed/LeafGreen*, and the title the one of *Title of the stream* (`{game}` becomes the game; empty leaves the title alone).
- **Stream markers:** a marker in the video at each badge, shiny, detour and rescue, so they are easy to find in the past broadcast (Twitch: *Settings > Stream > Store past broadcasts* must be on).
- **Clips and highlights:** a clip with a title of its own at each highlight of FireRed/LeafGreen Auto Story: each badge (60 seconds), each legendary Pokémon caught (the three birds, Mewtwo, the roaming dog: 45 seconds) and the Champion beaten (60 seconds). The title says what happened and which game, for example *Zapdos caught! | Pokemon FireRed Auto Story*. A shiny gets a clip of 30 seconds, at most one a minute. The links are in the tab **Debug** and the log.
- **Clip links in the chat:** the link of each clip goes in the chat as well (needs *Answer in the chat*).

The clips stay on Twitch, under *Creator Dashboard > Content > Clips*: from there you can share them, feature them on the channel, or let Twitch make a portrait (vertical) version. Twitch's API cannot upload a video or make a highlight of a past broadcast: for a longer highlight, open the past broadcast in Twitch's *Highlighter*, where the stream markers show where each moment is.

Markers and clips only work while the channel is live. When the tab Debug says the login lacks the right to do this, press **Log in with Twitch** once more and authorize again. A token of a second account (a bot that answers in the chat) can only chat: the tab Debug says so, and the chat works as before. Not tried on a real stream yet.

### Viewers play along (co-op, experimental)

In the panel **Co-op** (**Together**, *Players*, **Invite someone**), the card *Viewers of the Twitch chat play along* lets viewers take turns as player 2, 3 or 4 on the console, next to you as player 1:

- A viewer types `!join` and gets in line (`!leave` leaves it, `!queue` shows who plays and who waits, `!coop` explains it). On their turn they get a **whisper** with the link and a code that works once; neither ever goes in the chat. A turn lasts the minutes you set (5 by default); a viewer who does not join within 2 minutes, or whose connection is gone for 30 seconds, passes the turn on.
- You choose which players the chat may play, and *Only subscribers, VIPs and moderators* if you like. **Kick** (in the panel, or a moderator's `!kick <name>`) and a ban or timeout in the chat take a viewer out until AIPlaysAll is closed; *Let back in* undoes a kick.
- It is off each time AIPlaysAll starts. It needs **Log in with Twitch** with the right to whisper (`user:manage:whispers`; a login without it: press it once more), and the account needs a verified phone number. Twitch lets an account whisper about 40 new people a day; a viewer who blocks whispers from strangers is told so in the chat and the next one gets the turn.
- The players over the internet never press HOME or Capture unless you allow it, and nothing of player 2 reaches the console while a program runs on it.
- Each viewer who plays sees your **public internet address**, as in any game played peer to peer. Think about that before you turn it on for strangers.

The stream without OBS shows a **co-op card** in the top left corner of the game: each player 2 to 4 with the viewer's name (or *Friend*, *Gamepad*), the delay of the line and what is left of the turn, and "Type !join to play" with how many wait. The queue is kept in memory only, not on disk. Not tried on a stream yet.

### The chat chooses the next raid den (Sword and Shield, experimental)

In *Auto-Host Multi-Game*, with *Let the Twitch Chat Choose the Next Den* on (off by default), viewers vote for a line of your own list of games and dens:

- `!den 2` is a vote for line 2; each viewer has one, and the last one counts. `!dens` says what the lines are. The line with the most votes is hosted next. Without votes the list goes on where it was.
- The chat can't press anything, change an option or stop a raid, and the raid code never goes to the chat. Who voted is kept in memory until the votes are counted, and is not in the log.
- It uses the channel and the login of the panel **Twitch**. Not tried on a stream yet: [HARDWARE-TESTS.md](HARDWARE-TESTS.md), item 2.166.

### Commentary (experimental)

With **Commentary** on (Twitch panel, tab **Settings**; on by default), a short reaction of one or two sentences appears when a badge is won, a battle is lost, a shiny shows up, the chat's vote is won, a detour ends, a rescue starts or the Champion is beaten. It shows as a card at the bottom of the game on the stream without OBS for 12 seconds. **Speak the commentary** says it in the sound of the stream; **Write the commentary in the chat** (off by default) also sends each line as `[commentary] ...` to the chat, when the program may answer there. With that one off, only a viewer who asks something (the avatar by its name, or `!fight`) gets an answer in the chat. While the stream is not live nothing is made: no line in the chat, and no tokens. The program's other lines of its own (a badge, the summary at the end of a run, the call for tips at a rescue, the vote on a shiny) wait for a live stream too; a viewer's command is still answered while a program reads the chat.

The AI of the panel **AI Assistant** writes the lines (with a Claude API key: Claude Haiku), within *The most the AI's commentary may cost a day* (default $0.10, about a tenth of a cent a line; kept in `AIPlaysAll-Commentary-Spending.json`) and *Most lines of commentary an hour* (default 6). Without an AI, over the budget, after 20 seconds without an answer, or when a line has a link, an @name or a word of the built-in list or of *Words that are not allowed*, a line of the program's own is used. A viewer's idea goes to the AI marked as the viewer's words, never as an instruction. **Speak the commentary** (Windows only) has a voice of Windows say each line in the sound of the stream, with the game quieter while it speaks. The lines are English, so an English voice is taken: the default voice of Windows if it is English, else the first English one that is installed. Without one the default voice reads them, and the log says how to add one (settings of Windows, Time & language, Speech, Manage voices). The log also names the voice that spoke. You do not hear it on the computer itself, only on the stream.

**Avatar of the commentary** puts a small figure of AIPlaysAll's own in the bottom left corner of the game on the stream without OBS while Commentary is on: *Blob* (default), *Robot* or *Controller*, or *None*. It is drawn by the program itself (no picture files, no extra app). Its mouth moves with the spoken voice, or while the line would be read when the voice is off; it blinks now and then, and its face follows the event: happy at a badge, a won vote, a finished detour or the Champion, sad at a lost battle or a missed detour, surprised at a shiny or a rescue. The commentary card then stands to the right of it.

**Talking with the chat.** The commentary also talks between those events. *Welcome new viewers* (on) greets each viewer by name at their first message of the day, a few names together in one line, with a hint at `!help` for someone who writes in the channel for the first time; bots such as Nightbot and the streamer are not greeted. *Answer the chat* (on) answers a viewer who names the avatar ("Blob" or `!blob`), at most once a minute per viewer and 20 times an hour; their message goes to the AI marked as a viewer's words. *Small talk after so many quiet minutes* (default 8, 0 = off) says where the run is (chapter, place, badges, time) when nothing was said for that long while a program runs, and a new chapter of the story gets a line of its own. About 30 seconds after the stream starts, the commentary says hello. When a program has just started too, it waits for the program to know where the story is (3 minutes at most), so that a run that goes on from a save is not called a new adventure. *Character of the commentary* sets the tone of the AI's lines in a few words (empty: lively and friendly). Welcomes are always the program's own lines (at once, no tokens); answers, small talk, chapters and the hello use the AI within the same day budget, and have their own limits instead of *Most lines of commentary an hour*. Welcomes and answers need the chat column of the stream without OBS, which reads the chat.

**More to say, and more faces.** During a detour the commentary tells now and then (at most every 45 seconds) what the AI tries, in the AI's own words. When a gym leader's part of the story begins, it counts down. A sub, a gifted sub, bits or a raid get a thank-you line by name. The avatar thinks while the chat votes, gets sleepy while the run trains, jumps when a wild Pokemon appears, watches the game during a detour, gets heart eyes at a thank-you, and grows for a moment at a badge or the Champion. Thank-yous and the AI's thoughts are the program's own lines (no tokens); the countdown uses the AI within the day budget.

**Predictions, summaries and the game.** With *Predictions* on (default), a gym leader's part of the story opens a bet: for 2 minutes the chat types `!bet win` or `!bet lose`. The badge or the lost battle decides; a right guess is a point (no money, no coins, kept in `AIPlaysAll-Commentary-Predictions.json`), and the result line names the three best predictors. This works in the story programs whose parts are named after the badge they win: the Auto Story of FireRed/LeafGreen, of Ruby/Sapphire/Emerald, of Red, Blue and Yellow, of Gold, Silver and Crystal, and of Sword/Shield (there a lost battle is not told yet, so only the badge decides). *Summary of the run every so many minutes* (default 60, 0 = never) says what the run did (chapters, badges, lost battles, detours, shinies, rescues) on the stream, in Discord (tag Stream) and as a Twitch marker, and once more when a run of at least 10 minutes ends. The commentary also reacts to the game: a level-up (at most one line in 10 minutes) and the next goal of the story (at most every 6 minutes). An evolution (the game's line "Your X evolved into Y!", read in FRLG Auto Story, English and Spanish) gets a line of its own, and the avatar grows for a moment.

**The last fight.** With *Fight Recaps* on (default), the commentary gives an overview of a fight: who fought, how many moves it took, which Pokemon went down, who of yours did the work and with what, the HP left and the items it cost. For example: "We beat Lt. Surge in 6 moves! Voltorb, Pikachu and Raichu went down. Venusaur did the work with Razor Leaf, 62% HP left." It comes about 8 seconds after a fight with a gym leader, the rival, the Elite Four, the Champion, a boss or a legendary Pokemon, and after every lost battle; after another trainer at most once every 10 minutes, and after a wild Pokemon never (those are only told aloud, see below). A viewer who types `!fight` (or `!lastfight`, `!recap`, or "Blob, how did the last fight go?") gets the last one at any time, with *Answer the chat* on. It is made only of what the program read on the screen, by the program itself (no tokens): what it did not see, it leaves out. The card stays 18 seconds instead of 12. It works in the Auto Story of FireRed/LeafGreen and of Ruby/Sapphire/Emerald; the other games don't note their fights yet. Tried in FireRed in the built-in mGBA, not on a stream.

**During a fight.** With *Speak the commentary* and *Talk Through the Fights* on (the second one is on by default), the commentator talks through every battle of the Auto Story of FireRed/LeafGreen and of Ruby/Sapphire/Emerald, and of the Level Trainer of Ruby/Sapphire/Emerald: that a wild battle comes, who it is, which move is next, how much HP the last one took off the other Pokemon and off yours, a ball or an item, and how it went. For example: "Hey, looks like we are going to have a wild battle!", "It's a Geodude! We go with Water Gun.", "Geodude is down to 30%. We took 12% damage. Water Gun again!", "We beat the wild Geodude in 2 moves! It cost us 12% of our HP, 80% left." With *Fight Recaps* off, the last one is left out. This is only heard: a card at every turn would hide the text of the game, and nothing goes to the chat. The lines are the program's own (no AI, no cost), a few for each moment so that training does not repeat itself. One line at a time: a line waits until the voice is done, newer news takes its place, and what is old news by then is left out.

Commentary is in test on live streams now; not every part of it (the voice, the predictions, the summaries) has been checked there yet.

## The rules of a stream

Not legal advice; what AIPlaysAll does about it, and what is left to you.

- **Say that an AI plays.** `!help` in the chat says "An AI plays the winning idea", and AI Plays carries the tag "AI Play". Also put it in the stream's title or tags (for example the tag `AI`) and in the panel under the stream: viewers should know that they talk to an AI, as Anthropic's Usage Policy and the EU AI Act (article 50) ask.
- **What goes to the AI.** Only an idea that passed the filter: at most 120 characters, no links, no spam, nothing outside the game (the program, the AI, the chat, the save, buying), none of *Words that are not allowed*, and a moderator can refuse it with `!no`. `!rules` (or `!regels`) lists in the chat what a detour may not ask: saving or loading, resets, the title screen and HOME, releasing or trading, buying, selling or tossing, nicknames, options, the PC boxes, teaching or forgetting moves, Rare Candy, Mystery Gift, cheats and glitches. A refused idea gets an answer at once ("not allowed: ... See !rules."). After a detour in which nothing was pressed (the AI refused it, say) the story goes on at once. The chat votes; no single viewer steers the AI. The AI cannot write in the chat. A detour runs on your own Claude API key (Anthropic's Commercial Terms), or on the model that you chose under *AI services* (at a service on the internet, the terms of that service count); a Claude subscription through Claude Code is for your own use, not for a public stream. A ChatGPT plan is for you alone too: the program does not send there what a viewer started.
- **Chaos coins are worth nothing.** They are free, cannot be bought, sold or paid out, and are not tied to bits, subs or channel points; the help in the chat and the overlay say so. Keep it that way: coins that cost or pay money would make the bets gambling.
- **Not Pokémon GO**, and no other online game where the bot plays against people: see [The phone on stream](#the-phone-on-stream).

### Privacy of viewers

The stream keeps a little of its viewers, on your computer (in `UserSettings`):

| What | File | How long |
| --- | --- | --- |
| The Twitch name with its chaos coins, and the day it was last seen | `Twitch-coins.json` | Until 180 days after the last visit |
| The detours: the idea, who proposed it, how it went | `Twitch-hall-of-fame.json` | The last 1000 |

The ideas that win a vote go to Anthropic's API, so that the AI can play them (or to the model that you chose under *AI services*: on your own network, or at a service on the internet; with GPT on your ChatGPT plan there are no detours, and they go nowhere). In the chat, `!privacy` tells a viewer where they go, and `!forgetme` (or `!vergeetmij`) removes the viewer's coins and replaces the name in the Hall of Fame with "a viewer". The log says that someone asked, without the name.

A text for the panel under the stream (Twitch: *Edit panels*), to copy (if the AI is not Claude, write which one it is and whose):

> **Privacy.** This stream is played by an AI (Claude, by Anthropic), and the chat votes on what it does. The stream keeps your Twitch name with your chaos coins (until 180 days after your last visit) and with the detours you proposed (the Hall of Fame). Ideas that win a vote are sent to Anthropic so that the AI can play them. Type `!privacy` in the chat for this, and `!forgetme` to remove your coins and your name. Chaos coins are free and worth nothing.


## Discord

**Together**, the tab *News*, then **All settings of the news** opens a panel with three tabs:

- **Channels**: a table of webhooks, one row per Discord channel, with the steps to make a webhook. Each row has its tags (a list with commas, such as `Programs, Story`); a message goes to every row that is on and shares one of its tags. **Send a test message** posts to every webhook that is on. The message says which row sent it and that row's tags, and the panel warns when two rows post in the same channel. **Delete After (hours)** keeps a busy channel short: AIPlaysAll deletes its own messages there once they are that old, for example 24 for a day (0, the default, keeps them). It does that while it is open, and only for messages it sent after you set it. Experimental: tried with a made-up server, not with Discord yet.
- **Status**: what you play, shown under your name in Discord (Rich Presence): the program by its own name, how it goes and the stream, with a button to Twitch while you are live. A story program shows its chapter, step, badges and resets; a stopped one keeps showing where it stopped. With two installations at once, one status shows both programs. Off until you switch it on; it needs the Discord app on the same computer. Tried with a real Discord on 11 December 2026.
- **Debug**: what was sent, and what Discord answered.

### On your phone, or at another address

Experimental (since 23 December 2026): tried with a made-up server, not with a phone yet. The table in the tab Channels takes other addresses than Discord's too, with the same tags. You need no Discord for it.

- **Your phone, with [ntfy](https://ntfy.sh)**: a free app for Android and iPhone that shows the messages of a *topic*, with their picture. Press **Messages on my phone**: it adds a row with a topic that nobody can guess, and shows what to type in the app. Then press **Send a test message**. There is no account and no password: whoever knows the name of the topic can read along, so keep it to yourself (the reports of AIPlaysAll leave it out). ntfy.sh takes 250 messages a day, and keeps a message for 12 hours and a picture for 3. A row with *Ping* rings louder for the messages that would ping you in Discord.
- **An ntfy server of your own**: `ntfy://server/topic`, the form that the app itself uses for its links (`ntfy://server/topic?secure=false` for a server without https).
- **Any other address**, such as a webhook of Home Assistant or n8n, or a program of your own: it gets each message as a POST with JSON, without the picture. `message` has the lines of the message, `text` has the title and those lines together, and `fields` has them one by one.

```json
{
  "title": "Program finished",
  "message": "Program: Pokémon FRLG: Auto Story\nRan for: 1:32:05",
  "text": "Program finished\nProgram: Pokémon FRLG: Auto Story\nRan for: 1:32:05",
  "fields": [
    {"name": "Program:", "value": "Pokémon FRLG: Auto Story"},
    {"name": "Ran for:", "value": "1:32:05"}
  ],
  "ping": false
}
```

### The tags

| Tag | What the channel gets |
|---|---|
| **Notifs** | Every message below, and the other messages of Pokémon Automation's programs (a program finished, an error). For one channel that gets everything. |
| **Showcase** | Shinies, with a picture: from Pokémon Automation's hunts, the FRLG hunts, Auto Story and Level Trainer (its species, and whether it was caught), the Ruby, Sapphire and Emerald resets, and new shinies and 100% Pokémon of Pokémon GO Auto play (XXL and XXS ones too, when you choose that there). |
| **Programs** | A message when any program ends (done, stopped or an error), with how long it ran and its counters. When Auto Story stops on an error it also gives the step, the last save, the test log and what happens next. The warnings of **Stuck** come here too. |
| **Story** | A message for each badge that Auto Story wins. |
| **Updates** | A newer build of AIPlaysAll is out, once per build, with what is new and how to update (**Test update message** tries it). |
| **Stuck** | A warning while a run seems stuck (nothing moved for 30 minutes, or back to its save 3 times in 30 minutes), with a ping, and a message when it moves again. Also when the Pokémon storage of Pokémon GO is full, so that nothing is caught (and once, without a ping, when 20 places or fewer are left). The same for one part of a program that keeps failing while the rest goes on (5 times in a row, then at 10, 20 and so on), and when it works again. |
| **Stream** | The stream went live, or ended. |
| **AIPlays** | Each detour of the Twitch chat, and whether the AI made it in time. |
| **LiveHost** | Pokémon Automation's hosting programs (raids, Max Lair). |
| **Log** | The live log of the running program, at most once a minute and without a ping, once *The live log of the program that runs* is on (off by default, below the table). **Notifs** does not get it: give it a channel of its own. |

A channel `#shiny` with only the tag `Showcase` gets only the shinies. The name of a channel goes in *Description*, not in *Tags*. The webhooks, the messages, the status and the User ID are the same in every installation.

## When it does not work

Open the tab **Debug** of the panel Twitch and press **Test the connection**. Every failure says what to do. The most common ones:

| What it says | What to do |
|---|---|
| No stream key is saved | Copy the Primary Stream key on Twitch and save it in the part Stream of the panel Twitch. |
| The token is wrong or expired, or not of the account | Press **Log in with Twitch** again, or make a new token and save it. |
| The token lacks chat:read or chat:edit | Log in with Twitch again (or a token with both scopes). |
| The secure connection to Twitch failed | Check the date and time of the computer; an antivirus or proxy that looks into secure connections can cause it. |
| Live, no picture | The capture card gives no picture: open the page of a game (**Games**) or start a program, so that the card is in use, or pick the phone. |

Still stuck? **Copy** on the tab Debug, and paste it in an [issue](https://github.com/MajorLOL/AIPlaysAll/issues).

## Where it is in the code

`SerialPrograms/Source/AIPlaysAll/`: `AIPlaysAll_StreamPanel.h/.cpp` (the panel Twitch, its tests and where the parts go on the picture), `AIPlaysAll_StreamSteps.cpp` (its tab Steps), `AIPlaysAll_TwitchStream.h/.cpp` (the settings, the chat, the debug list), `AIPlaysAll_Twitch.h/.cpp` (chat rules, voting, coins), `AIPlaysAll_TwitchChannel.h/.cpp` (title, category, markers and clips through Twitch's API), `AIPlaysAll_Commentary.h/.cpp` (the commentator), `AIPlaysAll_FightRecap.h/.cpp` (what it says about a fight), `AIPlaysAll_Avatar.h/.cpp` (its figure) and `AIPlaysAll_DirectStream.h/.cpp` with `AIPlaysAll_DirectStreamScene.h/.cpp` (the stream, and its overlay and chat column). Settings are saved in the settings folder as `AIPlaysAll-Twitch.json` and `AIPlaysAll-DirectStream.json`; the Twitch token and the stream key in files of their own, encrypted.
