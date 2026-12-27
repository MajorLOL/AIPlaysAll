/*  RSE Wild RNG
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: uses Sweet Scent in the grass at the moment that gives the wanted wild Pokemon, for Ruby, Sapphire and
 *  Emerald. Also for one that holds its item, with or without shiny. Experimental: tested against a drawn game, not
 *  on a console.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_WildRng_H
#define PokemonAutomation_PokemonRSE_WildRng_H

#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/StringSelectOption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "PokemonRSE_RngOptions.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


class WildRng_Descriptor : public SingleSwitchProgramDescriptor{
public:
    WildRng_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class WildRng : public SingleSwitchProgramInstance, private ConfigOption::Listener{
public:
    using Descriptor = WildRng_Descriptor;
    ~WildRng();
    WildRng();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    // Disable strict border detection
    virtual void start_program_border_check(VideoStream&, FeedbackType) override{}

private:
    virtual void on_config_value_changed(void* object) override;
    void update_lists();

    enum class Lead{
        OTHER,
        SYNCHRONIZE,
    };

    StaticTextOption HOW_TO;
    RngGameOption GAME;
    OCR::LanguageOCROption LANGUAGE;
    StringSelectOption PLACE;
    StringSelectOption SPECIES;
    EnumDropdownOption<HeldItem> ITEM;
    RngFilterOption WANTED;
    EnumDropdownOption<Lead> LEAD;
    EnumDropdownOption<Pokemon::AdvNature> LEAD_NATURE;
    SimpleIntegerOption<uint16_t> SWEET_SCENT_SLOT;
    SimpleIntegerOption<uint16_t> SWEET_SCENT_ROW;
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
