/*  BDSP AutoStory
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Plays the story of Pokemon Brilliant Diamond and Shining Pearl by itself,
 *  checkpoint by checkpoint, with a save after each one. The checkpoints up
 *  to Floaroma Town and everything that walks, talks and fights in them are
 *  dayfine's (CREDITS.md); this file is the program around them. See
 *  docs/BDSP-AUTOSTORY.md.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_AutoStory_H
#define PokemonAutomation_PokemonBDSP_AutoStory_H

#include <memory>
#include <string>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "Pokemon/AutoStory/Options/Pokemon_StoryRangeOptions.h"
#include "PokemonBDSP/Options/PokemonBDSP_PlayerModelOption.h"
#include "PokemonBDSP_AutoStoryCheckpoint.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


class BDSPAutoStory_Descriptor : public SingleSwitchProgramDescriptor{
public:
    BDSPAutoStory_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class BDSPAutoStory : public SingleSwitchProgramInstance{
public:
    using Descriptor = BDSPAutoStory_Descriptor;
    BDSPAutoStory();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    //  May the programs page press Start again after an error?
    void tell_restart(bool saved) const;

    Pokemon::StoryRangeOptions RANGE;
    EnumDropdownOption<Language> GAME_LANGUAGE;
    PlayerModelOption PLAYER_LOOK;
    StringOption PLAYER_NAME;
    EnumDropdownOption<StarterChoice> STARTER;
    BooleanCheckBoxOption STOP_FOR_STARTER_RNG;
    SimpleIntegerOption<uint8_t> ATTEMPTS_PER_CHECKPOINT;
    BooleanCheckBoxOption RESTART_AFTER_ERROR;
    BooleanCheckBoxOption AI_RESCUE;
    FloatingPointOption RESCUE_MAX_COST;
    SimpleIntegerOption<uint16_t> RESCUE_MINUTES;
    SimpleIntegerOption<uint16_t> RESCUE_COUNT;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationsOption NOTIFICATIONS;
};


//  What the AI is asked when a checkpoint keeps failing.
std::string bdsp_rescue_goal(const StoryCheckpoint& checkpoint, const std::string& failure, uint16_t minutes);



}
}
}
#endif
