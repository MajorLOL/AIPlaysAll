/*  Shiny Hunt - Mass Outbreak
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Knock out the Pokemon of a mass outbreak with Let's Go. Your Pokemon refuses
 *  to fight a shiny one.
 */

#ifndef PokemonAutomation_PokemonSV_ShinyHuntMassOutbreak_H
#define PokemonAutomation_PokemonSV_ShinyHuntMassOutbreak_H

#include <string>
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/TimeDurationOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "VideoGames/PokemonSV/Options/PokemonSV_EncounterBotCommon.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

class OverworldSensors;
class LetsGoEncounterBotTracker;


//  What the program does with the number of Pokemon that it knocked out.
class OutbreakProgress{
public:
    //  0 disables a limit.
    OutbreakProgress(uint32_t max_kills, uint32_t max_minutes_without_kill)
        : m_max_kills(max_kills)
        , m_max_minutes_without_kill(max_minutes_without_kill)
    {}

    //  Empty if it should go on. Otherwise the reason to stop.
    std::string reason_to_stop(uint64_t kills, WallDuration since_last_kill) const;

    //  Something to tell when the number of knockouts goes from the first to the
    //  second number. Empty if there is nothing.
    static std::string milestone(uint64_t kills_before, uint64_t kills);

private:
    uint32_t m_max_kills;
    uint32_t m_max_minutes_without_kill;
};


//  How far the rounds go. The program cannot see where it stands, and a battle
//  halfway a round moves the place where the rounds start. So if a whole circle
//  of rounds knocks out nothing, the next circle goes further.
class OutbreakReach{
public:
    //  One round in every direction.
    static constexpr size_t ROUNDS_PER_CIRCLE = 6;

    //  1, 1.5 or 2 times the time of the option.
    double factor() const{ return 1.0 + 0.5 * (double)m_step; }

    //  Returns true if the distance changed.
    bool add_round(bool knocked_out_something);

private:
    size_t m_step = 0;
    size_t m_rounds_without_kill = 0;
};


class ShinyHuntMassOutbreak_Descriptor : public SingleSwitchProgramDescriptor{
public:
    ShinyHuntMassOutbreak_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class ShinyHuntMassOutbreak : public SingleSwitchProgramInstance{
public:
    using Descriptor = ShinyHuntMassOutbreak_Descriptor;

    ShinyHuntMassOutbreak();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    //  Rounds without end. Returns once the outbreak is over.
    void run_rounds(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        OverworldSensors& sensors, LetsGoEncounterBotTracker& tracker
    );

    //  Out and back in one direction.
    void run_round(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        LetsGoEncounterBotTracker& tracker
    );


private:
    StaticTextOption INSTRUCTIONS;

    OCR::LanguageOCROption LANGUAGE;

    MillisecondsOption WALK_TIME;
    SimpleIntegerOption<uint32_t> MAX_KILLS;
    SimpleIntegerOption<uint32_t> MINUTES_WITHOUT_KILL;
    SimpleIntegerOption<uint8_t> AUTO_HEAL_PERCENT;

    EncounterBotCommonOptions ENCOUNTER_BOT_OPTIONS;

    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;


private:
    //  State of the run.
    WallClock m_start;
    uint64_t m_reported_kills;
    OutbreakReach m_reach;
    bool m_pending_save;
    size_t m_failures;          //  In a row.
};



void add_tests_ShinyHuntMassOutbreak(UnitTestDatabase& database);


}
}
}
#endif
