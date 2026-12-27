/*  Stats Reset
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonLZA_StatsReset_H
#define PokemonAutomation_PokemonLZA_StatsReset_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/TimeDurationOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "NintendoSwitch/Options/NintendoSwitch_StartInGripMenuOption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "Pokemon/Options/Pokemon_IvJudgeOption.h"
#include "VideoGames/PokemonLZA/Options/PokemonLZA_BattleAIOption.h"
#include "VideoGames/PokemonLZA/Options/PokemonLZA_RouteTable.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{

using namespace Pokemon;


class StatsReset_Descriptor : public SingleSwitchProgramDescriptor{
public:
    StatsReset_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};



class StatsReset : public SingleSwitchProgramInstance, public ConfigOption::Listener{
public:
    using Descriptor = StatsReset_Descriptor;
    ~StatsReset();
    StatsReset();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    virtual void enter_portal(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    virtual void run_battle(
        SingleSwitchProgramEnvironment& env,
        ProControllerContext& context,
        bool attempt_move = false,
        bool use_plus_move = false,
        bool use_mega = false
    );
    virtual void run_catch(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    virtual void on_config_value_changed(void* object) override;

    //  AIPlaysAll: Xerneas, Yveltal, Zygarde and Diancie.
    bool is_strong_wild_one() const;
    //  From the backup save to after the fight. True when there may be a catch.
    bool fight_strong_wild_one(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    StartInGripOrGameOption START_LOCATION;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    OCR::LanguageOCROption LANGUAGE;

    enum class GiftPokemon{
        FLOETTE,
        GENESECT,
        MAGEARNA,
        MARSHADOW,
        MELTAN,
        MELMETAL,
        VOLCANION,
        HOOPA,
        XERNEAS,
        YVELTAL,
        ZYGARDE,
        DIANCIE,
    };
    EnumDropdownOption<GiftPokemon> POKEMON;

    StaticTextOption STRONG_WILD_ONE_NOTES;
    RouteTable ROUTE;
    MillisecondsOption FIGHT_TIME_LIMIT;
    SimpleIntegerOption<uint8_t> MISSES_BEFORE_BALL;

    SimpleIntegerOption<int8_t> RIGHT_SCROLLS;
    MillisecondsOption SCROLL_HOLD;
    MillisecondsOption SCROLL_RELEASE;
    MillisecondsOption POST_THROW_WAIT;

    SimpleIntegerOption<int8_t> DOWN_SCROLLS;

    BattleAIOption BATTLE_AI;

    IVJudgeFilterOption HP;
    IVJudgeFilterOption ATTACK;
    IVJudgeFilterOption DEFENSE;
    IVJudgeFilterOption SPATK;
    IVJudgeFilterOption SPDEF;
    IVJudgeFilterOption SPEED;

    EventNotificationOption NOTIFICATION_PROGRAM_FINISH;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
