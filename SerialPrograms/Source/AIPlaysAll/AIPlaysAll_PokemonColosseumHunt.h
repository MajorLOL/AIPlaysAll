/*  AIPlaysAll Pokemon Colosseum: Shiny Hunt
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Resets for a shiny Shadow Pokemon. What was found out about shinies in this
 *  game, and why the program works as it does:
 *
 *    - Only Shadow Pokemon can be shiny for the player: Espeon, Umbreon, Plusle
 *      and Ho-Oh never are.
 *    - The game makes a Shadow Pokemon with a made-up ID of its trainer, and
 *      makes it again when it would be shiny for that ID. So it never shines
 *      when it is sent out. With the snag it gets the ID of the player, and
 *      only then it is shiny or not: 1 in 8192.
 *    - It is fixed the first time that it is sent out, also when it was not
 *      snagged. So the save has to be from before that, and every try begins
 *      with a reset.
 *    - The game has no buttons to reset it: that is the option.
 *    - It only saves at a PC. So after a reset the program walks to the trainer:
 *      the player writes down the way (colosseum_way()).
 *
 *  So each try snags it, finishes the battle and looks at its summary. What a
 *  shiny one looks like is not known: NormalColours compares the colours of the
 *  summary with those of the tries before it, and what is clearly different
 *  stops the program. A picture of every try is kept as well.
 *
 *  ColosseumStart and ColosseumSnag decide what to press. They have no
 *  controller and no video, so a test can play a try with them
 *  (add_tests_PokemonColosseumHunt()).
 *
 *  Experimental: not tried on a console, and without pictures of the bag, the
 *  party and the summary.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonColosseumHunt_H
#define PokemonAutomation_AIPlaysAll_PokemonColosseumHunt_H

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll_PokemonOrreScreen.h"
#include "AIPlaysAll_ResetPictures.h"

namespace PokemonAutomation{
    class ImageViewRGB32;
namespace AIPlaysAll{


//
//  The colours
//

//  How much of a picture has which colour. The parts together are 1.
struct ColourParts{
    std::array<double, 12 * 2 * 2 + 4> parts{};

    void add(const ColourParts& x, double times);
    //  0: the same, 1: no colour in common.
    double difference(const ColourParts& x) const;
};
ColourParts colour_parts(const ImageViewRGB32& image);

class NormalColours{
public:
    //  "limit": this much difference is always normal.
    explicit NormalColours(double limit) : m_least(limit) {}

    struct Result{
        bool first = false;         //  There was nothing to compare it with.
        bool different = false;
        double difference = 0;
        double limit = 0;
    };
    Result add(const ColourParts& colours);

private:
    const double m_least;
    ColourParts m_normal;
    std::vector<double> m_differences;
    size_t m_count = 0;
};


//
//  From the reset to the battle
//

//  A step of the way from the PC to the trainer.
struct ColosseumStep{
    enum class Do{
        WALK,
        WAIT,
        PRESS_A,
    };
    Do what = Do::WAIT;
    double x = 0;       //  WALK: +1 is right.
    double y = 0;       //  WALK: +1 is up.
    uint32_t ms = 0;
};
//  "down 1.5, up left 2, wait 3, A". False: "wrong" is the step that is not one.
bool colosseum_way(const std::string& typed, std::vector<ColosseumStep>& steps, std::string& wrong);

class ColosseumStart{
public:
    enum class Press{
        NOTHING,
        A,
        B,
        START,
        //  Choose this line of the menu, and press A.
        STORY_MODE,
        CONTINUE,
        //  The way to the trainer. Then walked().
        WALK,
    };
    //  "from_the_title": after a reset. Otherwise the player stands in the game
    //  already.
    ColosseumStart(bool from_the_title, WallClock now);

    //  "text": all of the screen. "dark": the picture is black.
    Press next(const std::string& text, bool dark, WallClock now);
    //  After CONTINUE: it took a while to find the line, and only now it is
    //  pressed.
    void continued(WallClock now){ m_quiet = now; }
    void walked(WallClock now);

    //  A battle now is not one of this try: the game was not reset.
    bool too_early() const{ return m_place == Place::TITLE; }
    //  Why it cannot go on.
    const std::string& problem() const{ return m_problem; }

private:
    Press failed(std::string problem);

    enum class Place{
        TITLE,
        LOADING,
        FIELD,
    };
    Place m_place;
    WallClock m_since;
    //  LOADING: since when nothing was loading. FIELD: the last text.
    WallClock m_quiet;
    std::string m_problem;
};


//
//  The battle
//

class ColosseumSnag{
public:
    enum class Action{
        PRESS,
        //  ITEM is chosen: throw the ball. At the second opponent when
        //  "second_target()" says so. Then thrown().
        THROW,
        //  It is snagged and the battle is over.
        DONE,
        //  "problem" says why.
        FAILED,
    };
    struct Next{
        Action action = Action::PRESS;
        OrreStep step;
    };

    //  "pokemon": its name, as the game writes it.
    ColosseumSnag(std::string pokemon, std::vector<DqWords> favourites, WallClock now);
    ~ColosseumSnag();

    //  It is not known yet if the Pokemon is there: read the upper part of the
    //  screen as well when there is a menu.
    bool looks_for_it() const{ return !m_out && !m_snagged; }
    //  What a text before the first menu said about it.
    void read_before(const std::string& text);
    Next next(const OrreLook& look, const std::string& above, WallClock now);
    void thrown(bool ok, WallClock now);

    bool second_target() const{ return m_second_target; }
    bool snagged() const{ return m_snagged; }
    uint32_t throws() const{ return m_throws; }
    const std::string& problem() const{ return m_problem; }
    //  After FAILED the battle can still go on.
    OrreBattle::State battle() const{ return m_battle.state(); }
    //  The words after the battle have begun, and with what is on the screen now
    //  it is over: how it ended.
    bool battle_ended() const{ return m_battle.ended(); }
    OrreBattle::State finish_battle(){
        m_battle.finish(OrreBattle::State::OVER);
        return m_battle.state();
    }

private:
    Next failed(std::string problem);
    static Next press(OrrePress button, uint32_t wait_ms);
    Next command(const OrreLook& look);

    const std::string m_pokemon;
    OrreBattle m_battle;
    WallClock m_last_menu_at;
    bool m_out = false;
    bool m_snagged = false;
    //  In this turn.
    bool m_threw = false;
    //  The ball reached it, and did not hold it.
    bool m_reached = false;
    bool m_blocked = false;
    bool m_second_target = false;
    uint32_t m_throws = 0;
    //  In a row: that one is no Shadow Pokemon.
    uint32_t m_refused = 0;
    uint32_t m_no_ball = 0;
    //  CALL, since the last ball.
    uint32_t m_calls = 0;
    int m_directions = 0;
    std::string m_problem;
};


//
//  The program
//

enum class ColosseumReset{
    BLUERETRO,
    MYSELF,
    SUSPEND_POINT,
};

class PokemonColosseumHunt_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    PokemonColosseumHunt_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class PokemonColosseumHunt : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    PokemonColosseumHunt();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    EnumDropdownOption<ColosseumReset> RESET;
    StringOption WAY;
    IntegerEnumDropdownOption POKEMON;
    StringOption BALL;
    StringOption MOVES;
    FloatingPointOption DIFFERENCE;
    SimpleIntegerOption<uint32_t> MAX_TRIES;
    ResetPicturesOption KEEP_PICTURES;
    EventNotificationOption NOTIFICATION_FOUND;
    EventNotificationOption NOTIFICATION_RESET;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


void add_tests_PokemonColosseumHunt(UnitTestDatabase& database);



}
}
#endif
