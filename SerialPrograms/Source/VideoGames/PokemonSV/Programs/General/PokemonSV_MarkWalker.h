/*  Mark Walker
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Walk for the two marks that only take patience: the Partner Mark (walk with
 *  Pokemon that like you) and the Itemfinder Mark (let your Pokemon pick up
 *  items with Let's Go).
 */

#ifndef PokemonAutomation_PokemonSV_MarkWalker_H
#define PokemonAutomation_PokemonSV_MarkWalker_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSV{


class MarkWalker_Descriptor : public SingleSwitchProgramDescriptor{
public:
    MarkWalker_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class MarkWalker : public SingleSwitchProgramInstance, public ConfigOption::Listener{
public:
    using Descriptor = MarkWalker_Descriptor;

    ~MarkWalker();
    MarkWalker();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    virtual void on_config_value_changed(void* object) override;

    //  The time limit is reached.
    bool is_done() const;

    //  From anywhere in this program back to the overworld. This runs away from
    //  battles and closes dialogs.
    void go_to_overworld(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    void save_if_wanted(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    //  Fly to the closest Pokemon Center. This runs away from battles.
    void fly_back(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    //  One round of each of the two marks.
    void walk_circles(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    void find_items(SingleSwitchProgramEnvironment& env, ProControllerContext& context);


private:
    StaticTextOption INSTRUCTIONS_PARTNER;
    StaticTextOption INSTRUCTIONS_ITEMFINDER;

    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    enum class Mark{
        PARTNER,
        ITEMFINDER,
    };
    EnumDropdownOption<Mark> MARK;

    SimpleIntegerOption<uint32_t> TIME_LIMIT_MINUTES;

    SimpleIntegerOption<uint16_t> WALK_SECONDS;
    SimpleIntegerOption<uint16_t> FIRST_DIRECTION;
    SimpleIntegerOption<uint8_t> DIRECTIONS;
    SimpleIntegerOption<uint8_t> AUTO_HEAL_PERCENT;

    SimpleIntegerOption<uint16_t> SAVE_MINUTES;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;


private:
    //  State of the run.
    WallClock m_start;
    WallClock m_last_save;
    WallDuration m_walked;      //  In circles.
    size_t m_round;             //  Rounds for items.
    bool m_heal;                //  Your first Pokemon has little HP left.
};


void add_tests_MarkWalker(UnitTestDatabase& database);


}
}
}
#endif
