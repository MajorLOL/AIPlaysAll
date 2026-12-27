/*  PokemonLZA - Shiny Hunt - Own Route
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Makes the Pokemon of a spot appear again and again (fast travel, stairs, a
 *  warp pad, or walking out of view), and listens for a shiny.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_ShinyHunt_OwnRoute_H
#define PokemonAutomation_PokemonLZA_ShinyHunt_OwnRoute_H

#include <string>
#include <vector>
#include "Common/Cpp/Options/ButtonOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/TimeDurationOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "VideoGames/PokemonLA/Options/PokemonLA_ShinyDetectedAction.h"
#include "VideoGames/PokemonLZA/Options/PokemonLZA_RouteTable.h"
#include "VideoGames/PokemonLZA/Options/PokemonLZA_ShinyDetectedAction.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


enum class HuntSpot{
    OWN_ROUTE,
    CENTRICO_PLAZA,
    WILD_ZONE_20,
    ALPHA_CLAWITZER,
    ALPHA_PIKACHU,
    STAIRS_OR_WARP_PAD,
    OUT_OF_VIEW,
};

struct HuntRoute{
    //  To the spot: once, and again after a round that failed.
    std::vector<RouteStep> start;
    std::vector<RouteStep> round;
};

//  Written from what players tell about these spots, none measured on a console.
//  Empty for OWN_ROUTE.
HuntRoute built_in_route(HuntSpot spot);


class ShinyHunt_OwnRoute_Descriptor : public SingleSwitchProgramDescriptor{
public:
    ShinyHunt_OwnRoute_Descriptor();

    class Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class ShinyHunt_OwnRoute : public SingleSwitchProgramInstance, public ConfigOption::Listener, public ButtonListener{
public:
    using Descriptor = ShinyHunt_OwnRoute_Descriptor;
    ~ShinyHunt_OwnRoute();
    ShinyHunt_OwnRoute();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    virtual void on_config_value_changed(void* object) override;
    virtual void on_press(ButtonCell& button) override;

    HuntRoute chosen_route() const;

private:
    PokemonLA::ShinyRequiresAudioText SHINY_REQUIRES_AUDIO;
    MillisecondsOption DURATION;
    EnumDropdownOption<HuntSpot> SPOT;
    StaticTextOption SPOT_NOTES;
    ButtonOption COPY_TO_TABLES;
    RouteTable START;
    RouteTable ROUND;
    OCR::LanguageOCROption LANGUAGE;
    ShinySoundDetectedActionOption SHINY_DETECTED;
    EventNotificationOption NOTIFICATION_STATUS;
    EventNotificationsOption NOTIFICATIONS;
};



}
}
}
#endif
