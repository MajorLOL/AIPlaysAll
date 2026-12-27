/*  RSE Starter RNG
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: takes the starter out of Prof. Birch's bag at the moment that gives the wanted one, for Ruby, Sapphire
 *  and Emerald. Experimental: tested against a drawn game, not on a console.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_StarterRng_H
#define PokemonAutomation_PokemonRSE_StarterRng_H

#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "PokemonRSE_RngOptions.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


class StarterRng_Descriptor : public SingleSwitchProgramDescriptor{
public:
    StarterRng_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class StarterRng : public SingleSwitchProgramInstance{
public:
    using Descriptor = StarterRng_Descriptor;
    StarterRng();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    // Disable strict border detection
    virtual void start_program_border_check(VideoStream&, FeedbackType) override{}

private:
    enum class Starter{
        TREECKO,
        TORCHIC,
        MUDKIP,
    };

    StaticTextOption HOW_TO;
    RngGameOption GAME;
    OCR::LanguageOCROption LANGUAGE;
    EnumDropdownOption<Starter> STARTER;
    RngFilterOption WANTED;
    SimpleIntegerOption<uint32_t> MAX_TRIES;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationOption NOTIFICATION_FOUND;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
}
#endif
