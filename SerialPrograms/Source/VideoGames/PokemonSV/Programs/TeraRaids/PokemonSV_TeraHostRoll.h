/*  Tera Host Roll
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: keeps track of what the host of the Tera Multi-Farmer must do to
 *  get a new raid in its den: check the raid that is there, skip a day, or save
 *  and restart the game first. No console is needed here: it only decides.
 *
 */

#ifndef PokemonAutomation_PokemonSV_TeraHostRoll_H
#define PokemonAutomation_PokemonSV_TeraHostRoll_H

#include <cstdint>
#include "Common/Cpp/Time.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSV{


class TeraHostRoll{
public:
    enum class Action{
        SAVE_AND_RESTART,   //  Save, restart the game, then ask again.
        SKIP_DAY,           //  Move the date by one day, then ask again.
        CHECK_RAID,         //  Look at the raid in the den.
    };

    //  Day skips in one session of the game. After more than this the framerate
    //  drops. Same number as the default of the Tera Roller.
    static constexpr uint32_t SKIPS_PER_RESTART = 20;

    //  A day skip right after the game started may do nothing (see Tera Roller).
    static constexpr std::chrono::seconds FRESH_START = std::chrono::seconds(20);

    //  Day skips in a row without any raid in the den. A den is empty on some
    //  days, but not on this many. When only event raids count, most days have none.
    static constexpr uint32_t MAX_DAYS_WITHOUT_RAID = 25;
    static constexpr uint32_t MAX_DAYS_WITHOUT_EVENT_RAID = 150;

public:
    //  What to do now, to get to a raid that can be hosted.
    Action next_action() const;

    //  The raid was played, won or lost: this one is not hosted again.
    //  "online": the game is connected to the internet now.
    void on_raid_played(bool online);

    //  The game was restarted. Without a save after the last raid
    //  ("raid_is_back") the raid of before that raid stands there again.
    void on_restart(WallClock now, bool raid_is_back);

    void on_day_skipped(WallClock now);

    //  The raid in the den was checked. Returns false if there were so many days
    //  without a raid that something is wrong.
    enum class RaidCheck{
        NO_RAID,
        REFUSED,
        CHOSEN,
    };
    bool on_raid_checked(RaidCheck result, bool only_events);

    uint32_t days_without_raid() const{ return m_days_without_raid; }

private:
    bool m_skip_needed = false;     //  The raid that is there now won't do.
    bool m_online = false;
    uint32_t m_skips_since_restart = 0;
    uint32_t m_days_without_raid = 0;
    WallClock m_last_restart = WallClock::min();
};


void add_tests_TeraHostRoll(UnitTestDatabase& database);


}
}
}
#endif
