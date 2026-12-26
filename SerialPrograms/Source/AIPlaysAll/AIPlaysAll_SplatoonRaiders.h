/*  AIPlaysAll Splatoon Raiders: Den farmer
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The programs of Splatoon Raiders (Switch 2), in its own tile
 *  (ClaudePlays::GameOnlyList), next to AI Plays and Macro.
 *
 *  Den farmer: raids the same den again and again, for experience, gadget
 *  parts, materials and weapons. A round:
 *
 *    1. "Go on a raid here?" on the treasure map: A, and A past the scene.
 *    2. In the den, a route: a fixed walk that shoots and throws gadgets.
 *       The middle of it, a sweep, goes on until the Power Eggs are full.
 *    3. The bot digs up the treasure chest. The program looks for its light,
 *       walks sideways until it is straight ahead, and swims to it.
 *    4. Back on the ship: through the results and the loot, and over the
 *       menu and the treasure map back to the card of the den.
 *
 *  Everything but the route itself goes by what is on the screen
 *  (AIPlaysAll_SplatoonRaidersScreen.h), not by fixed waits: loading times
 *  differ, and a chest that was missed or a raid that failed must not put
 *  the next rounds out of step.
 *
 *  The routes and their gear are what players of the game worked out and
 *  shared (see OTHERS.md: read, no code of theirs is here).
 *
 *  Experimental: not tried on a Switch. The screens were read from public
 *  recordings of whole rounds.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SplatoonRaiders_H
#define PokemonAutomation_AIPlaysAll_SplatoonRaiders_H

#include <cstddef>
#include <cstdint>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


enum class RaidersDen{
    TEMPRAH,
    PLEYN,
    AWLMUN,
    AWLMUN_CRATES,
    OWN_ROUTE,
};

//  One move: buttons and sticks held for a while, then nothing for a while.
struct RaidersStep{
    NintendoSwitch::Button buttons;
    double x;               //  The left stick: -1 left, +1 right.
    double y;               //  The left stick: -1 back, +1 ahead.
    uint16_t hold_ms;
    uint16_t rest_ms;
    double look_x = 0;      //  The right stick.
};

struct RaidersRoute{
    //  From the moment the player is in the den to the first step.
    uint16_t start_ms = 0;
    std::vector<RaidersStep> opening;
    //  Then these, one after the other, until the Power Eggs are full. After
    //  the last one it goes on with "repeat_from". Each ends where the next
    //  one starts.
    std::vector<std::vector<RaidersStep>> sweeps;
    size_t repeat_from = 0;
    //  Where the sweeps end, the light of the chest can be seen.
    bool chest_in_view = true;
    //  To the chest when its light is not seen.
    std::vector<RaidersStep> to_chest;
    //  This route is not after the chest: leave the raid when it is over.
    bool leave = false;
};
//  OWN_ROUTE is empty: the macro of the player is its opening.
RaidersRoute raiders_route(RaidersDen den);

uint64_t raiders_steps_ms(const std::vector<RaidersStep>& steps);
//  Where the steps end, sideways: milliseconds of walking, right is more.
int64_t raiders_steps_sideways(const std::vector<RaidersStep>& steps);

//  Which sweep is the "count"th one (from 0).
size_t raiders_sweep_index(const RaidersRoute& route, size_t count);

//  How long to walk sideways to have the light of the chest straight ahead:
//  less than 0 is to the left, 0 is good as it is. "ms_per_width": how long
//  it takes to move the light over the whole width of the picture.
int chest_sideways_ms(double light_x, int ms_per_width);
//  The left stick while swimming to it, -0.5 to 0.5.
double chest_steering(double light_x);


void add_tests_SplatoonRaiders(UnitTestDatabase& database);

//  Adds the section of Splatoon Raiders' own programs to its list.
void add_splatoon_raiders_programs(std::vector<PanelEntry>& list);



class RaidersDenFarmer_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    RaidersDenFarmer_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class RaidersDenFarmer : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    RaidersDenFarmer(GameConsole::ConsoleSystemSession& session);

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;

private:
    GameConsole::ConsoleSystemSession& m_session;

    StaticTextOption HOW_TO;
    StaticTextOption GEAR;
    EnumDropdownOption<RaidersDen> DEN;
    StringOption OWN_MACRO;
    SimpleIntegerOption<uint32_t> ROUNDS;
    SimpleIntegerOption<uint32_t> MINUTES;
    SimpleIntegerOption<uint16_t> EXTRA_START_MS;
    BooleanCheckBoxOption ONLY_READ;
    NintendoSwitch::GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
#endif
