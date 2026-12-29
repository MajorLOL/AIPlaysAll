/*  AIPlaysAll Pokemon GO Rocket (Team GO Rocket at a PokéStop in the Pokémon GO bot: the way to the fight and back to the map)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A port of what Mobile/gamebot.py does with a PokéStop of Team GO Rocket (issue #31), the part around the fight:
 *
 *  rocket_battle(): from the first screen of the encounter to the map again (or to the Shadow Pokémon that is to be caught: then the normal bot catches
 *  it).  It looks at the screen about every 1.5 seconds, at most 70 times, and does what the screen asks:
 *  - the map: done ('map');
 *  - the fight (or the question in it): the fight is played by the host (rocket_fight() of the Python code, a port of its own);
 *  - 'Use your Rocket Radar?' (before a leader): the word YES, else its green button, else the places where it can be;
 *  - 'Recommended Battle Party': a slot without a Pokémon (the words CP and its number stand over the filled slots) is filled with the first Pokémon of
 *    the list that it opens (DONE), then USE THIS PARTY;
 *  - the list of Pokémon (CANCEL, DONE): the first one, then DONE;
 *  - SUMMARY after the fight: tapped on;
 *  - REMATCH and DONE after a lost fight: DONE, never REMATCH, and the walk ends with 'failed' once the map is there.  The host is told that the party has
 *    fainted, and which CP it had (Host::party_lost(), party_fights(): they get Revives, AIPlaysAll_PokemonGoRevive.h);
 *  - the screen before the fight: BATTLE in the lower quarter of the screen (not again after the fight); where the round X hides that word, the
 *    green button there;
 *  - after the fight the screen of the Shadow Pokémon (the screen classifier says an encounter): 'catch' (the normal bot catches it);
 *  - anything else (speech bubbles, the rewards, the VS screen): a tap in the middle of the screen; more than 25 of them stop the walk ('failed').
 *  - 'Your Pokémon storage is full.' (the game refuses the fight): closed with its X, and the walk ends with 'full';
 *  - the Pokémon storage or the page of a Pokémon: never tapped, BACK until it is gone, and the walk ends;
 *  It says 'map', 'catch', 'full' or 'failed' (70 looks that led nowhere, too many screens that are not known, or the person who stops the bot).
 *
 *  Like the rest it knows nothing of the phone: it is given a Host (that of the map, and the fight reader and the fight itself on top of it).
 *  run_rocket_checks() holds all of it, in every build, to tests/fixtures/rocket_golden.json.qz that Mobile/tools/make_rocket_golden.py made with the
 *  Python code: the same pictures and readings in, and the same taps, log lines, sleeps and saved pictures out, in the same order and at the same moments
 *  of a fake clock.  The fight itself is a seam in these stories (the story says that it was played and where the phone is after it).
 *
 *  Where it differs from the Python code (the stories leave these out, except the first one; the second one is held to a pretend game that is drawn in
 *  AIPlaysAll_PokemonGoRocketCheck.cpp):
 *  - BATTLE with the round X over its label (a wide screen) is seen by its green button; the Python code did not know that screen and gave up;
 *  - USE THIS PARTY and DONE are seen by their green buttons too, because the text reader does not see white letters on them (a real phone, 24 December
 *    2026: seven walks stopped there).  With such a button in view the party is tried as it is, and only then a slot that seems to have no Pokémon is
 *    filled: a number that was not read looks like an empty slot, and choosing puts the first Pokémon of the list in the place of a good one.  The list is
 *    known by SEARCH and CANCEL as well, the team page by CHOOSE YOUR PARTY.  When the party is not taken in 12 looks, or is asked for again after the
 *    fight, the walk goes out by CANCEL and the round button with the door (BACK does nothing on the team page) and says 'failed'.  The list that still
 *    slides in (no CANCEL yet; the classifier takes it for the page of a Pokémon) is looked at again, never tapped and never taken for the storage;
 *  - the notice of the full storage, the storage itself and the page of a Pokémon are known (25 December 2026: nine walks tapped MANAGE POKÉMON and then
 *    24 times on the page of a Pokémon), and a button that nothing was read of is looked at again before the tap in the middle of the screen;
 *  - the page after a lost fight is known by DONE alone on its line, or by its picture (lost_done()).  28 December 2026: 25 taps went to an empty place of
 *    it, the step after the walk tapped its green REMATCH, and the game was started again.  What comes after a won fight nobody has seen yet;
 *  - on the team page the best three of your own Pokémon against this Grunt are put in the party first, when the host knows them (picks_party(); the walk
 *    of that is choose_party() of AIPlaysAll_PokemonGoRocketParty.h, once for each battle).  What the Grunt says before BATTLE tells who it is;
 *  - YES of 'Use your Rocket Radar?' is seen by its green button, and when the question is still there after 4 taps it is closed (NO, else BACK) and the
 *    walk ends.  The Python code tapped one place in the middle of the screen, on every look: an empty piece of the card on a real phone (28 December
 *    2026: two times 70 taps in five minutes).  Because it does the same tap for ever, four stories of its file were changed by hand;
 *  - a leader is known by the name on the plate, which is read on its own when the reading of the whole screen does not give it;
 *  - the person who stops the bot is asked every look, as Python does when it is given a stop function (the host that has none answers 'no');
 *  - a picture that has no height or width is a mistake of the phone (Python stops with a division by zero, here the host's screenshot is trusted).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoRocket_H
#define PokemonAutomation_AIPlaysAll_PokemonGoRocket_H

#include <array>
#include <optional>
#include <opencv2/core.hpp>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PokemonGoLineups.h"
#include "AIPlaysAll_PokemonGoMap.h"
#include "AIPlaysAll_PokemonGoNav.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Rocket{


//  ---- the numbers of Team GO Rocket (fractions of the screen, the canvas is 1768 x 2208)

inline constexpr int STEPS = 70;                        //  ROCKET_STEPS: so many looks at the screen at the most
inline constexpr int UNKNOWN_SCREENS = 25;              //  more screens that are not known than this stop the walk
inline constexpr std::array<double, 3> PARTY_X = {0.33, 0.51, 0.69};//  ROCKET_PARTY_X: the three slots of 'Recommended Battle Party'
inline constexpr double LIST_FIRST_X = 0.18;            //  ROCKET_LIST_FIRST: the first Pokémon in the list that a slot opens
inline constexpr double LIST_FIRST_Y = 0.70;
inline constexpr double BATTLE_X = 0.33;                //  ROCKET_BATTLE_X: BATTLE on the screen before the fight, left of the round X over its middle
inline constexpr double BATTLE_FROM = 0.75;             //  BATTLE is the word in the lower quarter of the screen
inline constexpr double PARTY_SLOT_NEAR = 0.08;         //  a number of the party is over a slot when it is this close to it (fraction of the width)
inline constexpr double PARTY_BELOW = 0.05;             //  the list is opened this far (fraction of the height) under the numbers
//  ... and those that are only in C++ (measured on an unfolded phone)
inline constexpr double USE_X = 0.50;                   //  the green button USE THIS PARTY stands over the middle of the screen
inline constexpr double DONE_X = 0.73;                  //  the green button DONE of the list stands over this place, CANCEL is left of it
inline constexpr double DOOR_X = 0.104;                 //  the round button with the door on the team page: back to the map
inline constexpr double DOOR_Y = 0.0955;
inline constexpr int USE_TRIES = 2;                     //  so often the party is tried as it is before a slot is filled
inline constexpr int PARTY_LOOKS = 12;                  //  more looks at the team page and its list than this: the party is not taken
inline constexpr int LEAVE_LOOKS = 5;                   //  so many looks on the way out of there
//  The page after a lost fight (28 December 2026, the same on 19 pictures): x0, y0, x1, y1 of its two buttons.
inline constexpr std::array<double, 4> REMATCH_BOX = {0.2370, 0.6390, 0.7624, 0.7446};      //  a green pill
inline constexpr std::array<double, 4> LOST_DONE_BOX = {0.4383, 0.8256, 0.5622, 0.8465};    //  only its white letters, on dark blue
inline constexpr double LOST_DONE_X = 0.50;             //  the middle of that DONE
inline constexpr double LOST_DONE_Y = 0.836;
inline constexpr double LOST_DONE_NEAR_X = 0.15;        //  a word this close to it is what stands on that button
inline constexpr double LOST_DONE_NEAR_Y = 0.02;
inline constexpr int LOST_LOOKS = 3;                    //  so many looks at that page for its DONE to be read, then its place is tapped
inline constexpr int DONE_TRIES = 5;                    //  so many taps on that DONE: more do not help
inline constexpr double BLIND_X = 0.50;                 //  the tap on a screen that is not known (speech bubbles, the rewards, the VS screen)
inline constexpr double BLIND_Y = 0.55;
inline constexpr double BLIND_FROM = 0.40;              //  a button under that tap is looked for from here down
inline constexpr int BUTTON_LOOKS = 2;                  //  so many looks at such a button before it is tapped
inline constexpr int RADAR_LOOKS = 4;                   //  so many looks at 'Use your Rocket Radar?' get a YES, then it is closed
inline constexpr double RADAR_FROM = 0.40;              //  its YES is looked for from here down
inline constexpr std::array<double, 4> RADAR_PLACES = {0.581, 0.53, 0.42, 0.63};    //  where YES can be when it is not seen, one after the other: its middle,
                                                        //  its upper part, the place of the Python code, its lower part
inline constexpr double RADAR_NO_BELOW = 0.080;         //  the middle of NO is so far under the lower edge of YES
inline constexpr double CARD_BESIDE = 0.025;            //  so far from the edge of YES there is only the card ...
inline constexpr double CARD_WHITE = 235;               //  ... and it is this white at least
inline constexpr double PLATE_X[2] = {0.05, 0.75};      //  the name plate of a leader: between these columns ...
inline constexpr double PLATE_ABOVE[2] = {0.100, 0.030};//  ... and so far above TEAM GO ROCKET LEADER
inline constexpr double PLATE_FROM = 0.40;              //  ... which stands below this (the name of the PokéStop is above it)
inline constexpr double PLATE_WHITE = 225;              //  its letters are whiter than this
inline constexpr double TABS_ABOVE = 0.19;              //  the tabs of the Pokémon storage (TAGS, POKÉMON, EGGS) stand above this
inline constexpr int STORAGE_LOOKS = 5;                 //  more looks at the storage than this: BACK does not close it
inline constexpr int CANVAS_W = 1768;
inline constexpr int CANVAS_H = 2208;
inline constexpr int SMALL_W = 704;                     //  the picture that the fight reader looks at is this wide
inline constexpr double LOOK_EVERY = 1.5;               //  s between two looks


//  What the walk needs of the phone, on top of the map: the fight reader and the fight.
class Host : public virtual Map::Host{
public:
    //  battle_fight.state(battle_vision.features(small)) of the small picture (704 wide): 'fight', 'prompt' or 'other'.
    virtual QString screen_state(const cv::Mat& small) = 0;
    //  rocket_fight(): plays the fight that is going on, until it is over (a port of its own).
    virtual void rocket_fight() = 0;

    //  ---- the best three against the one that is in front of you (AIPlaysAll_PokemonGoRocketParty.h); a host that does not know them keeps the party
    //  Is the party to be chosen?
    virtual bool picks_party(){ return false; }
    //  The best three against `who` (Lineups::who()), with `now` on the screen.  Nothing: the party on the screen is good enough, or it is not known.
    virtual std::optional<Lineups::Choice> best_party(const QString& who, const Lineups::Party& now){ (void)who; (void)now; return std::nullopt; }
    //  This Pokémon is not to be chosen again (it is not in the list, or it has lost too much HP).
    virtual void leave_out(const QString& name, int cp){ (void)name; (void)cp; }

    //  ---- the Pokémon that a lost fight leaves without HP (AIPlaysAll_PokemonGoRevive.h)
    //  Are they to get a Revive?  (No: the party is not read for it.)
    virtual bool revives_party(){ return false; }
    //  The party on the screen goes into the fight: the CP of each of the three (0: not read; told again with every tap on USE THIS PARTY).
    virtual void party_fights(const std::array<int, 3>& cps){ (void)cps; }
    //  The fight with that party was lost: they have fainted.  (Told once for each fight.)
    virtual void party_lost(){}
};


//  The page with the party for the fight, by its text in capitals.
bool is_team_page(const QString& text);
//  The page after a lost fight, by its picture: the green REMATCH and the white letters of DONE on dark under it, each at its place.
bool lost_page(const cv::Mat& shot);
//  Where DONE of that page is, on the canvas; nothing: it is another page.  Known by DONE as the only word of its line (`read`; no CANCEL or SUMMARY on the
//  page), else by the picture, when no other word is read at the place of DONE.  The green button of that page is never to be tapped: the Pokémon have
//  fainted.  (The reader does not see REMATCH.)
struct LostDone{
    int x = 0;
    int y = 0;
    bool read = false;
};
std::optional<LostDone> lost_done(const cv::Mat& shot, const Nav::Lines& lines);

//  The way through a fight of Team GO Rocket.  Returns 'map', 'catch', 'full' (the game refuses it: the Pokémon storage is full) or 'failed'.  (Throws what the host throws: a phone that does not answer.)
QString rocket_battle(Host& host);


//  Plays the stories of tests/fixtures/rocket_golden.json.qz (what the Python code did) on the port and says in `report` what went another way.
//  Returns how many stories went another way.
int run_rocket_checks(const QString& golden, QStringList& report, bool stop_at_first = false);


}
}
}
}

#endif
