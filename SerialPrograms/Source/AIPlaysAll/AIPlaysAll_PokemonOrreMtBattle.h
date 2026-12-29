/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: Mt. Battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Levels up a team on Mt. Battle, in the story of both games: a hundred
 *  trainers in ten areas (XD calls them zones), each on a platform of his own.
 *  What is known of it, from guides and played-through texts:
 *
 *    - Every battle is a double battle. After each one the game heals the party
 *      (HP, PP and status) by itself, so there is no stop to heal. Only the
 *      hundredth does not.
 *    - The platforms are joined by stairs and bridges: the player walks to the
 *      next trainer and talks to him.
 *    - After the tenth trainer of an area comes the break room: "You have
 *      cleared AREA 1! Congratulations!", "Would you like to go on to the next
 *      AREA?" with ADVANCE and STOP, and the question if ABRA should take the
 *      player down. It has a PC to change the party and to save.
 *    - A loss ends the area: the game asks to continue, and then it begins at
 *      its first trainer again. Walking back in the middle of an area counts as
 *      a loss too. A cleared area stays cleared.
 *
 *  What nobody could tell is where the bridges are. OrreWalk looks for the next
 *  trainer: it walks in one direction after the other, longer every time, and
 *  presses A. It remembers the way for the next time. When it does not find
 *  him it asks for help, and there is an option to walk yourself and have the
 *  program only fight.
 *
 *  OrreMtBattle decides what to do from what was read. It has no controller and
 *  no video, so a test can climb a made-up mountain with it
 *  (add_tests_PokemonOrreMtBattle()).
 *
 *  Experimental: not tried on a console, and without pictures of Mt. Battle.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonOrreMtBattle_H
#define PokemonAutomation_AIPlaysAll_PokemonOrreMtBattle_H

#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll_PokemonOrreMenu.h"
#include "AIPlaysAll_PokemonOrreScreen.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//
//  The way to the next trainer
//

class OrreWalk{
public:
    //  Hold the stick this way for so long, and press A at the end.
    struct Leg{
        int direction = 0;      //  0 is away from the player, then clockwise, eight of them.
        uint32_t ms = 0;

        double x() const;
        double y() const;       //  +1 is away from the player.
    };

    //  "place": from which trainer it goes, for the way that was found before.
    void begin(int place);
    Leg next();
    //  This is where it had to go.
    void arrived();

    size_t legs() const{ return m_legs.size(); }

private:
    void plan_round();

    int m_place = -1;
    int m_forward = 0;                  //  The direction that worked last.
    int m_round = 0;
    std::deque<Leg> m_planned;
    std::vector<Leg> m_legs;            //  Since begin().
    std::map<int, std::vector<Leg>> m_known;
};


//
//  What to do
//

//  What the texts between two battles are about. The words were not seen in the
//  games but in guides and in what players wrote down, so more than one way to
//  say it counts.
enum class MtBattleWords{
    NOTHING,
    OTHER,
    TITLE,              //  The menu of the game, before it is loaded.
    CLEARED,            //  "You have cleared AREA 1!"
    NEXT_AREA,          //  "Would you like to go on to the next AREA?"
    TELEPORT,           //  "... have our ABRA TELEPORT you back ...?"
    QUIT,               //  To give up, or to walk away.
    GO_ON,              //  After a loss: to begin the area again.
    READY,              //  To begin the battle.
    BATTLE,             //  "... would like to battle!"
};
//  "area": its number, when it is said.
MtBattleWords mt_battle_words(const std::string& text, int& area);


enum class MtBattleWalk{
    PROGRAM,
    PLAYER,
};
enum class MtBattleBreak{
    GO_ON,
    SAVE,
    STOP,
};

class OrreMtBattle{
public:
    struct Goals{
        MtBattleWalk walk = MtBattleWalk::PROGRAM;
        MtBattleBreak after_area = MtBattleBreak::GO_ON;
        uint32_t battles = 0;           //  0: no limit.
        int level = 0;                  //  0: no limit.
        size_t pokemon_at_level = 1;
        //  Only stop for that after an area: who walks away in the middle of one
        //  loses it.
        bool level_after_area = false;
        uint32_t losses_in_a_row = 1;
    };
    enum class Action{
        PRESS,          //  "step"
        WALK,           //  "leg"
        SAVE,           //  With the menu, or at the PC. Then saved().
        ASK_FOR_HELP,   //  Once: the next trainer was not found. Then it waits.
        STOP,           //  "reason" says why.
    };
    struct Next{
        Action action = Action::PRESS;
        OrreStep step;
        OrreWalk::Leg leg;
    };

    OrreMtBattle(std::vector<DqWords> favourites, const Goals& goals, WallClock now);
    ~OrreMtBattle();

    Next next(const OrreLook& look, WallClock now);
    //  After SAVE. What went wrong, or nothing.
    void saved(const std::string& problem, WallClock now);

    //  What there is to tell since the last time.
    std::vector<std::string> remarks(){ return std::exchange(m_remarks, {}); }

    const std::string& reason() const{ return m_reason; }
    //  It stopped because something is wrong, not because it is done.
    bool failed() const{ return m_failed; }

    bool in_battle() const{ return m_battle != nullptr; }
    uint32_t battles() const{ return m_battles; }
    uint32_t won() const{ return m_won; }
    uint32_t lost() const{ return m_lost; }
    uint32_t areas() const{ return m_areas; }
    bool level_is_reached() const{ return enough_levels(); }
    //  The levels that were read, by name.
    const std::vector<std::pair<std::string, int>>& levels() const{ return m_levels; }

private:
    Next stop(std::string reason, bool failed);
    static Next press(OrrePress button, uint32_t wait_ms);
    //  Between two battles, from now on.
    void walk_from(int place, WallClock now);
    void begin_battle(WallClock now);
    //  STOP, or something to go on with.
    Next end_battle(WallClock now);
    Next between(const OrreLook& look, WallClock now);
    Next answer(const std::string& text, MtBattleWords words, WallClock now);
    void level_up(const std::string& text);
    //  True: that was the last one.
    bool one_lost();
    bool enough_levels() const;

    const std::vector<DqWords> m_favourites;
    const Goals m_goals;
    std::unique_ptr<OrreBattle> m_battle;
    OrreWalk m_walk;

    uint32_t m_battles = 0;
    uint32_t m_won = 0;
    uint32_t m_lost = 0;
    uint32_t m_areas = 0;
    uint32_t m_lost_in_a_row = 0;
    std::vector<std::pair<std::string, int>> m_levels;

    int m_trainer = 0;                  //  In this area, from where it began.
    bool m_in_break_room = false;
    bool m_must_save = false;
    //  How the last battle ended was not read.
    bool m_unknown_end = false;
    bool m_asked_for_help = false;
    bool m_first = true;

    WallClock m_since;                  //  Between two battles, or since the way began.
    WallClock m_last_text_at;
    bool m_text_since_leg = true;
    std::string m_last_text;
    int m_waited = 0;                   //  Looks at a text that was not there before.
    int m_same_text = 0;
    //  How often a question came back after a no.
    std::map<std::string, int> m_questions;

    std::vector<std::string> m_remarks;
    bool m_stopped = false;
    std::string m_reason;
    bool m_failed = false;
};


//  Saving, from the question if the game should be saved up to the word that it
//  is: what to press on this text.
struct OrreSaving{
    enum class Is{
        BUSY,
        DONE,
        //  It would replace another game, or it does not work.
        REFUSED,
        SOMETHING_ELSE,
    };
    Is is = Is::SOMETHING_ELSE;
    OrreStep step;
};
OrreSaving orre_saving(const std::string& text);

class OrrePlayer;
//  These two say what went wrong, or nothing.
//  Pokemon XD has SAVE in the menu of the field.
std::string orre_save_with_menu(OrrePlayer& player);
//  A menu with SAVE is open, or the question if the game should be saved.
std::string orre_save_here(OrrePlayer& player);



//
//  The program
//

class OrreMtBattle_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    explicit OrreMtBattle_Descriptor(OrreGame game);

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;

private:
    OrreGame m_game;
};

class OrreMtBattleProgram : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    explicit OrreMtBattleProgram(OrreGame game);

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    OrreGame m_game;
    StaticTextOption HOW_TO;
    EnumDropdownOption<OrreConsole> CONSOLE;
    StringOption MOVES;
    BooleanCheckBoxOption LEARN;
    StringOption KEEP;
    EnumDropdownOption<MtBattleWalk> WALK;
    EnumDropdownOption<MtBattleBreak> AFTER_AREA;
    SimpleIntegerOption<uint32_t> BATTLES;
    SimpleIntegerOption<uint8_t> LEVEL;
    SimpleIntegerOption<uint8_t> POKEMON_AT_LEVEL;
    SimpleIntegerOption<uint16_t> MAX_LOSSES;
    EventNotificationOption NOTIFICATION_HELP;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


void add_tests_PokemonOrreMtBattle(UnitTestDatabase& database);



}
}
#endif
