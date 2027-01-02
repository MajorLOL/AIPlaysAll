#!/usr/bin/env python3
"""The guide to Pokémon GO Auto play, made from the bot itself so that it does not fall behind.

python3 tools/autoplay_guide.py            write docs/GO-AUTOPLAY-STEPS.md and the options in docs/GO-AUTOPLAY.md
python3 tools/autoplay_guide.py --check    write nothing; exit 1 when a page is not what this script makes now
python3 tools/autoplay_guide.py --local <folder>
                                           a page for one computer: <folder>/AutoPlay-steps.html, with the
                                           pictures that the program saved in <folder>/pictures next to each
                                           step (<folder> is the program's PokemonGo folder)

The steps (POINTS below) are written here by hand, in the order a run goes. What each step says the bot
writes in the log and which picture it saves is checked against the code: every log line and every
function named must be in the C++ code (SerialPrograms/Source/AIPlaysAll/AIPlaysAll_PokemonGo*.cpp), and
every picture that the code saves (save_picture "g_....png") must belong to a step or to OTHER_PICTURES. So a
change to the bot that the guide does not know turns --check (and tests/test_autoplay_guide.py) red.

The options table of docs/GO-AUTOPLAY.md is read from the Auto play program
(AIPlaysAll_PokemonGo.cpp): the options in the order the program shows them, with their defaults.

The screen of each step (SHOT, MORE) is a real picture of a run, made small and with names painted black by
tools/autoplay_pictures.py (MajorLOL, 5 Dec 2026: small, private parts black, in the repository); --local shows the
user's own pictures instead.
"""
import argparse
import glob
import html
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
MOBILE = os.path.normpath(os.path.join(HERE, ".."))
REPO = os.path.normpath(os.path.join(MOBILE, ".."))
CPP_DIR = os.path.join(REPO, "SerialPrograms", "Source", "AIPlaysAll")
PROGRAM = os.path.join(CPP_DIR, "AIPlaysAll_PokemonGo.cpp")
STEPS_OUT = os.path.join(REPO, "docs", "GO-AUTOPLAY-STEPS.md")
HANDBOOK = os.path.join(REPO, "docs", "GO-AUTOPLAY.md")
OPTIONS_BEGIN = "<!-- options: made by Mobile/tools/autoplay_guide.py from AIPlaysAll_PokemonGo.cpp; do not edit by hand -->"
OPTIONS_END = "<!-- end of the options -->"


# ---------------------------------------------------------------- the steps
#
# part: the heading the step is under.  key: its anchor.  when: when it comes.  does: what the bot does.
# log: pieces of the lines it writes (literal text, checked in Python and C++).  pictures: what it saves
# (g_<name>.png; N stands for a number).  funcs: the functions of the C++ code that do it.  stop: what to do
# when the run stops or goes wrong here.

PARTS = [
    ("start", "Before the game"),
    ("battles", "First: the battles (only when chosen)"),
    ("first", "At the start of each app: GO Pass, bag, gifts"),
    ("map", "On the map: Team GO Rocket, PokéStops and Pokémon"),
    ("between", "What can come in between"),
    ("end", "The end of an app and of the run"),
]

POINTS = [
    {
        "part": "start", "key": "program-start", "title": "The program starts",
        "when": "You press Start on Auto play.",
        "does": "AIPlaysAll reaches the phone on this computer's USB, reads its screen size and checks that "
                "the game can be played on it (a foldable must be unfolded). It turns on the live video of the "
                "phone when *Look with the live video* is on.",
        "log": ["screen check: "],
        "pictures": [],
        "funcs": ["layout_init"],
        "stop": "Nothing has been played yet. A message about the phone or USB: see the phone in the setup "
                "(**Settings**, **All settings**, *Open the setup*) and [the quick start](QUICKSTART.md).",
    },
    {
        "part": "start", "key": "daily-wait", "title": "Waiting for the start time",
        "when": "*Every Pokémon GO app* is on and *Begin a run right away* is off, or today's run is done.",
        "does": "The run starts at *Daily start* and plays every Pokémon GO app of the phone (each one another "
                "account) one after the other. The apps that are done are remembered in "
                "`PokemonGo/gamebot_daily.json`. With *Also play during Pokémon GO events* on, a Community "
                "Day or Spotlight Hour starts a run of its own.",
        "log": ["daily run started: ", "Start pressed", " - next run at ", "events today: "],
        "pictures": [],
        "funcs": ["daily_cycle", "last_slot"],
        "stop": "To go on with the same run, switch *Begin a run right away* off and press Start: the apps that "
                "were finished are skipped. With it on, Start begins a fresh run with every app.",
    },
    {
        "part": "start", "key": "app-start", "title": "Starting the app",
        "when": "At the start of each app of the run (and after a restart).",
        "does": "The game is closed and started again. While it starts, a news card is dismissed, the safety "
                "notice (since December 2026 a yellow warning sign) gets OK and the Weekly Challenge screen is closed; a "
                "finished Weekly Challenge gets CLAIM REWARDS and the screen after it (add the trainers as Great Friends) "
                "CONTINUE, never a friend request; until the map is there. Any other card that is still there at the "
                "second look is tapped away: an invitation gets MAYBE LATER, the question about a new version CONTINUE "
                "(never its green button, that opens the store), the Pokémon of a reward ('A mysterious Pokémon has appeared!') "
                "LATER, and a card with a round X its X. The page of a "
                "Pokémon that just hatched and the card of a new friendship level have no button: BACK closes them. When "
                "BACK came too late and the game asks if you want to exit it, the answer is CANCEL.",
        "log": ["daily run: starting ", "restarting Pokémon GO", "news popup at start-up", "startup safety notice",
                "Weekly Challenge screen at start-up", "Weekly Challenge finished at start-up", "CONTINUE at start-up",
                "a card of the game is in the way - tapping ", "the Pokémon of a reward at start-up - tapping LATER",
                "the page of the hatched Pokémon at start-up",
                "a new friendship level at start-up", "'Do you want to exit Pokémon GO?' at start-up",
                "did not reach the map within 100 s"],
        "pictures": ["g_start_unknown"],
        "funcs": ["run_one_game", "startup_screen", "weekly_done"],
        "stop": "Open the app by hand, close what is in front of the map, and press Start. The run starts from "
                "the map; nothing of the app has been done yet.",
    },
    {
        "part": "start", "key": "layout", "title": "Layout check",
        "when": "The first picture of the map in a run.",
        "does": "The bot checks that the game is drawn where it expects it (the main menu opens when its button "
                "is tapped). If not, it changes the display size of the phone for this run and puts it back "
                "afterwards.",
        "log": ["layout check: "],
        "pictures": [],
        "funcs": ["layout_verify"],
        "stop": "The log says what was wrong. Check the phone's display size and font size (the defaults) and "
                "press Start.",
    },
    {
        "part": "battles", "key": "parties", "title": "Battle parties",
        "when": "A team of a league (made by *Your Pokémon and teams*) is not yet in a saved battle party: before "
                "the battles, on each app.",
        "does": "The game fights with the saved party of a league; without one it makes a \"Recommended Battle "
                "Party\" of its own. So the bot opens the main menu, BATTLE, the tab PARTY and, for Great, Ultra "
                "and Master League, fills its own party named AIPlaysAll (or makes one with the green + of the "
                "section) with the best three of your Pokémon that can fight now, without a power-up: each Pokémon is "
                "searched by name and CP, in the order lead, switch, closer, then DONE and the name. A Pokémon that the list "
                "has not got any more (sent away, evolved or powered up since the last scan) is remembered as gone, the teams "
                "are made again without it, and the party gets its new team in the same run. A Pokémon that is pale in the list "
                "cannot fight now: it lost all its HP (against Team GO Rocket for example) and needs a Revive, or it is away. The next "
                "best one takes its place, and after 20 hours it is tried again (two of them a day at most). Your own parties "
                "are left alone here; in the battles a Pokémon of the party can be changed, see *GO Battle League*. This is tried once per run and app. Without three that can fight now there is no party: "
                "the battles are fought with the party of the game. With a full Pokémon storage the bot first looks at the Battle "
                "screen: when a reward that does not fit is in the way, no battle can start, and the parties wait too.",
        "log": ["party: ", "a new party (the + of the section) for ", "the card is named ", "holds the team of ",
                "party: no party for ", "is not there any more - the teams are made again without it",
                " is pale in the list, so it cannot fight now", " is replaced by "],
        "pictures": ["g_party_menu", "g_party_tab", "g_party_plus", "g_party_picker",
                     "g_party_search", "g_party_name", "g_party_name_ok", "g_party_name_after"],
        "funcs": ["make_battle_parties", "parties_due"],
        "stop": "Nothing is lost: the party is made again on the next run. *There are not three Pokémon left*: scan your "
                "Pokémon again (*Your Pokémon and teams*). *Is pale in the list*: give that Pokémon a Revive in the game. A picture in the log shows the screen "
                "that was not as expected; you can also make the party by hand on the PARTY tab and name it "
                "AIPlaysAll.",
    },
    {
        "part": "battles", "key": "gbl", "title": "GO Battle League",
        "when": "*GO Battle League: fight the battles first* is on: before anything else, on each app (the app "
                "under *Pokémon GO app* is played first).",
        "does": "From the map to the party screen of the league (rewards of a finished set and a new rank are "
                "collected on the way), then the fights, as many as *Battles*. When the BATTLE button is grey "
                "the battles of today are done. When the league does not take a Pokémon of the party (a cup with only "
                "some types: it is faded and USE THIS PARTY is pale), the bot searches the list for another one: "
                "first the best ones of its own team for that league, else the highest CP under the limit. In a cup "
                "(a league with CUP in its name) a Pokémon under 80 % of the limit is changed the same way, when there is a "
                "better one; when the cup does not take the party after that, one other is tried and then the first one "
                "goes back. In the Great, Ultra and Master League a weak Pokémon stays: that party can be your own. A "
                "Pokémon as a reward is caught by the normal play, then the battles go on. When the reward does not "
                "fit (*Your Item Bag is full!*) that pop-up is closed with its X and there are no battles until the "
                "bag has room. The same with *Your Pokémon storage is full*: the bot does not try again in this run while the "
                "storage is full. Without such a reward it fights with a full storage too. In a fight the bot changes its Pokémon by "
                "itself: at the start when its first one loses to theirs, later when the duel goes wrong, each time only when "
                "another one of its own does clearly better, and when one faints. It waits until the game allows it (not during the "
                "countdown 3, 2, 1, and only some time after the last change), looks at the name box to see who is there, and taps again "
                "when the first tap did not count.",
        "log": ["battle: the battles of today are done", "battle: party screen '", "battle: USE THIS PARTY is pale: ",
                "battle: the list with '", "battle: taking ", "battle: putting back ", "battle: it stays in the party: ", "battle: battle ",
                "battle: done - ", "battle: the party screen was not reached: ", "battle: 'Your Item Bag is full!'",
                "battle: the reward of the last set waits for room in the Pokémon storage", "battle: could not get back to the map - restarting the game",
                "battle: switching ", " is not on the field - the tap on its tile did not count, tapping again", " did not come in after "],
        "pictures": ["g_battle_map", "g_battle_menu", "g_battle_home", "g_battle_home_top", "g_battle_welcome",
                     "g_battle_leagues", "g_battle_claim", "g_battle_claim_N", "g_battle_collect_N", "g_battle_bag_full", "g_battle_storage_full",
                     "g_battle_popup_N", "g_battle_sN", "g_battle_party", "g_battle_swap", "g_battle_wait", "g_battle_bars",
                     "g_battle_fight_N", "g_battle_question_N", "g_battle_minigame", "g_battle_giveup", "g_battle_result", "g_battle_reward_catch"],
        "funcs": ["auto_battle", "battle_run", "battle_open_menu", "fight_battle"],
        "stop": "Start again: battles that were fought count for today (the BATTLE button turns grey after the "
                "last set). To play on without battles, switch *GO Battle League* off.",
    },
    {
        "part": "first", "key": "go-pass", "title": "GO Pass rewards",
        "when": "*GO Pass* is on and the quest button on the map is gold (it can come at any time on the map).",
        "does": "Opens the quests: first CLAIM REWARD of the research of the day (RESEARCH, TODAY), then the GO PASS tab, "
                "VIEW REWARDS and CLAIM ALL, for each pass when two of them run at the same time. The buttons are found by "
                "their colour when the text reader does not see their white letters. A Pokémon as a reward is caught by the "
                "normal play. When the bag is full the reward does not fit: its pop-up is closed with the X. When the Pokémon "
                "storage is full, a reward that does not fit in it is tried again after two hours. When the GO Pass "
                "has nothing and the button is still gold, it goes down TODAY as well, and looks at EVENTS and SPECIAL: a "
                "reward there is not claimed but named in the log, because the next page of a research can ask for a choice "
                "that is yours.",
        "log": ["quests: the quest button is gold", "quests: CLAIM REWARD of the research", "quests: CLAIM ALL",
                "quests: 'Your Item Bag is full!'", "quests: the quest screen did not open",
                "quests: the quest button is still gold", "has a reward to claim, which is left to you",
                "quests: passes side by side: ", "is not in the row under the tabs"],
        "pictures": ["g_quest_0", "g_quest_rewards", "g_quest_claimed", "g_quest_today", "g_quest_events", "g_quest_special", "g_quest_row"],
        "funcs": ["quests_due", "claim_quests", "_claim_research", "claim_rest"],
        "stop": "Close the quest screen (back to the map) and press Start. Rewards that were claimed stay "
                "claimed.",
    },
    {
        "part": "first", "key": "bag", "title": "The bag first",
        "when": "Before the battles (when they are chosen, so the rewards fit), otherwise the first map of a run and of each "
                "app, when *Clean up a full bag* is on.",
        "does": "The main menu is opened to see whether the bag is full (the menu marks ITEMS as FULL). When "
                "it is, the bag is cleaned up: of each potion, revive, ball and berry it keeps the number you "
                "set under *What a clean-up keeps* and throws the rest away, never more. It goes on until 50 "
                "places are free (or nothing more may go).",
        "log": ["menu check: ", "the bag is full at the start", "bag clean-up: the bag is full - discarding: ",
                "bag clean-up: done - ", "bag: step "],
        "pictures": ["g_menu", "g_bag_menu", "g_bag_sN", "g_bag_discard_N", "g_bag_no_number"],
        "funcs": ["bag_first", "check_menu_full", "clean_bag", "open_bag"],
        "stop": "Close the bag and the main menu (back to the map) and press Start. What was thrown away is "
                "gone; the rest is counted again.",
    },
    {
        "part": "first", "key": "eggs", "title": "Eggs",
        "when": "On the map, at most every 30 minutes (2 hours after a look that found no free incubator), and not "
                "while the Pokémon storage is full (the game puts no egg in an incubator then).",
        "does": "Main menu, POKEMON, tab EGGS: the egg with the fewest km that has no incubator goes into a "
                "free incubator. INCUBATE (the green button of the egg) opens the row of incubators: the infinite "
                "one goes first, found by its red rims, then one with 'N USE'. An incubator that costs PokeCoins, "
                "or a screen that sells something, is never touched. When the game says *Your Pokémon storage is "
                "full.* it is closed with its X: only you can make room.",
        "log": ["eggs: looking for an egg without an incubator", "eggs: the egg of ", "eggs: INCUBATE at ",
                "eggs: the incubator ", "eggs: the Pokémon storage is full (gold ball)"],
        "pictures": ["g_eggs_menu", "g_eggs_tabs", "g_eggs_incubators", "g_eggs_after"],
        "funcs": ["eggs_due", "incubate_eggs", "egg_tab", "free_incubators"],
        "stop": "Go back to the map and press Start.",
    },
    {
        "part": "first", "key": "gifts", "title": "Gifts",
        "when": "Right after the bag, once per app in a daily run (otherwise once an hour), when *Open gifts* "
                "or *Send gifts* is on.",
        "does": "Goes through the friend list: opens the gifts that friends sent and sends one to friends who "
                "have none from you yet (an arrow by the name). It stops opening at the daily limit. When the "
                "bag gets full, the bag is cleaned up (*Clean up a full bag*, down to what you keep) and the rest "
                "of the gifts are opened in another round, at most twice. A round looks at the list 60 times: in "
                "a long list the next round goes on where it stopped, and after the last friend at the top again. "
                "The list is at its end when two swipes in a row do not move it any more; names that cannot be read "
                "are passed by. When the list closes on the way, it is opened again, once in a round; the next "
                "round goes on where it was lost. "
                "What was opened and sent today is remembered, so a new start does not visit the same friends again. "
                "A friend whose gift does not open, or after whom the list is gone, is left alone until the next day. "
                "A round of the daily run that did not come off (the friend list did not open or was lost, no "
                "friend could be read on it, or there was an error) comes again 10 minutes later, at most 3 rounds. "
                "With a pattern of *Vivillon* chosen, the bot first reads which country the postcard of a gift comes "
                "from, and pins it to the Postcard Book when that country gives the pattern (experimental).",
        "log": ["gifts: checking friend list", "gift from ", "gift sent to ", "gifts: done (today: ",
                "gifts: friend list not found", "gifts: not one friend was read on the list", "gifts: the list showed a gift from ",
                "gifts: a part of the friend list gave no new name", "gifts: the friend list is gone after ",
                "gifts: this round did not come off", "gifts: it went wrong with ", "vivillon: the postcard of "],
        "pictures": ["g_gifts_start", "g_friend_profile", "g_friend_wrong", "g_gift_selectN", "g_gift_opened", "g_gift_overview",
                     "g_gift_not_opened", "g_gift_closed", "g_gift_pink",
                     "g_send_nobutton", "g_send_stuck", "g_send_failed", "g_friendship_level", "g_gift_none", "g_gifts_no_name", "g_gifts_lost",
                     "g_gifts_not_found", "g_postcard", "g_pin_none", "g_pin_full", "g_pin_failed"],
        "funcs": ["gifts_round", "visit_friend"],
        "stop": "Go back to the map and press Start: the gifts round starts again and skips the friends of "
                "today.",
    },
    {
        "part": "map", "key": "rocket", "title": "Team GO Rocket",
        "when": "*Team GO Rocket at a PokéStop* is on and a Rocket stop is in view: it comes before catching.",
        "does": "Opens that stop, talks to the grunt, takes the recommended party (a third Pokémon when a "
                "slot is empty) and fights: fast attacks, charged attacks with their little game, shields. "
                "With *choose the best three of my own Pokémon* on (experimental), what the grunt says tells its type, "
                "or the name on the screen the leader; LeekDuck knows the Pokémon of each of them. The best three of "
                "the last scan against those are searched in the list by name and CP and take the places of the "
                "recommended ones, when they do clearly better. One with less than half of its HP is left out for "
                "12 hours. When anything does not work out, the party on the screen fights. "
                "Before a leader the game asks *Use your Rocket Radar?*: that gets YES, and when the question stays it "
                "is closed and the battle is given up. "
                "Afterwards the Shadow Pokémon is caught by the normal play. A lost fight is closed with DONE, never "
                "REMATCH, and that stop is left alone for 30 minutes. With *give the Pokémon of my party a Max Revive* on "
                "(experimental), the bot opens the bag at the next look at the map, taps Max Revive (or Revive, when there "
                "is no Max Revive) and then the ones that fought, by their CP, and goes back to the map. REVIVE ALL is never "
                "tapped, and when more in the list have that CP than fought with it, none of those gets one. A party that the game does not take "
                "is left by the round button with the door. With the option off, a Rocket stop is left alone for "
                "30 minutes. While the Pokémon storage is full the game refuses the fight: the stop is only spun then, "
                "and left alone for 30 minutes when the game says so instead of opening it. When the game says so at "
                "BATTLE, its notice is closed with the X (never MANAGE POKÉMON) and there is no battle for 30 minutes. "
                "Nor is there after three battles in a row that did not work out.",
        "log": ["Team GO Rocket at the stop - battling", "rocket: this is ", "rocket: better against ",
                "rocket: no better party against ", "rocket: 'Use your Rocket Radar?'", "rocket: USE THIS PARTY",
                "rocket: the fight has started",
                "rocket: fight ended after ", "rocket: the fight was lost", "rocket: back on the map",
                "revive: looking in the bag for a ", "revive: no Revive and no Max Revive in the bag",
                "rocket: the party was not taken",
                "no battles with Team GO Rocket for ", "Team Rocket - not battling"],
        "pictures": ["g_rocket", "g_rocket_sN", "g_rocket_list", "g_revive_bag", "g_revive_list", "g_revive_unread", "g_revive_tap"],
        "funcs": ["rocket_battle", "choose_party", "rocket_fight", "revive_fainted"],
        "stop": "Finish or leave the fight by hand, go back to the map and press Start. A stop that went wrong "
                "is left alone for 30 minutes.",
    },
    {
        "part": "map", "key": "find-pokemon", "title": "A Pokémon on the map",
        "when": "*Catch wild Pokémon* is on and the map shows a Pokémon.",
        "does": "The Pokémon is looked at a second time on a new picture (an effect that flashes by is gone "
                "then) and tapped. What stands at the foot of a PokéStop (a decoration of an event) is not tapped. What "
                "is far away, close to the horizon, is not tapped either: it does not open from there. Low in front of "
                "your trainer a tap hardly ever opens anything: the camera is turned first. A "
                "screen that is not known yet after the tap is looked at again, at most 3 times. When no catch screen "
                "opens (your buddy, a Pokémon that left), that place is left alone for 5 minutes, or for 30 when nothing "
                "opened there before either. A Pokémon that is clearly in view there is still tapped when what was tapped "
                "before was not clear: the camera turns, so it is another place on the map.",
        "log": ["Pokémon on map (", "gone at second look", "the screen after the tap is not known yet",
                "no encounter after tapping"],
        "pictures": ["g_pokemon_kaart", "g_look1", "g_look2", "g_pokemon_na_tik"],
        "funcs": ["do_map"],
        "stop": "Close what is open and press Start: the bot looks at the map again.",
    },
    {
        "part": "map", "key": "catch", "title": "Catching",
        "when": "The catch screen is open.",
        "does": "Feeds a berry when one is allowed, aims at the ring (*Throw*: Realistic, Nice, Great, "
                "Excellent) and throws, at most 8 balls, then runs away. After two balls that fell short "
                "at the same Pokémon it throws further with every ball.",
        "log": ["encounter opened", " thrown", "too many misses - running away", "berry fed"],
        "pictures": ["g_vangscherm", "g_berries", "g_richten", "g_ring_N", "g_ring_unreadable_N",
                     "g_ring_none_N", "g_flight_N", "g_catch_result", "g_catch_wait", "g_berry_open"],
        "funcs": ["do_encounter", "throw_ball"],
        "stop": "Finish the catch by hand (or run away) and press Start.",
    },
    {
        "part": "map", "key": "spin", "title": "PokéStops",
        "when": "*Spin PokéStops* is on and an unspun stop is in view (and no Pokémon to catch first).",
        "does": "Opens the stop, swipes the photo until the ring (or a good part of it) turns purple and closes it. A stop "
                "that takes no spin is closed again. Now and then the game takes no spin for a while, also of a stop "
                "next to the trainer: after two in a row the bot leaves the stops alone for 10 minutes. When a "
                "pink message comes up the bot asks the main menu whether the bag is full (the message can also be *Try again "
                "later*). A full bag is cleaned up at once (at most every 20 minutes) or the spinning pauses for 30 minutes.",
        "log": ["PokéStop on map (", "stop spun", "stop already spun", "spin failed (", "spin refused (",
                "the PokéStops take no spin now (", "BAG FULL at the PokéStop - cleaning up the bag now", "BAG FULL - clean up your bag"],
        "pictures": ["g_spin_failed"],
        "funcs": ["do_pokestop"],
        "stop": "Close the stop and press Start.",
    },
    {
        "part": "map", "key": "look-around", "title": "Looking around",
        "when": "Nothing to do in view.",
        "does": "The camera is turned a little at a time, a bit more than a full circle per round, with swipes "
                "of random length and speed (*Look around like a person*). After a round without anything the "
                "bot waits a few seconds and starts a new one.",
        "log": ["no Pokémon in view - rotating camera"],
        "pictures": ["g_map_none"],
        "funcs": ["do_map", "rotate_swipe"],
        "stop": "Nothing to do: the bot is on the map. When it never finds anything, look at `g_map_none.png`: "
                "is the map dark, is something in front of it?",
    },
    {
        "part": "between", "key": "storage-full", "title": "Pokémon storage or bag full",
        "when": "The Poké Ball button on the map turns gold (storage full), the main menu says FULL, or a stop says the bag is full.",
        "does": "With a full storage catching pauses for 30 minutes (and with *Spin PokéStops when the storage "
                "is full* only stops are spun). Only you can make room, so AIPlaysAll tells it: in the log and, with "
                "a ping, in Discord (tag *Stuck*), again after a day while it is still full. In between the log says it once each time that the app is "
                "played. When it reads that 20 places or fewer are left, it tells that once too. When both are full the bag is "
                "cleaned up first, as often as there is something to throw away; if that frees nothing and *Close the game when both are full* is on, the game is closed: in a daily run the "
                "next app comes, otherwise the bot waits until you open the game again.",
        "log": ["POKÉMON STORAGE FULL", "POKÉMON STORAGE AND BAG FULL", "catching re-enabled"],
        "pictures": ["g_opslag_vol"],
        "funcs": ["pause_catching", "check_all_full", "storage_full", "box_full_ball"],
        "stop": "Transfer Pokémon or make room in the bag, open the game and press Start.",
    },
    {
        "part": "between", "key": "popups", "title": "Pop-ups",
        "when": "Any time.",
        "does": "A news card gets DISMISS, the safety notice OK, \"you are going too fast\" I'M A PASSENGER, a "
                "group question CANCEL, and the Weekly Challenge or group screen is closed with its X (or Back "
                "when the X does not work); an invitation for the Weekly Challenge gets MAYBE LATER. A finished Weekly "
                "Challenge gets CLAIM REWARDS (Back after 3 tries, e.g. a full bag) and the Great Friends screen after it "
                "CONTINUE. The question about a new version gets CONTINUE, never its green button. Other menus are left "
                "with Back, and with their round X when Back does not close them.",
        "log": ["news popup - tapping DISMISS", "startup safety notice - tapping OK", "group question",
                "Weekly Challenge / group screen", "Weekly Challenge finished - tapping CLAIM REWARDS",
                "Weekly Challenge: CLAIM REWARDS did not work", "a screen with only CONTINUE at the bottom",
                "a card of the game is in the way - tapping ", "Pokémon GO asks whether it may be updated"],
        "pictures": ["g_group_screen", "g_battle_card"],
        "funcs": ["news_popup", "safety_notice", "leave_group_screen", "weekly_result", "close_card", "way_out", "tap_button"],
        "stop": "Close the screen by hand and press Start. Send `g_group_screen.png` when a screen keeps "
                "coming back.",
    },
    {
        "part": "between", "key": "stuck", "title": "Stuck: the game is started again",
        "when": "The same screen (not the map) 12 times in a row, or away from the map for 5 minutes.",
        "does": "Pokémon GO is closed and started again (as in *Starting the app*), then play goes on. In a "
                "daily run a step that hangs for 15 minutes restarts the bot.",
        "log": ["stuck on '", "not back on the map for ", "restarting Pokémon GO"],
        "pictures": ["g_stuck"],
        "funcs": ["step", "watchdog"],
        "stop": "Usually nothing: it carries on by itself. When it keeps happening, look at `g_stuck.png` "
                "and the screen name in the line (the table below).",
    },
    {
        "part": "between", "key": "heat", "title": "Too hot",
        "when": "*Pause when the phone gets too hot* is on and the phone reaches 43 °C.",
        "does": "The bot waits until it has cooled down, then goes on.",
        "log": ["heat: ", "pausing until it is below", "heat: going on after "],
        "pictures": [],
        "funcs": ["heat_wait"],
        "stop": "Nothing: it goes on by itself. Take the phone out of its case or out of the sun.",
    },
    {
        "part": "end", "key": "app-end", "title": "The end of an app",
        "when": "The time of the run is up, the time of this app is up (its own minutes, or an equal share of the run "
                "time), an event is over, or both storage and bag are full.",
        "does": "A catch that is going on is finished first (at most 2.5 minutes), then the game is closed. "
                "The next app of the run starts (back to *Starting the app*), or the run ends and waits for "
                "the next start time.",
        "log": ["finished", "the run time of ", "on to the next app", "finishing this catch first"],
        "pictures": [],
        "funcs": ["finish_catch", "close_game_completely"],
        "stop": "Nothing to do. The log line \"daily run: ... of ... min played\" says how far the run is.",
    },
]

# The screen of each step: the picture that shows where the bot stands (a g_*.png of a step; a step that saves
# none of its own borrows the one of the same screen, e.g. the map). In the
# repository it is docs/images/go-autoplay/<name>.jpg (made small, with names painted black, by tools/autoplay_pictures.py
# from a real run); --local shows the user's own one.
SHOT = {
    "app-start": "g_map_none",
    "layout": "g_map_none",
    "bag": "g_bag_menu",
    "go-pass": "g_quest_rewards",
    "gifts": "g_gifts_start",
    "rocket": "g_rocket_s0",
    "find-pokemon": "g_pokemon_kaart",
    "catch": "g_vangscherm",
    "spin": "g_pokemon_na_tik",
    "look-around": "g_map_none",
    "storage-full": "g_bag_menu",
    "popups": "g_group_screen",
    "stuck": "g_stuck",
    "gbl": "g_battle_party",
}
# More pictures of a step, after its screen.
MORE = {
    "bag": ["g_bag_s1", "g_bag_discard_1"],
    "go-pass": ["g_quest_0"],
    "gifts": ["g_friend_profile"],
    "rocket": ["g_rocket"],
    "find-pokemon": ["g_look1"],
    "catch": ["g_berries", "g_ring_1"],
}
# Where the run goes on after the step (the start point when you press Start again is always the map).
NEXT = {
    "program-start": "Waiting for the start time, or straight to the battles / starting the app.",
    "daily-wait": "Starting the app (the first app that is not done today).",
    "app-start": "The layout check, then the bag and the battles (only when chosen) or the GO Pass, the bag and the gifts.",
    "layout": "The GO Pass, the bag and the gifts.",
    "parties": "The battles (only when chosen), then the GO Pass, the bag and the gifts.",
    "gbl": "Starting the app again for the normal play of this app.",
    "go-pass": "The bag (at the start of an app), otherwise back to what it was doing on the map.",
    "bag": "The gifts.",
    "eggs": "Back to the map.",
    "gifts": "The map: Team GO Rocket, Pokémon, PokéStops.",
    "rocket": "Catching the Shadow Pokémon, then the map.",
    "find-pokemon": "Catching (or, when nothing opened, the map).",
    "catch": "The map.",
    "spin": "The map.",
    "look-around": "The map: whatever is in view after turning.",
    "storage-full": "The map (only spinning), the next app, or waiting until you open the game.",
    "popups": "The map.",
    "stuck": "Starting the app, then the map.",
    "heat": "What it was doing.",
    "app-end": "Starting the next app, or waiting for the next start time.",
}
IMAGES = os.path.join(REPO, "docs", "images", "go-autoplay")


# Pictures that the code saves outside Auto play (the other programs and the tests): they need no step.
OTHER_PICTURES = {
    "g_test": "One part of the bot",
    "g_test_start": "One part of the bot",
    "g_test_end": "One part of the bot",
    "g_look_shot": "One part of the bot (looking: video against screenshots)",
    "g_look_video": "One part of the bot (looking: video against screenshots)",
    "g_leagues": "Your Pokémon and teams",
    "g_moves": "Your Pokémon and teams",
    "g_storage": "One part of the bot (Pokémon storage)",
    "g_storage_result": "One part of the bot (Pokémon storage)",
    "g_stream": "One part of the bot (live video)",
    "g_scan_appraise": "Your Pokémon and teams (scan)",
    "g_scan_lost": "Your Pokémon and teams (scan)",
    "g_scan_menu": "Your Pokémon and teams (scan)",
    "g_scan_nocp": "Your Pokémon and teams (scan)",
    "g_scan_page": "Your Pokémon and teams (scan)",
    "g_scan_unreadN": "Your Pokémon and teams (scan)",
    "g_add_friend_none": "Vivillon friends",
    "g_add_friend_field": "Vivillon friends",
    "g_friend_already": "Vivillon friends",
    "g_friend_confirm": "Vivillon friends",
    "g_friend_limit": "Vivillon friends",
    "g_friend_no_send": "Vivillon friends",
    "g_friend_refused": "Vivillon friends",
    "g_friend_send": "Vivillon friends",
    "g_friend_sent": "Vivillon friends",
    "g_friend_trouble": "Vivillon friends",
    "g_friend_unknown": "Vivillon friends",
    "g_tag_create": "Your Pokémon and teams (tags)",
    "g_tag_done": "Your Pokémon and teams (tags)",
    "g_tag_form": "Your Pokémon and teams (tags)",
    "g_tag_page": "Your Pokémon and teams (tags)",
    "g_tag_pick": "Your Pokémon and teams (tags)",
    "g_tag_refusedN": "Your Pokémon and teams (tags)",
}

# What the screen classifier's names mean (they are in the log: "stuck on 'menusScreen'").
SCREEN_TEXT = {
    "areneScreen": "a gym",
    "eggScreen": "an egg hatching",
    "encounterScreen": "the catch screen",
    "mapScreen": "the map",
    "menusScreen": "a menu (main menu, bag, friends, settings, ...)",
    "pokestopScreen": "a PokéStop",
    "rewardScreen": "a reward or result with a button (TOTAL XP after a catch, ...)",
    "rocketScreen": "Team GO Rocket",
    "summaryScreen": "the Pokémon's page after a catch",
    "unknown screen": "a screen the classifier is not sure of (with a ball ready to throw it counts as the catch screen)",
}


# ---------------------------------------------------------------- reading the code

def read(path):
    with open(path, encoding="utf-8", newline="") as f:
        return f.read()


def picture_key(name):
    """A picture name in the code: g_bag_discard_{len(done)} / g_bag_discard_%1 -> g_bag_discard_N."""
    return re.sub(r"\{[^}]*\}|%\d", "N", name)


def file_keys(name):
    """The names in the code that a saved file can come from: g_look1 itself, or g_bag_discard_3 -> g_bag_discard_N."""
    return [name, re.sub(r"\d+$", "N", name)]


class Code:
    def __init__(self):
        self.cpp = "".join(read(f) for f in sorted(glob.glob(os.path.join(CPP_DIR, "AIPlaysAll_PokemonGo*.cpp"))))
        #  The screens of the classifier: SCREENS of AIPlaysAll_PokemonGoModels.cpp.
        found = re.search(r"SCREENS\[\d+\]\s*=\s*\{([^}]*)\}", read(os.path.join(CPP_DIR, "AIPlaysAll_PokemonGoModels.cpp")))
        self.screens = re.findall(r'"([^"]+)"', found.group(1)) if found else []
        cpp = re.findall(r'save_picture\(\s*(?:QString\()?"(g_[^"]+?)\.png"', self.cpp)
        self.pictures = {picture_key(p) for p in cpp}

    def has_function(self, name):
        return re.search(r"\b" + re.escape(name) + r"\s*\(", self.cpp) is not None

    def problems(self):
        out = []
        known = set()
        for p in POINTS:
            for f in p["funcs"]:
                if not self.has_function(f):
                    out.append(f"step '{p['key']}': the C++ code has no function {f}()")
            for line in p["log"]:
                if line not in self.cpp:
                    out.append(f"step '{p['key']}': the log line \"{line}\" is not in the C++ port")
            for pic in p["pictures"]:
                known.add(pic)
                if pic not in self.pictures:
                    out.append(f"step '{p['key']}': no code saves {pic}.png")
        for pic in sorted(self.pictures - known - set(OTHER_PICTURES)):
            out.append(f"{pic}.png is saved by the code but belongs to no step (POINTS) and not to OTHER_PICTURES")
        steps = {p["key"]: p for p in POINTS}
        for key, pic in list(SHOT.items()) + [(k, x) for k, v in MORE.items() for x in v]:
            if key not in steps:
                out.append(f"SHOT/MORE: no step '{key}'")
            elif not any(pic in q["pictures"] or file_keys(pic)[1] in q["pictures"] for q in POINTS):
                out.append(f"SHOT/MORE: {pic}.png is not a picture of any step")
        for key in steps:
            if key not in NEXT:
                out.append(f"the step '{key}' has no NEXT")
        if os.path.isdir(IMAGES):
            named = set(SHOT.values()) | {x for v in MORE.values() for x in v}
            for f in sorted(os.listdir(IMAGES)):
                if os.path.splitext(f)[0] not in named:
                    out.append(f"docs/images/go-autoplay/{f} is not the picture of any step (SHOT/MORE)")
        for name in self.screens:
            if name not in SCREEN_TEXT:
                out.append(f"the screen '{name}' of SCREENS (AIPlaysAll_PokemonGoModels.cpp) has no text in SCREEN_TEXT")
        return out


# ---------------------------------------------------------------- the options of the program

def _balanced(text, start):
    """The text inside the parentheses that open at text[start] ('(')."""
    depth, i, quote = 0, start, False
    while i < len(text):
        c = text[i]
        if quote:
            if c == "\\":
                i += 1
            elif c == '"':
                quote = False
        elif c == '"':
            quote = True
        elif c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                return text[start + 1:i]
        i += 1
    raise ValueError("unbalanced parentheses")


def _strings(args):
    """The first group of string literals (C++ joins neighbours into one), and where it ends."""
    m = re.search(r'"((?:[^"\\]|\\.)*)"(?:\s*"((?:[^"\\]|\\.)*)")*', args)
    if not m:
        return "", 0
    parts = re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(0))
    return "".join(parts).replace('\\"', '"'), m.end()


def _plain(text):
    text = re.sub(r"<b>(.*?)</b>", r"**\1**", text).replace("<br>", " ")
    return re.sub(r"<[^>]+>", "", text).strip()


def program_options():
    """[(name, label, default)] of Auto play, in the order the program shows them."""
    src = read(PROGRAM)
    body = src[src.index("case Kind::SERVICE:", src.index("PA_ADD_OPTION(SETUP_TEXT)")):]
    body = body[:body.index("break;")]
    names = re.findall(r"PA_ADD_OPTION\((\w+)\)", body)
    rows = []
    for name in names:
        m = re.search(r"\n\s*,\s*" + name + r"\(", src)
        if not m:
            raise ValueError(f"the option {name} is not built in the constructor")
        args = _balanced(src, m.end() - 1)
        label, end = _strings(args)
        rest = args[end:]
        default = ""
        d = re.search(r"LockMode::\w+\s*,\s*([^,\n]+)", rest)
        if d:
            value = re.sub(r"//.*", "", d.group(1)).strip()
            if value in ("true", "false"):
                default = "on" if value == "true" else "off"
            elif re.fullmatch(r"-?\d+", value):
                default = "None" if value == "0" and "_database(true)" in rest else value
            elif value.startswith('"'):
                default = _strings(value)[0] or "(empty)"
            elif "::" in value:
                e = re.search(r"\{\s*" + re.escape(value) + r'\s*,\s*"[^"]*"\s*,\s*"([^"]*)"\s*\}', rest)
                default = e.group(1) if e else value.split("::")[-1].title()
        rows.append((name, _plain(label), default))
    return rows


def options_table():
    L = [OPTIONS_BEGIN, "", "| Option, as the program shows it | Default |", "|---|---|"]
    for _, label, default in program_options():
        L.append(f"| {label.replace('|', '/')} | {default or '-'} |")
    L += ["", OPTIONS_END]
    return L


# ---------------------------------------------------------------- the pages

def anchor(p):
    return p["key"]


def pictures_text(p):
    if not p["pictures"]:
        return "none"
    return ", ".join(f"`{x.replace('N', '<n>') if x.endswith('N') else x}.png`" for x in p["pictures"])


def steps_page():
    L = []
    L.append("<!-- Made by Mobile/tools/autoplay_guide.py from the C++ code. Do not edit by hand: "
             "change the script and run it again. -->")
    L.append("")
    L.append("# Pokémon GO Auto play: the steps")
    L.append("")
    L.append("Every step that Auto play goes through, in the order of a run, with the lines it writes in the log "
             "and the picture it saves at that point. Use it to see where the bot is, and where to go on after a "
             "stop or something odd. How to set up Auto play and what the options mean: "
             "[the Auto play guide](GO-AUTOPLAY.md).")
    L.append("")
    L.append("## Finding where the bot was")
    L.append("")
    L.append("1. **The log.** Each step below lists pieces of the lines it writes. Search the log (the tab "
             "**Log** of the program, or the whole log) for the last of them.")
    L.append("2. **The pictures.** At each step the program saves what the phone showed, in the program's "
             "folder under `PokemonGo/pictures/`. A picture is "
             "overwritten the next time the same step comes, so the newest one is the last time. Sort the "
             "folder by date: the newest pictures are the last steps. `<n>` in a name is a number "
             "(`g_bag_discard_1.png`, `g_bag_discard_2.png`, ...).")
    L.append("3. **Your own page with pictures.** `python3 Mobile/tools/autoplay_guide.py --local "
             "<program folder>/PokemonGo` makes `AutoPlay-steps.html` there: this list with your own "
             "pictures next to each step. The pictures on this page are from a real run, made small, with the "
             "names of PokéStops, friends and the trainer painted black.")
    L.append("4. **Going on.** Auto play always starts again from the map. Bring the game back to the map "
             "(close what is open), then press Start. What is already done is remembered: the gifts of "
             "today, the battles of today (the BATTLE button is grey) and the GO Pass rewards. In a run of "
             "every app, switch *Begin a run right away* off first: the run then goes on with the app that "
             "was playing and skips the ones that were finished (with it on, Start begins a fresh run). The "
             "step below says what else to do.")
    L.append("")
    L.append("## The steps")
    L.append("")
    for key, title in PARTS:
        L.append(f"- **{title}**: " + ", ".join(f"[{p['title']}](#{anchor(p)})" for p in POINTS if p["part"] == key))
    L.append("")
    for key, title in PARTS:
        L.append(f"## {title}")
        L.append("")
        for p in POINTS:
            if p["part"] != key:
                continue
            L.append(f'<a id="{anchor(p)}"></a>')
            L.append("")
            L.append(f"### {p['title']}")
            L.append("")
            pics = [x for x in [SHOT.get(p["key"])] + MORE.get(p["key"], [])
                    if x and os.path.exists(os.path.join(IMAGES, x + ".jpg"))]
            if pics:
                L.append(" ".join(f'<img src="images/go-autoplay/{x}.jpg" width="{220 if i == 0 else 150}" '
                                  f'alt="{x}.png">' for i, x in enumerate(pics)))
                L.append("")
            L.append(f"**When:** {p['when']}")
            L.append("")
            L.append(p["does"])
            L.append("")
            if p["log"]:
                L.append("**In the log:** " + ", ".join(f"`{x.strip()}`" for x in p["log"]))
                L.append("")
            L.append("**Picture:** " + pictures_text(p))
            L.append("")
            L.append(f"**Then:** {NEXT[p['key']]}")
            L.append("")
            L.append(f"**If it stops here:** {p['stop']}")
            L.append("")
    L.append("## The names of the screens in the log")
    L.append("")
    L.append("Lines like \"stuck on 'menusScreen'\" name the screen as the bot's screen classifier sees it.")
    L.append("")
    L.append("| In the log | The screen |")
    L.append("|---|---|")
    for name in Code().screens + ["unknown screen"]:
        L.append(f"| `{name}` | {SCREEN_TEXT.get(name, '')} |")
    L.append("")
    L.append("## Pictures of other programs")
    L.append("")
    L.append("These are saved in the same folder by the other Pokémon GO programs, not by Auto play: "
             + ", ".join(f"`{k.replace('N', '<n>') if k.endswith('N') else k}.png` ({v})"
                         for k, v in sorted(OTHER_PICTURES.items())) + ".")
    L.append("")
    return "\r\n".join(L)


def handbook_with_options(text):
    if OPTIONS_BEGIN not in text or OPTIONS_END not in text:
        raise ValueError(f"{HANDBOOK} has no options block ({OPTIONS_BEGIN} ... {OPTIONS_END})")
    a = text.index(OPTIONS_BEGIN)
    b = text.index(OPTIONS_END) + len(OPTIONS_END)
    return text[:a] + "\r\n".join(options_table()) + text[b:]


def _md(text):
    """The little Markdown of the steps (*option*, `file`, [text](link)) as HTML."""
    text = html.escape(text, quote=False)
    text = re.sub(r"`([^`]+)`", r"<code>\1</code>", text)
    text = re.sub(r"\*\*([^*]+)\*\*", r"<b>\1</b>", text)
    text = re.sub(r"\*([^*]+)\*", r"<i>\1</i>", text)
    return re.sub(r"\[([^\]]+)\]\(([^)]+)\)", r"\1", text)


def local_page(folder):
    pics = os.path.join(folder, "pictures")
    have = {}
    if os.path.isdir(pics):
        for f in os.listdir(pics):
            if f.startswith("g_") and f.endswith(".png"):
                for k in file_keys(f[:-4]):
                    have.setdefault(k, []).append(f)
    for k in have:
        have[k] = sorted(set(have[k]))
        have[k].sort(key=lambda f: -os.path.getmtime(os.path.join(pics, f)))
    import time
    H = ["<!DOCTYPE html>", '<html lang="en"><head><meta charset="utf-8">',
         "<title>Pokémon GO Auto play: the steps</title>",
         "<style>body{font-family:Segoe UI,Arial,sans-serif;max-width:1100px;margin:2em auto;padding:0 1em;"
         "background:#f6f8fb;color:#1b2430}h2{border-bottom:2px solid #2f6fdb;padding-bottom:.2em}"
         ".step{background:#fff;border-radius:8px;padding:1em 1.2em;margin:1em 0;box-shadow:0 1px 3px #0002}"
         ".pics{display:flex;flex-wrap:wrap;gap:.8em}figure{margin:0;width:180px}"
         "figure img{width:180px;border-radius:6px;border:1px solid #ccd}figcaption{font-size:.8em;"
         "word-break:break-all}code{background:#eef2f8;padding:0 .2em;border-radius:3px}"
         ".none{color:#777;font-size:.9em}.main{display:flex;gap:1em;align-items:flex-start;margin:.5em 0 1em}"
         ".main img{width:320px;border-radius:8px;border:2px solid #2f6fdb}</style></head><body>",
         "<h1>Pokémon GO Auto play: the steps</h1>",
         f"<p>Your own pictures from <code>{html.escape(pics)}</code>, newest first, next to each step of a run. "
         f"Made {time.strftime('%Y-%m-%d %H:%M')}. Run the script again to see newer pictures.</p>"]
    for key, title in PARTS:
        H.append(f"<h2>{html.escape(title)}</h2>")
        for p in POINTS:
            if p["part"] != key:
                continue
            H.append(f'<div class="step" id="{anchor(p)}"><h3>{html.escape(p["title"])}</h3>')
            H.append(f"<p><b>When:</b> {_md(p['when'])}</p><p>{_md(p['does'])}</p>")
            if p["log"]:
                H.append("<p><b>In the log:</b> " + ", ".join(f"<code>{html.escape(x.strip())}</code>" for x in p["log"]) + "</p>")
            H.append(f"<p><b>Then:</b> {_md(NEXT[p['key']])}</p>")
            H.append(f"<p><b>If it stops here:</b> {_md(p['stop'])}</p>")
            shot = SHOT.get(p["key"])
            main = have.get(shot, [])[:1] if shot else []
            if not main and shot and os.path.exists(os.path.join(IMAGES, shot + ".jpg")):
                main = []
            if main:
                f = main[0]
                H.append(f'<div class="main"><a href="pictures/{html.escape(f)}"><img src="pictures/{html.escape(f)}"></a>'
                         f'<p><b>The screen here</b><br>{html.escape(f)}</p></div>')
            files = list(dict.fromkeys(f for pic in p["pictures"] for f in have.get(pic, []) if f not in main))
            if files:
                H.append('<div class="pics">')
                for f in files:
                    when = time.strftime("%d %b %H:%M", time.localtime(os.path.getmtime(os.path.join(pics, f))))
                    H.append(f'<figure><a href="pictures/{html.escape(f)}"><img src="pictures/{html.escape(f)}" '
                             f'loading="lazy"></a><figcaption>{html.escape(f)}<br>{when}</figcaption></figure>')
                H.append("</div>")
            elif p["pictures"]:
                H.append('<p class="none">No picture of this step yet: ' + _md(pictures_text(p)) + "</p>")
            H.append("</div>")
    H.append("</body></html>")
    out = os.path.join(folder, "AutoPlay-steps.html")
    with open(out, "w", encoding="utf-8") as f:
        f.write("\n".join(H))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--check", action="store_true", help="write nothing; exit 1 when a page is not up to date")
    ap.add_argument("--local", metavar="FOLDER", help="the program's PokemonGo folder: write AutoPlay-steps.html there")
    a = ap.parse_args()
    problems = Code().problems()
    for p in problems:
        print("PROBLEM: " + p)
    if a.local:
        print(local_page(a.local))
        return 1 if problems else 0
    steps = steps_page()
    handbook = handbook_with_options(read(HANDBOOK))
    stale = []
    for path, text in ((STEPS_OUT, steps), (HANDBOOK, handbook)):
        old = read(path) if os.path.exists(path) else None
        if old != text:
            stale.append(path)
            if not a.check:
                with open(path, "w", encoding="utf-8", newline="") as f:
                    f.write(text)
    if a.check:
        for path in stale:
            print(os.path.relpath(path, REPO) + " is not up to date: run Mobile/tools/autoplay_guide.py.")
        return 1 if problems or stale else 0
    for path in stale:
        print("written: " + os.path.relpath(path, REPO))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
