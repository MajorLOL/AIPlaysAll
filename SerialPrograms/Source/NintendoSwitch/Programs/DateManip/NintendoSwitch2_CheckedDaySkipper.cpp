/*  Checked Day Skipper (Switch 2)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <memory>
#include <random>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "Tests/ImageUnitTest.h"
#include "NintendoSwitch_DateManip.h"
#include "NintendoSwitch_DateSkippers.h"
#include "NintendoSwitch2_CheckedDaySkipper.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace DateSkippers{
namespace Switch2{

namespace{

//  The place of the day in the window, and that of "OK".
int day_index(DateFormat format){
    return format == DateFormat::US ? 1 : format == DateFormat::JP ? 2 : 0;
}
int ok_index(DateFormat format){
    return format == DateFormat::US ? 6 : 5;
}

std::string to_str(const DateTime& date){
    return std::to_string(date.year) + "/" + std::to_string(date.month) + "/" + std::to_string(date.day);
}
int days_in_month(int year, int month){
    return month == 2
        ? (year % 4 == 0 ? 29 : 28)     //  Right for 2000 to 2060.
        : month == 4 || month == 6 || month == 9 || month == 11 ? 30 : 31;
}
DateTime next_day(DateTime date){
    date.day++;
    if (date.day > days_in_month(date.year, date.month)){
        date.day = 1;
        date.month++;
    }
    if (date.month > 12){
        date.month = 1;
        date.year++;
    }
    return date;
}
//  From the end of a month to its start: that isn't a skip. The day goes from
//  the last one to the first, as in the skippers for a wired controller.
bool is_month_restart(const DateTime& from, const DateTime& to){
    return from.year == to.year && from.month == to.month && from.day >= 28 && to.day == 1;
}

}


CheckedDaySkipper::CheckedDaySkipper(Logger& logger, DateWindow& window)
    : m_logger(logger)
    , m_window(window)
{}

void CheckedDaySkipper::fail(const std::string& reason){
    m_failures++;
    m_logger.log("Day skip: " + reason + " Failures in a row: " + std::to_string(m_failures), COLOR_ORANGE);
}

uint32_t CheckedDaySkipper::step(uint32_t remaining){
    if (!m_window.open()){
        fail("The date window did not open.");
        m_window.recover();
        return 0;
    }

    const std::optional<DateWindow::Reading> before = m_window.read();
    if (!before){
        fail("Can't read the date.");
        m_window.cancel();
        return 0;
    }

    //  What did the last step do?
    uint32_t skips = 0;
    if (m_date && m_sent && before->date == *m_sent){
        skips = *m_date < *m_sent ? 1 : 0;      //  0: back to the start of the month.
        m_failures = 0;
    }else if (m_date && m_sent && before->date == next_day(*m_sent)){
        m_logger.log("The clock of the console passed midnight: one more skip.", COLOR_ORANGE);
        skips = *m_date < *m_sent ? 2 : 1;
        m_failures = 0;
    }else if (m_date && *m_date < before->date){
        skips = 1;
        m_failures = 0;
    }else if (m_sent){
        fail("The date did not change.");
    }
    m_date = before->date;
    m_sent.reset();

    if (skips >= remaining || is_stuck()){
        m_window.cancel();
        return skips;
    }

    //  Set the next day.
    for (int c = 0; c < day_index(before->format); c++){
        m_window.scroll(DPAD_RIGHT);
    }
    std::optional<DateWindow::Reading> after;
    bool good = false;
    for (int c = 0; c < 3 && !good; c++){
        m_window.scroll(DPAD_UP);
        after = m_window.read();
        if (!after){
            break;
        }
        good = before->date < after->date || is_month_restart(before->date, after->date);
        if (!good && !(after->date == before->date)){
            break;
        }
    }
    if (!good){
        fail(after ? "Wrong date: " + to_str(before->date) + " to " + to_str(after->date) + "." : "Can't read the new date.");
        m_window.cancel();
        return skips;
    }

    //  One more than needed: the cursor stays on "OK".
    for (int c = day_index(before->format); c <= ok_index(before->format); c++){
        m_window.scroll(DPAD_RIGHT);
    }
    m_sent = after->date;
    if (m_window.confirm()){
        return skips;
    }

    //  Some presses got lost.
    for (int c = 0; c <= ok_index(before->format); c++){
        m_window.scroll(DPAD_RIGHT);
    }
    if (!m_window.confirm()){
        fail("The date window did not close.");
        m_window.cancel();
    }
    return skips;
}




namespace{

class RealDateWindow final : public DateWindow{
public:
    RealDateWindow(ConsoleHandle& console, ProControllerContext& context)
        : m_console(console)
        , m_context(context)
        , m_reader(console)
        , m_tv(context->timing_variation())
    {}

    virtual bool open() override{
        if (is_open()){
            //  Left open by a press that got lost: the cursor can be anywhere.
            cancel();
        }
        for (int c = 0; c < 2; c++){
            ssf_press_button(m_context, BUTTON_A, 240ms, 80ms + m_tv, 40ms + m_tv);
            m_context.wait_for_all_requests();
            DateChangeWatcher watcher(m_console, 100ms);
            if (wait_until(m_console, m_context, 3000ms, {watcher}) == 0){
                return true;
            }
        }
        return false;
    }
    virtual bool confirm() override{
        ssf_press_button(m_context, BUTTON_A, 240ms, 80ms + m_tv, 40ms + m_tv);
        return wait_until_closed();
    }
    virtual void cancel() override{
        for (int c = 0; c < 3; c++){
            //  B outside the window would leave the settings.
            if (!is_open()){
                return;
            }
            ssf_press_button(m_context, BUTTON_B, 240ms, 80ms + m_tv, 40ms + m_tv);
            if (wait_until_closed()){
                return;
            }
        }
    }
    virtual void recover() override{
        m_context.wait_for_all_requests();
        m_context.wait_for(1000ms);
        cancel();
        init_view(m_context);
        m_context.wait_for_all_requests();
        m_context.wait_for(1000ms);
    }
    virtual void scroll(DpadPosition direction) override{
        ssf_issue_scroll(m_context, direction, 112ms + m_tv, 48ms + m_tv, 24ms + m_tv);
    }
    virtual std::optional<Reading> read() override{
        //  Capture cards show the screen a bit late.
        m_context.wait_for_all_requests();
        m_context.wait_for(200ms);

        //  Numbers roll in: it must read the same twice.
        std::optional<Reading> last;
        for (int c = 0; c < 10; c++){
            VideoSnapshot snapshot = m_console.video().snapshot();
            std::optional<Reading> current;
            if (snapshot && m_reader.detect(snapshot)){
                const std::pair<DateFormat, DateTime> reading = m_reader.read_date(m_console, snapshot);
                DateTime date;
                date.year = reading.second.year;
                date.month = reading.second.month;
                date.day = reading.second.day;
                if (date.year >= 0 && date.month >= 0 && date.day >= 0){
                    current = Reading{reading.first, date};
                }
            }
            if (current && last && current->format == last->format && current->date == last->date){
                return current;
            }
            last = current;
            m_context.wait_for(80ms);
        }
        return std::nullopt;
    }

private:
    bool is_open(){
        VideoSnapshot snapshot = m_console.video().snapshot();
        return snapshot && m_reader.detect(snapshot);
    }
    bool wait_until_closed(){
        m_context.wait_for_all_requests();
        const WallClock deadline = current_time() + 2500ms;
        while (is_open()){
            if (current_time() >= deadline){
                return false;
            }
            m_context.wait_for(50ms);
        }
        return true;
    }

private:
    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    DateReader m_reader;
    const Milliseconds m_tv;
};

}


void run_checked_day_skips(
    ConsoleHandle& console, ProControllerContext& context,
    uint32_t skips,
    std::function<void(uint32_t skips)> progress
){
    if (!console.video().snapshot()){
        throw UserSetupError(
            console.logger(),
            "Day skipping with a wireless controller on a Switch 2 needs video: the program reads the date after each skip."
        );
    }

    RealDateWindow window(console, context);
    CheckedDaySkipper skipper(console.logger(), window);

    init_view(context);
    context.wait_for_all_requests();
    context.wait_for(500ms);

    uint32_t remaining = skips;
    while (remaining > 0){
        const uint32_t done = std::min(skipper.step(remaining), remaining);
        remaining -= done;
        progress(done);
        if (remaining > 0 && skipper.is_stuck()){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "The day skips don't get through, 10 times in a row. Skips left: " + std::to_string(remaining) + ".",
                console
            );
        }
    }
}


CheckedDaySkipperText::CheckedDaySkipperText()
    : StaticTextOption(
        "<b>Switch 2 with a wireless controller:</b><br>"
        "Needs video. The program reads the date on the screen at each skip, so it is slower than with a cable, "
        "but it doesn't lose count. Not tested on a Switch 2 yet."
    )
{}






namespace{

//  A made-up console for the tests: it loses presses, and the program misreads
//  or can't read the date now and then. It counts the skips as the game does.
class FakeDateWindow final : public DateWindow{
public:
    FakeDateWindow(DateFormat format, DateTime date, uint32_t seed)
        : m_format(format)
        , m_date(date)
        , m_shown(date)
        , m_random(seed)
    {}

    double lost = 0;        //  Chance that a press gets lost.
    double unread = 0;      //  Chance that the date can't be read.
    double midnight = 0;    //  Chance that the clock passes midnight before the window opens.
    uint32_t skips = 0;

    virtual bool open() override{
        if (m_open){
            cancel();
        }
        //  (Before the first time nobody can tell what the date was.)
        if (m_seen && chance(midnight)){
            set(next_day(m_date));
        }
        m_seen = true;
        for (int c = 0; c < 2 && !m_open; c++){
            if (!chance(lost)){
                m_open = true;
                m_shown = m_date;
                m_cursor = 0;
            }
        }
        return m_open;
    }
    virtual bool confirm() override{
        if (!m_open || chance(lost)){
            return !m_open;
        }
        if (m_cursor != ok_index(m_format)){
            m_cursor++;     //  A on a number goes to the next one.
            return false;
        }
        set(m_shown);
        m_open = false;
        return true;
    }
    virtual void cancel() override{
        m_open = false;
    }
    virtual void recover() override{
        m_open = false;
    }
    virtual void scroll(DpadPosition direction) override{
        if (!m_open || chance(lost)){
            return;
        }
        if (direction == DPAD_RIGHT){
            m_cursor = std::min(m_cursor + 1, ok_index(m_format));
            return;
        }
        if (direction != DPAD_UP){
            return;
        }
        const int day = day_index(m_format);
        const int month = m_format == DateFormat::US ? 0 : 1;
        const int year = m_format == DateFormat::JP ? 0 : 2;
        if (m_cursor == day){
            m_shown.day = (int8_t)(m_shown.day % days_in_month(m_shown.year, m_shown.month) + 1);
        }else if (m_cursor == month){
            m_shown.month = (int8_t)(m_shown.month % 12 + 1);
            m_shown.day = std::min(m_shown.day, (int8_t)days_in_month(m_shown.year, m_shown.month));
        }else if (m_cursor == year){
            m_shown.year = (int16_t)std::min(m_shown.year + 1, 2060);
        }
    }
    virtual std::optional<Reading> read() override{
        if (!m_open || chance(unread)){
            return std::nullopt;
        }
        return Reading{m_format, m_shown};
    }

private:
    bool chance(double probability){
        return probability > 0 && std::uniform_real_distribution<double>(0, 1)(m_random) < probability;
    }
    void set(const DateTime& date){
        skips += m_date < date ? 1 : 0;
        m_date = date;
    }

private:
    const DateFormat m_format;
    DateTime m_date;
    DateTime m_shown;
    int m_cursor = 0;
    bool m_open = false;
    bool m_seen = false;
    std::mt19937 m_random;
};

DateTime make_date(int year, int month, int day){
    DateTime date;
    date.year = (int16_t)year;
    date.month = (int8_t)month;
    date.day = (int8_t)day;
    return date;
}


class Test_CheckedDaySkipper : public UnitTest{
public:
    Test_CheckedDaySkipper()
        : UnitTest("NintendoSwitch::CheckedDaySkipper - Counts every skip")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        struct Case{
            const char* name;
            double lost;
            double unread;
            double midnight;
        };
        const Case CASES[] = {
            {"all fine", 0, 0, 0},
            {"lost presses", 0.05, 0, 0},
            {"unread dates", 0, 0.05, 0},
            {"midnight", 0, 0, 0.02},
            {"everything", 0.03, 0.03, 0.01},
        };
        const DateTime STARTS[] = {
            make_date(2024, 1, 1), make_date(2025, 2, 27), make_date(2000, 12, 31), make_date(2060, 6, 15),
        };
        uint32_t seed = 0;
        for (const Case& test : CASES){
            for (DateFormat format : {DateFormat::US, DateFormat::EU, DateFormat::JP}){
                for (const DateTime& start : STARTS){
                    FakeDateWindow window(format, start, ++seed);
                    window.lost = test.lost;
                    window.unread = test.unread;
                    window.midnight = test.midnight;
                    CheckedDaySkipper skipper(logger, window);

                    const uint32_t SKIPS = 200;
                    uint32_t done = 0;
                    for (int steps = 0; steps < 2000 && done < SKIPS && !skipper.is_stuck(); steps++){
                        done += skipper.step(SKIPS - done);
                        //  At any time it may only be behind by what it did not check yet.
                        if (done > window.skips || done + 2 < window.skips){
                            return std::string(test.name) + ": counts " + std::to_string(done)
                                + ", the game " + std::to_string(window.skips);
                        }
                    }
                    if (skipper.is_stuck()){
                        return std::string(test.name) + ": stuck after " + std::to_string(done) + " skips.";
                    }
                    if (done != window.skips || done < SKIPS || done > SKIPS + 1){
                        return std::string(test.name) + ": ends at " + std::to_string(done)
                            + ", the game " + std::to_string(window.skips);
                    }
                }
            }
        }

        //  Nothing works: it has to stop, and it must not count anything.
        {
            FakeDateWindow window(DateFormat::US, STARTS[0], 1);
            window.lost = 1;
            CheckedDaySkipper skipper(logger, window);
            uint32_t done = 0;
            int steps = 0;
            for (; steps < 100 && !skipper.is_stuck(); steps++){
                done += skipper.step(10);
            }
            if (!skipper.is_stuck() || done != 0 || steps > 10){
                return "Did not stop when nothing works.";
            }
        }
        return true;
    }
};


//  The date window of a Switch 2, and pages that aren't it.
class Test_Switch2DateWindow : public ImageUnitTest{
public:
    Test_Switch2DateWindow(const std::string& image, std::optional<DateTime> expected)
        : ImageUnitTest("NintendoSwitch::Switch2DateWindow - " + image, {image})
        , m_expected(expected)
    {
        m_memory += MAX_TEST_IMAGE_RGB32_BYTES;
    }
    virtual UnitTestResult run_on_images(
        Logger& logger, CancellableScope& scope,
        const std::vector<ImageRGB32>& images
    ) const override{
        DateChangeDetector_Switch2 detector(COLOR_RED);
        if (detector.detect(images[0]) != m_expected.has_value()){
            return m_expected ? "The date window was not seen." : "Something else was taken for the date window.";
        }
        if (!m_expected){
            return true;
        }
        if (detector.detect_date_format(images[0]) != DateFormat::US){
            return "Wrong date format.";
        }
        const DateTime date = DateReader_Switch2_US(COLOR_RED).read_date(
            logger, std::make_shared<ImageRGB32>(images[0].copy())
        );
        if (date.year != m_expected->year || date.month != m_expected->month || date.day != m_expected->day){
            return "Read " + to_str(date);
        }
        return true;
    }

private:
    const std::optional<DateTime> m_expected;
};

}

void add_tests_CheckedDaySkipper(UnitTestDatabase& database){
    database.add<Test_CheckedDaySkipper>();
    const std::string FOLDER = "NintendoSwitch/Switch2/ghostassassin/";
    database.add<Test_Switch2DateWindow>(FOLDER + "current_date_time_dark.png", make_date(2025, 6, 6));
    database.add<Test_Switch2DateWindow>(FOLDER + "system_settings_system_dark.png", std::nullopt);
    database.add<Test_Switch2DateWindow>(FOLDER + "system_settings_display_dark.png", std::nullopt);
}


}
}
}
}
