/*  AIPlaysAll AI Plays: taking over with the keyboard, in a program
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "Common/Cpp/Color.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "ControllerInput/ControllerInput.h"
#include "ClaudePlays_KeyboardTakeover.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


TakeoverOptions::TakeoverOptions()
    : GIVE_BACK_SECONDS(
        "<b>Take over with the keyboard:</b><br>While Claude plays, the keys that work the controller (the "
        "keyboard on the video) take it from Claude at once: what Claude has running stops, and Claude waits "
        "until you give the controller back with the button below. Through the API that wait costs nothing. "
        "Give it back by itself after this many seconds without a key; 0: only with the button.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 3600
    )
    , GIVE_BACK(
        "<b>The controller:</b><br>After you took over with the keyboard: let Claude go on.",
        "Give control back to Claude"
    )
{
    GIVE_BACK.add_listener(*this);
}
TakeoverOptions::~TakeoverOptions(){
    GIVE_BACK.remove_listener(*this);
}

void TakeoverOptions::on_press(ButtonCell& button){
    (void)button;
    std::lock_guard<std::mutex> lg(m_lock);
    if (m_takeover != nullptr){
        m_takeover->give_back();
    }
}


KeyboardTakeover::KeyboardTakeover(
    Logger& logger, GameConsole::ConsoleSystemSession& session,
    TakeoverOptions& options, bool open_keyboard
)
    : m_logger(logger)
    , m_session(session)
    , m_options(options)
    , m_takeover((uint32_t)options.GIVE_BACK_SECONDS)
{
    {
        std::lock_guard<std::mutex> lg(m_options.m_lock);
        m_options.m_takeover = &m_takeover;
    }
    m_session.add_listener(*this);
    if (open_keyboard){
        m_was_open = m_session.allow_commands_while_locked();
        if (!m_was_open){
            m_session.set_allow_commands_while_locked(true);
            m_opened = true;
        }
    }
}
KeyboardTakeover::~KeyboardTakeover(){
    if (m_opened){
        m_session.set_allow_commands_while_locked(m_was_open);
    }
    m_session.remove_listener(*this);
    std::lock_guard<std::mutex> lg(m_options.m_lock);
    m_options.m_takeover = nullptr;
}

void KeyboardTakeover::on_controller_input(const ControllerInputState& state){
    if (m_takeover.user_input(state.is_neutral())){
        m_logger.log(
            "AI Plays: you took the controller with the keyboard. Claude waits until you click "
            "\"Give control back to Claude\".",
            COLOR_ORANGE
        );
    }
}



}
}
}
