/*  Advance a Spot
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Plays the advances of one spawn spot in Legends: Arceus up to the one the
 *  player wants: make the Pokemon at the spot leave (defeat it), go back to
 *  the camp, rest until another time of day: that is one advance. Facts from
 *  the Usage Guide of pla-reverse-gui
 *  (https://github.com/Lincoln-LM/pla-reverse-gui/wiki/Usage-Guide) and
 *  https://billo-guides.github.io/retail/la/legendary :
 *  - a time change at a camp, after the Pokemon of the spot left, brings the
 *    next one; the first one after Pokemon 1 and 2 is advance 0,
 *  - at a spot with more Pokemon at a time the path tracker says how many to
 *    make leave before each time change,
 *  - going back to Jubilife Village gives the spot a new seed, saving and
 *    closing the game keeps it.
 *
 *  The steps are behind StepGame, so that tests play them on a made-up game.
 *
 *  Experimental: not tried on a console.
 *
 */

#ifndef PokemonAutomation_PokemonLA_AdvanceSpot_H
#define PokemonAutomation_PokemonLA_AdvanceSpot_H

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "VideoGames/PokemonLA/PokemonLA_Locations.h"
#include "VideoGames/PokemonLA/PokemonLA_WeatherAndTime.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonLA{


//  ---- The steps

//  How many Pokemon to make leave before each time change, one number a step.
//  One at a time: "now" is the advance on the spot, or the spot is empty
//  (Pokemon 2 caught, no rest since). Up to "target" minus "margin".
bool advance_steps_one_at_a_time(
    bool empty, size_t now, size_t target, size_t margin,
    std::vector<uint8_t>& steps, std::string& error
);
//  More at a time: the path of the path tracker, like "2->2->1". Its first
//  step counts Pokemon 1 and 2, which the player caught already. "done" steps
//  of it were played already, the last "margin" are left out.
bool advance_steps_from_path(
    const std::string& path, size_t done, size_t margin,
    std::vector<uint8_t>& steps, std::string& error
);


//  What the picture showed at the spot.
enum class LeaveSeen{
    LEFT,           //  a fight that ended: "left" Pokemon are gone
    NO_FIGHT,       //  no Pokemon to fight, or not only the one of the spot
    END_NOT_SEEN,   //  a fight began, its end was not seen
    LOST,           //  the player's Pokemon lost
};
struct LeaveResult{
    LeaveSeen seen = LeaveSeen::NO_FIGHT;
    size_t left = 0;
};

class StepGame{
public:
    virtual ~StepGame() = default;
    //  From the camp to the spot. False: did not get there.
    virtual bool to_spot() = 0;
    //  At the spot: make up to "count" Pokemon leave.
    virtual LeaveResult make_leave(size_t count) = 0;
    //  At the spot, when nobody has to leave (they leave by the time change).
    virtual void look_at_spot() = 0;
    //  Fast travel to the camp of the spot (never Jubilife Village).
    virtual bool to_camp() = 0;
    //  Rest in the tent. "nth" counts the rests since the start.
    virtual bool change_time(size_t nth) = 0;
    virtual bool save() = 0;
    //  Close the game and load the last save.
    virtual void reload() = 0;
};

struct AdvancePlan{
    std::vector<uint8_t> steps;
    size_t rests_per_step = 1;
    //  Visit the spot also when nobody has to leave.
    bool visit_always = false;
    //  Save every this many steps; 0: never (and then no reload either).
    size_t save_every = 0;
    size_t reloads_in_a_row = 3;
    size_t fights_per_step = 3;
};

enum class AdvanceStop{
    DONE,
    NOTHING_TO_DO,
    NO_SAVE,            //  something went wrong, and there is no save of this run to go back to
    SAVE_FAILED,
    TOO_MANY_RELOADS,
    FIGHT_END_NOT_SEEN,
    LOST,
};
struct AdvanceProgress{
    size_t steps_done = 0;
    size_t rests = 0;
    size_t left = 0;
    size_t saves = 0;
    size_t reloads = 0;
    bool saved = false;
    size_t saved_steps = 0;
    size_t saved_rests = 0;
};
struct AdvanceResult{
    AdvanceStop stop = AdvanceStop::DONE;
    std::string message;
};

//  Plays the steps. "progress" is right also when a hook throws (the Stop
//  button): what is in it was done.
AdvanceResult play_advance_steps(StepGame& game, const AdvancePlan& plan, AdvanceProgress& progress);



//  ---- The program

class AdvanceSpot_Descriptor : public SingleSwitchProgramDescriptor{
public:
    AdvanceSpot_Descriptor();

    class Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class AdvanceSpot : public SingleSwitchProgramInstance{
public:
    using Descriptor = AdvanceSpot_Descriptor;
    AdvanceSpot();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    class OnConsole;

    enum class SpotKind{
        ONE_AT_A_TIME,
        MORE_AT_A_TIME,
        FIXED_ALPHA,
    };
    enum class Leave{
        DEFEAT,
        NOTHING,
    };

    StaticTextOption HOW_TO;
    EnumDropdownOption<Camp> CAMP;
    EnumDropdownOption<SpotKind> KIND;
    EnumDropdownOption<Leave> LEAVE;

    BooleanCheckBoxOption SPOT_EMPTY;
    SimpleIntegerOption<uint16_t> NOW;
    SimpleIntegerOption<uint16_t> TARGET;
    StringOption PATH;
    SimpleIntegerOption<uint16_t> PATH_DONE;
    SimpleIntegerOption<uint16_t> MARGIN;
    SimpleIntegerOption<uint8_t> ALPHA_RESTS;

    EnumDropdownOption<TimeOfDay> FIRST_TIME;
    EnumDropdownOption<TimeOfDay> SECOND_TIME;
    SimpleIntegerOption<uint16_t> SAVE_EVERY;
    SimpleIntegerOption<uint16_t> STOP_DISTANCE;
    SimpleIntegerOption<uint16_t> NAVIGATION_TIMEOUT;

    EventNotificationOption NOTIFICATION_STATUS;
    EventNotificationsOption NOTIFICATIONS;
};



void add_tests_AdvanceSpot(UnitTestDatabase& database);



}
}
}
#endif
