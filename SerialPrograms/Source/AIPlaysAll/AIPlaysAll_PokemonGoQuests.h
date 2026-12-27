/*  AIPlaysAll Pokemon GO Quests (the rewards of the GO Pass in the Pokémon GO bot: see that the quest button is gold, and claim what waits)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A port of what Mobile/gamebot.py does with the quests (issue #31):
 *
 *  - quest_gold(): the quest button at the bottom right of the map (binoculars) is gold - not white - when something can be claimed: a square around
 *    where it is, and at least 45% of its pixels have a hue of 8 to 25, a saturation of 120 or more and a value of 180 or more;
 *  - quests_due(): the person has the quests switched on, the last look at them is 15 minutes ago or longer, and the button is gold;
 *  - claim_quests(): tap the button, the tab GO PASS, the first three of its pages (their titles say 'GO PASS: ...'; one page without a title when there
 *    are none), scroll down each (six looks at the most) to VIEW REWARDS, tap it, tap CLAIM ALL, and look at what the game did: when a Pokémon came as
 *    a reward (an encounter) the normal bot catches it ('catch'); at the end the round X at the bottom closes the screens (three taps at the most
 *    until the map is back).  It says 'claimed', 'nothing' (the button was gold for something else, research for example: the next look is an hour away),
 *    'catch' (look again in a minute) or 'failed' (the quest screen did not open, or it has no GO PASS tab).
 *
 *  Like the rest it knows nothing of the phone: it is given a Host (that of the map: touches, screenshots, the text reader, the screen classifier, the
 *  clock).  run_quests_checks() holds all of it, in every build, to tests/fixtures/quests_golden.json.qz that Mobile/tools/make_quests_golden.py made with
 *  the Python code: the same pictures and readings in, and the same taps, swipes, log lines, sleeps and saved pictures out, in the same order and at the
 *  same moments of a fake clock, with the same time of the last look afterwards.
 *
 *  Where it differs from the Python code (the stories leave these out):
 *  - a picture that has no pixels left where quest_gold() looks (an empty picture) is read as 'not gold' (Python stops with a cv2.error).
 *  - WHITE LETTERS ON AN ORANGE OR GREEN BUTTON (23 December 2026).  In grey such a button is nearly as light as its letters, and the text reader does not
 *    see them: from 5 to 23 December the bot looked 105 times and never once tapped CLAIM ALL.  What the reader does not give is found by its colour:
 *    the orange dot beside GO PASS (pass_dot), the orange bar CLAIM REWARD of a research that is done (claim_bars, read in the darkest of the three
 *    colours: darkest), the green button VIEW REWARDS under 'Claimable rewards', the orange button CLAIM ALL (claim_all_button) and the green button
 *    START ENCOUNTER under 'A Pokémon has appeared!'.  A picture without those colours (those of the stories) is looked at as before.
 *  - two passes that run at the same time stand side by side under the tabs (TROPICAL PARADISE | DECEMBER): each of them is looked at (row_names).  That
 *    row is read in its darkest colours as well: in grey a name with a dot beside it is missed, and in the top of the page alone all of them are.
 *  - from the list of rewards of one pass back to the next pass (27 December 2026): after CLAIM ALL one X was not enough (3 of 3 times the second pass
 *    was not reached).  Every picture is looked at first: the X is tapped where it is seen, until the names of the passes are read again.
 *  - CLAIM REWARD of the research at the bottom edge of the screen, or with the round X over its words (27 December 2026): the page is scrolled until the
 *    orange bar stands free, and its words are read as one line by themselves.  A Pokémon that does not fit in the full storage is tried again after two
 *    hours; the GO PASS is looked at all the same.
 *  - claim_rest(): nothing in the GO PASS while the button stays gold: the rest of the research (further down TODAY, EVENTS, SPECIAL).
 *  - the eggs: the row INCUBATORS slides up after INCUBATE (white letters on green too: 'no free incubator' 54 of 54 times, without a look at the row), and
 *    the infinite incubator is found by its colours, because its sign is not read (free_incubators).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoQuests_H
#define PokemonAutomation_AIPlaysAll_PokemonGoQuests_H

#include <optional>
#include <utility>
#include <vector>
#include <opencv2/core.hpp>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PokemonGoMap.h"
#include "AIPlaysAll_PokemonGoNav.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Quests{


//  ---- the numbers of the quests (fractions of the screen, the canvas is 1768 x 2208)

inline constexpr double BUTTON_X = 0.945;               //  the quest button on the map (QUEST_BTN)
inline constexpr double BUTTON_Y = 0.847;
inline constexpr double BUTTON_R = 0.026;               //  its radius, a fraction of the width (QUEST_R)
inline constexpr double CLOSE_X = 0.50;                 //  the round X at the bottom of the quest screens (QUEST_CLOSE)
inline constexpr double CLOSE_Y = 0.925;
inline constexpr int CANVAS_W = 1768;                   //  S.REF_W and S.REF_H: what the fractions are fractions of
inline constexpr int CANVAS_H = 2208;
inline constexpr double EVERY = 15 * 60;                //  s: looked at at most this often (a gold button that stays: not at every step)
inline constexpr double NOTHING = 60 * 60;              //  s: after a look that found nothing to claim, the next one waits this long
inline constexpr double FULL = 2 * 60 * 60;             //  s: after 'Your Pokémon storage is full.' (a reward that is a Pokémon does not fit) the next look waits this long
inline constexpr double GOLD_SHARE = 0.45;              //  how much of the square has to be gold
inline constexpr int PAGES = 3;                         //  the first pages of the GO PASS that are looked at
inline constexpr int PAGE_LOOKS = 6;                    //  a page is scrolled this many times to find VIEW REWARDS
inline constexpr int CLOSES = 3;                        //  the X is tapped this many times at the most
inline constexpr int PASS_LOOKS = 8;                    //  from the list of rewards back to the names of the passes: this many looks at the most
inline constexpr int RESEARCH_CLAIMS = 3;               //  CLAIM REWARD of the research (TODAY) is tapped at most this often in one visit
inline constexpr double BAR_TO = 0.55;                  //  the top of an orange bar whose words cannot be read where it is comes up to here (of the height)
inline constexpr int BAR_MS = 1200;                     //  ... slowly: a page rolls on after a fast swipe
inline constexpr double BAG_FULL_X = 0.5;               //  the round X under 'Your Item Bag is full!' (gamebot.BAG_FULL_CLOSE)
inline constexpr double BAG_FULL_Y = 0.912;
inline constexpr double REST = 3 * 60 * 60;             //  s: after a look at all of it (claim_rest()) that found nothing, the next one waits this long
inline constexpr int REST_LOOKS = 3;                    //  claim_rest(): the pictures looked at going down TODAY, EVENTS or SPECIAL
inline constexpr double ROW_FROM = 0.225;               //  the row of names under the two tabs (TODAY | EVENTS | SPECIAL, or the passes)
inline constexpr double ROW_TO = 0.27;
inline constexpr double ROW_ROOM = 0.02;                //  the text reader gets this much more of the page above and below that row
inline constexpr double LETTER = 0.0161;                //  the width of a letter in that row, a fraction of the width
inline constexpr double NAMES_APART = 0.07;             //  two words further apart than this are two names
inline constexpr double DOT_TO_NAME = 0.06;             //  the name GO PASS is this far right of its orange dot
inline constexpr double BESIDE_X = 0.14;                //  VIEW REWARDS is tapped this far left of its middle: the round X can lie over it


//  gamebot.quest_state: when the quests were looked at last (the wall clock, time.time()).
struct State{
    double t = 0.0;
    bool box_full = false;                              //  the ball of the map was gold at quests_due(): the Pokémon storage is full
    std::optional<double> no_room;                      //  a reward of the research did not fit in the full storage then: it waits for room, or FULL
};


//  ---- the readers

//  Is the quest button gold (orange) instead of white?
bool quest_gold(const cv::Mat& img);
//  Is it time to claim the quests: they are switched on, 15 minutes have passed and the button is gold?
bool quests_due(Map::Host& host, State& state, const cv::Mat& img);

//  ---- what can be claimed is orange

//  The darkest of the three colours of every pixel: white letters stay white, and the orange or green button under them goes dark.  The text reader
//  sees them in this picture, and not in a grey one.
cv::Mat darkest(const cv::Mat& img);
//  The orange dot of the tab GO PASS (something of it can be claimed): in the left half of the picture, in the row of the tab RESEARCH (its y).
std::optional<Loop::Point> pass_dot(const cv::Mat& img, int row);
//  The wide orange bars of the research (CLAIM REWARD on a task that is done), the top one first.
std::vector<cv::Rect> claim_bars(const cv::Mat& img);
//  The middle of the orange button CLAIM ALL at the bottom left of the list of rewards of a pass.  (The orange cards of that list begin further right.)
std::optional<Loop::Point> claim_all_button(const cv::Mat& img);
//  The names in the row under the two tabs, left to right, each with its middle: TODAY, EVENTS and SPECIAL of the research, or the passes that run now.
struct Name{
    QString text;
    int x = 0;
    int y = 0;
};
std::vector<Name> row_names(const Nav::Lines& lines, int w, int h);


//  ---- the visit

//  The quest button is gold: claim what the GO Pass has.  Returns 'claimed', 'nothing', 'catch' or 'failed'.  (Throws what the host throws: a phone that
//  does not answer, the person who stops the bot.)
QString claim_quests(Map::Host& host, State& state);

//  claim_quests() said 'nothing', and the button is still gold: something of the research can be claimed.  Goes down TODAY and claims what is done there.
//  What can be claimed in EVENTS or SPECIAL is not touched (the next page of a research can ask for a choice that is yours): the log says that it
//  waits.  Returns 'claimed', 'nothing' (also when the button is white by now: it was gold for something new), 'catch', 'full' or 'failed'.
QString claim_rest(Map::Host& host, State& state);


//  ---- the eggs (6 December, MajorLOL): the egg with the fewest km that has no incubator goes into one that costs nothing (only one with 'N USE'
//  under it, or the infinite one; never one with a price in PokéCoins, and a screen that sells something is never touched).  map -> main menu ->
//  POKÉMON -> tab EGGS -> the egg -> its page ('Use an Incubator to hatch this Egg.') -> INCUBATE -> an incubator of the row INCUBATORS -> the map.
//  An egg that is in an incubator already is known by the colour of its km and is not tapped (24 December); its page says it too, for when that is not seen.
//  The eggs of Bonus Storage cannot be incubated and are left alone.
//  With a full Pokémon storage the game puts no egg in an incubator (25 December 2026: 'Your Pokémon storage is full.' came instead of the row): the eggs
//  wait while the ball of the main menu is gold, and that is no failure.  Eggs that are in an incubator walk on and hatch as before.

inline constexpr double EGG_EVERY = 30 * 60;            //  s: the eggs are looked at at most this often
inline constexpr double EGG_NONE = 2 * 60 * 60;         //  s: after a look that found no free incubator (or the notice of the full storage), the next one waits this long
inline constexpr int EGG_TRIES = 4;                     //  eggs tapped at most in one look
inline constexpr double EGG_KM_HEIGHT = 0.02;           //  the words of one km label are at most this far (a fraction of the height) above each other
inline constexpr double EGG_TAP_UP = 0.10;              //  an egg is tapped this far (a fraction of the WIDTH) above its km label
inline constexpr double EGG_TILE_UP = 0.10;             //  an incubator is tapped this far above its label
inline constexpr int EGG_OPEN_TRIES = 2;                //  still the main menu after tapping POKÉMON: wait once more, then tap it once more (INCUBATE too)
inline constexpr int EGG_LOOKS = 3;                     //  after a tap on an incubator: this many looks, until the page of the egg can be read again
inline constexpr double EGG_ROW = 0.33;                 //  the row of incubators reaches this far (a fraction of the WIDTH) below its title
inline constexpr double EGG_TABS_BAND = 0.15;           //  the tabs TAGS / POKÉMON / EGGS are in the top 15 % of the screen

//  gamebot.egg_state: when the eggs were looked at last (the wall clock).
struct EggState{
    double t = 0.0;
    bool full = false;                                  //  the eggs wait for room in the Pokémon storage, and the log has said so
};

//  The km labels of the eggs of the tab EGGS above Bonus Storage.
struct EggLabel{
    QString walked;                                     //  '0', '9,5'
    double km = 0;                                      //  (an egg in an incubator can have half the distance: 2,5)
    int x = 0;
    int y = 0;
};
std::vector<EggLabel> egg_labels(const Nav::Lines& read, int h);
//  Whether the egg of that label (one that walked '0') is in an incubator: the km that it walked are turquoise then, and dark grey without one.
bool egg_incubated(const cv::Mat& img, const EggLabel& egg);
//  The incubators of the page of an egg that may be used: the infinite one first, then those with 'N USE', left to right.
struct Incubator{
    QString name;
    int x = 0;
    int y = 0;
};
std::vector<Incubator> egg_incubators(const Nav::Lines& lines);
//  The title of that row, INCUBATORS: its y.  Without it the row is not there.
std::optional<int> incubators_title(const Nav::Lines& lines);
//  The infinite incubator, by its colours: a red rim at the top of its glass and a red ring at the bottom of it.  One that holds an egg already is pale,
//  and is not given.  The others have blue or purple rims.  `title` is the y of INCUBATORS.
std::optional<Incubator> infinite_incubator(const cv::Mat& img, int title);
//  What may be used of the row in this picture: the infinite one by its colours (a sign that is read as OO or CO can just as well be the coin of a price), then
//  those with 'N USE'.  Never one with a price under it.
std::vector<Incubator> free_incubators(const cv::Mat& img, const Nav::Lines& lines);
//  egg_tab(): where the tab EGGS is (read at full size from the very top); when only TAGS and POKÉMON are read, as far right of POKÉMON as TAGS
//  is left of it.
std::optional<std::pair<int, int>> egg_tab(const Nav::Lines& lines, int h);

//  still_main_menu(): whether the main menu is still open (SETTINGS and ITEMS are both read; the Pokémon storage has neither).
bool still_main_menu(const Nav::Lines& lines);
//  `img`: the map, where a gold ball says that the Pokémon storage is full.
bool eggs_due(Map::Host& host, EggState& state, const cv::Mat& img);
//  Returns 'incubated', 'nothing' (no egg without an incubator, no free incubator that costs nothing, or a full Pokémon storage) or 'failed'.
QString incubate_eggs(Map::Host& host, EggState& state);


//  Plays the stories of tests/fixtures/quests_golden.json.qz (what the Python code did) on the port and says in `report` what went another way.
//  Returns how many stories went another way.
int run_quests_checks(const QString& golden, QStringList& report, bool stop_at_first = false);


}
}
}
}

#endif
