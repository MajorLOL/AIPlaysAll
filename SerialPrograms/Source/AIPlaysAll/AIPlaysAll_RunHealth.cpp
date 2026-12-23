/*  AIPlaysAll Run Health
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <thread>
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QStorageInfo>
#include <QVideoFrame>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/CpuUtilization/CpuUtilization.h"
#include "Common/Cpp/MemoryUtilization/MemoryUtilization.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/Backends/VideoFrameQt.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_MemoryWatch.h"
#include "AIPlaysAll_ModelMemory.h"
#include "AIPlaysAll_RemotePlay.h"
#include "AIPlaysAll_RunHealth.h"
#include "AIPlaysAll_Usage.h"

#if defined(_WIN32)
#include <Windows.h>
#include <TlHelp32.h>
#else
#include <sys/resource.h>
#include <sys/time.h>
#endif
#if defined(__linux__)
#include <filesystem>
#include <fstream>
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

constexpr double SAMPLE_SECONDS = 10;
constexpr int LOG_EVERY_SAMPLES = 60;           //  one line in the log every 10 minutes
//  The first 10 minutes are not the measure: the program loads its
//  resources and the camera, a program fills its caches.
constexpr double WARM_UP_SECONDS = 10 * 60;
constexpr double GB = 1024.0 * 1024.0 * 1024.0;
constexpr double MB = 1024.0 * 1024.0;

//  The limits of the warnings (as proposed to and chosen by the owner,
//  5 Dec 2026).
constexpr double MEMORY_GROWTH_BYTES = 1 * GB;  //  above the level after the start
constexpr double PC_MEMORY_FULL_PCT = 90;
constexpr double PC_MEMORY_FULL_SECONDS = 2 * 60;
constexpr double PC_CPU_FULL_PCT = 95;
constexpr double PC_CPU_FULL_SECONDS = 5 * 60;
constexpr double THREADS_GROWTH = 50;           //  and twice as many as after the start
constexpr double HANDLES_GROWTH = 2000;
constexpr double GDI_GROWTH = 1000;
constexpr double GDI_NEAR_LIMIT = 8000;         //  Windows stops at 10,000 a program
constexpr double DISK_LOW_BYTES = 2 * GB;
constexpr double CARD_LOW_SECONDS = 30;
//  Co-op: a delay above this for a minute. Over the internet the round trip of
//  the line (a game feels slow from about 150 ms); a gamepad here should take
//  a few ms to reach the board.
constexpr double COOP_INTERNET_HIGH_MS = 150;
constexpr double COOP_GAMEPAD_HIGH_MS = 30;
constexpr double COOP_HIGH_SECONDS = 60;
constexpr size_t CARD_RECENT = 60;              //  10 minutes of samples
constexpr size_t MAX_ROWS = 48 * 60;            //  two days of one row a minute
//  The lamp of the programs page: amber from here, before a warning.
constexpr double LAMP_CPU_AMBER_PCT = 85;
constexpr double LAMP_CARD_AMBER = 0.75;        //  of the card's normal frames

std::string fixed1(double value){
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.1f", value);
    return buffer;
}
std::string whole(double value){
    return std::to_string((long long)std::llround(value));
}
std::string mb(double bytes){
    return whole(bytes / MB) + " MB";
}
std::string gb(double bytes){
    return fixed1(bytes / GB) + " GB";
}
std::string pct(double value){
    return whole(value) + "%";
}
double pc_memory_pct(const HealthSample& sample){
    return sample.pc_total == 0 ? -1 : (double)sample.pc_used * 100.0 / (double)sample.pc_total;
}
std::string clock_of(qint64 msec){
    return msec <= 0 ? std::string("--:--") : QDateTime::fromMSecsSinceEpoch(msec).toString("HH:mm").toStdString();
}

}


const char* health_warning_code(HealthWarning warning){
    switch (warning){
    case HealthWarning::MEMORY_GROWS:   return "memory_grows";
    case HealthWarning::PC_MEMORY_FULL: return "pc_memory_full";
    case HealthWarning::PC_CPU_FULL:    return "pc_cpu_full";
    case HealthWarning::THREADS_GROW:   return "threads_grow";
    case HealthWarning::HANDLES_GROW:   return "handles_grow";
    case HealthWarning::DISK_LOW:       return "disk_low";
    case HealthWarning::CARD_FPS_LOW:   return "card_fps_low";
    case HealthWarning::COOP_DELAY_HIGH: return "coop_delay_high";
    }
    return "?";
}

const char* health_lamp_name(HealthLamp lamp){
    switch (lamp){
    case HealthLamp::NONE:  return "none";
    case HealthLamp::GREEN: return "green";
    case HealthLamp::AMBER: return "amber";
    case HealthLamp::RED:   return "red";
    }
    return "?";
}

ReactionTime newest_reaction(const QJsonObject& saved){
    ReactionTime out;
    for (auto iter = saved.begin(); iter != saved.end(); ++iter){
        const QJsonObject entry = iter.value().toObject();
        ReactionTime r;
        r.presses = entry.value("presses").toInt(0);
        if (r.presses <= 0){
            continue;
        }
        r.known = true;
        r.console = iter.key().toStdString();
        r.date = entry.value("date").toString().toStdString();
        r.missed = entry.value("missed").toInt(0);
        r.median_ms = entry.value("median_ms").toInt(0);
        r.p99_ms = entry.value("p99_ms").toInt(0);
        r.passed = entry.value("passed").toBool(false);
        //  The newest; on the same day the slowest (the lamp would rather
        //  warn once too often).
        if (!out.known || r.date > out.date || (r.date == out.date && r.p99_ms > out.p99_ms)){
            out = r;
        }
    }
    return out;
}


void HealthRules::Stat::add(double value){
    if (count == 0){
        first = low = high = value;
    }
    low = std::min(low, value);
    high = std::max(high, value);
    now = value;
    sum += value;
    count++;
}

bool HealthRules::held_for(bool now, double& since, double t, double seconds){
    if (!now){
        since = -1;
        return false;
    }
    if (since < 0){
        since = t;
    }
    return t - since >= seconds;
}

//  The value of one minute "minutes_ago" before the last; false: not yet.
bool HealthRules::minute_ago(double Minute::*field, double minutes_ago, double& value) const{
    if (m_minutes.empty()){
        return false;
    }
    const double target = m_minutes.back().t - minutes_ago * 60;
    for (size_t c = m_minutes.size(); c-- > 0;){
        if (m_minutes[c].t <= target + 1){
            value = m_minutes[c].*field;
            return true;
        }
    }
    return false;
}

//  "Keeps on growing": the last minute is at least "at_least" above the
//  lowest since the warm-up, and "factor" times it, and higher than 10
//  minutes ago, which is higher than 20 minutes ago, which is higher than 30
//  minutes ago. A program that starts (more threads, more memory at once)
//  jumps once and then stays: that is no leak.
bool HealthRules::keeps_growing(double Minute::*field, double at_least, double factor) const{
    if (m_minutes.empty() || m_floor.t < 0){
        return false;
    }
    const double now = m_minutes.back().*field;
    const double lowest = m_floor.*field;
    if (now < 0 || lowest < 0 || now - lowest < at_least || now < lowest * factor){
        return false;
    }
    double a10 = 0, a20 = 0, a30 = 0;
    if (!minute_ago(field, 10, a10) || !minute_ago(field, 20, a20) || !minute_ago(field, 30, a30)){
        return false;
    }
    //  The 30 minutes must all be after the warm-up.
    if (m_minutes.back().t - 30 * 60 < WARM_UP_SECONDS - 1){
        return false;
    }
    return now > a10 && a10 > a20 && a20 > a30;
}

void HealthRules::fire(HealthWarning warning, std::vector<HealthWarning>& out){
    if (m_fired_in_run.count(warning) != 0){
        return;
    }
    m_fired_in_run.insert(warning);
    out.push_back(warning);
    if (m_fired.size() < 100){
        m_fired.push_back(Fired{warning, m_last.msec, warning_text(warning)});
    }
}

std::vector<HealthWarning> HealthRules::add(const HealthSample& sample){
    if (m_count == 0){
        m_first = sample;
    }
    m_last = sample;
    m_count++;

    //  The numbers of the report.
    if (sample.program_memory > 0){
        m_program_memory.add((double)sample.program_memory);
    }
    if (sample.program_committed > 0){
        m_program_committed.add((double)sample.program_committed);
    }
    const double memory_pct = pc_memory_pct(sample);
    if (memory_pct >= 0){
        m_pc_memory_pct.add(memory_pct);
    }
    if (sample.program_cpu >= 0){
        m_program_cpu.add(sample.program_cpu);
    }
    if (sample.pc_cpu >= 0){
        m_pc_cpu.add(sample.pc_cpu);
    }
    if (sample.threads >= 0){
        m_threads.add((double)sample.threads);
    }
    if (sample.handles >= 0){
        m_handles.add((double)sample.handles);
    }
    if (sample.gdi >= 0){
        m_gdi.add((double)sample.gdi);
    }
    if (sample.disk_free >= 0){
        m_disk.add((double)sample.disk_free);
    }
    if (sample.card_fps > 0){
        m_card.add(sample.card_fps);
    }
    if (sample.phone_fps > 0){
        m_phone.add(sample.phone_fps);
    }
    for (int seat = 0; seat < 3; seat++){
        if (sample.coop_kind[seat] != 0){
            m_coop_kind[seat] = sample.coop_kind[seat];
        }
        if (sample.coop_kind[seat] != 0 && sample.coop_ms[seat] >= 0){
            m_coop[seat].add(sample.coop_ms[seat]);
        }
    }

    //  One point a minute: what can leak, and a row of the CSV.
    if (sample.program_cpu >= 0){
        m_row.program_cpu_sum += sample.program_cpu;
    }
    if (sample.pc_cpu >= 0){
        m_row.pc_cpu_sum += sample.pc_cpu;
    }
    m_row.cpu_count++;
    if (sample.t >= m_next_minute){
        m_next_minute = sample.t + 60 - 1;
        Minute minute{
            sample.t,
            sample.program_committed > 0 ? (double)sample.program_committed : -1,
            (double)sample.threads,
            (double)sample.handles,
            (double)sample.gdi,
        };
        m_minutes.push_back(minute);
        if (m_minutes.size() > 61){
            m_minutes.erase(m_minutes.begin());
        }
        if (sample.t >= WARM_UP_SECONDS){
            if (m_floor.t < 0){
                m_floor = minute;
            }else{
                m_floor.committed = std::min(m_floor.committed, minute.committed);
                m_floor.threads = std::min(m_floor.threads, minute.threads);
                m_floor.handles = std::min(m_floor.handles, minute.handles);
                m_floor.gdi = std::min(m_floor.gdi, minute.gdi);
            }
        }
        m_row.sample = sample;
        m_rows.push_back(m_row);
        if (m_rows.size() > MAX_ROWS){
            m_rows.erase(m_rows.begin());
        }
        m_row = Row();
    }

    //  The rules.
    std::vector<HealthWarning> out;
    std::set<HealthWarning> holds;

    if (keeps_growing(&Minute::committed, MEMORY_GROWTH_BYTES, 1.0)){
        fire(HealthWarning::MEMORY_GROWS, out);
    }
    if (m_floor.t >= 0 && m_floor.committed > 0 && (double)sample.program_committed - m_floor.committed >= MEMORY_GROWTH_BYTES){
        holds.insert(HealthWarning::MEMORY_GROWS);
    }

    if (held_for(memory_pct > PC_MEMORY_FULL_PCT, m_pc_memory_since, sample.t, PC_MEMORY_FULL_SECONDS)){
        fire(HealthWarning::PC_MEMORY_FULL, out);
    }
    if (memory_pct > PC_MEMORY_FULL_PCT){
        holds.insert(HealthWarning::PC_MEMORY_FULL);
    }

    if (held_for(sample.pc_cpu > PC_CPU_FULL_PCT, m_pc_cpu_since, sample.t, PC_CPU_FULL_SECONDS)){
        fire(HealthWarning::PC_CPU_FULL, out);
    }
    if (sample.pc_cpu > PC_CPU_FULL_PCT){
        holds.insert(HealthWarning::PC_CPU_FULL);
    }

    if (keeps_growing(&Minute::threads, THREADS_GROWTH, 2.0)){
        fire(HealthWarning::THREADS_GROW, out);
    }
    if (m_floor.t >= 0 && m_floor.threads > 0 && (double)sample.threads >= 2 * m_floor.threads){
        holds.insert(HealthWarning::THREADS_GROW);
    }

    const bool gdi_near_limit = (double)sample.gdi >= GDI_NEAR_LIMIT;
    if (gdi_near_limit || keeps_growing(&Minute::handles, HANDLES_GROWTH, 2.0) || keeps_growing(&Minute::gdi, GDI_GROWTH, 2.0)){
        fire(HealthWarning::HANDLES_GROW, out);
    }
    if (gdi_near_limit || (m_floor.t >= 0 && m_floor.handles > 0 && (double)sample.handles >= 2 * m_floor.handles)){
        holds.insert(HealthWarning::HANDLES_GROW);
    }

    if (sample.disk_free >= 0 && (double)sample.disk_free < DISK_LOW_BYTES){
        fire(HealthWarning::DISK_LOW, out);
        holds.insert(HealthWarning::DISK_LOW);
    }

    //  The card: its normal is the middle of the last 10 minutes (it follows
    //  a change of the card's setting, 120 to 60 fps, within 5 minutes).
    //  Without frames (the card closed, another source) nothing is said:
    //  the program itself says it has no picture.
    bool card_low = false;
    if (sample.card_fps > 0){
        if (m_card_recent.size() >= 6){
            std::vector<double> sorted = m_card_recent;
            std::sort(sorted.begin(), sorted.end());
            m_card_normal = sorted[sorted.size() / 2];
            card_low = sample.card_fps < m_card_normal / 2;
        }
        m_card_recent.push_back(sample.card_fps);
        if (m_card_recent.size() > CARD_RECENT){
            m_card_recent.erase(m_card_recent.begin());
        }
    }
    if (held_for(card_low, m_card_low_since, sample.t, CARD_LOW_SECONDS)){
        fire(HealthWarning::CARD_FPS_LOW, out);
    }
    if (card_low && m_card_low_since >= 0 && sample.t - m_card_low_since >= CARD_LOW_SECONDS){
        holds.insert(HealthWarning::CARD_FPS_LOW);
    }

    //  Co-op: a player's delay high for a minute.
    for (int seat = 0; seat < 3; seat++){
        const double limit = sample.coop_kind[seat] == 2 ? COOP_GAMEPAD_HIGH_MS : COOP_INTERNET_HIGH_MS;
        const bool high = sample.coop_kind[seat] != 0 && sample.coop_ms[seat] > limit;
        if (held_for(high, m_coop_high_since[seat], sample.t, COOP_HIGH_SECONDS)){
            m_coop_high_player = seat;
            fire(HealthWarning::COOP_DELAY_HIGH, out);
        }
        if (high && m_coop_high_since[seat] >= 0 && sample.t - m_coop_high_since[seat] >= COOP_HIGH_SECONDS){
            holds.insert(HealthWarning::COOP_DELAY_HIGH);
        }
    }

    m_active.clear();
    for (HealthWarning warning : holds){
        if (m_fired_in_run.count(warning) != 0){
            m_active.insert(warning);
        }
    }
    return out;
}

void HealthRules::new_run(const std::string& program){
    m_fired_in_run.clear();
    m_active.clear();
    if (m_runs.size() < 50){
        m_runs.push_back(clock_of(QDateTime::currentMSecsSinceEpoch()) + " " + program);
    }
}


std::string HealthRules::warning_text(HealthWarning warning) const{
    const HealthSample& s = m_last;
    switch (warning){
    case HealthWarning::MEMORY_GROWS:
        return "Run health: the program's memory keeps on growing (now " + mb((double)s.program_committed) +
            " committed, " + mb((double)s.program_committed - std::max(0.0, m_floor.committed)) +
            " more than after the start, higher every 10 minutes for half an hour). If the video is shown with "
            "Settings > Video Pipeline Backend = \"Qt6: QQuickWidget\", try \"Qt6: QVideoSink\" there and update "
            "the driver of the graphics card. A restart of the program gives the memory back.";
    case HealthWarning::PC_MEMORY_FULL:
        return "Run health: the PC's memory is more than " + whole(PC_MEMORY_FULL_PCT) + "% full for 2 minutes (" +
            gb((double)s.pc_used) + " of " + gb((double)s.pc_total) + ", this program " + mb((double)s.program_memory) +
            "). When the PC has to swap, everything gets slow and timings slip: close other programs.";
    case HealthWarning::PC_CPU_FULL:
        return "Run health: the PC's processor is above " + whole(PC_CPU_FULL_PCT) + "% for 5 minutes (now " +
            pct(s.pc_cpu) + ", this program " + (s.program_cpu >= 0 ? pct(s.program_cpu) : std::string("?")) +
            "). Button presses and the picture can come late: close other programs, or turn on "
            "\"At most 60 fps from the capture card\" in Video Pipeline.";
    case HealthWarning::THREADS_GROW:
        return "Run health: the program's threads keep on growing (now " + whole((double)s.threads) + ", " +
            whole(std::max(0.0, m_floor.threads)) + " after the start). Something does not end its work: give "
            "the report (\"Copy for Claude\") to Claude.";
    case HealthWarning::HANDLES_GROW:
        return "Run health: the program's handles keep on growing (handles " + whole((double)s.handles) +
            (s.gdi >= 0 ? ", GDI objects " + whole((double)s.gdi) : std::string()) +
            "; after the start " + whole(std::max(0.0, m_floor.handles)) +
            (m_floor.gdi >= 0 ? " and " + whole(m_floor.gdi) : std::string()) +
            "). At 10,000 GDI objects Windows stops drawing the window: restart the program at a quiet moment "
            "and give the report (\"Copy for Claude\") to Claude.";
    case HealthWarning::DISK_LOW:
        return "Run health: less than " + gb(DISK_LOW_BYTES) + " free on the disk of the program (" +
            gb((double)s.disk_free) + "). Screenshots, videos and logs fill it: make room, or the program "
            "cannot save its pictures and log.";
    case HealthWarning::CARD_FPS_LOW:
        return "Run health: the capture card gives " + whole(s.card_fps) + " frames a second for 30 seconds, "
            "normally " + whole(m_card_normal) + ". The picture stutters: look at the processor (above), the "
            "USB cable and the USB port of the card.";
    case HealthWarning::COOP_DELAY_HIGH:{
        const int seat = std::clamp(m_coop_high_player, 0, 2);
        const bool gamepad = s.coop_kind[seat] == 2;
        return "Run health: co-op player " + std::to_string(seat + 2) + "'s delay stays above " +
            whole(gamepad ? COOP_GAMEPAD_HIGH_MS : COOP_INTERNET_HIGH_MS) + " ms for a minute (now " +
            whole(s.coop_ms[seat]) + " ms, " + (gamepad ? "a gamepad of this PC" : "over the internet") + "). " +
            (gamepad
                ? "The board takes long to take the presses: look at the processor (above) and the board's USB cable."
                : "Their line is slow or far away: a cable instead of Wi-Fi on both sides helps, and closing what "
                  "downloads or streams.");
    }
    }
    return "Run health: ?";
}

std::string HealthRules::log_line() const{
    const HealthSample& s = m_last;
    std::string line = memory_log_line(
        (size_t)s.program_memory, (size_t)s.program_committed,
        (size_t)s.pc_used, (size_t)s.pc_total
    );
    if (s.program_cpu >= 0 || s.pc_cpu >= 0){
        line += "; CPU program " + (s.program_cpu >= 0 ? pct(s.program_cpu) : std::string("?")) +
            ", PC " + (s.pc_cpu >= 0 ? pct(s.pc_cpu) : std::string("?"));
    }
    if (s.threads >= 0){
        line += "; threads " + std::to_string(s.threads);
    }
    if (s.handles >= 0){
        line += ", handles " + std::to_string(s.handles);
    }
    if (s.gdi >= 0){
        line += ", GDI " + std::to_string(s.gdi);
    }
    if (s.disk_free >= 0){
        line += "; disk " + gb((double)s.disk_free) + " free";
    }
    if (s.card_fps >= 0){
        line += "; card " + whole(s.card_fps) + " fps";
    }
    if (s.phone_fps >= 0){
        line += "; phone " + fixed1(s.phone_fps) + " pictures/s";
    }
    for (int seat = 0; seat < 3; seat++){
        if (s.coop_kind[seat] != 0){
            line += "; co-op player " + std::to_string(seat + 2) + " " +
                (s.coop_ms[seat] >= 0 ? whole(s.coop_ms[seat]) + " ms" : std::string("? ms")) +
                (s.coop_kind[seat] == 2 ? " (gamepad)" : " (internet)");
        }
    }
    return line;
}

QStringList HealthRules::summary_lines() const{
    QStringList out;
    if (m_count == 0){
        out << "Not measured.";
        return out;
    }
    const double minutes = std::max(0.0, (m_last.t - m_first.t) / 60.0);
    out << QString::fromStdString(
        "Measured every 10 s since " + clock_of(m_first.msec) + " (" +
        (minutes >= 60 ? whole(std::floor(minutes / 60)) + " h " + whole(std::fmod(minutes, 60.0)) + " min" : whole(minutes) + " min") +
        ", " + std::to_string(m_count) + " samples); start, highest and now of each."
    );
    auto three = [](const Stat& stat, std::string (*format)(double)){
        return "start " + format(stat.first) + ", highest " + format(stat.high) + ", now " + format(stat.now);
    };
    if (m_program_memory.count > 0){
        out << QString::fromStdString("Program memory: " + three(m_program_memory, mb) +
            (m_program_committed.count > 0 ? " (committed: " + three(m_program_committed, mb) + ")" : std::string()));
    }
    if (m_pc_memory_pct.count > 0){
        out << QString::fromStdString("PC memory in use: " + three(m_pc_memory_pct, pct) + " of " + gb((double)m_last.pc_total));
    }
    if (m_program_cpu.count > 0){
        out << QString::fromStdString("Program CPU (of the whole PC): average " + pct(m_program_cpu.sum / (double)m_program_cpu.count) +
            ", highest " + pct(m_program_cpu.high) + ", now " + pct(m_program_cpu.now));
    }
    if (m_pc_cpu.count > 0){
        out << QString::fromStdString("PC CPU: average " + pct(m_pc_cpu.sum / (double)m_pc_cpu.count) +
            ", highest " + pct(m_pc_cpu.high) + ", now " + pct(m_pc_cpu.now));
    }
    if (m_threads.count > 0){
        out << QString::fromStdString("Threads: " + three(m_threads, whole));
    }
    if (m_handles.count > 0){
        out << QString::fromStdString("Handles: " + three(m_handles, whole) +
            (m_gdi.count > 0 ? "; GDI objects: " + three(m_gdi, whole) : std::string()));
    }
    if (m_disk.count > 0){
        out << QString::fromStdString("Free disk: start " + gb(m_disk.first) + ", lowest " + gb(m_disk.low) + ", now " + gb(m_disk.now));
    }
    if (m_card.count > 0){
        out << QString::fromStdString("Capture card: normal " + whole(m_card_normal > 0 ? m_card_normal : m_card.now) +
            " fps, lowest " + whole(m_card.low) + ", now " + whole(m_last.card_fps > 0 ? m_last.card_fps : 0) + " fps");
    }
    if (m_phone.count > 0){
        out << QString::fromStdString("Phone pictures a second: average " + fixed1(m_phone.sum / (double)m_phone.count) +
            ", lowest " + fixed1(m_phone.low) + ", now " + fixed1(std::max(0.0, m_last.phone_fps)));
    }
    for (int seat = 0; seat < 3; seat++){
        if (m_coop[seat].count > 0){
            out << QString::fromStdString(
                "Co-op player " + std::to_string(seat + 2) + " (" +
                (m_coop_kind[seat] == 2 ? "a gamepad of this PC, gamepad to board" : "over the internet, round trip") +
                "): average " + whole(m_coop[seat].sum / (double)m_coop[seat].count) + " ms, lowest " +
                whole(m_coop[seat].low) + ", highest " + whole(m_coop[seat].high) + ", now " +
                (m_last.coop_kind[seat] != 0 && m_last.coop_ms[seat] >= 0 ? whole(m_last.coop_ms[seat]) + " ms" : std::string("not playing")) +
                " (" + std::to_string(m_coop[seat].count) + " samples)"
            );
        }
    }
    if (!m_runs.empty()){
        std::string runs;
        for (const std::string& run : m_runs){
            runs += (runs.empty() ? "" : ", ") + run;
        }
        out << QString::fromStdString("Runs started: " + runs);
    }
    if (m_reaction.known){
        out << QString::fromStdString(
            "Reaction time (last test of AI Plays, " + m_reaction.console +
            (m_reaction.date.empty() ? std::string() : ", " + m_reaction.date) + "): median " +
            std::to_string(m_reaction.median_ms) + " ms, p99 " + std::to_string(m_reaction.p99_ms) + " ms, " +
            std::to_string(m_reaction.presses - m_reaction.missed) + " of " + std::to_string(m_reaction.presses) +
            " presses seen" + (m_reaction.passed ? "." : " (not steady).")
        );
    }
    {
        std::string why;
        const HealthLamp now = lamp(why);
        out << QString::fromStdString("Lamp now: " + std::string(health_lamp_name(now)) + (why.empty() ? "." : " (" + why + ")."));
    }
    if (m_fired.empty()){
        out << "Warnings: none.";
    }else{
        out << "Warnings:";
        for (const Fired& fired : m_fired){
            out << QString::fromStdString("- " + clock_of(fired.msec) + " " + fired.text);
        }
    }
    return out;
}

QString HealthRules::csv() const{
    if (m_rows.empty()){
        return QString();
    }
    std::string out = "time,program_mb,committed_mb,pc_memory_pct,program_cpu_pct,pc_cpu_pct,threads,handles,gdi,disk_free_gb,card_fps,phone_fps,coop2_ms,coop3_ms,coop4_ms\n";
    auto number = [](double value, bool decimal){
        return value < 0 ? std::string() : decimal ? fixed1(value) : whole(value);
    };
    for (const Row& row : m_rows){
        const HealthSample& s = row.sample;
        out += QDateTime::fromMSecsSinceEpoch(s.msec).toString("yyyy-MM-dd HH:mm:ss").toStdString();
        out += "," + number(s.program_memory > 0 ? (double)s.program_memory / MB : -1, false);
        out += "," + number(s.program_committed > 0 ? (double)s.program_committed / MB : -1, false);
        out += "," + number(pc_memory_pct(s), true);
        out += "," + number(row.cpu_count > 0 && s.program_cpu >= 0 ? row.program_cpu_sum / row.cpu_count : -1, true);
        out += "," + number(row.cpu_count > 0 && s.pc_cpu >= 0 ? row.pc_cpu_sum / row.cpu_count : -1, true);
        out += "," + number((double)s.threads, false);
        out += "," + number((double)s.handles, false);
        out += "," + number((double)s.gdi, false);
        out += "," + number(s.disk_free >= 0 ? (double)s.disk_free / GB : -1, true);
        out += "," + number(s.card_fps, true);
        out += "," + number(s.phone_fps, true);
        for (int seat = 0; seat < 3; seat++){
            out += "," + number(s.coop_kind[seat] != 0 ? s.coop_ms[seat] : -1, false);
        }
        out += "\n";
    }
    return QString::fromStdString(out);
}

QString HealthRules::status_text(bool& warning) const{
    warning = !m_active.empty();
    if (m_count == 0){
        return QString();
    }
    const QString dot = QString(" ") + QChar(0x00B7) + " ";
    const HealthSample& s = m_last;
    QStringList parts;
    if (s.program_memory > 0){
        parts << (s.program_memory >= (uint64_t)GB
            ? "RAM " + QString::fromStdString(gb((double)s.program_memory))
            : "RAM " + QString::fromStdString(mb((double)s.program_memory)));
    }
    if (s.pc_cpu >= 0){
        parts << "CPU " + QString::fromStdString(pct(s.pc_cpu));
    }
    if (s.card_fps > 0){
        parts << QString::fromStdString(whole(s.card_fps)) + " fps";
    }else if (s.phone_fps > 0){
        parts << QString::fromStdString(fixed1(s.phone_fps)) + " fps";
    }
    return parts.join(dot);
}

HealthLamp HealthRules::lamp(std::string& why) const{
    why.clear();
    if (m_count == 0){
        return HealthLamp::NONE;
    }
    std::vector<std::string> red;
    std::vector<std::string> amber;
    const HealthSample& s = m_last;
    if (m_active.count(HealthWarning::PC_CPU_FULL) != 0){
        red.push_back("the PC's processor is full");
    }else if (s.pc_cpu >= LAMP_CPU_AMBER_PCT){
        amber.push_back("the PC's processor at " + pct(s.pc_cpu));
    }
    if (m_active.count(HealthWarning::CARD_FPS_LOW) != 0){
        red.push_back("the capture card gives less than half its frames");
    }else if (s.card_fps > 0 && m_card_normal > 0 && s.card_fps < m_card_normal * LAMP_CARD_AMBER){
        amber.push_back("the capture card at " + whole(s.card_fps) + " of " + whole(m_card_normal) + " fps");
    }
    if (m_active.count(HealthWarning::PC_MEMORY_FULL) != 0){
        red.push_back("the PC's memory is full");
    }
    for (HealthWarning warning : m_active){
        if (warning != HealthWarning::PC_CPU_FULL && warning != HealthWarning::CARD_FPS_LOW &&
            warning != HealthWarning::PC_MEMORY_FULL
        ){
            amber.push_back(health_warning_code(warning));
        }
    }
    if (m_reaction.known){
        if (m_reaction.missed > 0){
            red.push_back("the reaction test missed " + std::to_string(m_reaction.missed) + " of " +
                std::to_string(m_reaction.presses) + " presses");
        }else if (!m_reaction.passed){
            amber.push_back("the reaction time is not steady (median " + std::to_string(m_reaction.median_ms) +
                " ms, p99 " + std::to_string(m_reaction.p99_ms) + " ms)");
        }
    }
    const std::vector<std::string>& reasons = !red.empty() ? red : amber;
    for (const std::string& reason : reasons){
        why += (why.empty() ? "" : "; ") + reason;
    }
    if (!red.empty()){
        return HealthLamp::RED;
    }
    if (!amber.empty()){
        return HealthLamp::AMBER;
    }
    why = "the PC keeps up";
    return HealthLamp::GREEN;
}


//  ---- the watch of this program

namespace{

struct Watch{
    std::mutex lock;
    std::condition_variable wake;
    bool stop = false;
    std::thread thread;
    HealthRules rules;

    std::atomic<uint64_t> card_frames{0};
    std::atomic<int64_t> card_last_time{-1};
    std::atomic<int64_t> card_last_ms{0};
    std::atomic<bool> card_seen{false};
    std::atomic<uint64_t> phone_frames{0};
    std::atomic<bool> phone_seen{false};
};
Watch& watch(){
    //  Never deleted: the frame counters may be called while the program ends.
    static Watch* instance = new Watch();
    return *instance;
}
std::atomic<bool> g_started{false};

int64_t steady_ms(){
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

//  The program's processor time so far, in seconds (user and kernel).
double process_cpu_seconds(){
#if defined(_WIN32)
    FILETIME created, exited, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)){
        return -1;
    }
    auto seconds = [](const FILETIME& time){
        return (double)(((uint64_t)time.dwHighDateTime << 32) | time.dwLowDateTime) / 1e7;
    };
    return seconds(kernel) + seconds(user);
#else
    rusage usage;
    if (getrusage(RUSAGE_SELF, &usage) != 0){
        return -1;
    }
    return (double)usage.ru_utime.tv_sec + (double)usage.ru_utime.tv_usec / 1e6 +
        (double)usage.ru_stime.tv_sec + (double)usage.ru_stime.tv_usec / 1e6;
#endif
}

int64_t thread_count(){
#if defined(_WIN32)
    //  A list of all threads of the PC (a few thousand): about a millisecond.
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE){
        return -1;
    }
    const DWORD self = GetCurrentProcessId();
    int64_t count = 0;
    THREADENTRY32 entry;
    entry.dwSize = (DWORD)sizeof(entry);
    if (Thread32First(snapshot, &entry)){
        do{
            if (entry.th32OwnerProcessID == self){
                count++;
            }
            entry.dwSize = (DWORD)sizeof(entry);
        }while (Thread32Next(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return count;
#elif defined(__linux__)
    std::ifstream status("/proc/self/status");
    std::string line;
    while (std::getline(status, line)){
        if (line.rfind("Threads:", 0) == 0){
            return std::atoll(line.c_str() + 8);
        }
    }
    return -1;
#else
    return -1;
#endif
}

void handle_counts(int64_t& handles, int64_t& gdi){
    handles = -1;
    gdi = -1;
#if defined(_WIN32)
    DWORD count = 0;
    if (GetProcessHandleCount(GetCurrentProcess(), &count)){
        handles = (int64_t)count;
    }
    gdi = (int64_t)GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
#elif defined(__linux__)
    std::error_code error;
    int64_t count = 0;
    for (std::filesystem::directory_iterator it("/proc/self/fd", error), end; !error && it != end; it.increment(error)){
        count++;
    }
    if (!error){
        handles = count;
    }
#endif
}

int64_t disk_free(){
    const QStorageInfo storage(QString::fromStdString(RUNTIME_BASE_PATH()));
    return storage.isValid() ? (int64_t)storage.bytesAvailable() : -1;
}

void run_watch(){
    usage_name_thread("Run health");
    Watch& w = watch();
    const double started = (double)steady_ms() / 1000.0;
    double last_time = started;
    double last_cpu = process_cpu_seconds();
    SystemCpuTime last_system = SystemCpuTime::now();
    const size_t cores = std::max<size_t>(1, SystemCpuTime::vcores());
    uint64_t last_card = w.card_frames.load();
    uint64_t last_phone = w.phone_frames.load();
    int64_t threads = -1;
    size_t sample_number = 0;

    //  The last reaction test of AI Plays, from an earlier session (a test
    //  in this one comes through run_health_reaction()).
    {
        QFile file(QString::fromStdString(SETTINGS_PATH()) + "ClaudePlays-Steadiness.json");
        if (file.open(QIODevice::ReadOnly)){
            const ReactionTime reaction = newest_reaction(QJsonDocument::fromJson(file.readAll()).object());
            std::lock_guard<std::mutex> lg(w.lock);
            if (!w.rules.reaction().known){
                w.rules.set_reaction(reaction);
            }
        }
    }

    for (;;){
        {
            std::unique_lock<std::mutex> lg(w.lock);
            w.wake.wait_for(lg, std::chrono::milliseconds((int64_t)(SAMPLE_SECONDS * 1000)), [&]{ return w.stop; });
            if (w.stop){
                return;
            }
        }

        UsageScope scope(UsagePart::WATCH);
        //  What the AI models did not use for a while goes back, also when
        //  they are not used at all any more.
        ModelMemory::instance().trim(ModelMemory::UNUSED);
        HealthSample sample;
        const double now = (double)steady_ms() / 1000.0;
        const double elapsed = std::max(0.001, now - last_time);
        sample.t = now - started;
        sample.msec = QDateTime::currentMSecsSinceEpoch();

        const MemoryUsage memory = process_memory_usage();
        sample.program_memory = memory.process_physical_memory;
        sample.program_committed = memory.process_virtual_memory;
        sample.pc_used = memory.total_used_system_memory;
        sample.pc_total = memory.total_system_memory;

        const double cpu = process_cpu_seconds();
        if (cpu >= 0 && last_cpu >= 0){
            sample.program_cpu = std::clamp((cpu - last_cpu) * 100.0 / (elapsed * (double)cores), 0.0, 100.0);
        }
        last_cpu = cpu;
        const SystemCpuTime system = SystemCpuTime::now();
        if (system.is_valid() && last_system.is_valid()){
            const double busy = (double)std::chrono::duration_cast<std::chrono::microseconds>(system - last_system).count() / 1e6;
            sample.pc_cpu = std::clamp(busy * 100.0 / (elapsed * (double)cores), 0.0, 100.0);
        }
        last_system = system;

        //  The threads once a minute (the list of the PC's threads is the
        //  only call here that is not next to free).
        if (sample_number % 6 == 0){
            threads = thread_count();
        }
        sample.threads = threads;
        handle_counts(sample.handles, sample.gdi);
        sample.disk_free = disk_free();

        const uint64_t card = w.card_frames.load();
        if (w.card_seen.load()){
            sample.card_fps = (double)(card - last_card) / elapsed;
        }
        last_card = card;
        const uint64_t phone = w.phone_frames.load();
        if (w.phone_seen.load()){
            sample.phone_fps = (double)(phone - last_phone) / elapsed;
        }
        last_phone = phone;
        last_time = now;

        //  Co-op: the delay of each player (AIPlaysAll_RemotePlay.h).
        {
            RemotePlay::CoopDelay delays[RemotePlay::SEATS];
            RemotePlay::coop_delays(delays);
            for (int seat = 0; seat < 3 && seat < RemotePlay::SEATS; seat++){
                sample.coop_kind[seat] = (int)delays[seat].kind;
                sample.coop_ms[seat] = delays[seat].ms;
            }
        }

        //  Where the processor goes, by part and by thread (AIPlaysAll_Usage.h).
        usage_sample(
            elapsed, cores, sample.program_cpu, sample.pc_cpu,
            sample.program_memory, sample.pc_used, sample.pc_total
        );

        std::vector<HealthWarning> warnings;
        std::string line;
        std::string usage_line;
        std::vector<std::string> texts;
        {
            std::lock_guard<std::mutex> lg(w.lock);
            warnings = w.rules.add(sample);
            if (sample_number % LOG_EVERY_SAMPLES == 0){
                line = w.rules.log_line();
            }
            //  The parts, in the same rhythm (the first sample only starts their count).
            if (sample_number % LOG_EVERY_SAMPLES == LOG_EVERY_SAMPLES - 1){
                usage_line = usage_log_line();
            }
            for (HealthWarning warning : warnings){
                texts.push_back(w.rules.warning_text(warning));
            }
        }
        sample_number++;

        Logger& logger = global_logger_tagged();
        if (!line.empty()){
            logger.log(line);
        }
        if (!usage_line.empty()){
            logger.log(usage_line);
        }
        for (const std::string& text : texts){
            logger.log(text, COLOR_ORANGE);
        }
    }
}

void stop_watch(){
    Watch& w = watch();
    {
        std::lock_guard<std::mutex> lg(w.lock);
        w.stop = true;
    }
    w.wake.notify_all();
    if (w.thread.joinable()){
        w.thread.join();
    }
}

struct Listener : public VideoFrameListener{
    virtual void on_frame(std::shared_ptr<const VideoFrame> frame) override{
        const QVideoFrame* qt_frame = frame ? to_QVideoFrame(*frame) : nullptr;
        if (qt_frame != nullptr && qt_frame->isValid()){
            run_health_card_frame(qt_frame->startTime());
        }
    }
};

}


void start_run_health(){
    if (is_test_run() || g_started.exchange(true)){
        return;
    }
    //  Called from main(): the window's thread (AIPlaysAll_Usage.h).
    usage_name_thread("Window (GUI thread)");
    Watch& w = watch();
    w.thread = std::thread(run_watch);
    //  Before the logger goes (it was made before this): the thread ends
    //  with the program and does not write to a log that is gone.
    std::atexit(stop_watch);
}

void run_health_new_run(const std::string& program){
    Watch& w = watch();
    std::lock_guard<std::mutex> lg(w.lock);
    w.rules.new_run(program);
}

VideoFrameListener& run_health_frame_listener(){
    static Listener listener;
    return listener;
}

void run_health_card_frame(qint64 stream_time_us){
    Watch& w = watch();
    w.card_seen.store(true, std::memory_order_relaxed);
    if (stream_time_us >= 0){
        //  The same or an older time in the stream: the same frame again.
        const int64_t last = w.card_last_time.load(std::memory_order_relaxed);
        if (stream_time_us <= last && last - stream_time_us < 10 * 1000 * 1000){
            return;
        }
        w.card_last_time.store(stream_time_us, std::memory_order_relaxed);
    }else{
        //  Without a time: one that comes less than 2 ms after the last is
        //  the same frame handed on again.
        const int64_t now = steady_ms();
        if (now - w.card_last_ms.load(std::memory_order_relaxed) < 2){
            return;
        }
        w.card_last_ms.store(now, std::memory_order_relaxed);
    }
    w.card_frames.fetch_add(1, std::memory_order_relaxed);
}

void run_health_phone_frame(){
    Watch& w = watch();
    w.phone_seen.store(true, std::memory_order_relaxed);
    w.phone_frames.fetch_add(1, std::memory_order_relaxed);
}

double run_health_process_seconds(){
    return process_cpu_seconds();
}
size_t run_health_cores(){
    return std::max<size_t>(1, SystemCpuTime::vcores());
}

QStringList run_health_report_lines(){
    Watch& w = watch();
    std::lock_guard<std::mutex> lg(w.lock);
    if (w.rules.samples() == 0){
        return QStringList();
    }
    QStringList out;
    out << "## Run health";
    out << w.rules.summary_lines();
    return out;
}

QString run_health_csv(){
    Watch& w = watch();
    std::lock_guard<std::mutex> lg(w.lock);
    return w.rules.csv();
}

QString run_health_status(bool& warning){
    Watch& w = watch();
    std::lock_guard<std::mutex> lg(w.lock);
    return w.rules.status_text(warning);
}

QString run_health_status(bool& warning, HealthLamp& lamp, ReactionTime& reaction){
    Watch& w = watch();
    std::lock_guard<std::mutex> lg(w.lock);
    std::string why;
    lamp = w.rules.lamp(why);
    reaction = w.rules.reaction();
    return w.rules.status_text(warning);
}

void run_health_reaction(const ReactionTime& reaction){
    Watch& w = watch();
    std::lock_guard<std::mutex> lg(w.lock);
    w.rules.set_reaction(reaction);
}


//  ---- the tests

int run_health_tests(QStringList& report){
    int failures = 0;
    auto check = [&](bool ok, const QString& what){
        if (!ok){
            failures++;
            report += "FAILED: run health: " + what;
        }
    };
    auto has = [](const std::vector<HealthWarning>& list, HealthWarning warning){
        return std::find(list.begin(), list.end(), warning) != list.end();
    };
    const uint64_t MiB = 1024 * 1024;

    //  A quiet run of three hours: no warning.
    auto quiet = [](double t){
        HealthSample s;
        s.t = t;
        s.msec = 1764950400000 + (qint64)(t * 1000);
        s.program_memory = 600 * MiB;
        s.program_committed = 800 * MiB;
        s.pc_used = 8ull * 1024 * MiB;
        s.pc_total = 16ull * 1024 * MiB;
        s.program_cpu = 12;
        s.pc_cpu = 40;
        s.threads = 60;
        s.handles = 900;
        s.gdi = 300;
        s.disk_free = (int64_t)(100ull * 1024 * MiB);
        s.card_fps = 60;
        return s;
    };
    {
        HealthRules rules;
        size_t warnings = 0;
        for (double t = 10; t <= 3 * 3600; t += 10){
            warnings += rules.add(quiet(t)).size();
        }
        check(warnings == 0, "a quiet run of 3 hours gives no warning");
        bool warning = true;
        const QString status = rules.status_text(warning);
        check(!warning, "a quiet run is not orange");
        check(status.startsWith("RAM 600 MB") && status.contains("CPU 40%") && status.contains("60 fps"),
            "the line of the page: " + status);
        check(rules.summary_lines().join("\n").contains("Warnings: none."), "the report says: no warnings");
        check(rules.csv().count('\n') == 3 * 60 + 1, "one row a minute in the CSV (" + QString::number(rules.csv().count('\n')) + ")");
        check(QString::fromStdString(rules.log_line()).startsWith("Memory: program 600 MB (committed 800 MB)"),
            "the log line starts as the memory watch's did");
    }

    //  A program that starts: the memory and the threads jump once and stay.
    {
        HealthRules rules;
        size_t warnings = 0;
        for (double t = 10; t <= 3 * 3600; t += 10){
            HealthSample s = quiet(t);
            if (t >= 3600){
                s.program_committed = 2500 * MiB;
                s.threads = 200;
                s.handles = 5000;
            }
            warnings += rules.add(s).size();
        }
        check(warnings == 0, "a jump that stays is no leak");
    }

    //  A leak: 50 MB a minute from the second hour.
    {
        HealthRules rules;
        bool fired = false;
        double when = 0;
        for (double t = 10; t <= 3 * 3600 && !fired; t += 10){
            HealthSample s = quiet(t);
            if (t > 3600){
                s.program_committed += (uint64_t)((t - 3600) / 60 * 50) * MiB;
            }
            fired = has(rules.add(s), HealthWarning::MEMORY_GROWS);
            when = t;
        }
        check(fired, "memory that keeps on growing is seen");
        check(when > 3600 + 20 * 60 && when < 3600 + 40 * 60, "after 1 GB more, not before (at " + QString::number(when / 60) + " min)");
        bool warning = false;
        rules.status_text(warning);
        check(warning, "the line of the page turns orange");
        check(rules.summary_lines().join("\n").contains("memory keeps on growing"), "the report names the warning");
        //  Once in a run; again in a new run.
        HealthSample s = quiet(when + 10);
        s.program_committed = 3000 * MiB;
        check(!has(rules.add(s), HealthWarning::MEMORY_GROWS), "once in a run");
    }

    //  The PC's processor at 100%: after 5 minutes, not before.
    {
        HealthRules rules;
        double when = -1;
        for (double t = 10; t <= 3600; t += 10){
            HealthSample s = quiet(t);
            if (t >= 600){
                s.pc_cpu = 100;
            }
            if (has(rules.add(s), HealthWarning::PC_CPU_FULL) && when < 0){
                when = t;
            }
        }
        check(when >= 600 + 300 && when <= 600 + 310, "the processor at 100% for 5 minutes (at " + QString::number(when) + " s)");
        rules.new_run("test");
        bool again = false;
        for (double t = 3610; t <= 3700; t += 10){
            again |= has(rules.add([&]{ HealthSample s = quiet(t); s.pc_cpu = 100; return s; }()), HealthWarning::PC_CPU_FULL);
        }
        check(again, "a new run warns again");
    }

    //  A short peak of the processor and of the PC's memory: nothing.
    {
        HealthRules rules;
        size_t warnings = 0;
        for (double t = 10; t <= 3600; t += 10){
            HealthSample s = quiet(t);
            if (t >= 600 && t < 600 + 4 * 60){
                s.pc_cpu = 100;
            }
            if (t >= 1200 && t < 1200 + 100){
                s.pc_used = s.pc_total * 95 / 100;
            }
            warnings += rules.add(s).size();
        }
        check(warnings == 0, "short peaks give no warning");
    }

    //  The PC's memory: above 90% for 2 minutes.
    {
        HealthRules rules;
        bool fired = false;
        for (double t = 10; t <= 600; t += 10){
            HealthSample s = quiet(t);
            if (t >= 300){
                s.pc_used = s.pc_total * 95 / 100;
            }
            fired |= has(rules.add(s), HealthWarning::PC_MEMORY_FULL);
        }
        check(fired, "the PC's memory full for 2 minutes");
    }

    //  The disk, the GDI limit, the threads.
    {
        HealthRules rules;
        HealthSample s = quiet(10);
        s.disk_free = (int64_t)(1500 * MiB);
        s.gdi = 9000;
        const std::vector<HealthWarning> warnings = rules.add(s);
        check(has(warnings, HealthWarning::DISK_LOW), "less than 2 GB free");
        check(has(warnings, HealthWarning::HANDLES_GROW), "GDI objects near the limit");
        bool warning = false;
        rules.status_text(warning);
        check(warning, "the page turns orange when the disk is low");
    }
    {
        HealthRules rules;
        bool fired = false;
        for (double t = 10; t <= 3 * 3600 && !fired; t += 10){
            HealthSample s = quiet(t);
            if (t > 3600){
                s.threads = 60 + (int64_t)((t - 3600) / 60);
            }
            fired = has(rules.add(s), HealthWarning::THREADS_GROW);
        }
        check(fired, "threads that keep on growing are seen");
    }

    //  The card: 60 fps, then 20 for a minute; and 0 (no picture) says nothing.
    {
        HealthRules rules;
        bool fired = false;
        size_t others = 0;
        for (double t = 10; t <= 1800; t += 10){
            HealthSample s = quiet(t);
            if (t >= 900 && t < 960){
                s.card_fps = 20;
            }
            if (t >= 1200){
                s.card_fps = 0;
            }
            for (HealthWarning warning : rules.add(s)){
                if (warning == HealthWarning::CARD_FPS_LOW){
                    fired = true;
                }else{
                    others++;
                }
            }
        }
        check(fired, "the card at a third of its frames for a minute");
        check(others == 0, "no other warning with the card");
        check(rules.summary_lines().join("\n").contains("Capture card: normal 60 fps, lowest 20"), "the report gives the card's frames");
    }
    {
        HealthRules rules;
        size_t warnings = 0;
        for (double t = 10; t <= 1800; t += 10){
            HealthSample s = quiet(t);
            if (t >= 900){
                s.card_fps = 25;    //  the card's setting changed for good, say
            }
            warnings += rules.add(s).size();
        }
        check(warnings == 1, "a lasting change of the card's setting warns once");
        bool warning = true;
        rules.status_text(warning);
        check(!warning, "and the new frames become the normal");
    }

    //  Nothing measured.
    {
        HealthRules rules;
        bool warning = true;
        check(rules.status_text(warning).isEmpty() && !warning, "nothing to show before the first sample");
        check(rules.csv().isEmpty(), "no CSV before the first minute");
        std::string why;
        check(rules.lamp(why) == HealthLamp::NONE, "no lamp before the first sample");
    }

    //  The lamp.
    {
        std::string why;
        HealthRules rules;
        for (double t = 10; t <= 1800; t += 10){
            rules.add(quiet(t));
        }
        check(rules.lamp(why) == HealthLamp::GREEN, "a quiet run is green (" + QString::fromStdString(why) + ")");
        check(rules.summary_lines().join("\n").contains("Lamp now: green"), "the report has the lamp");

        //  The processor at 90% for a minute: amber, not yet a warning.
        HealthRules busy;
        for (double t = 10; t <= 1800; t += 10){
            HealthSample s = quiet(t);
            if (t > 1740){
                s.pc_cpu = 90;
            }
            busy.add(s);
        }
        check(busy.lamp(why) == HealthLamp::AMBER && why.find("processor at 90%") != std::string::npos,
            "the processor at 90% is amber (" + QString::fromStdString(why) + ")");

        //  Full for 5 minutes: red.
        HealthRules full;
        for (double t = 10; t <= 1800; t += 10){
            HealthSample s = quiet(t);
            if (t > 1400){
                s.pc_cpu = 99;
            }
            full.add(s);
        }
        check(full.lamp(why) == HealthLamp::RED, "the processor full for 5 minutes is red (" + QString::fromStdString(why) + ")");

        //  The card at 40 of 60 frames: amber; at 20 for 30 s: red.
        HealthRules card;
        for (double t = 10; t <= 1800; t += 10){
            HealthSample s = quiet(t);
            if (t > 1780){
                s.card_fps = 40;
            }
            card.add(s);
        }
        check(card.lamp(why) == HealthLamp::AMBER, "the card at 40 of 60 fps is amber (" + QString::fromStdString(why) + ")");
        HealthRules card_low;
        for (double t = 10; t <= 1800; t += 10){
            HealthSample s = quiet(t);
            if (t > 1700){
                s.card_fps = 20;
            }
            card_low.add(s);
        }
        check(card_low.lamp(why) == HealthLamp::RED, "the card at 20 of 60 fps for 100 s is red (" + QString::fromStdString(why) + ")");

        //  The reaction time.
        QJsonObject saved;
        QJsonObject old_entry;
        old_entry.insert("passed", true);
        old_entry.insert("presses", 100);
        old_entry.insert("missed", 0);
        old_entry.insert("median_ms", 40);
        old_entry.insert("p99_ms", 70);
        old_entry.insert("date", "2026-12-01");
        saved.insert("switch1", old_entry);
        QJsonObject new_entry = old_entry;
        new_entry.insert("passed", false);
        new_entry.insert("median_ms", 60);
        new_entry.insert("p99_ms", 140);
        new_entry.insert("date", "2026-12-09");
        saved.insert("ps4", new_entry);
        QJsonObject empty_entry;
        empty_entry.insert("presses", 0);
        empty_entry.insert("date", "2026-12-10");
        saved.insert("xbox", empty_entry);
        const ReactionTime reaction = newest_reaction(saved);
        check(reaction.known && reaction.console == "ps4" && reaction.median_ms == 60 && reaction.p99_ms == 140,
            "the newest reaction test with presses is taken (" + QString::fromStdString(reaction.console) + ")");
        check(!newest_reaction(QJsonObject()).known, "no reaction test: not known");

        rules.set_reaction(reaction);
        check(rules.lamp(why) == HealthLamp::AMBER && why.find("not steady") != std::string::npos,
            "a reaction time that is not steady is amber (" + QString::fromStdString(why) + ")");
        check(rules.summary_lines().join("\n").contains("median 60 ms, p99 140 ms"), "the report has the reaction time");
        ReactionTime missed = reaction;
        missed.missed = 3;
        rules.set_reaction(missed);
        check(rules.lamp(why) == HealthLamp::RED, "missed presses are red");
        ReactionTime steady = reaction;
        steady.passed = true;
        rules.set_reaction(steady);
        check(rules.lamp(why) == HealthLamp::GREEN, "a steady reaction time stays green");
    }

    //  Co-op: player 2 over the internet gets slow for two minutes; player 3
    //  plays with a gamepad here at 5 ms all along.
    {
        HealthRules rules;
        int fired = 0;
        size_t others = 0;
        std::string text;
        for (double t = 10; t <= 1200; t += 10){
            HealthSample s = quiet(t);
            s.coop_kind[0] = 1;
            s.coop_ms[0] = t > 1000 && t <= 1120 ? 220 : 60;
            s.coop_kind[1] = 2;
            s.coop_ms[1] = 5;
            for (HealthWarning warning : rules.add(s)){
                if (warning == HealthWarning::COOP_DELAY_HIGH){
                    fired++;
                    text = rules.warning_text(warning);
                }else{
                    others++;
                }
            }
        }
        check(fired == 1 && others == 0, "a co-op player slow for two minutes gives one warning");
        check(text.find("player 2") != std::string::npos && text.find("over the internet") != std::string::npos,
            "the warning names the player and how they play (" + QString::fromStdString(text) + ")");
        const QString summary = rules.summary_lines().join("\n");
        check(summary.contains("Co-op player 2 (over the internet, round trip)") && summary.contains("highest 220") &&
            summary.contains("Co-op player 3 (a gamepad of this PC") && !summary.contains("Co-op player 4"),
            "the report has the delay of each player who played");
        const QString csv = rules.csv();
        check(csv.startsWith("time,") && csv.section('\n', 0, 0).endsWith("coop2_ms,coop3_ms,coop4_ms") &&
            csv.section('\n', 1, 1).endsWith(",60,5,"), "the CSV has the delay of players 2, 3 and 4");
        check(rules.log_line().find("co-op player 2 60 ms (internet); co-op player 3 5 ms (gamepad)") != std::string::npos,
            "the log line has the delays");
    }
    return failures;
}


}
}
