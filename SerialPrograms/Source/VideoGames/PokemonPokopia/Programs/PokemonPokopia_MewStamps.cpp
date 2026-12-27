/*  Mew Stamps
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include "Common/Cpp/DateTime.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Kernels/Waterfill/Kernels_Waterfill_Types.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_OpenCV.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/ImageMatch/WaterfillTemplateMatcher.h"
#include "CommonTools/Images/WaterfillUtilities.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "NintendoSwitch/Programs/DateSpam/NintendoSwitch_HomeToDateTime.h"
#include "NintendoSwitch/Programs/DateManip/NintendoSwitch_DateManip.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonPokopia/Inference/PokemonPokopia_PCDetection.h"
#include "VideoGames/PokemonPokopia/Inference/PokemonPokopia_SelectionArrowDetector.h"
#include "VideoGames/PokemonPokopia/Programs/PokemonPokopia_PCNavigation.h"
#include "PokemonPokopia_MewStamps.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonPokopia{

using namespace Pokemon;



//
//  The picture
//

namespace{

//  The same picture and limits as the StampMatcher of PokemonPokopia_PCDetection,
//  which only says whether there is one in a box.
const uint32_t MEW_LEAST = 0xff5a50aa;      //  RGB(90, 80, 170)
const uint32_t MEW_MOST = 0xffd2beff;       //  RGB(210, 190, 255)
const double MEW_RMSD = 100;
const double MEW_AREA_1080P = 800;

class MewMatcher : public ImageMatch::WaterfillTemplateMatcher{
public:
    MewMatcher()
        : WaterfillTemplateMatcher("PokemonPokopia/MewStamp.png", Color(MEW_LEAST), Color(MEW_MOST), 100)
    {}
    virtual bool check_image(Resolution resolution, const ImageViewRGB32& image) const override{
        return image.width() >= 40 * resolution.width / 1920
            && image.height() >= 40 * resolution.height / 1080;
    }
    static const MewMatcher& instance(){
        static const MewMatcher matcher;
        return matcher;
    }
};

const size_t SMALL = 24;

}

int count_mew_stamps(const ImageViewRGB32& screen){
    const ImageViewRGB32 card = extract_box_reference(screen, STAMP_CARD_BOX);
    const double scale = (double)screen.height() / 1080;
    //  What the picture has of the stamp is its star. The stamps are 400 pixels
    //  or more from each other, so anything closer belongs to the same one.
    const double apart = 220 * scale;
    std::vector<std::pair<double, double>> found;
    match_template_by_waterfill(
        screen.size(), card,
        MewMatcher::instance(),
        {{MEW_LEAST, MEW_MOST}},
        {(size_t)(scale * scale * MEW_AREA_1080P), SIZE_MAX},
        MEW_RMSD,
        [&](Kernels::Waterfill::WaterfillObject& object) -> bool{
            const double x = (double)(object.min_x + object.max_x) / 2;
            const double y = (double)(object.min_y + object.max_y) / 2;
            const bool known = std::any_of(found.begin(), found.end(), [&](const std::pair<double, double>& other){
                return std::hypot(other.first - x, other.second - y) < apart;
            });
            if (!known){
                found.emplace_back(x, y);
            }
            return false;   //  Go on: all of them.
        }
    );
    return (int)found.size();
}

std::vector<uint8_t> small_picture(const ImageViewRGB32& part){
    std::vector<uint8_t> ret;
    if (!part){
        return ret;
    }
    const ImageRGB32 small = OpenCV_scale_image(part, SMALL, SMALL);
    ret.reserve(SMALL * SMALL * 3);
    for (size_t y = 0; y < small.height(); y++){
        for (size_t x = 0; x < small.width(); x++){
            const uint32_t pixel = small.pixel(x, y);
            ret.emplace_back((uint8_t)(pixel >> 16));
            ret.emplace_back((uint8_t)(pixel >> 8));
            ret.emplace_back((uint8_t)pixel);
        }
    }
    return ret;
}

double picture_difference(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b){
    if (a.empty() || a.size() != b.size()){
        return 1;
    }
    uint64_t sum = 0;
    for (size_t c = 0; c < a.size(); c++){
        sum += (uint64_t)std::abs((int)a[c] - (int)b[c]);
    }
    return (double)sum / (double)a.size() / 255;
}



//
//  The plan
//

MewStampPlan::Day MewStampPlan::game_day(Day date, int hour){
    return hour < DAY_BEGINS_AT ? date - std::chrono::days(1) : date;
}
MewStampPlan::Day MewStampPlan::next_friday(Day day){
    //  1 to 7 days: the difference of two weekdays is 0 to 6.
    const std::chrono::days ahead = std::chrono::Friday - std::chrono::weekday(day);
    return day + (ahead.count() == 0 ? std::chrono::days(7) : ahead);
}

void MewStampPlan::open_window(Day first){
    m_first = first;
    m_days = (int)(next_friday(first) - first).count();
    m_index = 0;
    m_no_stamp = 0;
    m_same = 0;
    m_pictures.clear();
}

MewStampPlan::Step MewStampPlan::step(Do what, Day day){
    if ((int)std::chrono::year_month_day(day).year() > LAST_YEAR){
        return {Do::CLOCK_ENDS, day};
    }
    m_visits++;
    return {what, day};
}

bool MewStampPlan::look(const StampVisit& visit, Do& stop){
    if (!visit.card){
        m_no_stamp++;
        //  The whole card without one: also the days that had a new stamp the
        //  last time.
        if (m_no_stamp >= std::max(m_days, 3)){
            stop = Do::NO_NEW_STAMPS;
            return false;
        }
        return true;
    }
    m_no_stamp = 0;

    std::vector<uint8_t>& last = m_pictures[m_index];
    if (visit.mew || picture_difference(last, visit.picture) > SAME_PICTURE){
        m_same = 0;
    }else{
        m_same++;
    }
    last = visit.picture;
    //  The same stamp twice on a day can be chance; never on all days, twice.
    if (m_same >= std::max(2 * m_days, 10)){
        stop = Do::SAME_STAMPS;
        return false;
    }
    return true;
}

MewStampPlan::Step MewStampPlan::go_on(){
    if (m_options.visits != 0 && m_visits >= m_options.visits){
        return {Do::TOO_MANY_VISITS, m_first};
    }
    m_index = (m_index + 1) % m_days;
    return step(Do::VISIT, m_first + std::chrono::days(m_index));
}

MewStampPlan::Step MewStampPlan::start(Day game_day, const StampVisit& first){
    m_cashing_in = false;
    open_window(game_day);
    if (std::max(first.before, first.after) >= STAMPS_ON_CARD || first.all_mew){
        return next(first);
    }
    if (m_options.new_card){
        open_window(next_friday(game_day));
        if (m_options.visits != 0 && m_visits >= m_options.visits){
            return {Do::TOO_MANY_VISITS, m_first};
        }
        return step(Do::VISIT, m_first);
    }
    if (m_days <= 1){
        return {Do::ONE_DAY_LEFT, m_first};
    }
    return next(first);
}

MewStampPlan::Step MewStampPlan::next(const StampVisit& visit){
    if (m_cashing_in){
        m_cashing_in = false;
        //  A new card, without any stamp, says that the old one is gone.
        if (!visit.card){
            return {Do::CASH_IN_NOT_SEEN, m_first};
        }
        if (visit.before > 0){
            return {Do::CARD_STILL_FULL, m_first};
        }
        m_cards++;
        if (m_options.cards != 0 && m_cards >= m_options.cards){
            return {Do::CARDS_DONE, m_first};
        }
    }

    Do stop = Do::VISIT;
    if (!look(visit, stop)){
        return {stop, m_first};
    }

    if (std::max(visit.before, visit.after) >= STAMPS_ON_CARD || visit.all_mew){
        if (!m_options.cash_in){
            return {Do::CARD_FULL, m_first};
        }
        open_window(m_first + std::chrono::days(m_days));
        const Step ret = step(Do::CASH_IN, m_first);
        m_cashing_in = ret.what == Do::CASH_IN;
        return ret;
    }
    return go_on();
}



//
//  The program
//

MewStamps_Descriptor::MewStamps_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonPokopia:MewStamps",
        STRING_POKEMON + " Pokopia", "Mew Stamps",
        "",
        "Change the date until the stamp card has five Mew stamps, then cash it in.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
class MewStamps_Descriptor::Stats : public StatsTracker{
public:
    Stats()
        : days(m_stats["Days"])
        , mew_stamps(m_stats["Mew Stamps"])
        , cards(m_stats["Cards"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Days");
        m_display_order.emplace_back("Mew Stamps");
        m_display_order.emplace_back("Cards");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& days;
    std::atomic<uint64_t>& mew_stamps;
    std::atomic<uint64_t>& cards;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> MewStamps_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


MewStamps::MewStamps()
    : HOW_TO(
        "<b>Before you start:</b> be in your own world, right in front of the PC, facing it, so that the game "
        "always puts you there. In the System Settings of the Switch, turn off \"Synchronize Clock via "
        "Internet\", and set the TV screen size to 100%.<br><br>"
        "Every day the PC has one stamp. The program sets the date to the days of this week's card (up to "
        "Thursday), one after the other, and then back to the first of them, again and again. It puts only Mew "
        "on the card; when the card is full, Mew takes the place of another stamp. With five of Mew it goes to "
        "the next Friday, where the game cashes in the card, and checks that the new card is empty. It buys "
        "nothing.<br><br>"
        "Mew is rare, so this can take hours. For coins alone, Daily Farmer is probably faster. The date of the "
        "Switch stays ahead when the program is done, by up to two weeks for one card, and other games see that "
        "too.<br><br>"
        "Experimental: not tried on a Switch yet. Nobody has confirmed yet that the game gives new stamps after "
        "the date goes back. If it does not, the program notices and stops."
    )
    , NEW_CARD(
        "<b>Start with a new card:</b><br>Go to the next Friday first. What is on this week's card is then "
        "cashed in as it is. Turn this on if only a few days are left until Thursday.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , CASH_IN(
        "<b>Cash the card in:</b><br>If this is off, the program stops when the card has five Mew stamps, and "
        "you cash it in yourself: open the PC on the next Friday or later.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , NUM_CARDS(
        "<b>Number of cards:</b><br>Stop after cashing in this many. 0 goes on until you stop it, or until the "
        "most days to look at (below: 500, unless you change it) are reached.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 0, 1000
    )
    , MAX_VISITS(
        "<b>Most days to look at:</b><br>Stop after changing the date this many times. 0 has no limit.",
        LockMode::LOCK_WHILE_RUNNING,
        500, 0, 100000
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_FULL("Five Mew stamps", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_FULL,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(NEW_CARD);
    PA_ADD_OPTION(CASH_IN);
    PA_ADD_OPTION(NUM_CARDS);
    PA_ADD_OPTION(MAX_VISITS);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


namespace{

//  A stamp shines now and then, and is then not recognised: a few looks.
const int LOOKS = 5;
const std::chrono::milliseconds LOOK_EVERY(500);

std::string day_text(MewStampPlan::Day day){
    const std::chrono::year_month_day date(day);
    char text[32];
    snprintf(
        text, sizeof(text), "%04d-%02u-%02u",
        (int)date.year(), (unsigned)date.month(), (unsigned)date.day()
    );
    return text;
}

int count_on_card(ConsoleHandle& console, ProControllerContext& context){
    int most = 0;
    for (int c = 0; c < LOOKS; c++){
        const VideoSnapshot screen = console.video().snapshot();
        if (screen){
            most = std::max(most, count_mew_stamps(screen));
        }
        context.wait_for(LOOK_EVERY);
    }
    return most;
}

}


void MewStamps::add_mew(SingleSwitchProgramEnvironment& env, ProControllerContext& context, StampVisit& visit){
    MewStamps_Descriptor::Stats& stats = env.current_stats<MewStamps_Descriptor::Stats>();

    SelectionArrowWatcher slot(
        COLOR_YELLOW, &env.console.overlay(),
        SelectionArrowType::DOWN,
        STAMP_CARD_BOX
    );
    bool placed = add_stamp(env.console, context, slot);
    if (!placed){
        //  The card is full: the first stamp that is not Mew goes. All of them
        //  before it are Mew, so after the last one the card is complete.
        for (int c = 0; c < MewStampPlan::STAMPS_ON_CARD; c++){
            if (c > 0){
                move_to_next_stamp(env.console, context, slot);
            }
            if (get_stamp_from_selection(env.console, context, slot.last_detected()) == Stamp::MEW){
                continue;
            }
            env.log("Place " + std::to_string(c + 1) + " has another stamp. Mew takes its place.");
            replace_stamp(env.console, context, slot);
            placed = true;
            visit.all_mew = c + 1 == MewStampPlan::STAMPS_ON_CARD;
            break;
        }
        visit.all_mew |= !placed;
    }
    if (placed){
        stats.mew_stamps++;
        env.update_stats();
        context.wait_for(1000ms);
        visit.after = count_on_card(env.console, context);
        env.log("On the card now: " + std::to_string(visit.after) + " of Mew.");
    }
}

StampVisit MewStamps::visit_pc(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    access_pc_from_overworld(env.console, context, true);

    //  The stamp card, or the menu.
    StampVisit visit;
    {
        SelectionArrowWatcher add_arrow(
            COLOR_YELLOW, &env.console.overlay(), SelectionArrowType::RIGHT, ADD_STAMP_BOX
        );
        SelectionArrowWatcher menu_arrow(
            COLOR_YELLOW, &env.console.overlay(), SelectionArrowType::DOWN, PC_CHALLENGES_BOX
        );
        context.wait_for_all_requests();
        const int ret = wait_until(env.console, context, 5000ms, {add_arrow, menu_arrow});
        if (ret < 0){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "The PC is open, but neither the stamp card nor the menu is recognised.",
                env.console
            );
        }
        visit.card = ret == 0;
    }
    if (!visit.card){
        env.log("There is no new stamp for this day.");
        exit_pc(env.console, context);
        return visit;
    }

    StampDetector today(COLOR_YELLOW, Stamp::MEW, TODAYS_STAMP_BOX, &env.console.overlay());
    for (int c = 0; c < LOOKS; c++){
        const VideoSnapshot screen = env.console.video().snapshot();
        if (screen){
            visit.mew |= today.detect(screen);
            visit.before = std::max(visit.before, count_mew_stamps(screen));
            visit.picture = small_picture(extract_box_reference(screen, TODAYS_STAMP_BOX));
        }
        context.wait_for(LOOK_EVERY);
    }
    today.reset_state();
    env.log(
        std::string(visit.mew ? "Today's stamp is Mew." : "Today's stamp is not Mew.") +
        " On the card: " + std::to_string(visit.before) + " of Mew.",
        visit.mew ? COLOR_GREEN : COLOR_BLACK
    );
    if (visit.mew && visit.before < MewStampPlan::STAMPS_ON_CARD){
        add_mew(env, context, visit);
    }
    exit_pc(env.console, context);
    return visit;
}


void MewStamps::open_date_window(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    go_home(env.console, context);
    home_to_date_time(env.console, context, true);

    DateChangeWatcher window(env.console);
    const int ret = run_until<ProControllerContext>(
        env.console, context,
        [](ProControllerContext& scope){
            pbf_press_button(scope, BUTTON_A, 80ms, 5000ms);
        },
        {window}
    );
    if (ret < 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            "The window of the date does not open. Is \"Synchronize Clock via Internet\" turned off?",
            env.console
        );
    }
    context.wait_for(250ms);    //  Wait for it to finish loading.
}

void MewStamps::set_day(SingleSwitchProgramEnvironment& env, ProControllerContext& context, MewStampPlan::Day day){
    env.log("The date becomes " + day_text(day) + ".");
    const std::chrono::year_month_day date(day);
    DateTime noon;
    noon.year = (int16_t)(int)date.year();
    noon.month = (int8_t)(unsigned)date.month();
    noon.day = (int8_t)(unsigned)date.day();
    noon.hour = 12;
    noon.minute = 0;
    noon.second = 0;

    DateReader reader(env.console);
    reader.set_date(env.program_info(), env.console, context, noon);
    pbf_press_button(context, BUTTON_A, 160ms, 240ms);
    pbf_press_button(context, BUTTON_HOME, 160ms, ConsoleSettings::instance().SETTINGS_TO_HOME_DELAY0);
    context.wait_for_all_requests();
    resume_game_from_home(env.console, context, false);
}


void MewStamps::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    assert_16_9_720p_min(env.logger(), env.console);

    MewStamps_Descriptor::Stats& stats = env.current_stats<MewStamps_Descriptor::Stats>();

    MewStampPlan::Options options;
    options.new_card = NEW_CARD;
    options.cash_in = CASH_IN;
    options.cards = NUM_CARDS;
    options.visits = MAX_VISITS;
    MewStampPlan plan(options);

    //  First the PC, before anything is changed: without it there is nothing to do.
    StampVisit visit = visit_pc(env, context);

    //  What day it is.
    open_date_window(env, context);
    MewStampPlan::Step step;
    {
        DateReader reader(env.console);
        const DateTime now = reader.read_date(env.logger(), env.console.video().snapshot()).second;
        const std::chrono::year_month_day date{
            std::chrono::year(now.year), std::chrono::month((unsigned)now.month), std::chrono::day((unsigned)now.day)
        };
        if (now.year < 2000 || now.month < 1 || now.day < 1 || !date.ok()){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "The date of the Switch cannot be read. Nothing was changed.",
                env.console
            );
        }
        const MewStampPlan::Day today = MewStampPlan::game_day(MewStampPlan::Day(date), now.hour);
        env.log("The day of the game is " + day_text(today) + ".");
        step = plan.start(today, visit);
    }

    using Do = MewStampPlan::Do;
    bool window_open = true;
    while (step.what == Do::VISIT || step.what == Do::CASH_IN){
        if (step.what == Do::CASH_IN){
            send_program_notification(
                env, NOTIFICATION_FULL, COLOR_GREEN,
                "The stamp card has five Mew stamps",
                {{"Next:", "It is cashed in on the next Friday."}}, "",
                env.console.video().snapshot()
            );
        }

        if (!window_open){
            open_date_window(env, context);
        }
        window_open = false;
        set_day(env, context, step.day);
        stats.days++;
        env.update_stats();
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        visit = visit_pc(env, context);
        step = plan.next(visit);
        stats.cards = plan.cards();
        env.update_stats();
    }

    std::string end;
    switch (step.what){
    case Do::CARDS_DONE:
        end = "Cards cashed in: " + std::to_string(plan.cards()) + ". The new card is empty.";
        break;
    case Do::CARD_FULL:
        end = "The stamp card has five Mew stamps. Open the PC on the next Friday or later to cash it in.";
        send_program_notification(
            env, NOTIFICATION_FULL, COLOR_GREEN,
            "The stamp card has five Mew stamps",
            {{"Next:", "Open the PC on the next Friday or later to cash it in."}}, "",
            env.console.video().snapshot()
        );
        break;
    case Do::TOO_MANY_VISITS:
        end = "The number of days to look at is reached.";
        break;
    case Do::ONE_DAY_LEFT:
        pbf_press_button(context, BUTTON_HOME, 160ms, 1000ms);
        context.wait_for_all_requests();
        throw UserSetupError(
            env.logger(),
            "This is the last day of this week's card, so there is no other day of it to go to. The date was not "
            "changed. Turn on \"Start with a new card\", or start the program on another day."
        );
    case Do::NO_NEW_STAMPS:
        end = "The game gives no new stamps for these days any more, so this way does not work. The date was set "
            "back to days that had their stamp already. Cloud Island Reset collects Mew stamps without changing the date.";
        break;
    case Do::SAME_STAMPS:
        end = "The same stamps come back on the same days, so setting the date back does not help. Cloud Island "
            "Reset collects Mew stamps without changing the date.";
        break;
    case Do::CASH_IN_NOT_SEEN:
        end = "The card had five Mew stamps, but on the next Friday the PC opened without a new card. Look at the "
            "stamp card in the PC yourself.";
        break;
    case Do::CARD_STILL_FULL:
        end = "The card had five Mew stamps, but on the next Friday there are still Mew stamps on it: it was not "
            "cashed in. Look at the stamp card in the PC yourself.";
        break;
    case Do::CLOCK_ENDS:
        end = "The date is almost at 2060, where the clock of the Switch ends. Set the right date and start again.";
        break;
    case Do::VISIT:
    case Do::CASH_IN:
        break;
    }
    if (step.what != Do::CARDS_DONE && step.what != Do::CARD_FULL && step.what != Do::TOO_MANY_VISITS){
        stats.errors++;
        env.update_stats();
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::NO_ERROR_REPORT, end, env.console);
    }

    env.log(end, COLOR_BLUE);
    if (window_open){
        //  Nothing was changed; back to the game.
        pbf_press_button(context, BUTTON_HOME, 160ms, ConsoleSettings::instance().SETTINGS_TO_HOME_DELAY0);
        context.wait_for_all_requests();
        resume_game_from_home(env.console, context, false);
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, end);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



//
//  Tests
//

namespace{

using Day = MewStampPlan::Day;
using Do = MewStampPlan::Do;

Day day_of(int year, unsigned month, unsigned day){
    return Day(std::chrono::year_month_day{
        std::chrono::year(year), std::chrono::month(month), std::chrono::day(day)
    });
}

//  A game to play the plan against: one stamp for each day, the card, and the
//  Friday. The stamps come from a list of numbers; 0 is Mew.
struct MadeUpGame{
    enum class Back{
        NEW,        //  A day that comes back has a new stamp.
        NOTHING,    //  It has none any more.
        SAME,       //  It has the same one.
    };
    Back back = Back::NEW;
    uint32_t one_in = 6;
    bool cashes_in = true;

    int mew = 0;
    int others = 0;
    Day card_until;
    uint32_t cashed = 0;
    int cashed_mew = 0;
    uint32_t seed = 1;
    std::map<Day, uint32_t> seen;

    uint32_t random(){
        seed = seed * 1103515245u + 12345u;
        return (seed >> 16) & 0x7fff;
    }
    StampVisit visit(Day day){
        StampVisit ret;
        if (day > card_until && cashes_in){
            cashed++;
            cashed_mew = mew;
            mew = 0;
            others = 0;
            card_until = MewStampPlan::next_friday(day) - std::chrono::days(1);
        }
        const bool again = seen.contains(day);
        uint32_t stamp = random() % one_in;
        if (again && back == Back::NOTHING){
            return ret;
        }
        if (again && back == Back::SAME){
            stamp = seen[day];
        }
        seen[day] = stamp;
        ret.card = true;
        ret.mew = stamp == 0;
        ret.before = mew;
        ret.picture.assign(12, (uint8_t)(stamp * 40));
        if (ret.mew){
            if (mew + others < 5){
                mew++;
            }else if (others > 0){
                others--;
                mew++;
            }else{
                ret.all_mew = true;
            }
            ret.after = mew;
        }
        return ret;
    }
};


class Test_PokopiaMewStamps : public UnitTest{
public:
    Test_PokopiaMewStamps()
        : UnitTest("PokemonPokopia::MewStamps")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += "Wrong: " + what + ". ";
            }
        };

        //  The days. 2026-12-25 is a Friday.
        check(MewStampPlan::next_friday(day_of(2026, 12, 25)) == day_of(2027, 1, 1), "from a Friday to the next");
        check(MewStampPlan::next_friday(day_of(2026, 12, 31)) == day_of(2027, 1, 1), "from a Thursday to the Friday");
        check(MewStampPlan::next_friday(day_of(2026, 12, 27)) == day_of(2027, 1, 1), "from a Sunday to the Friday");
        check(MewStampPlan::game_day(day_of(2026, 12, 25), 4) == day_of(2026, 12, 24), "at 4 it is still Thursday");
        check(MewStampPlan::game_day(day_of(2026, 12, 25), 5) == day_of(2026, 12, 25), "at 5 it is Friday");

        struct Result{
            Do end = Do::VISIT;
            uint32_t visits = 0;
            uint32_t cards = 0;
            std::vector<Day> days;
        };
        auto play = [&](const MewStampPlan::Options& options, MadeUpGame& game, Day today){
            Result ret;
            game.card_until = MewStampPlan::next_friday(today) - std::chrono::days(1);
            MewStampPlan plan(options);
            MewStampPlan::Step step = plan.start(today, game.visit(today));
            while ((step.what == Do::VISIT || step.what == Do::CASH_IN) && ret.days.size() < 100000){
                ret.days.emplace_back(step.day);
                step = plan.next(game.visit(step.day));
            }
            ret.end = step.what;
            ret.visits = plan.visits();
            ret.cards = plan.cards();
            return ret;
        };

        //  A Sunday: up to Thursday, back to Sunday, and in the end the Friday.
        {
            MadeUpGame game;
            const Result result = play({}, game, day_of(2026, 12, 27));
            check(result.end == Do::CARDS_DONE && result.cards == 1 && game.cashed == 1 && game.cashed_mew == 5,
                "one card with five of Mew is cashed in");
            check(result.days.size() > 6 && result.days[0] == day_of(2026, 12, 28) &&
                result.days[3] == day_of(2026, 12, 31) && result.days[4] == day_of(2026, 12, 27),
                "the days go round");
            bool inside = true;
            for (size_t c = 0; c + 1 < result.days.size(); c++){
                inside &= result.days[c] >= day_of(2026, 12, 27) && result.days[c] <= day_of(2026, 12, 31);
            }
            check(inside && !result.days.empty() && result.days.back() == day_of(2027, 1, 1),
                "no day outside of the card before the Friday");
        }
        //  Other stamps on the card make place.
        {
            MadeUpGame game;
            game.mew = 1;
            game.others = 4;
            const Result result = play({}, game, day_of(2026, 12, 25));
            check(result.end == Do::CARDS_DONE && game.cashed_mew == 5, "a card with other stamps on it");
        }
        //  Not cashed in, as asked.
        {
            MadeUpGame game;
            MewStampPlan::Options options;
            options.cash_in = false;
            const Result result = play(options, game, day_of(2026, 12, 27));
            check(result.end == Do::CARD_FULL && game.mew == 5 && game.cashed == 0, "the full card is left alone");
        }
        //  Full already.
        {
            MadeUpGame game;
            game.mew = 5;
            const Result result = play({}, game, day_of(2026, 12, 31));
            check(result.end == Do::CARDS_DONE && result.days == std::vector<Day>{day_of(2027, 1, 1)},
                "a full card goes to the Friday at once, also on a Thursday");
        }
        //  A new card, and three of them.
        {
            MadeUpGame game;
            game.others = 3;
            MewStampPlan::Options options;
            options.new_card = true;
            options.cards = 3;
            options.visits = 0;
            const Result result = play(options, game, day_of(2026, 12, 31));
            check(result.end == Do::CARDS_DONE && result.cards == 3 && game.cashed == 4 && game.cashed_mew == 5,
                "three new cards after the old one");
            check(!result.days.empty() && result.days[0] == day_of(2027, 1, 1), "it begins at the Friday");
            check(!result.days.empty() && result.days.back() == day_of(2027, 1, 22), "and ends three weeks later");
        }
        //  Thursday.
        {
            MadeUpGame game;
            const Result result = play({}, game, day_of(2026, 12, 31));
            check(result.end == Do::ONE_DAY_LEFT && result.days.empty(), "on a Thursday nothing is changed");
        }
        //  Games in which going back does not help.
        {
            MadeUpGame game;
            game.back = MadeUpGame::Back::NOTHING;
            game.one_in = 1000;
            const Result result = play({}, game, day_of(2026, 12, 25));
            check(result.end == Do::NO_NEW_STAMPS && result.visits == 13,
                "no new stamps: " + std::to_string(result.visits));
        }
        {
            MadeUpGame game;
            game.back = MadeUpGame::Back::SAME;
            game.seed = 7;
            game.one_in = 1000;
            const Result result = play({}, game, day_of(2026, 12, 25));
            check(result.end == Do::SAME_STAMPS && result.visits == 20,
                "the same stamps: " + std::to_string(result.visits));
        }
        //  The Friday brings no new card.
        {
            MadeUpGame game;
            game.cashes_in = false;
            const Result result = play({}, game, day_of(2026, 12, 27));
            check(result.end == Do::CARD_STILL_FULL && result.cards == 0, "the card is still there");

            MewStampPlan plan{MewStampPlan::Options()};
            StampVisit full;
            full.card = true;
            full.before = 5;
            check(plan.start(day_of(2026, 12, 27), full).what == Do::CASH_IN, "full at the first visit");
            check(plan.next(StampVisit()).what == Do::CASH_IN_NOT_SEEN, "no card to be seen on the Friday");
        }
        //  Limits.
        {
            MadeUpGame game;
            game.one_in = 30000;
            game.seed = 3;
            MewStampPlan::Options options;
            options.visits = 40;
            const Result result = play(options, game, day_of(2026, 12, 25));
            check(result.end == Do::TOO_MANY_VISITS && result.visits == 40, "the limit");
            MadeUpGame late;
            check(play({}, late, day_of(2059, 12, 31)).end == Do::CLOCK_ENDS, "the last year of the clock");
        }

        //  The pictures: the real Mew stamp and arrow of the resources, on a drawn card.
        const std::vector<ImageFloatBox> places{
            {0.057, 0.1625, 0, 0}, {0.109, 0.568, 0, 0}, {0.257, 0.291, 0, 0}, {0.3965, 0.570, 0, 0}, {0.496, 0.206, 0, 0},
        };
        for (const size_t height : {(size_t)1080, (size_t)720}){
            const size_t width = height * 16 / 9;
            const ImageRGB32 file(RESOURCE_PATH() + "PokemonPokopia/MewStamp.png");
            const ImageRGB32 stamp = OpenCV_scale_image(file, file.width() * height / 1080, file.height() * height / 1080);
            ImageRGB32 screen(width, height);
            screen.fill(0xff3060a0);
            check(count_mew_stamps(screen) == 0, "an empty card");
            for (size_t c = 0; c < places.size(); c++){
                const size_t left = (size_t)((places[c].x + 0.0835) * (double)width) - stamp.width() / 2;
                const size_t top = (size_t)((places[c].y + 0.15) * (double)height) - stamp.height() / 2;
                for (size_t y = 0; y < stamp.height(); y++){
                    for (size_t x = 0; x < stamp.width(); x++){
                        const uint32_t pixel = stamp.pixel(x, y);
                        screen.pixel(left + x, top + y) = (pixel >> 24) >= 128 ? (pixel | 0xff000000) : 0xfff4f0e6;
                    }
                }
                const int count = count_mew_stamps(screen);
                check(count == (int)c + 1,
                    std::to_string(c + 1) + " of Mew at " + std::to_string(height) + ": " + std::to_string(count));
            }
        }
        {
            ImageRGB32 a(100, 80);
            a.fill(0xff204060);
            ImageRGB32 b = a.copy();
            for (size_t y = 20; y < 50; y++){
                for (size_t x = 20; x < 60; x++){
                    b.pixel(x, y) = 0xffe0c040;
                }
            }
            check(picture_difference(small_picture(a), small_picture(a)) == 0, "the same picture");
            check(picture_difference(small_picture(a), small_picture(b)) > MewStampPlan::SAME_PICTURE, "another picture");
            check(picture_difference({}, small_picture(a)) == 1, "no picture");
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_PokopiaMewStamps(UnitTestDatabase& database){
    database.add<Test_PokopiaMewStamps>();
}



}
}
}
