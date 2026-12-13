# AIPlaysAll: streaming to Twitch with OBS

How to stream a game that AIPlaysAll plays on Twitch, with the chat voting on detours. **Everything on this page is experimental:** it is built and tested by GitHub Actions, but it has not run with a real OBS or on a real stream yet. Please say in an [issue](https://github.com/MajorLOL/AIPlaysAll/issues) what you tried and what happened.

A short overview is in [FEATURES.md](FEATURES.md). AIPlaysAll's own channel is [twitch.tv/aiplaysall](https://www.twitch.tv/aiplaysall).

## What you get

- **Four buttons in the top bar** of the main window, left of Games:
  - **Start stream** starts and stops OBS's stream and shows how it goes: "Ready, not live", "Starting...", a red "Live 1:02:33", "Reconnecting...". When OBS is closed, Start stream opens it and starts once OBS answers. Stopping asks first (an option).
  - **The OBS logo** opens OBS and connects to it; a second click closes OBS (the way its own close button does, so it saves its settings; while live or recording it asks first). Its dot is green while OBS runs. AIPlaysAll finds OBS itself (the registry of its installer, Program Files or Steam). With *Start OBS in the background* (on by default) OBS starts in the system tray, without a window and without drawing its preview; the very first time, before OBS is set up, it opens with its window and the panel OBS opens with its steps. A right click opens the panel OBS: the connection, its password, the overlay and the phone. *Make OBS lighter* (in the panel) sets the output to at most 720p and 30 fps, the overlay and the chat of AIPlaysAll to 15 fps, and says whether OBS encodes with the processor (x264, the heaviest) or the graphics chip. Experimental: not tried with OBS yet.
  - **The Twitch logo** opens the panel Twitch: every setting of the chat stream (channel, voting, cooldowns, chaos coins, the model, the overlay's port) and the token. These settings count for the whole program.
  - **The Discord logo** opens the panel Discord (see [Discord](#discord)).
- **A tab Steps** in both panels: numbered cards with what to do to connect, green with a check mark when AIPlaysAll sees a step is done, the next step in the accent colour, red with the reason when a step went wrong. A panel opens on Steps until its required steps are done, and on Settings after that.
- **A tab Debug** in both panels: what went wrong with the connection, newest last, each line with what to do about it, and a **Test the connection** button. **Copy** puts the list on the clipboard, to paste in an issue or to Claude.
- **Prepare everything**: the whole scene in OBS in one click (the game, the overlay and, if you want, the chat).
- **The overlay**: a page for a Browser source of OBS with the chat's vote and the detour with its timer, and where AutoStory is (chapter, part, step, last save, badges).
- **The phone in OBS**: the picture of the phone as a source of its own, without a capture card.

AIPlaysAll talks to OBS through OBS's own WebSocket server; OBS does the streaming itself. Nothing of OBS or Twitch is built into AIPlaysAll.

## Once, in OBS

You need OBS Studio 28 or newer (it has the WebSocket server built in).

1. **Link your Twitch account.** OBS: *Settings > Stream*, Service **Twitch**, then **Connect Account** and log in. (A stream key works too; the Debug test then says that OBS streams to "a server of its own".)
2. **Turn the WebSocket server on.** OBS: *Tools > WebSocket Server Settings*, tick **Enable WebSocket server**. Keep **Enable Authentication** on.
3. **The password.** With OBS on the same computer, AIPlaysAll takes the password from OBS's own settings (the button *Take it from OBS* in the tab Steps, and by itself when it connects); nothing to copy. Only for OBS on another computer: in OBS, **Show Connect Info** shows the password; paste it under *Password of OBS's WebSocket server*. It is saved encrypted for your Windows account, in a file of its own, never in a log, and tested at once. Once saved, the field shows dots with *Saved*, and the buttons *Change*, *Test* and *Forget*; the outcome of the test stays under the field.
4. **Output.** OBS: *Settings > Output*, Output Mode **Advanced**, tab Streaming:
   - **Encoder:** the one of your graphics card, so the game and AIPlaysAll keep the processor: **NVIDIA NVENC H.264** on an NVIDIA card, **QuickSync H.264** (QSV) on Intel graphics, **AMD HW H.264** (AMF) on an AMD card. Only without any of these: x264 with the preset *veryfast*.
   - **Rate control** CBR, **Bitrate 6000 kbps** (Twitch's advice for 1080p at 60 frames; with a slow upload take 1280x720 and 3000 to 4500 kbps), **Keyframe interval** 2 s.
   - *Settings > Audio*: 160 kbps.
5. **Video.** *Settings > Video*: base and output resolution 1920x1080 (or 1280x720), 30 or 60 frames a second. A GBA or DS game needs no more than 30.

## Once, in AIPlaysAll

The tab **Steps** of each panel walks you through the same, and checks each step itself. OBS: install OBS, turn on the WebSocket server, save the password, link Twitch in OBS, test the connection, add the overlay (optional). Twitch: the channel, a token with `chat:read` and `chat:edit`, test the connection, OBS set up, the program's Twitch option (optional). The fields for the password, the channel and the token are in the steps themselves. The Twitch token is only in the steps (not in the tab Settings): **Log in with Twitch** shows a code to approve on twitch.tv/activate, then gets the token itself and renews it (it lasts about 4 hours; the renewal works for 30 days without use). It needs the Client ID of a Twitch app of the type *Public* (built in, or *Client ID* in the tab Settings). A token pasted by hand still works; its step turns green only once the test passed with that token.

1. **OBS logo.** *Computer with OBS* is 127.0.0.1 for this computer, *Port* 4455. *Where OBS is* (`obs64.exe`) is needed for Start stream to open OBS. The panel should then say "Ready, not live". If it does not, open the tab **Debug** and press **Test the connection**.
2. **Twitch logo.** Fill in *Your Twitch channel*. Without a token the chat is only read; to answer in the chat (for example `!help`), save a token of the account that answers (**How to get a Twitch token**, scopes `chat:read` and `chat:edit`). A separate bot account must be a moderator of your channel (`/mod <name>`). **Test the connection** on the tab Debug checks the token (whose it is, its scopes, how long it is valid), joins the chat without saying anything in it, and tells the chat's modes (followers-only and such) and whether the answering account is the streamer or a moderator. AIPlaysAll checks the token again at the start and every hour, and warns when it expires within a day.
   **Start the chat test** on the same tab reads your real chat for 10 minutes, the way a program does (`!help`, `!detour`, votes, the overlay, coins), without a console: a winning detour only runs its clock (at most 1 minute) and nothing is pressed. Use it before the first real stream.
3. **The overlay.** In the OBS panel, **Add the overlay to OBS** puts a Browser source "AIPlaysAll overlay" in the scene that is shown (600 x 300, transparent). **Copy the address** gives its address (`http://127.0.0.1:8765/overlay`) for a source by hand, and **Show a sample for 2 minutes** shows it without a stream. Other pages on the same port: `/hall` (the hall of fame of the detours) and `/info` (how it works, for viewers).

   **Where AutoStory is** (experimental, not tried in OBS yet): while FRLG AutoStory runs, the top of the overlay's card shows the chapter, the part of the story (with its number), the step and what it does ("Battle", "On the way", "Saving the game"), the last save and how long ago it was, the badges (8 dots, gold when had, counted from the story, not read from the game) and a line when the program goes back to the last save after a failure. It works without the Twitch chat too: AutoStory then serves the same address with only that part. While the chat votes or plays a detour, only the chapter, part and badges are shown, so the card stays in its 300 pixels. `/progress` shows only this part (for a source of its own), `/progress.txt` the same as lines (for a Text source), `/progress.json` as data.
4. **The scene.** See [Prepare everything](#prepare-everything) below: one click makes the scene with the game, the overlay and the chat.
5. **The game.** Turn on *Let the chat deviate (experimental)* in the Twitch panel, tab Settings. A program with an auto play (for now the AutoStory of FireRed and LeafGreen) then reads the chat while it runs; the program's own page has no Twitch option any more.

## Prepare everything

The button **Prepare everything** in the OBS panel (under *Everything in one click*) makes the whole scene in one click:

- A scene **"AIPlaysAll"** (the name is the option *Scene of Prepare everything*), made when OBS does not have it, and shown (not while you are live).
- **The picture of the game**, by the option *Picture of the game in that scene*: **Automatic** (the capture card when OBS sees one, otherwise the phone on the Raspberry Pi), the capture card, the phone, or nothing (you add the game yourself).
  - A capture card that a scene of OBS already has is used again, not opened twice (a second source of the same card stays black). Otherwise it makes "AIPlaysAll capture card" at 1080p. *Capture card for OBS* takes a piece of its name as OBS lists it, like `HD60 X`; empty takes the first one.
- **The overlay** of the Twitch stream on top, in the top right corner.
- **The chat** of your channel (option *Chat in that scene*, off by default): Twitch's popout chat, dark, as a column on the right; the game keeps 16:9 beside it and the overlay goes under the game.
- Everything is scaled to OBS's canvas (1080p, 720p or another size).

Click it again to put AIPlaysAll's sources back in their place; sources that are no longer wanted are hidden, and your own sources in the scene stay.

If OBS or AIPlaysAll shows the capture card black: Windows can give a card to one program at a time. Then pick **OBS Virtual Camera** as the video in AIPlaysAll and start the Virtual Camera in OBS.

**Two consoles at once** (two installations, each with a capture card of its own): each installation passes its card to OBS on a port of its own, installation 1 at `http://127.0.0.1:8767/card` ("AIPlaysAll game"), installation 2 at `:8772` ("AIPlaysAll game 2"), installation N at 8770 + N. Click *Prepare everything* in each installation; the second one adds its source to the scene and leaves the first one alone, so you place the two pictures side by side yourself.

## The phone in OBS

> **Not Pokémon GO.** Do not stream Pokémon GO played by AIPlaysAll or by the bot on the Pi. Automating it is against Niantic's Terms of Service, and Twitch's Community Guidelines do not allow content that promotes cheating in online games, so the channel can get a strike on top of a ban of the game account. GO Battle League is the worst case: the bot fights real people there. Other phone games are fine. Whenever the phone goes into the scene, AIPlaysAll says so in the panel and the tab Debug.

A phone has no capture card. AIPlaysAll passes the pictures of the phone's agent on to OBS itself (since 12 December 2026 the phone is on this computer's USB; the points below about the Pi are from when it hung on a Raspberry Pi, and not tried over USB yet), as a Browser source at `http://127.0.0.1:8766/phone` ("AIPlaysAll phone"), so there is no Window Capture and the overlay stays on top.

- **Start stream** puts "AIPlaysAll phone" in the scene that is shown, filling the scene, centered (upright or on its side) and under the overlay, when a phone is set up and the scene has no capture card (option *Phone in OBS*, on by default). A source you moved yourself stays where you put it; **Add the phone to OBS** puts it back to fill the scene. An old Window Capture or Game Capture of AIPlaysAll (or of SerialPrograms.exe) in that scene is hidden (not removed), so the phone is not shown twice.
- **The OBS panel** has **Add the phone to OBS**, **Copy the address**, **Open in the browser**, and says whether OBS is looking at the phone right now.
- The picture is 720 wide at 15 pictures a second while OBS looks (a still screen is sent once a second).
- The Pi does no extra work, and neither does the computer much: AIPlaysAll passes the Pi's pictures on as they come, without unpacking them. The Pi's stream is opened only while OBS looks, and closed 5 seconds after it stops. Nothing changes on the SD card.
- **OBS on another computer** in the home network can look too, with a key in the address made from the agent's token.
- **The sound comes along** (agent 0.4.0, Android 11 or newer): the agent sends the phone's sound, AIPlaysAll passes it on at `/phone.pcm`, and the page plays it about a tenth of a second behind the picture. OBS treats it as the source's own sound, ("Control audio via OBS"), so it has its own fader in the mixer. The SD card's first start sets the sound up; on a Pi with an older agent, AIPlaysAll's checkup updates the agent itself (no PuTTY or login on the Pi needed). Without it the picture still works, without sound.
- **When the picture is gone** for 3.5 seconds while OBS is looking, the page dims the last picture and shows a notice over it, the top bar says **Live, no phone** in red, and the tab Debug and the log say when it went and came back.

## Every stream

1. Start AIPlaysAll, turn on *Let the chat deviate* in the Twitch panel, then start the program.
2. Press **Start stream** in the top bar (it opens OBS when needed).
3. Type `!help` in your chat to see that the answer comes. A vote also counts when it is sent with Twitch's *Reply*.
4. Viewers propose a detour with `!detour <idea>` and vote with `!1`, `!2`, `!3`; AI Plays carries out the winner for at most 10 minutes, then the auto play goes on. Moderators can refuse a proposal with `!no` (or `!veto`). With chaos coins: `!coins`, `!detour 3 <idea>` (asks for 3 minutes) and `!bet yes 10` / `!bet no 10`.
5. Press the red live button to stop.

Try a short test stream first. Accept new Twitch terms yourself in the Twitch dashboard.

### What Claude may not do on stream (FireRed and LeafGreen)

During a detour (and a rescue) Claude may not do what the AutoStory itself may: no releasing a Pokémon (and no PC boxes), no buying or selling, no trades or link play, no throwing items away and no MASTER BALL, no changes to the game's options, no nicknames, no changes to the order of the party, no saving, no new game or clearing the save. HOME, the console's menus and a soft reset cannot be pressed at all (the tool has no HOME button and presses one button at a time). Claude is told so, and the program checks it: before each press of A or START (and LEFT or RIGHT in the options) it reads the game screen, and refuses the press on a screen that leads there (the mart's BUY/SELL, RELEASE, "Toss out how many", the MASTER BALL's description, "Move to where?", the options). In AI Plays itself each rule is an option under *What Claude may not do*; a detour of the chat always has all of them. Experimental: the words are the game's English texts, not yet read off a console.

The chat's proposals are checked before anything goes to Claude: links, the streamer's blocked words, spam, what is not about the game, and ideas that ask for something Claude may not do ("buy a Magikarp", "release your starter") are refused in the chat at once; an idea that is already in the vote with other words ("Catch the Pidgey!" and "catch a pidgey") becomes a vote for it. Only the winner goes to Claude, as a viewer's words between quotes. *Most all detours of a run may cost together* (5 US dollars by default) stops the detours once it is spent; *Most a deviation may cost* still holds for each.

**Mystery box.** Left empty, the box has detours of its own for each part of the story of FireRed and LeafGreen (Pewter, Mt. Moon, Vermilion, ...), and `!mystery` draws one for the chapter the AutoStory is in. Your own ideas can do the same: start one with the chapter, `C2: catch a Zubat in Mt. Moon`; an idea without a chapter can be drawn anywhere.

### Title, category, markers and clips (experimental)

With **Log in with Twitch** done with the channel's own account, AIPlaysAll also works on the channel itself while the FireRed/LeafGreen AutoStory runs (options in the Twitch panel, tab **Settings**):

- **Set the category and title:** as the program starts, the category becomes *Pokémon FireRed/LeafGreen*, and the title the one of *Title of the stream* (`{game}` becomes the game; empty leaves the title alone).
- **Stream markers:** a marker in the video at each badge, shiny, detour and rescue, so they are easy to find in the past broadcast (Twitch: *Settings > Stream > Store past broadcasts* must be on).
- **Clips:** a clip of the last seconds at each badge and shiny, at most one a minute. The links are in the tab **Debug** and the log.

Markers and clips only work while the channel is live. A login made before 13 December 2026 lacks the right to do this: press **Log in with Twitch** once more and authorize again. A token of a second account (a bot that answers in the chat) can only chat: the tab Debug says so, and the chat works as before. Not tried on a real stream yet.

## The rules of a stream

Not legal advice; what AIPlaysAll does about it, and what is left to you.

- **Say that an AI plays.** The overlay says "Claude (AI) plays the winning idea", and AI Plays carries the tag "AI Play". Also put it in the stream's title or tags (for example the tag `AI`) and in the panel under the stream: viewers should know that they talk to an AI, as Anthropic's Usage Policy and the EU AI Act (article 50) ask.
- **What goes to Claude.** Only an idea that passed the filter: at most 120 characters, no links, no spam, nothing outside the game (the program, Claude, the chat, the save, buying), none of *Words that are not allowed*, and a moderator can refuse it with `!no`. The chat votes; no single viewer steers Claude. Claude cannot write in the chat. A detour always runs on your own Claude API key (Anthropic's Commercial Terms); a Claude subscription through Claude Code is for your own use, not for a public stream.
- **Chaos coins are worth nothing.** They are free, cannot be bought, sold or paid out, and are not tied to bits, subs or channel points; the help in the chat and the overlay say so. Keep it that way: coins that cost or pay money would make the bets gambling.
- **Not Pokémon GO**, and no other online game where the bot plays against people: see [The phone in OBS](#the-phone-in-obs).

### Privacy of viewers

The stream keeps a little of its viewers, on your computer (in `UserSettings`):

| What | File | How long |
| --- | --- | --- |
| The Twitch name with its chaos coins, and the day it was last seen | `Twitch-coins.json` | Until 180 days after the last visit |
| The detours: the idea, who proposed it, how it went | `Twitch-hall-of-fame.json` | The last 1000 |

The ideas that win a vote go to Anthropic's API, so that Claude can play them. In the chat, `!privacy` tells a viewer this, and `!forgetme` (or `!vergeetmij`) removes the viewer's coins and replaces the name in the Hall of Fame with "a viewer". The log says that someone asked, without the name.

A text for the panel under the stream (Twitch: *Edit panels*), to copy:

> **Privacy.** This stream is played by an AI (Claude, by Anthropic), and the chat votes on what it does. The stream keeps your Twitch name with your chaos coins (until 180 days after your last visit) and with the detours you proposed (the Hall of Fame). Ideas that win a vote are sent to Anthropic so that Claude can play them. Type `!privacy` in the chat for this, and `!forgetme` to remove your coins and your name. Chaos coins are free and worth nothing.

## Without OBS (experimental)

OBS is heavy on a small computer. AIPlaysAll can send the game and its sound to Twitch itself, with the FFmpeg that Qt already brings along (no download, no OBS), and draws the overlay and the chat column on the picture as **Prepare everything** would in OBS:

1. On Twitch: *Creator Dashboard > Settings > Stream*, copy the **Primary Stream key**.
2. In AIPlaysAll: the **Twitch** logo, tab **Settings**, part **Stream without OBS**: paste the key, **Save** (it is encrypted for your Windows account, like the token) and **Test** (it connects to Twitch for a moment, without a picture).
3. Pick the quality (720p 30 fps is the default and lightest) and turn on **Start stream without OBS**. Now **Start stream** in the top bar streams without OBS; the same part of the panel has its own Start/Stop and shows how it goes (frames and kilobits a second, the encoder, picture and sound).

The picture is made H.264 on the graphics chip (Intel QuickSync, also NVIDIA or AMD) through Windows Media Foundation, else on the processor; the sound is the card's audio input. A lost connection is tried again every 5 seconds.

What is on the picture (options in the same part of the panel):

- **The game on the stream:** *Automatic* takes the capture card while it gives pictures and the phone (the Raspberry Pi of the setup) when it does not; or always one of them. The phone's picture and sound come from the agent on the Pi, the same pipeline its program uses; after 30 seconds of the card again the phone is closed.
- **Overlay of the chat's game:** the vote, the detour and its timer, Claude's thought, the bets and the shiny alarm, drawn like the page /overlay, while a program reads the chat. No program: no overlay.
- **Chat column:** the chat of the channel (tab Settings) on the right, with the overlay card at its top (over the oldest lines) and the game as high as the picture next to it. Black edges around the game (a GBA game in the middle of a 16:9 picture, a phone with bars) are cut off, so the game is as big as the space allows. The card's text is as big at 720p as at 1080p. AIPlaysAll reads the chat without an account; a message a moderator deletes, and the messages of a viewer who gets a timeout or ban, leave the column too.

The game itself stays YUV (NV12) all the way: only the parts of the overlay and the chat are drawn and laid on it. Not tried with Twitch, a real card or a phone yet: the program's own test encodes two seconds of a made-up picture with the overlay and the chat column to a file.

## Discord

The **Discord logo** in the top bar, beside OBS and Twitch, opens a panel with three tabs:

- **Channels**: a table of webhooks, one row per Discord channel, with the steps to make a webhook. Each row has its tags (a list with commas, such as `Programs, Story`); a message goes to every row that is on and shares one of its tags. **Send a test message** posts to every webhook that is on.
- **Status**: what you play, shown under your name in Discord (Rich Presence): the program by its own name, how it goes and the stream, with a button to Twitch while you are live. A story program shows its chapter, step, badges and resets; a stopped one keeps showing where it stopped. With two installations at once, one status shows both programs. Off until you switch it on; it needs the Discord app on the same computer. Tried with a real Discord on 11 December 2026.
- **Debug**: what was sent, and what Discord answered.

### The tags

| Tag | What the channel gets |
|---|---|
| **Notifs** | Every message below, and the other messages of Pokémon Automation's programs (a program finished, an error). For one channel that gets everything. |
| **Showcase** | Shinies, with a picture: from Pokémon Automation's hunts, the FRLG hunts, AutoStory and Level Trainer (its species, and whether it was caught), the Ruby, Sapphire and Emerald resets, and new shinies of Pokémon GO Auto play. |
| **Programs** | A message when any program ends (done, stopped or an error), with how long it ran and its counters. |
| **Story** | A message for each badge that AutoStory wins. |
| **Stuck** | A warning while a run seems stuck (nothing moved for 30 minutes, or back to its save 3 times in 30 minutes), with a ping, and a message when it moves again. *Pull request #487, not merged yet.* |
| **Stream** | The stream went live, or ended. |
| **AIPlays** | Each detour of the Twitch chat, and whether Claude made it in time. |
| **LiveHost** | Pokémon Automation's hosting programs (raids, Max Lair). |

A channel `#shiny` with only the tag `Showcase` gets only the shinies. The name of a channel goes in *Description*, not in *Tags*. Not merged yet either: the same Discord settings in every installation (pull request #494).

## When it does not work

Open the tab **Debug** of the panel and press **Test the connection**. Every failure says what to do. The most common ones:

| What it says | What to do |
|---|---|
| Nothing answers at 127.0.0.1:4455 | OBS is closed, or its WebSocket server is off (*Tools > WebSocket Server Settings*), or the port differs. |
| The password of OBS is wrong | *Show Connect Info* in OBS, copy the password and save it again in the OBS panel. |
| Something accepts the connection, but does not answer like OBS | The port belongs to another program; take OBS's port. |
| OBS does not finish the login | Restart OBS, or turn its WebSocket server off and on. (A login that takes more than 8 seconds now fails and names the step where it hung, instead of "Connecting to OBS..." forever.) |
| This OBS speaks another version | Update OBS to 28 or newer. |
| The token is wrong or expired, or not of the account | Make a new token (How to get a Twitch token) and save it. |
| The token lacks chat:read or chat:edit | Make a new token with both scopes. |
| The secure connection to Twitch failed | Check the date and time of the computer; an antivirus or proxy that looks into secure connections can cause it. |
| The overlay shows nothing in OBS | AIPlaysAll must run before OBS loads it; right-click the source, *Refresh cache of current page*. |

Still stuck? **Copy** on the tab Debug, and paste it in an [issue](https://github.com/MajorLOL/AIPlaysAll/issues).

## Where it is in the code

`SerialPrograms/Source/AIPlaysAll/`: `AIPlaysAll_Obs.h/.cpp` (the connection to OBS, the panel OBS, the connection tests), `AIPlaysAll_TwitchStream.h/.cpp` (the settings, the panel Twitch, the debug list), `AIPlaysAll_Twitch.h/.cpp` (chat rules, voting, coins), `AIPlaysAll_TwitchOverlay.h/.cpp` (the overlay pages), `AIPlaysAll_TwitchChannel.h/.cpp` (title, category, markers and clips through Twitch's API), `AIPlaysAll_PhoneFeed.h/.cpp` (the phone in OBS) and `AIPlaysAll_DirectStream.h/.cpp` with `AIPlaysAll_DirectStreamScene.h/.cpp` (the stream without OBS, and its overlay and chat column). Settings are saved in the settings folder as `AIPlaysAll-OBS.json` and `AIPlaysAll-Twitch.json`; the OBS password and the Twitch token in files of their own, encrypted.
