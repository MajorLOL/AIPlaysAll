/*  AIPlaysAll AI Plays: the player takes the controller
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  While Claude plays, the user can take over with the keyboard (the keys
 *  that work the controller): the first key stops what Claude has running on
 *  the console at once (what it held is let go), and Claude's next actions
 *  are not done until the user gives the controller back, with the button of
 *  the program or by itself after some seconds without a key. Claude is told
 *  each time. The idea is that of Pokemon Automation's AI Agent Server (draft
 *  PR #1519): there the agent's calls are refused; here the program also
 *  waits, so that a session through the API spends nothing meanwhile.
 *
 *  This is the part without Qt and without a console, so that it can be
 *  tested on its own: who has the controller, how often the user took it,
 *  and the way to stop the action that runs. The program calls user_input()
 *  from the thread of the window, the session the rest from its own.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ClaudePlays_Takeover_H
#define PokemonAutomation_AIPlaysAll_ClaudePlays_Takeover_H

#include <stdint.h>
#include <chrono>
#include <functional>
#include <mutex>
#include <string>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


class Takeover{
public:
    using Clock = std::chrono::steady_clock;

    //  "auto_return_seconds": the controller goes back to Claude after this
    //  long without a key held or pressed. 0: only with give_back().
    explicit Takeover(uint32_t auto_return_seconds = 0);

    //  The user's keyboard worked the controller: "neutral" when nothing is
    //  held any more. True when this took the controller from Claude: what
    //  runs for Claude has been stopped then.
    bool user_input(bool neutral, Clock::time_point now = Clock::now());

    //  The user gives the controller back (the button of the program). True
    //  when the user had it.
    bool give_back();
    //  Gives it back when the user has held and pressed nothing for the
    //  seconds of auto return. True when that happened now.
    bool check_auto_return(Clock::time_point now = Clock::now());

    bool user_has_control() const;
    //  How often the user took the controller in this session.
    uint64_t takeovers() const;
    //  How long the user has had it this time (0 when Claude has it).
    double seconds_with_user(Clock::time_point now = Clock::now()) const;

    //  The action that runs for Claude: "stop" stops it, from the thread of
    //  the window (it must not wait for anything). False if the user has the
    //  controller already: then the action is not to run at all.
    bool start_action(std::function<void()> stop);
    void end_action();

    //  For Claude, when an action could not be done.
    std::string refused_text(Clock::time_point now = Clock::now()) const;

private:
    mutable std::mutex m_lock;
    const uint32_t m_auto_return_seconds;
    bool m_user = false;
    bool m_held = false;
    uint64_t m_takeovers = 0;
    Clock::time_point m_taken;
    Clock::time_point m_last_input;
    std::function<void()> m_stop;
};


//  The test of the above, for the program's own tests: empty when it holds,
//  otherwise what failed.
std::string takeover_self_test();



}
}
}
#endif
