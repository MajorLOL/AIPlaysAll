/*  Den Roller
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_PokemonSwSh_DenRoller_H
#define PokemonAutomation_PokemonSwSh_DenRoller_H

#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/TimeDurationOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/Options/NintendoSwitch_StartInGripMenuOption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "VideoGames/PokemonSwSh/Options/PokemonSwSh_Catchability.h"
#include "VideoGames/PokemonSwSh/Inference/Dens/PokemonSwSh_DenMonReader.h"
#include "VideoGames/PokemonSwSh/Inference/Dens/PokemonSwSh_DenStarsReader.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonSwSh{


class DenRoller_Descriptor : public SingleSwitchProgramDescriptor{
public:
    DenRoller_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};



//  AIPlaysAll: what the den of a roll is, compared with what the player wants.
enum class DenRollResult{
    NOT_WANTED,
    FOUND,
    CANT_READ,
};
//  "desired_slug" is empty for any Pokemon. "stars" is 0 if they can't be read:
//  the right Pokemon is then reason enough to stop, so that it isn't lost.
DenRollResult check_den_roll(
    const ImageMatch::ImageMatchResult& slugs, int stars,
    const std::string& desired_slug, DenStarsFilter desired_stars
);

void add_tests_DenRoller(UnitTestDatabase& database);


class DenRoller : public SingleSwitchProgramInstance{
public:
    using Descriptor = DenRoller_Descriptor;
    DenRoller();

    void ring_bell(ProControllerContext& context, int count) const;
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    StartInGripOrGameOption START_LOCATION;
    SimpleIntegerOption<uint8_t> SKIPS;
    DenMonSelectOption FILTER;
    DenStarsFilterOption STARS;     //  AIPlaysAll

    CatchabilitySelectorOption CATCHABILITY;
    MillisecondsOption VIEW_TIME0;

    EventNotificationOption NOTIFICATION_PROGRAM_FINISH;
    EventNotificationsOption NOTIFICATIONS;

    SectionDividerOption m_advanced_options;
    MillisecondsOption READ_DELAY0;
};




}
}
}
#endif
