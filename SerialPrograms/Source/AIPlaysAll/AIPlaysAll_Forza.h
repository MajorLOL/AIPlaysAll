/*  AIPlaysAll Forza Horizon: driving on its own
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Forza Horizon on a PC (or a Steam Deck) has a tile of its own, in the
 *  console "Steam Deck and PC": the wired board is a plain USB gamepad of the
 *  computer, and Steam passes it on as an Xbox pad by the places of its
 *  buttons (ZR is RT, the throttle). One program of its own: Drive on its
 *  own, for a track made to be driven unattended (an EventLab "AFK" map,
 *  where the car goes round with the throttle held and the stick a little to
 *  one side): it holds the throttle and the stick for a number of minutes,
 *  and every so often presses A a few times, for a race that ends and has
 *  to be started again.
 *
 *  Experimental: not tried on a PC. A virtual pad (no board at all) is not
 *  there: ViGEmBus, the driver the PC programs used for it, stopped in 2023.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_Forza_H
#define PokemonAutomation_AIPlaysAll_Forza_H

#include <stdint.h>
#include <vector>
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Adds the section of Forza Horizon's own programs to its list.
void add_forza_programs(std::vector<PanelEntry>& list);


//  The drive, in parts: "minutes" in all, with a restart (the presses of A)
//  after every "restart_every" minutes (0: none). Each part is how long the
//  throttle is held before the next restart (the last one can be shorter).
std::vector<uint32_t> forza_drive_parts(uint32_t minutes, uint32_t restart_every);

void add_tests_Forza(UnitTestDatabase& database);


class ForzaDrive_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    ForzaDrive_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class ForzaDrive : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    ForzaDrive();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  Whatever is on the screen: the program does not look at it.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint16_t> MINUTES;
    SimpleIntegerOption<int16_t> STEER;
    SimpleIntegerOption<uint16_t> RESTART_EVERY;
    SimpleIntegerOption<uint8_t> RESTART_PRESSES;
    SimpleIntegerOption<uint16_t> RESTART_MS;
};



}
}
#endif
