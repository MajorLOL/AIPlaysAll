/*  Find Shinies in the Boxes
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: looks at every Pokemon in a number of boxes, writes down which ones are shiny and can
 *  put these together in a few boxes. It never releases anything.
 */

#include <algorithm>
#include <fstream>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/FilePath.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "Pokemon/Pokemon_NatureChecker.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "Tests/TestUtils.h"
#include "VideoGames/PokemonSwSh/PokemonSwSh_Settings.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxEggDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxGenderDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxNatureDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxScreenReader.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxShinySymbolDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_SelectionArrowFinder.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_BoxHelpers.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_GameEntry.h"
#include "PokemonSwSh_BoxShinyFinder.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;


std::string BoxSlot::to_str() const{
    return "Box " + std::to_string(box) + ", " + place.to_str();
}

std::optional<std::vector<uint32_t>> parse_box_numbers(const std::string& text){
    std::vector<uint32_t> ret;
    uint32_t number = 0;
    bool in_number = false;
    bool after_space = false;
    for (char ch : text + ","){
        if ('0' <= ch && ch <= '9'){
            if (after_space && in_number){
                return std::nullopt;    //  "3 0"
            }
            number = number * 10 + (uint32_t)(ch - '0');
            in_number = true;
            if (number > 99){
                return std::nullopt;
            }
        }else if (ch == ' '){
            after_space = in_number;
        }else if (ch == ','){
            if (!in_number || number == 0){
                return std::nullopt;
            }
            if (std::find(ret.begin(), ret.end(), number) == ret.end()){
                ret.emplace_back(number);
            }
            number = 0;
            in_number = false;
            after_space = false;
        }else{
            return std::nullopt;
        }
    }
    return ret;
}

std::vector<ShinyMove> plan_shiny_moves(
    const std::vector<ShinyInBox>& shinies,
    const std::vector<uint32_t>& target_boxes,
    const std::vector<BoxSlot>& free_slots
){
    std::vector<ShinyMove> ret;
    size_t next = 0;
    for (size_t c = 0; c < shinies.size() && next < free_slots.size(); c++){
        if (std::find(target_boxes.begin(), target_boxes.end(), shinies[c].slot.box) != target_boxes.end()){
            continue;
        }
        ret.emplace_back(ShinyMove{c, free_slots[next]});
        next++;
    }
    return ret;
}



BoxShinyFinder_Descriptor::BoxShinyFinder_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSwSh:BoxShinyFinder",
        STRING_POKEMON + " SwSh", "Find Shinies in the Boxes",
        "",
        "Look at every " + STRING_POKEMON + " in your boxes, make a list of the shinies and, if you want, put them together.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct BoxShinyFinder_Descriptor::Stats : public StatsTracker{
    Stats()
        : boxes(m_stats["Boxes"])
        , pokemon(m_stats["Pokemon"])
        , shinies(m_stats["Shinies"])
        , eggs(m_stats["Eggs"])
        , moved(m_stats["Moved"])
        , not_read(m_stats["Not Read"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Boxes");
        m_display_order.emplace_back("Pokemon");
        m_display_order.emplace_back("Shinies");
        m_display_order.emplace_back("Eggs", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Moved", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Not Read", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& boxes;
    std::atomic<uint64_t>& pokemon;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& eggs;
    std::atomic<uint64_t>& moved;
    std::atomic<uint64_t>& not_read;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> BoxShinyFinder_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



BoxShinyMoveOption::BoxShinyMoveOption()
    : GroupOption(
        "Put the Shinies Together",
        LockMode::LOCK_WHILE_RUNNING,
        GroupOption::EnableMode::DEFAULT_DISABLED
    )
    , TARGET_BOXES(
        false,
        "<b>Move Them to These Boxes:</b><br>"
        "The numbers of the boxes, with commas between them. Only boxes that you already have. A shiny only goes to a slot that is empty, and shinies that are already in one of these boxes stay there. "
        "The program looks after every move whether the shiny arrived, and stops if it did not. It never releases a " + STRING_POKEMON + " and it does not save the game. "
        "Save the game yourself before you start, and look at your boxes before you save again.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "31, 32"
    )
{
    PA_ADD_OPTION(TARGET_BOXES);
}

BoxShinyFinder::BoxShinyFinder()
    : m_about(
        "<b>What you need:</b><br>"
        "Open the boxes in the game and go to the first box that you want to check. Leave the cursor in the box. "
        "At the top of the screen, next to X, the first of the three choices must be on: \"Sort " + STRING_POKEMON + "\". Two boxes next to each other need different names.<br>"
        "The program takes about 30 seconds for a full box. The list is in the log, in the notification and in a text file in the folder "
        "<i>PokemonSwSh-Shinies</i> of your user files.<br>"
        "It does not change anything in your boxes unless you turn on <i>Put the Shinies Together</i>.<br>"
        "Not tested on a console yet."
    )
    , GO_HOME_WHEN_DONE(false)
    , LANGUAGE(
        "<b>Game Language:</b><br>For the names in the list. Without it the list only has the places.",
        PokemonNameReader::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , FIRST_BOX(
        "<b>Number of the First Box:</b><br>The box that is open now. The list counts from here.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 32
    )
    , BOXES(
        "<b>Number of Boxes:</b><br>Check this many boxes, this one and the ones to the right of it.",
        LockMode::LOCK_WHILE_RUNNING,
        8, 1, 32
    )
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(m_about);
    PA_ADD_OPTION(START_LOCATION);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(FIRST_BOX);
    PA_ADD_OPTION(BOXES);
    PA_ADD_OPTION(MOVE);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}



//  After the last box comes the first one. A player starts with 8 boxes and gets more later.
bool BoxShinyFinder::is_first_box_again(const VideoSnapshot& screen) const{
    return m_first_box && !is_another_box(m_first_box, screen);
}

void BoxShinyFinder::go_to_box(SingleSwitchProgramEnvironment& env, BoxNavigator& navigator, uint32_t box){
    while (m_box != box){
        bool right = m_box < box;
        navigator.change_box(right);
        m_box = right ? m_box + 1 : m_box - 1;
        env.log("Now at box " + std::to_string(m_box) + ".");
    }
}

void BoxShinyFinder::go_to_target_box(SingleSwitchProgramEnvironment& env, BoxNavigator& navigator, uint32_t box){
    //  Where the cursor was in the picture of the first box.
    navigator.move_to(2, 0);
    while (m_box != box){
        bool right = m_box < box;
        go_to_box(env, navigator, right ? m_box + 1 : m_box - 1);
        if (m_box != FIRST_BOX && is_first_box_again(navigator.look())){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "You do not have box " + std::to_string(box) + " yet, so nothing was moved. This is the first box again.",
                env.console
            );
        }
    }
}

std::string BoxShinyFinder::describe(SingleSwitchProgramEnvironment& env, const ImageViewRGB32& screen){
    std::string ret;
    if (LANGUAGE != Language::None){
        std::string slug = read_box_species(env.console, LANGUAGE, screen);
        const PokemonNames* names = slug.empty() ? nullptr : get_pokemon_name_nothrow(slug);
        ret = names == nullptr ? "species not read" : names->display_name();
    }

    auto add = [&](const std::string& text){
        ret += (ret.empty() ? "" : ", ") + text;
    };
    StatsHuntGenderFilter gender = BoxGenderDetector().detect(screen);
    if (gender == StatsHuntGenderFilter::Male){
        add("male");
    }else if (gender == StatsHuntGenderFilter::Female){
        add("female");
    }
    NatureReader::Results nature = BoxNatureDetector(env.console).read(env.console, screen);
    if (nature.nature != NatureCheckerValue::UnableToDetect){
        add(NATURE_CHECKER_VALUE_STRINGS().get_string(nature.nature));
    }
    return ret;
}

bool BoxShinyFinder::scan_box(SingleSwitchProgramEnvironment& env, ProControllerContext& context, BoxNavigator& navigator){
    BoxShinyFinder_Descriptor::Stats& stats = env.current_stats<BoxShinyFinder_Descriptor::Stats>();

    std::string box_name = "Box " + std::to_string(m_box);
    //  The label of the cursor covers the name while the cursor is in the first row.
    navigator.move_to(2, 0);
    VideoSnapshot box_screen = navigator.look();
    if (is_first_box_again(box_screen)){
        return false;
    }
    if (LANGUAGE != Language::None){
        box_name += " (" + read_box_name(env.console, LANGUAGE, box_screen) + ")";
    }
    navigator.move_to(0, 0);
    const BoxContent content = read_box_content(navigator.look());
    const std::vector<BoxPlace> places = places_to_visit(content);
    if (stats.boxes == 0 && !places.empty()){
        m_first_box = box_screen;
    }
    env.log(box_name + ": " + std::to_string(places.size()) + " slots are not empty.", COLOR_PURPLE);

    BoxShinySymbolDetector shiny_symbol;
    for (const BoxPlace& place : places){
        const BoxSlot slot{m_box, place};
        navigator.move_to(place.row, place.column);
        VideoSnapshot screen = navigator.look();

        if (BoxEggDetector(SlotLocation::BOX, place.row, 100, COLOR_BLUE, place.column).detect(screen)){
            stats.eggs++;
            env.update_stats();
            continue;
        }
        if (!is_box_panel_visible(screen)){
            //  The panel can be turned off. Try that once. After that it is a slot that only looks
            //  filled, because the Pokemon beside it is wide.
            if (!m_panel_seen && change_view_to_stats_or_judge(env.console, context, false)){
                screen = navigator.look();
            }
            if (!is_box_panel_visible(screen)){
                env.log(slot.to_str() + ": nothing in it, or it can't be read.", COLOR_ORANGE);
                stats.not_read++;
                env.update_stats();
                continue;
            }
        }
        m_panel_seen = true;

        stats.pokemon++;
        if (shiny_symbol.detect(screen)){
            //  Look twice: the panel may still have been changing.
            screen = navigator.look();
            if (is_box_panel_visible(screen) && shiny_symbol.detect(screen)){
                ShinyInBox shiny{slot, describe(env, screen)};
                env.log(
                    "Shiny! " + box_name + ", " + place.to_str() + (shiny.description.empty() ? "" : ": " + shiny.description),
                    COLOR_GREEN
                );
                m_shinies.emplace_back(std::move(shiny));
                stats.shinies++;
            }
        }
        env.update_stats();
    }
    stats.boxes++;
    env.update_stats();
    return true;
}


bool BoxShinyFinder::move_shiny(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, BoxNavigator& navigator,
    const BoxSlot& from, const BoxSlot& to
){
    env.log("Moving the shiny of " + from.to_str() + " to " + to.to_str() + ".", COLOR_PURPLE);
    BoxShinySymbolDetector shiny_symbol;
    const ImageFloatBox SPECIES(0.760, 0.080, 0.150, 0.064);

    //  Is it still there?
    go_to_box(env, navigator, from.box);
    navigator.move_to(from.place.row, from.place.column);
    VideoSnapshot screen = navigator.look();
    if (!is_box_panel_visible(screen) || !shiny_symbol.detect(screen)){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "The shiny is not where it was: " + from.to_str() + ". Nothing was moved this time.",
            env.console
        );
    }
    const TextShape species(screen, SPECIES);

    //  "Move" is the first line of the menu.
    pbf_press_button(context, BUTTON_A, 120ms, 480ms);
    context.wait_for_all_requests();
    {
        StoragePokemonMenuArrowFinder menu(env.console);
        int ret = wait_until(env.console, context, 4000ms, {menu});
        if (ret != 0){
            env.log("The menu does not come. Leaving this one where it is.", COLOR_RED);
            navigator.back_to_box();
            return false;
        }
    }
    context.wait_for(300ms);
    pbf_press_button(context, BUTTON_A, 120ms, GameSettings::instance().BOX_PICKUP_DROP_DELAY0);
    context.wait_for_all_requests();
    context.wait_for(300ms);
    if (navigator.is_something_open()){
        env.log("The game does not let it go. Leaving this one where it is.", COLOR_RED);
        navigator.back_to_box();
        return false;
    }

    //  Carry it. Only drop it on a slot that is empty now.
    navigator.set_holding(true);
    go_to_box(env, navigator, to.box);
    navigator.move_to(to.place.row == 0 ? 2 : 0, to.place.column >= 3 ? 0 : 5);
    BoxContent empty = read_box_empty_slots(navigator.look(), navigator.place());
    if (!empty[box_index(to.place.row, to.place.column)]){
        navigator.fail(ErrorReportMode::SEND_ERROR_REPORT, to.to_str() + " is not empty any more.");
    }
    navigator.move_to(to.place.row, to.place.column);
    context.wait_for_all_requests();
    context.wait_for(300ms);
    pbf_press_button(context, BUTTON_A, 120ms, GameSettings::instance().BOX_PICKUP_DROP_DELAY0);
    context.wait_for_all_requests();
    {
        //  With empty hands the cursor is always seen.
        BoxCursorWatcher cursor;
        if (wait_until(env.console, context, 4000ms, {cursor}) != 0){
            navigator.fail(ErrorReportMode::SEND_ERROR_REPORT, "The shiny did not arrive at " + to.to_str() + ".");
        }
    }

    //  Step aside: if it is still in the hand, the slot is empty now.
    const uint8_t beside = to.place.column == 0 ? 1 : (uint8_t)(to.place.column - 1);
    for (size_t c = 0; c < 2; c++){
        navigator.move_to(to.place.row, beside);
        bool filled = read_box_content(navigator.look())[box_index(to.place.row, to.place.column)];
        navigator.move_to(to.place.row, to.place.column);
        screen = navigator.look();
        if (filled && is_box_panel_visible(screen) && shiny_symbol.detect(screen) && species.same_as(TextShape(screen, SPECIES))){
            env.log("It is there.", COLOR_GREEN);
            navigator.set_holding(false);
            return true;
        }
    }
    navigator.fail(ErrorReportMode::SEND_ERROR_REPORT, "The shiny did not arrive at " + to.to_str() + ".");
}


bool BoxShinyFinder::write_file(SingleSwitchProgramEnvironment& env, const std::string& path) const{
    if (m_shinies.empty()){
        return false;
    }
    Filesystem::create_directories(Filesystem::Path(path).parent_path());
    std::ofstream file(Filesystem::Path(path).stdpath());
    for (const ShinyInBox& shiny : m_shinies){
        file << shiny.slot.to_str();
        if (!shiny.description.empty()){
            file << ": " << shiny.description;
        }
        file << "\n";
    }
    file.close();
    if (!file){
        env.log("Can't write the list to " + path, COLOR_RED);
        return false;
    }
    env.log("The list is in " + path, COLOR_BLUE);
    return true;
}


void BoxShinyFinder::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    BoxShinyFinder_Descriptor::Stats& stats = env.current_stats<BoxShinyFinder_Descriptor::Stats>();

    std::vector<uint32_t> target_boxes;
    if (MOVE.enabled()){
        std::optional<std::vector<uint32_t>> boxes = parse_box_numbers(MOVE.TARGET_BOXES);
        if (!boxes || *std::max_element(boxes->begin(), boxes->end()) > 32){
            throw UserSetupError(env.console, "\"Move Them to These Boxes\" must be numbers from 1 to 32 with commas between them, such as: 31, 32");
        }
        target_boxes = std::move(*boxes);
    }

    assert_16_9_1080p_min(env.console, env.console);

    if (START_LOCATION.start_in_grip_menu()){
        grip_menu_connect_go_home(context);
        resume_game_no_interact(env.console, context, true);
    }else{
        //  Connect the controller.
        require_player(env.console, context, BUTTON_LCLICK);
    }

    m_box = FIRST_BOX;
    m_panel_seen = false;
    m_first_box.clear();
    m_shinies.clear();

    BoxNavigator navigator(env.console, context);
    navigator.start();

    const uint32_t boxes = std::min<uint32_t>(BOXES, 33 - FIRST_BOX);
    if (boxes < BOXES){
        env.log("There is no box after box 32.", COLOR_ORANGE);
    }
    for (uint32_t c = 0; c < boxes; c++){
        go_to_box(env, navigator, FIRST_BOX + c);
        if (scan_box(env, context, navigator)){
            continue;
        }
        env.log("This looks like the first box again, so there are only " + std::to_string(c) + " boxes.", COLOR_ORANGE);
        for (ShinyInBox& shiny : m_shinies){
            shiny.slot.box = (shiny.slot.box - 1) % c + 1;
        }
        m_box = (m_box - 1) % c + 1;
        break;
    }

    env.log("Shinies found: " + std::to_string(m_shinies.size()), COLOR_PURPLE);
    //  Before anything is moved, so that the list is there when something goes wrong.
    const std::string path = USER_FILE_PATH() + "PokemonSwSh-Shinies/" + now_to_filestring() + ".txt";
    bool written = write_file(env, path);
    for (const ShinyInBox& shiny : m_shinies){
        env.log(shiny.slot.to_str() + (shiny.description.empty() ? "" : ": " + shiny.description), COLOR_GREEN);
    }

    size_t stayed = 0;
    if (!target_boxes.empty() && !m_shinies.empty()){
        //  First see where there is room, with empty hands.
        std::vector<BoxSlot> free_slots;
        for (uint32_t box : target_boxes){
            go_to_target_box(env, navigator, box);
            navigator.move_to(0, 0);
            BoxContent content = read_box_content(navigator.look());
            for (size_t c = 0; c < BOX_SIZE; c++){
                if (!content[c]){
                    free_slots.emplace_back(BoxSlot{box, box_place(c)});
                }
            }
        }
        env.log("Free slots: " + std::to_string(free_slots.size()), COLOR_PURPLE);

        size_t failures = 0;
        for (const ShinyMove& move : plan_shiny_moves(m_shinies, target_boxes, free_slots)){
            if (move_shiny(env, context, navigator, m_shinies[move.shiny].slot, move.target)){
                m_shinies[move.shiny].slot = move.target;
                failures = 0;
                stats.moved++;
                env.update_stats();
                continue;
            }
            stats.errors++;
            env.update_stats();
            failures++;
            if (failures >= 3){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "Three shinies in a row can't be moved. The others stay where they are.",
                    env.console
                );
            }
        }
        for (const ShinyInBox& shiny : m_shinies){
            if (std::find(target_boxes.begin(), target_boxes.end(), shiny.slot.box) == target_boxes.end()){
                stayed++;
            }
        }
        written = write_file(env, path);
    }

    std::string message = "Shinies found: " + std::to_string(m_shinies.size());
    if (stayed != 0){
        message += "\nNot moved (no free slot left, or the game did not let them go): " + std::to_string(stayed);
    }
    const size_t MAX_LINES = 30;
    for (size_t c = 0; c < m_shinies.size() && c < MAX_LINES; c++){
        const ShinyInBox& shiny = m_shinies[c];
        message += "\n" + shiny.slot.to_str() + (shiny.description.empty() ? "" : ": " + shiny.description);
    }
    if (m_shinies.size() > MAX_LINES){
        message += "\n...";
    }
    if (written){
        message += "\nThe whole list is in the folder PokemonSwSh-Shinies.";
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, message, env.console.video().snapshot());
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}




class Test_BoxShinyFinder : public UnitTest{
public:
    Test_BoxShinyFinder()
        : UnitTest("PokemonSwSh::BoxShinyFinder - box numbers and moves")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        auto parsed = [](const std::string& text) -> std::string{
            std::optional<std::vector<uint32_t>> boxes = parse_box_numbers(text);
            if (!boxes){
                return "none";
            }
            std::string ret;
            for (uint32_t box : *boxes){
                ret += std::to_string(box) + ";";
            }
            return ret;
        };
        TEST_RESULT_EQUAL_STR(parsed("31, 32"), "31;32;");
        TEST_RESULT_EQUAL_STR(parsed(" 5 "), "5;");
        TEST_RESULT_EQUAL_STR(parsed("5,5,1"), "5;1;");
        for (const char* text : {"", " ", "0", "1,", "1,,2", "1 2", "a", "1-3", "100"}){
            TEST_RESULT_COMPONENT_EQUAL_STR(parsed(text), "none", text);
        }

        auto slot = [](uint32_t box, size_t index){
            return BoxSlot{box, box_place(index)};
        };
        const std::vector<ShinyInBox> shinies{
            {slot(1, 3), "a"}, {slot(2, 0), "b"}, {slot(5, 7), "c"}, {slot(6, 29), "d"},
        };
        //  Box 5 is a target: "c" stays.
        std::vector<ShinyMove> moves = plan_shiny_moves(shinies, {5}, {slot(5, 0), slot(5, 1), slot(5, 2), slot(5, 3)});
        TEST_RESULT_EQUAL_STR(moves.size(), (size_t)3);
        TEST_RESULT_EQUAL_STR(moves[0].shiny, (size_t)0);
        TEST_RESULT_EQUAL_STR(moves[1].shiny, (size_t)1);
        TEST_RESULT_EQUAL_STR(moves[2].shiny, (size_t)3);
        TEST_RESULT_EQUAL_STR(moves[2].target.to_str(), slot(5, 2).to_str());
        //  Too little room, no room, nothing to do.
        TEST_RESULT_EQUAL_STR(plan_shiny_moves(shinies, {5}, {slot(5, 0)}).size(), (size_t)1);
        TEST_RESULT_EQUAL_STR(plan_shiny_moves(shinies, {5}, {}).size(), (size_t)0);
        TEST_RESULT_EQUAL_STR(plan_shiny_moves({}, {5}, {slot(5, 0)}).size(), (size_t)0);
        return true;
    }
};

void add_tests_BoxShinyFinder(UnitTestDatabase& database){
    database.add<Test_BoxShinyFinder>();
}


}
}
}
