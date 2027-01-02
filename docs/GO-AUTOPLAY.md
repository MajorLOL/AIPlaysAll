# Pokémon GO Auto play

Auto play plays Pokémon GO on an Android phone by itself: it spins PokéStops, catches Pokémon, opens and sends gifts, battles Team GO Rocket, claims the GO Pass rewards (and catches a reward Pokémon), puts an egg in a free incubator and keeps the bag from filling up, and with *Every Pokémon GO app* it does all that for each Pokémon GO app on the phone, one after the other, every day. It is **experimental**: it has only run on a Galaxy Z Fold3 for long.

Use a spare account. Automating Pokémon GO is against Niantic's Terms of Service, and an account can be banned for it. GO Battle League is played against real people: never show it on a stream.

Every step of a run, with the log lines and the pictures it saves: [the steps](GO-AUTOPLAY-STEPS.md).

## What you need

- An Android phone with Pokémon GO, plugged into this computer by a USB cable that carries data, with USB debugging on.
- The setup for it: choose **Android phone** as the console in the setup (it opens at the first start; later: **Devices**, **New console**) and allow USB debugging on the phone; AIPlaysAll downloads adb the first time.
- Tesseract OCR on this computer, to read the text on the screens. **Settings**, **About AIPlaysAll**, *Run the self-test* checks it.

## Starting it

1. Under **Games**, open Pokémon GO and choose **Auto play**.
2. Set the options (below). They are kept for next time.
3. Put Pokémon GO on the map, or let the program start it.
4. Press **Start**. The phone is shown live in the big picture: a click on it is a tap, a drag a swipe, so you can help it by hand.

Press **Stop** to stop. Pokémon GO is closed on the phone too; a catch or a fight that is going on is not finished.

**Who plays.** AIPlaysAll looks at the phone and decides on this computer, and gets the picture and gives the taps over USB.

## What it does, in order

1. **The teams, then the battles.** With *Keep the teams up to date* on, the weekly round comes first when it is due (the leagues, a scan of your Pokémon, the best team of each league). The best three of each league that can fight now, without a power-up, are then saved in the game as a battle party named AIPlaysAll, so the battles fight with it. When the league does not take a Pokémon of the party (a cup with only some types), the bot chooses another one from the list. Then **the battles** (only with *GO Battle League* on). Each app fights its own GO Battle League battles at the start of its turn, as many as *Battles*, with the team made from its own Pokémon; the app under *Pokémon GO app* is played first. In a fight the bot changes its Pokémon by itself when the one on the field loses and another one does clearly better, at the start and later. When the BATTLE button is grey, today's battles of that app are done.
2. **Starting the app.** Pokémon GO is closed and started again. News cards, the safety notice and the Weekly Challenge screen are closed until the map is there.
3. **On the first map of the app**, before anything else:
   1. **GO Pass rewards**, when *GO Pass* is on and the quest button is gold (this can also come later); the research of the day is claimed then too. A reward that is a Pokémon is met with START ENCOUNTER and caught.
   2. **The bag.** The main menu shows whether the bag is full. A full bag is cleaned up first, down to the numbers you set (it never throws everything away). With the battles on, this comes before the battles.
   3. **The gifts.** The friend list: gifts are opened and sent. With a pattern of *Vivillon* chosen, the postcards from the countries that give it are pinned first (experimental).
4. **The map**, until the time is up:
   - **Team GO Rocket** at a stop in view comes first (with that option on). See [the best three against Team GO Rocket](#the-best-three-against-team-go-rocket).
   - **A Pokémon** in view is caught.
   - **A PokéStop** in view is spun.
   - **Nothing** in view: the camera is turned to look around.
   - **Eggs**, every 30 minutes: the egg with the fewest km goes into a free incubator. An incubator that costs PokéCoins is never used. An egg that hatches on the way is tapped through.
5. **The next app.** When the time of the run (*Stop after*) is up, a catch that is going on is finished, the game is closed, and the next app starts at step 2. After the last app the run waits for the next *Daily start*.
   - **Special Pokémon** (experimental): when a Discord channel has the tag *Showcase* (**Together**, the tab *News*) and the app caught something, the storage is searched for `shiny,4*&age0` before the game closes: the shinies and the 100% ones of the last day. One that was not told before goes to that channel with the picture of the search, its name and its CP. XXL and XXS ones can be told too (off by default), and each of the four can be switched off. Only what fits on the first screen of the search is read.

Without *Every Pokémon GO app*, only the app that is open is played (step 3 and 4), for as long as the program runs, and the gifts come round once an hour.

Things that can come in between: a full Pokémon storage (catching pauses), pop-ups (closed), too much heat (a pause) and a screen it does not get away from (the game is started again). [The steps](GO-AUTOPLAY-STEPS.md) has all of them.

## The best three against Team GO Rocket

Experimental: tried on a pretend game and on pictures of a phone, not in a real battle yet. The game itself puts three strong Pokémon in the party, without looking at who stands there. With *choose the best three of my own Pokémon* on, the bot does look:

1. What a Grunt says tells the type of its Pokémon (the game must be in English). Cliff, Arlo, Sierra and Giovanni are known by their name, or by what they say.
2. [LeekDuck](https://leekduck.com/rocket-lineups) keeps a list of the Pokémon that each of them can use. The program reads it when a battle needs it, at most once a day, and keeps the last copy for when there is no internet.
3. The bot plays every line-up out against your own Pokémon and picks the three that win most. How strong a Pokémon of Team GO Rocket is, the game does not tell, so that is an estimate.
4. When those do clearly better than the party on the screen, it searches them in the list by name and CP and puts them in. If one cannot be found, or time runs out, the party on the screen fights.

For this it needs to know your Pokémon: run **Your Pokémon and teams** once, or leave *Keep the teams up to date* on. Without a scan nothing changes and the recommended party fights. A Pokémon with less than half of its HP is left out for 12 hours, or until the bot gave it a Max Revive.

The log says `rocket: this is ...` and `rocket: better against ...`, with the three it chose.

### Revives after a lost battle

Experimental: the list of the Revives was seen on a phone and three were given by hand there (29 December 2026); the bot has done it on a pretend game only. The three that lost have no HP, and the game does not heal them. With *after a lost battle, give the Pokémon of my party a Max Revive* on, the bot goes into the bag at the next look at the map and gives each of the three one Max Revive, or a Revive (half of the HP) when there is no Max Revive.

- It knows them by the CP that it read before the battle, and by nothing else. It never taps *REVIVE ALL*, and it does not guess: one whose CP is not read is skipped, and after a tap of which it is not clear what it did there are no more taps in that go.
- When more Pokémon without HP on the screen have the same CP than fought with it, none of them gets one: which of them fought is not seen.
- Pokémon that faint in a battle that was won get none. (A battle in the GO Battle League costs no HP.)
- It tries twice at most for each lost battle. It also uses them when fewer are left than the number under *What a clean-up keeps*. With 0 there a clean-up throws them away, and there are none to give.

The log says `revive: CP ... got a Max Revive (30 before, 29 now)`, or why not. Switch the option off to keep your Revives.

## The options

- **The battles** (*GO Battle League* to *Give up a battle that is lost*): off by default. They need *Every Pokémon GO app*, because they come at the start of a run.
- **What to do** (*Team GO Rocket at a PokéStop*, *Spin PokéStops*, *Catch wild Pokémon*, *GO Pass*, and the gifts): at least one must be on. The other two of *Team GO Rocket* say who battles, and what happens after a lost battle.
- **Catching** (*Throw* to *My buddy walks along*): how it throws. *My buddy walks along* keeps it from tapping your buddy again and again.
- **On Discord** (*Tell me on Discord after catching*): which Pokémon of the last day are told: shinies, 100% ones, XXL and XXS ones. Each look at the storage takes about half a minute.
- **The run** (*Every Pokémon GO app* to *Keep the teams up to date*): when it plays and for how long, all apps together. *Begin a run right away* starts now instead of at the daily start.
- **The bag** (*Clean up a full bag* and *What a clean-up keeps*): how many of each item stay. 0 throws all of that item away, 9999 keeps all of it. Items that are not in the list are never thrown away.
- **The phone** (*Pause when ... too hot*, *Look with the live video*, *Look around like a person*): leave them on.

All options, as the program shows them, with their defaults:

<!-- options: made by Mobile/tools/autoplay_guide.py from AIPlaysAll_PokemonGo.cpp; do not edit by hand -->

| Option, as the program shows it | Default |
|---|---|
| GO Battle League: fight the battles first, in every Pokémon GO app (each account its own battles). Against real trainers: the likeliest to be reported and banned, and never on a stream | off |
| **League:** The league as the game names it (Great League, Ultra League, Master League, ...). When it is not open this week, an open one with that name in it or with the same maximum CP is played (a cup, for example). | Great League |
| **Battles:** How many battles in one run, for each Pokémon GO app that fights. | 5 |
| **Pokémon GO app:** In Auto play every Pokémon GO app fights (each one is another account): this is the one that goes first. In the other programs it is the app that is played. Empty: the first app (com.nianticlabs.pokemongo). Otherwise the name of the app, like com.nianticlabs.pokemongo.ares. | (empty) |
| Give up a battle that is lost (when the last Pokémon cannot win any more) | on |
| Team GO Rocket at a PokéStop: go there first, before catching, and battle it (the Shadow Pokémon is caught afterwards) | off |
| Team GO Rocket: choose the best three of my own Pokémon against each Grunt or leader, from their line-ups on LeekDuck (needs a scan of my Pokémon; without one the recommended party fights) | on |
| Team GO Rocket: after a lost battle, give the Pokémon of my party a Max Revive from the bag, or a Revive when there is none | on |
| Spin PokéStops | on |
| Catch wild Pokémon | on |
| GO Pass: claim the rewards when the quest button on the map turns gold | off |
| **Throw:** Where the ball is aimed. Realistic: like a person does, no matter what the ring says. The others aim for that kind of throw. | Realistic |
| Always throw a curveball | off |
| My buddy walks along on the map | off |
| Tell me on Discord after catching: new shinies (needs a channel with the tag Showcase) | on |
| Tell me on Discord after catching: new 100% Pokémon (4 stars, 15/15/15) | on |
| Tell me on Discord after catching: new XXL Pokémon | off |
| Tell me on Discord after catching: new XXS Pokémon | off |
| Spin PokéStops when the Pokémon storage is full (catching pauses until there is room) | off |
| Open gifts from friends | on |
| Send gifts to friends | on |
| **Vivillon:** Pin the postcards of this pattern to the Postcard Book before a gift is opened (experimental). None: no postcards are pinned. | None |
| Every Pokémon GO app of the phone (each one another account), one after the other: from the start time below, for at most the minutes below, and again the next day | on |
| **Daily start (HH:MM):** When the day's run begins. | 08:00 |
| **Stop after (minutes):** How long a run may take, all games together. | 480 |
| **First app (minutes):** How long the first app (com.nianticlabs.pokemongo) may play in a run, then the next app plays. 0: an equal share of the time above. | 0 |
| **Second app (minutes):** The same for the second app (com.nianticlabs.pokemongo.ares). 0: an equal share of the time above. | 0 |
| Begin a run right away (otherwise it waits for the daily start) | on |
| Also play during Pokémon GO events (Community Day, Spotlight Hour): a run of its own when none is going, past the time limit when one is. The events come from the public calendar of LeekDuck. | on |
| Keep the teams up to date: once a week the leagues, tags, new Pokémon and teams of each game | off |
| Close the game when the Pokémon storage and the bag are both full | on |
| Clean up a full bag (throws away what is above the numbers below) | on |
| **What a clean-up keeps:** how many of each potion, revive, ball and berry stay in the bag; the rest is thrown away. 0: none, 9999: all of them. Each Pokémon GO app has its own numbers. The store an app came from does not say which one it is: press Start and look which account opens first, that is the first app (when the battles are not set for another app). **First app** (com.nianticlabs.pokemongo, and any other app): | - |
| **Potion:** | 0 |
| **Super Potion:** | 0 |
| **Hyper Potion:** | 0 |
| **Max Potion:** | 30 |
| **Revive:** | 9999 |
| **Max Revive:** | 30 |
| **Poké Ball:** | 400 |
| **Great Ball:** | 100 |
| **Ultra Ball:** | 9999 |
| **Razz Berry:** | 30 |
| **Nanab Berry:** | 30 |
| **Pinap Berry:** | 30 |
| **Golden Razz Berry:** | 30 |
| **Silver Pinap Berry:** | 30 |
| **Second app** (com.nianticlabs.pokemongo.ares): what a clean-up keeps there. | - |
| **Potion:** | 0 |
| **Super Potion:** | 0 |
| **Hyper Potion:** | 0 |
| **Max Potion:** | 30 |
| **Revive:** | 9999 |
| **Max Revive:** | 30 |
| **Poké Ball:** | 400 |
| **Great Ball:** | 100 |
| **Ultra Ball:** | 9999 |
| **Razz Berry:** | 30 |
| **Nanab Berry:** | 30 |
| **Pinap Berry:** | 30 |
| **Golden Razz Berry:** | 30 |
| **Silver Pinap Berry:** | 30 |
| Pause when the phone gets too hot (43 °C), until it has cooled down | on |
| Look with the live video of the phone (a picture in a tenth of a second instead of 1 to 3 s) | on |
| Look around like a person | on |

<!-- end of the options -->

## When it gets stuck

**Most of the time it gets itself out.** The same screen 12 times in a row, or 5 minutes away from the map, and it starts Pokémon GO again. In a run of all apps, a step that hangs for 15 minutes restarts the bot, and the run goes on with the time already played.

**Going on after a stop or an error:**

1. Bring the game back to the map: close what is open (the bag, a stop, a menu), or finish a catch by hand. You can do that on the phone view in the program.
2. Press **Start**. Auto play always starts from the map. What was done is remembered: today's gifts (those friends are not visited again), today's battles and the GO Pass rewards. A clean-up of the bag counts the bag again.
3. **To go on with the same run of all apps**, switch *Begin a run right away* off before you press Start: the apps that were finished today are skipped and the run goes on with the next one (the app that was playing starts again). With it on, Start always begins a fresh run with every app. Where the run is, is kept in `PokemonGo/gamebot_daily.json`.

**Finding where it was.** Search the log for the last lines and find them in [the steps](GO-AUTOPLAY-STEPS.md). The pictures of each step are in the program's folder under `PokemonGo/pictures/` (`g_<name>.png`, the newest is the last time that step came). To see your own pictures next to each step, run `python3 Mobile/tools/autoplay_guide.py --local <program folder>/PokemonGo` and open `AutoPlay-steps.html` in that folder.

**Common problems:**

| What you see | What to do |
|---|---|
| "Look at your phone" | The phone does not let this computer in, for example because it asks for permission again after a restart of the computer. Unlock it, tap **Allow** and tick *Always allow from this computer*. Does it ask nothing? Unplug it, plug it in again and check that USB debugging is on. A run that started by itself after the restart goes on ten seconds after the phone is there; otherwise press **Start** again. |
| "Cannot reach the phone on this computer's USB" | Is the phone on, unlocked and plugged in with a data cable, and did you allow USB debugging on it? **Test the connection** in the setup. |
| "the phone on USB has not answered for 10 min" | The cable came out, or the phone is off or restarted. A phone that is back within ten minutes is played on; after that the run ends. Plug it in and press **Start**: the run goes on where it was when *Begin a run right away* is off. |
| "the phone refuses touches from this computer" | The phone shows its screen, but its Android takes no touches over USB. In its Developer options: turn on *USB debugging (Security settings)* (Xiaomi, Redmi, POCO) or *Disable permission monitoring* (OPPO, realme, OnePlus; on newer phones *Disable system optimization*), then start the phone again. |
| "The phone is locked" | The lock screen asks for a PIN, a pattern or a finger, and the bot cannot give that. Unlock the phone: the run goes on by itself. For a run at a set time, use a swipe lock or no lock. |
| "Pokémon GO is not in front of the phone: ..." | Another app, a call or the notifications are over the game. The bot closes the notifications, touches nothing in another app and puts the game in front of it after a minute, and waits as long as a call on the whole screen takes. That time does not count for *Stop after* (for another app: up to half an hour). It looks for this before it touches a menu, not in the seconds of a battle or a throw itself. |
| "layout check: ... not drawn the way this bot expects" | Set the phone's display size and font size to the defaults. A foldable must be unfolded. |
| The bag is full and nothing is thrown away | Every item is at or below its number under *What a clean-up keeps*: lower a number. |
| "gifts: friend list not found" | Close what is in front of the map; the daily run tries again 10 minutes later. Send `g_gifts_not_found.png` if it keeps happening. |
| "POKÉMON STORAGE FULL" | Transfer Pokémon. Catching goes on by itself when there is room. A Discord channel with the tag *Stuck* gets a message with a ping. |
| "heat: ... pausing" | Take the phone out of its case or out of the sun. It goes on when it has cooled down. |
| A new screen after an update of the game | Often a small repair is enough, and the program fetches those by itself while it plays: look for `recognition:` in the log ([Repairs](RECOGNITION.md)). |
| The same screen keeps coming back | Close it by hand and send the picture of that step (see [the steps](GO-AUTOPLAY-STEPS.md)). |

**Telling us.** Open a [bug report](https://github.com/MajorLOL/AIPlaysAll/issues/new/choose) with the end of the log and the pictures of the step where it went wrong. Look at the pictures first: they show your phone's screen (the names of friends and PokéStops near you).
