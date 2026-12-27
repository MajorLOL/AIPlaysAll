/*  Poke Radar Chain
 *
 *  From: AIPlaysAll
 *
 *  Uses the Poke Radar in tall grass, walks into the patches that shake, and keeps the chain of
 *  the same Pokemon going until a patch sparkles: the shiny one.
 *
 *  The time per step and moving with the D-pad while holding B are ported from
 *  dayfine/GamePilot (MIT): wall_lock.ml.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_PokeRadarChain_H
#define PokemonAutomation_PokemonBDSP_PokeRadarChain_H

#include <stdint.h>
#include <string>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/TimeDurationOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "CommonTools/Options/StringSelectOption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonBDSP/Options/PokemonBDSP_ShortcutDirection.h"
#include "VideoGames/PokemonSwSh/Options/PokemonSwSh_BallSelectOption.h"
#include "PokemonBDSP_RadarPlan.h"

namespace PokemonAutomation{
    struct VideoSnapshot;
namespace NintendoSwitch{
namespace PokemonBDSP{


class PokeRadarChain_Descriptor : public SingleSwitchProgramDescriptor{
public:
    PokeRadarChain_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class PokeRadarChain : public SingleSwitchProgramInstance, public ConfigOption::Listener{
public:
    using Descriptor = PokeRadarChain_Descriptor;
    ~PokeRadarChain();
    PokeRadarChain();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    virtual void on_config_value_changed(void* object) override;

    enum class Species{
        FirstMet,
        Chosen,
    };
    enum class Battle{
        FirstMove,
        Catch,
    };
    enum class AtSparkle{
        StopInBattle,
        CheckBattle,
        StopBefore,
    };
    enum class AtLength{
        KeepLooking,
        KeepBattling,
        Stop,
    };

    enum class Event{
        Nothing,
        Battle,     //  A battle is starting.
        Menu,       //  A battle that began unseen.
        Message,    //  A dialogue box in the overworld.
    };

    //  What is known during one run.
    struct Chain;

    //  Returns Nothing if the radar was used.
    Event use_radar(SingleSwitchProgramEnvironment& env, ProControllerContext& context, Chain& chain);

    //  Stand still and look for patches. Returns Nothing if chain.reading is filled in.
    Event film(SingleSwitchProgramEnvironment& env, ProControllerContext& context, Chain& chain);

    //  The game walks faster or slower than expected.
    void learn_step_time(SingleSwitchProgramEnvironment& env, Chain& chain, TileOffset walked);

    //  Update where in the grass the player is.
    void find_place(SingleSwitchProgramEnvironment& env, Chain& chain, const VideoSnapshot& screen);

    //  Walk, and then wait for up to "wait" to see what happens.
    Event walk(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context, Chain& chain,
        const WalkRoute& route, Milliseconds wait
    );
    Event walk_to_patch(SingleSwitchProgramEnvironment& env, ProControllerContext& context, Chain& chain);

    //  Walk enough steps to charge the radar.
    void charge(SingleSwitchProgramEnvironment& env, ProControllerContext& context, Chain& chain);

    //  A dialogue box came up while walking: most likely, the Repel wore off.
    void handle_message(SingleSwitchProgramEnvironment& env, ProControllerContext& context, Chain& chain);

    //  "patch" is null if this battle did not start in a patch.
    void handle_battle(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context, Chain& chain,
        Event event, const RadarPatch* patch
    );
    void catch_pokemon(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    void finish_battle(SingleSwitchProgramEnvironment& env, ProControllerContext& context, bool attack);
    void run_away(SingleSwitchProgramEnvironment& env, ProControllerContext& context, Chain& chain);

    void break_chain(SingleSwitchProgramEnvironment& env, Chain& chain, const std::string& reason);

    void save_pictures(SingleSwitchProgramEnvironment& env, Chain& chain);

private:
    StaticTextOption HOW_TO;

    OCR::LanguageOCROption LANGUAGE;
    EnumDropdownOption<Species> SPECIES;
    StringSelectOption CHOSEN_SPECIES;

    ShortcutDirectionOption RADAR_DIRECTION;
    SimpleIntegerOption<uint8_t> GRASS_LEFT;
    SimpleIntegerOption<uint8_t> GRASS_RIGHT;
    SimpleIntegerOption<uint8_t> GRASS_UP;
    SimpleIntegerOption<uint8_t> GRASS_DOWN;
    SimpleIntegerOption<uint8_t> SMALLEST_DISTANCE;

    EnumDropdownOption<Battle> BATTLE;
    PokemonSwSh::PokemonBallSelectOption BALL_SELECT;
    BooleanCheckBoxOption USE_REPEL;

    EnumDropdownOption<AtSparkle> AT_SPARKLE;
    SimpleIntegerOption<uint16_t> CHAIN_LENGTH;
    EnumDropdownOption<AtLength> AT_LENGTH;

    BooleanCheckBoxOption USE_SOUND_DETECTION;
    BooleanCheckBoxOption VIDEO_ON_SHINY;
    BooleanCheckBoxOption SAVE_PICTURES;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationOption NOTIFICATION_NONSHINY;
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationOption NOTIFICATION_SPARKLE;
    EventNotificationsOption NOTIFICATIONS;

    StaticTextOption m_advanced_options;
    MillisecondsOption START_DELAY;
    MillisecondsOption TIME_ACROSS;
    MillisecondsOption TIME_UP_DOWN;
};


}
}
}
#endif
