/*  AIPlaysAll: a warning when a run is stuck
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <mutex>
#include "AIPlaysAll_StuckWatch.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

std::mutex& signs_lock(){
    static std::mutex lock;
    return lock;
}
RunSigns& signs_now(){
    static RunSigns signs;
    return signs;
}

}

void note_run_progress(){
    std::lock_guard<std::mutex> lg(signs_lock());
    signs_now().progress++;
}

void note_run_recovery(const std::string& what){
    std::lock_guard<std::mutex> lg(signs_lock());
    signs_now().recoveries++;
    signs_now().last_recovery = what;
}

RunSigns run_signs(){
    std::lock_guard<std::mutex> lg(signs_lock());
    return signs_now();
}


std::vector<StuckAlert> StuckRules::step(
    int64_t now, const StuckInput& input,
    int64_t quiet_limit_ms, size_t recovery_limit, int64_t window_ms
){
    std::vector<StuckAlert> alerts;
    if (!input.running){
        m_running = false;
        return alerts;
    }
    if (!m_running || input.program != m_program){
        //  A new run: what came before does not count.
        m_running = true;
        m_program = input.program;
        m_progress = input.progress;
        m_progress_count = input.signs.progress;
        m_progress_base = input.signs.progress;
        m_recoveries = input.signs.recoveries;
        m_last_progress = now;
        m_quiet_told = false;
        m_recovery_times.clear();
        return alerts;
    }

    //  Progress.
    if (input.progress != m_progress || input.signs.progress != m_progress_count){
        if (m_quiet_told){
            StuckAlert alert;
            alert.kind = StuckKind::MOVING_AGAIN;
            alert.quiet_ms = now - m_last_progress;
            alerts.push_back(alert);
        }
        m_progress = input.progress;
        m_progress_count = input.signs.progress;
        m_last_progress = now;
        m_quiet_told = false;
    }
    const bool tells = !m_progress.empty() || m_progress_count != m_progress_base;
    if (tells && quiet_limit_ms > 0 && !m_quiet_told && now - m_last_progress >= quiet_limit_ms){
        StuckAlert alert;
        alert.kind = StuckKind::NO_PROGRESS;
        alert.quiet_ms = now - m_last_progress;
        alerts.push_back(alert);
        m_quiet_told = true;
    }

    //  Recoveries.
    for (uint64_t i = m_recoveries; i < input.signs.recoveries; i++){
        m_recovery_times.push_back(now);
    }
    m_recoveries = input.signs.recoveries;
    m_recovery_times.erase(
        std::remove_if(
            m_recovery_times.begin(), m_recovery_times.end(),
            [&](int64_t when){ return when <= now - window_ms; }
        ),
        m_recovery_times.end()
    );
    if (recovery_limit > 0 && m_recovery_times.size() >= recovery_limit){
        StuckAlert alert;
        alert.kind = StuckKind::KEEPS_GOING_BACK;
        alert.recoveries = m_recovery_times.size();
        alert.last_recovery = input.signs.last_recovery;
        alerts.push_back(alert);
        //  The next one after as many more.
        m_recovery_times.clear();
    }
    return alerts;
}


}
}
