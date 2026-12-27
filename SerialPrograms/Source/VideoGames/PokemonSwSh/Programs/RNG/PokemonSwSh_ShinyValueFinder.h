/*  Shiny Value Finder
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: finds the number of a save that decides which Pokemon are shiny in it.
 */

#ifndef PokemonAutomation_PokemonSwSh_ShinyValueFinder_H
#define PokemonAutomation_PokemonSwSh_ShinyValueFinder_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/Options/NintendoSwitch_StartInGripMenuOption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "Pokemon/Options/Pokemon_IvJudgeOption.h"
#include "Pokemon/Pokemon_NatureChecker.h"
#include "PokemonSwSh_OverworldRNG.h"
#include "PokemonSwSh_OverworldRNGOptions.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;


class ShinyValueFinder_Descriptor : public SingleSwitchProgramDescriptor{
public:
    ShinyValueFinder_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class ShinyValueFinder : public SingleSwitchProgramInstance{
public:
    using Descriptor = ShinyValueFinder_Descriptor;
    ShinyValueFinder();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    enum class Source{
        NEW_SHINY,
        SAME_SHINY,
        TRAINER_IDS,
    };
    enum class Found{
        BY_RESETTING,
        OTHER,
    };
    enum class Gender{
        MALE,
        FEMALE,
        UNKNOWN,
    };
    enum class Ability{
        FIRST,
        SECOND,
        UNKNOWN,
    };

    ObservedShiny read_options(SingleSwitchProgramEnvironment& env) const;
    std::vector<uint16_t> find_from_shiny(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

private:
    StaticTextOption m_about;

    StartInGripOrGameOption START_LOCATION;
    EnumDropdownOption<Source> SOURCE;

    SectionDividerOption m_shiny;
    EnumDropdownOption<Found> FOUND;
    EnumDropdownOption<FixedSpawnType> SPAWN;
    EnumDropdownOption<NatureCheckerFilter> NATURE;
    EnumDropdownOption<Gender> GENDER;
    EnumDropdownOption<Ability> ABILITY;
    IVJudgeFilterOption IV_HP;
    IVJudgeFilterOption IV_ATK;
    IVJudgeFilterOption IV_DEF;
    IVJudgeFilterOption IV_SPATK;
    IVJudgeFilterOption IV_SPDEF;
    IVJudgeFilterOption IV_SPEED;
    StringOption EXACT_IVS;
    StringOption EARLIER_VALUES;

    SectionDividerOption m_ids;
    SimpleIntegerOption<uint32_t> TRAINER_ID;
    SimpleIntegerOption<uint32_t> SECRET_ID;

    SectionDividerOption m_result;
    StringOption SHINY_VALUES;
    StringOption STATE;

    EventNotificationsOption NOTIFICATIONS;

    SectionDividerOption m_advanced_options;
    BooleanCheckBoxOption SAVE_SCREENSHOTS;
    BooleanCheckBoxOption LOG_VALUES;
};




}
}
}
#endif
