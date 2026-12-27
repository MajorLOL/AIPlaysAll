/*  Berry Blender
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Blends berries in a chosen order at the BERRY BLENDER of Ruby, Sapphire and Emerald, with the people who stand there
 *  (one to three), and presses A when the arrow is on the player's marker.
 *
 *  What is on the screen: PokemonRSE_BlenderDetector.h. When to press: PokemonRSE_BlenderTiming.h.
 *
 *  Experimental: tested against a drawn game, not on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_BerryBlender_H
#define PokemonAutomation_PokemonRSE_BerryBlender_H

#include <map>
#include <string>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "CommonTools/Options/LanguageOCROption.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "PokemonRSE_BlenderBerryTable.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


class BerryBlender_Descriptor : public SingleSwitchProgramDescriptor{
public:
    BerryBlender_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class BerryBlender : public SingleSwitchProgramInstance{
public:
    using Descriptor = BerryBlender_Descriptor;
    BerryBlender();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    // Disable strict border detection
    virtual void start_program_border_check(
        VideoStream&,
        FeedbackType
    ) override{}

private:
    //  How many of each berry the bag has. -1: it has them, how many was not read.
    using Stock = std::map<std::string, int>;

    //  Talks to the people at the blender until its screen comes.
    void start_blender(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const;
    //  From the machine's first words to the bag. False: the game ended the blending (no berries, or no room for a block).
    bool open_bag(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const;

    //  In the bag: reads all of the list.
    Stock read_stock(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const;
    //  In the bag: puts this berry in the blender. False: it is not there.
    bool choose_berry(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        const Stock& stock, const std::string& berry
    ) const;

    //  From the bag until the ranking.
    void blend(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    //  From the ranking past "Would you like to blend another BERRY?".
    void finish_blending(SingleSwitchProgramEnvironment& env, ProControllerContext& context, bool again) const;

private:
    StaticTextOption HOW_TO;
    OCR::LanguageOCROption LANGUAGE;
    BlenderBerryTable BERRIES;
    BooleanCheckBoxOption REPEAT;
    SimpleIntegerOption<uint16_t> DELAY;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
