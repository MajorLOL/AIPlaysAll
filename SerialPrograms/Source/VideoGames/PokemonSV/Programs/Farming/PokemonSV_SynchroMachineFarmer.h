/*  Synchro Machine Farmer
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Use the Synchro Machine of The Indigo Disk over and over: for the BP that
 *  Synclaire gives for it, or for the materials and the experience of the wild
 *  Pokemon that your Pokemon knocks out meanwhile.
 */

#ifndef PokemonAutomation_PokemonSV_SynchroMachineFarmer_H
#define PokemonAutomation_PokemonSV_SynchroMachineFarmer_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


class SynchroMachineFarmer_Descriptor : public SingleSwitchProgramDescriptor{
public:
    SynchroMachineFarmer_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class SynchroMachineFarmer : public SingleSwitchProgramInstance, public ConfigOption::Listener{
public:
    using Descriptor = SynchroMachineFarmer_Descriptor;

    ~SynchroMachineFarmer();
    SynchroMachineFarmer();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    virtual void on_config_value_changed(void* object) override;

    //  The time limit or the BP limit is reached.
    bool is_done(const SynchroMachineFarmer_Descriptor::Stats& stats) const;

    //  From anywhere in this program back to the trainer, who can walk.
    //  This quits the synchronization and closes dialogs.
    void go_to_overworld(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    //  From the overworld. Returns once your Pokemon is under control.
    void start_synchro(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    //  Talk to Synclaire. Returns false if she gave no BP.
    bool collect_BP(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    //  One round of each of the two things that the program can farm.
    void run_BP_round(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    void run_materials_round(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    void save_and_reset(SingleSwitchProgramEnvironment& env, ProControllerContext& context);


private:
    StaticTextOption INSTRUCTIONS_BP;
    StaticTextOption INSTRUCTIONS_MATERIALS;

    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    enum class Goal{
        BP,
        MATERIALS,
    };
    EnumDropdownOption<Goal> GOAL;

    SimpleIntegerOption<uint32_t> TIME_LIMIT_MINUTES;
    SimpleIntegerOption<uint32_t> BP_LIMIT;
    SimpleIntegerOption<uint16_t> SYNCS_PER_TALK;

    enum class Movement{
        SMALL_CIRCLES,
        LARGE_CIRCLES,
        BACK_AND_FORTH,
    };
    EnumDropdownOption<Movement> MOVEMENT;
    SimpleIntegerOption<uint16_t> MINUTES_PER_SYNC;
    SimpleIntegerOption<uint8_t> AUTO_HEAL_PERCENT;

    SimpleIntegerOption<uint16_t> SAVE_RESET_MINUTES;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;


private:
    //  State of the run.
    WallClock m_start;
    WallClock m_last_reset;
    bool m_synced_before;           //  At least one synchronization worked.
    int m_last_BP;                  //  BP after the last talk. -1 if not known.
    bool m_lost_progress;           //  The game went on from an older save.
    size_t m_talks_without_BP;      //  In a row.
    size_t m_short_syncs;           //  In a row.
};


}
}
}
#endif
