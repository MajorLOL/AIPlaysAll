/*  PokemonSwSh AutoStory
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Plays the story of Sword and Shield from a new game to the Champion and the
 *  credits. The checkpoints through the fifth badge and how they are played come
 *  from GamePilot
 *  (https://github.com/dayfine/GamePilot, MIT, Copyright (c) 2026 dayfine).
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_AutoStory_H
#define PokemonAutomation_PokemonSwSh_AutoStory_H

#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "Pokemon/AutoStory/Types/Pokemon_StoryCheckpoint.h"
#include "Pokemon/AutoStory/Options/Pokemon_StoryRangeOptions.h"
#include "PokemonSwSh_AutoStoryNewGame.h"
#include "PokemonSwSh_AutoStoryPlan.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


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

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    //  May the programs page press Start again after an error?
    void tell_restart(bool saved) const;

    Pokemon::StoryRangeOptions RANGE;
    StaticTextOption OWN_PARTS;
    EnumDropdownOption<StoryStrongThree> STRONG_THREE;
    EnumDropdownOption<StoryLanguage> GAME_LANGUAGE;
    SimpleIntegerOption<uint8_t> PLAYER_LOOK;
    StringOption PLAYER_NAME;
    SimpleIntegerOption<uint8_t> ATTEMPTS_PER_CHECKPOINT;
    BooleanCheckBoxOption LOAD_SAVE_FIRST;
    BooleanCheckBoxOption RESTART_AFTER_ERROR;
    BooleanCheckBoxOption AI_RESCUE;
    FloatingPointOption RESCUE_MAX_COST;
    SimpleIntegerOption<uint16_t> RESCUE_MINUTES;
    SimpleIntegerOption<uint16_t> RESCUE_COUNT;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationsOption NOTIFICATIONS;
};


//  What the AI is asked when a checkpoint keeps failing.
std::string story_rescue_goal(
    const Pokemon::StoryCheckpoint& checkpoint, const std::string& failure, uint16_t minutes
);



}
}
}
#endif
