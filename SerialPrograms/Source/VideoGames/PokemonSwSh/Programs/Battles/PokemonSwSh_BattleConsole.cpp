/*  PokemonSwSh Battles: the battles on a Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <string>
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "AIPlaysAll/AIPlaysAll_WaitTimes.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "PokemonSwSh_BattleConsole.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;


BattleConsole::BattleConsole(ConsoleHandle& console, ProControllerContext& context)
    : m_console(console)
    , m_context(context)
    , m_home(console, COLOR_RED)
{}

VideoSnapshot BattleConsole::read_frame(){
    m_context.wait_for_all_requests();
    const WallClock asked = current_time();
    VideoSnapshot frame = m_console.video().snapshot();
    while ((!frame || frame.timestamp < asked) && current_time() < asked + 500ms){
        m_context.wait_for(10ms);
        frame = m_console.video().snapshot();
    }
    return frame;
}

BattleView BattleConsole::look(){
    m_frame = read_frame();
    //  One frame of the game can look like it.
    for (size_t c = 0; m_frame && m_home.detect(m_frame); c++){
        if (c >= 3){
            throw OperationFailedException(
                ErrorReportMode::NO_ERROR_REPORT,
                "HOME of the console shows instead of the game."
            );
        }
        m_context.wait_for(250ms);
        m_frame = read_frame();
    }
    return m_frame ? read_battle_view(m_console.overlay(), m_frame) : BattleView{};
}

BattleMoves BattleConsole::read_moves(){
    //  The list slides in.
    m_context.wait_for(200ms);
    m_frame = read_frame();
    return m_frame ? read_battle_moves(m_console.logger(), m_frame) : BattleMoves{};
}

std::optional<uint32_t> BattleConsole::read_money(){
    return m_frame ? parse_battle_money(read_battle_text(m_frame)) : std::nullopt;
}

void BattleConsole::press(Button button, Milliseconds release){
    pbf_press_button(m_context, button, 80ms, release);
}
void BattleConsole::dpad(DpadPosition direction, Milliseconds release){
    pbf_press_dpad(m_context, direction, 80ms, release);
}
void BattleConsole::step_to_desk(){
    //  Up, a little to the right: the way that a public macro for the tournament
    //  holds the stick (AutoLeague.py of Poke-Controller, MIT).
    pbf_move_left_joystick(m_context, JoystickPosition{0.34, 0.94}, 600ms, 400ms);
}
void BattleConsole::wait(Milliseconds duration){
    m_context.wait_for_all_requests();
    m_context.wait_for(duration);
}
WallClock BattleConsole::now(){
    m_context.wait_for_all_requests();
    return current_time();
}
Milliseconds BattleConsole::fitted(Milliseconds timeout){
    return AIPlaysAll::wait_timeout(timeout);
}
void BattleConsole::log(std::string_view line){
    m_console.log(std::string(line), COLOR_BLUE);
    m_console.overlay().add_log(std::string(line));
}


void run_battles(
    ConsoleHandle& console, ProControllerContext& context,
    const BattlePlan& plan, BattleListener& listener
){
    BattleConsole driver(console, context);
    const std::optional<std::string> failure = BattleRunner(driver, listener, plan).run();
    if (failure){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            *failure, console
        );
    }
}



}
}
}
