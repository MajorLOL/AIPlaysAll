/*  Mew Stamps
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Fills one stamp card of Pokemon Pokopia with five Mew stamps by
 *  changing the date of the Switch, and cashes it in.
 *
 *  A card runs from Friday to Thursday, with one stamp a day at the PC of the
 *  own world. The first visit to the PC on a Friday (or later) cashes in the
 *  card of the week before. So the program looks at the stamp of every day up
 *  to that Thursday, sets the date back to the first of those days, and goes
 *  through them again, until the card has five of Mew. This is the way of the
 *  person who asked for the program; whether the game gives new stamps after
 *  the date went back is only known from them. The program notices when it does
 *  not, and stops.
 *
 *  Everything it sees, it sees with what the other programs of this game use:
 *  the arrows, the blue dialog of the cash-in and the picture of the Mew stamp.
 *
 *  Experimental: not tried on a Switch yet.
 *
 *  The plan (MewStampPlan) has no console and no clock, and is tested
 *  (add_tests_PokopiaMewStamps()).
 *
 */

#ifndef PokemonAutomation_PokemonPokopia_MewStamps_H
#define PokemonAutomation_PokemonPokopia_MewStamps_H

#include <chrono>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "NintendoSwitch/Options/NintendoSwitch_GoHomeWhenDoneOption.h"

namespace PokemonAutomation{

class ImageViewRGB32;
template <typename Type> class ControllerContext;

namespace NintendoSwitch{

class ProController;
using ProControllerContext = ControllerContext<ProController>;

namespace PokemonPokopia{


//  What a visit to the PC gave.
struct StampVisit{
    //  The PC opened the stamp card by itself: there was a stamp for today. If
    //  not, it opened its menu.
    bool card = false;
    //  Today's stamp was Mew.
    bool mew = false;
    //  The Mew stamps on the card when it opened, and after today's was put on it.
    int before = 0;
    int after = 0;
    //  Today's Mew was not needed: all five places had one.
    bool all_mew = false;
    //  Today's stamp, as a small picture (small_picture()).
    std::vector<uint8_t> picture;
};


//  The Mew stamps on the card in the picture of the whole screen.
int count_mew_stamps(const ImageViewRGB32& screen);

//  A small copy of a part of the screen, and how much two of them differ (0 to 1;
//  1 if they cannot be compared).
std::vector<uint8_t> small_picture(const ImageViewRGB32& part);
double picture_difference(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b);


class MewStampPlan{
public:
    using Day = std::chrono::sys_days;

    struct Options{
        //  Leave this week's card as it is, and begin at the next Friday.
        bool new_card = false;
        //  Cash the full card in; if not, the program is done when it is full.
        bool cash_in = true;
        uint32_t cards = 1;         //  0: no end
        uint32_t visits = 500;      //  0: no end
    };

    enum class Do{
        VISIT,              //  Set the date to "day" and look at the stamp.
        CASH_IN,            //  The same, on the Friday that cashes in the card.
        //  Done.
        CARDS_DONE,
        CARD_FULL,          //  Not cashed in, as asked.
        //  It ends without.
        TOO_MANY_VISITS,
        ONE_DAY_LEFT,       //  No other day of this card to go to.
        NO_NEW_STAMPS,
        SAME_STAMPS,
        CASH_IN_NOT_SEEN,
        CARD_STILL_FULL,
        CLOCK_ENDS,         //  The last year of the clock of the Switch.
    };
    struct Step{
        Do what = Do::VISIT;
        Day day;
    };

    explicit MewStampPlan(const Options& options)
        : m_options(options)
    {}

    //  After the first visit, made before the clock was touched.
    Step start(Day game_day, const StampVisit& first);
    //  After the visit of the last step.
    Step next(const StampVisit& visit);

    uint32_t visits() const{ return m_visits; }
    uint32_t cards() const{ return m_cards; }

    //  The game's day: it begins at 5 in the morning.
    static Day game_day(Day date, int hour);
    //  The first Friday after this day.
    static Day next_friday(Day day);

    static constexpr int STAMPS_ON_CARD = 5;
    static constexpr int DAY_BEGINS_AT = 5;
    //  Two pictures of the same stamp differ less than this. Drawn stamps
    //  only; the shine that goes over them is not in it.
    static constexpr double SAME_PICTURE = 0.025;
    //  The Switch cannot be set past 2060.
    static constexpr int LAST_YEAR = 2059;

private:
    void open_window(Day first);
    //  What a visit says about the card and the stamps of the days.
    bool look(const StampVisit& visit, Do& stop);
    Step go_on();
    Step step(Do what, Day day);

    Options m_options;
    //  The days of this card: from m_first for m_days days, up to Thursday.
    Day m_first;
    int m_days = 1;
    int m_index = 0;
    bool m_cashing_in = false;

    uint32_t m_visits = 0;
    uint32_t m_cards = 0;
    int m_no_stamp = 0;     //  visits in a row without a stamp for today
    int m_same = 0;         //  visits in a row with the stamp of that day's last time
    std::map<int, std::vector<uint8_t>> m_pictures;
};



class MewStamps_Descriptor : public SingleSwitchProgramDescriptor{
public:
    MewStamps_Descriptor();

    class Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
};


class MewStamps : public SingleSwitchProgramInstance{
public:
    using Descriptor = MewStamps_Descriptor;
    MewStamps();

    virtual void program(SingleSwitchProgramEnvironment& env, ProControllerContext& context) override;

private:
    //  From the overworld in front of the PC: open it, put today's stamp on the
    //  card if it is Mew, and close the PC.
    StampVisit visit_pc(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    void add_mew(SingleSwitchProgramEnvironment& env, ProControllerContext& context, StampVisit& visit);

    //  From the game to the window of the date.
    void open_date_window(SingleSwitchProgramEnvironment& env, ProControllerContext& context);
    //  From there: set it to noon of that day, and back to the game.
    void set_day(SingleSwitchProgramEnvironment& env, ProControllerContext& context, MewStampPlan::Day day);

    StaticTextOption HOW_TO;
    BooleanCheckBoxOption NEW_CARD;
    BooleanCheckBoxOption CASH_IN;
    SimpleIntegerOption<uint32_t> NUM_CARDS;
    SimpleIntegerOption<uint32_t> MAX_VISITS;
    GoHomeWhenDoneOption GO_HOME_WHEN_DONE;

    EventNotificationOption NOTIFICATION_FULL;
    EventNotificationOption NOTIFICATION_STATUS_UPDATE;
    EventNotificationsOption NOTIFICATIONS;
};


void add_tests_PokopiaMewStamps(UnitTestDatabase& database);


}
}
}
#endif
