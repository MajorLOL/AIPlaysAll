/*  Trainer ID Finder
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Starts new games until one gets a Trainer ID the user asks for (00000,
 *  55555, ...), and lists the secret IDs that can go with it.
 *
 *  Every new game is the same row of button presses, on the frame, from the
 *  soft reset to the OK on the player's name: the ID comes from how long that
 *  screen was open (see TrainerIdTiming, which chooses the waits and learns
 *  from each ID). The rest of the introduction and the reading of the ID are
 *  SID Helper's.
 *
 *  It never saves. A new game leaves the save on the cartridge alone until
 *  someone saves.
 *
 *  Experimental: not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_TrainerIdFinder_H
#define PokemonAutomation_PokemonFRLG_TrainerIdFinder_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonFRLG_RngDisplays.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


class TrainerIdFinder_Descriptor : public SingleSwitchProgramDescriptor{
public:
    TrainerIdFinder_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class TrainerIdFinder : public SingleSwitchProgramInstance{
public:
    using Descriptor = TrainerIdFinder_Descriptor;
    TrainerIdFinder();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    //  Disable strict border detection
    virtual void start_program_border_check(
        VideoStream&,
        FeedbackType
    ) override{}

private:
    enum class Gender{
        BOY,
        GIRL,
    };

    StaticTextOption HOW_TO;
    SidHelperDisplay SIDS_DISPLAY;
    OCR::LanguageOCROption LANGUAGE;
    StringOption TRAINER_IDS;
    EnumDropdownOption<Gender> GENDER;
    StringOption PLAYER_NAME;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationOption NOTIFICATION_FOUND;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
}
#endif
