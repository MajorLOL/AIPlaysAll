/*  AIPlaysAll Fate/Grand Order: how it is played
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What Fate/Grand Automata does (FGA, MIT, see CREDITS.md), written anew
 *  against PhoneGame::Host, so that a test plays it with a phone that is only
 *  made up:
 *
 *    - QuestBot: the same quest again and again: the support, the party, the
 *      battle (skills, Noble Phantasms and cards), the results and the AP.
 *      Or the quest at the top of the list, which is another one each time: the
 *      floors of a tower, or quests that are only a story.
 *    - SummonBot: Friend Point summons.
 *    - LotteryBot: the lottery (roulette) of an event.
 *    - describe(): what is seen on the screen, without touching anything.
 *
 *  None of them ever spends Saint Quartz.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_FateGrandOrder_Bot_H
#define PokemonAutomation_AIPlaysAll_FateGrandOrder_Bot_H

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include <opencv2/core/mat.hpp>
#include <QImage>
#include <QSize>
#include "AIPlaysAll/AIPlaysAll_PhoneGame.h"
#include "FateGrandOrder_Command.h"
#include "FateGrandOrder_Places.h"
#include "FateGrandOrder_Vision.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace FateGrandOrder{


//  How a bot came to its end.
struct Ending{
    bool good = true;           //  false: something is wrong, and somebody has to look at the phone
    std::string why;
};

enum class Event{
    RUN,
    TURN,
    FRUIT,
    WITHDRAWAL,
    SUMMON,
};
using Counter = std::function<void(Event)>;


//  When something is used that the skill command does not name.
enum class Use{
    NEVER,
    DANGER,         //  while a dangerous enemy or an enemy Servant is on the field
    ALWAYS,
};

struct SupportWish{
    SupportClass filter = SupportClass::AS_IT_IS;
    std::vector<SupportClass> next_filters;     //  one after the other when nobody fits, before the list is updated
    //  Any of these pictures, for the Servant and for the Craft Essence. Both empty: the first support of the list.
    std::vector<cv::Mat> servants;
    std::vector<cv::Mat> essences;
    bool limit_broken = false;      //  the Craft Essence at its highest limit break
    std::vector<int> skills;        //  0 to 2: these are at level 10
    std::vector<int> appends;       //  0 to 4: these append skills are at level 10
    int phantasm_level = 1;         //  of the Noble Phantasm, at least
    bool friends_only = false;
    int refreshes = 3;              //  how often the list is updated when nobody fits
    bool first_after_all = true;    //  and then: the first of the list, or stop

    bool levels() const{ return !skills.empty() || !appends.empty() || phantasm_level > 1; }
    bool any() const{ return servants.empty() && essences.empty() && !friends_only && !levels(); }
};

//  Which quest of the list is played.
enum class Play{
    SAME,           //  the one at the top, again and again
    NEXT,           //  the one at the top, which is another one each time: the floors of a tower
    STORIES,        //  the same for quests without a battle
};

struct QuestSettings{
    Play play = Play::SAME;
    SkillCommand command;
    CardPriority priority;
    Use phantasms = Use::DANGER;
    Use skills = Use::NEVER;
    Target skill_target = Target::FIRST;    //  for a skill of "skills" that asks for one
    bool aim = true;                //  attack a dangerous enemy or an enemy Servant first
    int party = 0;                  //  1 to 15; 0: the one that is chosen
    int parties = 1;                //  so many take turns, from "party" on
    int heals = 0;                  //  so many Command Spells at most for the HP of a Servant
    int heal_below = 30;            //  percent
    SupportWish support;
    std::vector<Fruit> fruits;      //  in this order
    int most_fruits = 0;
    bool wait_for_ap = false;
    int runs = 0;                   //  0: no end
    std::function<bool()> stop_asked;   //  after this run (empty: never)
    int pause_wave = 0;             //  stop at the start of this turn, in the battle (from 1; 0: never)
    int pause_turn = 1;
    bool stop_at_bond = false;      //  the bond level of a Servant goes up
    bool stop_at_essence = false;   //  a bond Craft Essence
    bool stop_at_reward = false;    //  the reward of a quest that was cleared for the first time
    bool withdraw = false;          //  after a lost battle; false: stop
    bool skip_story = true;
};


//  The eyes and the hands that the bots share.
class Player{
protected:
    Player(PhoneGame::Host& host, const Pictures& pictures, Counter counter);
    ~Player() = default;

    //  A new picture of the phone. see(), find() and the rest look at the last one.
    void look();
    bool see(Pic pic, const Area& area, double alike = ALIKE) const;
    std::optional<Seen> find(Pic pic, const Area& area, double alike = ALIKE) const;
    //  New pictures until it is there, or gone. False: not within so many seconds.
    bool wait_for(Pic pic, const Area& area, double seconds, double alike = ALIKE);
    bool wait_gone(Pic pic, const Area& area, double seconds, double alike = ALIKE);

    void tap(Place place, int then_msec = 300);
    void wait(double seconds);
    void log(const std::string& text, Color color = Color());
    //  What is written in a part of the last picture, with the places in the pixels of that picture.
    std::vector<PhoneGame::TextLine> read(const Area& area);

    [[noreturn]] void end(bool good, const std::string& why);
    void count(Event event);
    //  "Retry" after a lost connection.
    bool retry();
    bool upright() const{ return m_picture_size.height() > m_picture_size.width(); }

    //  A phone can keep a black strip beside its camera, and has the game in the rest of the picture. For the last
    //  picture: is the game between what is black at its sides? Gives how it was seen before, when that changes.
    //  "anew": forget what was thought until now, because nothing on the screen is known any more.
    struct Before{
        Sight sight;
        Places places;
    };
    std::optional<Before> fit(bool anew = false);

    struct End{
        Ending ending;
    };

    PhoneGame::Host& m_host;
    const Pictures& m_pictures;
    Sight m_sight;
    Places m_places;

private:
    Counter m_counter;
    Layout m_layout;
    QSize m_picture_size;
    std::pair<int, int> m_strips{0, 0};
    bool m_fitted = false;          //  the game was seen with these strips
};


class QuestBot : private Player{
public:
    QuestBot(PhoneGame::Host& host, const Pictures& pictures, QuestSettings settings, Counter counter);
    //  Plays until an end that the settings give, or until something is in the way.
    Ending run();

private:
    //  One screen that is known: does what it asks for, and gives its name. None: this screen is not known.
    const char* known_screen();
    //  The game got further. Without that for a while, the program stops: see run().
    void progress(){ m_progress_at = m_host.now(); }
    void unknown_screen();
    //  After fit(): what is kept of this battle was cut out at the wrong places.
    void moved(const Before& before);

    //  Around the battle
    void new_run();
    void stop_when_asked();
    void no_battle();
    [[noreturn]] void message_before_quest();
    void answer_start_question();
    void pick_quest();
    //  The quest at the top is the one that was just done, also after a while.
    //  The name of the first quest of the list, once it stands still in its full light. Empty: the list is gone.
    cv::Mat steady_quest_name();
    bool same_quest();
    void after_quest();
    void restore_ap();
    void support();
    void start_quest();
    void choose_party();
    void result();
    void withdraw();

    //  The supports
    enum class Find{ TAKEN, GONE, FURTHER_DOWN, REFRESH };
    //  The list, also while a window is over it. Nothing of it is ever touched without it: the battle can be there already.
    bool support_screen() const;
    void wait_for_supports();
    void refresh_supports();
    //  After a tap on a support: true when the list goes away within so many seconds.
    bool support_taken(double seconds);
    void first_support();
    Find wished_support();
    bool fits(int setup_y) const;
    //  The list is there, and no window is over it.
    bool classes_there();
    void show_class(size_t which);
    //  False: there is none after this one.
    bool next_class();
    //  Those of the supports that have the levels that are asked for.
    std::vector<int> with_levels(std::vector<int> setups);
    //  The list with the skills, or with the append skills. False: that was not seen.
    bool show_skills(bool append);

    //  The battle
    bool battle_screen() const{ return see(Pic::BATTLE, m_places.battle_mark()); }
    bool party_screen() const;
    //  The five cards: enough of them are known.
    bool card_screen() const;
    void turn();
    //  Is the number of the wave still the one of m_wave_picture?
    bool same_wave(const Sight& sight, const Area& area) const;
    void see_wave();
    void see_servants();
    void see_danger();
    int master();
    bool target_window() const;
    //  A Command Spell for the Servant that has the least HP.
    void heal();
    void act(const Action& action);
    void use_skill(Place place, const std::vector<Target>& targets);
    void answer_skill_question();
    void use_ready_skills();
    void order_change(const Action& action);
    Target place_of(Target target) const;
    bool wait_for_battle(double seconds);
    void attack(const std::vector<int>& phantasms, int cards_first);
    std::array<Card, 5> cards() const;
    bool now(Use use) const{ return use == Use::ALWAYS || (use == Use::DANGER && m_danger >= 0); }

    const QuestSettings m_settings;
    std::vector<SupportClass> m_classes;    //  of the supports, in their order; none: as it is in the game

    int m_runs = 0;
    int m_heals = 0;
    int m_fruits = 0;
    int m_lost_in_a_row = 0;
    std::vector<Fruit> m_fruits_left;
    bool m_party_chosen = false;
    bool m_going_on = false;            //  "Repeat": the battle begins right after the support
    bool m_in_battle = false;
    bool m_story_possible = true;
    bool m_story_said = false;
    bool m_last_run = false;            //  no more Ordeal Call entries
    double m_known_at = 0;
    double m_strips_at = 0;
    double m_cards_at = 0;
    bool m_unknown_said = false;
    std::string m_screen;
    double m_progress_at = 0;
    bool m_loss_seen = false;           //  this lost battle was counted
    bool m_withdrawn = false;           //  and no quest was chosen since then
    double m_refreshed_at = -1000;
    size_t m_class = 0;                 //  the one that the list shows
    bool m_eleven = false;              //  the list has one class more, and they are closer together
    //  For Play::NEXT and Play::STORIES
    bool m_story_seen = false;          //  since the quest was chosen
    bool m_quest_done = false;          //  the one of m_quest_name, and no other was chosen since then
    cv::Mat m_quest_name;
    double m_menu_light = 0;            //  the button Menu at its brightest: darker is behind a window, or not there yet
    std::optional<double> m_start_at;   //  the first tap on Start Quest, while the battle does not begin

    //  This run
    int m_wave = -1;
    int m_turn = -1;
    cv::Mat m_wave_picture;
    bool m_same_wave = false;           //  whatever its picture is like
    bool m_wait_said = false;           //  that the command waits for the next wave: once is enough
    int m_danger = -1;                  //  the enemy that is aimed at
    bool m_same_turn = false;           //  the cards of this turn were not played yet
    bool m_from_start = false;          //  a battle that this program did not begin is taken for a new one
    int m_card_tries = 0;               //  how often they were chosen again
    int m_windows = 0;                  //  windows that were closed in this turn
    struct Fighter{
        bool there = true;
        cv::Mat look;
        std::array<cv::Mat, 3> ready;   //  its skills, as they look when they can be used
    };
    std::array<Fighter, 3> m_fighters;

    std::optional<int> m_master;
    Layout m_master_layout;
    std::optional<bool> m_skill_question;   //  does the game ask before a skill?
};


class SummonBot : private Player{
public:
    //  most: how many times (0: until the points or the room are used up).
    SummonBot(PhoneGame::Host& host, const Pictures& pictures, int most, Counter counter);
    Ending run();

private:
    //  What a page with summons costs: Friend Points, or something else (Saint Quartz).
    bool friend_points() const;
    //  One round. False: nothing that is known.
    bool page();
    void ask(Place button, Place ok, bool first_page);

    const int m_most;
    int m_count = 0;

    bool m_begun = false;           //  the page of the Friend Points was seen
    double m_known_at = 0;
    double m_step_at = 0;           //  the last time that something came through
    int m_tries = 0;                //  taps since then
    int m_other_points = 0;         //  how often in a row it was not the page of the Friend Points

    //  A summon that was asked for, until its result is there.
    bool m_asked = false;
    double m_asked_at = 0;
    Place m_ok;
    bool m_from_first = false;      //  asked for on the first page, not on the page with a result
    bool m_gone = false;            //  the page went away since then
};


class LotteryBot : private Player{
public:
    LotteryBot(PhoneGame::Host& host, const Pictures& pictures);
    Ending run();

private:
    void round();

    cv::Mat m_before;
    int m_same = 0;
    bool m_seen = false;            //  a mark of the lottery: this is one
    double m_started_at = 0;
    double m_lying_at = 0;          //  the last time that the phone was not upright
};


//  What the program sees on a picture, one line each: the shape of the game, every mark that it
//  knows with how alike it is, and what it takes the screen for. "read" is for what is written.
using Reader = std::function<std::vector<PhoneGame::TextLine>(const QImage& picture)>;
std::vector<std::string> describe(const QImage& picture, const Pictures& pictures, const Reader& read = nullptr);

//  The Servant and the Craft Essence of the supports that are wholly in the picture, as pictures to look for.
struct SupportPictures{
    QImage servant;
    std::vector<QImage> essences;       //  two of a Grand Servant, and one of the others
};
std::vector<SupportPictures> support_pictures(const QImage& picture, const Pictures& pictures);


}
}
}
#endif
