/*  AIPlaysAll Hunt Pace
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  How a shiny hunt goes: the Pokemon an hour, how many since the last shiny
 *  and in how much time, and the chance that a shiny would have come by now.
 *  The same for every hunt that has a HuntPaceOption:
 *
 *    - on the page of the program, in a group of its own;
 *    - behind the counters of the program, so also in the messages to Discord,
 *      in the status under your name there and in the list of the runs
 *      (StatsTracker::set_note());
 *    - if the player wants it: in a status message every so many Pokemon,
 *      next to the one that comes by the time.
 *
 *  The count goes on in the next run (AIPlaysAll_HuntLog.h), until a shiny
 *  comes. The idea was seen in the wishes of players in the Discords of
 *  Pokemon bots; no code of them.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_HuntPace_H
#define PokemonAutomation_AIPlaysAll_HuntPace_H

#include <stdint.h>
#include <string>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/GroupOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "Common/Cpp/Time.h"
#include "AIPlaysAll_HuntLog.h"

namespace PokemonAutomation{

class ProgramEnvironment;
class EventNotificationOption;
class UnitTestDatabase;

namespace AIPlaysAll{


//  What the texts are made of.
struct HuntNumbers{
    HuntPhase phase;            //  since the last shiny
    uint64_t run_looked = 0;    //  this run
    int64_t run_ms = 0;
    uint32_t odds = 8192;       //  1 in ...
};

//  The chance of at least one shiny in "looked" Pokemon, 0 to 1.
double chance_by_now(uint64_t looked, uint32_t odds);
//  Pokemon an hour; 0 while that says nothing yet (under a minute, or fewer
//  than two).
double looked_per_hour(uint64_t looked, int64_t ms);

//  Behind the counters: "212 an hour - 32% chance of a shiny by now, after
//  3,211 in 14 h 20 min". No colon in it: a program that reads the counters
//  back takes "name: number" for one. Empty when nothing was looked at.
std::string hunt_note(const HuntNumbers& numbers);
//  Whole sentences: for a message in English, for the page "translated" into
//  the language of the interface.
std::string hunt_sentences(const HuntNumbers& numbers, bool translated = false);
//  When the shiny is there: "After 3,212 Pokemon in 14 h 21 min. 32% of the
//  hunts have one by then."
std::string hunt_result(const HuntPhase& phase, uint32_t odds);


class HuntPaceOption : public GroupOption{
public:
    HuntPaceOption();

    enum class Count{
        SINCE_LAST_SHINY,
        THIS_RUN,
    };

    SimpleIntegerOption<uint32_t> ODDS;
    EnumDropdownOption<Count> COUNT;
    SimpleIntegerOption<uint32_t> STATUS_EVERY;
    TextEditOption SO_FAR;
};


//  In the program: one for each run, before its first battle or reset.
class HuntPace{
public:
    //  "status": the notification of the program for its status.
    HuntPace(ProgramEnvironment& env, HuntPaceOption& option, EventNotificationOption& status);
    ~HuntPace();
    HuntPace(const HuntPace&) = delete;
    void operator=(const HuntPace&) = delete;

    //  A Pokemon was looked at. Call it before env.update_stats(), which shows
    //  the new note. After a shiny the count starts again at zero; result()
    //  says how the last one went. "species": its slug, when the program knows
    //  it, for the page Goals and Catches.
    void looked(bool shiny, const std::string& species = "");

    //  hunt_result() of the last shiny of this run. Empty: none yet.
    const std::string& result() const{ return m_result; }

private:
    void show();

    ProgramEnvironment& m_env;
    HuntPaceOption& m_option;
    EventNotificationOption& m_status;
    std::string m_hunt;
    std::string m_result;
    HuntNumbers m_numbers;
    WallClock m_start;
    int64_t m_counted_ms = 0;
};


void add_tests_HuntPace(UnitTestDatabase& database);


}
}
#endif
