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
struct RoundOptions{
    bool base = true;
    bool friends = true;
    bool credits = true;
    bool recruit = true;
    RecruitOptions recruitment;
    bool stage = false;
    StageOptions stages;
    bool missions = true;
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
    //  Each part from the home screen; what did not work out is in "missed".
    void daily_round(const RoundOptions& options, QStringList& missed);

protected:
    virtual bool answer_own(const PhoneGame::Screen& screen) override;

private:
    void happened(Event event);
    //  Touches one of the home screen's words and waits until "seen".
    PhoneGame::Screen open(const QString& word, double seconds, const std::function<bool(const PhoneGame::Screen&)>& seen, const QString& what);

    void collect_base();
    void visit_friends();
    void claim_credits();
    void collect_missions();
    void open_recent_stage();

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
