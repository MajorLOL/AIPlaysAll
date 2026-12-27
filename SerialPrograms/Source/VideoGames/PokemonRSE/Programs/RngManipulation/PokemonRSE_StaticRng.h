/*  RSE Static RNG
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: meets a legendary Pokemon, or takes a gift, at the moment that gives the wanted one, for Ruby, Sapphire
 *  and Emerald. Experimental: tested against a drawn game, not on a console.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_StaticRng_H
#define PokemonAutomation_PokemonRSE_StaticRng_H

#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "CommonTools/Options/StringSelectOption.h"
#include "PokemonRSE_RngOptions.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


class StaticRng_Descriptor : public SingleSwitchProgramDescriptor{
public:
    StaticRng_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class StaticRng : public SingleSwitchProgramInstance{
public:
    using Descriptor = StaticRng_Descriptor;
    StaticRng();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    // Disable strict border detection
    virtual void start_program_border_check(VideoStream&, FeedbackType) override{}

private:
    StaticTextOption HOW_TO;
    RngGameOption GAME;
    OCR::LanguageOCROption LANGUAGE;
    StringSelectOption TARGET;
    RngFilterOption WANTED;
    SimpleIntegerOption<uint16_t> BALL_POSITION;
    SimpleIntegerOption<uint16_t> MAX_THROWS;
    SimpleIntegerOption<uint32_t> MAX_TRIES;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationOption NOTIFICATION_FOUND;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
}
#endif
