/*  AIPlaysAll AI Plays: the player takes the controller
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include "ClaudePlays_Takeover.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


Takeover::Takeover(uint32_t auto_return_seconds)
    : m_auto_return_seconds(auto_return_seconds)
{}

bool Takeover::user_input(bool neutral, Clock::time_point now){
    std::lock_guard<std::mutex> lg(m_lock);
    m_last_input = now;
    m_held = !neutral;
    if (neutral || m_user){
        return false;
    }
    m_user = true;
    m_takeovers++;
    m_taken = now;
    //  Stops what runs: it lets go of what it held, so that the user's keys
    //  get through.
    if (m_stop){
        try{
            m_stop();
        }catch (...){}
    }
    return true;
}

bool Takeover::give_back(){
    std::lock_guard<std::mutex> lg(m_lock);
    const bool had = m_user;
    m_user = false;
    m_held = false;
    return had;
}

bool Takeover::check_auto_return(Clock::time_point now){
    std::lock_guard<std::mutex> lg(m_lock);
    if (!m_user || m_held || m_auto_return_seconds == 0){
        return false;
    }
    if (now - m_last_input < std::chrono::seconds(m_auto_return_seconds)){
        return false;
    }
    m_user = false;
    return true;
}

bool Takeover::user_has_control() const{
    std::lock_guard<std::mutex> lg(m_lock);
    return m_user;
}

uint64_t Takeover::takeovers() const{
    std::lock_guard<std::mutex> lg(m_lock);
    return m_takeovers;
}

double Takeover::seconds_with_user(Clock::time_point now) const{
    std::lock_guard<std::mutex> lg(m_lock);
    if (!m_user){
        return 0;
    }
    return std::chrono::duration<double>(now - m_taken).count();
}

bool Takeover::start_action(std::function<void()> stop){
    std::lock_guard<std::mutex> lg(m_lock);
    if (m_user){
        return false;
    }
    m_stop = std::move(stop);
    return true;
}

void Takeover::end_action(){
    std::lock_guard<std::mutex> lg(m_lock);
    m_stop = nullptr;
}

std::string Takeover::refused_text(Clock::time_point now) const{
    const double seconds = seconds_with_user(now);
    return
        "Not done: the player has taken the controller and plays by hand (for " +
        std::to_string((int64_t)(seconds + 0.5)) + " s now). Nothing of yours is pressed until the player "
        "gives it back.";
}


std::string takeover_self_test(){
    using Clock = Takeover::Clock;
    const Clock::time_point t0 = Clock::now();
    {
        Takeover takeover;
        int stopped = 0;
        if (!takeover.start_action([&]{ stopped++; })){
            return "Takeover: an action could not start while Claude has the controller.";
        }
        if (takeover.user_input(true, t0)){
            return "Takeover: a key let go (nothing held) took the controller.";
        }
        if (!takeover.user_input(false, t0) || !takeover.user_has_control() || stopped != 1){
            return "Takeover: a key did not take the controller, or did not stop the action that ran.";
        }
        if (takeover.user_input(false, t0) || stopped != 1 || takeover.takeovers() != 1){
            return "Takeover: a second key took the controller again.";
        }
        takeover.end_action();
        if (takeover.start_action([]{})){
            return "Takeover: an action started while the player has the controller.";
        }
        if (takeover.check_auto_return(t0 + std::chrono::hours(1))){
            return "Takeover: the controller went back by itself without auto return.";
        }
        if (!takeover.give_back() || takeover.user_has_control()){
            return "Takeover: give_back() did not give the controller back.";
        }
        if (!takeover.start_action([]{})){
            return "Takeover: no action could start after give_back().";
        }
        takeover.end_action();
        if (takeover.user_input(false, t0) == false || takeover.takeovers() != 2){
            return "Takeover: the controller could not be taken a second time.";
        }
    }
    {
        Takeover takeover(5);
        takeover.user_input(false, t0);
        if (takeover.check_auto_return(t0 + std::chrono::seconds(10))){
            return "Takeover: auto return while a key is still held.";
        }
        takeover.user_input(true, t0 + std::chrono::seconds(10));
        if (takeover.check_auto_return(t0 + std::chrono::seconds(12))){
            return "Takeover: auto return before its seconds without a key.";
        }
        if (!takeover.check_auto_return(t0 + std::chrono::seconds(16)) || takeover.user_has_control()){
            return "Takeover: no auto return after its seconds without a key.";
        }
    }
    return std::string();
}



}
}
}
