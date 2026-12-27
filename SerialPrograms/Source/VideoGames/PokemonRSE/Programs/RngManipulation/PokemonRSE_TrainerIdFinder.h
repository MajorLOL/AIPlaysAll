/*  RSE Trainer ID Finder
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Starts new games until one gets a Trainer ID the user asks for, and lists
 *  the secret IDs that can go with it.
 *
 *  Emerald: as in FireRed and LeafGreen, the ID comes from how long the screen
 *  for the player's name was open. Every new game is the same row of presses,
 *  and TrainerIdTiming (of FRLG) chooses the waits and learns from each ID.
 *
 *  Ruby and Sapphire with a dry battery: the ID comes from the picture on
 *  which the introduction ends (see PokemonRSE_TrainerIds.h), so the program
 *  calculates when that has to be.
 *
 *  It never saves. A new game leaves the save on the cartridge alone until
 *  someone saves.
 *
 *  Experimental: not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_TrainerIdFinder_H
#define PokemonAutomation_PokemonRSE_TrainerIdFinder_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngDisplays.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


class TrainerIdFinder_Descriptor : public SingleSwitchProgramDescriptor{
public:
    TrainerIdFinder_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class TrainerIdFinder : public SingleSwitchProgramInstance, public ConfigOption::Listener{
public:
    using Descriptor = TrainerIdFinder_Descriptor;
    ~TrainerIdFinder();
    TrainerIdFinder();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    virtual void start_program_border_check(
        VideoStream&,
        FeedbackType
    ) override{}

private:
    virtual void on_config_value_changed(void* object) override;

private:
    enum class Game{
        EMERALD,
        RUBY_SAPPHIRE,
    };
    enum class Gender{
        BOY,
        GIRL,
    };

    StaticTextOption HOW_TO;
    PokemonFRLG::SidHelperDisplay SIDS_DISPLAY;
    EnumDropdownOption<Game> GAME;
    StringOption TRAINER_IDS;
    EnumDropdownOption<Gender> GENDER;
    StringOption PLAYER_NAME;
    FloatingPointOption PICTURES_PER_SECOND_OPTION;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationOption NOTIFICATION_FOUND;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
}
#endif
