/*  Daily Lottery
 *
 *  From: AIPlaysAll
 *
 */

#include <algorithm>
#include <atomic>
#include "Common/Cpp/ScopeExit.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageDiff.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonBDSP/PokemonBDSP_Navigation.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP/Programs/PokemonBDSP_GameNavigation.h"
#include "PokemonBDSP/Rng/PokemonBDSP_BlinkRecovery.h"
#include "PokemonBDSP_DailyLottery.h"

//  After the headers of the RNG programs: they have members called "slots", which Qt has a macro for.
#include <QDateTime>

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;


const size_t TRIES_PER_DRAW = 3;

//  No text box for this long: the talk is over.
const Milliseconds TALK_OVER = 6000ms;
//  Longer than any talk.
const Milliseconds TALK_LIMIT = 180000ms;

//  The Switch sleeps after an hour at the earliest, and dims the screen before that.
const Seconds KEEP_AWAKE_INTERVAL = std::chrono::seconds(180);

const ImageFloatBox TEXT_BOX(0.18, 0.82, 0.66, 0.155);
const size_t MAX_TEXT_BOXES = 14;


QDateTime next_lottery_draw(const QDateTime& now, int hour, int minute){
    return QDateTime(now.date().addDays(1), QTime(hour, minute));
}


void LotteryTexts::add(const ImageViewRGB32& screen){
    const ImageViewRGB32 box = extract_box_reference(screen, TEXT_BOX);
    if (!box){
        return;
    }
    if (!m_boxes.empty()
        && m_boxes.back().width() == box.width() && m_boxes.back().height() == box.height()
        && ImageMatch::pixel_RMSD(m_boxes.back(), box) < 10
    ){
        return;
    }
    m_boxes.emplace_back(box.copy());
    //  The prize is told near the end.
    if (m_boxes.size() > MAX_TEXT_BOXES){
        m_boxes.pop_front();
    }
}
ImageRGB32 LotteryTexts::picture() const{
    if (m_boxes.empty()){
        return ImageRGB32();
    }
    size_t width = 0;
    size_t height = 0;
    for (const ImageRGB32& box : m_boxes){
        width = std::max(width, box.width());
        height += box.height();
    }
    ImageRGB32 ret(width, height);
    ret.fill(0xff000000);
    size_t top = 0;
    for (const ImageRGB32& box : m_boxes){
        for (size_t y = 0; y < box.height(); y++){
            for (size_t x = 0; x < box.width(); x++){
                ret.pixel(x, top + y) = box.pixel(x, y);
            }
        }
        top += box.height();
    }
    return ret;
}


DailyLottery_Descriptor::DailyLottery_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonBDSP:DailyLottery",
        STRING_POKEMON + " BDSP", "Daily Lottery",
        "",
        "Draw the lottery at Jubilife TV once a day, for as many days as you like. "
        "Experimental: not tried on a Switch yet.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct DailyLottery_Descriptor::Stats : public StatsTracker{
    Stats()
        : draws(m_stats["Draws"])
        , days_left(m_stats["Days Left"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Draws");
        m_display_order.emplace_back("Days Left", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& draws;
    std::atomic<uint64_t>& days_left;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> DailyLottery_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


DailyLottery::DailyLottery()
    : HOW_TO(
        "<b>Before you start:</b>"
        "<br>1. Go to the ground floor of Jubilife TV in Jubilife City, and stand in front of the woman at the "
        "lottery desk, so that A talks to her."
        "<br>2. Start this program with the game on screen, and leave the Switch on. It draws once right away, "
        "and then once a day."
        "<br>The clock of the Switch and the clock of this computer should show the same time. The program "
        "never changes the date: that gives no new draw, and it stops the daily events of the game for about "
        "a day."
        "<br>The prize depends on how many digits match the ID No. of any Pok\u00e9mon in your party or boxes. "
        "Pok\u00e9mon that you got in trades help."
    )
    , DAYS(
        "<b>Days:</b><br>How many draws to do, one a day. The first one is at the start.",
        LockMode::LOCK_WHILE_RUNNING,
        7, 1, 366
    )
    , HOUR(
        "<b>Hour to Draw:</b><br>From the second day on, draw at this hour (0 - 23). "
        "The new day of the game begins at midnight.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 23
    )
    , MINUTE(
        "<b>Minute to Draw:</b><br>Leave some minutes after midnight, in case the two clocks differ.",
        LockMode::LOCK_WHILE_RUNNING,
        10, 0, 59
    )
    , SAVE_BEFORE(
        "<b>Save before Drawing:</b><br>Save the game before each draw.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , SAVE_AFTER(
        "<b>Save after Drawing:</b><br>Save the game after each draw, so that you keep the prize.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_DRAW("Lottery Draw", true, false, ImageAttachmentMode::JPG, {"Notifs"})
    , NOTIFICATIONS({
        &NOTIFICATION_DRAW,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(DAYS);
    PA_ADD_OPTION(HOUR);
    PA_ADD_OPTION(MINUTE);
    PA_ADD_OPTION(SAVE_BEFORE);
    PA_ADD_OPTION(SAVE_AFTER);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


bool DailyLottery::draw(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, LotteryTexts& texts
){
    pbf_press_button(context, BUTTON_A, 80ms, 0ms);
    context.wait_for_all_requests();
    {
        ShortDialogWatcher dialog;
        if (wait_until(env.console, context, 3000ms, {{dialog}}) < 0){
            env.log("No talk began.", COLOR_ORANGE);
            return false;
        }
    }

    //  Only press A on a text box that is up. After the last one nothing is
    //  pressed, or the talk would begin again.
    ShortDialogDetector dialog;
    const WallClock deadline = current_time() + TALK_LIMIT;
    WallClock last_box = current_time();
    size_t presses = 0;
    while (current_time() < deadline){
        VideoSnapshot screen = env.console.video().snapshot();
        if (!screen || !dialog.detect(screen)){
            if (current_time() - last_box >= TALK_OVER){
                env.log("The talk is over after " + std::to_string(presses) + " presses.");
                return true;
            }
            context.wait_for(200ms);
            continue;
        }

        last_box = current_time();
        //  Let the text finish, and a box that is closing go away.
        context.wait_for(1500ms);
        screen = env.console.video().snapshot();
        if (!screen || !dialog.detect(screen)){
            continue;
        }
        texts.add(screen);
        //  Every question is answered with the first choice, which is Yes.
        pbf_press_button(context, BUTTON_A, 80ms, 500ms);
        context.wait_for_all_requests();
        presses++;
    }
    env.log("The talk did not end.", COLOR_ORANGE);
    return false;
}


void DailyLottery::save(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    env.log("Saving the game.");
    save_game(env.console, context);
    pbf_mash_button(context, BUTTON_B, 2000ms);
    context.wait_for_all_requests();
}


void DailyLottery::wait_for_draw(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, const QDateTime& when
){
    WallClock next_press = current_time() + KEEP_AWAKE_INTERVAL;
    while (true){
        //  Look at the clock every time, because the computer may set it right in between.
        const int64_t left = QDateTime::currentDateTime().msecsTo(when);
        if (left <= 0){
            return;
        }
        context.wait_for(Milliseconds(std::min<int64_t>(left, 10000)));
        //  This moves the right stick, which does nothing here.
        keep_awake_if_due(context, next_press, KEEP_AWAKE_INTERVAL);
    }
}


void DailyLottery::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    DailyLottery_Descriptor::Stats& stats = env.current_stats<DailyLottery_Descriptor::Stats>();

    require_player(env.console, context, BUTTON_B);

    const uint16_t days = DAYS;
    //  Not something to add up over all runs.
    ScopeExit clear_days_left([&]{ stats.days_left = 0; });

    for (uint16_t day = 1; day <= days; day++){
        stats.days_left = (uint64_t)(days - day + 1);
        env.update_stats();

        //  Something may have come up in the meantime.
        if (!close_overworld_dialog(env.console, context)){
            env.log("There is a text box that does not close.", COLOR_ORANGE);
        }

        if (SAVE_BEFORE){
            save(env, context);
        }

        const QDateTime drawn_at = QDateTime::currentDateTime();
        LotteryTexts texts;
        for (size_t c = 1; !draw(env, context, texts); c++){
            stats.errors++;
            env.update_stats();
            if (c >= TRIES_PER_DRAW){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "The talk at the lottery failed " + std::to_string(TRIES_PER_DRAW) + " times. Stand in front "
                    "of the woman at the lottery desk of Jubilife TV, so that A talks to her.",
                    env.console
                );
            }
            pbf_mash_button(context, BUTTON_B, 5000ms);
            context.wait_for_all_requests();
        }
        stats.draws++;
        stats.days_left = (uint64_t)(days - day);
        env.update_stats();

        if (SAVE_AFTER){
            save(env, context);
        }

        const QDateTime next = next_lottery_draw(drawn_at, HOUR, MINUTE);
        const std::string next_text = next.toString("yyyy-MM-dd HH:mm").toStdString();

        std::vector<std::pair<std::string, std::string>> messages;
        messages.emplace_back("Draw:", std::to_string(day) + " of " + std::to_string(days));
        if (day < days){
            messages.emplace_back("Next draw:", next_text);
        }
        send_program_notification(
            env, NOTIFICATION_DRAW,
            Color(),
            "Lottery Draw",
            std::move(messages), "",
            texts.picture()
        );

        if (day < days){
            env.log("The next draw is at " + next_text + ".");
            env.console.overlay().add_log("Next draw: " + next_text, COLOR_WHITE);
            wait_for_draw(env, context, next);
        }
    }

    env.update_stats();
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


}
}
}
