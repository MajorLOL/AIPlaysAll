/*  PokemonLZA - Hyperspace survey
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  What to do inside a Hyperspace wild zone or battle zone: out from the portal
 *  in all directions in turn, at whatever can be locked on to, and back by the
 *  map. And the fight in the arena of a Rogue Mega Pokemon. There is no minimap
 *  in there, so this knows no places, only directions. The hooks keep it apart
 *  from the console, so that it also runs in a made-up game.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_HyperspaceSurvey_H
#define PokemonAutomation_PokemonLZA_HyperspaceSurvey_H

#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Time.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


//
//  What the screen tells
//

//  One row of the panel, such as "0/5 Catch wild Pokemon 1,200pts".
struct HyperspaceTask{
    int done = 0;
    int need = 0;
    //  0 when they did not read.
    int points = 0;
    //  Its place on the panel, 0 at the top.
    size_t row = 0;

    bool operator==(const HyperspaceTask&) const = default;
};

struct HyperspacePanel{
    //  The numbers of the bar.
    std::optional<int> have;
    std::optional<int> need;
    //  How full the bar is, 0 to 1. None: it did not read.
    std::optional<double> share;
    //  All the points are there: the bar has no numbers then.
    bool full = false;
    std::vector<HyperspaceTask> tasks;
    //  How many tasks show, also those that did not read. 0: not known.
    size_t rows = 0;
};

enum class HyperspaceScreen{
    //  The dial or the panel of Hyperspace shows.
    HYPERSPACE,
    //  The player can move, and nothing tells where: a dial that did not read,
    //  or a room in the city.
    SOMEWHERE,
    //  The minimap shows: back in the city.
    CITY,
    //  A text or a question.
    DIALOG,
    //  The menu after a lost fight in an arena.
    TRY_AGAIN,
    //  A menu whose rows do not read: it is still opening.
    OPENING,
    //  The map or another menu.
    MENU,
    //  A fade, a film, or a screen that is not known.
    OTHER,
};

struct HyperspaceLook{
    HyperspaceScreen screen = HyperspaceScreen::OTHER;
    //  The clock, when it reads.
    std::optional<int> calories = std::nullopt;
    //  DIALOG, TRY_AGAIN: the rows of the menu. 0 when there is none.
    size_t rows = 0;
    //  The dial of the clock shows, also when its number does not read.
    bool dial = false;

    bool dial_shows() const{ return dial || calories.has_value(); }
};


//
//  What the looks add up to
//

//  The calories run down between 1 and 10 a second. A number that does not fit
//  that is a misread one, unless it stays.
class CalorieClock{
public:
    void read(int calories, WallClock now);

    bool known() const{
        return m_last.has_value();
    }
    //  Calories per second; the fastest there is before it is measured.
    double rate() const;
    //  How many there should be by now.
    std::optional<double> left(WallClock now) const;
    //  Nearly nothing should be left by now.
    bool ran_out(WallClock now) const;

private:
    struct Reading{
        int calories;
        WallClock when;
    };
    static bool follows(const Reading& before, const Reading& after);

    std::optional<Reading> m_first;
    std::optional<Reading> m_last;
    std::vector<Reading> m_doubtful;
};


//  What the player does for the tasks. The panel has no names that are read:
//  which way is for which task shows by the counts.
enum class SurveyWay : size_t{
    FIGHT,      //  Attacks on what is locked on to.
    BALL,
    STRIKE,     //  Moves on whatever is ahead: no lock-on tells of an object.
    PICK_UP,
};
constexpr size_t SURVEY_WAYS = 4;

//  The tasks, over many looks at the panel. A row can be missing in one.
class SurveyCount{
public:
    struct Task{
        HyperspaceTask task;
        //  How much each way added.
        std::array<int, SURVEY_WAYS> raised{};

        bool open() const{
            return task.done < task.need;
        }
        std::optional<SurveyWay> way() const;
    };

    //  Whether this look says something new. That has to show twice in a row:
    //  only then the second call of add() takes it.
    bool is_news(const HyperspacePanel& panel) const;
    //  Returns about how many points the progress is worth, half tasks too.
    double add(const HyperspacePanel& panel, std::optional<SurveyWay> way);

    const std::vector<Task>& tasks() const{
        return m_tasks;
    }
    std::optional<int> have() const{
        return m_have;
    }
    std::optional<int> need() const{
        return m_need;
    }
    bool full() const;
    bool all_done() const;
    size_t tasks_done() const{
        return m_done;
    }
    //  By the numbers of the bar; by the tasks when those do not read.
    int points() const;

private:
    //  Which known task each row is; nothing when they do not fit.
    std::optional<std::vector<size_t>> match(const std::vector<HyperspaceTask>& rows) const;
    //  By what the tasks can give.
    bool can_be(int have) const;

    std::vector<Task> m_tasks;
    std::optional<int> m_first_have;
    std::optional<int> m_have;
    std::optional<int> m_need;
    //  A number that cannot be, and how often in a row.
    std::optional<int> m_odd_have;
    size_t m_odd_times = 0;
    std::optional<double> m_share;
    bool m_full = false;
    size_t m_rows = 0;
    size_t m_done = 0;
    int m_task_points = 0;
};


//
//  The survey
//

enum class HyperspaceRun{
    //  Ran all the way.
    DONE,
    //  Against something: the picture hardly changed.
    STUCK,
    //  Something can be locked on to.
    TARGET,
    //  An A button shows.
    PROMPT,
};

//  Where the player is on the map, in metres from the portal.
struct HyperspaceSpot{
    double right = 0;
    double down = 0;
};

struct HyperspaceHooks{
    std::function<WallClock()> now;
    std::function<void(Milliseconds duration)> wait;
    std::function<HyperspaceLook()> look;
    //  The panel; none when it does not read.
    std::function<std::optional<HyperspacePanel>()> panel;

    //  Runs `degrees` to the right of where the camera looks, then looks ahead
    //  for something to lock on to, still running. Ends early at a target, and
    //  at an A button when `stop_at_prompt`.
    std::function<HyperspaceRun(double degrees, Milliseconds duration, bool stop_at_prompt)> run;
    //  The camera behind the player.
    std::function<void()> look_ahead;
    //  Turns the camera all around; true when something can be locked on to.
    std::function<bool()> look_around;

    //  One attack. False with nothing to lock on to.
    std::function<bool()> attack;
    std::function<void()> throw_ball;
    //  Move 0 to 3 of the Pokemon that is out, straight ahead.
    std::function<void(size_t move)> strike;
    //  Presses A and gets through what it says.
    std::function<void()> pick_up;

    //  By the map to the portal; false when that did not work, with the map
    //  closed again. Not possible while something is after the player.
    std::function<bool()> to_portal;
    //  Out of a text or a menu, without saying yes.
    std::function<void()> dismiss;

    //  Sends out the first Pokemon that can fight, when none is out. Optional.
    std::function<void()> send_out = nullptr;
    //  What is locked on to has little HP left. Optional.
    std::function<bool()> is_weak = nullptr;
    //  Where the player is, by the map. Optional.
    std::function<std::optional<HyperspaceSpot>()> place = nullptr;
    //  Through the portal to the city; true when that shows. Optional.
    std::function<bool()> leave = nullptr;
    std::function<void(const std::string& line)> log = nullptr;
};

struct HyperspaceOptions{
    //  Trainers instead of wild Pokemon: their Pokemon cannot be caught.
    bool battle_zone = false;
    size_t most_balls = 60;
    //  Once all tasks are done a golden ball with berries shows up somewhere. So
    //  long it is looked for before the player leaves.
    Milliseconds bonus_ball = std::chrono::seconds(45);
    //  The biggest donuts of the story last 45 minutes in a zone of one star.
    Milliseconds time_limit = std::chrono::minutes(60);
};

enum class HyperspaceOutcome{
    CLOCK_RAN_OUT,
    //  The bar is full: the mission has its points.
    SURVEY_FULL,
    //  Back in the city with calories left.
    KNOCKED_OUT,
    //  By the portal, with the bar not full.
    LEFT,
    //  The time is up, or nothing known shows any more.
    LOST_TRACK,
};
const char* to_string(HyperspaceOutcome outcome);

struct HyperspaceVisit{
    HyperspaceOutcome outcome = HyperspaceOutcome::LOST_TRACK;
    //  The player is out of Hyperspace.
    bool in_city = false;
    //  Of this visit. Only whole tasks give any.
    int points = 0;
    size_t tasks_done = 0;
    size_t balls_thrown = 0;
    //  As far as the panel counted them.
    size_t caught = 0;
    size_t fights = 0;
    size_t walks = 0;
    std::optional<int> calories_left;
    //  The numbers of the bar at the last look that had them. It has none once
    //  it is full.
    std::optional<int> have;
    std::optional<int> need;
};

//  Begins beside the portal, right after the arrival. The clock may run out:
//  that loses nothing, as each task pays at once and what was caught stays. To
//  leave earlier throws the rest of the donut away, so it only does that when
//  the bar is full or no task is left.
HyperspaceVisit survey_hyperspace(const HyperspaceHooks& hooks, const HyperspaceOptions& options = {});


//
//  The arena of a Rogue Mega Pokemon
//

struct ArenaHooks{
    std::function<WallClock()> now;
    std::function<void(Milliseconds duration)> wait;
    std::function<HyperspaceLook()> look;

    //  Nearer to the Pokemon; true once it can be locked on to.
    std::function<bool()> step_closer;
    std::function<bool()> attack;
    //  Some steps around it while the moves cool down: out of the way of its
    //  attacks, and over the orbs that lie around it.
    std::function<void(size_t turn)> circle;
    std::function<void()> throw_ball;
    //  Through a text, a film, or a screen that is not known.
    std::function<void()> press_on;
    //  To the question whether to leave.
    std::function<void()> say_no;
    //  The next Pokemon of the team. Optional.
    std::function<void()> send_next = nullptr;
    //  Moves on all sides, each `turn` from another place. Optional.
    std::function<void(size_t turn)> strike_around = nullptr;
    std::function<void(const std::string& line)> log = nullptr;
};

struct ArenaOptions{
    //  Tries without a lock-on before a ball.
    size_t misses_before_ball = 2;
    //  In a row without a catch or an attack that lands. One that is down can
    //  take 15 and more.
    size_t balls_in_vain = 25;
    Milliseconds time_limit = std::chrono::minutes(20);
};

enum class ArenaOutcome{
    //  A ball ended it, or it did not get up again after many. Whether it was a
    //  catch is for the box to say.
    CAUGHT,
    CLOCK_RAN_OUT,
    //  All of the team or the player went down.
    LOST,
    //  Nothing to fight was found.
    NEVER_BEGAN,
    //  Ends of fight_and_catch() that leave the player in the arena.
    STUCK,
    TIME_UP,
};
const char* to_string(ArenaOutcome outcome);

struct ArenaVisit{
    ArenaOutcome outcome = ArenaOutcome::STUCK;
    //  The menu with "try again" is open. This does not choose.
    bool try_again_shows = false;
    bool in_city = false;
    //  After a ball the game showed something that hid the arena, and then there
    //  was nothing to fight any more.
    bool saw_catch = false;
    //  Something came of the moves at the golden ball that hangs in the arena
    //  after the catch. The mission only ends with that ball.
    bool bonus_ball = false;
    size_t attacks = 0;
    size_t balls_thrown = 0;
    std::optional<int> calories_left;
};

//  Begins right after the arrival in the arena.
ArenaVisit fight_in_arena(const ArenaHooks& hooks, const ArenaOptions& options = {});



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
