/*  Light Ball Farmer
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Emerald: catches wild Pikachu in the Safari Zone until one holds a LIGHT
 *  BALL. In the way of Pokemon Automation's held item farmer for the Safari
 *  Zone of FireRed and LeafGreen.
 *
 *  What the game does (pret/pokeemerald):
 *   -  Pikachu is in the grass of the southern and the southwestern part only,
 *      5 of 100 wild ones there. With STATIC in front, half of the wild ones
 *      are of the Electric type, and that is only Pikachu.
 *   -  A wild one holds the LIGHT BALL 5 of 100 times, an ORAN BERRY 50 of 100
 *      times; 20 and 60 with COMPOUNDEYES in front.
 *   -  A game costs 500, with 30 balls and 500 steps. Turning in place takes no
 *      steps. A ball catches a Pikachu about 1 time in 3, and after each turn
 *      it flees 15 of 100 times.
 *   -  No moves in there, so no THIEF. What it holds is seen in the summary
 *      after the catch. On mGBA the game's memory tells it at once.
 *   -  The start menu has no SAVE in there.
 *
 *  Each round begins with a soft reset, which gives the money back, and nothing
 *  is ever saved or released.
 *
 *  Experimental: not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_LightBallFarmer_H
#define PokemonAutomation_PokemonRSE_LightBallFarmer_H

#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"
#include "VideoGames/PokemonRSE/PokemonRSE_ResetWait.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


struct Story;


class LightBallFarmer_Descriptor : public SingleSwitchProgramDescriptor{
public:
    LightBallFarmer_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};

class LightBallFarmer : public SingleSwitchProgramInstance{
public:
    using Descriptor = LightBallFarmer_Descriptor;
    LightBallFarmer();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

    // Disable strict border detection
    virtual void start_program_border_check(
        VideoStream&,
        FeedbackType
    ) override{}

private:
    enum class End{
        NOTHING,        //  Another round.
        LIGHT_BALL,
        SHINY,
    };
    struct Round{
        int caught = 0;
        int thrown = 0;
        End end = End::NOTHING;
    };

    //  From the save up to what ends the round.
    End play_round(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    void enter_safari_zone(Story& story) const;
    //  A battle that has started, until it is over or the program has to stop.
    void battle(SingleSwitchProgramEnvironment& env, Story& story, Round& round);
    //  The summary of the last Pokemon of the party, as many as were caught.
    //  True: one holds it, and its summary is on the screen.
    bool look_at_items(SingleSwitchProgramEnvironment& env, Story& story, int caught);

private:
    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint8_t> PARTY;
    ResetWaitOption RESET_WAIT;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationOption NOTIFICATION_LIGHT_BALL;
    EventNotificationOption NOTIFICATION_SHINY;
    EventNotificationsOption NOTIFICATIONS;

    //  An item was read at least once in this run: the reading works.
    bool m_item_read = false;
};


}
}
}
#endif
