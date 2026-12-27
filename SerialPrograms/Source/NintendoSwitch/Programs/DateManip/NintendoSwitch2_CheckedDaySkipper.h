/*  Checked Day Skipper (Switch 2)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A day skipper for a wireless controller on the Switch 2.
 *
 *  The day skipper of the Switch 2 (NintendoSwitch2_DateSkippers.cpp) presses
 *  its buttons at a fixed pace of 24 ms and never looks. With a wireless
 *  controller a press can come late or get lost, and then it counts skips that
 *  did not happen, or changes the wrong number of the date. So this one reads
 *  the date on the screen at each step:
 *    - It opens the date window and reads the date that the console has now.
 *      That is the proof of what the last change did: a later date is one skip,
 *      however many days later. The same or an earlier date is none.
 *    - It sets the next day, reads it, and only confirms a date that is right.
 *  It is slower, but it can't lose count.
 *
 */

#ifndef PokemonAutomation_NintendoSwitch2_CheckedDaySkipper_H
#define PokemonAutomation_NintendoSwitch2_CheckedDaySkipper_H

#include <stdint.h>
#include <functional>
#include <optional>
#include <string>
#include "Common/Cpp/DateTime.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/Inference/NintendoSwitch_DateChangeDetector.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"

namespace PokemonAutomation{
    class Logger;
    class UnitTestDatabase;
namespace NintendoSwitch{
namespace DateSkippers{
namespace Switch2{


//  The window of the console to change the date.
class DateWindow{
public:
    struct Reading{
        DateFormat format;
        DateTime date;      //  Only the day, month and year.
    };

    virtual ~DateWindow() = default;

    //  Opens it, with the cursor on its first number. False if it did not come.
    virtual bool open() = 0;
    //  Presses A on "OK". False if the window is still there.
    virtual bool confirm() = 0;
    //  Closes it without a change.
    virtual void cancel() = 0;
    //  Finds the way back to the window from the settings.
    virtual void recover() = 0;

    virtual void scroll(DpadPosition direction) = 0;
    //  Nothing if it can't be read.
    virtual std::optional<Reading> read() = 0;
};


class CheckedDaySkipper{
public:
    CheckedDaySkipper(Logger& logger, DateWindow& window);

    //  Checks what the last call did, and sets the next day if there are still
    //  "remaining" skips to do. Returns how many skips it is sure of since the
    //  last call: nearly always 0 or 1.
    uint32_t step(uint32_t remaining);

    //  Nothing went right for too long. The program must stop.
    bool is_stuck() const{ return m_failures >= 10; }

private:
    void fail(const std::string& reason);

private:
    Logger& m_logger;
    DateWindow& m_window;
    int m_failures = 0;             //  In a row.

    std::optional<DateTime> m_date; //  The date of the console, as last read.
    std::optional<DateTime> m_sent; //  The change that the last step confirmed.
};


//  Skips "skips" days from the settings of the console, like the other day
//  skippers. "progress" gets the number of skips done since its last call.
//  Throws if there is no video or if it doesn't get further.
void run_checked_day_skips(
    ConsoleHandle& console, ProControllerContext& context,
    uint32_t skips,
    std::function<void(uint32_t skips)> progress
);


//  What a user of a program with it must know.
class CheckedDaySkipperText : public StaticTextOption{
public:
    CheckedDaySkipperText();
};


void add_tests_CheckedDaySkipper(UnitTestDatabase& database);


}
}
}
}
#endif
