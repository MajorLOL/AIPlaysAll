/*  Tera Host Roll
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "PokemonSV_TeraHostRoll.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


TeraHostRoll::Action TeraHostRoll::next_action() const{
    if (!m_skip_needed){
        return Action::CHECK_RAID;
    }
    //  Going offline takes a restart. The Tera programs that skip days all run
    //  offline; it was never tried what a day skip does to a connected game.
    if (m_online || m_skips_since_restart >= SKIPS_PER_RESTART){
        return Action::SAVE_AND_RESTART;
    }
    return Action::SKIP_DAY;
}
void TeraHostRoll::on_raid_played(bool online){
    m_skip_needed = true;
    m_online = online;
}
void TeraHostRoll::on_restart(WallClock now, bool raid_is_back){
    m_online = false;
    m_skips_since_restart = 0;
    m_last_restart = now;
    if (raid_is_back){
        m_skip_needed = false;
    }
}
void TeraHostRoll::on_day_skipped(WallClock now){
    m_skips_since_restart++;
    m_skip_needed = m_last_restart != WallClock::min() && now < m_last_restart + FRESH_START;
}
bool TeraHostRoll::on_raid_checked(RaidCheck result, bool only_events){
    m_skip_needed = result != RaidCheck::CHOSEN;
    if (result != RaidCheck::NO_RAID){
        m_days_without_raid = 0;
        return true;
    }
    m_days_without_raid++;
    return m_days_without_raid <= (only_events ? MAX_DAYS_WITHOUT_EVENT_RAID : MAX_DAYS_WITHOUT_RAID);
}



namespace{

class Test_TeraHostRoll : public UnitTest{
public:
    Test_TeraHostRoll()
        : UnitTest("PokemonSV::TeraHostRoll")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Action = TeraHostRoll::Action;
        using Check = TeraHostRoll::RaidCheck;
        const WallClock START = current_time();
        const WallClock LATER = START + std::chrono::minutes(10);

        TeraHostRoll roll;

        //  The first raid is the one that the user stands in front of.
        if (roll.next_action() != Action::CHECK_RAID){
            return "Wrong action 1";
        }
        roll.on_raid_checked(Check::REFUSED, false);
        if (roll.next_action() != Action::SKIP_DAY){
            return "Wrong action 2";
        }
        roll.on_day_skipped(START);
        if (roll.next_action() != Action::CHECK_RAID){
            return "Wrong action 3";
        }
        roll.on_raid_checked(Check::CHOSEN, false);

        //  An error before the end of the raid: the save has the same raid.
        roll.on_restart(START, true);
        if (roll.next_action() != Action::CHECK_RAID){
            return "Wrong action 4";
        }
        roll.on_raid_checked(Check::CHOSEN, false);

        //  Played offline: a new day at once.
        roll.on_raid_played(false);
        if (roll.next_action() != Action::SKIP_DAY){
            return "Wrong action 5";
        }
        roll.on_day_skipped(LATER);
        if (roll.next_action() != Action::CHECK_RAID){
            return "Wrong action 6";
        }
        roll.on_raid_checked(Check::CHOSEN, false);

        //  Played online: go offline first, and the first skip after that counts
        //  only once the game has run for a while.
        roll.on_raid_played(true);
        if (roll.next_action() != Action::SAVE_AND_RESTART){
            return "Wrong action 7";
        }
        roll.on_restart(LATER, false);
        if (roll.next_action() != Action::SKIP_DAY){
            return "Wrong action 8";
        }
        roll.on_day_skipped(LATER + std::chrono::seconds(12));
        if (roll.next_action() != Action::SKIP_DAY){
            return "Wrong action 9";
        }
        roll.on_day_skipped(LATER + std::chrono::seconds(24));
        if (roll.next_action() != Action::CHECK_RAID){
            return "Wrong action 10";
        }
        return true;
    }
};

class Test_TeraHostRollLimits : public UnitTest{
public:
    Test_TeraHostRollLimits()
        : UnitTest("PokemonSV::TeraHostRoll - limits")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Action = TeraHostRoll::Action;
        using Check = TeraHostRoll::RaidCheck;
        const WallClock NOW = current_time();

        //  Refused raids may go on for ever, with a restart now and then.
        {
            TeraHostRoll roll;
            size_t restarts = 0;
            size_t skips = 0;
            for (size_t c = 0; c < 1000; c++){
                switch (roll.next_action()){
                case Action::SAVE_AND_RESTART:
                    restarts++;
                    roll.on_restart(WallClock::min(), false);
                    break;
                case Action::SKIP_DAY:
                    skips++;
                    roll.on_day_skipped(NOW);
                    break;
                case Action::CHECK_RAID:
                    if (!roll.on_raid_checked(Check::REFUSED, false)){
                        return "Stopped although there were raids.";
                    }
                }
            }
            if (restarts != (skips - 1) / TeraHostRoll::SKIPS_PER_RESTART){
                return "Wrong number of restarts.";
            }
        }

        //  An empty den for too long is an error.
        for (bool only_events : {false, true}){
            TeraHostRoll roll;
            uint32_t days = 1;
            while (roll.on_raid_checked(Check::NO_RAID, only_events)){
                days++;
                if (days > 1000){
                    return "Never stops at an empty den.";
                }
            }
            uint32_t limit = only_events
                ? TeraHostRoll::MAX_DAYS_WITHOUT_EVENT_RAID
                : TeraHostRoll::MAX_DAYS_WITHOUT_RAID;
            if (days != limit + 1){
                return "Wrong number of days without a raid.";
            }
        }
        return true;
    }
};

}

void add_tests_TeraHostRoll(UnitTestDatabase& database){
    database.add<Test_TeraHostRoll>();
    database.add<Test_TeraHostRollLimits>();
}


}
}
}
