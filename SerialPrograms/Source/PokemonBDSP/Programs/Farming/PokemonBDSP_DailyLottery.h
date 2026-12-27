/*  Daily Lottery
 *
 *  From: AIPlaysAll
 *
 *  The lottery on the ground floor of Jubilife TV, once a day.
 *
 *  It never touches the clock of the Switch: changing the date gives no new
 *  draw, and stops the daily events of the game for about a day.
 *
 */

#ifndef PokemonAutomation_PokemonBDSP_DailyLottery_H
#define PokemonAutomation_PokemonBDSP_DailyLottery_H

#include <stdint.h>
#include <deque>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"

class QDateTime;

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{


//  When to draw after a draw at "now": at "hour":"minute" on the next day.
QDateTime next_lottery_draw(const QDateTime& now, int hour, int minute);


//  The text boxes of one talk, below each other in one picture. Nobody can say
//  beforehand which of them tells the prize, so the notification shows them all.
class LotteryTexts{
public:
    //  Add the text box of this screen, unless it is the same as the last one.
    void add(const ImageViewRGB32& screen);

    size_t size() const{ return m_boxes.size(); }

    //  Empty if there were none.
    ImageRGB32 picture() const;

private:
    std::deque<ImageRGB32> m_boxes;
};


class DailyLottery_Descriptor : public SingleSwitchProgramDescriptor{
public:
    DailyLottery_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class DailyLottery : public SingleSwitchProgramInstance{
public:
    using Descriptor = DailyLottery_Descriptor;
    DailyLottery();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    //  Talk to the receptionist until she is done.
    //  Returns false if no talk began, or if it did not end.
    bool draw(SingleSwitchProgramEnvironment& env, ProControllerContext& context, LotteryTexts& texts);

    void save(SingleSwitchProgramEnvironment& env, ProControllerContext& context);

    //  Wait until this time on the clock of the computer, and keep the Switch awake.
    void wait_for_draw(SingleSwitchProgramEnvironment& env, ProControllerContext& context, const QDateTime& when);

private:
    StaticTextOption HOW_TO;

    SimpleIntegerOption<uint16_t> DAYS;
    SimpleIntegerOption<uint8_t> HOUR;
    SimpleIntegerOption<uint8_t> MINUTE;
    BooleanCheckBoxOption SAVE_BEFORE;
    BooleanCheckBoxOption SAVE_AFTER;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_DRAW;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
}
#endif
