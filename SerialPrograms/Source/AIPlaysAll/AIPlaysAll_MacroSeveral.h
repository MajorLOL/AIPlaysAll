/*  AIPlaysAll Macro on Several Switches
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The program "Macro on Several Switches" in the list Nintendo Switch: the
 *  same steps on 2 to 4 consoles at the same time. It plays what the program
 *  Macro (AIPlaysAll_Macro.h) recorded, a list of steps typed in by hand, or
 *  the table of macros and pictures, with the same code and the same tables.
 *
 *  Each round starts on every console at the same moment (within a few
 *  milliseconds), and the next one waits until all of them are done, so the
 *  steps do not run away from each other. Each board holds its steps for their
 *  time by itself.
 *
 *  Every console is judged by its own picture: one that sees the picture of
 *  "Stop", or that does not get to see what it waits for, stops while the
 *  others go on. A board that fails ends the program on all of them.
 *
 *  A program of its own, not a number of consoles in Macro: that one belongs to
 *  one console (what you press is recorded there, the box is drawn on its
 *  video), and it is also in the lists of the PlayStations, the Xboxes and the
 *  iPhone.
 *
 *  Experimental: tried with made-up boards only.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_MacroSeveral_H
#define PokemonAutomation_AIPlaysAll_MacroSeveral_H

#include <stddef.h>
#include <functional>
#include <memory>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "Controllers/ControllerStateTable.h"
#include "NintendoSwitch/NintendoSwitch_MultiSwitchProgram.h"
#include "AIPlaysAll_MacroSteps.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  Rounds on several consoles. A round starts on all of them at the same moment
//  and the next one waits until all are done.
//    - "play" does one round of one console, each on a thread of its own. False:
//      that console takes no part in the rounds after it.
//    - "another" is called after each round, with how many were played and how
//      many consoles still take part. False: no more.
//  An error of one console cancels what the others play, and is thrown when all
//  of them have stopped.
void play_rounds_together(
    CancellableScope& scope, size_t consoles,
    const std::function<bool(CancellableScope& scope, size_t console)>& play,
    const std::function<bool(size_t rounds, size_t still_playing)>& another
);


class MacroSeveral_Descriptor : public NintendoSwitch::MultiSwitchProgramDescriptor{
public:
    MacroSeveral_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class MacroSeveral : public NintendoSwitch::MultiSwitchProgramInstance, private ConfigOption::Listener{
public:
    using Descriptor = MacroSeveral_Descriptor;

    ~MacroSeveral();
    MacroSeveral();

    virtual void program(
        NintendoSwitch::MultiSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  Only the steps with pictures need the video: without them it does not wait
    //  for a capture card on each of the consoles.
    virtual void start_program_feedback_check(
        const GameConsole::MultiConsoleProgramDescriptor& descriptor,
        size_t console_index, VideoStream& stream
    ) override;
    //  Whatever is on the screen: the consoles may have black borders.
    virtual void start_program_border_check(VideoStream&, size_t, FeedbackType) override{}

    enum class Mode{
        PLAY,
        PLAY_LIST,
        PLAY_STEPS,
    };

private:
    //  Only the options that the choice uses show.
    virtual void on_config_value_changed(void* object) override;

    //  One round of one console. False: it is done.
    using Round = std::function<bool(NintendoSwitch::ConsoleHandle& console, AbstractControllerContext& context)>;
    void play_rounds(
        NintendoSwitch::MultiSwitchProgramEnvironment& env, CancellableScope& scope, const Round& round
    );

    void play(NintendoSwitch::MultiSwitchProgramEnvironment& env, CancellableScope& scope);
    void play_list(NintendoSwitch::MultiSwitchProgramEnvironment& env, CancellableScope& scope);
    void play_with_pictures(NintendoSwitch::MultiSwitchProgramEnvironment& env, CancellableScope& scope);

private:
    StaticTextOption HOW_TO;
    EnumDropdownOption<Mode> MODE;
    StringOption NAME;
    SimpleIntegerOption<uint32_t> LOOPS;
    SimpleIntegerOption<uint32_t> PAUSE_MS;
    SimpleIntegerOption<uint32_t> SPEED;
    SimpleIntegerOption<uint32_t> DIFFERENCE;
    MacroStepTable STEPS;
    ControllerCommandTables LIST;
    EventNotificationsOption NOTIFICATIONS;
};


void add_tests_MacroSeveral(UnitTestDatabase& database);


}
}
#endif
