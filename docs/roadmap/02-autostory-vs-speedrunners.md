Part of the [AIPlaysAll roadmap](../../ROADMAP.md).

## 2. Can the AutoStory match a speedrunner?

Not today, and not by a small change. The numbers:

| | Time |
|---|---|
| World record, Any% Glitchless (pokeguy, with Squirtle) | 1 h 59 min 34 s |
| AutoStory, second playthrough with Charmander, new game to the Hall of Fame (measured from the logs of 8 to 13 November, 34 runs; the Champion fell on 13 November at 01:49) | 56.9 hours of play |
| of which training levels in the grass (11 segments) | 45.8 hours |
| of which the route itself: walking, talking, the trainers on the way, the gyms, shopping, retries after a failure | 11.2 hours |
| of which the Elite Four and the Champion, each beaten at the first try | 0.9 hours |

So a whole story takes 57 hours, some 29 times the record. Four fifths of that is training:

| Training for | Hours | Levels asked for |
|---|---|---|
| Brock (Routes 1 and 2) | 3.3 | Charmander 18 |
| The rival in Cerulean | 1.3 | 25 |
| Misty | 4.3 | 34 |
| Erika (with Electrode and Vaporeon) | 8.3 | Charizard 36, Electrode 25, Vaporeon 30 |
| Koga | 4.4 | 50, 33, 35 |
| Sabrina (with Lapras) | 1.7 | 47, Lapras 32 |
| Blaine | 7.0 | 52, the team 42 |
| Giovanni | 5.6 | 66, the team 47 |
| The League | 9.8 (11.3 in the first playthrough) | 74, the team 58 |

A speedrunner does not train at all. The published routes ([Squirtle](https://www.speedrun.com/pkmnfrlg/guide/rps95), [Charmander](https://www.speedrun.com/pkmnfrlg/guides/wardh)) take their levels from the trainers on the way and a handful of Rare Candies, and win the hard fights with items bought on the 5th floor of the Celadon Department Store (the Charmander route: 22 X Special, 5 X Defend, 1 to 3 X Speed, 2 X Accuracy, 3 Guard Spec). The Charmander route meets Erika at level 34, Giovanni in Silph Co. at 43 and leaves Fuchsia at 48. They also reset the run when a fight goes wrong; the program cannot count on luck, so it levels until the fight is safe.

What would bring the time down, in the order of what it gains for the work it takes:

1. **X items instead of levels.** Buy the route's X items in Celadon, use them at the start of the gym leaders', Giovanni's, the rival's and the League's fights, and ask for the route's levels instead of today's. Save before each of those fights (the program does); after a loss, try again, and only after a second loss train three levels. Estimate: 5 to 10 hours of training left instead of 46.
   **Built as the option "X items instead of training" (experimental, December 2026, not tried on a console).** The simulation (`frlg_storygen x-items-sim`) does not back the estimate: a turn spent on an item is a free hit for the foe, so used at the start of every fight the items lose more battles than they win. Used against the one Pokemon of each fight that hurts the lead least, they bring the trainings from Erika to Giovanni down by 12 levels with Charmander (Koga 50 to 47, Sabrina 47 to 45, Blaine 52 to 46, Giovanni 66 to 65), 20 with Squirtle (Erika 44 to 42, Sabrina 55 to 49, Blaine 55 to 43) and 1 with Bulbasaur (Erika 40 to 39); the League is unchanged (the team plays there). That is perhaps one to three hours of a run, not 40. The levels the plan asks for are already close to the lowest at which the lead wins alone (the 70% of `battle_sim.py`); a larger saving needs other play (the speedrunners' resets, or training to a lower win rate and trying again).
2. **Only the lead trains.** Electrode, Vaporeon and Lapras are there for the League's match-ups. With X items the lead can carry the League; the team then only needs to exist for Surf, Strength and Fly.
   **Checked in December 2026: it does not hold.** `frlg_storygen team-sim --gauntlet` with Charmander's line alone gets through the League 0 times in 200 at level 74, 80 and 85 (Lorelei, Lance and the Champion stop it), against 90% for the team of the plan; the X items leave the League unchanged (point 1). The team's training stays.
   **Built as the option "Short story" (experimental, December 2026, not tried on a console).** What does hold is the lead with Lapras: some two thirds of the training hours are the team's, and with the lead at 78 and Lapras at 54 the two win the League in one go 77 times in 100 in the simulation, 88 with up to three tries at a room (the program counted each tried room as lost before, and trained). So with the option only the lead trains, and Lapras once, for the League. (The untrained ones are still the reserve in the gyms, a weak one: against Blaine the lead goes to 59 instead of 52 for it.) Calculated from the measured times of the December runs that takes 13 to 20 hours off the story (its training goes from some 45 hours to 25; Lapras is 7 of those). The trainings carry what the option changes in the numbers of their own steps, so no step moves and a save fits both ways.
   **Squirtle and Bulbasaur (same option, same month)** needed better moves first: with the ones the story gives them the lead and Lapras win the League far less often. So Blastoise learns Surf (HM03) and Water Pulse (TM03, from Misty) after the Safari Zone, Venusaur Return (TM27, from the girl upstairs in the gate north of Route 12) after the Pokemon Tower and Earthquake (TM26) after Giovanni, and all three leads use the hidden Max Elixir of Route 23 after Bruno. These are steps of their own after the last save of a segment, skipped without the option. A few trainings of the team stay, where the lead alone loses too often to a gym or the rival (Eevee's evolution for Koga; Lapras for Blaine with Bulbasaur, for Giovanni with Squirtle). Simulated Leagues without a loss, and with up to three tries at a room: Squirtle at 70 with Lapras at 50, 76 and 97 in 100; Bulbasaur 78 and 50, 77 and 96; Charmander 78 and 54, now with the Max Elixir, 81 and 90. Training goes from some 34 to 45 hours to 20 to 25 with Squirtle (14 to 20 hours off), and from 34 to 43 to 26 to 32 with Bulbasaur (8 to 11 off).
3. **Running by default.** The option "Running (experimental)" halves the walking time on the maps that allow it. It needs a run from start to end without getting lost before it can be the default.
4. **The Switch versions' fanfare skip.** Opening and closing the help menu with L at the right moment skips a fanfare (2.68 seconds each, up to a minute and a half in a run, found by iamClemi in March 2026). Small, but free once the timing is known.
5. **A leaner route.** Leave out the trainers and item detours the speedrun routes leave out, and replace screen checks by fixed timing where a mistake cannot happen.

With 1 to 3 the story should come under 20 hours; with 4 and 5 perhaps under 12. A separate speed mode that walks by the clock, like a tool-assisted run, could come near 3 or 4 hours, but every step of it would have to be tested on the console, and it would stop at the first dropped button press. The record itself is the best of thousands of human attempts with the fastest starter; a program that has to finish every time will stay behind it.

6. **Richer training spots (Route 21 built for Charmander, 21 December 2026; the rest an idea).** EXP per wild battle in Gen 3 is the foe's base EXP times its level over 7, whatever the lead's level. Averaged over the encounter tables of FireRed (a throwaway count on the decompilation): the Pokemon Mansion, where Blaine and Giovanni are trained for (5 + 7 hours with Charmander), gives 457 a battle at levels 26 to 36, one battle in some 26 steps (encounter rate 7). Route 21, a Surf away from the Cinnabar Pokemon Center, has only TANGELA (base EXP 166), levels 17 to 28: 534 a battle, one in some 13 steps (rate 14), and Fire hits it twice as hard. With the battle lengths of the December logs (about 50 s, plus the steps) that is some 40% more EXP an hour for a Fire lead, perhaps three hours of a Charmander story; for Electrode and Vaporeon (resisted by Grass) it is worse, so the team would train elsewhere. Likewise Diglett's Cave (231 a battle, rate 5, next to Route 11) against Route 11 (136, rate 21) before Surge, for a lead that is not weak to Ground. Each is a change of the route for one starter and needs the generator's grind over water and a test run. **Built (21 December 2026, not yet run on a console):** with Charmander, all training for Blaine and Giovanni (the lead and Electrode, Vaporeon, Lapras) is on Route 21 North, the grass south of Pallet Town. The routes go from the Viridian City Pokemon Center (Route 1, Pallet Town, then a few tiles of Surf: the grass cannot be reached on foot), so the training routes of a GRIND step may now hold a Surf start (StoryScript::LEG_SURF). move-audit: Vaporeon and Lapras win in one turn there (AURORA BEAM, ICE BEAM), Electrode as in the Mansion. A heal trip is about 245 tiles instead of 70; a rough count gives some 730 battles instead of 855 and about an hour less. Bulbasaur and Squirtle stay in the Mansion. Next: heal at Mom in Pallet Town (PalletTown_PlayersHouse_1F_EventScript_MomHeal) for much shorter trips.

All of these change how the story plays, so each needs test runs. The first step, the X items, is the one to start with.
