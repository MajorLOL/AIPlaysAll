/*  Overworld Shiny RNG
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: calculates when a fixed spawn will be shiny, and walks to it at that moment.
 */

#ifndef PokemonAutomation_PokemonSwSh_OverworldShinyRNG_H
#define PokemonAutomation_PokemonSwSh_OverworldShinyRNG_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/Options/TimeDurationOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "NintendoSwitch/Options/NintendoSwitch_StartInGripMenuOption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "Pokemon/Options/Pokemon_EncounterBotOptions.h"
#include "Pokemon/Options/Pokemon_IvJudgeOption.h"
#include "Pokemon/Pokemon_NatureChecker.h"
#include "VideoGames/PokemonSwSh/Options/PokemonSwSh_DateToucher.h"
#include "VideoGames/PokemonSwSh/Options/PokemonSwSh_EncounterBotCommon.h"
#include "PokemonSwSh_OverworldRNG.h"
#include "PokemonSwSh_OverworldRNGOptions.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;


class OverworldShinyRNG_Descriptor : public SingleSwitchProgramDescriptor{
public:
    OverworldShinyRNG_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class OverworldShinyRNG : public SingleSwitchProgramInstance{
public:
    using Descriptor = OverworldShinyRNG_Descriptor;
    OverworldShinyRNG();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    enum class Direction{
        UP,
        UP_RIGHT,
        RIGHT,
        DOWN_RIGHT,
        DOWN,
        DOWN_LEFT,
        LEFT,
        UP_LEFT,
    };

    void return_to_overworld(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const;
    void open_party(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const;

    //  All of these start and end in the party menu.
    Xoroshiro128PlusState find_state_after_start(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const;
    size_t count_npcs(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        Xoroshiro128Plus& rng, std::optional<size_t> expected
    ) const;
    std::optional<OverworldPokemon> advance_to_target(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        Xoroshiro128Plus& rng, const FixedSpawnSearch& search, const OverworldTargetFilter& filter
    ) const;

    //  Returns true if a battle started.
    bool walk_to_spawn(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const;

    //  AIPlaysAll: what the player wants, and how far that is on average.
    OverworldTargetFilter target_filter() const;
    void log_estimate(
        SingleSwitchProgramEnvironment& env,
        const FixedSpawnSearch& search, const OverworldTargetFilter& filter
    ) const;

private:
    StaticTextOption m_about;

    StartInGripOrGameOption START_LOCATION;
    StringOption SHINY_VALUES;
    EnumDropdownOption<FixedSpawnType> SPAWN;
    EnumDropdownOption<OverworldWeather> WEATHER;
    BooleanCheckBoxOption SHINY_CHARM;
    BooleanCheckBoxOption MARK_CHARM;
    EnumDropdownOption<Direction> WALK_DIRECTION;
    MillisecondsOption WALK_TIME;
    BooleanCheckBoxOption SHINY_NEEDED;
    EnumDropdownOption<NatureCheckerFilter> NATURE;
    StaticTextOption IV_TEXT;
    IVJudgeFilterOption IV_HP;
    IVJudgeFilterOption IV_ATK;
    IVJudgeFilterOption IV_DEF;
    IVJudgeFilterOption IV_SPATK;
    IVJudgeFilterOption IV_SPDEF;
    IVJudgeFilterOption IV_SPEED;
    EnumDropdownOption<OverworldMarkFilter> MARK;
    IntegerEnumDropdownOption PERSONALITY_MARK;
    SimpleIntegerOption<uint32_t> MAX_ADVANCES;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    TimeRollbackHoursOption TIME_ROLLBACK_HOURS;

    EncounterBotLanguage LANGUAGE;
    EncounterBotCommonOptions ENCOUNTER_BOT_OPTIONS;
    EventNotificationsOption NOTIFICATIONS;

    SectionDividerOption m_advanced_options;
    BooleanCheckBoxOption HOLD_DIRECTION;
    SimpleIntegerOption<uint8_t> MAX_NPCS;
    SimpleIntegerOption<uint16_t> EXTRA_ADVANCES;
    SimpleIntegerOption<uint16_t> MAX_ADVANCES_AFTER_START;
    MillisecondsOption ADVANCE_PRESS_DURATION;
    MillisecondsOption ADVANCE_RELEASE_DURATION;
    BooleanCheckBoxOption SAVE_SCREENSHOTS;
    BooleanCheckBoxOption LOG_VALUES;
};




}
}
}
#endif
