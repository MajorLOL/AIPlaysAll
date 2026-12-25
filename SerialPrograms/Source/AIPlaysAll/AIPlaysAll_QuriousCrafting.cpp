/*  AIPlaysAll Monster Hunter Rise: Sunbreak - Qurious Crafting
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  After sunbreak-augment-automation
 *  (https://github.com/pace-menggoyang/sunbreak-augment-automation), MIT
 *  License, Copyright (c) 2026 pace-menggoyang.
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <random>
#include <opencv2/imgproc.hpp>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageRGB32_OpenCV.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "AIPlaysAll_QuriousCrafting.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;


namespace{

//  A screen counts after this many looks in a row.
constexpr int LOOKS = 2;

//  Seconds.
constexpr double RESULTS_SHOWN = 0.6;       //  they fade in
constexpr double MATERIALS_SHOWN = 0.7;
constexpr double PRESS_AGAIN = 2.0;         //  the same screen is still there
constexpr double RESULTS_AGAIN = 3.0;
constexpr double MATERIALS_AGAIN = 4.0;
constexpr double CURSOR_AGAIN = 1.2;
constexpr double MAX_RESULTS_WAIT = 30;
constexpr double MAX_UNCLEAR = 8;
constexpr double MAX_NO_ANSWERS = 6;

constexpr int MAX_PRESSES = 4;
constexpr int MAX_MATERIALS = 5;
constexpr int MAX_ERRORS = 5;
//  About one roll in six has no skills. This many in a row means that the
//  program does not see them.
constexpr uint32_t MAX_EMPTY = 40;

//  Of 255: an answer that is lit, and one that stands still.
constexpr double LIT = 12;
constexpr double STILL = 4;

double colour_change(const QuriousColour& x, const QuriousColour& y){
    double most = 0;
    for (size_t c = 0; c < x.size(); c++){
        most = std::max(most, std::abs(x[c] - y[c]));
    }
    return most;
}

double seconds_now(){
    return std::chrono::duration<double>(current_time().time_since_epoch()).count();
}

}



bool QuriousWishes::has(QuriousWant want) const{
    return std::any_of(list.begin(), list.end(), [=](const QuriousWish& wish){ return wish.want == want; });
}

QuriousVerdict judge_qurious(const QuriousWishes& wishes, const std::vector<QuriousRow>& rows){
    auto gained = [&](const std::string& skill){
        int levels = 0;
        for (const QuriousRow& row : rows){
            levels += row.skill == skill && row.gained() ? row.value.levels : 0;
        }
        return levels;
    };

    for (const QuriousWish& wish : wishes.list){
        if (wish.want != QuriousWant::KEEP){
            continue;
        }
        for (const QuriousRow& row : rows){
            if (row.skill == wish.skill && row.lost()){
                return {false, wish.skill + " goes down"};
            }
        }
    }
    int one_of = 0;
    for (const QuriousWish& wish : wishes.list){
        const bool enough = gained(wish.skill) >= wish.levels;
        if (wish.want == QuriousWant::MUST && !enough){
            return {false, "no " + wish.skill + " +" + std::to_string(wish.levels)};
        }
        one_of += wish.want == QuriousWant::ONE_OF && enough ? 1 : 0;
    }
    if (wishes.has(QuriousWant::ONE_OF) && one_of < wishes.one_of){
        return {
            false,
            std::to_string(one_of) + " of \"One of these\", " + std::to_string(wishes.one_of) + " asked for"
        };
    }
    return {true, "this is what you asked for"};
}

bool qurious_row_matters(const QuriousWishes& wishes, const QuriousRow& row){
    if (row.clear()){
        return false;
    }
    if (row.skill.empty()){
        return true;
    }
    return std::any_of(wishes.list.begin(), wishes.list.end(), [&](const QuriousWish& wish){
        return wish.skill == row.skill;
    });
}



//  Press this on the screen that is there now, and again after a while if it
//  does not go away.
QuriousStep QuriousLoop::press(QuriousDo what, double now, double again_after, int times){
    if (m_presses >= times){
        return {
            QuriousDo::STOP_STUCK,
            std::string("\"") + qurious_screen_name(m_screen) + "\" does not go away"
        };
    }
    m_pressed_on = m_screen;
    m_presses++;
    m_next_press = now + again_after;
    return {what, m_presses == 1 ? "" : std::string("Again: ") + qurious_screen_name(m_screen)};
}

void QuriousLoop::new_roll(){
    m_rejected = false;
    m_page = 1;
    m_page_presses = 0;
    m_page_since = 0;
    m_text.clear();
}

QuriousStep QuriousLoop::materials(double now){
    if (m_paid){
        return now - m_since < MAX_RESULTS_WAIT
            ? QuriousStep{}
            : QuriousStep{QuriousDo::STOP_STUCK, "the materials were paid, and the results did not come"};
    }
    //  "Keep the previous results?" has to come first. It could be there and not
    //  be read, and an A would take the roll.
    if (m_rejected && m_answers == 0){
        return now - m_since < MAX_NO_ANSWERS
            ? QuriousStep{}
            : QuriousStep{
                QuriousDo::STOP_STUCK,
                "\"Keep the previous results?\" did not come, or cannot be read. If it is there, choose \"Yes\" "
                "yourself to keep the armor as it was"
            };
    }
    if (now - m_since < MATERIALS_SHOWN){
        return {};
    }
    if (m_max_rolls != 0 && m_rolls >= m_max_rolls){
        return {QuriousDo::STOP_LIMIT, std::to_string(m_rolls) + " rolls without what you asked for"};
    }
    if (m_presses >= MAX_MATERIALS){
        return {
            QuriousDo::STOP_STUCK,
            "no question came after choosing the materials. Are there enough materials and zenny, is the game in "
            "English, and is the list of materials of Qurious Armor Crafting open?"
        };
    }
    new_roll();
    //  Every second time only A: auto-select could take the materials out again.
    return press(m_presses % 2 == 1 ? QuriousDo::PRESS_A : QuriousDo::PRESS_MATERIALS, now, MATERIALS_AGAIN, MAX_MATERIALS);
}

//  To "Keep the previous results?", with the cursor on "No".
QuriousStep QuriousLoop::reject(double now){
    m_rejected = true;
    m_rejected_text = m_text;
    m_yes.reset();
    m_no.reset();
    m_lefts = 0;
    m_answers = 0;
    return press(QuriousDo::PRESS_B, now, RESULTS_AGAIN, MAX_PRESSES);
}

QuriousStep QuriousLoop::results(const QuriousView& view, double now){
    m_paid = false;
    if (m_rejected){
        //  Again only if the question is not over the page: there B is "No",
        //  and that takes the roll.
        if (!view.gap && describe_qurious(view.rows) == m_rejected_text){
            return reject(now);
        }
        return now - std::max(m_since, m_next_press) < MAX_NO_ANSWERS
            ? QuriousStep{}
            : QuriousStep{
                QuriousDo::STOP_STUCK,
                "something is over the results that cannot be read. If it is \"Keep the previous results?\", choose "
                "\"Yes\" yourself to keep the armor as it was"
            };
    }
    if (now - m_since < RESULTS_SHOWN){
        return {};
    }

    //  The page that was turned to.
    if (view.page != m_page){
        if (m_page_presses < MAX_PRESSES){
            m_page_presses++;
            m_next_press = now + PRESS_AGAIN;
            return {QuriousDo::PRESS_R, "Again: the next page"};
        }
        return {
            QuriousDo::STOP_FOUND,
            "Page 1 is what you asked for. The next page did not come, so look there yourself whether a skill goes "
            "down that must not"
        };
    }

    //  The same a few times in a row. The skills come a bit after the page.
    const std::string text = describe_qurious(view.rows);
    m_same = text == m_text ? m_same + 1 : 1;
    m_text = text;
    const bool unclear = view.gap || std::any_of(view.rows.begin(), view.rows.end(), [&](const QuriousRow& row){
        return qurious_row_matters(m_wishes, row);
    });
    if (unclear){
        m_same = 0;
        return now - std::max(m_since, m_page_since) < MAX_UNCLEAR
            ? QuriousStep{}
            : QuriousStep{QuriousDo::STOP_STUCK, "these results cannot be read well: " + text};
    }
    if (m_same < (view.rows.empty() ? 2 * LOOKS : LOOKS)){
        return {};
    }

    QuriousVerdict verdict;
    if (m_page == 1){
        m_rolls++;
        m_empty_rolls += view.rows.empty() ? 1 : 0;
        m_empty_in_a_row = view.rows.empty() ? m_empty_in_a_row + 1 : 0;
        if (m_empty_in_a_row >= MAX_EMPTY){
            return {
                QuriousDo::STOP_STUCK,
                std::to_string(MAX_EMPTY) + " rolls in a row without any skill. That is not bad luck: the program "
                "does not see the skills, or this kind of augment has none"
            };
        }
        verdict = judge_qurious(m_wishes, view.rows);
    }else{
        //  What comes is on page 1. The later pages only have what goes.
        QuriousWishes keep;
        for (const QuriousWish& wish : m_wishes.list){
            if (wish.want == QuriousWant::KEEP){
                keep.list.push_back(wish);
            }
        }
        verdict = judge_qurious(keep, view.rows);
    }
    const std::string why = (m_page == 1 ? "Roll " + std::to_string(m_rolls) : "Page " + std::to_string(m_page))
        + ": " + text + ". ";

    if (!verdict.good){
        QuriousStep step = reject(now);
        step.why = why + "Not taken: " + verdict.why + ".";
        return step;
    }
    if (m_page < view.pages && m_wishes.has(QuriousWant::KEEP)){
        m_page++;
        m_page_presses = 1;
        m_page_since = now;
        m_next_press = now + PRESS_AGAIN;
        m_text.clear();
        m_same = 0;
        return {QuriousDo::PRESS_R, why + "Good so far, on to page " + std::to_string(m_page) + "."};
    }
    return {QuriousDo::STOP_FOUND, why + "This is what you asked for"};
}

//  "No" would take the roll, so A only follows when the cursor is on "Yes".
QuriousStep QuriousLoop::keep_previous(const QuriousView& view, double now){
    if (!m_rejected){
        return {
            QuriousDo::STOP_STUCK,
            "the game asks whether to keep the previous results, but the program did not judge this roll. Answer it "
            "yourself"
        };
    }

    bool on_yes = m_lefts > 0;
    if (m_check_cursor){
        if (!view.yes || !view.no){
            return now - m_since < MAX_NO_ANSWERS
                ? QuriousStep{}
                : QuriousStep{
                    QuriousDo::STOP_STUCK, "\"Yes\" and \"No\" cannot be read on \"Keep the previous results?\""
                };
        }
        if (m_lefts == 0){
            //  Only once the question has faded in.
            const bool still = m_yes && m_no
                && colour_change(*m_yes, *view.yes) < STILL && colour_change(*m_no, *view.no) < STILL;
            m_yes = view.yes;
            m_no = view.no;
            if (!still){
                return now - m_since < MAX_NO_ANSWERS
                    ? QuriousStep{}
                    : QuriousStep{QuriousDo::STOP_STUCK, "\"Keep the previous results?\" does not stand still"};
            }
        }else{
            on_yes = colour_change(*m_yes, *view.yes) >= LIT && colour_change(*m_no, *view.no) >= LIT;
        }
    }

    m_pressed_on = m_screen;
    if (on_yes){
        if (m_answers > 0 && now < m_next_press){
            return {};
        }
        if (m_answers >= MAX_PRESSES){
            return {QuriousDo::STOP_STUCK, "\"Keep the previous results?\" does not go away"};
        }
        m_answers++;
        m_next_press = now + PRESS_AGAIN;
        return {QuriousDo::PRESS_A, m_answers == 1 ? "" : "Again: Keep the previous results?"};
    }
    //  The picture is a bit behind the press.
    if (m_lefts > 0 && now < m_next_press){
        return {};
    }
    if (m_lefts >= MAX_PRESSES){
        return {
            QuriousDo::STOP_STUCK,
            "the cursor does not go to \"Yes\" on \"Keep the previous results?\". Choose \"Yes\" yourself to keep the "
            "armor as it was"
        };
    }
    m_lefts++;
    m_next_press = now + CURSOR_AGAIN;
    return {QuriousDo::PRESS_LEFT, m_lefts == 1 ? "" : "Again: to \"Yes\""};
}

QuriousStep QuriousLoop::look(const QuriousView& view, double now){
    if (view.screen != m_screen || m_looks == 0){
        m_screen = view.screen;
        m_looks = 1;
        m_since = now;
        m_same = 0;
        //  Back on the screen of the last press, with nothing in between that
        //  took one: that was a look that failed.
        if (m_pressed_on != view.screen){
            m_presses = 0;
            m_next_press = 0;
        }
        return {};
    }
    m_looks++;
    if (m_looks < LOOKS){
        return {};
    }
    if (m_screen == QuriousScreen::ASK_KEEP){
        return keep_previous(view, now);
    }
    if (now < m_next_press){
        return {};
    }
    switch (m_screen){
    case QuriousScreen::OTHER:
        return materials(now);
    case QuriousScreen::RESULTS:
        return results(view, now);
    case QuriousScreen::ASK_PROCEED:
        //  The cursor is on "Yes".
        new_roll();
        m_paid = true;
        return press(QuriousDo::PRESS_A, now, PRESS_AGAIN, MAX_PRESSES);
    case QuriousScreen::ASK_APPLY:
        //  Never: B is "No".
        return press(QuriousDo::PRESS_B, now, PRESS_AGAIN, MAX_PRESSES);
    case QuriousScreen::ASK_CONTINUE:
        //  The cursor is on "Yes".
        return press(QuriousDo::PRESS_A, now, PRESS_AGAIN, MAX_PRESSES);
    case QuriousScreen::GAME_ERROR:{
        m_paid = false;
        if (++m_errors > MAX_ERRORS){
            return {QuriousDo::STOP_STUCK, "the game keeps saying that the communication failed"};
        }
        QuriousStep step = press(QuriousDo::PRESS_A, now, PRESS_AGAIN, MAX_PRESSES);
        step.why = "The game says that the communication failed: closed with A.";
        return step;
    }
    case QuriousScreen::ASK_KEEP:
        break;
    }
    return {};
}



namespace{

const EnumDropdownDatabase<QuriousWant>& qurious_want_database(){
    static const EnumDropdownDatabase<QuriousWant> database{
        {QuriousWant::MUST,     "must",     "Must come"},
        {QuriousWant::ONE_OF,   "one-of",   "One of these"},
        {QuriousWant::KEEP,     "keep",     "Must not go down"},
    };
    return database;
}

std::shared_ptr<const StringSelectDatabase> qurious_skill_database(){
    static const std::shared_ptr<const StringSelectDatabase> database
        = std::make_shared<const StringSelectDatabase>(create_string_select_database(qurious_skills()));
    return database;
}

}

QuriousWishRow::QuriousWishRow(EditableTableOption& parent_table)
    : EditableTableRow(parent_table)
    , skill(qurious_skill_database(), LockMode::LOCK_WHILE_RUNNING, "Weakness Exploit")
    , want(qurious_want_database(), LockMode::LOCK_WHILE_RUNNING, QuriousWant::MUST)
    , levels(LockMode::LOCK_WHILE_RUNNING, 1, 1, 2)
{
    PA_ADD_OPTION(skill);
    PA_ADD_OPTION(want);
    PA_ADD_OPTION(levels);
}
std::unique_ptr<EditableTableRow> QuriousWishRow::clone() const{
    std::unique_ptr<QuriousWishRow> ret(new QuriousWishRow(parent()));
    ret->skill.set_by_index(skill.index());
    ret->want.set(want);
    ret->levels.set(levels);
    return ret;
}

QuriousWishTable::QuriousWishTable()
    : EditableTableOption_t<QuriousWishRow>(
        "<b>The skills you want:</b><br>"
        "The program stops at the first roll with every \"Must come\", enough of \"One of these\", and no \"Must not go "
        "down\" that went down. Other skills may come and go.",
        LockMode::LOCK_WHILE_RUNNING
    )
{
    std::vector<std::unique_ptr<EditableTableRow>> rows;
    rows.emplace_back(std::make_unique<QuriousWishRow>(*this));
    set_default(std::move(rows));
    restore_defaults();
}
std::vector<std::string> QuriousWishTable::make_header() const{
    return {"Skill", "Wish", "Levels at least"};
}
std::vector<QuriousWish> QuriousWishTable::wishes() const{
    std::vector<QuriousWish> list;
    for (const std::unique_ptr<QuriousWishRow>& row : copy_snapshot()){
        list.push_back({row->skill.slug(), row->want, (uint8_t)row->levels});
    }
    return list;
}



QuriousCrafting_Descriptor::QuriousCrafting_Descriptor()
    : SingleSwitchProgramDescriptor(
        "MonsterHunterRise:QuriousCrafting",
        "Monster Hunter Rise", "Qurious Crafting",
        "",
        "Augment an armor piece again and again until the skills come that you want.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct QuriousCrafting_Descriptor::Stats : public StatsTracker{
    Stats()
        : rolls(m_stats["Rolls"])
        , empty(m_stats["Without skills"])
        , found(m_stats["Found"])
    {
        m_display_order.emplace_back("Rolls");
        m_display_order.emplace_back("Without skills");
        m_display_order.emplace_back("Found");
    }

    std::atomic<uint64_t>& rolls;
    std::atomic<uint64_t>& empty;
    std::atomic<uint64_t>& found;
};
std::unique_ptr<StatsTracker> QuriousCrafting_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> QuriousCrafting_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<QuriousCrafting>();
}


QuriousCrafting::QuriousCrafting()
    : HOW_TO(
        "<b>Before you start:</b> put the game in English. At the smithy, open Qurious Crafting, then Qurious "
        "Armor Crafting, choose the armor piece and the kind of augment, and stop at the list of materials. "
        "Nothing may be chosen in that list yet. Then start this program.<br><br>"
        "Each roll costs materials and zenny, also the ones that are not taken. The program keeps the armor as "
        "it was after every roll that is not what you want. At a good roll it stops with the results on the "
        "screen: press A and choose \"Yes\" yourself to apply them. The program never does that for you.<br><br>"
        "Loading the save again does not change the results that come: the game has them in a fixed row. So the "
        "only way is to roll on.<br><br>"
        "Experimental: not tried on a Switch yet. It reads the screen the way the project "
        "sunbreak-augment-automation does, which was made for the game on a PC. Try \"Only read\" first."
    )
    , ONLY_READ(
        "<b>Only read:</b><br>Press nothing, and say in the log what is on the screen. Do one roll by hand while "
        "it runs, and compare the log with the skills that you see. The pictures go to "
        "Screenshots/QuriousCrafting.",
        LockMode::LOCK_WHILE_RUNNING, false
    )
    , ONE_OF(
        "<b>How many of \"One of these\":</b><br>How many of the skills with that wish must come in the same roll.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 3
    )
    , MAX_ROLLS(
        "<b>Stop after this many rolls:</b><br>0 goes on until the materials are gone.",
        LockMode::LOCK_WHILE_RUNNING,
        300, 0, 60000
    )
    , AUTO_SELECT(
        "<b>Button that chooses the materials for you:</b><br>The game shows it at the bottom of the list of "
        "materials.",
        {
            {AutoSelect::X,     "x",        "X"},
            {AutoSelect::Y,     "y",        "Y"},
            {AutoSelect::L,     "l",        "L"},
            {AutoSelect::R,     "r",        "R"},
            {AutoSelect::MINUS, "minus",    "-"},
            {AutoSelect::PLUS,  "plus",     "+"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        AutoSelect::X
    )
    , WAIT_MS(
        "<b>Wait after a press (ms):</b><br>Before the program looks at the screen again.",
        LockMode::LOCK_WHILE_RUNNING,
        300, 100, 3000
    )
    , CHECK_CURSOR(
        "<b>Check the cursor on \"Keep the previous results?\":</b><br>Press A only when the picture shows that "
        "the cursor went to \"Yes\". Turn this off only if the program says that the cursor does not go there "
        "while it does.",
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , NOTIFICATION_FOUND("Augment found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_FOUND,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(ONLY_READ);
    PA_ADD_OPTION(WISHES);
    PA_ADD_OPTION(ONE_OF);
    PA_ADD_OPTION(MAX_ROLLS);
    PA_ADD_OPTION(AUTO_SELECT);
    PA_ADD_OPTION(WAIT_MS);
    PA_ADD_OPTION(CHECK_CURSOR);
    PA_ADD_OPTION(NOTIFICATIONS);
}


void QuriousCrafting::only_read(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    const std::string folder = SCREENSHOTS_PATH() + "QuriousCrafting/" + now_to_filestring() + "-";
    env.log("Only reading: nothing is pressed. Stop the program when you have seen enough.", COLOR_BLUE);
    std::string last;
    int pictures = 0;
    while (true){
        context.wait_for(Milliseconds(200));
        const VideoSnapshot screen = env.console.video().snapshot();
        if (!screen){
            continue;
        }
        const QuriousView view = read_qurious(*screen.frame);
        std::string text = std::string("Screen: ") + qurious_screen_name(view.screen);
        if (view.screen == QuriousScreen::RESULTS){
            text += ", page " + std::to_string(view.page) + " of " + std::to_string(view.pages) + ": "
                + describe_qurious(view.rows);
            text += view.gap ? " (a row was not read)" : "";
        }
        if (text == last){
            continue;
        }
        last = text;
        env.log(text, view.screen == QuriousScreen::OTHER ? COLOR_BLACK : COLOR_BLUE);
        auto colour = [](const std::optional<QuriousColour>& answer){
            return answer
                ? std::to_string((int)(*answer)[0]) + " " + std::to_string((int)(*answer)[1]) + " "
                    + std::to_string((int)(*answer)[2])
                : std::string("not found");
        };
        if (view.yes || view.no){
            env.log("The colour at \"Yes\": " + colour(view.yes) + ", at \"No\": " + colour(view.no));
        }
        if (pictures < 200){
            pictures++;
            screen.frame->save(folder + std::to_string(pictures) + ".png");
        }
    }
}

void QuriousCrafting::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    QuriousCrafting_Descriptor::Stats& stats = env.current_stats<QuriousCrafting_Descriptor::Stats>();
    if (ONLY_READ){
        only_read(env, context);
        return;
    }

    QuriousWishes wishes;
    wishes.list = WISHES.wishes();
    wishes.one_of = (uint8_t)ONE_OF;
    if (!wishes.has(QuriousWant::MUST) && !wishes.has(QuriousWant::ONE_OF)){
        throw UserSetupError(env.logger(), "Fill in at least one skill with \"Must come\" or \"One of these\".");
    }
    const auto others = std::count_if(wishes.list.begin(), wishes.list.end(), [](const QuriousWish& wish){
        return wish.want == QuriousWant::ONE_OF;
    });
    if (others > 0 && others < wishes.one_of){
        throw UserSetupError(
            env.logger(), "Fewer skills have \"One of these\" than must come in the same roll: no roll would be good."
        );
    }

    Button auto_select = BUTTON_X;
    switch ((AutoSelect)AUTO_SELECT){
    case AutoSelect::X:     auto_select = BUTTON_X; break;
    case AutoSelect::Y:     auto_select = BUTTON_Y; break;
    case AutoSelect::L:     auto_select = BUTTON_L; break;
    case AutoSelect::R:     auto_select = BUTTON_R; break;
    case AutoSelect::MINUS: auto_select = BUTTON_MINUS; break;
    case AutoSelect::PLUS:  auto_select = BUTTON_PLUS; break;
    }
    const Milliseconds hold(80);
    const Milliseconds wait((uint16_t)WAIT_MS);

    QuriousLoop loop(wishes, (uint16_t)MAX_ROLLS, CHECK_CURSOR);
    uint32_t rolls = 0;
    uint32_t empty = 0;
    while (true){
        context.wait_for_all_requests();
        context.wait_for(Milliseconds(50));
        const VideoSnapshot screen = env.console.video().snapshot();
        if (!screen){
            continue;
        }
        const double now = seconds_now();
        const QuriousStep step = loop.look(read_qurious(*screen.frame), now);

        stats.rolls += loop.rolls() - rolls;
        stats.empty += loop.empty_rolls() - empty;
        if (loop.rolls() != rolls){
            rolls = loop.rolls();
            empty = loop.empty_rolls();
            env.update_stats();
            send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
        }
        if (!step.why.empty() && step.what != QuriousDo::STOP_STUCK){
            env.log(step.why, step.what == QuriousDo::STOP_FOUND ? COLOR_GREEN : COLOR_BLACK);
        }

        switch (step.what){
        case QuriousDo::WAIT:
            break;
        case QuriousDo::PRESS_MATERIALS:
            pbf_press_button(context, auto_select, hold, wait);
            pbf_press_button(context, BUTTON_A, hold, wait);
            break;
        case QuriousDo::PRESS_A:
            pbf_press_button(context, BUTTON_A, hold, wait);
            break;
        case QuriousDo::PRESS_B:
            pbf_press_button(context, BUTTON_B, hold, wait);
            break;
        case QuriousDo::PRESS_LEFT:
            pbf_press_dpad(context, DPAD_LEFT, hold, wait);
            break;
        case QuriousDo::PRESS_R:
            pbf_press_button(context, BUTTON_R, hold, wait);
            break;
        case QuriousDo::STOP_FOUND:
            stats.found++;
            env.update_stats();
            env.log("Press A and choose \"Yes\" to apply it.", COLOR_GREEN);
            send_program_notification(
                env, NOTIFICATION_FOUND, COLOR_GREEN,
                "Augment found", {{"Result:", step.why}}, "Press A and choose \"Yes\" to apply it.", *screen.frame, true
            );
            send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
            return;
        case QuriousDo::STOP_LIMIT:
            send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
            return;
        case QuriousDo::STOP_STUCK:
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "Qurious Crafting stopped: " + step.why + ".",
                env.console
            );
        }
    }
}



namespace{

//  The smithy of the game, as far as the loop sees it. It takes a press only
//  when nothing moves, and can lose one.
class MadeUpSmithy{
public:
    MadeUpSmithy(std::vector<QuriousView> rolls, uint32_t seed, double lost)
        : m_rolls(std::move(rolls)), m_random(seed), m_lost(lost)
    {}

    QuriousView look(double now) const{
        if (now < m_moves_until){
            return {};
        }
        QuriousView view;
        if (m_not_read == m_screen){
            view.screen = m_read_as;
            return view;
        }
        const QuriousColour lit{190, 170, 90};
        const QuriousColour dark{40, 38, 36};
        view.screen = m_screen;
        if (m_screen == QuriousScreen::RESULTS && m_roll > 0){
            const double shown = now - m_moves_until;
            const QuriousView& roll = m_rolls[m_roll - 1];
            if (m_page == 1){
                view = roll;
            }else{
                view.rows = m_later;
            }
            view.screen = QuriousScreen::RESULTS;
            view.page = m_page;
            //  The skills come after the page.
            if (shown < 0.4){
                view.rows.clear();
            }
        }
        if (m_screen == QuriousScreen::ASK_KEEP){
            view.yes = m_on_yes ? lit : dark;
            view.no = m_on_yes ? dark : lit;
        }
        return view;
    }
    void press(QuriousDo what, double now){
        if (what == QuriousDo::PRESS_MATERIALS){
            key('X', now);
            key('A', now + 0.4);
            return;
        }
        key(
            what == QuriousDo::PRESS_A ? 'A' : what == QuriousDo::PRESS_B ? 'B'
                : what == QuriousDo::PRESS_LEFT ? '<' : 'R',
            now
        );
    }

    //  What a roll that was not wanted must never do.
    bool m_took_a_roll = false;
    size_t m_roll = 0;
    std::vector<QuriousRow> m_later;
    QuriousScreen m_screen = QuriousScreen::OTHER;
    //  A question that is never read, and what is seen in its place.
    std::optional<QuriousScreen> m_not_read;
    QuriousScreen m_read_as = QuriousScreen::OTHER;

private:
    void go(QuriousScreen screen, double now, double moves){
        m_screen = screen;
        m_moves_until = now + moves;
    }
    void key(char key, double now){
        if (now < m_moves_until || std::uniform_real_distribution<double>(0, 1)(m_random) < m_lost){
            return;
        }
        switch (m_screen){
        case QuriousScreen::OTHER:
            if (key == 'X'){
                m_materials = !m_materials;
            }
            if (key == 'A' && m_materials){
                go(QuriousScreen::ASK_PROCEED, now, 0.2);
            }
            break;
        case QuriousScreen::ASK_PROCEED:
            if (key == 'A' && m_roll < m_rolls.size()){
                m_roll++;
                m_page = 1;
                m_materials = false;
                go(QuriousScreen::RESULTS, now, 1.1);
            }
            break;
        case QuriousScreen::RESULTS:
            if (key == 'B'){
                m_on_yes = false;
                go(QuriousScreen::ASK_KEEP, now, 0.2);
            }else if (key == 'A'){
                go(QuriousScreen::ASK_APPLY, now, 0.2);
            }else if (key == 'R' && m_roll > 0 && m_page < m_rolls[m_roll - 1].pages){
                m_page++;
                m_moves_until = now + 0.2;
            }
            break;
        case QuriousScreen::ASK_KEEP:
            if (key == '<'){
                m_on_yes = !m_on_yes;
            }else if (key == 'A' || key == 'B'){
                m_took_a_roll |= !m_on_yes || key == 'B';
                go(QuriousScreen::ASK_CONTINUE, now, 0.2);
            }
            break;
        case QuriousScreen::ASK_APPLY:
            m_took_a_roll |= key == 'A';
            go(QuriousScreen::RESULTS, now, 0.2);
            break;
        case QuriousScreen::ASK_CONTINUE:
        case QuriousScreen::GAME_ERROR:
            if (key == 'A'){
                go(QuriousScreen::OTHER, now, 0.3);
            }
            break;
        }
    }

    std::vector<QuriousView> m_rolls;
    std::mt19937 m_random;
    double m_lost;
    double m_moves_until = 0;
    bool m_materials = false;
    bool m_on_yes = false;
    int m_page = 1;
};

QuriousRow made_up_row(const std::string& skill, int levels){
    return {
        skill, skill,
        levels == 0
            ? QuriousValue{QuriousValue::Kind::GONE, 0}
            : QuriousValue{QuriousValue::Kind::CHANGE, levels}
    };
}
QuriousView made_up_roll(std::vector<QuriousRow> rows, int pages = 1){
    QuriousView view;
    view.screen = QuriousScreen::RESULTS;
    view.rows = std::move(rows);
    view.pages = pages;
    return view;
}

struct MadeUpRun{
    QuriousDo end = QuriousDo::WAIT;
    std::string why;
    double seconds = 0;
};
//  The loop with that smithy. The picture is a bit behind the game.
MadeUpRun play_smithy(MadeUpSmithy& smithy, QuriousLoop& loop, double behind = 0.2, double max_seconds = 3600){
    std::vector<std::pair<double, QuriousView>> pictures;
    double now = 0;
    while (now < max_seconds){
        pictures.emplace_back(now, smithy.look(now));
        const QuriousView* seen = &pictures.front().second;
        for (const auto& picture : pictures){
            seen = picture.first <= now - behind ? &picture.second : seen;
        }
        const QuriousStep step = loop.look(*seen, now);
        switch (step.what){
        case QuriousDo::WAIT:
            break;
        case QuriousDo::STOP_FOUND:
        case QuriousDo::STOP_LIMIT:
        case QuriousDo::STOP_STUCK:
            return {step.what, step.why, now};
        default:
            smithy.press(step.what, now);
            now += step.what == QuriousDo::PRESS_MATERIALS ? 0.76 : 0.38;
        }
        now += 0.1;
        if (pictures.size() > 20){
            pictures.erase(pictures.begin(), pictures.begin() + 10);
        }
    }
    return {QuriousDo::WAIT, "it did not end", now};
}


//  The text of a level, drawn the way the game writes it.
cv::Mat draw_level(const std::string& text, const cv::Scalar& colour, int tall){
    const int line = std::max(2, tall / 7);
    cv::Mat image(tall * 5 / 2, tall * 13 / 2, CV_8UC4, cv::Scalar(24, 22, 22, 255));
    const int top = tall * 3 / 4;
    int x = tall;
    auto stroke = [&](double x0, double y0, double x1, double y1){
        cv::line(
            image,
            {x + (int)std::lround(x0 * tall), top + (int)std::lround(y0 * tall)},
            {x + (int)std::lround(x1 * tall), top + (int)std::lround(y1 * tall)},
            colour, line, cv::LINE_8
        );
    };
    for (char c : text){
        switch (c){
        case 'L': stroke(0, 0, 0, 1); stroke(0, 1, 0.5, 1); x += tall * 3 / 4; break;
        case 'v': stroke(0, 0.35, 0.25, 1); stroke(0.25, 1, 0.5, 0.35); x += tall * 7 / 10; break;
        case ' ': x += tall / 2; break;
        case '+': stroke(0, 0.6, 0.55, 0.6); stroke(0.275, 0.33, 0.275, 0.88); x += tall * 4 / 5; break;
        case '-': stroke(0, 0.6, 0.45, 0.6); x += tall * 4 / 5; break;
        case '1': stroke(0, 0.15, 0.18, 0); stroke(0.18, 0, 0.18, 1); x += tall / 2; break;
        case '2':
            stroke(0, 0.2, 0.15, 0); stroke(0.15, 0, 0.4, 0); stroke(0.4, 0, 0.5, 0.25); stroke(0.5, 0.25, 0, 1);
            stroke(0, 1, 0.5, 1); x += tall * 4 / 5;
            break;
        case 'N': stroke(0, 0, 0, 1); stroke(0, 0, 0.6, 1); stroke(0.6, 0, 0.6, 1); x += tall * 9 / 10; break;
        case 'o':
        case 'e':
            stroke(0, 0.4, 0.4, 0.4); stroke(0, 0.4, 0, 1); stroke(0, 1, 0.4, 1); stroke(0.4, 0.4, 0.4, 1);
            x += tall * 7 / 10;
            break;
        case 'n': stroke(0, 0.4, 0.4, 0.4); stroke(0, 0.4, 0, 1); stroke(0.4, 0.4, 0.4, 1); x += tall * 7 / 10; break;
        }
    }
    return image;
}
ImageViewRGB32 view_of(const cv::Mat& image){
    return ImageViewRGB32((uint32_t*)image.data, image.step, image.cols, image.rows);
}


class Test_QuriousCrafting : public UnitTest{
public:
    Test_QuriousCrafting()
        : UnitTest("AIPlaysAll::QuriousCrafting - the skills, the levels, the wishes and the loop")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        //  The names. A letter that was read wrong or missed never makes
        //  another skill of it.
        check(qurious_skills().size() == 142, "the skills: " + std::to_string(qurious_skills().size()));
        for (const std::string& skill : qurious_skills()){
            check(find_qurious_skill(skill) == skill, skill + " is read as " + find_qurious_skill(skill));
            for (size_t c = 0; c < skill.size(); c++){
                std::string wrong = skill;
                wrong[c] = 'q';
                std::string found = find_qurious_skill(wrong);
                check(found.empty() || found == skill, wrong + " is read as " + found);
                wrong = skill;
                wrong.erase(c, 1);
                found = find_qurious_skill(wrong);
                check(found.empty() || found == skill, wrong + " is read as " + found);
            }
        }
        check(find_qurious_skill("0ffensive Guard") == "Offensive Guard", "a zero for an O");
        check(find_qurious_skill("weakness exploit") == "Weakness Exploit", "without capitals");
        check(find_qurious_skill("Skills").empty() && find_qurious_skill("").empty(), "no skill");
        check(find_qurious_skill("Fire Resistance").empty(), "not a skill of the list: " + find_qurious_skill("Fire Resistance"));
        check(qurious_says("Requires materials and 6,000z.", "requires materials"), "a question with more words");
        check(qurious_says("Keep the prevlous resuIts?", "keep the previous results"), "two letters wrong");
        check(!qurious_says("Apply results?", "keep the previous results"), "another question");
        check(!qurious_says("", "apply results"), "nothing");

        //  The levels.
        const cv::Scalar green(76, 164, 108, 255);
        const cv::Scalar gold(48, 143, 193, 255);
        const cv::Scalar red(67, 72, 187, 255);
        using Kind = QuriousValue::Kind;
        for (int tall : {12, 17, 24, 34}){
            auto level = [&](const std::string& text, const cv::Scalar& colour, Kind kind, int levels){
                const cv::Mat drawn = draw_level(text, colour, tall);
                const QuriousValue value = read_qurious_value(view_of(drawn));
                check(
                    value.kind == kind && value.levels == levels,
                    "\"" + text + "\" of " + std::to_string(tall) + " high: kind " + std::to_string((int)value.kind)
                        + ", " + std::to_string(value.levels)
                );
            };
            level("Lv +1", green, Kind::CHANGE, 1);
            level("Lv +2", green, Kind::CHANGE, 2);
            level("Lv +1", gold, Kind::CHANGE, 1);
            level("Lv +2", gold, Kind::CHANGE, 2);
            level("Lv -1", red, Kind::CHANGE, -1);
            level("Lv -2", red, Kind::CHANGE, -2);
            level("None", red, Kind::GONE, 0);
            level("Lv +", green, Kind::UNCLEAR, 0);
            level("", green, Kind::BLANK, 0);
            level("Lv +1", cv::Scalar(230, 230, 230, 255), Kind::BLANK, 0);
        }
        {
            //  A sparkle over the sign and the number.
            cv::Mat drawn = draw_level("Lv +1", green, 24);
            const int x = drawn.cols * 66 / 100;
            cv::line(drawn, {x - 12, 32}, {x + 12, 32}, cv::Scalar(210, 170, 240, 255), 2);
            cv::line(drawn, {x, 20}, {x, 44}, cv::Scalar(210, 170, 240, 255), 2);
            const QuriousValue value = read_qurious_value(view_of(drawn));
            check(value.kind == Kind::CHANGE && value.levels == 1, "with a sparkle: " + std::to_string(value.levels));
        }

        //  The page of the results.
        {
            cv::Mat page(1080, 1920, CV_8UC4, cv::Scalar(24, 22, 22, 255));
            std::vector<QuriousLine> lines{
                {"Augmentation Results", 0.31, 0.12, 0.43, 0.15},
                {"Defense", 0.42, 0.30, 0.46, 0.32},
                {"Skills", 0.47, 0.482, 0.50, 0.502},
            };
            const std::vector<std::pair<std::string, std::string>> rows{
                {"Artillery", "Lv +1"}, {"Diversion", "Lv +2"}, {"Critical Boost", "None"},
            };
            double y = 0.5242;
            for (const auto& row : rows){
                lines.push_back({row.first, 0.4215, y - 0.01, 0.48, y + 0.01});
                const cv::Mat drawn = draw_level(row.second, row.second == "None" ? red : green, 16);
                drawn(cv::Rect(12, 6, 80, 26)).copyTo(page(cv::Rect(1056, (int)((y + 0.0355) * 1080) - 13, 80, 26)));
                y += 0.0681;
            }
            QuriousView view = look_at_qurious(view_of(page), lines);
            check(view.screen == QuriousScreen::RESULTS && !view.gap && view.pages == 1, "the page of the results");
            check(describe_qurious(view.rows) == "Artillery +1, Diversion +2, Critical Boost gone",
                "its rows: " + describe_qurious(view.rows));
            lines.push_back({"L 1 / 2 R", 0.46, 0.215, 0.54, 0.235});
            check(look_at_qurious(view_of(page), lines).pages == 2, "two pages");
            lines.erase(lines.begin() + 4);
            view = look_at_qurious(view_of(page), lines);
            check(view.gap && view.unread.size() == 1 && std::abs(view.unread[0] - 0.5923) < 0.005,
                "a row that was missed: " + std::to_string(view.unread.size()));
            {
                //  Without the word above them, the first row is where it always is.
                std::vector<QuriousLine> less = lines;
                less.pop_back();
                less.erase(less.begin() + 2, less.begin() + 4);
                view = look_at_qurious(view_of(page), less);
                check(view.gap && view.rows.size() == 1 && view.unread.size() == 2, "the first rows were missed");
                less.push_back({"O", 0.41, 0.53, 0.42, 0.55});
                check(look_at_qurious(view_of(page), less).rows.size() == 1, "an icon that was read as a letter");
                less.push_back({"Yes", 0.44, 0.56, 0.46, 0.58});
                check(look_at_qurious(view_of(page), less).screen == QuriousScreen::OTHER, "a question that was not read");
            }
            {
                std::vector<QuriousLine> less = lines;
                less.erase(less.begin() + 4);
                view = look_at_qurious(view_of(page), less);
                check(view.gap && view.rows.size() == 1, "the last rows were missed");
                less.erase(less.begin() + 3);
                view = look_at_qurious(view_of(page), less);
                check(view.gap && view.rows.empty(), "every row was missed");
            }
            lines.push_back({"Keep the previous results?", 0.4, 0.49, 0.6, 0.51});
            lines.push_back({"Yes", 0.44, 0.56, 0.46, 0.58});
            lines.push_back({"No", 0.54, 0.56, 0.56, 0.58});
            view = look_at_qurious(view_of(page), lines);
            check(view.screen == QuriousScreen::ASK_KEEP && view.yes && view.no, "a question over it");
            check(look_at_qurious(view_of(page), {}).screen == QuriousScreen::OTHER, "no text at all");
        }

        //  The wishes.
        QuriousWishes wishes;
        wishes.list = {
            {"Weakness Exploit", QuriousWant::MUST, 1},
            {"Attack Boost", QuriousWant::ONE_OF, 1},
            {"Critical Eye", QuriousWant::ONE_OF, 2},
            {"Burst", QuriousWant::KEEP, 1},
        };
        auto good = [&](std::vector<QuriousRow> rows){ return judge_qurious(wishes, rows).good; };
        check(good({made_up_row("Weakness Exploit", 1), made_up_row("Attack Boost", 1)}), "one must and one of the others");
        check(good({made_up_row("Weakness Exploit", 2), made_up_row("Critical Eye", 2), made_up_row("Guard", 0)}),
            "more than asked for, and another skill gone");
        check(!good({made_up_row("Weakness Exploit", 1), made_up_row("Critical Eye", 1)}), "too few levels");
        check(!good({made_up_row("Weakness Exploit", 1)}), "none of the others");
        check(!good({made_up_row("Attack Boost", 1), made_up_row("Critical Eye", 2)}), "not the one that must");
        check(!good({made_up_row("Weakness Exploit", 1), made_up_row("Attack Boost", 1), made_up_row("Burst", -1)}),
            "a skill went down that must not");
        check(!good({made_up_row("Weakness Exploit", 1), made_up_row("Attack Boost", 1), made_up_row("Burst", 0)}),
            "a skill is gone that must not");
        check(!good({}), "no skills");
        QuriousRow dim = made_up_row("Guard", 1);
        dim.value.kind = Kind::UNCLEAR;
        check(!qurious_row_matters(wishes, dim), "an unclear level of a skill that nobody asked for");
        dim.skill = "Critical Eye";
        check(qurious_row_matters(wishes, dim), "an unclear level of a wish");
        dim.skill.clear();
        check(qurious_row_matters(wishes, dim), "an unknown name");

        //  The loop.
        const std::vector<QuriousRow> no_good{made_up_row("Weakness Exploit", 1), made_up_row("Guard", 0)};
        const std::vector<QuriousRow> yes_good{made_up_row("Weakness Exploit", 1), made_up_row("Attack Boost", 2)};
        std::vector<QuriousView> rolls;
        for (int c = 0; c < 30; c++){
            rolls.push_back(made_up_roll(c % 6 == 5 ? std::vector<QuriousRow>{} : no_good));
        }
        rolls.push_back(made_up_roll(yes_good));
        for (uint32_t seed = 0; seed < 40; seed++){
            //  From no press lost to one in five.
            MadeUpSmithy smithy(rolls, seed, 0.005 * seed);
            QuriousLoop loop(wishes, 0, true);
            const MadeUpRun run = play_smithy(smithy, loop);
            const std::string name = "run " + std::to_string(seed) + ": ";
            check(!smithy.m_took_a_roll, name + "it took a roll that is not good");
            if (seed < 10){
                check(run.end == QuriousDo::STOP_FOUND, name + run.why);
            }
            if (run.end == QuriousDo::STOP_FOUND){
                check(smithy.m_roll == 31 && loop.rolls() == 31 && loop.empty_rolls() == 5,
                    name + "stopped at roll " + std::to_string(smithy.m_roll) + ", counted " + std::to_string(loop.rolls()));
                check(smithy.m_screen == QuriousScreen::RESULTS, name + "the results are not on the screen any more");
            }else{
                check(run.end == QuriousDo::STOP_STUCK, name + run.why);
            }
        }
        {
            //  As many rolls as were asked for.
            MadeUpSmithy smithy(rolls, 1, 0);
            QuriousLoop loop(wishes, 4, true);
            const MadeUpRun run = play_smithy(smithy, loop);
            check(run.end == QuriousDo::STOP_LIMIT && smithy.m_roll == 4, "four rolls: " + run.why);
        }
        {
            //  No materials left.
            MadeUpSmithy smithy({}, 1, 0);
            QuriousLoop loop(wishes, 0, true);
            const MadeUpRun run = play_smithy(smithy, loop);
            check(run.end == QuriousDo::STOP_STUCK && run.seconds < 60, "no materials: " + run.why);
        }
        {
            //  The second page: there a skill is gone that must not.
            MadeUpSmithy smithy({made_up_roll(yes_good, 2), made_up_roll(yes_good)}, 1, 0);
            smithy.m_later = {made_up_row("Burst", 0)};
            QuriousLoop loop(wishes, 0, true);
            const MadeUpRun run = play_smithy(smithy, loop);
            check(run.end == QuriousDo::STOP_FOUND && smithy.m_roll == 2, "page 2: roll " + std::to_string(smithy.m_roll));
            check(!smithy.m_took_a_roll, "page 2: it took the roll");
        }
        {
            //  A row that cannot be read is not guessed at.
            QuriousView dull = made_up_roll({dim});
            MadeUpSmithy smithy({dull}, 1, 0);
            QuriousLoop loop(wishes, 0, true);
            const MadeUpRun run = play_smithy(smithy, loop);
            check(run.end == QuriousDo::STOP_STUCK && smithy.m_screen == QuriousScreen::RESULTS, "an unclear row: " + run.why);
        }
        for (QuriousScreen as : {QuriousScreen::OTHER, QuriousScreen::RESULTS}){
            //  "Keep the previous results?" cannot be read: no A and no B there.
            MadeUpSmithy smithy(rolls, 1, 0);
            smithy.m_not_read = QuriousScreen::ASK_KEEP;
            smithy.m_read_as = as;
            QuriousLoop loop(wishes, 0, true);
            const MadeUpRun run = play_smithy(smithy, loop);
            const std::string name = std::string("the question is read as ") + qurious_screen_name(as) + ": ";
            check(run.end == QuriousDo::STOP_STUCK && !smithy.m_took_a_roll, name + run.why);
            check(smithy.m_screen == QuriousScreen::ASK_KEEP, name + "it is not on the screen any more");
        }
        for (QuriousScreen not_read : {QuriousScreen::ASK_PROCEED, QuriousScreen::ASK_CONTINUE}){
            //  These start on "Yes": the program gets past them, and still
            //  judges every roll.
            MadeUpSmithy smithy(rolls, 1, 0);
            smithy.m_not_read = not_read;
            QuriousLoop loop(wishes, 0, true);
            const MadeUpRun run = play_smithy(smithy, loop);
            check(
                run.end == QuriousDo::STOP_FOUND && smithy.m_roll == 31 && loop.rolls() == 31 && !smithy.m_took_a_roll,
                std::string("without \"") + qurious_screen_name(not_read) + "\": roll " + std::to_string(smithy.m_roll)
                    + ", " + run.why
            );
        }
        {
            //  Nothing but rolls without skills.
            MadeUpSmithy smithy(std::vector<QuriousView>(100, made_up_roll({})), 1, 0);
            QuriousLoop loop(wishes, 0, true);
            const MadeUpRun run = play_smithy(smithy, loop);
            check(run.end == QuriousDo::STOP_STUCK && smithy.m_roll == MAX_EMPTY, "only empty rolls: " + run.why);
        }
        {
            //  The question is there from the start: not the program's.
            QuriousLoop loop(wishes, 0, true);
            QuriousView view;
            view.screen = QuriousScreen::ASK_KEEP;
            loop.look(view, 0);
            check(loop.look(view, 0.3).what == QuriousDo::STOP_STUCK, "a question that the program did not open");
            view.screen = QuriousScreen::ASK_APPLY;
            loop.look(view, 1);
            check(loop.look(view, 1.3).what == QuriousDo::PRESS_B, "a roll is never applied");
            view.screen = QuriousScreen::GAME_ERROR;
            loop.look(view, 2);
            check(loop.look(view, 2.3).what == QuriousDo::PRESS_A, "an error of the game is closed");
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_QuriousCrafting(UnitTestDatabase& database){
    database.add<Test_QuriousCrafting>();
}



}
}
