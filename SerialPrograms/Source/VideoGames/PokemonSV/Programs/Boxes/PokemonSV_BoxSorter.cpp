/*  Box Sorter
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  First everything is read and saved to a file. Then the swaps are planned (see
 *  PokemonSV_BoxSortPlan.h). Then they are done one by one. Before a Pokemon is
 *  picked up the program looks if it is the one of the plan, and after it was put
 *  down it looks again. If the game is not what the plan says, it stops.
 *
 *  The only thing that this program does to a Pokemon is moving it to another
 *  slot, with Y to pick up, A to put down and B to put back.
 */

#include <algorithm>
#include <set>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageDiff.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Resources/Pokemon_PokemonSlugs.h"
#include "AIPlaysAll/AIPlaysAll_CollectionImport.h"
#include "VideoGames/PokemonSV/Inference/Boxes/PokemonSV_BoxDetection.h"
#include "VideoGames/PokemonSV/Inference/Boxes/PokemonSV_BoxGenderDetector.h"
#include "VideoGames/PokemonSV/Inference/Boxes/PokemonSV_BoxInfoReader.h"
#include "VideoGames/PokemonSV/Inference/Boxes/PokemonSV_BoxNatureDetector.h"
#include "VideoGames/PokemonSV/Inference/Boxes/PokemonSV_BoxShinyDetector.h"
#include "VideoGames/PokemonSV/Inference/Boxes/PokemonSV_IvJudgeReader.h"
#include "PokemonSV_BoxRoutines.h"
#include "PokemonSV_BoxSortPlan.h"
#include "PokemonSV_BoxSorter.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


BoxSorter_Descriptor::BoxSorter_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSV:BoxSorter",
        STRING_POKEMON + " SV", "Box Sorter",
        "",
        "Sort the " + STRING_POKEMON + " in your boxes by Tera type, nature, species and more.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
struct BoxSorter_Descriptor::Stats : public StatsTracker{
    Stats()
        : m_boxes(m_stats["Boxes"])
        , m_pokemon(m_stats["Pokemon"])
        , m_eggs(m_stats["Eggs"])
        , m_empty(m_stats["Empty Slots"])
        , m_not_read(m_stats["Not Read"])
        , m_swaps(m_stats["Swaps"])
    {
        m_display_order.emplace_back("Boxes");
        m_display_order.emplace_back("Pokemon");
        m_display_order.emplace_back("Eggs", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Empty Slots");
        m_display_order.emplace_back("Not Read", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Swaps");
    }
    std::atomic<uint64_t>& m_boxes;
    std::atomic<uint64_t>& m_pokemon;
    std::atomic<uint64_t>& m_eggs;
    std::atomic<uint64_t>& m_empty;
    std::atomic<uint64_t>& m_not_read;
    std::atomic<uint64_t>& m_swaps;
};
std::unique_ptr<StatsTracker> BoxSorter_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



BoxSorter::BoxSorter()
    : INSTRUCTIONS(
        "Open your boxes in the game, on the first tab (\"Party and Boxes\"), at the first box to sort. "
        "Boxes next to each other need short and different names.<br>"
        "To sort by nature or IVs you need the judge function of the boxes.<br>"
        "What the program cannot read stays where it is. "
        "If you stop the program while it holds a " + STRING_POKEMON + ", press B in the game to put it back."
    )
    , GO_HOME_WHEN_DONE(false)
    , NUM_BOXES(
        "<b>Number of Boxes to Sort:</b><br>Starting with the current box and continuing to the right.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 32
    )
    , LANGUAGE(
        "<b>Game Language:</b>",
        IV_READER().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , SORT_TABLE(
        "<b>Sort Order Rules:</b><br>Sort order rules will be applied top to bottom.",
        {
            SortingRuleType::NationalDexNo,
            SortingRuleType::Tera_Type,
            SortingRuleType::Nature,
            SortingRuleType::Level,
            SortingRuleType::Shiny,
            SortingRuleType::Gender,
            SortingRuleType::Best_IVs,
        }
    )
    , DRY_RUN(
        "<b>Only Read:</b><br>Do not move anything. The output files show what is in the boxes and how it would be sorted.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , OUTPUT_FILE(
        false,
        "<b>Output File:</b><br>What is in the boxes goes to &lt;output_file&gt;.json before anything moves, and how it will be sorted to &lt;output_file&gt;-sorted.json.",
        LockMode::LOCK_WHILE_RUNNING,
        "sv_box_order",
        "sv_box_order"
    )
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_OPTION(INSTRUCTIONS);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NUM_BOXES);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(SORT_TABLE);
    PA_ADD_OPTION(DRY_RUN);
    PA_ADD_OPTION(OUTPUT_FILE);
    PA_ADD_OPTION(NOTIFICATIONS);
}



namespace{


const size_t SORT_ROWS = 5;
const size_t SORT_COLS = 6;
const size_t SORT_SLOTS = SORT_ROWS * SORT_COLS;

//  The boxes count from the one that the program started at.
std::string slot_name(size_t slot){
    return "box " + std::to_string(slot / SORT_SLOTS + 1)
        + ", row " + std::to_string(slot % SORT_SLOTS / SORT_COLS + 1)
        + ", column " + std::to_string(slot % SORT_COLS + 1);
}

void save_slots(const std::vector<BoxSlot>& slots, const std::string& path){
    JsonArray array;
    for (size_t c = 0; c < slots.size(); c++){
        const BoxSlot& slot = slots[c];
        JsonObject item;
        item["index"] = c;
        item["box"] = c / SORT_SLOTS;
        item["row"] = c % SORT_SLOTS / SORT_COLS;
        item["column"] = c % SORT_COLS;
        switch (slot.kind){
        case BoxSlotKind::EMPTY:    item["kind"] = "empty"; break;
        case BoxSlotKind::EGG:      item["kind"] = "egg"; break;
        case BoxSlotKind::POKEMON:  item["kind"] = "pokemon"; break;
        default:                    item["kind"] = "not read"; break;
        }
        if (slot.kind == BoxSlotKind::POKEMON){
            item["name"] = slot.pokemon.name_slug;
            item["national_dex_number"] = slot.pokemon.national_dex_number;
            item["level"] = slot.pokemon.level;
            item["shiny"] = slot.pokemon.shiny;
            item["gender"] = gender_to_string(slot.pokemon.gender);
            item["tera_type"] = POKEMON_TERA_TYPE_SLUGS().get_string(slot.pokemon.tera_type);
            item["nature"] = slot.pokemon.nature;
            if (slot.pokemon.best_ivs.has_value()){
                item["best_ivs"] = *slot.pokemon.best_ivs;
            }
        }
        if (slot.stays()){
            JsonArray unread;
            for (const std::string& name : slot.unread){
                unread.push_back(name);
            }
            item["not_read"] = std::move(unread);
        }
        array.push_back(std::move(item));
    }
    array.dump(path);
}

bool same_picture(const VideoSnapshot& a, const VideoSnapshot& b, const ImageFloatBox& box){
    if (!a || !b || a->width() != b->width() || a->height() != b->height()){
        return false;
    }
    //  Two frames of the same screen are only different by the noise of the capture
    //  card. That is a few units per pixel. This limit is an estimate: we have no
    //  two frames of the same slot to measure it on. If it is too low the program
    //  only gets slower.
    return ImageMatch::pixel_RMSD(extract_box_reference(a, box), extract_box_reference(b, box)) < 10;
}


//  What the player can do with the cursor.
enum class Hand{
    UNKNOWN,
    FREE,       //  Y picks something up.
    HOLDING,    //  The Y of the bottom row is gone, the B is still there.
    MENU,       //  The menu of a Pokemon is open.
};



//  One run. Knows where the cursor is, which box is open and what is in every slot.
class BoxSorterRun{
public:
    BoxSorterRun(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        Language language, const std::set<SortingRuleType>& rules, bool dry_run
    );

    const std::vector<BoxSlot>& slots() const{ return m_slots; }

    void check_start();
    void read_boxes(size_t boxes, const std::string& path);
    void do_swaps(const std::vector<BoxSwap>& swaps);

private:
    [[noreturn]] void fail(const std::string& message);
    VideoSnapshot look();
    VideoSnapshot look_at_slot();

    void open_view();
    BoxSlot read_picture(const VideoSnapshot& screen);
    BoxSlot read_slot();
    void check_enough_was_read();

    void move_cursor(size_t row, size_t col);
    bool change_box(bool right);
    void go_to_box(size_t box);
    void go_to_slot(size_t slot);

    Hand read_hand(const ImageViewRGB32& screen);
    Hand wait_for_hand(Hand before);
    void pick_up();
    void put_down();
    bool put_back();

    void check_slot(size_t slot);
    void do_swap(const BoxSwap& swap);

private:
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    BoxSorter_Descriptor::Stats& m_stats;
    const Language m_language;
    const std::set<SortingRuleType> m_rules;
    const bool m_dry_run;
    const bool m_judge;

    VideoOverlaySet m_overlays;
    BoxInfoReader m_reader;
    BoxShinyDetector m_shiny;
    PokemonSV::BoxGenderDetector m_gender;
    BoxNatureDetector m_nature;
    IvJudgeReaderScope m_ivs;
    BoxBottomButtonYDetector m_button_y;
    BoxBottomButtonBDetector m_button_b;
    BoxSelectDetector m_menu;

    bool m_view_open = false;
    VideoSnapshot m_last_slot;

    size_t m_box = 0;
    size_t m_row = 0;
    size_t m_col = 0;
    BoxNamePicture m_name;                  //  Of the box that is open.
    std::vector<BoxNamePicture> m_names;    //  Of all boxes that were read.

    std::vector<BoxSlot> m_slots;
    std::set<size_t> m_unchecked;           //  Got something from a swap, but we did not look.
    bool m_checked_one_box = false;
    bool m_checked_two_boxes = false;
};


BoxSorterRun::BoxSorterRun(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    Language language, const std::set<SortingRuleType>& rules, bool dry_run
)
    : m_env(env)
    , m_context(context)
    , m_stats(env.current_stats<BoxSorter_Descriptor::Stats>())
    , m_language(language)
    , m_rules(rules)
    , m_dry_run(dry_run)
    , m_judge(rules.count(SortingRuleType::Nature) != 0 || rules.count(SortingRuleType::Best_IVs) != 0)
    , m_overlays(env.console.overlay())
    , m_nature(env.console.overlay(), language)
    , m_ivs(env.console.overlay(), language)
    , m_menu(COLOR_YELLOW)
{
    m_reader.make_overlays(m_overlays);
    m_shiny.make_overlays(m_overlays);
    m_gender.make_overlays(m_overlays);
    m_button_y.make_overlays(m_overlays);
    m_button_b.make_overlays(m_overlays);
}

void BoxSorterRun::fail(const std::string& message){
    OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT, message, m_env.console);
}

VideoSnapshot BoxSorterRun::look(){
    for (size_t c = 0; c < 50; c++){
        VideoSnapshot screen = m_env.console.video().snapshot();
        if (screen){
            return screen;
        }
        m_context.wait_for(std::chrono::milliseconds(100));
    }
    fail("There is no picture from the capture card.");
}

//  The information about the slot, once it is there. The cursor has just moved, and
//  the game needs a moment to show what is under it.
VideoSnapshot BoxSorterRun::look_at_slot(){
    //  The title bar with the name, the level and the gender, and the row with the types.
    static const ImageFloatBox TITLE(0.660, 0.012, 0.325, 0.046);
    static const ImageFloatBox TYPES(0.667, 0.138, 0.318, 0.038);
    auto same_slot = [&](const VideoSnapshot& a, const VideoSnapshot& b){
        return same_picture(a, b, TITLE) && same_picture(a, b, TYPES);
    };

    m_context.wait_for_all_requests();
    m_context.wait_for(std::chrono::milliseconds(200));
    VideoSnapshot last = look();
    bool waited = false;
    for (size_t c = 0; c < 10; c++){
        m_context.wait_for(std::chrono::milliseconds(100));
        VideoSnapshot screen = look();
        if (!same_slot(last, screen)){
            last = std::move(screen);
            continue;
        }
        //  The same as the slot before this one. That can be another one of the same
        //  species, or the game has not changed it yet.
        if (!waited && same_slot(m_last_slot, screen)){
            waited = true;
            m_context.wait_for(std::chrono::milliseconds(400));
            last = look();
            continue;
        }
        last = std::move(screen);
        break;
    }
    m_last_slot = last;
    return last;
}


//  Show the types, and the natures and IVs if they are needed. The cursor is on a
//  Pokemon.
void BoxSorterRun::open_view(){
    m_env.log("Changing the view of the boxes...");
    if (m_judge){
        change_view_to_judge(m_env.console, m_context, m_language);
        m_view_open = true;
        return;
    }
    //  There are two or three views, so after 6 times it is the same one again.
    for (size_t c = 0; c < 6; c++){
        m_context.wait_for_all_requests();
        m_context.wait_for(std::chrono::milliseconds(500));
        if (m_reader.types_are_visible(look())){
            m_view_open = true;
            return;
        }
        pbf_press_button(m_context, BUTTON_PLUS, 160ms, 840ms);
    }
    //  If it worked for another one, only this one cannot be read.
    if (!m_view_open){
        fail("Unable to show the stats of the " + STRING_POKEMON + " in the box.");
    }
}

BoxSlot BoxSorterRun::read_picture(const VideoSnapshot& screen){
    BoxSlot ret;
    ret.kind = m_reader.read_kind(screen);
    if (ret.kind == BoxSlotKind::EMPTY && m_reader.has_picture(screen, (uint8_t)m_row, (uint8_t)m_col)){
        //  The slot has a Pokemon in it, but the game does not show what it is (yet).
        ret.kind = BoxSlotKind::UNKNOWN;
    }
    if (ret.kind != BoxSlotKind::POKEMON){
        return ret;
    }

    Logger& logger = m_env.console;
    ret.pokemon.shiny = m_shiny.detect(screen);
    ret.pokemon.gender = m_gender.detect(screen);
    ret.pokemon.tera_type = m_reader.read_tera_type(screen);
    ret.pokemon.level = m_reader.read_level(logger, screen);
    ret.pokemon.name_slug = m_reader.read_species(logger, m_language, screen);
    const auto dex = SLUGS_TO_NATIONAL_DEX().find(ret.pokemon.name_slug);
    if (dex != SLUGS_TO_NATIONAL_DEX().end()){
        ret.pokemon.national_dex_number = (uint16_t)dex->second;
    }
    if (m_judge){
        const NatureCheckerValue nature = m_nature.read(logger, screen).nature;
        if (nature != NatureCheckerValue::UnableToDetect){
            ret.pokemon.nature = NATURE_CHECKER_VALUE_STRINGS().get_string(nature);
        }
    }
    if (m_rules.count(SortingRuleType::Best_IVs) != 0){
        const IvJudgeReader::Results ivs = m_ivs.read(logger, screen);
        int best = 0;
        bool all = true;
        for (IvJudgeValue value : {ivs.hp, ivs.attack, ivs.defense, ivs.spatk, ivs.spdef, ivs.speed}){
            all = all && value != IvJudgeValue::UnableToDetect;
            best += value == IvJudgeValue::Best ? 1 : 0;
        }
        if (all){
            ret.pokemon.best_ivs = (uint8_t)best;
        }
    }

    auto needs = [&](SortingRuleType rule, bool was_read, const char* name){
        if (!was_read && m_rules.count(rule) != 0){
            ret.unread.emplace_back(name);
        }
    };
    needs(SortingRuleType::NationalDexNo,   ret.pokemon.national_dex_number != 0,               "species");
    needs(SortingRuleType::Tera_Type,       ret.pokemon.tera_type != PokemonTeraType::NONE,     "Tera type");
    needs(SortingRuleType::Nature,          !ret.pokemon.nature.empty(),                        "nature");
    needs(SortingRuleType::Level,           ret.pokemon.level != 0,                             "level");
    needs(SortingRuleType::Best_IVs,        ret.pokemon.best_ivs.has_value(),                   "IVs");
    return ret;
}

//  What the cursor is on.
BoxSlot BoxSorterRun::read_slot(){
    VideoSnapshot screen = look_at_slot();
    if (m_reader.read_kind(screen) == BoxSlotKind::POKEMON && (!m_view_open || !m_reader.types_are_visible(screen))){
        open_view();
        screen = look_at_slot();
    }
    for (size_t attempt = 0;; attempt++){
        BoxSlot ret = read_picture(screen);
        if (ret.kind == BoxSlotKind::EMPTY){
            //  Look twice. In a slot that is taken for empty another Pokemon would be put.
            m_context.wait_for(std::chrono::milliseconds(300));
            screen = look();
            if (read_picture(screen).kind == BoxSlotKind::EMPTY){
                return ret;
            }
            ret.kind = BoxSlotKind::UNKNOWN;
        }
        if (!ret.stays() || attempt == 3){
            return ret;
        }
        m_context.wait_for(std::chrono::milliseconds(400));
        screen = look();
    }
}


void BoxSorterRun::move_cursor(size_t row, size_t col){
    move_box_cursor(
        m_env.program_info(), m_env.console, m_context,
        BoxCursorLocation::SLOTS, (uint8_t)row, (uint8_t)col
    );
    m_row = row;
    m_col = col;
}

//  Go one box to the right or to the left. False if the name of the box stays the
//  same. The cursor has to be where it does not hide the name.
bool BoxSorterRun::change_box(bool right){
    m_context.wait_for_all_requests();
    const BoxNamePicture before(look());
    for (size_t attempt = 0; attempt < 3; attempt++){
        pbf_press_button(m_context, right ? BUTTON_R : BUTTON_L, 240ms, 160ms);
        m_context.wait_for_all_requests();
        BoxNamePicture last = before;
        const WallClock deadline = current_time() + std::chrono::seconds(3);
        while (current_time() < deadline){
            BoxNamePicture name(look());
            if (!name.is_same(before) && name.is_same(last)){
                m_name = std::move(name);
                return true;
            }
            last = std::move(name);
            m_context.wait_for(std::chrono::milliseconds(100));
        }
        m_env.log("The box did not change. Trying again.", COLOR_RED);
    }
    return false;
}

//  Only after all boxes were read: their names tell where we are.
void BoxSorterRun::go_to_box(size_t box){
    for (size_t presses = 0; m_box != box; presses++){
        if (presses > 2 * m_names.size() + 10){
            fail("Unable to go to another box.");
        }
        const bool right = box > m_box;
        if (!change_box(right)){
            fail("The box does not change. Nothing is lost.");
        }
        const size_t next = right ? m_box + 1 : m_box - 1;
        if (m_name.is_same(m_names[next])){
            m_box = next;
            continue;
        }
        size_t found = 0;
        while (found < m_names.size() && !m_name.is_same(m_names[found])){
            found++;
        }
        if (found == m_names.size()){
            fail("This is not one of the boxes that were read.");
        }
        m_env.log("This is box " + std::to_string(found + 1) + " and not box " + std::to_string(next + 1) + ".", COLOR_RED);
        m_box = found;
    }
}

void BoxSorterRun::go_to_slot(size_t slot){
    const size_t row = slot % SORT_SLOTS / SORT_COLS;
    const size_t col = slot % SORT_COLS;
    if (slot / SORT_SLOTS != m_box){
        const bool hidden = BoxNamePicture::is_hidden_by_cursor((uint8_t)row, (uint8_t)col);
        move_cursor(hidden ? 1 : row, col);
        go_to_box(slot / SORT_SLOTS);
    }
    move_cursor(row, col);
}



void BoxSorterRun::check_start(){
    BoxDetector boxes;
    bool found = false;
    for (size_t c = 0; c < 10 && !found; c++){
        const VideoSnapshot screen = look();
        found = boxes.detect(screen) && m_reader.is_party_and_boxes_tab(screen);
        if (!found){
            m_context.wait_for(std::chrono::milliseconds(300));
        }
    }
    if (!found){
        throw UserSetupError(
            m_env.console,
            "The boxes are not open. Open them in the game, on the first tab (\"Party and Boxes\"), and start the program again."
        );
    }

    move_cursor(0, 0);
    const Hand hand = wait_for_hand(Hand::UNKNOWN);
    if (hand != Hand::FREE){
        throw UserSetupError(
            m_env.console,
            "The cursor is holding a " + STRING_POKEMON + " or a menu is open. Press B in the game until neither is the case, and start the program again."
        );
    }
}

//  When too much could not be read, something is wrong with all of it, such as the
//  language. Sorting the few others around them is not what anybody wants.
void BoxSorterRun::check_enough_was_read(){
    size_t pokemon = 0;
    size_t stays = 0;
    std::set<std::string> names;
    for (const BoxSlot& slot : m_slots){
        pokemon += slot.kind == BoxSlotKind::POKEMON || slot.stays() ? 1 : 0;
        stays += slot.stays() ? 1 : 0;
        names.insert(slot.unread.begin(), slot.unread.end());
    }
    if (m_dry_run || stays < 5 || stays * 4 <= pokemon){
        return;
    }
    std::string message = std::to_string(stays) + " of " + std::to_string(pokemon) + " " + STRING_POKEMON + " could not be read";
    std::string list;
    for (const std::string& name : names){
        list += (list.empty() ? "" : ", ") + name;
    }
    if (!list.empty()){
        message += " (" + list + ")";
    }
    throw UserSetupError(
        m_env.console,
        message + ". Nothing was moved. Check the game language of the program and the picture of your capture card."
    );
}

void BoxSorterRun::read_boxes(size_t boxes, const std::string& path){
    for (size_t box = 0; box < boxes; box++){
        if (box == 0){
            m_context.wait_for_all_requests();
            m_name = BoxNamePicture(look());
        }else{
            if (!change_box(true)){
                throw UserSetupError(
                    m_env.console,
                    "The name of the box did not change after box " + std::to_string(box) + ". Nothing was moved. "
                    "Give boxes that are next to each other short and different names."
                );
            }
            if (m_name.is_same(m_names[0])){
                m_env.log(
                    "This box has the name of the first one, so there are no more boxes. Sorting "
                    + std::to_string(box) + " instead of " + std::to_string(boxes) + ".", COLOR_RED
                );
                if (!change_box(false) || !m_name.is_same(m_names[box - 1])){
                    fail("Unable to go back to the last box. Nothing was moved.");
                }
                break;
            }
        }
        m_box = box;
        m_names.emplace_back(m_name);
        m_slots.resize((box + 1) * SORT_SLOTS);

        const std::string message = "Reading box " + std::to_string(box + 1) + " of " + std::to_string(boxes);
        m_env.log(message);
        m_env.console.overlay().add_log(message, COLOR_WHITE);

        //  Back and forth through the rows. The next box starts where this one ends.
        for (size_t c = 0; c < SORT_SLOTS; c++){
            const size_t step = box % 2 == 0 ? c : SORT_SLOTS - 1 - c;
            const size_t row = step / SORT_COLS;
            const size_t col = row % 2 == 0 ? step % SORT_COLS : SORT_COLS - 1 - step % SORT_COLS;
            const size_t index = box * SORT_SLOTS + row * SORT_COLS + col;
            move_cursor(row, col);
            BoxSlot& slot = m_slots[index];
            slot = read_slot();
            m_env.log(slot_name(index) + ": " + slot.to_str(), slot.stays() ? COLOR_RED : COLOR_BLUE);

            switch (slot.kind){
            case BoxSlotKind::EMPTY:    m_stats.m_empty++; break;
            case BoxSlotKind::EGG:      m_stats.m_eggs++; break;
            case BoxSlotKind::POKEMON:  m_stats.m_pokemon++; break;
            default: break;
            }
            if (slot.stays()){
                m_stats.m_not_read++;
            }
            m_env.update_stats();
        }

        m_stats.m_boxes++;
        m_env.update_stats();
        save_slots(m_slots, path);
        //  AIPlaysAll: the page "Collection" has them from now on.
        std::vector<std::optional<CollectedPokemonInfo>> seen;
        for (const BoxSlot& slot : m_slots){
            if (slot.kind == BoxSlotKind::POKEMON){
                seen.emplace_back(slot.pokemon);
            }
        }
        AIPlaysAll::Collection::boxes_seen(m_env.program_info().program_id, seen, false);
        check_enough_was_read();
    }
}



Hand BoxSorterRun::read_hand(const ImageViewRGB32& screen){
    if (m_button_y.detect(screen)){
        return Hand::FREE;
    }
    if (m_menu.detect(screen)){
        return Hand::MENU;
    }
    return m_button_b.detect(screen) ? Hand::HOLDING : Hand::UNKNOWN;
}

//  Wait until it is clear what the hand does, and that it is not what it was before.
Hand BoxSorterRun::wait_for_hand(Hand before){
    m_context.wait_for_all_requests();
    Hand last = Hand::UNKNOWN;
    size_t times = 0;
    const WallClock deadline = current_time() + std::chrono::milliseconds(2500);
    while (true){
        const Hand hand = read_hand(look());
        times = hand == last ? times + 1 : 1;
        last = hand;
        if (hand != Hand::UNKNOWN && hand != before && times >= 4){
            return hand;
        }
        if (current_time() > deadline){
            return last;
        }
        m_context.wait_for(std::chrono::milliseconds(60));
    }
}

void BoxSorterRun::pick_up(){
    for (size_t attempt = 0; attempt < 4; attempt++){
        pbf_press_button(m_context, BUTTON_Y, 160ms, 160ms);
        switch (wait_for_hand(Hand::FREE)){
        case Hand::HOLDING:
            return;
        case Hand::MENU:
            pbf_press_button(m_context, BUTTON_B, 160ms, 640ms);
            break;
        default:
            break;
        }
        m_env.log("Nothing was picked up. Trying again.", COLOR_RED);
    }
    //  Perhaps it was, and only the buttons of the bottom row are not recognized.
    put_back();
    fail("Unable to pick up a " + STRING_POKEMON + ". Nothing is lost.");
}

void BoxSorterRun::put_down(){
    for (size_t attempt = 0; attempt < 4; attempt++){
        pbf_press_button(m_context, BUTTON_A, 160ms, 160ms);
        switch (wait_for_hand(Hand::HOLDING)){
        case Hand::FREE:
            return;
        case Hand::MENU:
            //  It was put down before, and this press opened the menu.
            pbf_press_button(m_context, BUTTON_B, 160ms, 640ms);
            if (wait_for_hand(Hand::MENU) == Hand::FREE){
                return;
            }
            break;
        default:
            break;
        }
        m_env.log("Nothing was put down. Trying again.", COLOR_RED);
    }
    fail("Unable to put down the " + STRING_POKEMON + ". Nothing is lost.");
}

//  B puts a held Pokemon back in the slot that it came from.
bool BoxSorterRun::put_back(){
    m_env.log("Putting back what is held...", COLOR_RED);
    for (size_t attempt = 0; attempt < 4; attempt++){
        if (wait_for_hand(Hand::HOLDING) == Hand::FREE){
            return true;
        }
        pbf_press_button(m_context, BUTTON_B, 240ms, 560ms);
    }
    return wait_for_hand(Hand::HOLDING) == Hand::FREE;
}



//  The cursor is on this slot. Is in it what we think that is in it?
void BoxSorterRun::check_slot(size_t slot){
    BoxSlot seen;
    for (size_t attempt = 0; attempt < 3; attempt++){
        if (attempt != 0){
            m_context.wait_for(std::chrono::milliseconds(600));
        }
        seen = read_slot();
        if (can_be_same_slot(m_slots[slot], seen)){
            m_unchecked.erase(slot);
            return;
        }
    }
    fail(
        "In " + slot_name(slot) + " there should be " + m_slots[slot].to_str() + ", but there is " + seen.to_str()
        + ". Stopped sorting. Nothing is lost: start the program again to read the boxes again."
    );
}

void BoxSorterRun::do_swap(const BoxSwap& swap){
    const bool trade = m_slots[swap.to].kind != BoxSlotKind::EMPTY;
    const bool two_boxes = swap.from / SORT_SLOTS != swap.to / SORT_SLOTS;

    go_to_slot(swap.from);
    check_slot(swap.from);
    pick_up();
    try{
        go_to_slot(swap.to);
        put_down();
    }catch (OperationFailedException&){
        if (!put_back()){
            m_env.log("The game is still holding a " + STRING_POKEMON + ". Press B in the game to put it back.", COLOR_RED);
        }
        throw;
    }
    std::swap(m_slots[swap.from], m_slots[swap.to]);
    m_unchecked.insert(swap.from);
    m_unchecked.insert(swap.to);
    m_stats.m_swaps++;
    m_env.update_stats();

    //  What was held can be what the game still shows, that is no reason to wait.
    m_last_slot = VideoSnapshot();
    check_slot(swap.to);

    //  That the other one goes back to the slot where this one came from is what all
    //  of this is built on. So look at once when it is the first time.
    bool& checked = two_boxes ? m_checked_two_boxes : m_checked_one_box;
    if (trade && !checked){
        go_to_slot(swap.from);
        check_slot(swap.from);
        checked = true;
    }
}

void BoxSorterRun::do_swaps(const std::vector<BoxSwap>& swaps){
    for (size_t c = 0; c < swaps.size(); c++){
        const BoxSwap& swap = swaps[c];
        const std::string message = "Swap " + std::to_string(c + 1) + " of " + std::to_string(swaps.size());
        m_env.log(message + ": " + m_slots[swap.from].to_str() + " from " + slot_name(swap.from) + " to " + slot_name(swap.to));
        m_env.console.overlay().add_log(message, COLOR_WHITE);
        do_swap(swap);

        //  Every time that something is picked up or put down the program looks at it.
        //  What came back in the other slot is only seen when that one has its turn.
        //  Now and then look at it right away, so that a mistake does not go on for long.
        if (c % 10 == 9 && m_unchecked.count(swap.from) != 0){
            go_to_slot(swap.from);
            check_slot(swap.from);
        }
    }

    if (m_unchecked.empty()){
        return;
    }
    m_env.log("Checking the last " + std::to_string(m_unchecked.size()) + " slots...");
    m_env.console.overlay().add_log("Checking...", COLOR_WHITE);
    while (!m_unchecked.empty()){
        const size_t cursor = m_box * SORT_SLOTS + m_row * SORT_COLS + m_col;
        const size_t slot = *std::min_element(m_unchecked.begin(), m_unchecked.end(), [&](size_t a, size_t b){
            return box_travel_time(cursor, a) < box_travel_time(cursor, b);
        });
        go_to_slot(slot);
        check_slot(slot);
    }
}


}



void BoxSorter::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    assert_16_9_720p_min(env.logger(), env.console);

    const std::vector<SortingRule> rules = SORT_TABLE.preferences();
    if (rules.empty()){
        throw UserSetupError(env.console, "Add at least one sort order rule.");
    }
    //  Only the rules of the user. The table adds the species as the last one, but a
    //  Pokemon does not have to stay in its slot because its name could not be read
    //  when the user did not ask for it.
    std::set<SortingRuleType> needed;
    for (const std::unique_ptr<BoxSortingRow>& row : SORT_TABLE.copy_snapshot()){
        needed.insert((SortingRuleType)row->sort_type.current_value());
    }

    std::string path = OUTPUT_FILE;
    if (path.empty()){
        path = "sv_box_order";
    }

    //  Connect the controller. Not with L, that would change the box.
    require_player(env.console, context, BUTTON_LCLICK);

    BoxSorterRun run(env, context, LANGUAGE, needed, DRY_RUN);
    run.check_start();
    run.read_boxes(NUM_BOXES, path + ".json");

    //  Plan it, and save how the boxes will be. The Pokemon that are equal by the
    //  rules stay in the order that takes the fewest swaps.
    std::vector<BoxSlot> sorted = run.slots();
    const std::vector<BoxSwap> swaps = plan_box_swaps(rank_box_slots(sorted, rules), sorted.size() - 1);
    uint64_t time = 0;
    size_t cursor = sorted.size() - 1;
    for (const BoxSwap& swap : swaps){
        std::swap(sorted[swap.from], sorted[swap.to]);
        time += box_travel_time(cursor, swap.from) + box_travel_time(swap.from, swap.to) + 4000;
        cursor = swap.to;
    }
    save_slots(sorted, path + "-sorted.json");

    const size_t stays = (size_t)std::count_if(sorted.begin(), sorted.end(), [](const BoxSlot& slot){ return slot.stays(); });
    if (stays != 0){
        env.log(std::to_string(stays) + " slots could not be read and stay as they are. See the log above.", COLOR_RED);
    }
    env.log(
        swaps.empty()
            ? "The boxes are sorted already."
            : "Sorting takes " + std::to_string(swaps.size()) + " swaps, about "
                + std::to_string(time / 60000 + 1) + " minutes.",
        COLOR_BLUE
    );

    if (!DRY_RUN && !swaps.empty()){
        run.do_swaps(swaps);
        env.log("The boxes are sorted.", COLOR_BLUE);
    }

    env.update_stats();
    send_program_finished_notification(
        env, NOTIFICATION_PROGRAM_FINISH,
        stays == 0 ? "" : std::to_string(stays) + " slots could not be read and were left as they are."
    );
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



}
}
}
