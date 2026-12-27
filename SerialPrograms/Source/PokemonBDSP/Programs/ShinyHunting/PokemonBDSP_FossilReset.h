/*  Fossil Reset
 *
 *  From: AIPlaysAll
 *
 *  Resets for a shiny fossil at the Oreburgh Mining Museum, without RNG.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_FossilReset_H
#define PokemonAutomation_PokemonBDSP_FossilReset_H

#include <stdint.h>
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonBDSP/Options/PokemonBDSP_RngOptions.h"
#include "AIPlaysAll/AIPlaysAll_ResetPictures.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  What the first page of a summary says about the sparkle of a shiny.
enum class SummarySparkle{
    Shiny,
    NotShiny,
    Doubt,          //  Something red is there, but less of it than a sparkle has.
    Unreadable,     //  Not that page, or it is still drawing.
};

//  "share" is what SummaryReader::read_shiny_share() returns.
SummarySparkle judge_sparkle(double share);


class FossilReset_Descriptor : public SingleSwitchProgramDescriptor{
public:
    FossilReset_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class FossilReset : public SingleSwitchProgramInstance{
public:
    using Descriptor = FossilReset_Descriptor;
    FossilReset();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    //  Talk to the woman at the counter until the fossil is in the party.
    //  Returns false if no talk began.
    bool receive_fossil(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    //  Open the summary of the last party member and look for the sparkle.
    //  "page" is the last look at its first page.
    SummarySparkle look_for_sparkle(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context, VideoSnapshot& page
    );

    //  Whether the summary that is open is of the new fossil: it is the only one at level 1.
    //  Throws if it is another Pokemon. Returns false if the level can't be read.
    bool check_level(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context, const VideoSnapshot& page
    );

private:
    StaticTextOption HOW_TO;

    SimpleIntegerOption<uint32_t> MAX_RESETS;
    RngTakeVideoOption TAKE_VIDEO;
    AIPlaysAll::ResetPicturesOption RESET_PICTURES;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
