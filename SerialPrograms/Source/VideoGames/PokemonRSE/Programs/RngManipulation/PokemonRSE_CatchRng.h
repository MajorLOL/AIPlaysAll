/*  RSE Catch RNG
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: throws the ball at the moment at which it holds, for Ruby, Sapphire and Emerald. Experimental: tested
 *  against a drawn game, not on a console.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_CatchRng_H
#define PokemonAutomation_PokemonRSE_CatchRng_H

#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/StringSelectOption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "PokemonRSE_RngOptions.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


class CatchRng_Descriptor : public SingleSwitchProgramDescriptor{
public:
    CatchRng_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class CatchRng : public SingleSwitchProgramInstance{
public:
    using Descriptor = CatchRng_Descriptor;
    CatchRng();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    // Disable strict border detection
    virtual void start_program_border_check(VideoStream&, FeedbackType) override{}

private:
    StaticTextOption HOW_TO;
    RngGameOption GAME;
    StringSelectOption TARGET;
    EnumDropdownOption<Ball> BALL;
    SimpleIntegerOption<uint16_t> BALL_POSITION;
    SimpleIntegerOption<uint32_t> MAX_TRIES;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationOption NOTIFICATION_CAUGHT;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
}
#endif
