/*  AIPlaysAll Pokemon GO Flow (the walk around a fight of the Pokémon GO bot)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A port of the parts of Mobile/gamebot.py that bring the bot to a fight and back (issue #30): battle_open_menu() walks from
 *  the map (or from the Battle screen after a fight) to the party screen of the league, looking at what is really on the
 *  screen at every step (the main menu, the Battle screen, a claim of a new rank, the gold reward tiles, a new set of battles
 *  that has to be scrolled to, the list of leagues, pop-ups); _battle_to_map() leaves the battle screens again; battle_run()
 *  fights a number of battles one after the other (party screen, USE THIS PARTY, the fight, the next one).
 *
 *  The flow knows nothing of the phone, the clock or the text reader: it is given a Host (the Host of the fight loop, with
 *  the touches and the screen class added).  run_flow_checks() holds it, in every build, to the stories of
 *  tests/fixtures/flow_golden.json.qz that Mobile/tools/make_flow_golden.py made with gamebot.py: the same pictures and
 *  readings in, and the same taps, swipes, log lines, sleeps and saved pictures out, in the same order and at the same
 *  moments of a fake clock.  The label of a button (the preparation of its picture for the text reader) is held to the
 *  picture that gamebot.button_label() gives the reader.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoFlow_H
#define PokemonAutomation_AIPlaysAll_PokemonGoFlow_H

#include <exception>
#include <functional>
#include <optional>
#include <set>
#include <utility>
#include <vector>
#include <opencv2/core.hpp>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PokemonGoLoop.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Flow{

using Loop::Point;
typedef Nav::Spot Spot;


//  What the walk is given besides what the fight loop is given: the touches (a press, a swipe, BACK), the screen classifier,
//  the clock of the wall, restarting the game, and what the program keeps (the day on which the battles were done).
class Host : public Loop::Host{
public:
    //  time.time(): the seconds of the wall clock (monotonic() is time.monotonic()).
    virtual double wall() = 0;
    //  S.tap(x, y), S.swipe(...) and S.back() on the canvas (1768 x 2208).
    virtual void tap(int x, int y) = 0;
    virtual void swipe(int x1, int y1, int x2, int y2, int ms) = 0;
    virtual void back() = 0;
    //  The label of a wide button ('' when it is not read); by default what gamebot.button_label() does with the text reader.
    virtual QString button_label(const cv::Mat& img, const Vision::Button& button);
    //  (name, certainty) of the screen classifier ("onbekend", 0.0 when it cannot be used).
    virtual std::pair<QString, double> screen_class(const cv::Mat& img) = 0;
    //  Close the game and start it again (the walk back to the map failed).
    virtual void restart_game() = 0;
    //  A new screen of the game that a repair knows (AIPlaysAll_PokemonGoRepairs.h) is taken away: a tap, or BACK. `screen`: the name of the
    //  classifier, Repair::AT_START or Repair::IN_MENUS.  False: there is none, and nothing was done.
    virtual bool repaired(const cv::Mat& img, const QString& screen){ (void)img; (void)screen; return false; }
    //  Ask for the comparison of raw and PNG screenshots again at the next screenshot (a quiet moment).
    virtual void recheck_shot_mode(){}
    //  The Battle screen showed a grey BATTLE button: write down that the battles of today are done.
    virtual void mark_battles_done(){}
    //  The count of the day after a fight ("(today: 3 caught, ...)"), key "won" or "lost"; "" when there is none.
    virtual QString day_count(const QString& key){ (void)key; return QString(); }
    //  The names of the Pokémon of the team (to find them on the party screen).
    virtual QStringList team_names(){ return QStringList(); }
    //  The player's own Pokémon that can fight now in the league of this party screen, best first: the name to search for and the CP (the teams file).
    virtual std::vector<std::pair<QString, int>> fighters(const Nav::Lines& party_screen){ (void)party_screen; return {}; }
    //  Types `text` in the field that was tapped, after `erase` letters were taken out of it, and ENTER.  False: that cannot be done here.
    virtual bool type_in(const QString& text, int erase){ (void)text; (void)erase; return false; }
    //  The time of the run is up: no new battle.
    virtual bool no_more(){ return false; }
    //  The parties that this app fought with, as they were read on the party screen: the same three CPs are the same three Pokémon (battle_run()).
    std::vector<std::vector<Battle::Mon>> parties;
    //  One battle (fight_battle); the checks give a story of their own.
    virtual Loop::Result fight(const std::vector<Battle::Mon>& team, const std::vector<Point>& use_spots);
};

//  Thrown by a host when the person stops the bot (Ctrl+C: KeyboardInterrupt): battle_run() does not walk back through the
//  menus then (BACK in a running battle would give it up).
class Interrupted : public std::exception{
public:
    const char* what() const noexcept override{ return "interrupted"; }
};


//  ---- what is looked at

//  gamebot.screen_changed(): is more than `share` of the (small) picture another colour than it was?
bool screen_changed(const cv::Mat& a, const cv::Mat& b, double share = 0.05);

//  A screenshot of a screen that has stopped moving: two screenshots at least a second apart that show the same.
cv::Mat settled(Host& host, double first_wait = 2.0);

//  The picture of a button's label as it is given to the text reader (black letters on white, what is lighter than the button
//  around them); empty when the button is too small to read.
cv::Mat label_picture(const cv::Mat& img, const Vision::Button& button);
//  What the text reader reads on it, in capitals ('' when it is not read).
QString button_label(Loop::Host& host, const cv::Mat& img, const Vision::Button& button);

//  The CP in what was read of one ("CP 2774"); 0: none, or something else stands in the number.  (The 7 of the game is read as a "/": "cp2//4" is that 2774.)
int cp_in(const QString& text);
//  The CP on a part of the picture that has nothing else, dark on light; 0: it is not read.  It is read twice, once with digits only.  What was read of the
//  whole screen at that place (`whole`; 0: nothing) counts when neither gives one, and decides when the two do not agree.
int cut_out_cp(Loop::Host& host, const cv::Mat& cut, int whole = 0);


//  ---- the walk

struct Info{
    bool ok = false;
    QString why;
    QString title;
    QStringList members;
    std::vector<Spot> use_spots;
    QString chosen;                     //  the league that was chosen on the list (the party screen is that one's)
    QString instead;                    //  ... when it is another than the one that was asked for, which is not open (Nav::league_instead())
    bool leave = false;                 //  the screen is left as it is (BACK could throw a reward away)
    bool catch_reward = false;          //  ... because a Pokémon of a reward is to be caught
    bool done_today = false;            //  the battles of today are done
    bool storage_full = false;          //  the reward of the last set does not fit in the full Pokémon storage: no battle starts until there is room
    bool fight = false;                 //  a fight is on the screen (seen with `stay` only): nothing was pressed in it
    std::vector<std::pair<QString, int>> leagues;
    std::vector<std::pair<QString, int>> seen;      //  the party on the screen: name and CP (Nav::party_names())
    std::vector<Battle::PartyTile> tiles;           //  ... its three tiles, with what was read of each (empty when no CP was read)
};

//  Leave the battle screens: look at what is on the screen and go back, never blindly.  With leaving_setup (only the league
//  list or the party screen were looked at, no fight was started) 'Exit the Trainer Battle?' is answered with YES, else with NO.
//  `fight`: stop at a fight that is still going on (then it is set, and nothing is pressed in it); the answer is YES as well once the
//  league list or the party screen was seen on the way.
bool to_map(Host& host, bool leaving_setup = false, bool* fight = nullptr);

//  How the fight before a walk ended.  NO_RESULT: it can still be going on - a screen that is not known gets no BACK at once.  RESULT: it is over -
//  'Exit the Trainer Battle?' is about the league screens then, and is answered with YES.
enum class LastFight{ NONE, NO_RESULT, RESULT };

//  A weak Pokémon that was taken out of the party of a cup: it goes back when the game does not take the party without it.
struct TakenOut{
    QString name;                       //  ("" when it was not read)
    int cp = 0;
    int slot = 0;                       //  which of the three it was
    bool again = false;                 //  another one was tried after the first that the game did not take
};

//  What was tried on the party in a run of battles, so that nothing is done twice (Party::swap_out()).
struct Swaps{
    std::vector<std::pair<QString, int>> tried;     //  the Pokémon that were taken out of the party or put in it: name ("" when it was not read) and CP
    std::set<int> weak;                 //  the CP of the weak ones that a better one was looked for
    std::optional<TakenOut> back;       //  the last weak one that was taken out, until the game takes the party without it
    bool no_weak = false;               //  a weak one had to go back: no weak one is changed any more
    int refused = 0;                    //  the list stayed open after DONE
    QStringList searched;               //  "Doublade&cp1497": searched for by name
    int missing = 0;                    //  ... and not in the list
    std::optional<Spot> field;          //  where the search field of the list is
    int typed = 0;                      //  the letters of the last search
    QString league;                     //  the league that was chosen on the list (its name on the party screen is not always read)
};

//  Walks from the map (or from the Battle screen after a fight) to the party screen of the league; never presses USE THIS PARTY.
//  stay: wait on the party screen; restart: when the way back to the map fails, restart the game; leagues_only: stop at the league
//  list, read the leagues on it and go back.
//  `may_change`: may the party on this screen be changed, when the league does not take one of its Pokémon or one is far too weak for a cup
//  (Party::swap_out())?  Without it the party stays as it is.  `swaps`: what was tried before in this run of battles (none: nothing was).
//  `last`: how the fight before this walk ended.
Info open_menu(
    Host& host, bool restart = false, bool stay = false, bool leagues_only = false, const std::function<bool(const Info&)>& may_change = {},
    Swaps* swaps = nullptr, LastFight last = LastFight::NONE
);

struct Run{
    int fought = 0;
    int wins = 0;
    std::optional<bool> leave;          //  set when the party screen was not reached
    std::optional<bool> catch_reward;
    bool done_today = false;
    bool storage_full = false;          //  see Info
};

//  Fights `count` battles one after the other: map -> party screen -> USE THIS PARTY -> fight -> next ... and goes back to the map
//  at the end.
Run battle_run(Host& host, const std::vector<Battle::Mon>& team, int count);


//  The numbers of the walk by their names in gamebot.py, for the check.
std::vector<std::pair<QString, std::vector<double>>> flow_constants();


//  ---- the check
//
//  Plays the stories of the file of Mobile/tools/make_flow_golden.py (tests/fixtures/flow_golden.json.qz) on the pictures in
//  `fixtures` (tests/fixtures) and says where the port does something else than gamebot.py did; also checks the picture of
//  the label of a button.  Returns how many stories went another way ("FAILED: ..." lines in `report` say which, the last line
//  says how many were played).
int run_flow_checks(const QString& golden, const QString& fixtures, QStringList& report);


}
}
}
}
#endif
