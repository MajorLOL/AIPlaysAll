/*  AIPlaysAll Hunt Pace
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <QDateTime>
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_RunStats.h"
#include "AIPlaysAll_TimeLeft.h"
#include "AIPlaysAll_HuntPace.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

std::string duration(int64_t ms){
    return RunStats::duration_text(ms).toStdString();
}

//  "0.4%", "32%". Never 100%: a hunt is never sure of it.
std::string percent(double part){
    const double value = part * 100;
    if (value < 9.95){
        return tostr_fixed(value, 1) + "%";
    }
    return std::to_string(std::min(99, (int)std::lround(value))) + "%";
}

}


double chance_by_now(uint64_t looked, uint32_t odds){
    if (odds <= 1){
        return looked > 0 ? 1 : 0;
    }
    return -std::expm1((double)looked * std::log1p(-1.0 / odds));
}

double looked_per_hour(uint64_t looked, int64_t ms){
    if (looked < 2 || ms < 60000){
        return 0;
    }
    return (double)looked * 3600000.0 / (double)ms;
}

std::string hunt_note(const HuntNumbers& numbers){
    std::string text;
    const double pace = looked_per_hour(numbers.run_looked, numbers.run_ms);
    if (pace > 0){
        text += tostr_u_commas((uint64_t)std::llround(pace)) + " an hour";
    }
    if (numbers.phase.looked > 0){
        text += text.empty() ? "" : " - ";
        text += percent(chance_by_now(numbers.phase.looked, numbers.odds)) + " chance of a shiny by now, after " +
            tostr_u_commas(numbers.phase.looked) + " in " + duration(numbers.phase.ran_ms);
    }
    return text;
}

namespace{

struct InTheInterface{
    static QString say(const char* english){ return tr_ui(english); }
};
struct InAMessage{
    static QString say(const char* english){ return QString::fromUtf8(english); }
};

}

std::string hunt_sentences(const HuntNumbers& numbers, bool translated){
    QString (*const say)(const char*) = translated ? InTheInterface::say : InAMessage::say;
    auto count = [](uint64_t number){
        return QString::fromStdString(tostr_u_commas((int64_t)number));
    };
    const HuntPhase& phase = numbers.phase;
    if (phase.looked == 0 && phase.shinies == 0){
        return say("Nothing looked at yet.").toStdString();
    }
    QString text = (phase.shinies == 0
        ? say("%1 looked at without a shiny so far, in %2.")
        : say("%1 looked at since the last shiny, in %2.")
    ).arg(count(phase.looked), RunStats::duration_text(phase.ran_ms));
    text += " " + say("By now, %1 of the hunts have a shiny (1 in %2).").arg(
        QString::fromStdString(percent(chance_by_now(phase.looked, numbers.odds))), count(numbers.odds)
    );
    const double pace = looked_per_hour(numbers.run_looked, numbers.run_ms);
    if (pace > 0){
        text += " " + say("%1 an hour: a shiny every %2 on average.").arg(
            count((uint64_t)std::llround(pace)),
            RunStats::duration_text((int64_t)std::llround(numbers.odds * 3600000.0 / pace))
        );
    }
    if (phase.shinies > 0){
        text += " " + say("In all: %1 looked at in %2, %3 shiny.").arg(
            count(phase.all_looked), RunStats::duration_text(phase.all_ran_ms), count(phase.shinies)
        );
    }
    return text.toStdString();
}

std::string hunt_result(const HuntPhase& phase, uint32_t odds){
    return "After " + tostr_u_commas(phase.looked) + " in " + duration(phase.ran_ms) + ". " +
        percent(chance_by_now(phase.looked, odds)) + " of the hunts have one by then.";
}



HuntPaceOption::HuntPaceOption()
    : GroupOption("Pace and Odds", LockMode::UNLOCK_WHILE_RUNNING)
    , ODDS(
        "<b>Odds of a shiny: 1 in</b><br>8192 in these games.",
        LockMode::UNLOCK_WHILE_RUNNING,
        8192, 1, 1000000
    )
    , COUNT(
        "<b>Count:</b>",
        {
            {Count::SINCE_LAST_SHINY,   "since-last-shiny", "Since the last shiny, also in earlier runs"},
            {Count::THIS_RUN,           "this-run",         "Start again at zero in every run"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Count::SINCE_LAST_SHINY
    )
    , STATUS_EVERY(
        "<b>Status message every so many Pokémon:</b><br>0: only by the time, see \"Status Update\" under Notifications.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0, 0, 1000000
    )
    , SO_FAR(
        "<b>So far:</b>",
        LockMode::READ_ONLY,
        "-", ""
    )
{
    PA_ADD_STATIC(SO_FAR);
    PA_ADD_OPTION(ODDS);
    PA_ADD_OPTION(COUNT);
    PA_ADD_OPTION(STATUS_EVERY);
}



HuntPace::HuntPace(ProgramEnvironment& env, HuntPaceOption& option, EventNotificationOption& status)
    : m_env(env)
    , m_option(option)
    , m_status(status)
    , m_hunt(env.program_info().program_id)
    , m_start(current_time())
{
    m_numbers.phase = HuntLog::instance().phase(m_hunt);
    if (option.COUNT == HuntPaceOption::Count::THIS_RUN){
        m_numbers.phase.looked = 0;
        m_numbers.phase.ran_ms = 0;
    }
    show();
}
HuntPace::~HuntPace(){
    try{
        HuntLog::instance().save(true);
    }catch (...){}
}

void HuntPace::looked(bool shiny, const std::string& species){
    //  The time since the last one goes to this one, also what went wrong in it.
    const int64_t ran_ms = std::max<int64_t>(
        0, std::chrono::duration_cast<std::chrono::milliseconds>(current_time() - m_start).count()
    );
    const int64_t passed = std::max<int64_t>(0, ran_ms - m_counted_ms);
    m_counted_ms = ran_ms;

    m_numbers.run_looked++;
    m_numbers.run_ms = ran_ms;
    HuntPhase& phase = m_numbers.phase;
    phase.looked++;
    phase.ran_ms += passed;
    phase.all_looked++;
    phase.all_ran_ms += passed;
    if (shiny){
        m_result = hunt_result(phase, m_option.ODDS);
        m_env.log("Shiny! " + m_result, COLOR_BLUE);
        phase.looked = 0;
        phase.ran_ms = 0;
        phase.shinies++;
        phase.last_shiny = QDateTime::currentMSecsSinceEpoch();
    }
    if (!species.empty()){
        HuntLog::instance().saw(m_hunt.substr(0, m_hunt.find(':')), species, shiny);
    }
    HuntLog::instance().set_phase(m_hunt, phase);
    HuntLog::instance().save(shiny);
    show();

    const uint32_t every = m_option.STATUS_EVERY;
    if (every > 0 && !shiny && m_numbers.run_looked % every == 0){
        //  It counts as the one that comes by the time too.
        m_status.reset_rate_limit();
        send_program_status_notification(m_env, m_status, hunt_sentences(m_numbers));
    }
}

void HuntPace::show(){
    m_numbers.odds = m_option.ODDS;
    m_option.SO_FAR.set(hunt_sentences(m_numbers, true));
    if (m_env.current_stats() != nullptr){
        m_env.current_stats<StatsTracker>().set_note(hunt_note(m_numbers));
    }
    const double pace = looked_per_hour(m_numbers.run_looked, m_numbers.run_ms);
    if (pace > 0){
        TimeLeft::tell_average((int64_t)std::llround(m_numbers.odds * 3600000.0 / pace));
    }
}



namespace{

class Test_HuntPace : public UnitTest{
public:
    Test_HuntPace()
        : UnitTest("AIPlaysAll::HuntPace")
    {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        //  Half of the hunts have a shiny after 5,678 at 1 in 8192.
        if (std::abs(chance_by_now(5678, 8192) - 0.5) > 0.0001 || chance_by_now(0, 8192) != 0){
            return "The chance after 5,678 is " + std::to_string(chance_by_now(5678, 8192));
        }
        if (chance_by_now(1, 1) != 1 || chance_by_now(0, 1) != 0){
            return "The chance at odds of 1 in 1 is wrong.";
        }
        if (looked_per_hour(1, 3600000) != 0 || looked_per_hour(50, 59000) != 0 || looked_per_hour(212, 3600000) != 212){
            return "The Pokemon an hour are wrong.";
        }

        HuntNumbers numbers;
        if (!hunt_note(numbers).empty()){
            return "A hunt that has not begun has a note: " + hunt_note(numbers);
        }
        numbers.run_looked = 424;
        numbers.run_ms = 7200000;
        numbers.phase.looked = 3211;
        numbers.phase.ran_ms = 51600000;
        std::string text = hunt_note(numbers);
        if (text != "212 an hour - 32% chance of a shiny by now, after 3,211 in 14 h 20 min"){
            return "The note is: " + text;
        }
        text = hunt_sentences(numbers);
        if (text !=
            "3,211 looked at without a shiny so far, in 14 h 20 min. By now, 32% of the hunts have a shiny (1 in 8,192). "
            "212 an hour: a shiny every 38 h 38 min on average."
        ){
            return "The sentences are: " + text;
        }
        numbers.phase.shinies = 1;
        numbers.phase.all_looked = 12000;
        numbers.phase.all_ran_ms = 200000000;
        text = hunt_sentences(numbers);
        if (!text.starts_with("3,211 looked at since the last shiny, in 14 h 20 min.") ||
            !text.ends_with(" In all: 12,000 looked at in 55 h 33 min, 1 shiny.")
        ){
            return "The sentences after a shiny are: " + text;
        }
        text = hunt_result(numbers.phase, 8192);
        if (text != "After 3,211 in 14 h 20 min. 32% of the hunts have one by then."){
            return "The result is: " + text;
        }
        numbers.phase.looked = 5000000;
        if (hunt_note(numbers).find("99% chance") == std::string::npos){
            return "A long hunt is sure of a shiny: " + hunt_note(numbers);
        }

        //  The note is on the screen and in no other text, and who reads the
        //  counters back finds only the counters.
        struct Stats : public StatsTracker{
            Stats(){
                m_stats["Encounters"] = 1234;
                m_stats["Shinies"] = 0;
                m_display_order.emplace_back("Encounters");
                m_display_order.emplace_back("Shinies");
            }
        } stats;
        numbers.phase.looked = 3211;
        stats.set_note(hunt_note(numbers));
        const std::string shown = stats.to_str(StatsTracker::DISPLAY_ON_SCREEN);
        if (shown !=
            "Encounters: 1,234 - Shinies: 0 - 212 an hour - 32% chance of a shiny by now, after 3,211 in 14 h 20 min"
        ){
            return "On the screen: " + shown;
        }
        const std::map<std::string, uint64_t> counters = RunStats::parse_counters(shown);
        if (counters != std::map<std::string, uint64_t>{{"Encounters", 1234}, {"Shinies", 0}}){
            return "The note was read as a counter.";
        }
        if (RunStats::shinies_of(counters) != 0){
            return "The note was read as shinies.";
        }
        for (StatsTracker::PrintMode mode : {StatsTracker::SAVE_TO_STATS_FILE, StatsTracker::DUMP}){
            if (stats.to_str(mode) != "Encounters: 1,234 - Shinies: 0"){
                return "Saved or in the log: " + stats.to_str(mode);
            }
        }
        return true;
    }
};

}

void add_tests_HuntPace(UnitTestDatabase& database){
    database.add<Test_HuntPace>();
}


}
}
