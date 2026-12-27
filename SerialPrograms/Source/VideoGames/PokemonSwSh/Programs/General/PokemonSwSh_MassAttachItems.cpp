/*  Mass Attach Items
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: gives the same item to every Pokemon in a number of boxes, like the program with this
 *  name for Scarlet and Violet.
 */

#include <cmath>
#include <functional>
#include <numeric>
#include <QString>
#include <QStringList>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Tests/TestUtils.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxEggDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_DialogTriangleDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_MenuRowReader.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_SelectionArrowFinder.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_BoxHelpers.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_GameEntry.h"
#include "PokemonSwSh_MassAttachItems.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;


namespace{

//  The list of the bag. The same box as in Cram-o-matic RNG.
const ImageFloatBox BAG_ARROW(0.465, 0.195, 0.054, 0.570);
//  The menu of a Pokemon in the box, all lines. The first one is where StoragePokemonMenuArrowFinder looks.
const ImageFloatBox MENU_ARROW(0.555, 0.413, 0.177, 0.360);

constexpr size_t MAX_POCKETS = 10;
constexpr size_t MAX_ROWS = 250;
constexpr size_t MAX_FAILURES = 3;


//  Words of letters and digits, in lower case.
QStringList to_words(const std::string& text){
    QStringList ret;
    QString word;
    for (QChar ch : QString::fromStdString(text).normalized(QString::NormalizationForm_KC).toLower()){
        if (ch.isLetterOrNumber() || ch.isMark()){
            word += ch;
        }else if (ch.isSpace() && !word.isEmpty()){
            ret += word;
            word.clear();
        }
    }
    if (!word.isEmpty()){
        ret += word;
    }
    return ret;
}

QString digits_of(const QString& text){
    QString ret;
    for (QChar ch : text){
        if (ch.isDigit()){
            ret += ch;
        }
    }
    return ret;
}

//  "x12", "12"
bool is_count(QString word){
    if (word.startsWith('x')){
        word.remove(0, 1);
    }
    return !word.isEmpty() && digits_of(word) == word;
}

}


bool is_line_of_item(const std::string& item, const std::string& row){
    const QStringList wanted = to_words(item);
    QStringList words = to_words(row);
    if (wanted.isEmpty()){
        return false;
    }

    //  The count is behind the name, with or without a space between "x" and the number.
    while (words.size() > wanted.size() && (is_count(words.back()) || words.back() == "x")){
        words.removeLast();
    }
    //  Loose characters before the name.
    for (size_t c = 0; c < 2 && words.size() > wanted.size() && words.front().size() <= 2; c++){
        words.removeFirst();
    }
    if (words.size() != wanted.size()){
        return false;
    }
    if (words == wanted){
        return true;
    }

    //  One wrong letter in a long name is all right, but not in a number, not in the last word and not
    //  the last letter: "Exp. Candy S" is not "Exp. Candy L", also where the game writes no spaces.
    const QString x = wanted.join("");
    const QString y = words.join("");
    return x.size() >= 6
        && x.size() == y.size()
        && x.back() == y.back()
        && (wanted.size() == 1 || wanted.back() == words.back())
        && digits_of(x) == digits_of(y)
        && std::inner_product(x.begin(), x.end(), y.begin(), 0, std::plus<int>(), std::not_equal_to<QChar>()) <= 1;
}



MassAttachItems_Descriptor::MassAttachItems_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSwSh:MassAttachItems",
        STRING_POKEMON + " SwSh", "Mass Attach Items",
        "",
        "Give the same item to every " + STRING_POKEMON + " in one or more boxes.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct MassAttachItems_Descriptor::Stats : public StatsTracker{
    Stats()
        : boxes(m_stats["Boxes"])
        , attached(m_stats["Attached"])
        , had_it(m_stats["Already Had It"])
        , other_item(m_stats["Other Item"])
        , eggs(m_stats["Eggs"])
        , not_read(m_stats["Not Read"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Boxes");
        m_display_order.emplace_back("Attached");
        m_display_order.emplace_back("Already Had It");
        m_display_order.emplace_back("Other Item", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Eggs", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Not Read", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& boxes;
    std::atomic<uint64_t>& attached;
    std::atomic<uint64_t>& had_it;
    std::atomic<uint64_t>& other_item;
    std::atomic<uint64_t>& eggs;
    std::atomic<uint64_t>& not_read;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> MassAttachItems_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



MassAttachItems::MassAttachItems()
    : m_about(
        "<b>What you need:</b><br>"
        "Give the item yourself to the first " + STRING_POKEMON + " of the first box, the one at the top left. "
        "The program reads there which item it is and gives the same item to all the others.<br>"
        "Then open the boxes in the game, go to that box and leave the cursor in it. At the top of the screen, next to X, the first of the three choices must be on: \"Sort " + STRING_POKEMON + "\". "
        "Two boxes next to each other need different names.<br>"
        "The program checks the name of the item in the bag before it gives it, and what the " + STRING_POKEMON + " holds after that. "
        "It stops when the item runs out. Eggs are left alone. It never takes an item away.<br>"
        "It does not save the game.<br>"
        "Not tested on a console yet: the way through the menus is from descriptions of the game."
    )
    , GO_HOME_WHEN_DONE(false)
    , LANGUAGE(
        "<b>Game Language:</b><br>To read the names of the items.",
        PokemonNameReader::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , BOXES(
        "<b>Number of Boxes:</b><br>This box and the ones to the right of it.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 32
    )
    , OTHER_ITEM(
        "<b>A " + STRING_POKEMON + " Holds Something Else:</b>",
        {
            {OtherItem::STOP,   "stop", "Stop"},
            {OtherItem::SKIP,   "skip", "Leave it and go on with the next one"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        OtherItem::STOP
    )
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(m_about);
    PA_ADD_OPTION(START_LOCATION);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(BOXES);
    PA_ADD_OPTION(OTHER_ITEM);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}



std::optional<ImageFloatBox> MassAttachItems::bag_arrow(SingleSwitchProgramEnvironment& env, const ImageViewRGB32& screen){
    if (!screen || find_box_cursor(screen)){
        return std::nullopt;
    }
    SelectionArrowFinder arrow(env.console, BAG_ARROW);
    if (!arrow.detect(screen)){
        return std::nullopt;
    }
    return arrow.last_detection().back();
}

bool MassAttachItems::reads_as_item(
    SingleSwitchProgramEnvironment& env, const ImageViewRGB32& screen, const ImageFloatBox& arrow, std::string& row
){
    //  With and without the small picture before the name.
    for (double skip : {0.0, 0.035}){
        for (const std::string& text : read_menu_row(env.console, LANGUAGE, screen, arrow, 0.900, skip)){
            if (row.empty()){
                row = text;
            }
            if (is_line_of_item(m_item, text)){
                return true;
            }
        }
    }
    return false;
}

//  "row" is what was read, to see whether the arrow still moves.
bool MassAttachItems::is_item_at_arrow(SingleSwitchProgramEnvironment& env, ProControllerContext& context, std::string& row){
    row.clear();
    context.wait_for_all_requests();
    context.wait_for(250ms);
    VideoSnapshot screen = env.console.video().snapshot();
    std::optional<ImageFloatBox> arrow = bag_arrow(env, screen);
    if (!arrow){
        return false;
    }
    if (reads_as_item(env, screen, *arrow, row)){
        //  Look again: the arrow may only just have moved, and A gives what it points to now.
        screen = env.console.video().snapshot();
        arrow = bag_arrow(env, screen);
        std::string again;
        if (arrow && reads_as_item(env, screen, *arrow, again)){
            env.log("Found it in the bag: " + again, COLOR_GREEN);
            return true;
        }
        env.log("The arrow has moved on.", COLOR_ORANGE);
        if (!arrow){
            return false;
        }
        row = std::move(again);
    }
    //  The place of the arrow counts too: two lines can be read the same.
    row += " @" + std::to_string((int)(arrow->y * 100));
    return false;
}

//  Leaves the arrow on the item. False if it is not there.
bool MassAttachItems::find_in_bag(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    std::string row;

    //  The game may remember where you were.
    if (is_item_at_arrow(env, context, row)){
        return true;
    }

    if (m_given != 0){
        //  The same way as the last time.
        for (size_t c = 0; c < m_pockets; c++){
            pbf_press_dpad(context, DPAD_RIGHT, 80ms, 600ms);
        }
        for (size_t c = 0; c < m_rows; c++){
            pbf_press_dpad(context, DPAD_DOWN, 80ms, 200ms);
        }
        if (is_item_at_arrow(env, context, row)){
            return true;
        }
        //  Look around there. When the last one is given away, the line is gone.
        for (size_t c = 0; c < 9; c++){
            pbf_press_dpad(context, c < 3 ? DPAD_UP : DPAD_DOWN, 80ms, 200ms);
            if (is_item_at_arrow(env, context, row)){
                return true;
            }
        }
        return false;
    }

    //  The first time: every line of every pocket.
    for (size_t pocket = 0; pocket < MAX_POCKETS; pocket++){
        if (pocket != 0){
            pbf_press_dpad(context, DPAD_RIGHT, 80ms, 600ms);
        }
        std::string first;
        std::string last;
        for (size_t c = 0; c < MAX_ROWS; c++){
            if (c != 0){
                pbf_press_dpad(context, DPAD_DOWN, 80ms, 200ms);
            }
            if (is_item_at_arrow(env, context, row)){
                m_pockets = pocket;
                m_rows = c;
                return true;
            }
            //  An empty pocket, the end of the list, or back at the top.
            if (row.empty() || row == last || (c > 1 && row == first)){
                break;
            }
            if (c == 0){
                first = row;
            }
            last = row;
        }
    }
    return false;
}


//  From "Move" two lines down to "Check held item", and see that both steps were made. "Release" is in
//  the same menu, so never press A if the arrow is not where it should be.
bool MassAttachItems::go_to_held_item(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    double y[3];
    for (size_t c = 0; c < 3; c++){
        if (c != 0){
            pbf_press_dpad(context, DPAD_DOWN, 80ms, 320ms);
        }
        context.wait_for_all_requests();
        context.wait_for(150ms);
        SelectionArrowFinder arrow(env.console, MENU_ARROW);
        if (!arrow.detect(env.console.video().snapshot())){
            return false;
        }
        const ImageFloatBox box = arrow.last_detection().back();
        y[c] = box.y + box.height * 0.5;
    }
    const double first = y[1] - y[0];
    const double second = y[2] - y[1];
    return first > 0.03 && first < 0.10 && std::abs(first - second) < 0.02;
}


MassAttachItems::GiveResult MassAttachItems::give(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, BoxNavigator& navigator
){
    //  The menu: "Move", "Check summary", "Check held item".
    pbf_press_button(context, BUTTON_A, 120ms, 480ms);
    context.wait_for_all_requests();
    {
        StoragePokemonMenuArrowFinder menu(env.console);
        int ret = wait_until(env.console, context, 4000ms, {menu});
        if (ret != 0){
            env.log("The menu does not come.", COLOR_RED);
            navigator.back_to_box();
            return GiveResult::FAILED;
        }
    }
    if (!go_to_held_item(env, context)){
        env.log("The arrow is not at \"Check held item\".", COLOR_RED);
        navigator.back_to_box();
        return GiveResult::FAILED;
    }
    pbf_press_button(context, BUTTON_A, 120ms, 980ms);

    //  "It can hold an item." with the choice "Give", and then the bag.
    bool in_bag = false;
    size_t choices = 0;
    for (size_t c = 0; c < 10 && !in_bag; c++){
        context.wait_for_all_requests();
        context.wait_for(500ms);
        VideoSnapshot screen = env.console.video().snapshot();
        if (bag_arrow(env, screen)){
            in_bag = true;
        }else if (SelectionArrowFinder(env.console, BoxNavigator::choices_box()).detect(screen)){
            if (choices >= 2){
                break;
            }
            choices++;
            env.log("Choosing \"Give\"...", COLOR_BLUE);
            pbf_press_button(context, BUTTON_A, 120ms, 1380ms);
        }
    }
    if (!in_bag){
        env.log("The bag does not open.", COLOR_RED);
        navigator.back_to_box();
        return GiveResult::FAILED;
    }

    if (!find_in_bag(env, context)){
        env.log("This item is not in the bag: " + m_item, COLOR_RED);
        navigator.back_to_box();
        return GiveResult::NO_ITEM;
    }

    pbf_press_button(context, BUTTON_A, 120ms, 1380ms);

    //  "Your Pokemon is now holding..."
    for (size_t c = 0; c < 4; c++){
        DialogTriangleWatcher message;
        BoxCursorWatcher cursor;
        context.wait_for_all_requests();
        int ret = wait_until(env.console, context, 3000ms, {message, cursor});
        if (ret != 0){
            break;
        }
        pbf_press_button(context, BUTTON_B, 120ms, 880ms);
    }
    navigator.back_to_box();
    return GiveResult::GIVEN;
}


bool MassAttachItems::do_box(SingleSwitchProgramEnvironment& env, ProControllerContext& context, BoxNavigator& navigator){
    MassAttachItems_Descriptor::Stats& stats = env.current_stats<MassAttachItems_Descriptor::Stats>();

    navigator.move_to(0, 0);
    const BoxContent content = read_box_content(navigator.look());
    for (const BoxPlace& place : places_to_visit(content)){
        env.update_stats();
        navigator.move_to(place.row, place.column);
        VideoSnapshot screen = navigator.look();

        if (BoxEggDetector(SlotLocation::BOX, place.row, 100, COLOR_BLUE, place.column).detect(screen)){
            stats.eggs++;
            continue;
        }
        if (!m_panel_seen && !is_box_panel_visible(screen) && change_view_to_stats_or_judge(env.console, context, false)){
            screen = navigator.look();
        }
        HeldItem held = read_held_item(screen);
        if (!is_box_panel_visible(screen) || held.state == HeldItemState::UNKNOWN){
            if (m_item.empty()){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "Can't read which item the first " + STRING_POKEMON + " holds. Press + in the boxes until you see its held item on the right.",
                    env.console
                );
            }
            env.log(place.to_str() + ": nothing in it, or it can't be read.", COLOR_ORANGE);
            stats.not_read++;
            continue;
        }
        m_panel_seen = true;

        //  The first one shows which item to give.
        if (m_item.empty()){
            if (held.state != HeldItemState::ITEM){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "The first " + STRING_POKEMON + " of the box holds nothing. Give it the item that all the others must get, and start again.",
                    env.console
                );
            }
            m_item = read_held_item_name(env.console, LANGUAGE, screen);
            if (to_words(m_item).isEmpty()){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "Can't read the name of the item. Is the Game Language right?",
                    env.console
                );
            }
            m_item_text = std::move(held.text);
            env.log("Giving this item to all: " + m_item, COLOR_PURPLE);
            stats.had_it++;
            continue;
        }

        if (held.state == HeldItemState::ITEM){
            if (held.text.same_as(m_item_text)){
                stats.had_it++;
                continue;
            }
            std::string other = read_held_item_name(env.console, LANGUAGE, screen);
            stats.other_item++;
            env.update_stats();
            if (OTHER_ITEM == OtherItem::STOP){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "The " + STRING_POKEMON + " at " + place.to_str() + " already holds something else: " + other,
                    env.console
                );
            }
            env.log(place.to_str() + " already holds something else: " + other, COLOR_ORANGE);
            continue;
        }

        env.log(place.to_str() + ": giving " + m_item + "...", COLOR_PURPLE);
        GiveResult result = give(env, context, navigator);
        if (result == GiveResult::NO_ITEM){
            return false;
        }

        //  See for yourself what it holds now.
        navigator.move_to(place.row, place.column);
        held = read_held_item(navigator.look());
        if (held.state == HeldItemState::ITEM && held.text.same_as(m_item_text)){
            stats.attached++;
            m_given++;
            m_failures = 0;
            continue;
        }
        stats.errors++;
        env.update_stats();
        if (held.state == HeldItemState::ITEM){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "The " + STRING_POKEMON + " at " + place.to_str() + " got another item than " + m_item + ". Please look what it holds.",
                env.console
            );
        }
        m_failures++;
        env.log("It holds nothing.", COLOR_RED);
        if (m_failures >= MAX_FAILURES){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "Three " + STRING_POKEMON + " in a row did not get the item. The menus of the game are not as I expect.",
                env.console
            );
        }
    }
    stats.boxes++;
    env.update_stats();
    return true;
}


void MassAttachItems::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    assert_16_9_1080p_min(env.console, env.console);

    if (START_LOCATION.start_in_grip_menu()){
        grip_menu_connect_go_home(context);
        resume_game_no_interact(env.console, context, true);
    }else{
        //  Connect the controller.
        require_player(env.console, context, BUTTON_LCLICK);
    }

    m_item.clear();
    m_item_text = TextShape();
    m_panel_seen = false;
    m_given = 0;
    m_failures = 0;
    m_pockets = 0;
    m_rows = 0;

    BoxNavigator navigator(env.console, context);
    navigator.start();

    std::string message = "All boxes are done.";
    const uint32_t boxes = BOXES;
    for (uint32_t c = 0; c < boxes; c++){
        if (c != 0){
            navigator.change_box(true);
        }
        if (!do_box(env, context, navigator)){
            message = m_given == 0
                ? "This item is not in the bag: " + m_item
                : "The item ran out: " + m_item;
            break;
        }
    }
    if (m_item.empty()){
        message = "There is no " + STRING_POKEMON + " in this box.";
    }

    env.log(message, COLOR_PURPLE);
    env.update_stats();
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, message, env.console.video().snapshot());
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}




class Test_MassAttachItems : public UnitTest{
public:
    Test_MassAttachItems()
        : UnitTest("PokemonSwSh::MassAttachItems - names in the bag")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        struct Case{
            const char* item;
            const char* row;
            bool same;
        };
        const Case CASES[] = {
            {"Choice Specs",    "Choice Specs", true},
            {"Choice Specs",    "Choice Specs x3", true},
            {"Choice Specs",    "Choice Specs \u00d7 12", true},
            {"Choice Specs",    "Choice Specs 3", true},
            {"Choice Specs",    "4 Choice Specs", true},
            {"Choice Specs",    "o . Choice Specs", true},
            {"Choice Specs",    "Choice Spec5", false},
            {"Choice Specs",    "Choise Specs", true},
            {"Choice Specs",    "Choice Scarf", false},
            {"Choice Specs",    "Choice Band", false},
            {"Choice Specs",    "", false},
            {"",                "Choice Specs", false},
            {"Potion",          "Super Potion", false},
            {"Potion",          "Potion x 99", true},
            {"Max Potion",      "Potion", false},
            {"Exp. Candy S",    "Exp. Candy S x20", true},
            {"Exp. Candy S",    "Exp. Candy L x20", false},
            {"Exp. Candy XS",   "Exp. Candy S", false},
            {"TR02",            "TR03", false},
            {"HP Up",           "PP Up", false},
            {"Everstone",       "Everstone x1", true},
            {"Everstone",       "Everst0ne", false},
            {"Everstone",       "Everslone", true},
            {"King's Rock",     "Kings Rock x2", true},
            {"\u304d\u305b\u304d\u306e\u30bf\u30cd",    "\u304d\u305b\u304d\u306e\u30bf\u30cd \u00d72", true},
            {"\u3051\u3044\u3051\u3093\u30a2\u30e1S",  "\u3051\u3044\u3051\u3093\u30a2\u30e1S \u00d712", true},
            {"\u3051\u3044\u3051\u3093\u30a2\u30e1S",  "\u3051\u3044\u3051\u3093\u30a2\u30e1L", false},
            {"\u3051\u3044\u3051\u3093\u30a2\u30e1S",  "\u3051\u3044\u3051\u3093\u30a2\u30e1XS", false},
            {"\u30ad\u30ba\u3050\u3059\u308a",  "\u3044\u3044\u30ad\u30ba\u3050\u3059\u308a", false},
        };
        for (const Case& item : CASES){
            TEST_RESULT_COMPONENT_EQUAL_STR(
                is_line_of_item(item.item, item.row), item.same,
                std::string(item.item) + " / " + item.row
            );
        }
        return true;
    }
};

void add_tests_MassAttachItems(UnitTestDatabase& database){
    database.add<Test_MassAttachItems>();
}


}
}
}
