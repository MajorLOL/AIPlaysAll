/*  Roamer Hunt
 *
 *  From: AIPlaysAll
 *
 *  Finds Mesprit or Cresselia after it was released.
 *
 *  They go to another area each time the player does. So this walks over the
 *  border of two areas and back, runs in the grass until a battle starts, and
 *  reads who it is.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_RoamerHunt_H
#define PokemonAutomation_PokemonBDSP_RoamerHunt_H

#include <stdint.h>
#include <set>
#include <string>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/TimeDurationOption.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonBDSP/Programs/PokemonBDSP_OverworldTrigger.h"

namespace PokemonAutomation{
    class Logger;
namespace NintendoSwitch{
namespace PokemonBDSP{


//  The slugs of the wild Pokemon that the name on the battle screen can be.
//  Empty if it could not be read.
std::set<std::string> read_wild_name(Logger& logger, Language language, const ImageViewRGB32& screen);


enum class Roamer{
    Either,
    Mesprit,
    Cresselia,
};

//  The slug of the roamer if it is one that is wanted. Otherwise, an empty string.
std::string find_roamer(const std::set<std::string>& names, Roamer wanted);


class RoamerHunt_Descriptor : public SingleSwitchProgramDescriptor{
public:
    RoamerHunt_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class RoamerHunt : public SingleSwitchProgramInstance{
public:
    using Descriptor = RoamerHunt_Descriptor;
    RoamerHunt();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    enum class Direction{
        Up,
        Down,
        Left,
        Right,
    };
    enum class NotShinyAction{
        Stop,
        KeepLooking,
    };
    enum class Met{
        Nothing,
        Battle,     //  A battle is starting.
        Menu,       //  A battle that began unseen.
    };

    //  What is known during one run.
    struct Hunt;

    //  Walk this way for "time". Battles on the way are dealt with.
    //  Returns true if the program should stop.
    bool walk(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context, Hunt& hunt,
        bool to_border, Milliseconds time
    );

    //  Run in the grass until a battle starts, or the time is up.
    Met run_in_grass(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    //  Returns true if the program should stop. Otherwise, the battle is over.
    bool handle_battle(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context, Hunt& hunt, Met met
    );
    void run_away(SingleSwitchProgramEnvironment& env, ProControllerContext& context, Hunt& hunt);

private:
    StaticTextOption HOW_TO;

    OCR::LanguageOCROption LANGUAGE;
    EnumDropdownOption<Roamer> ROAMER;
    EnumDropdownOption<NotShinyAction> NOT_SHINY;

    EnumDropdownOption<Direction> BORDER;
    MillisecondsOption CROSS_TIME;
    MillisecondsOption RETURN_TIME;
    SimpleIntegerOption<uint16_t> BATTLES;
    MillisecondsOption GRASS_TIME;

    OverworldTrigger TRIGGER_METHOD;

    BooleanCheckBoxOption USE_SOUND_DETECTION;
    BooleanCheckBoxOption VIDEO_ON_SHINY;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_NONSHINY;
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationOption NOTIFICATION_ROAMER;
    EventNotificationsOption NOTIFICATIONS;

    MillisecondsOption EXIT_BATTLE_TIMEOUT;
};


}
}
}
#endif
