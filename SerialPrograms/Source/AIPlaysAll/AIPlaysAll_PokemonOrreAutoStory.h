/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: Auto Story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Plays the story of both games, from a new game to the credits, as far as it can
 *  by itself. The story is a list of steps (AIPlaysAll_PokemonOrreStory.h), and
 *  OrreStoryRun goes through them. This is the program around it: the options, and
 *  the hands and eyes on the real game.
 *
 *  Unlike in FireRed the ways are not in the program: where the walls and the doors
 *  of these games are is only on the disc. So the program looks for a way, works it
 *  out from a copy of the player's own disc, asks an AI or asks the player. It
 *  remembers the ways that it found itself and those of the player.
 *
 *  Experimental: not tried on a console, and not with a real disc.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonOrreAutoStory_H
#define PokemonAutomation_AIPlaysAll_PokemonOrreAutoStory_H

#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/PathOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll_PokemonOrreScreen.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  On the map of Orre one place is chosen, and its name is shown. Nobody knows
//  where the places are, so this tries the four directions, and remembers where
//  each of them led.
class OrreMapSearch{
public:
    //  "here": the place that is chosen now. NOTHING: everything was tried.
    OrrePress next(const std::string& here, const std::string& wanted);

private:
    std::string m_last;
    OrrePress m_pressed = OrrePress::NOTHING;
    //  From where, with which press: to where.
    std::set<std::pair<std::string, OrrePress>> m_tried;
    std::vector<std::pair<std::pair<std::string, OrrePress>, std::string>> m_ways;
};


class OrreAutoStory_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    explicit OrreAutoStory_Descriptor(OrreGame game);

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;

private:
    OrreGame m_game;
};

class OrreAutoStory : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    explicit OrreAutoStory(OrreGame game);

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  The two games have black borders, and so do their menus.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    class Hands;

    OrreGame m_game;
    StaticTextOption HOW_TO;
    EnumDropdownOption<OrreConsole> CONSOLE;
    IntegerEnumDropdownOption START_PART;
    SimpleIntegerOption<uint16_t> START_STEP;
    IntegerEnumDropdownOption END_PART;
    BooleanCheckBoxOption EXTRAS;
    StringOption MOVES;
    BooleanCheckBoxOption LEARN;
    StringOption KEEP;
    StringOption BALLS;
    SimpleIntegerOption<uint16_t> MAX_LOSSES;
    PathOption DISC;
    BooleanCheckBoxOption AI_HELPS;
    FloatingPointOption AI_MAX_COST;
    EventNotificationOption NOTIFICATION_HELP;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


void add_tests_PokemonOrreAutoStory(UnitTestDatabase& database);



}
}
#endif
