/*  Distortion Farmer
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Waits for a space-time distortion like the Distortion Waiter, flies to the
 *  player's flag in it, and walks out and back in every direction while it
 *  presses A for the items. Flees when a Pokemon attacks, and goes back.
 *
 *  Where the distortion is, is only on the map as an icon that there is no
 *  picture of here to look for. So the player puts the flag there.
 *
 *  About distortions: https://bulbapedia.bulbagarden.net/wiki/Space-time_distortion
 *
 *  Experimental: not tried on a console.
 *
 */

#ifndef PokemonAutomation_PokemonLA_DistortionFarmer_H
#define PokemonAutomation_PokemonLA_DistortionFarmer_H

#include <stddef.h>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/FloatingPointOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonLA{


//  ---- The rounds in a distortion

enum class FarmStep{
    DONE,
    ATTACKED,
    BLACKED_OUT,
    FADED,          //  the distortion is gone
};

class DistortionGame{
public:
    virtual ~DistortionGame() = default;
    //  To the flag, and off the mount.
    virtual FarmStep go_to_spot() = 0;
    //  A piece in this direction (degrees, 0 is ahead), picking up what is
    //  there.
    virtual FarmStep walk(double degrees) = 0;
    //  Away from what attacks.
    virtual FarmStep escape() = 0;
    //  Until the player stands at the camp again.
    virtual void after_blackout() = 0;
    //  Since the start of this distortion.
    virtual double seconds() = 0;
};

struct FarmRules{
    size_t directions = 8;
    //  After so many directions go back to the flag: walking back does not end
    //  exactly where it started.
    size_t directions_per_visit = 4;
    double max_seconds = 720;
    size_t max_blackouts = 2;
};
struct FarmResult{
    enum class End{ FADED, TIME_UP, BLACKOUTS };
    End end = End::TIME_UP;
    size_t directions = 0;  //  walked out and back
    size_t attacks = 0;
    size_t blackouts = 0;
};
FarmResult farm_distortion(DistortionGame& game, const FarmRules& rules);


//  ---- The program

class DistortionFarmer_Descriptor : public SingleSwitchProgramDescriptor{
public:
    DistortionFarmer_Descriptor();

    class Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class DistortionFarmer : public SingleSwitchProgramInstance{
public:
    using Descriptor = DistortionFarmer_Descriptor;
    DistortionFarmer();
    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    class OnConsole;

    void wait_for_distortion(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

private:
    enum class FlagMode{
        WHEN_FORMING,
        BEFORE,
    };

    StaticTextOption HOW_TO;
    OCR::LanguageOCROption LANGUAGE;
    SimpleIntegerOption<uint16_t> DISTORTIONS;
    EnumDropdownOption<FlagMode> FLAG_MODE;
    SimpleIntegerOption<uint16_t> TIME_FOR_FLAG;
    SimpleIntegerOption<uint16_t> MAX_WAIT;

    SimpleIntegerOption<uint16_t> FARM_MINUTES;
    FloatingPointOption WALK_SECONDS;
    SimpleIntegerOption<uint8_t> DIRECTIONS;
    SimpleIntegerOption<uint16_t> STOP_DISTANCE;
    SimpleIntegerOption<uint16_t> NAVIGATION_TIMEOUT;
    SimpleIntegerOption<uint8_t> MAX_BLACKOUTS;

    EventNotificationOption NOTIFICATION_DISTORTION;
    EventNotificationsOption NOTIFICATIONS;
};


void add_tests_DistortionFarmer(UnitTestDatabase& database);



}
}
}
#endif
