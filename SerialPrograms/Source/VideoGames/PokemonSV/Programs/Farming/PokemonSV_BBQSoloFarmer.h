/*  BBQ Solo Farmer
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonSV_BBQSoloFarmer_H
#define PokemonAutomation_PokemonSV_BBQSoloFarmer_H

#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "VideoGames/PokemonSV/Options/PokemonSV_BBQOption.h"
#include "PokemonSV_BlueberryQuestPlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

class BBQSoloFarmer_Descriptor : public SingleSwitchProgramDescriptor{
public:
    BBQSoloFarmer_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class BBQSoloFarmer : public SingleSwitchProgramInstance{
public:
    using Descriptor = BBQSoloFarmer_Descriptor;
    BBQSoloFarmer();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    //  AIPlaysAll: how far the run is, so that a restart of the game can go back to
    //  what was saved.
    struct Progress{
        uint64_t completed_quests = 0;
        uint8_t eggs_hatched = 0;
    };

    //  AIPlaysAll: this was the body of the loop in program().
    void run_quests(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    void on_quest_failed(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        BBQuests quest, BlueberryQuestOrder order
    );
    void save(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

private:
    BBQOption BBQ_OPTIONS;

    //  AIPlaysAll: for long runs. The defaults do what the program always did.
    EnumDropdownOption<FailedQuestAction> FAILED_QUESTS;
    EnumDropdownOption<BlueberryQuestOrder> QUEST_ORDER;
    BooleanCheckBoxOption RESTART_ON_ERROR;

    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;

    Progress m_progress;
    Progress m_saved_progress;
    uint64_t m_total_completed = 0;     //  Is never put back by a restart.
    uint64_t m_quests_since_time_fix = 0;
    BBQuests m_current_quest = BBQuests::UnableToDetect;
    SkippedBlueberryQuests m_skipped_quests;
};

}
}
}
#endif
