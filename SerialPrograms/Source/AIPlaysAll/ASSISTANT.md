# The AI in AIPlaysAll

The AI Assistant is a panel at the right of the window. To open it, type "AI Assistant" in "Say what you want" (at the left, or Ctrl+K); or type what you want to know there and choose "Let an AI do it: ...". It is a conversation with an AI (Claude, the AI model of Anthropic, GPT with a key of OpenAI or on your ChatGPT plan, nearly every other AI through OpenRouter, or a model on your own computer). It answers questions about the programs, and it builds or fixes a program in the source of this repository. Its changes never go to the branch the builds are made from: they go to a branch of their own, which you turn into a pull request. In the program "AI Plays", the AI plays the game itself.

**Status: experimental.** The connection follows Anthropic's and GitHub's documentation as of November 2026. Every build tests it against made-up answers (see "How it is tested" below), but the build machine has no key, so what the real services do shows only when someone with a key uses it. The AI has played FireRed on a real Switch with a Claude key, in the detours of the Twitch chat; most other games and consoles have not been tried with it yet, nor has a commit from the panel. If something does not work, the panel (or the program's log) shows what the API answered: that text is what to report.

## What you need

| | |
|---|---|
| **A Claude API key** (not needed with another AI: see [FEATURES.md](../../../docs/FEATURES.md#which-ai)) | From Anthropic's console: the panel links to [how to get one](https://platform.claude.com/docs/en/get-api-key). The API is billed by Anthropic on its own, per token; a subscription to the Claude apps is a different thing and does not pay for it. In the console: "Connect to the Claude API", then "Somewhere else" (the choice that makes a key), and in "Create API key" leave **Scope** on a workspace, as it comes ("Default workspace"): such a key works here as it is, and cannot be used to manage the account. The panel's first page walks through it in seven steps (account, credit, a workspace of its own, the key, copying it, "Test the key", a spend limit), each with a link to its page of the console; "Test the key" asks the API for the models the key can use (free) and keeps the key only when that works. |
| **A GitHub token** (only for changes) | Reading the source works without. To commit a change and to read why a build failed, the AI needs a fine-grained personal access token for this one repository with the permissions **Contents: Read and write** and **Actions: Read-only**. Make one at [github.com/settings/personal-access-tokens/new](https://github.com/settings/personal-access-tokens/new): "Only select repositories", this repository, those two permissions, nothing else. |

Enter both in the panel yourself: the key on its first page ("Connect an AI"), the token under "Settings". "Test the key" asks the API which models the key can use, and costs nothing.

**A key that was not made for one workspace** (another choice under Scope) is not enough by itself: the API wants to be told with each request which workspace to use, and answers "This API key is not scoped to a workspace..." otherwise. For such a key, enter the workspace's ID under "Settings" in the panel ("Workspace ID": it starts with `wrkspc_`, and the console's page [Workspaces](https://platform.claude.com/settings/workspaces) shows it). Leave that box empty for a key of one workspace. The ID is not a secret: it is kept with the panel's other settings.

## Where the key and the token are kept

In `UserSettings/AIPlaysAll-Assistant-Keys.json`, encrypted with your Windows account (the Windows data protection API): another account or another computer cannot read them. They are never written to the settings file or the log, and the AI itself never gets to see them. While the program runs they are in its memory.

Copying `UserSettings` to the folder of a newer build keeps them. Copied to another computer or account, they cannot be read: the panel then asks for them again.

"Forget the key" under "Settings" removes the key from the file.

## Asking about a program

The AI does not get the whole program with every question. It looks up what it needs with tools, and the panel shows each lookup as a line:

| Tool | What it reads | Network |
|---|---|---|
| `list_programs` | The games and their programs, with what each does. | none |
| `get_open_program` | The program that is open and its options as they are set. Options that look private (a token, a webhook address) are left out. | none |
| `read_log` | The last lines of the program's log: 80, or as many as the AI asks for up to 400, or only the lines with a word. | none |
| `run_self_test` | The self-test of the setup (`AIPlaysAll_Checkup.h`): each part OK, worth a look, FAILED or skipped, with what to do; or, with `last`, the report of the last run (that of the start). It presses and taps nothing and changes no setting. | the Claude API (a free list of the models) and github.com (the newest build), when a key is set or the build has a number; the phone on USB |
| `look_at_game` | A picture of what a console of the open program shows now: the whole screen (800 pixels wide) or a part of it at twice the detail (top, bottom, left, right, center, a corner), from the console you name when the program has several. It is the video the program itself gets, so a phone shows the phone. It says what a program is stuck on, which screen of the game it is in, or that the video is wrong. The AI is told that a picture costs tokens in every later request, and to ask for one only when the log and the code do not answer. With no program open, or one without a video, the answer is the reason why there is no picture. | none (the picture goes to the AI) |
| `find_files`, `read_file`, `outline_file`, `search_text` | The source, as it is on GitHub: at most 400 lines of a file at a time, the outline of a file, or the lines that match in a folder. | GitHub |
| `branch_status`, `branches` | A `claude/...` branch: how it differs from the base branch, its pull request, and its last build with the compiler's errors. | GitHub |

With every message goes one line that says which program is open and whether it runs. Nothing else is sent by itself, and nothing at all before an AI is connected.

## Having a program built or fixed

1. Say what to build or fix. The AI reads the code around it and makes the change with `edit_file` or `write_file`. At this point the change exists only in the conversation: nothing is written anywhere.
2. The AI asks to commit: a card "Commit to claude/..." with **Commit**, **View changes** and **Not now**. "View changes" shows every line that goes out and comes in.
3. **Commit** puts the change on the branch `claude/<topic>` of the repository, made from the newest base branch (`main`). The card that follows has **Open pull request**: it opens GitHub's page for a new pull request in your browser. Check that it says `base: main` of this repository, and create it there.
4. The pull request is built and tested like every build (about 20 minutes, longer for a change in a file that many others include). Ask the AI whether it passed: it reads the result and, if the build failed, the compiler's errors, and fixes them with a further commit on the same branch.
5. Merge the pull request on GitHub. The push to `main` makes and publishes the next build.

What the program holds to, whatever the AI asks for:

- Commits go only to branches named `claude/...`, never to `main` or any other branch, and never with force. The AI cannot merge and cannot create the pull request.
- Nothing is committed without your click on **Commit**.
- It does not change the workflows (`.github/`), third-party code, the resources (`Packages/`), pictures and other files that are not text, or the generated data of the FRLG Auto Story.
- A file that changed on GitHub after the AI read it is not overwritten: the AI is told to read it again.
- If the base branch has moved on, it is merged into the `claude/...` branch first; if that conflicts, nothing is committed and the AI says so.
- At most 40 files in a commit, and a new source file has to be in `SerialPrograms/cmake/SourceFiles.cmake`.

The AI cannot compile or run anything, on your computer or elsewhere: the pull request's build is the first time a change meets the compiler. It can be wrong. Read the changes before you commit them, and treat a new program as untested until it has run on a console.

## Letting the AI play

The program "AI Plays" lets an AI play toward a goal you write down, in any language: something no program exists for. It is in the list of every game, in the section "AI", and the list **Other Games** has it for a game without a list of its own: there the AI finds out from the screen which game it is, or you tell it under "About the game". It uses the key of the panel. Write the goal in the program's options and start it like any other program.

The AI does not watch the video. It gets tools, and the program runs each call on the console. In every game:

| Tool | What the program does |
|---|---|
| `look` | Sends a picture of the screen, or of a part of it (top, bottom, left, right, center, a corner) at twice the detail. |
| `read_text` | Sends the text on the screen, or in a part of it, as the program reads it (the OCR of the other programs). |
| `press` | Presses buttons one after the other, up to 20 in one call. |
| `hold` | Holds buttons and sticks together for a time: walking and the camera in a 3D game, a button held to run. |
| `mash` | Presses one button again and again for some seconds: long texts. |
| `wait` | Waits for a time, until the picture is still (a loading screen, a scene that plays by itself), or until it changes. |
| `save_game` | Saves with the routine of the game's other programs. Only in Sword and Shield, Brilliant Diamond and Shining Pearl, Legends: Arceus, Scarlet and Violet and Legends: Z-A, and only when you allow saving. |
| `note`, `done` | Writes a note down for itself; ends the session. |

Every result ends with what the program sees by itself: how much of the picture changed through the action, and whether it still moves ("Screen: 21% of the picture differs from before the action; still now."). That tells whether a press did anything, for a few tokens. A picture or the text can also be asked for with an action, so that seeing what a press did needs no call of its own.

An AI that is stuck tends to do the same again. So the program remembers which actions left which screen as it was: the third time the same action does that, and after five actions in a row that did, the result says so and lists what was tried there. It is still known when the conversation starts over, and when the player comes back to that screen. A touch (Android, Vita, 3DS, Wii U) counts at the next picture. Where something moves by itself (water, grass, a blinking arrow) it mostly says nothing, and of several touches between two pictures, or while the picture stands still, never. When the screen is another one at the next call (what an action did came late), that action is taken off the list again; its own result may have named it already.

What the AI says with a call ("The door is locked, so I look for the key.") is in the program's log and over the video. Sonnet, Opus and Fable give their longer remarks as a note between two calls; Anthropic's API sends a short summary of it, because the program asks for that. Their thinking itself is not shown.

In **FireRed and LeafGreen** the tools are those of the Auto Story instead (the table below), and every result says what its detectors find on the screen: a text box and its text, a YES/NO question, a battle, the start menu.

In **Legends: Z-A, Sword and Shield, Brilliant Diamond and Shining Pearl, Legends: Arceus, and Scarlet and Violet** the program's own detectors for the screen also have a say: when they recognize a menu, a dialog box, a battle or another screen that they know, the result says so after the Screen line: "Screen: still now. The program sees: the main menu." The AI is told what that is worth. It is a hint beside the picture, not instead of it: a result without it does not say that nothing of the kind is on the screen, and a detector can be wrong. Ruby, Sapphire and Emerald have such readers too, but those were held to drawn screens only. The other games are not covered yet. Which screens of each game: [the roadmap, section 8](../../../docs/roadmap/08-claude-in-the-program.md).

| Tool | What the program does |
|---|---|
| `look` | Sends a picture of the game. |
| `press` | Presses buttons (A, B, START, SELECT, L, R and the four directions), up to 20 in one call. |
| `walk` | Walks up to 20 steps one way, each step checked on the video. A battle that starts on the way is fought to its end. |
| `battle` | Fights the battle on the screen to its end the way the Auto Story does (the move that does the most damage, new moves learned when they are better), or runs from a wild one. |
| `advance_text` | Gets through text and scenes until the player can move again. |
| `close_menus` | Closes menus and text until the player stands free. |
| `heal_at_nurse` | In a Pokémon Center: up to the nurse, and the party healed. |
| `use_hm` | Uses CUT, SURF, STRENGTH, ROCK SMASH or WATERFALL on what is in the way next to the player, or FLASH in a dark cave: faces it, reads the question and says YES. When it does not work out, the result says what the game said and which badge the move needs. |
| `teach_hm` | Teaches an HM from the TM Case. A Pokémon that knows four moves keeps them until the AI names the one to replace. In a detour of the Twitch chat and a rescue of the Auto Story no Pokémon learns a move. |
| `fly_to` | Flies to a place of Kanto the player has been to. |
| `elevator` | Rides an elevator to a floor and walks out: Silph Co., the Rocket Hideout, the Celadon Department Store, the Trainer Tower (down only: the game does nothing on its ROOFTOP). |
| `push_boulder` | Pushes a boulder tile by tile, with STRENGTH first where it is not on yet. Stops when it does not go any further or falls into a hole, and says where the player stands. |
| `save_game` | Saves the game. Only there when you allow saving. |
| `wait`, `note`, `done` | Waits; writes a note down for itself; ends the session. |

Other games have tools of their own on top of the first table: Sword and Shield, Brilliant Diamond and Shining Pearl, Legends: Arceus, Scarlet and Violet, Legends: Z-A, and Ruby, Sapphire and Emerald (`fight`, `catch_pokemon`, `next_text`, `close_menus`, and each game its own way to heal and to get somewhere), the Game Boy games that the program reads from the memory of the built-in mGBA, Suika Game (`drop_at`) and Balatro (`score_hand`). The files of each are under [For developers](#for-developers).

What each list's AI Plays tells the AI: the name of its game and its main controls, as far as they are certain (the AI is told to go by the buttons the screen shows). Let's Go, Pikachu! and Let's Go, Eevee! are played with their single right Joy-Con; catching there takes a throwing motion, which the program cannot make. In Other Games, the AI is told that the program does not know the game, unless you pick one under "Game": games without programs of their own, such as Octopath Traveler 0 and Mario Kart 8 Deluxe, have no tile on the page with the games and are a choice there.

What keeps a session cheap:

- Text instead of pictures: the line about the screen after every action, and `read_text` for dialogs and menus. A picture of the whole screen is 640 x 360 unless you choose another size (about 299 tokens), packed as a JPEG. In FireRed and LeafGreen it is the game's own 240 x 160 pixels doubled (about 216 tokens), and the program's own reading of the screen comes with every result.
- One call for many presses, a held stick, a mashed button, a wait for the end of a loading screen. In FireRed and LeafGreen the Auto Story's routines do a whole battle or scene for one call, without a token in between.
- The smallest model, Claude Haiku 5.5, is the default.
- A conversation that has grown to 40,000 tokens, or to 3 MB of pictures, is started over with the AI's own notes, the last six actions and what was tried on this screen without a change, so that the AI does not read the whole past of a long session again with every request.

What keeps the wait short: Anthropic's API keeps the conversation for a few minutes (a [message thread](https://platform.claude.com/docs/en/build-with-claude/message-threads), a beta of the API), so a request sends only what is new, the last result with its picture, and not all the earlier pictures once more. For a conversation with 3 MB of pictures that is about 1.6 seconds per action on a line that uploads 20 Mbit per second (arithmetic, not a measurement). The API keeps it in memory, encrypted, and deletes it at most an hour after the last request. When it no longer has the conversation, the program sends all of it once more by itself. The line in the log after every ten actions says how much was sent. The AI Assistant works the same way; a local model gets the whole conversation each time.

What keeps it from going in circles: the program tells the AI when an action changed nothing for the third time, when it makes the same round for the third time (in and out of a door, a menu open and shut), and, in FireRed and LeafGreen, when it walks up to the same place for the third time without anything new in between. It says what the AI did from there and what it did not try yet. In FireRed and LeafGreen it also says when it is time to heal: it reads the HP bar in every battle and counts the attacks that are left. And one call gets the AI everything a person says there, page by page.

When the AI says that the goal is reached, the program asks it to check that first: it gets the goal word for word and a picture of the screen, and says it once more or goes on (three times at most in a session; it costs one more request). A session that ends without its goal is not "Done" under **Runs** but "Goal not reached", with the reason, and the message to Discord says so too.

It ends when the AI says it is done, after the number of actions you set (100 unless you change it), at the estimated cost you set ($0.50 unless you change it), or when you stop the program. By the prices below, a hundred actions come to a few cents with the smallest model and to some tens of cents with Sonnet 5.6. That is arithmetic, not a measurement.

What to expect: it is slow next to a program made for one task, since every decision is a request to the AI, and it can lose its way. From a picture a model does not always tell where things are, and in a 3D game walking somewhere with held sticks takes many small steps and looks; the smallest model is the weakest at that. What the program reads from the screen can be wrong too, which is why the AI can ask for the picture. The text reader (the tool `read_text`) reads English unless you set "Language of the text" (Japanese, Spanish, French, German, Italian, Korean and Chinese are there), and the AI is told which language the game is in; the routines of the Auto Story for FireRed and LeafGreen read English and Spanish.

Saving is off unless you allow it: the AI is told not to save and has no tool for it, and in FireRed and LeafGreen the program does not press A while the game asks whether to save. The AI still presses the buttons, so this cannot rule a save out altogether, and **many games save by themselves** (Scarlet and Violet, Legends: Arceus and Tears of the Kingdom among them): what the AI does there can be final. Save the game yourself before you start the program, or back it up, where that matters. HOME, which leaves the game for the console's menu, is not pressed unless you allow that.

## Playing with an AI program of your own, without a key

An API is billed per token, and a subscription to the Claude apps does not pay for it. If you have an AI program that works on your subscription, such as Claude Code or Codex, it can do the playing instead: in every AI Plays (FireRed and LeafGreen too) set **Who plays** to "Another AI program (such as Claude Code or Codex)". The program then starts a small server on this computer (MCP, the Model Context Protocol), offers the game's tools to it (the tools in the tables above, and `done`, but not `note`: such a program has its own memory), and does what it calls. It asks nobody and needs no key; the goal is the one you give that AI program in its own conversation, not the one in the options.

1. Start the program. Its log says that it listens, and where the file `AIPlaysAll-Mcp-Connect.txt` is (in the settings folder, `UserSettings`). The file says how to add the server to your AI program, once. (After another port or a new token: take the old one out first.) The token is in the file and not in the log, which people post when they ask for help.
   - **Claude Code:** one command, `claude mcp add --scope user --transport http aiplaysall http://127.0.0.1:28417/mcp --header "Authorization: Bearer <token>"`. `--scope user` is for every folder; without it Claude Code knows the server only in the folder you were in.
   - **Codex** (in the ChatGPT desktop app, in the terminal and in your editor): a few lines at the end of `.codex/config.toml` in your user folder, with a time limit of half an hour for a call. Codex's own limit is a minute, and a battle can take longer.
   - **Google Antigravity:** one command, `agy mcp add` (written from Google's documentation, not tried).
   - **Another one:** any program that can use an MCP server over HTTP should work the same way. The file has the address and the header to fill in.
2. Start your AI program and tell it what to do: "Use the aiplaysall tools to play the game on the screen: ...". It asks before it uses a tool; allow the tools of aiplaysall, or every press waits for you. The tools that only look (`look` and `read_text`) are marked as such, so a program that only asks before something changes does not ask for those.
3. It ends when your AI program calls `done`, after the number of actions you set (your AI program may then still call `done`, within two minutes), after the minutes without a call you set (30 unless you change it, counted from the end of the last call), or when you stop the program. Start the program again for another goal.

Who can use the server: only this computer, and only with the token. The server listens on 127.0.0.1, and every request must carry the token as a bearer token and a Host and Origin of this computer, so a web page in your browser cannot use it either. The token is made once, at random, and kept encrypted like the key; to make a new one, delete `AIPlaysAll-Mcp-Token.json`, start the program again and add the server to your AI program again. A program that runs as you can read the token from the settings of your AI program, where you put it: the same as any key on your computer.

What is sent where: the pictures of the game and the text the program reads go to whatever AI your program is set to use (Anthropic for Claude Code, OpenAI for Codex), not from this program. What the session costs counts against your subscription's limits; the program shows no cost for it, and the limit on actions is the one that holds.

What to know: the server follows the MCP specification for Streamable HTTP as far as a program that answers calls needs it (no sessions, no GET). A call that takes more than ten seconds is answered as a stream, in which the server says every ten seconds that it still runs: without that, Claude Code gives up after a minute. A call that your AI program cancels before it began is not done any more; one that runs goes on to its end. Closing the connection of a call counts as cancelling it (the specification says it should not; but nobody would hear what came of the call, and an AI program that tries again would press everything twice). It has been tried with Claude Code's `claude mcp add` and `claude mcp list` (connected with the right token, refused with a wrong one), with the official MCP SDK for Python as a client, and with the real Codex 0.180.0 and Gemini CLI 0.74.1 (25 December 2026: both listed the tools, looked and pressed, and sent the picture on; Codex looked without asking and asked before a press; the model they asked was made up). Every build runs a whole session through a real socket on a made-up console. It has **not** been tried with an AI program that is signed in to a subscription, with Antigravity, with a console, or with a game.

## What it costs

Claude's use is counted in tokens (about four characters each) and billed by Anthropic; a model at OpenAI costs its price of December 2026 (shown under it), GPT on your ChatGPT plan counts toward that plan and costs nothing on top of it, a model at OpenRouter what OpenRouter says of each answer (or else its listed price), and a model on your own computer costs nothing. Under the box you write in, the panel shows what the conversation used so far and what that costs at the public prices this build knows (December 2026, per million tokens of input / output):

| Model | Price | For |
|---|---|---|
| Claude Sonnet 5.6 (default) | $2 / $10 | Questions and most changes. |
| Claude Opus 5.6 | $4 / $20 | A hard bug or a larger design. |
| Claude Haiku 5.5 | $0.10 / $0.50 | Quick questions. |
| Claude Fable 5.2 | $8 / $40 | The most capable, at the highest price. |

The amount is an estimate: Anthropic's invoice is what counts, and prices change. What keeps it low:

- The lookups above happen on your computer and through GitHub; only what the AI asked for is sent on.
- The instructions and the earlier part of a conversation are read from Anthropic's cache at a fraction of the price, as long as the conversation goes on within a few minutes.
- The AI reads the whole conversation again with every message. **New chat** starts a small one: use it for a new subject.
- "Ask before a conversation costs more than" (under "Settings", $1 unless you change it) stops and asks before going on.
- "Effort" (under "Settings") sets how much the model thinks and looks up before it answers.
- "The most the AI may cost per day" and "per month" (under "Settings", no limit unless you set one) hold for every request of the program together: the chat, AI Plays and the AI's watch, across conversations, sessions and restarts. What each request cost is added to a small file in the settings folder (`AIPlaysAll-Assistant-Spending.json`, one amount per day); once today's or this month's amount reaches its limit, nothing more is sent and the panel or the program says why. The panel shows what was spent today and this month. A version of Claude or of GPT whose price the program does not know counts at the price of its line. A model at OpenRouter counts at what it cost there, and a model at another address on the internet at the price you fill in next to it ("AI services"). GPT on your ChatGPT plan does not count: the plan has limits of its own, and these do not stop it. The idea is from dayfine's lab (`lab/scripts/lab_claude.py` on the `agents` branch of github.com/dayfine/Arduino-Source), which keeps its AI to $4 a day and $120 a month.

Set a spending limit in Anthropic's console as well: that one holds whatever this program does.

## The AI's watch over a long run

A program that runs for hours can go on pressing buttons at a screen that is no longer the game: the capture card lost its picture, the console is in its HOME menu, an error message is up. "The AI looks at a running program" (under "Settings", never unless you choose 5, 15, 30 or 60 minutes) sends one picture of the console of the open program to the AI (Claude Haiku, or the AI that plays under "AI services") that often, while the program runs. It answers in one word: the game, no picture, the console's own menu, an error, or something else. When it is not the game, a second picture goes half a minute later (a fade to black between two screens is no problem). Only when that one is not the game either do the log (in red) and the panel say so; when the game is back, they say that too. Nothing is pressed and the program is not stopped. With Claude Haiku a look costs about $0.002; it counts towards the limits per day and per month. A program without a console's video (the phone) is not looked at. The idea is dayfine's night check (`lab/scripts/watchdog_shot.py`, same branch). Experimental: it has not watched a real console yet.

## What is sent where

- **To Anthropic** (with another AI under "AI services": to OpenAI, to OpenRouter and who runs that model, or to the address of your own model, instead)**:** what you write, the line about the open program, and what the tools returned (lines of the log, the open program's options, parts of the source). From the chat, when the AI asks for it with `look_at_game`: a picture of the game, as a JPEG. From AI Plays: the goal and what you wrote about the game, what the program read from the screen, and the pictures of the game the AI asked for. The log can have the name of your Windows account in a path. How Anthropic handles what the API receives is in its own terms.
- **To an AI program of your own (when it plays):** the tools' results, pictures of the game included, on a connection to 127.0.0.1 that only this computer can make. What it sends on is its own doing, not this program's.
- **To GitHub:** the requests to read the repository and, with your token, the commits. A commit is public, like the repository.
- **Nowhere else.** Nothing of a conversation goes to Pokemon Automation or to anyone else, and this fork's builds send no error reports.

## How it is tested

`AIPlaysAll --ui-screenshots <folder>`, which every build runs on the build machine, also

- holds a conversation with a made-up AI and a made-up GitHub behind the same connection the real ones use (a question that reads the log and the source, then a change that ends in a commit), and checks that the change is on a branch `claude/...` and the base branch is as it was;
- checks the parts that need no connection: reading the API's stream (cut into pieces, with thinking blocks, notes between two calls and errors), what a request asks for and what happens when the API does not take it, the prices, the headers of a request with and without a workspace ID and what the panel says when the API misses one, the line ends and byte order mark of changed files, the errors of a build's log, and that the file with the keys is encrypted and comes back after a new start;
- lets a made-up API keep conversations by the rules Anthropic documents, and checks that each request sends only what is new, also after an answer that broke off, with another model, or when the API has lost the conversation or keeps none;
- checks that the build can make secure connections at all;
- checks the picture the chat gets when it looks at the game (the parts of the screen by name, the right part of a frame of four colours in each, the size, JPEG), and asks the tool `look_at_game` with the real hook of the window: it gives a picture or says why there is none, and refuses a part that does not exist;
- plays three turns from a thread of its own, as AI Plays does (a look with its picture, a press, the end);
- plays a whole session of the AI Plays of every list on a console that is made up for the test (a look as a JPEG, presses with the text read after them, a stick held, a note, done), and checks what the program says about the screen after each action;
- checks that every tool of AI Plays has a schema the API takes: those of FireRed and LeafGreen, and those of every other list with its controller, with and without saving and HOME, and what an AI program of your own is told in each (and what it is told of the readers, in the games that have them);
- checks that what the detectors of a game recognize ends the result, and only then;
- checks that a goal that is reached is checked first, with the goal and a picture in the request, and that what the AI says last is what counts;
- checks the server that an AI program of your own plays through: the protocol (the handshake, the tools, a call with a picture, errors, batches, a call that takes time), the HTTP side (what is read from a socket, and what is refused: another host, a web page's origin, a missing or wrong token, another path or method), and the token and the file that tells how to connect; and plays a session of the game of the test through a real socket of this computer, with a client that is made up (the refusals first, then the handshake, a look as a JPEG, a press, a hold, done, and the port closed afterwards).

It uses no key and sends nothing. The pictures `night-blue-claude-*.png` of the run (in its artifact on GitHub) show the panel and the pages of AI Plays (of FireRed and LeafGreen, and of Other Games) as that build draws them.

## For developers

The code is in [Assistant](Assistant):

| File | What it is |
|---|---|
| `Assistant_Http` | A request and its answer, behind an interface that the tests replace. |
| `Assistant_Claude` | The Messages API: the request, the stream of the answer, retries, prices. |
| `Assistant_Models` | The Claude models that the program knows: their ids, names and prices. A new model goes here. |
| `Assistant_AiService`, `Assistant_OpenAi`, `Assistant_OpenRouter` | The other AI services: what is known of a model, a request and an answer of OpenAI's Responses API as the Messages API has them, OpenRouter's list and signing in. |
| `Assistant_ChatGpt`, `Assistant_BrowserLogin` | GPT on the user's ChatGPT plan: signing in, the tokens (each lasts an hour, and each renews once), what the plan does not take in a request; and what signing in with the browser has in common. What viewers start (`AiUse::VIEWERS`) does not go there. |
| `Assistant_Tools`, `Assistant_Agent` | A tool, and the loop of a conversation: the AI asks for tools, they run, their results go back. |
| `Assistant_GitHub`, `Assistant_Workspace` | The repository: reading, the changes of a conversation, the commit to a `claude/...` branch, the state of a branch and its build. |
| `Assistant_ChatTools` | The tools of the chat. A new tool is one more entry here. |
| `Assistant_Service` | What ties them together, and the AI's instructions. |
| `Assistant_Settings` | The file with the keys and the settings of the panel. |
| `Assistant_Panel` | The panel. |
| `Assistant_Play` | For a program in which the AI plays: the program waits in its own thread for the AI's next call, runs it, and hands back what came of it. No Qt in its header. |
| `Assistant_Mcp`, `Assistant_McpServer` | The server that an AI program of your own plays through, and what lies between it and the program that plays. |
| `Assistant_Place` | Where what the program asks of its AI goes (Anthropic, your own network, elsewhere), for the texts that say so. |
| `Assistant_SelfTest` | The made-up AI and GitHub, and the checks of every build. |
| `Assistant_Budget` | The limits per day and per month: the ledger of what each day cost, and the refusal. |
| `Assistant_Watch` | The AI's watch over a running program: the look, the AI's answer, the second look and the report. |

AI Plays is in [ClaudePlays](ClaudePlays), on top of `Assistant_Play`:

| File | What it is |
|---|---|
| `ClaudePlays_Engine` | The session every game shares: the goal and the tools go to the AI, each call is run, the AI's notes and the last actions are kept, the conversation is started over when it has grown, the limits on actions and cost. A game brings its tools (`Game`), a program its log and numbers (`Host`). |
| `ClaudePlays_AnyGame` | The tools for a game without routines of its own (look, read_text, press, hold, mash, wait), on a console behind an interface (`PlayConsole`), so that they run in a test without one. How two pictures are told apart is here too. |
| `ClaudePlays_Tries` | What was tried and changed nothing: when the AI is told, and which screens it is remembered of. |
| `ClaudePlays_Rounds` | What works every time and leads nowhere: the same round of actions, and the same place again and again. |
| `ClaudePlays_Ending` | A session that ended without its goal, for Runs and the notification. |
| `ClaudePlays_Games` | What each list's AI Plays tells the AI about its game. A new game is one more entry. |
| `ClaudePlays_Program` | The program itself, the console with a Pro Controller and with a Joy-Con, the games' own save routines, and the list Other Games. |
| `ClaudePlays_Consoles`, `ClaudePlays_Calibrate`, `ClaudePlays_Measure` | What differs from console to console (buttons, timing, touch), and measuring the timing of one. |
| `ClaudePlays_External` | "Who plays": an AI program of your own instead of the program's AI. |
| `ClaudePlays_Sees` | What the program's own readers see on the screen of a game. |
| `ClaudePlays_KnownGames` | What the AI is told of well-known games of the other consoles. |
| `ClaudePlays_GameRules`, `ClaudePlays_Challenge` | What the AI may not do in a game, checked on the screen before it presses A, and challenge rules such as a Nuzlocke. |
| `ClaudePlays_Orders`, `ClaudePlays_Takeover`, `ClaudePlays_KeyboardTakeover` | Playing along: telling the AI something, and taking over the controller or the keyboard. |
| `ClaudePlays_Emulator`, `ClaudePlays_EasyStart`, `ClaudePlays_DualScreen` | A console that is an emulator, the button that starts a Game Boy game, and a game with two screens in a window. |
| `ClaudePlays_Expert`, `ClaudePlays_ScreenExperts` | What the program knows of one game by itself: of the games it reads from memory ([GameBoy](ClaudePlays/GameBoy)), and of those it only sees (`ClaudePlays_Suika`, `ClaudePlays_BalatroScore`). |
| `ClaudePlays_SwordShield`, `_BrilliantDiamond`, `_LegendsArceus`, `_ScarletViolet`, `_LegendsZA`, `_RubySapphireEmerald`, `_LetsGo` | The tools of that game, or what the AI is told of it. What they share: `ClaudePlays_RoutineHelp`, `ClaudePlays_TilePath`, `ClaudePlays_BattleBrain`. |
| `ClaudePlays_Trials`, `ClaudePlays_TrialsTable` | AI Comparison: several AIs play the same tasks ([how](../../../mGBA/README.md#ai-comparison-which-ai-plays-best)). |

`VideoGames/PokemonFRLG/Programs/ClaudePlays` is the AI Plays of FireRed and LeafGreen: the same session, with the Auto Story's routines as its tools. `PokemonFRLG_ClaudeRoutines` has those for HMs, Fly, elevators and boulders, which look at the screen for where they are instead of following the Auto Story's route (in the English and the Spanish game; the elevator in every language); `PokemonFRLG_ClaudeElevator.h` reads an elevator (where the player stands, the list of floors) from the picture. `PokemonFRLG_ClaudeAdvice` there says when to heal and knows the texts that were heard before, `PokemonFRLG_ClaudeBattle` works out the best move on mGBA, `PokemonFRLG_ClaudeRules` and `PokemonFRLG_ClaudeChallenge` keep the rules, and `PokemonFRLG_AiComparison` and `PokemonFRLG_AiTrials` are the program AI Comparison; `PokemonFRLG_AutoStorySceneText` makes one text of the pages of a conversation.

Everything runs in the thread of the interface, on Qt's event loop: a request never blocks it. (A program in which the AI plays runs in its own thread, like every program, and reaches the conversation through `Assistant_Play`.) The instructions and the list of tools stay the same for a whole conversation and its earlier messages are never changed, which keeps Anthropic's cache valid and is what the API asks for when the model thinks between tool calls.
