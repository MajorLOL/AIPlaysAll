/*  Stats Reset - Overworld
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_StatsResetOverworld_H
#define PokemonAutomation_PokemonSwSh_StatsResetOverworld_H

#include <functional>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/TimeDurationOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "NintendoSwitch/Options/NintendoSwitch_StartInGripMenuOption.h"
#include "Pokemon/Options/Pokemon_IvJudgeOption.h"
#include "Pokemon/Options/Pokemon_NameSelectOption.h"
#include "Pokemon/Pokemon_NatureChecker.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_MarkReader.h"
#include "VideoGames/PokemonSwSh/Options/PokemonSwSh_BallSelectOption.h"
#include "VideoGames/PokemonSwSh/Options/PokemonSwSh_DateToucher.h"
#include "VideoGames/PokemonSwSh/Options/PokemonSwSh_WalkDirection.h"
#include "PokemonSwSh_StatsResetCheck.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;


class StatsResetOverworld_Descriptor : public SingleSwitchProgramDescriptor{
public:
    StatsResetOverworld_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};



class StatsResetOverworld : public SingleSwitchProgramInstance, private ConfigOption::Listener{
public:
    using Descriptor = StatsResetOverworld_Descriptor;
    StatsResetOverworld();
    ~StatsResetOverworld();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    enum class Target{
        ARTICUNO,
        ZAPDOS,
        KELDEO,
        COBALION,
        TERRAKION,
        VIRIZION,
        STRONG_SPAWN,
        ONLY_READ,
    };

    virtual void on_config_value_changed(void* object) override;

    std::string target_slug() const;

    //  Does "actions" until a battle starts and its menu is there. False if none started.
    bool wait_for_battle(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        const std::function<void(ProControllerContext& context)>& actions
    ) const;
    void wait_for_overworld(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        std::chrono::seconds timeout
    ) const;
    void open_menu_app(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        size_t app_index
    ) const;

    //  These make a new Pokemon.
    void enter_and_leave_camp(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const;
    void fly_to_same_place(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    //  Go to the Pokemon until a battle starts. False if none started.
    bool meet(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    //  In the menu of the battle. False only if surely another Pokemon.
    bool is_right_pokemon(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const;

    //  From the start of the game to the battle with the right Pokemon.
    bool find_pokemon(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    bool catch_pokemon(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    //  From the overworld to the last place of the party in the boxes.
    void open_boxes_on_last(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const;
    //  The same, and make sure that it is the right Pokemon and that the judge is shown.
    void open_boxes_on_caught(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const;

    //  The cursor of the boxes must be on the Pokemon. Is it the one to keep?
    StatsMatch check_pokemon(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

private:
    StaticTextOption m_about;

    StartInGripOrGameOption START_LOCATION;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    TimeRollbackHoursOption TIME_ROLLBACK_HOURS;

    OCR::LanguageOCROption LANGUAGE;
    EnumDropdownOption<Target> TARGET;
    StaticTextOption m_about_articuno;
    StaticTextOption m_about_zapdos;
    StaticTextOption m_about_swords;
    StaticTextOption m_about_strong_spawn;
    StaticTextOption m_about_only_read;

    PokemonNameSelectOption STRONG_SPAWN;
    EnumDropdownOption<WalkDirection> WALK_DIRECTION;
    MillisecondsOption WALK_TIME;
    EnumDropdownOption<WalkDirection> RIDE_DIRECTION;
    MillisecondsOption RIDE_TIME;
    BooleanCheckBoxOption GET_ON_BIKE;

    PokemonBallSelectOption BALL_SELECT;

    IVJudgeFilterOption HP;
    IVJudgeFilterOption ATTACK;
    IVJudgeFilterOption DEFENSE;
    IVJudgeFilterOption SPATK;
    IVJudgeFilterOption SPDEF;
    IVJudgeFilterOption SPEED;
    EnumDropdownOption<NatureCheckerFilter> NATURE;
    EnumDropdownOption<MarkFilter> MARK;

    EventNotificationOption NOTIFICATION_PROGRAM_FINISH;
    EventNotificationsOption NOTIFICATIONS;

    SectionDividerOption m_advanced_options;
    BooleanCheckBoxOption AIRPLANE_MODE;
    MillisecondsOption ENTER_CAMP_DELAY;

    //  Which way the cursor of the map had to go the last time.
    size_t m_map_nudge = 0;
};



}
}
}
#endif
