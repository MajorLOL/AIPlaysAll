/*  AIPlaysAll Breath of the Wild: Snowball bowling
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <atomic>
#include <string>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "AIPlaysAll_Macro.h"
#include "AIPlaysAll_ZeldaBotW.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;



void add_botw_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- Breath of the Wild ----");
    list.emplace_back(std::make_unique<BotwSnowballBowling_Descriptor>());
}


BotwSnowballBowling_Descriptor::BotwSnowballBowling_Descriptor()
    : SingleSwitchProgramDescriptor(
        "ZeldaBotW:SnowballBowling",
        "Zelda: BotW", "Snowball bowling",
        "",
        "Play Pondo's Snowball bowling again and again with a throw you recorded once with Macro.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::NONE,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct BotwSnowballBowling_Descriptor::Stats : public StatsTracker{
    Stats()
        : rounds(m_stats["Rounds"])
    {
        m_display_order.emplace_back("Rounds");
    }

    std::atomic<uint64_t>& rounds;
};
std::unique_ptr<StatsTracker> BotwSnowballBowling_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> BotwSnowballBowling_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<BotwSnowballBowling>();
}


BotwSnowballBowling::BotwSnowballBowling()
    : HOW_TO(
        "<b>Before you start:</b> go to Pondo's Lodge in Hebra with enough rupees (20 a game). Record the throw "
        "once with the program Macro: talk to Pondo, say yes and pay by hand, start recording, and throw the "
        "way that gives you a strike; stop recording once the ball is gone. If Link does not stand in front of "
        "Pondo again after a game, record the walk back as a second macro. Then stand in front of Pondo and "
        "start this program: every round it talks to him and pays (A), plays the throw, waits for the pins, "
        "and presses B through what he says and the prize.<br><br>"
        "Experimental: not tried on a Switch yet. The program does not look at the screen: if a round goes "
        "wrong, the next ones go wrong too, so try a few rounds first."
    )
    , THROW_MACRO(
        false,
        "<b>Throw macro:</b><br>The name of the macro with the throw, as saved in Macro.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "bowling throw"
    )
    , BACK_MACRO(
        false,
        "<b>Walk back macro:</b><br>Optional: the name of a macro that walks back to Pondo after a game.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        ""
    )
    , ROUNDS(
        "<b>Rounds:</b><br>How many games to play.",
        LockMode::LOCK_WHILE_RUNNING,
        10, 1, 999
    )
    , TALK_PRESSES(
        "<b>A at Pondo:</b><br>How many presses of A it takes to talk, say yes and pay.",
        LockMode::LOCK_WHILE_RUNNING,
        6, 1, 30
    )
    , TALK_MS(
        "<b>Wait after each A (ms):</b>",
        LockMode::LOCK_WHILE_RUNNING,
        1200, 200, 10000
    )
    , ROLL_MS(
        "<b>Wait for the pins (ms):</b><br>After the throw.",
        LockMode::LOCK_WHILE_RUNNING,
        12000, 1000, 60000
    )
    , PRIZE_MS(
        "<b>B through the prize (ms):</b><br>How long B is pressed after the pins.",
        LockMode::LOCK_WHILE_RUNNING,
        8000, 1000, 60000
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(THROW_MACRO);
    PA_ADD_OPTION(BACK_MACRO);
    PA_ADD_OPTION(ROUNDS);
    PA_ADD_OPTION(TALK_PRESSES);
    PA_ADD_OPTION(TALK_MS);
    PA_ADD_OPTION(ROLL_MS);
    PA_ADD_OPTION(PRIZE_MS);
}

void BotwSnowballBowling::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    BotwSnowballBowling_Descriptor::Stats& stats = env.current_stats<BotwSnowballBowling_Descriptor::Stats>();

    const std::string throw_macro = THROW_MACRO;
    const std::string back_macro = BACK_MACRO;
    if (throw_macro.empty()){
        throw UserSetupError(env.logger(), "Record the throw with Macro first, and fill in its name.");
    }
    if (env.console.controller().controller_class() != ControllerClass::NintendoSwitch_ProController){
        throw UserSetupError(env.logger(), "Snowball bowling plays a Pro Controller: pick that controller.");
    }

    const uint16_t rounds = ROUNDS;
    for (uint16_t round = 0; round < rounds; round++){
        env.log("Round " + std::to_string(round + 1) + " of " + std::to_string(rounds) + ".", COLOR_BLUE);
        {
            ProControllerContext context(scope, env.console.controller<ProController>());
            for (uint8_t press = 0; press < (uint8_t)TALK_PRESSES; press++){
                pbf_press_button(context, BUTTON_A, Milliseconds(80), Milliseconds((uint16_t)TALK_MS));
            }
            context.wait_for_all_requests();
        }
        play_macro_once(env, scope, throw_macro, 100);
        {
            ProControllerContext context(scope, env.console.controller<ProController>());
            pbf_wait(context, Milliseconds((uint16_t)ROLL_MS));
            pbf_mash_button(context, BUTTON_B, Milliseconds((uint16_t)PRIZE_MS));
            context.wait_for_all_requests();
        }
        if (!back_macro.empty()){
            play_macro_once(env, scope, back_macro, 100);
        }
        stats.rounds++;
        env.update_stats();
    }
    env.log("The rounds are over.", COLOR_BLUE);
}



}
}
