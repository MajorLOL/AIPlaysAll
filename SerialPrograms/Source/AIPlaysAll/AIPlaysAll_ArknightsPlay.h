/*  AIPlaysAll Arknights: how the program plays it
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The rules of the programs of AIPlaysAll_Arknights.h, against the Host of
 *  AIPlaysAll_PhoneGame.h: what is on the screen (by its English words), and
 *  what to touch then. The words are those of the game's own text (version of
 *  December 2026); where the buttons without words are (the tick of the
 *  recruitment, the first friend's base) follows ArknightsAutoHelper and
 *  arknights-macro (both MIT, see CREDITS.md): the game hangs everything on
 *  the left edge, the right edge or the middle, in parts of the height.
 *
 *  It never spends Originite Prime or money, and never recruits past a tag
 *  that its player wants to choose with.
 *
 *  Experimental: not tried on a phone yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ArknightsPlay_H
#define PokemonAutomation_AIPlaysAll_ArknightsPlay_H

#include <functional>
#include <optional>
#include <string>
#include <vector>
#include <QString>
#include "AIPlaysAll_PhoneGamePlayer.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace Arknights{


extern const char* const PACKAGE;       //  the English version

//  A place that hangs on the middle or on the right edge, in parts of the height.
QPoint from_middle(const PhoneGame::Screen& screen, double x, double y);
QPoint from_right(const PhoneGame::Screen& screen, double x, double y);


enum class Place{
    UNKNOWN,
    LOADING,        //  a line that says so
    START,          //  the title or the login screen: START
    HOME,
    QUICK_MENU,     //  the strip under the house at the top
    STAGE,          //  a stage with its Start button
    CONFIRM_SQUAD,  //  Annihilation: Confirm in place of Start
    SQUAD,          //  MISSION START
    BATTLE,
    AUTO_ERROR,     //  Auto Deploy went wrong
    RESULTS,
    FAILED,
    SANITY,         //  not enough Sanity: potions or Originite Prime
    RECRUIT,        //  the four slots
    TAGS,           //  the tags and the time of one
};
const char* place_name(Place place);
Place place_of(const PhoneGame::Screen& screen);

//  The overview of the Base.
bool base_is_open(const PhoneGame::Screen& screen);

//  A question of the game is a light band over the whole width with its buttons under it: a cross on the left half and
//  a tick on the right one, without words. The row of those buttons. Nothing: there is no such band.
std::optional<int> question_buttons(const QImage& picture);

//  "Restore with potions" is open and asks for them; not the half that takes Originite Prime.
bool potions_are_open(const PhoneGame::Screen& screen);
//  The tags of the recruitment that are on the screen, with their places.
struct TagOnScreen{
    std::string tag;
    PhoneGame::Found place;
};
std::vector<TagOnScreen> tags_on_screen(const PhoneGame::Screen& screen);
//  The hours of the recruitment's time ("09:00:00").
std::optional<int> recruit_hours(const PhoneGame::Screen& screen);
//  How many Recruitment Permits are left. Nothing: not read.
std::optional<int> recruit_permits(const PhoneGame::Screen& screen);
//  Sanity as the stage's page says it, and what one start costs. Nothing: not read.
std::optional<int> sanity_left(const PhoneGame::Screen& screen);
std::optional<int> sanity_cost(const PhoneGame::Screen& screen);
//  The number beside Auto Deploy: how many battles one start plays in a row. 1 when there is none.
int battles_a_start(const PhoneGame::Screen& screen);


enum class Event{
    BATTLE_WON,
    BATTLE_LOST,
    RECRUITED,
    HIRED,
    COLLECTED,
    POTION,
    CRAFTED,        //  something was made in the Workshop
    OPERATOR,       //  someone more is on the list of the operators
    START_SEEN,     //  the rewards that a run of Integrated Strategies begins with were read
    STILL_BUSY,     //  a battle that goes on
};

struct PlayOptions{
    //  May the game download its data when it asks for that?
    bool download = true;
    std::function<void(Event)> happened;
};

struct StageOptions{
    int times = 0;          //  0: until the Sanity is used up
    int potions = 0;        //  at most this many times
    int seconds_a_battle = 5400;
};
struct RecruitOptions{
    int most = 4;                   //  how many to start
    bool leave_top = true;          //  Top Operator: left for the player
    bool leave_senior = false;      //  Senior Operator too
    bool refresh = true;            //  new tags when none of them helps
};
struct WorkshopWish{
    std::string item;               //  a name of workshop_formulas()
    int times = 1;                  //  how often to make it, at most
};
struct RoundOptions{
    bool base = true;
    bool friends = true;
    bool credits = true;
    bool recruit = true;
    RecruitOptions recruitment;
    //  Made in the Workshop, in this order. Empty: the Workshop is left alone.
    std::vector<WorkshopWish> workshop;
    bool stage = false;
    StageOptions stages;
    bool missions = true;
};


struct OperatorList;        //  AIPlaysAll_ArknightsOperators.h
struct StageScript;         //  AIPlaysAll_ArknightsScript.h
enum class StrategyStart;   //  AIPlaysAll_ArknightsStrategies.h

struct FightOptions{
    int times = 1;                      //  battles that are won
    int most_lost = 1;                  //  stops after so many that are lost
    double seconds_a_battle = 3600;
    //  Before a touch that the script itself asks for: why it is not made. Empty: it may.
    std::function<QString(const PhoneGame::Screen&, const QPoint&)> refuse;
};
struct FightResult{
    int won = 0;
    int lost = 0;
    int unknown = 0;                    //  battles whose result was not seen: each counts as one that was asked for
    int missed = 0;                     //  orders that did not work out
};


//  A run of Integrated Strategies that begins with 2 Plans.
struct PlansOptions{
    std::string squad = "Leader Squad";     //  a name of strategy_squads()
    int most_runs = 0;                      //  0: no limit
    //  The time on the page of the theme before each run but the first, for the player to change the difficulty.
    int pause_seconds = 20;
    //  Plays the run on the screen until it is on floor 3 or over. Empty: the player does that, and the program watches.
    std::function<void()> play_two_floors;
    //  The player's turn begins, with what was found.
    std::function<void(const QString&)> your_turn;
};
struct PlansResult{
    bool found = false;
    bool chosen = false;                    //  it was found, and taken
    int runs = 0;                           //  runs that were begun
    int looked = 0;                         //  of those: with rewards to choose from
};


class ArknightsPlayer : public PhoneGame::Player{
public:
    ArknightsPlayer(PhoneGame::Host& host, PlayOptions options);

    virtual bool costs_money(const PhoneGame::Screen& screen) const override;
    virtual bool agree(const PhoneGame::Screen& screen) override;

    //  Starts the game (or brings it to the front) and goes on until its home screen.
    void start();
    //  Back to the home screen from wherever it is.
    void go_home(double seconds = 120);

    //  From the page of a stage that is open. How many times it was won.
    int repeat_stage(const StageOptions& options);
    //  To the page with the four slots, unless it is open already.
    void open_recruit();
    //  From that page. How many recruitments were started.
    int recruit(const RecruitOptions& options);
    //  From the home screen: makes these in the Workshop of the Base. How many times something was made. (AIPlaysAll_ArknightsWorkshop.cpp)
    int run_workshop(const std::vector<WorkshopWish>& wishes);
    //  From the home screen: goes through the Operator page and writes down who is there. (AIPlaysAll_ArknightsOperators.cpp)
    OperatorList read_operators();
    //  From the map of its chapter or event: opens the page of this stage ("1-7"). (AIPlaysAll_ArknightsFight.cpp)
    void open_stage(const QString& stage);
    //  From the page of a stage: plays it by a script, without Auto Deploy. Ends when the Sanity is used up too.
    FightResult fight(const StageScript& script, const FightOptions& options);
    //  The orders of a script on the screen as it is. How many did not work out.
    int run_script(const StageScript& script, const FightOptions& options);
    //  From the page of Sarkaz's Furnaceside Fables, or from a run of it: gives runs up that passed two floors and begins new ones,
    //  until one begins with 2 Plans. (AIPlaysAll_ArknightsStrategies.cpp)
    PlansResult look_for_plans(const PlansOptions& options);
    //  Each part from the home screen; what did not work out is in "missed".
    void daily_round(const RoundOptions& options, QStringList& missed);

protected:
    virtual bool answer_own(const PhoneGame::Screen& screen) override;

private:
    void happened(Event event);
    //  Touches one of the home screen's words and waits until "seen".
    PhoneGame::Screen open(const QString& word, double seconds, const std::function<bool(const PhoneGame::Screen&)>& seen, const QString& what);

    //  The overview of the Base, from the home screen.
    PhoneGame::Screen open_base();
    void open_workshop();
    //  Makes this the material on the Workshop's page. False: it could not be found there.
    bool choose_in_workshop(const WorkshopWish& wish);
    void collect_base();
    void visit_friends();
    void claim_credits();
    void collect_missions();
    void open_recent_stage();

    //  Integrated Strategies: touches a card of this page and agrees to it, until the page is gone.
    void choose_in_strategy(const QPoint& card, StrategyStart page, const QString& name);
    void choose_strategy_squad(const std::string& squad);
    //  From the page of the theme: gives up the run, which has to be past the second floor.
    void give_up_strategy();
    //  From a run to the page of the theme.
    void leave_strategy();
    //  Until a run that somebody else plays is on floor 3 or over.
    void watch_strategy();

    bool take_potion(const PhoneGame::Screen& screen);
    bool hire();
    //  The hours on the open page: when they were not read, that part is read once more by itself.
    std::optional<int> hours_on(const PhoneGame::Screen& page);
    //  Sets the time and the tags of the open page and starts.
    enum class Slot{
        STARTED,
        LEFT,           //  a rare tag, for the player
        NO_PERMIT,
    };
    Slot fill_slot(const RecruitOptions& options);

    const PlayOptions m_options;
};


void add_tests_Arknights(UnitTestDatabase& database);


}
}
}
#endif
