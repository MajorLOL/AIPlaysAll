/*  AIPlaysAll: start a story program again after it stopped by an error
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <mutex>
#include "AIPlaysAll_StoryProgress.h"
#include "AIPlaysAll_AutoRestart.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


RestartDecision RestartRules::decide(const RestartInput& input){
    RestartDecision out;
    if (input.end == RunEnd::FINISHED || input.end == RunEnd::STOPPED){
        //  A person (or the program) ended it: a later failure may restart again.
        m_restarted = false;
        return out;
    }
    //  A run that saved got further than the restart's save.
    const bool no_further = m_restarted && input.saved_at.empty();
    m_restarted = false;
    if (!input.allowed){
        out.why = input.not_allowed;
        return out;
    }
    const bool board_lost = input.end == RunEnd::BOARD_LOST;
    if (input.end != RunEnd::GAME_FAILURE && !board_lost){
        out.why = "It stopped for a reason a restart does not fix (the setup, the connection or the program itself).";
        return out;
    }
    const int64_t HOUR = 60 * 60 * 1000;
    m_restarts.erase(
        std::remove_if(m_restarts.begin(), m_restarts.end(), [&](int64_t t){ return t <= input.now - HOUR; }),
        m_restarts.end()
    );
    if (no_further && !board_lost){
        out.why = "The restart from this save stopped again before it saved: a restart does not get past it.";
        return out;
    }
    if ((int)m_restarts.size() >= RESTARTS_PER_HOUR){
        out.why = "It was started again " + std::to_string(m_restarts.size()) + " times in the last hour already (at most " +
            std::to_string(RESTARTS_PER_HOUR) + ").";
        return out;
    }
    m_restarts.push_back(input.now);
    //  (A lost board is no failure from this save: the next one is the first,
    //  unless there was one before it.)
    m_restarted = !board_lost || no_further;
    out.restart = true;
    if (board_lost){
        out.board = input.board;
    }
    out.at = input.now + RESTART_WAIT_MS;
    out.why = "restart " + std::to_string(m_restarts.size()) + " of " + std::to_string(RESTARTS_PER_HOUR) + " in an hour";
    return out;
}


void RestartRules::forget_last(){
    if (!m_restarts.empty()){
        m_restarts.pop_back();
    }
    m_restarted = false;
}


namespace{

struct State{
    std::mutex lock;
    RestartRules rules;
    bool allowed = false;
    bool told = false;              //  allow_restart() was called in this run
    std::string not_allowed;
    bool board_lost = false;        //  note_board_lost() was called in this run
    std::string board;
    bool by_itself = false;         //  note_start()
    RestartDecision last;
    std::string last_program;
    bool pending = false;           //  decided, the page has not taken it yet
    bool open = false;              //  decided, not done nor cancelled yet
};
State& state(){
    static State s;
    return s;
}

int64_t now_ms(){
    return (int64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

}

void allow_restart(bool allowed, const std::string& why_not){
    State& s = state();
    std::lock_guard<std::mutex> lg(s.lock);
    s.allowed = allowed;
    s.told = true;
    s.not_allowed = allowed ? std::string() : why_not;
}

void note_board_lost(const std::string& board){
    State& s = state();
    std::lock_guard<std::mutex> lg(s.lock);
    s.board_lost = true;
    s.board = board;
}

RestartDecision note_program_end(const std::string& program, RunEnd end){
    RestartInput input;
    input.now = now_ms();
    //  The story of this run: its last save.
    const StoryProgress story = last_story_progress();
    if (!story.game.empty() && story.started_when > 0 && story.saved_when >= story.started_when){
        input.saved_at = story.saved_at;
    }
    State& s = state();
    std::lock_guard<std::mutex> lg(s.lock);
    input.end = end == RunEnd::OTHER_ERROR && s.board_lost ? RunEnd::BOARD_LOST : end;
    input.board = s.board;
    s.board_lost = false;
    s.board.clear();
    input.allowed = s.told && s.allowed;
    input.not_allowed = s.told ? s.not_allowed : std::string();
    s.told = false;
    s.allowed = false;
    s.not_allowed.clear();
    s.by_itself = false;
    s.last = s.rules.decide(input);
    s.last_program = program;
    if (s.open){
        //  A restart that was still waiting (it cannot be: the page
        //  starts or cancels it first) does not count.
        s.open = false;
    }
    s.pending = s.last.restart;
    s.open = s.last.restart;
    return s.last;
}

RestartDecision last_restart_decision(){
    State& s = state();
    std::lock_guard<std::mutex> lg(s.lock);
    return s.last;
}

bool take_restart(RestartDecision& decision, std::string& program){
    State& s = state();
    std::lock_guard<std::mutex> lg(s.lock);
    if (!s.pending){
        return false;
    }
    s.pending = false;
    decision = s.last;
    program = s.last_program;
    return true;
}

void cancel_restart(){
    State& s = state();
    std::lock_guard<std::mutex> lg(s.lock);
    if (s.open){
        s.rules.forget_last();
    }
    s.pending = false;
    s.open = false;
}

void restart_started(){
    State& s = state();
    std::lock_guard<std::mutex> lg(s.lock);
    s.pending = false;
    s.open = false;
}

void note_start(bool by_itself){
    State& s = state();
    std::lock_guard<std::mutex> lg(s.lock);
    s.by_itself = by_itself;
}

bool started_by_itself(){
    State& s = state();
    std::lock_guard<std::mutex> lg(s.lock);
    return s.by_itself;
}


}
}
