/*  Pokemon LGPE AutoStory
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Plays the story of Let's Go, Pikachu! and Let's Go, Eevee! from a new game
 *  through Misty, the S.S. Anne and Lt. Surge.
 *
 */

#ifndef PokemonAutomation_PokemonLGPE_AutoStory_H
#define PokemonAutomation_PokemonLGPE_AutoStory_H

#include <stdint.h>
#include <memory>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "Pokemon/AutoStory/Options/Pokemon_StoryRangeOptions.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{


//  In the order of the list of a new game.
enum class StoryLanguage{
    ENGLISH,
    SPANISH,
    FRENCH,
    GERMAN,
    ITALIAN,
    JAPANESE,
    KOREAN,
    CHINESE_SIMPLIFIED,
    CHINESE_TRADITIONAL,
};


class AutoStory_Descriptor : public SingleSwitchProgramDescriptor{
public:
    AutoStory_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class AutoStory : public SingleSwitchProgramInstance{
public:
    using Descriptor = AutoStory_Descriptor;
    AutoStory();

    virtual void program(SingleSwitchProgramEnvironment& env, CancellableScope& scope) override;

private:
    //  May the programs page press Start again after an error?
    void tell_restart(bool saved) const;

    Pokemon::StoryRangeOptions RANGE;
    StaticTextOption CONTROLLER;
    EnumDropdownOption<StoryLanguage> GAME_LANGUAGE;
    StringOption PLAYER_NAME;
    StringOption RIVAL_NAME;
    SimpleIntegerOption<uint8_t> ATTEMPTS_PER_CHECKPOINT;
    BooleanCheckBoxOption LOAD_SAVE_FIRST;
    BooleanCheckBoxOption RESTART_AFTER_ERROR;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
}
#endif
