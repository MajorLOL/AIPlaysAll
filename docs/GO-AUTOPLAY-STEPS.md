<!-- Made by Mobile/tools/autoplay_guide.py from the C++ code. Do not edit by hand: change the script and run it again. -->

# Pokémon GO Auto play: the steps

Every step that Auto play goes through, in the order of a run, with the lines it writes in the log and the picture it saves at that point. Use it to see where the bot is, and where to go on after a stop or something odd. How to set up Auto play and what the options mean: [the Auto play guide](GO-AUTOPLAY.md).

## Finding where the bot was

1. **The log.** Each step below lists pieces of the lines it writes. Search the log (the tab **Log** of the program, or the whole log) for the last of them.
2. **The pictures.** At each step the program saves what the phone showed, in the program's folder under `PokemonGo/pictures/`. A picture is overwritten the next time the same step comes, so the newest one is the last time. Sort the folder by date: the newest pictures are the last steps. `<n>` in a name is a number (`g_bag_discard_1.png`, `g_bag_discard_2.png`, ...).
3. **Your own page with pictures.** `python3 Mobile/tools/autoplay_guide.py --local <program folder>/PokemonGo` makes `AutoPlay-steps.html` there: this list with your own pictures next to each step. The pictures on this page are from a real run, made small, with the names of PokéStops, friends and the trainer painted black.
4. **Going on.** Auto play always starts again from the map. Bring the game back to the map (close what is open), then press Start. What is already done is remembered: the gifts of today, the battles of today (the BATTLE button is grey) and the GO Pass rewards. In a run of every app, switch *Begin a run right away* off first: the run then goes on with the app that was playing and skips the ones that were finished (with it on, Start begins a fresh run). The step below says what else to do.

## The steps

- **Before the game**: [The program starts](#program-start), [Waiting for the start time](#daily-wait), [Starting the app](#app-start), [Layout check](#layout)
- **First: the battles (only when chosen)**: [Battle parties](#parties), [GO Battle League](#gbl)
- **At the start of each app: GO Pass, bag, gifts**: [GO Pass rewards](#go-pass), [The bag first](#bag), [Eggs](#eggs), [Gifts](#gifts)
- **On the map: Team GO Rocket, PokéStops and Pokémon**: [Team GO Rocket](#rocket), [A Pokémon on the map](#find-pokemon), [Catching](#catch), [PokéStops](#spin), [Looking around](#look-around)
- **What can come in between**: [Pokémon storage or bag full](#storage-full), [Pop-ups](#popups), [Stuck: the game is started again](#stuck), [Too hot](#heat)
- **The end of an app and of the run**: [The end of an app](#app-end)

## Before the game

<a id="program-start"></a>

### The program starts

**When:** You press Start on Auto play.

AIPlaysAll reaches the phone on this computer's USB, reads its screen size and checks that the game can be played on it (a foldable must be unfolded). It turns on the live video of the phone when *Look with the live video* is on.

**In the log:** `screen check:`

**Picture:** none

**Then:** Waiting for the start time, or straight to the battles / starting the app.

**If it stops here:** Nothing has been played yet. A message about the phone or USB: see the phone in the setup (**Settings**, **All settings**, *Open the setup*) and [the quick start](QUICKSTART.md).

<a id="daily-wait"></a>

### Waiting for the start time

**When:** *Every Pokémon GO app* is on and *Begin a run right away* is off, or today's run is done.

The run starts at *Daily start* and plays every Pokémon GO app of the phone (each one another account) one after the other. The apps that are done are remembered in `PokemonGo/gamebot_daily.json`. With *Also play during Pokémon GO events* on, a Community Day or Spotlight Hour starts a run of its own.

**In the log:** `daily run started:`, `Start pressed`, `- next run at`, `events today:`

**Picture:** none

**Then:** Starting the app (the first app that is not done today).

**If it stops here:** To go on with the same run, switch *Begin a run right away* off and press Start: the apps that were finished are skipped. With it on, Start begins a fresh run with every app.

<a id="app-start"></a>

### Starting the app

<img src="images/go-autoplay/g_map_none.jpg" width="220" alt="g_map_none.png">

**When:** At the start of each app of the run (and after a restart).

The game is closed and started again. While it starts, a news card is dismissed, the safety notice (since December 2026 a yellow warning sign) gets OK and the Weekly Challenge screen is closed; a finished Weekly Challenge gets CLAIM REWARDS and the screen after it (add the trainers as Great Friends) CONTINUE, never a friend request; until the map is there. Any other card that is still there at the second look is tapped away: an invitation gets MAYBE LATER, the question about a new version CONTINUE (never its green button, that opens the store), the Pokémon of a reward ('A mysterious Pokémon has appeared!') LATER, and a card with a round X its X. The page of a Pokémon that just hatched and the card of a new friendship level have no button: BACK closes them. When BACK came too late and the game asks if you want to exit it, the answer is CANCEL.

**In the log:** `daily run: starting`, `restarting Pokémon GO`, `news popup at start-up`, `startup safety notice`, `Weekly Challenge screen at start-up`, `Weekly Challenge finished at start-up`, `CONTINUE at start-up`, `a card of the game is in the way - tapping`, `the Pokémon of a reward at start-up - tapping LATER`, `the page of the hatched Pokémon at start-up`, `a new friendship level at start-up`, `'Do you want to exit Pokémon GO?' at start-up`, `did not reach the map within 100 s`

**Picture:** `g_start_unknown.png`

**Then:** The layout check, then the bag and the battles (only when chosen) or the GO Pass, the bag and the gifts.

**If it stops here:** Open the app by hand, close what is in front of the map, and press Start. The run starts from the map; nothing of the app has been done yet.

<a id="layout"></a>

### Layout check

<img src="images/go-autoplay/g_map_none.jpg" width="220" alt="g_map_none.png">

**When:** The first picture of the map in a run.

The bot checks that the game is drawn where it expects it (the main menu opens when its button is tapped). If not, it changes the display size of the phone for this run and puts it back afterwards.

**In the log:** `layout check:`

**Picture:** none

**Then:** The GO Pass, the bag and the gifts.

**If it stops here:** The log says what was wrong. Check the phone's display size and font size (the defaults) and press Start.

## First: the battles (only when chosen)

<a id="parties"></a>

### Battle parties

**When:** A team of a league (made by *Your Pokémon and teams*) is not yet in a saved battle party: before the battles, on each app.

The game fights with the saved party of a league; without one it makes a "Recommended Battle Party" of its own. So the bot opens the main menu, BATTLE, the tab PARTY and, for Great, Ultra and Master League, fills its own party named AIPlaysAll (or makes one with the green + of the section) with the best three of your Pokémon that can fight now, without a power-up: each Pokémon is searched by name and CP, in the order lead, switch, closer, then DONE and the name. A Pokémon that the list has not got any more (sent away, evolved or powered up since the last scan) is remembered as gone, the teams are made again without it, and the party gets its new team in the same run. A Pokémon that is pale in the list cannot fight now: it lost all its HP (against Team GO Rocket for example) and needs a Revive, or it is away. The next best one takes its place, and after 20 hours it is tried again (two of them a day at most). Your own parties are left alone here; in the battles a Pokémon of the party can be changed, see *GO Battle League*. This is tried once per run and app. Without three that can fight now there is no party: the battles are fought with the party of the game. With a full Pokémon storage the bot first looks at the Battle screen: when a reward that does not fit is in the way, no battle can start, and the parties wait too.

**In the log:** `party:`, `a new party (the + of the section) for`, `the card is named`, `holds the team of`, `party: no party for`, `is not there any more - the teams are made again without it`, `is pale in the list, so it cannot fight now`, `is replaced by`

**Picture:** `g_party_menu.png`, `g_party_tab.png`, `g_party_plus.png`, `g_party_picker.png`, `g_party_search.png`, `g_party_name.png`, `g_party_name_ok.png`, `g_party_name_after.png`

**Then:** The battles (only when chosen), then the GO Pass, the bag and the gifts.

**If it stops here:** Nothing is lost: the party is made again on the next run. *There are not three Pokémon left*: scan your Pokémon again (*Your Pokémon and teams*). *Is pale in the list*: give that Pokémon a Revive in the game. A picture in the log shows the screen that was not as expected; you can also make the party by hand on the PARTY tab and name it AIPlaysAll.

<a id="gbl"></a>

### GO Battle League

**When:** *GO Battle League: fight the battles first* is on: before anything else, on each app (the app under *Pokémon GO app* is played first).

From the map to the party screen of the league (rewards of a finished set and a new rank are collected on the way), then the fights, as many as *Battles*. When the BATTLE button is grey the battles of today are done. When the league does not take a Pokémon of the party (a cup with only some types: it is faded and USE THIS PARTY is pale), the bot searches the list for another one: first the best ones of its own team for that league, else the highest CP under the limit. In a cup (a league with CUP in its name) a Pokémon under 80 % of the limit is changed the same way, when there is a better one; when the cup does not take the party after that, one other is tried and then the first one goes back. In the Great, Ultra and Master League a weak Pokémon stays: that party can be your own. A Pokémon as a reward is caught by the normal play, then the battles go on. When the reward does not fit (*Your Item Bag is full!*) that pop-up is closed with its X and there are no battles until the bag has room. The same with *Your Pokémon storage is full*: the bot does not try again in this run while the storage is full. Without such a reward it fights with a full storage too. In a fight the bot changes its Pokémon by itself: at the start when its first one loses to theirs, later when the duel goes wrong, each time only when another one of its own does clearly better, and when one faints. It waits until the game allows it (not during the countdown 3, 2, 1, and only some time after the last change), looks at the name box to see who is there, and taps again when the first tap did not count.

**In the log:** `battle: the battles of today are done`, `battle: party screen '`, `battle: USE THIS PARTY is pale:`, `battle: the list with '`, `battle: taking`, `battle: putting back`, `battle: it stays in the party:`, `battle: battle`, `battle: done -`, `battle: the party screen was not reached:`, `battle: 'Your Item Bag is full!'`, `battle: the reward of the last set waits for room in the Pokémon storage`, `battle: could not get back to the map - restarting the game`, `battle: switching`, `is not on the field - the tap on its tile did not count, tapping again`, `did not come in after`

**Picture:** `g_battle_map.png`, `g_battle_menu.png`, `g_battle_home.png`, `g_battle_home_top.png`, `g_battle_welcome.png`, `g_battle_leagues.png`, `g_battle_claim.png`, `g_battle_claim_<n>.png`, `g_battle_collect_<n>.png`, `g_battle_bag_full.png`, `g_battle_storage_full.png`, `g_battle_popup_<n>.png`, `g_battle_s<n>.png`, `g_battle_party.png`, `g_battle_swap.png`, `g_battle_wait.png`, `g_battle_bars.png`, `g_battle_fight_<n>.png`, `g_battle_question_<n>.png`, `g_battle_minigame.png`, `g_battle_giveup.png`, `g_battle_result.png`, `g_battle_reward_catch.png`

**Then:** Starting the app again for the normal play of this app.

**If it stops here:** Start again: battles that were fought count for today (the BATTLE button turns grey after the last set). To play on without battles, switch *GO Battle League* off.

## At the start of each app: GO Pass, bag, gifts

<a id="go-pass"></a>

### GO Pass rewards

<img src="images/go-autoplay/g_quest_rewards.jpg" width="220" alt="g_quest_rewards.png"> <img src="images/go-autoplay/g_quest_0.jpg" width="150" alt="g_quest_0.png">

**When:** *GO Pass* is on and the quest button on the map is gold (it can come at any time on the map).

Opens the quests: first CLAIM REWARD of the research of the day (RESEARCH, TODAY), then the GO PASS tab, VIEW REWARDS and CLAIM ALL, for each pass when two of them run at the same time. The buttons are found by their colour when the text reader does not see their white letters. A Pokémon as a reward is caught by the normal play. When the bag is full the reward does not fit: its pop-up is closed with the X. When the Pokémon storage is full, a reward that does not fit in it is tried again after two hours. When the GO Pass has nothing and the button is still gold, it goes down TODAY as well, and looks at EVENTS and SPECIAL: a reward there is not claimed but named in the log, because the next page of a research can ask for a choice that is yours.

**In the log:** `quests: the quest button is gold`, `quests: CLAIM REWARD of the research`, `quests: CLAIM ALL`, `quests: 'Your Item Bag is full!'`, `quests: the quest screen did not open`, `quests: the quest button is still gold`, `has a reward to claim, which is left to you`, `quests: passes side by side:`, `is not in the row under the tabs`

**Picture:** `g_quest_0.png`, `g_quest_rewards.png`, `g_quest_claimed.png`, `g_quest_today.png`, `g_quest_events.png`, `g_quest_special.png`, `g_quest_row.png`

**Then:** The bag (at the start of an app), otherwise back to what it was doing on the map.

**If it stops here:** Close the quest screen (back to the map) and press Start. Rewards that were claimed stay claimed.

<a id="bag"></a>

### The bag first

<img src="images/go-autoplay/g_bag_menu.jpg" width="220" alt="g_bag_menu.png"> <img src="images/go-autoplay/g_bag_s1.jpg" width="150" alt="g_bag_s1.png"> <img src="images/go-autoplay/g_bag_discard_1.jpg" width="150" alt="g_bag_discard_1.png">

**When:** Before the battles (when they are chosen, so the rewards fit), otherwise the first map of a run and of each app, when *Clean up a full bag* is on.

The main menu is opened to see whether the bag is full (the menu marks ITEMS as FULL). When it is, the bag is cleaned up: of each potion, revive, ball and berry it keeps the number you set under *What a clean-up keeps* and throws the rest away, never more. It goes on until 50 places are free (or nothing more may go).

**In the log:** `menu check:`, `the bag is full at the start`, `bag clean-up: the bag is full - discarding:`, `bag clean-up: done -`, `bag: step`

**Picture:** `g_menu.png`, `g_bag_menu.png`, `g_bag_s<n>.png`, `g_bag_discard_<n>.png`, `g_bag_no_number.png`

**Then:** The gifts.

**If it stops here:** Close the bag and the main menu (back to the map) and press Start. What was thrown away is gone; the rest is counted again.

<a id="eggs"></a>

### Eggs

**When:** On the map, at most every 30 minutes (2 hours after a look that found no free incubator), and not while the Pokémon storage is full (the game puts no egg in an incubator then).

Main menu, POKEMON, tab EGGS: the egg with the fewest km that has no incubator goes into a free incubator. INCUBATE (the green button of the egg) opens the row of incubators: the infinite one goes first, found by its red rims, then one with 'N USE'. An incubator that costs PokeCoins, or a screen that sells something, is never touched. When the game says *Your Pokémon storage is full.* it is closed with its X: only you can make room.

**In the log:** `eggs: looking for an egg without an incubator`, `eggs: the egg of`, `eggs: INCUBATE at`, `eggs: the incubator`, `eggs: the Pokémon storage is full (gold ball)`

**Picture:** `g_eggs_menu.png`, `g_eggs_tabs.png`, `g_eggs_incubators.png`, `g_eggs_after.png`

**Then:** Back to the map.

**If it stops here:** Go back to the map and press Start.

<a id="gifts"></a>

### Gifts

<img src="images/go-autoplay/g_gifts_start.jpg" width="220" alt="g_gifts_start.png"> <img src="images/go-autoplay/g_friend_profile.jpg" width="150" alt="g_friend_profile.png">

**When:** Right after the bag, once per app in a daily run (otherwise once an hour), when *Open gifts* or *Send gifts* is on.

Goes through the friend list: opens the gifts that friends sent and sends one to friends who have none from you yet (an arrow by the name). It stops opening at the daily limit. When the bag gets full, the bag is cleaned up (*Clean up a full bag*, down to what you keep) and the rest of the gifts are opened in another round, at most twice. A round looks at the list 60 times: in a long list the next round goes on where it stopped, and after the last friend at the top again. The list is at its end when two swipes in a row do not move it any more; names that cannot be read are passed by. When the list closes on the way, it is opened again, once in a round; the next round goes on where it was lost. What was opened and sent today is remembered, so a new start does not visit the same friends again. A friend whose gift does not open, or after whom the list is gone, is left alone until the next day. A round of the daily run that did not come off (the friend list did not open or was lost, no friend could be read on it, or there was an error) comes again 10 minutes later, at most 3 rounds. With a pattern of *Vivillon* chosen, the bot first reads which country the postcard of a gift comes from, and pins it to the Postcard Book when that country gives the pattern (experimental).

**In the log:** `gifts: checking friend list`, `gift from`, `gift sent to`, `gifts: done (today:`, `gifts: friend list not found`, `gifts: not one friend was read on the list`, `gifts: the list showed a gift from`, `gifts: a part of the friend list gave no new name`, `gifts: the friend list is gone after`, `gifts: this round did not come off`, `gifts: it went wrong with`, `vivillon: the postcard of`

**Picture:** `g_gifts_start.png`, `g_friend_profile.png`, `g_friend_wrong.png`, `g_gift_select<n>.png`, `g_gift_opened.png`, `g_gift_overview.png`, `g_gift_not_opened.png`, `g_gift_closed.png`, `g_gift_pink.png`, `g_send_nobutton.png`, `g_send_stuck.png`, `g_send_failed.png`, `g_friendship_level.png`, `g_gift_none.png`, `g_gifts_no_name.png`, `g_gifts_lost.png`, `g_gifts_not_found.png`, `g_postcard.png`, `g_pin_none.png`, `g_pin_full.png`, `g_pin_failed.png`

**Then:** The map: Team GO Rocket, Pokémon, PokéStops.

**If it stops here:** Go back to the map and press Start: the gifts round starts again and skips the friends of today.

## On the map: Team GO Rocket, PokéStops and Pokémon

<a id="rocket"></a>

### Team GO Rocket

<img src="images/go-autoplay/g_rocket_s0.jpg" width="220" alt="g_rocket_s0.png"> <img src="images/go-autoplay/g_rocket.jpg" width="150" alt="g_rocket.png">

**When:** *Team GO Rocket at a PokéStop* is on and a Rocket stop is in view: it comes before catching.

Opens that stop, talks to the grunt, takes the recommended party (a third Pokémon when a slot is empty) and fights: fast attacks, charged attacks with their little game, shields. With *choose the best three of my own Pokémon* on (experimental), what the grunt says tells its type, or the name on the screen the leader; LeekDuck knows the Pokémon of each of them. The best three of the last scan against those are searched in the list by name and CP and take the places of the recommended ones, when they do clearly better. One with less than half of its HP is left out for 12 hours. When anything does not work out, the party on the screen fights. Before a leader the game asks *Use your Rocket Radar?*: that gets YES, and when the question stays it is closed and the battle is given up. Afterwards the Shadow Pokémon is caught by the normal play. A lost fight is closed with DONE, never REMATCH, and that stop is left alone for 30 minutes. With *give the Pokémon of my party a Max Revive* on (experimental), the bot opens the bag at the next look at the map, taps Max Revive (or Revive, when there is no Max Revive) and then the ones that fought, by their CP, and goes back to the map. REVIVE ALL is never tapped, and when more in the list have that CP than fought with it, none of those gets one. A party that the game does not take is left by the round button with the door. With the option off, a Rocket stop is left alone for 30 minutes. While the Pokémon storage is full the game refuses the fight: the stop is only spun then, and left alone for 30 minutes when the game says so instead of opening it. When the game says so at BATTLE, its notice is closed with the X (never MANAGE POKÉMON) and there is no battle for 30 minutes. Nor is there after three battles in a row that did not work out.

**In the log:** `Team GO Rocket at the stop - battling`, `rocket: this is`, `rocket: better against`, `rocket: no better party against`, `rocket: 'Use your Rocket Radar?'`, `rocket: USE THIS PARTY`, `rocket: the fight has started`, `rocket: fight ended after`, `rocket: the fight was lost`, `rocket: back on the map`, `revive: looking in the bag for a`, `revive: no Revive and no Max Revive in the bag`, `rocket: the party was not taken`, `no battles with Team GO Rocket for`, `Team Rocket - not battling`

**Picture:** `g_rocket.png`, `g_rocket_s<n>.png`, `g_rocket_list.png`, `g_revive_bag.png`, `g_revive_list.png`, `g_revive_unread.png`, `g_revive_tap.png`

**Then:** Catching the Shadow Pokémon, then the map.

**If it stops here:** Finish or leave the fight by hand, go back to the map and press Start. A stop that went wrong is left alone for 30 minutes.

<a id="find-pokemon"></a>

### A Pokémon on the map

<img src="images/go-autoplay/g_pokemon_kaart.jpg" width="220" alt="g_pokemon_kaart.png"> <img src="images/go-autoplay/g_look1.jpg" width="150" alt="g_look1.png">

**When:** *Catch wild Pokémon* is on and the map shows a Pokémon.

The Pokémon is looked at a second time on a new picture (an effect that flashes by is gone then) and tapped. What stands at the foot of a PokéStop (a decoration of an event) is not tapped. What is far away, close to the horizon, is not tapped either: it does not open from there. Low in front of your trainer a tap hardly ever opens anything: the camera is turned first. A screen that is not known yet after the tap is looked at again, at most 3 times. When no catch screen opens (your buddy, a Pokémon that left), that place is left alone for 5 minutes, or for 30 when nothing opened there before either. A Pokémon that is clearly in view there is still tapped when what was tapped before was not clear: the camera turns, so it is another place on the map.

**In the log:** `Pokémon on map (`, `gone at second look`, `the screen after the tap is not known yet`, `no encounter after tapping`

**Picture:** `g_pokemon_kaart.png`, `g_look1.png`, `g_look2.png`, `g_pokemon_na_tik.png`

**Then:** Catching (or, when nothing opened, the map).

**If it stops here:** Close what is open and press Start: the bot looks at the map again.

<a id="catch"></a>

### Catching

<img src="images/go-autoplay/g_vangscherm.jpg" width="220" alt="g_vangscherm.png"> <img src="images/go-autoplay/g_berries.jpg" width="150" alt="g_berries.png"> <img src="images/go-autoplay/g_ring_1.jpg" width="150" alt="g_ring_1.png">

**When:** The catch screen is open.

Feeds a berry when one is allowed, aims at the ring (*Throw*: Realistic, Nice, Great, Excellent) and throws, at most 8 balls, then runs away. After two balls that fell short at the same Pokémon it throws further with every ball.

**In the log:** `encounter opened`, `thrown`, `too many misses - running away`, `berry fed`

**Picture:** `g_vangscherm.png`, `g_berries.png`, `g_richten.png`, `g_ring_<n>.png`, `g_ring_unreadable_<n>.png`, `g_ring_none_<n>.png`, `g_flight_<n>.png`, `g_catch_result.png`, `g_catch_wait.png`, `g_berry_open.png`

**Then:** The map.

**If it stops here:** Finish the catch by hand (or run away) and press Start.

<a id="spin"></a>

### PokéStops

<img src="images/go-autoplay/g_pokemon_na_tik.jpg" width="220" alt="g_pokemon_na_tik.png">

**When:** *Spin PokéStops* is on and an unspun stop is in view (and no Pokémon to catch first).

Opens the stop, swipes the photo until the ring (or a good part of it) turns purple and closes it. A stop that takes no spin is closed again. Now and then the game takes no spin for a while, also of a stop next to the trainer: after two in a row the bot leaves the stops alone for 10 minutes. When a pink message comes up the bot asks the main menu whether the bag is full (the message can also be *Try again later*). A full bag is cleaned up at once (at most every 20 minutes) or the spinning pauses for 30 minutes.

**In the log:** `PokéStop on map (`, `stop spun`, `stop already spun`, `spin failed (`, `spin refused (`, `the PokéStops take no spin now (`, `BAG FULL at the PokéStop - cleaning up the bag now`, `BAG FULL - clean up your bag`

**Picture:** `g_spin_failed.png`

**Then:** The map.

**If it stops here:** Close the stop and press Start.

<a id="look-around"></a>

### Looking around

<img src="images/go-autoplay/g_map_none.jpg" width="220" alt="g_map_none.png">

**When:** Nothing to do in view.

The camera is turned a little at a time, a bit more than a full circle per round, with swipes of random length and speed (*Look around like a person*). After a round without anything the bot waits a few seconds and starts a new one.

**In the log:** `no Pokémon in view - rotating camera`

**Picture:** `g_map_none.png`

**Then:** The map: whatever is in view after turning.

**If it stops here:** Nothing to do: the bot is on the map. When it never finds anything, look at `g_map_none.png`: is the map dark, is something in front of it?

## What can come in between

<a id="storage-full"></a>

### Pokémon storage or bag full

<img src="images/go-autoplay/g_bag_menu.jpg" width="220" alt="g_bag_menu.png">

**When:** The Poké Ball button on the map turns gold (storage full), the main menu says FULL, or a stop says the bag is full.

With a full storage catching pauses for 30 minutes (and with *Spin PokéStops when the storage is full* only stops are spun). Only you can make room, so AIPlaysAll tells it: in the log and, with a ping, in Discord (tag *Stuck*), again after a day while it is still full. In between the log says it once each time that the app is played. When it reads that 20 places or fewer are left, it tells that once too. When both are full the bag is cleaned up first, as often as there is something to throw away; if that frees nothing and *Close the game when both are full* is on, the game is closed: in a daily run the next app comes, otherwise the bot waits until you open the game again.

**In the log:** `POKÉMON STORAGE FULL`, `POKÉMON STORAGE AND BAG FULL`, `catching re-enabled`

**Picture:** `g_opslag_vol.png`

**Then:** The map (only spinning), the next app, or waiting until you open the game.

**If it stops here:** Transfer Pokémon or make room in the bag, open the game and press Start.

<a id="popups"></a>

### Pop-ups

**When:** Any time.

A news card gets DISMISS, the safety notice OK, "you are going too fast" I'M A PASSENGER, a group question CANCEL, and the Weekly Challenge or group screen is closed with its X (or Back when the X does not work); an invitation for the Weekly Challenge gets MAYBE LATER. A finished Weekly Challenge gets CLAIM REWARDS (Back after 3 tries, e.g. a full bag) and the Great Friends screen after it CONTINUE. The question about a new version gets CONTINUE, never its green button. Other menus are left with Back, and with their round X when Back does not close them.

**In the log:** `news popup - tapping DISMISS`, `startup safety notice - tapping OK`, `group question`, `Weekly Challenge / group screen`, `Weekly Challenge finished - tapping CLAIM REWARDS`, `Weekly Challenge: CLAIM REWARDS did not work`, `a screen with only CONTINUE at the bottom`, `a card of the game is in the way - tapping`, `Pokémon GO asks whether it may be updated`

**Picture:** `g_group_screen.png`, `g_battle_card.png`

**Then:** The map.

**If it stops here:** Close the screen by hand and press Start. Send `g_group_screen.png` when a screen keeps coming back.

<a id="stuck"></a>

### Stuck: the game is started again

**When:** The same screen (not the map) 12 times in a row, or away from the map for 5 minutes.

Pokémon GO is closed and started again (as in *Starting the app*), then play goes on. In a daily run a step that hangs for 15 minutes restarts the bot.

**In the log:** `stuck on '`, `not back on the map for`, `restarting Pokémon GO`

**Picture:** `g_stuck.png`

**Then:** Starting the app, then the map.

**If it stops here:** Usually nothing: it carries on by itself. When it keeps happening, look at `g_stuck.png` and the screen name in the line (the table below).

<a id="heat"></a>

### Too hot

**When:** *Pause when the phone gets too hot* is on and the phone reaches 43 °C.

The bot waits until it has cooled down, then goes on.

**In the log:** `heat:`, `pausing until it is below`, `heat: going on after`

**Picture:** none

**Then:** What it was doing.

**If it stops here:** Nothing: it goes on by itself. Take the phone out of its case or out of the sun.

## The end of an app and of the run

<a id="app-end"></a>

### The end of an app

**When:** The time of the run is up, the time of this app is up (its own minutes, or an equal share of the run time), an event is over, or both storage and bag are full.

A catch that is going on is finished first (at most 2.5 minutes), then the game is closed. The next app of the run starts (back to *Starting the app*), or the run ends and waits for the next start time.

**In the log:** `finished`, `the run time of`, `on to the next app`, `finishing this catch first`

**Picture:** none

**Then:** Starting the next app, or waiting for the next start time.

**If it stops here:** Nothing to do. The log line "daily run: ... of ... min played" says how far the run is.

## The names of the screens in the log

Lines like "stuck on 'menusScreen'" name the screen as the bot's screen classifier sees it.

| In the log | The screen |
|---|---|
| `areneScreen` | a gym |
| `eggScreen` | an egg hatching |
| `encounterScreen` | the catch screen |
| `mapScreen` | the map |
| `menusScreen` | a menu (main menu, bag, friends, settings, ...) |
| `pokestopScreen` | a PokéStop |
| `rewardScreen` | a reward or result with a button (TOTAL XP after a catch, ...) |
| `rocketScreen` | Team GO Rocket |
| `summaryScreen` | the Pokémon's page after a catch |
| `unknown screen` | a screen the classifier is not sure of (with a ball ready to throw it counts as the catch screen) |

## Pictures of other programs

These are saved in the same folder by the other Pokémon GO programs, not by Auto play: `g_add_friend_field.png` (Vivillon friends), `g_add_friend_none.png` (Vivillon friends), `g_friend_already.png` (Vivillon friends), `g_friend_confirm.png` (Vivillon friends), `g_friend_limit.png` (Vivillon friends), `g_friend_no_send.png` (Vivillon friends), `g_friend_refused.png` (Vivillon friends), `g_friend_send.png` (Vivillon friends), `g_friend_sent.png` (Vivillon friends), `g_friend_trouble.png` (Vivillon friends), `g_friend_unknown.png` (Vivillon friends), `g_leagues.png` (Your Pokémon and teams), `g_look_shot.png` (One part of the bot (looking: video against screenshots)), `g_look_video.png` (One part of the bot (looking: video against screenshots)), `g_moves.png` (Your Pokémon and teams), `g_scan_appraise.png` (Your Pokémon and teams (scan)), `g_scan_lost.png` (Your Pokémon and teams (scan)), `g_scan_menu.png` (Your Pokémon and teams (scan)), `g_scan_nocp.png` (Your Pokémon and teams (scan)), `g_scan_page.png` (Your Pokémon and teams (scan)), `g_scan_unread<n>.png` (Your Pokémon and teams (scan)), `g_storage.png` (One part of the bot (Pokémon storage)), `g_storage_result.png` (One part of the bot (Pokémon storage)), `g_stream.png` (One part of the bot (live video)), `g_tag_create.png` (Your Pokémon and teams (tags)), `g_tag_done.png` (Your Pokémon and teams (tags)), `g_tag_form.png` (Your Pokémon and teams (tags)), `g_tag_page.png` (Your Pokémon and teams (tags)), `g_tag_pick.png` (Your Pokémon and teams (tags)), `g_tag_refused<n>.png` (Your Pokémon and teams (tags)), `g_test.png` (One part of the bot), `g_test_end.png` (One part of the bot), `g_test_start.png` (One part of the bot).
