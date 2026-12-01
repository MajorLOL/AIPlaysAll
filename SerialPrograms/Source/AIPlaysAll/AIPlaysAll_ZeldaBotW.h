/*  AIPlaysAll Breath of the Wild: Snowball bowling
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The programs of The Legend of Zelda: Breath of the Wild, in its own tile
 *  (ClaudePlays::GameOnlyList), next to Claude Plays and Macro.
 *
 *  Snowball bowling: Pondo's game at his lodge in Hebra (20 rupees a game; a
 *  strike pays a gold rupee of 300 after the first prize). A good throw
 *  depends on where Link stands and how he aims, which the player knows
 *  better than a program: so the throw is a macro the player records once
 *  with the program Macro, and this program does the rest, round after
 *  round:
 *
 *    1. A a few times at Pondo: talk, "yes", pay.
 *    2. The throw macro, played once (play_macro_once(), AIPlaysAll_Macro.h).
 *    3. A wait for the ball and the pins, then B a while through what Pondo
 *       says and the prize (B, not A: A in front of him would start a game).
 *    4. Optional: a second macro that walks back to Pondo.
 *
 *  The program does not look at the screen. Experimental: not tried on a
 *  Switch yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ZeldaBotW_H
#define PokemonAutomation_AIPlaysAll_ZeldaBotW_H

#include <vector>
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Adds the section of Breath of the Wild's own programs to its list.
void add_botw_programs(std::vector<PanelEntry>& list);


class BotwSnowballBowling_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    BotwSnowballBowling_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class BotwSnowballBowling : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    BotwSnowballBowling();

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
    StringOption THROW_MACRO;
    StringOption BACK_MACRO;
    SimpleIntegerOption<uint16_t> ROUNDS;
    SimpleIntegerOption<uint8_t> TALK_PRESSES;
    SimpleIntegerOption<uint16_t> TALK_MS;
    SimpleIntegerOption<uint16_t> ROLL_MS;
    SimpleIntegerOption<uint16_t> PRIZE_MS;
};



}
}
#endif
