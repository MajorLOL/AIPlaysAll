/*  SID Finder
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_SidFinder_H
#define PokemonAutomation_PokemonFRLG_SidFinder_H

#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/TextEditOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonFRLG_RngDisplays.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


class SidFinder_Descriptor : public SingleSwitchProgramDescriptor{
public:
    SidFinder_Descriptor();
    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

//  Finds the Secret ID of a save from one shiny that was caught in it. SID Helper gives the SID
//  of a new game that is being started, this one the SID of a game that was started long ago.
//  With a shiny that a friend caught and traded it is the SID of the friend: a Pokemon keeps
//  the IDs of the trainer who caught it, and a trade changes nothing that the search looks at.
//  The search itself is in PokemonFRLG_SidSearch.
class SidFinder : public SingleSwitchProgramInstance{
public:
    using Descriptor = SidFinder_Descriptor;
    SidFinder();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override {}

private:
    enum class WhoseSid{
        PLAYER,
        FRIEND,
    };
    enum class Origin{
        WILD,
        STATIC,
    };

    StaticTextOption HOW_TO;
    StaticTextOption OF_A_FRIEND;
    StaticTextOption WITHOUT_SHINY;

    SidHelperDisplay SIDS_DISPLAY;
    RngFilterDisplay SHINY_DISPLAY;

    OCR::LanguageOCROption LANGUAGE;
    EnumDropdownOption<WhoseSid> WHOSE_SID;
    EnumDropdownOption<Origin> ORIGIN;
    SimpleIntegerOption<uint8_t> MAX_RARE_CANDIES;
    TextEditOption EARLIER_SIDS;

    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;
    EventNotificationOption NOTIFICATION_SIDS;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
